package main

import (
	"context"
	"encoding/json"
	"errors"
	"fmt"
	"log/slog"
	"net"
	"net/http"
	"os"
	"os/signal"
	"syscall"
	"time"

	"hybrisim/k8sbridge/internal/config"
	"hybrisim/k8sbridge/internal/executor"
	"hybrisim/k8sbridge/internal/registry"
	"hybrisim/k8sbridge/internal/session"
)

var version = "dev"

func main() {
	logger := slog.New(slog.NewJSONHandler(os.Stdout, &slog.HandlerOptions{Level: slog.LevelInfo}))
	slog.SetDefault(logger)
	if err := run(logger); err != nil {
		logger.Error("bridge agent stopped", "error", err)
		os.Exit(1)
	}
}

func run(logger *slog.Logger) error {
	settings, err := config.FromEnvironment()
	if err != nil {
		return err
	}
	token, err := config.LoadToken(settings.TokenFile)
	if err != nil {
		return err
	}
	resolver, err := registry.NewKubernetesResolver(settings.KubernetesAPI,
		settings.ServiceAccountToken, settings.ServiceAccountCA)
	if err != nil {
		return err
	}
	exec, err := executor.New(executor.Config{MaxActive: settings.MaxExecuteActive,
		MaxTargetActive: settings.MaxTargetActive, MaxIdlePerEndpoint: settings.MaxIdlePerEndpoint,
		MaxBodyBytes: settings.MaxBodyBytes, DefaultTimeout: settings.DefaultTimeout})
	if err != nil {
		return err
	}
	instance := os.Getenv("HOSTNAME")
	if instance == "" {
		instance = "hybrisim-bridge-agent"
	}
	instance += "/" + version
	manager, err := session.NewManager(session.Config{MaxFrameBytes: settings.MaxFrameBytes,
		MaxBodyBytes: int(settings.MaxBodyBytes), MaxExecuteInflight: settings.MaxExecuteActive,
		MaxInterceptPending: settings.MaxInterceptPending, DefaultTimeout: settings.DefaultTimeout,
		SendBatchBytes: settings.SendBatchBytes, SendBatchFrames: settings.SendBatchFrames,
		SendBatchDelay: settings.SendBatchDelay}, token, instance, resolver, exec, logger)
	if err != nil {
		return err
	}

	ctx, stop := signal.NotifyContext(context.Background(), os.Interrupt, syscall.SIGTERM)
	defer stop()
	control, err := net.Listen("tcp", settings.ControlListen)
	if err != nil {
		return fmt.Errorf("listen for bridge control: %w", err)
	}
	intercept := &http.Server{Addr: settings.InterceptListen, Handler: manager.InterceptHandler(),
		ReadHeaderTimeout: 5 * time.Second, IdleTimeout: 60 * time.Second,
		MaxHeaderBytes: 1 << 20}
	diagnostics := diagnosticsServer(settings.DiagnosticsListen, manager)

	errorsChannel := make(chan error, 3)
	go func() { errorsChannel <- manager.ServeControl(ctx, control) }()
	go func() { errorsChannel <- normalizeServerError(intercept.ListenAndServe()) }()
	go func() { errorsChannel <- normalizeServerError(diagnostics.ListenAndServe()) }()
	logger.Info("bridge agent ready", "version", version, "control", settings.ControlListen,
		"intercept", settings.InterceptListen, "diagnostics", settings.DiagnosticsListen)

	select {
	case <-ctx.Done():
	case err := <-errorsChannel:
		if err != nil {
			return err
		}
	}
	shutdownContext, cancel := context.WithTimeout(context.Background(), 5*time.Second)
	defer cancel()
	_ = intercept.Shutdown(shutdownContext)
	_ = diagnostics.Shutdown(shutdownContext)
	return nil
}

func diagnosticsServer(address string, manager *session.Manager) *http.Server {
	mux := http.NewServeMux()
	mux.HandleFunc("/livez", func(writer http.ResponseWriter, _ *http.Request) {
		writer.WriteHeader(http.StatusOK)
		_, _ = writer.Write([]byte("ok\n"))
	})
	mux.HandleFunc("/readyz", func(writer http.ResponseWriter, _ *http.Request) {
		writer.WriteHeader(http.StatusOK)
		_, _ = writer.Write([]byte("ok\n"))
	})
	mux.HandleFunc("/status", func(writer http.ResponseWriter, _ *http.Request) {
		writer.Header().Set("Content-Type", "application/json")
		_ = json.NewEncoder(writer).Encode(manager.Status())
	})
	mux.HandleFunc("/metrics", func(writer http.ResponseWriter, _ *http.Request) {
		status := manager.Status()
		writer.Header().Set("Content-Type", "text/plain; version=0.0.4")
		fmt.Fprintf(writer, "hybrisim_bridge_lanes_connected %d\n", status.LanesConnected)
		fmt.Fprintf(writer, "hybrisim_bridge_execute_active %d\n", status.ExecuteActive)
		fmt.Fprintf(writer, "hybrisim_bridge_intercept_active %d\n", status.InterceptActive)
	})
	return &http.Server{Addr: address, Handler: mux, ReadHeaderTimeout: 5 * time.Second,
		IdleTimeout: 30 * time.Second, MaxHeaderBytes: 64 << 10}
}

func normalizeServerError(err error) error {
	if errors.Is(err, http.ErrServerClosed) || errors.Is(err, net.ErrClosed) {
		return nil
	}
	return err
}
