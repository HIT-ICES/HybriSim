package config

import (
	"fmt"
	"os"
	"strconv"
	"time"
)

type Config struct {
	ControlListen       string
	InterceptListen     string
	DiagnosticsListen   string
	TokenFile           string
	MaxFrameBytes       uint32
	MaxBodyBytes        int64
	MaxExecuteActive    int
	MaxInterceptPending int
	MaxTargetActive     int
	MaxIdlePerEndpoint  int
	DefaultTimeout      time.Duration
	SendBatchBytes      int
	SendBatchFrames     int
	SendBatchDelay      time.Duration
	KubernetesAPI       string
	ServiceAccountToken string
	ServiceAccountCA    string
}

func FromEnvironment() (Config, error) {
	config := Config{
		ControlListen:       env("HYBRISIM_BRIDGE_CONTROL_LISTEN", ":9090"),
		InterceptListen:     env("HYBRISIM_BRIDGE_INTERCEPT_LISTEN", ":8080"),
		DiagnosticsListen:   env("HYBRISIM_BRIDGE_DIAGNOSTICS_LISTEN", ":8081"),
		TokenFile:           env("HYBRISIM_BRIDGE_TOKEN_FILE", "/var/run/secrets/hybrisim/token"),
		MaxFrameBytes:       uint32(envInt("HYBRISIM_BRIDGE_MAX_FRAME_BYTES", 16<<20)),
		MaxBodyBytes:        int64(envInt("HYBRISIM_BRIDGE_MAX_BODY_BYTES", 16<<20)),
		MaxExecuteActive:    envInt("HYBRISIM_BRIDGE_MAX_EXECUTE_ACTIVE", 4096),
		MaxInterceptPending: envInt("HYBRISIM_BRIDGE_MAX_INTERCEPT_PENDING", 32768),
		MaxTargetActive:     envInt("HYBRISIM_BRIDGE_MAX_TARGET_ACTIVE", 512),
		MaxIdlePerEndpoint:  envInt("HYBRISIM_BRIDGE_MAX_IDLE_PER_ENDPOINT", 128),
		DefaultTimeout:      envDuration("HYBRISIM_BRIDGE_DEFAULT_TIMEOUT", 30*time.Second),
		SendBatchBytes:      envInt("HYBRISIM_BRIDGE_SEND_BATCH_BYTES", 64<<10),
		SendBatchFrames:     envInt("HYBRISIM_BRIDGE_SEND_BATCH_FRAMES", 64),
		SendBatchDelay:      envDuration("HYBRISIM_BRIDGE_SEND_BATCH_DELAY", 0),
		ServiceAccountToken: env("HYBRISIM_K8S_TOKEN_FILE", "/var/run/secrets/kubernetes.io/serviceaccount/token"),
		ServiceAccountCA:    env("HYBRISIM_K8S_CA_FILE", "/var/run/secrets/kubernetes.io/serviceaccount/ca.crt"),
	}
	host := os.Getenv("KUBERNETES_SERVICE_HOST")
	port := env("KUBERNETES_SERVICE_PORT_HTTPS", "443")
	config.KubernetesAPI = env("HYBRISIM_K8S_API", "https://"+host+":"+port)

	if config.MaxFrameBytes < 48 || config.MaxBodyBytes < 0 ||
		config.MaxExecuteActive < 1 || config.MaxInterceptPending < 1 ||
		config.MaxTargetActive < 1 || config.MaxIdlePerEndpoint < 0 ||
		config.DefaultTimeout <= 0 || config.SendBatchBytes < 48 ||
		config.SendBatchFrames < 1 || config.SendBatchDelay < 0 {
		return Config{}, fmt.Errorf("invalid bridge capacity or timeout configuration")
	}
	if host == "" && os.Getenv("HYBRISIM_K8S_API") == "" {
		return Config{}, fmt.Errorf("KUBERNETES_SERVICE_HOST or HYBRISIM_K8S_API is required")
	}
	return config, nil
}

func LoadToken(path string) ([]byte, error) {
	value, err := os.ReadFile(path)
	if err != nil {
		return nil, fmt.Errorf("read bridge token: %w", err)
	}
	for len(value) > 0 && (value[len(value)-1] == '\n' || value[len(value)-1] == '\r') {
		value = value[:len(value)-1]
	}
	if len(value) < 32 {
		return nil, fmt.Errorf("bridge token must contain at least 32 bytes")
	}
	return value, nil
}

func env(name, fallback string) string {
	if value := os.Getenv(name); value != "" {
		return value
	}
	return fallback
}

func envInt(name string, fallback int) int {
	value := os.Getenv(name)
	if value == "" {
		return fallback
	}
	parsed, err := strconv.Atoi(value)
	if err != nil {
		return -1
	}
	return parsed
}

func envDuration(name string, fallback time.Duration) time.Duration {
	value := os.Getenv(name)
	if value == "" {
		return fallback
	}
	parsed, err := time.ParseDuration(value)
	if err != nil {
		return -1
	}
	return parsed
}
