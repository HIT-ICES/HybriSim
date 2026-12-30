package session

import (
	"encoding/json"
	"fmt"
	"io"
	"net/http"
	"strings"
	"time"

	"hybrisim/k8sbridge/internal/protocol"
)

func (m *Manager) InterceptHandler() http.Handler {
	return http.HandlerFunc(func(writer http.ResponseWriter, request *http.Request) {
		m.handleInterceptHTTP(writer, request)
	})
}

func (m *Manager) handleInterceptHTTP(writer http.ResponseWriter, request *http.Request) {
	session := m.ActiveSession()
	if session == nil {
		writeJSONError(writer, http.StatusServiceUnavailable, "bridge session is not active")
		return
	}
	caller, target, path, ok := parseInterceptPath(request.URL.EscapedPath())
	if !ok {
		writeJSONError(writer, http.StatusNotFound, "invalid intercept path")
		return
	}
	if request.URL.RawQuery != "" {
		path += "?" + request.URL.RawQuery
	}
	sourceIP, err := remoteIP(request.RemoteAddr)
	if err != nil {
		writeJSONError(writer, http.StatusServiceUnavailable, "cannot identify caller Pod")
		return
	}
	body, err := io.ReadAll(io.LimitReader(request.Body, int64(m.config.MaxBodyBytes)+1))
	if err != nil {
		writeJSONError(writer, http.StatusBadRequest, "cannot read request body")
		return
	}
	if len(body) > m.config.MaxBodyBytes {
		writeJSONError(writer, http.StatusRequestEntityTooLarge, "request body exceeds bridge limit")
		return
	}

	session.mu.Lock()
	if session.state != StateActive {
		session.mu.Unlock()
		writeJSONError(writer, http.StatusServiceUnavailable, "bridge session is not active")
		return
	}
	identity, knownSource := session.snapshot.SourceByIP[sourceIP]
	route, knownRoute := session.routes[target]
	if !knownSource || identity.Service != caller || !knownRoute || route.Service != target {
		session.mu.Unlock()
		writeJSONError(writer, http.StatusServiceUnavailable, "caller or target is not registered")
		return
	}
	select {
	case session.interceptSlots <- struct{}{}:
	default:
		session.mu.Unlock()
		writeJSONError(writer, http.StatusServiceUnavailable, "intercept capacity reached")
		return
	}
	id := session.nextIntercept.Add(1)
	if id == 0 {
		id = session.nextIntercept.Add(1)
	}
	pending := &pendingIntercept{result: make(chan protocol.CompleteIntercept, 1)}
	session.intercepts[id] = pending
	session.mu.Unlock()

	message := protocol.InterceptRequest{
		CallerService: caller, CallerPodUID: identity.PodUID, CallerPodIP: identity.PodIP,
		TargetService: target, LogicalReplica: identity.LogicalReplica,
		Timeout: m.config.DefaultTimeout, Method: request.Method, Path: path,
		Headers: requestHeaders(request.Header), Body: body,
	}
	if err := session.send(frameFor(session.id, session.nextID(), id, message)); err != nil {
		_ = session.finishInterceptFailure(id, protocol.CompleteIntercept{StatusCode: http.StatusServiceUnavailable,
			ErrorCode: protocol.ErrorRejected, Body: []byte("bridge outbound queue unavailable")})
		writeJSONError(writer, http.StatusServiceUnavailable, "bridge outbound queue unavailable")
		return
	}

	timer := time.NewTimer(m.config.DefaultTimeout)
	defer timer.Stop()
	select {
	case result := <-pending.result:
		writeInterceptResult(writer, result)
	case <-request.Context().Done():
		if removePendingIntercept(session, id, pending) {
			session.sendBestEffort(cancelFrame(session, id, "intercept caller disconnected"))
		}
	case <-timer.C:
		if removePendingIntercept(session, id, pending) {
			session.sendBestEffort(cancelFrame(session, id, "intercept timeout"))
		}
		writeJSONError(writer, http.StatusGatewayTimeout, "intercept timeout")
	case <-session.context.Done():
		if removePendingIntercept(session, id, pending) {
			writeJSONError(writer, http.StatusServiceUnavailable, "bridge session ended")
		} else {
			result := <-pending.result
			writeInterceptResult(writer, result)
		}
	}
}

func parseInterceptPath(path string) (caller, target, remainder string, ok bool) {
	const prefix = "/v1/intercept/"
	if !strings.HasPrefix(path, prefix) {
		return "", "", "", false
	}
	parts := strings.SplitN(strings.TrimPrefix(path, prefix), "/", 3)
	if len(parts) < 2 || parts[0] == "" || parts[1] == "" {
		return "", "", "", false
	}
	remainder = "/"
	if len(parts) == 3 && parts[2] != "" {
		remainder += parts[2]
	}
	return parts[0], parts[1], remainder, true
}

func removePendingIntercept(session *activeSession, id uint64, pending *pendingIntercept) bool {
	session.mu.Lock()
	defer session.mu.Unlock()
	current := session.intercepts[id]
	if current != pending || !pending.done.CompareAndSwap(false, true) {
		return false
	}
	delete(session.intercepts, id)
	<-session.interceptSlots
	return true
}

func cancelFrame(session *activeSession, id uint64, reason string) protocol.Frame {
	_, metadata, body, err := protocol.EncodeMessage(protocol.Cancel{ReasonCode: 1, Reason: reason})
	if err != nil {
		panic(err)
	}
	return frameForType(session.id, session.nextID(), id, protocol.MessageInterceptCancelled, metadata, body)
}

func requestHeaders(values http.Header) []protocol.HTTPHeader {
	result := make([]protocol.HTTPHeader, 0, len(values))
	for name, items := range values {
		if hopHeader(name) {
			continue
		}
		for _, value := range items {
			result = append(result, protocol.HTTPHeader{Name: http.CanonicalHeaderKey(name), Value: value})
		}
	}
	return result
}

func writeInterceptResult(writer http.ResponseWriter, result protocol.CompleteIntercept) {
	for _, header := range result.Headers {
		if !hopHeader(header.Name) {
			writer.Header().Add(header.Name, header.Value)
		}
	}
	status := int(result.StatusCode)
	if status < 100 || status > 599 {
		status = http.StatusBadGateway
	}
	writer.WriteHeader(status)
	_, _ = writer.Write(result.Body)
}

func writeJSONError(writer http.ResponseWriter, status int, message string) {
	writer.Header().Set("Content-Type", "application/json")
	writer.WriteHeader(status)
	_ = json.NewEncoder(writer).Encode(map[string]string{"error": message})
}

func hopHeader(name string) bool {
	switch http.CanonicalHeaderKey(name) {
	case "Connection", "Keep-Alive", "Proxy-Authenticate", "Proxy-Authorization",
		"Proxy-Connection", "Te", "Trailer", "Transfer-Encoding", "Upgrade", "Content-Length":
		return true
	default:
		return false
	}
}

func (s Status) String() string {
	return fmt.Sprintf("state=%s session=%d lanes=%d/%d execute=%d intercept=%d",
		s.State, s.SessionID, s.LanesConnected, s.LaneCount, s.ExecuteActive, s.InterceptActive)
}
