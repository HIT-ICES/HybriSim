package executor

import (
	"context"
	"errors"
	"fmt"
	"io"
	"net"
	"net/http"
	"net/http/httptrace"
	"net/url"
	"strconv"
	"strings"
	"sync"
	"time"

	"hybrisim/k8sbridge/internal/protocol"
)

type Config struct {
	MaxActive          int
	MaxTargetActive    int
	MaxIdlePerEndpoint int
	MaxBodyBytes       int64
	DefaultTimeout     time.Duration
}

type Executor struct {
	client          *http.Client
	global          chan struct{}
	maxTargetActive int
	maxBodyBytes    int64
	defaultTimeout  time.Duration
	mu              sync.Mutex
	targets         map[uint32]chan struct{}
}

func New(config Config) (*Executor, error) {
	if config.MaxActive < 1 || config.MaxTargetActive < 1 || config.MaxIdlePerEndpoint < 0 ||
		config.MaxBodyBytes < 0 || config.DefaultTimeout <= 0 {
		return nil, fmt.Errorf("invalid executor configuration")
	}
	dialer := &net.Dialer{Timeout: 5 * time.Second, KeepAlive: 30 * time.Second}
	transport := &http.Transport{
		Proxy:                 nil,
		DialContext:           dialer.DialContext,
		ForceAttemptHTTP2:     false,
		DisableCompression:    true,
		MaxIdleConns:          config.MaxActive,
		MaxIdleConnsPerHost:   config.MaxIdlePerEndpoint,
		MaxConnsPerHost:       config.MaxTargetActive,
		IdleConnTimeout:       90 * time.Second,
		TLSHandshakeTimeout:   5 * time.Second,
		ResponseHeaderTimeout: 0,
		ExpectContinueTimeout: time.Second,
	}
	return &Executor{
		client: &http.Client{Transport: transport}, global: make(chan struct{}, config.MaxActive),
		maxTargetActive: config.MaxTargetActive, maxBodyBytes: config.MaxBodyBytes,
		defaultTimeout: config.DefaultTimeout, targets: make(map[uint32]chan struct{}),
	}, nil
}

func (e *Executor) CloseIdleConnections() {
	e.client.CloseIdleConnections()
}

func (e *Executor) Execute(ctx context.Context, target protocol.TargetDefinition,
	snapshot protocol.TargetSnapshot, request protocol.ExecuteRequest) protocol.ExecuteResult {
	queuedAt := time.Now()
	if request.TargetID != target.ID || snapshot.TargetID != target.ID ||
		request.BindingGeneration != snapshot.BindingGeneration || request.LogicalReplica == 0 ||
		int(request.LogicalReplica) > len(snapshot.Endpoints) {
		return failure(http.StatusServiceUnavailable, protocol.ErrorTopology,
			"target binding does not match the active snapshot")
	}

	timeout := request.Timeout
	if timeout <= 0 {
		timeout = e.defaultTimeout
	}
	operationContext, cancel := context.WithTimeout(ctx, timeout)
	defer cancel()
	targetSlots := e.targetSlots(target.ID)
	if err := acquire(operationContext, e.global); err != nil {
		return contextFailure(err, "global execute capacity wait failed")
	}
	defer func() { <-e.global }()
	if err := acquire(operationContext, targetSlots); err != nil {
		return contextFailure(err, "target execute capacity wait failed")
	}
	defer func() { <-targetSlots }()
	queueDuration := time.Since(queuedAt)

	endpoint := snapshot.Endpoints[request.LogicalReplica-1]
	result := e.executeHTTP(operationContext, target, endpoint, request)
	result.QueueDuration = queueDuration
	return result
}

func (e *Executor) executeHTTP(ctx context.Context, target protocol.TargetDefinition,
	endpoint protocol.Endpoint, input protocol.ExecuteRequest) protocol.ExecuteResult {
	path := input.Path
	if path == "" {
		path = "/"
	} else if !strings.HasPrefix(path, "/") {
		path = "/" + path
	}
	targetURL := "http://" + net.JoinHostPort(endpoint.PodIP, strconv.Itoa(int(endpoint.Port))) + path
	parsed, err := url.Parse(targetURL)
	if err != nil || parsed.Host == "" {
		return failure(http.StatusBadGateway, protocol.ErrorProtocol, "invalid target path")
	}
	method := input.Method
	if method == "" {
		method = http.MethodPost
	}
	request, err := http.NewRequestWithContext(ctx, method, parsed.String(), strings.NewReader(string(input.Body)))
	if err != nil {
		return failure(http.StatusBadGateway, protocol.ErrorProtocol, err.Error())
	}
	request.Host = target.Service + "." + target.Namespace + ".svc"
	copyRequestHeaders(request.Header, input.Headers)

	var connectStarted time.Time
	var connectDuration time.Duration
	trace := &httptrace.ClientTrace{
		ConnectStart: func(_, _ string) { connectStarted = time.Now() },
		ConnectDone: func(_, _ string, _ error) {
			if !connectStarted.IsZero() {
				connectDuration = time.Since(connectStarted)
			}
		},
	}
	request = request.WithContext(httptrace.WithClientTrace(request.Context(), trace))
	transferStarted := time.Now()
	response, err := e.client.Do(request)
	if err != nil {
		return httpFailure(err, connectDuration, time.Since(transferStarted))
	}
	defer response.Body.Close()
	body, err := io.ReadAll(io.LimitReader(response.Body, e.maxBodyBytes+1))
	transferDuration := time.Since(transferStarted)
	if err != nil {
		return protocol.ExecuteResult{StatusCode: http.StatusBadGateway, ErrorCode: protocol.ErrorConnect,
			ErrorMessage: err.Error(), ConnectDuration: connectDuration, TransferDuration: transferDuration}
	}
	if int64(len(body)) > e.maxBodyBytes {
		return protocol.ExecuteResult{StatusCode: http.StatusBadGateway, ErrorCode: protocol.ErrorBodyTooLarge,
			ErrorMessage:    "backend response body exceeds configured limit",
			ConnectDuration: connectDuration, TransferDuration: transferDuration}
	}
	return protocol.ExecuteResult{
		StatusCode: uint32(response.StatusCode), ErrorCode: protocol.ErrorNone,
		Headers: responseHeaders(response.Header), Body: body,
		ConnectDuration: connectDuration, TransferDuration: transferDuration,
	}
}

func (e *Executor) targetSlots(targetID uint32) chan struct{} {
	e.mu.Lock()
	defer e.mu.Unlock()
	slots := e.targets[targetID]
	if slots == nil {
		slots = make(chan struct{}, e.maxTargetActive)
		e.targets[targetID] = slots
	}
	return slots
}

func acquire(ctx context.Context, slots chan struct{}) error {
	select {
	case slots <- struct{}{}:
		return nil
	case <-ctx.Done():
		return ctx.Err()
	}
}

func contextFailure(err error, detail string) protocol.ExecuteResult {
	if errors.Is(err, context.DeadlineExceeded) {
		return failure(http.StatusGatewayTimeout, protocol.ErrorTimeout, detail)
	}
	return failure(http.StatusServiceUnavailable, protocol.ErrorCancelled, detail)
}

func httpFailure(err error, connect, transfer time.Duration) protocol.ExecuteResult {
	code := protocol.ErrorConnect
	status := http.StatusBadGateway
	if errors.Is(err, context.DeadlineExceeded) || errors.Is(err, context.Canceled) {
		if errors.Is(err, context.DeadlineExceeded) {
			code = protocol.ErrorTimeout
			status = http.StatusGatewayTimeout
		} else {
			code = protocol.ErrorCancelled
			status = http.StatusServiceUnavailable
		}
	}
	return protocol.ExecuteResult{StatusCode: uint32(status), ErrorCode: code,
		ErrorMessage: err.Error(), ConnectDuration: connect, TransferDuration: transfer}
}

func failure(status int, code protocol.ErrorCode, message string) protocol.ExecuteResult {
	return protocol.ExecuteResult{StatusCode: uint32(status), ErrorCode: code, ErrorMessage: message}
}

func copyRequestHeaders(destination http.Header, values []protocol.HTTPHeader) {
	connectionTokens := make(map[string]struct{})
	for _, value := range values {
		if strings.EqualFold(value.Name, "Connection") {
			for _, token := range strings.Split(value.Value, ",") {
				connectionTokens[http.CanonicalHeaderKey(strings.TrimSpace(token))] = struct{}{}
			}
		}
	}
	for _, value := range values {
		name := http.CanonicalHeaderKey(value.Name)
		if name == "" || isHopByHop(name) {
			continue
		}
		if _, blocked := connectionTokens[name]; blocked {
			continue
		}
		destination.Add(name, value.Value)
	}
}

func responseHeaders(values http.Header) []protocol.HTTPHeader {
	out := make([]protocol.HTTPHeader, 0, len(values))
	for name, items := range values {
		canonical := http.CanonicalHeaderKey(name)
		if isHopByHop(canonical) {
			continue
		}
		for _, value := range items {
			out = append(out, protocol.HTTPHeader{Name: canonical, Value: value})
		}
	}
	return out
}

func isHopByHop(name string) bool {
	switch name {
	case "Connection", "Keep-Alive", "Proxy-Authenticate", "Proxy-Authorization",
		"Proxy-Connection", "Te", "Trailer", "Transfer-Encoding", "Upgrade", "Content-Length":
		return true
	default:
		return false
	}
}
