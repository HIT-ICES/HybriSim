package session

import (
	"bytes"
	"context"
	"crypto/rand"
	"encoding/binary"
	"errors"
	"fmt"
	"io"
	"log/slog"
	"net"
	"net/http"
	"sort"
	"strings"
	"sync"
	"sync/atomic"
	"time"

	"hybrisim/k8sbridge/internal/executor"
	"hybrisim/k8sbridge/internal/protocol"
	"hybrisim/k8sbridge/internal/registry"
)

type State string

const (
	StateConnecting State = "connecting"
	StateRegistered State = "registered"
	StateActive     State = "active"
	StateDraining   State = "draining"
	StateFatal      State = "fatal"
	StateClosed     State = "closed"
)

type Config struct {
	MaxFrameBytes       uint32
	MaxBodyBytes        int
	MaxExecuteInflight  int
	MaxInterceptPending int
	DefaultTimeout      time.Duration
	SendBatchBytes      int
	SendBatchFrames     int
	SendBatchDelay      time.Duration
}

type Manager struct {
	config        Config
	token         []byte
	agentInstance string
	resolver      registry.Resolver
	executor      *executor.Executor
	logger        *slog.Logger

	mu      sync.RWMutex
	current *activeSession
}

type Status struct {
	AgentInstance   string `json:"agent_instance"`
	SessionID       uint64 `json:"session_id"`
	State           State  `json:"state"`
	Scenario        string `json:"scenario"`
	ClientInstance  string `json:"client_instance"`
	LanesConnected  int    `json:"lanes_connected"`
	LaneCount       uint32 `json:"lane_count"`
	ExecuteActive   int    `json:"execute_active"`
	InterceptActive int    `json:"intercept_active"`
	FatalReason     string `json:"fatal_reason,omitempty"`
}

type activeSession struct {
	manager        *Manager
	id             uint64
	client         string
	generation     uint64
	laneCount      uint32
	clientNonce    [32]byte
	agentNonce     [32]byte
	context        context.Context
	cancel         context.CancelFunc
	state          State
	scenario       string
	fatalReason    string
	manifest       protocol.RegisterManifest
	snapshot       registry.Snapshot
	routes         map[string]protocol.RouteDefinition
	lanes          map[uint32]*lane
	executeSlots   chan struct{}
	interceptSlots chan struct{}
	operations     map[uint64]*operation
	intercepts     map[uint64]*pendingIntercept
	nextMessage    atomic.Uint64
	nextIntercept  atomic.Uint64
	mu             sync.Mutex
	fatalOnce      sync.Once
}

type operation struct {
	cancel   context.CancelFunc
	terminal atomic.Bool
}

type pendingIntercept struct {
	result chan protocol.CompleteIntercept
	done   atomic.Bool
}

type lane struct {
	index     uint32
	conn      net.Conn
	outbound  chan protocol.Frame
	closed    chan struct{}
	closeOnce sync.Once
	session   *activeSession
}

func NewManager(config Config, token []byte, agentInstance string,
	resolver registry.Resolver, exec *executor.Executor, logger *slog.Logger) (*Manager, error) {
	if config.MaxFrameBytes < protocol.HeaderSize || config.MaxBodyBytes < 0 ||
		config.MaxExecuteInflight < 1 || config.MaxInterceptPending < 1 ||
		config.DefaultTimeout <= 0 || config.SendBatchBytes < protocol.HeaderSize ||
		config.SendBatchFrames < 1 || config.SendBatchDelay < 0 || len(token) < 32 ||
		agentInstance == "" || resolver == nil || exec == nil {
		return nil, fmt.Errorf("invalid session manager configuration")
	}
	if logger == nil {
		logger = slog.Default()
	}
	return &Manager{config: config, token: append([]byte(nil), token...),
		agentInstance: agentInstance, resolver: resolver, executor: exec, logger: logger}, nil
}

func (m *Manager) ServeControl(ctx context.Context, listener net.Listener) error {
	defer listener.Close()
	go func() {
		<-ctx.Done()
		_ = listener.Close()
	}()
	for {
		conn, err := listener.Accept()
		if err != nil {
			if ctx.Err() != nil || errors.Is(err, net.ErrClosed) {
				return nil
			}
			return err
		}
		go m.handleConnection(ctx, conn)
	}
}

func (m *Manager) Status() Status {
	m.mu.RLock()
	session := m.current
	m.mu.RUnlock()
	if session == nil {
		return Status{AgentInstance: m.agentInstance, State: StateClosed}
	}
	session.mu.Lock()
	defer session.mu.Unlock()
	return Status{AgentInstance: m.agentInstance, SessionID: session.id, State: session.state,
		Scenario: session.scenario, ClientInstance: session.client,
		LanesConnected: len(session.lanes), LaneCount: session.laneCount,
		ExecuteActive: len(session.operations), InterceptActive: len(session.intercepts),
		FatalReason: session.fatalReason}
}

func (m *Manager) ActiveSession() *activeSession {
	m.mu.RLock()
	defer m.mu.RUnlock()
	if m.current == nil {
		return nil
	}
	m.current.mu.Lock()
	defer m.current.mu.Unlock()
	if m.current.state != StateActive {
		return nil
	}
	return m.current
}

func (m *Manager) handleConnection(parent context.Context, conn net.Conn) {
	keep := false
	defer func() {
		if !keep {
			_ = conn.Close()
		}
	}()
	_ = conn.SetReadDeadline(time.Now().Add(10 * time.Second))
	frame, err := protocol.ReadFrame(conn, m.config.MaxFrameBytes)
	if err != nil || frame.Header.Type != protocol.MessageClientHello {
		m.logger.Warn("bridge handshake rejected", "remote", conn.RemoteAddr(), "error", err)
		return
	}
	decoded, err := protocol.DecodeMessage(frame, m.config.MaxBodyBytes)
	if err != nil {
		return
	}
	hello := decoded.(protocol.ClientHello)
	if hello.LaneCount == 0 || hello.LaneCount > 32 || hello.LaneIndex >= hello.LaneCount ||
		!protocol.ValidClientAuthTag(m.token, hello) {
		m.logger.Warn("bridge authentication rejected", "remote", conn.RemoteAddr())
		return
	}
	session, err := m.attach(parent, frame.Header.SessionID, hello)
	if err != nil {
		m.logger.Warn("bridge lane rejected", "remote", conn.RemoteAddr(), "error", err)
		return
	}
	lane := newLane(hello.LaneIndex, conn, session)
	if err := session.attachLane(lane); err != nil {
		return
	}
	keep = true
	go lane.writeLoop()
	agentHello := protocol.AgentHello{AgentInstance: m.agentInstance, AgentNonce: session.agentNonce}
	agentHello.AuthTag = protocol.AgentAuthTag(m.token, session.clientNonce, session.agentNonce,
		session.id, m.agentInstance)
	if err := session.sendOn(hello.LaneIndex, frameFor(session.id, session.nextID(), 0, agentHello)); err != nil {
		lane.close(err)
		return
	}
	_ = conn.SetReadDeadline(time.Time{})
	lane.readLoop()
}

func (m *Manager) attach(parent context.Context, requestedSession uint64,
	hello protocol.ClientHello) (*activeSession, error) {
	m.mu.Lock()
	defer m.mu.Unlock()
	if hello.LaneIndex == 0 {
		if requestedSession != 0 {
			return nil, fmt.Errorf("lane zero must start with session id zero")
		}
		if m.current != nil {
			m.current.mu.Lock()
			state := m.current.state
			m.current.mu.Unlock()
			if state != StateClosed && state != StateFatal {
				return nil, fmt.Errorf("another bridge session is already present")
			}
		}
		id, err := randomUint64()
		if err != nil {
			return nil, err
		}
		var agentNonce [32]byte
		if _, err := rand.Read(agentNonce[:]); err != nil {
			return nil, err
		}
		ctx, cancel := context.WithCancel(parent)
		session := &activeSession{manager: m, id: id, client: hello.ClientInstance,
			generation: hello.ScenarioGeneration, laneCount: hello.LaneCount,
			clientNonce: hello.ClientNonce, agentNonce: agentNonce, context: ctx, cancel: cancel,
			state: StateConnecting, lanes: make(map[uint32]*lane), routes: make(map[string]protocol.RouteDefinition),
			executeSlots:   make(chan struct{}, m.config.MaxExecuteInflight),
			interceptSlots: make(chan struct{}, m.config.MaxInterceptPending),
			operations:     make(map[uint64]*operation), intercepts: make(map[uint64]*pendingIntercept)}
		m.current = session
		return session, nil
	}
	if m.current == nil || requestedSession == 0 || m.current.id != requestedSession {
		return nil, fmt.Errorf("unknown bridge session")
	}
	session := m.current
	session.mu.Lock()
	defer session.mu.Unlock()
	if session.state != StateConnecting || session.client != hello.ClientInstance ||
		session.generation != hello.ScenarioGeneration || session.laneCount != hello.LaneCount ||
		session.clientNonce != hello.ClientNonce {
		return nil, fmt.Errorf("lane hello does not match bridge session")
	}
	return session, nil
}

func (s *activeSession) attachLane(value *lane) error {
	s.mu.Lock()
	defer s.mu.Unlock()
	if s.state != StateConnecting {
		return fmt.Errorf("session no longer accepts lanes")
	}
	if _, exists := s.lanes[value.index]; exists {
		return fmt.Errorf("duplicate lane %d", value.index)
	}
	s.lanes[value.index] = value
	return nil
}

func newLane(index uint32, conn net.Conn, session *activeSession) *lane {
	return &lane{index: index, conn: conn, outbound: make(chan protocol.Frame, 8192),
		closed: make(chan struct{}), session: session}
}

func (l *lane) readLoop() {
	for {
		frame, err := protocol.ReadFrame(l.conn, l.session.manager.config.MaxFrameBytes)
		if err != nil {
			l.close(err)
			return
		}
		if frame.Header.SessionID != l.session.id {
			l.close(fmt.Errorf("frame session id mismatch"))
			return
		}
		if err := l.session.handleFrame(l.index, frame); err != nil {
			l.session.protocolFailure(1, err.Error())
			return
		}
	}
}

func (l *lane) writeLoop() {
	config := l.session.manager.config
	for {
		select {
		case <-l.closed:
			return
		case first := <-l.outbound:
			var batch bytes.Buffer
			if err := protocol.WriteFrame(&batch, first, config.MaxFrameBytes); err != nil {
				l.close(err)
				return
			}
			frames := 1
			if config.SendBatchDelay == 0 {
			collectReady:
				for frames < config.SendBatchFrames && batch.Len() < config.SendBatchBytes {
					select {
					case frame := <-l.outbound:
						if err := protocol.WriteFrame(&batch, frame, config.MaxFrameBytes); err != nil {
							l.close(err)
							return
						}
						frames++
					default:
						break collectReady
					}
				}
				if err := writeAll(l.conn, batch.Bytes()); err != nil {
					l.close(err)
					return
				}
				continue
			}
			timer := time.NewTimer(config.SendBatchDelay)
		collect:
			for frames < config.SendBatchFrames && batch.Len() < config.SendBatchBytes {
				select {
				case frame := <-l.outbound:
					if err := protocol.WriteFrame(&batch, frame, config.MaxFrameBytes); err != nil {
						timer.Stop()
						l.close(err)
						return
					}
					frames++
				case <-timer.C:
					break collect
				case <-l.closed:
					timer.Stop()
					return
				}
			}
			if !timer.Stop() {
				select {
				case <-timer.C:
				default:
				}
			}
			if err := writeAll(l.conn, batch.Bytes()); err != nil {
				l.close(err)
				return
			}
		}
	}
}

func (l *lane) close(reason error) {
	l.closeOnce.Do(func() {
		close(l.closed)
		_ = l.conn.Close()
		l.session.laneClosed(l.index, reason)
	})
}

func (s *activeSession) laneClosed(index uint32, reason error) {
	s.mu.Lock()
	delete(s.lanes, index)
	state := s.state
	s.mu.Unlock()
	if state != StateClosed && state != StateDraining {
		s.fatal(fmt.Errorf("lane %d closed: %w", index, reason))
	}
}

func (s *activeSession) handleFrame(laneIndex uint32, frame protocol.Frame) error {
	message, err := protocol.DecodeMessage(frame, s.manager.config.MaxBodyBytes)
	if err != nil {
		return err
	}
	switch frame.Header.Type {
	case protocol.MessageRegisterManifest:
		if laneIndex != 0 {
			return fmt.Errorf("manifest must arrive on lane zero")
		}
		return s.register(message.(protocol.RegisterManifest))
	case protocol.MessageActivateSession:
		return s.activate()
	case protocol.MessageHeartbeat:
		return s.send(frameForType(s.id, s.nextID(), frame.Header.CorrelationID,
			protocol.MessageHeartbeatAck, nil, nil))
	case protocol.MessageExecuteRequest:
		return s.execute(frame.Header.CorrelationID, message.(protocol.ExecuteRequest))
	case protocol.MessageCancelExecute:
		return s.cancelExecute(frame.Header.CorrelationID, message.(protocol.Cancel))
	case protocol.MessageCompleteIntercept:
		return s.completeIntercept(frame.Header.CorrelationID, message.(protocol.CompleteIntercept))
	case protocol.MessageCancelIntercept:
		return s.cancelIntercept(frame.Header.CorrelationID, message.(protocol.Cancel))
	case protocol.MessageCancelSession:
		return s.drain()
	default:
		return fmt.Errorf("message %d is invalid from simulator", frame.Header.Type)
	}
}

func (s *activeSession) register(manifest protocol.RegisterManifest) error {
	s.mu.Lock()
	if s.state != StateConnecting || len(s.lanes) != int(s.laneCount) {
		s.mu.Unlock()
		return fmt.Errorf("manifest received before all lanes connected")
	}
	s.mu.Unlock()
	routes := make(map[string]protocol.RouteDefinition)
	for _, route := range manifest.Routes {
		if route.Service == "" {
			return fmt.Errorf("manifest route has empty service")
		}
		if _, duplicate := routes[route.Service]; duplicate {
			return fmt.Errorf("duplicate route %s", route.Service)
		}
		routes[route.Service] = route
	}
	snapshot, err := s.manager.resolver.Resolve(s.context, manifest.Targets)
	if err != nil {
		return err
	}
	s.mu.Lock()
	s.manifest = manifest
	s.scenario = manifest.ScenarioName
	s.routes = routes
	s.snapshot = snapshot
	s.state = StateRegistered
	s.mu.Unlock()

	ids := make([]int, 0, len(snapshot.Targets))
	for id := range snapshot.Targets {
		ids = append(ids, int(id))
	}
	sort.Ints(ids)
	for _, id := range ids {
		if err := s.send(frameFor(s.id, s.nextID(), uint64(id), snapshot.Targets[uint32(id)])); err != nil {
			return err
		}
	}
	s.manager.resolver.Watch(s.context, snapshot, func(err error) {
		s.sendBestEffort(frameForType(s.id, s.nextID(), 0, protocol.MessageTopologyInvalidated, nil, nil))
		s.fatal(err)
	})
	return nil
}

func (s *activeSession) activate() error {
	s.mu.Lock()
	if s.state != StateRegistered {
		s.mu.Unlock()
		return fmt.Errorf("session activation in state %s", s.state)
	}
	digest := s.snapshot.Digest
	s.state = StateActive
	s.mu.Unlock()
	return s.send(frameFor(s.id, s.nextID(), 0, protocol.SessionReady{BindingDigest: digest}))
}

func (s *activeSession) execute(id uint64, request protocol.ExecuteRequest) error {
	if id == 0 {
		return fmt.Errorf("execute correlation id is zero")
	}
	s.mu.Lock()
	if s.state != StateActive {
		s.mu.Unlock()
		return fmt.Errorf("execute received in state %s", s.state)
	}
	definition, exists := s.snapshot.Definitions[request.TargetID]
	snapshot, snapshotExists := s.snapshot.Targets[request.TargetID]
	if !exists || !snapshotExists {
		s.mu.Unlock()
		return fmt.Errorf("execute references unknown target %d", request.TargetID)
	}
	if _, duplicate := s.operations[id]; duplicate {
		s.mu.Unlock()
		return fmt.Errorf("duplicate execute id %d", id)
	}
	select {
	case s.executeSlots <- struct{}{}:
	default:
		s.mu.Unlock()
		result := protocol.ExecuteResult{StatusCode: http.StatusServiceUnavailable,
			ErrorCode: protocol.ErrorRejected, ErrorMessage: "session execute capacity reached"}
		return s.send(frameFor(s.id, s.nextID(), id, result))
	}
	operationContext, cancel := context.WithCancel(s.context)
	op := &operation{cancel: cancel}
	s.operations[id] = op
	s.mu.Unlock()

	go func() {
		result := s.manager.executor.Execute(operationContext, definition, snapshot, request)
		cancel()
		if !op.terminal.CompareAndSwap(false, true) {
			return
		}
		s.mu.Lock()
		delete(s.operations, id)
		<-s.executeSlots
		s.mu.Unlock()
		if err := s.send(frameFor(s.id, s.nextID(), id, result)); err != nil {
			s.fatal(err)
		}
	}()
	return nil
}

func (s *activeSession) cancelExecute(id uint64, cancelMessage protocol.Cancel) error {
	s.mu.Lock()
	op := s.operations[id]
	if op == nil || !op.terminal.CompareAndSwap(false, true) {
		s.mu.Unlock()
		return nil
	}
	delete(s.operations, id)
	<-s.executeSlots
	s.mu.Unlock()
	op.cancel()
	metadataType, metadata, body, err := protocol.EncodeMessage(cancelMessage)
	_ = metadataType
	if err != nil {
		return err
	}
	return s.send(frameForType(s.id, s.nextID(), id, protocol.MessageExecuteCancelled, metadata, body))
}

func (s *activeSession) completeIntercept(id uint64, result protocol.CompleteIntercept) error {
	s.mu.Lock()
	pending := s.intercepts[id]
	if pending == nil || !pending.done.CompareAndSwap(false, true) {
		s.mu.Unlock()
		return nil
	}
	delete(s.intercepts, id)
	<-s.interceptSlots
	s.mu.Unlock()
	pending.result <- result
	return nil
}

func (s *activeSession) cancelIntercept(id uint64, cancelMessage protocol.Cancel) error {
	return s.finishInterceptFailure(id, protocol.CompleteIntercept{StatusCode: http.StatusServiceUnavailable,
		ErrorCode: protocol.ErrorCancelled, Body: []byte(cancelMessage.Reason)})
}

func (s *activeSession) finishInterceptFailure(id uint64, result protocol.CompleteIntercept) error {
	s.mu.Lock()
	pending := s.intercepts[id]
	if pending == nil || !pending.done.CompareAndSwap(false, true) {
		s.mu.Unlock()
		return nil
	}
	delete(s.intercepts, id)
	<-s.interceptSlots
	s.mu.Unlock()
	pending.result <- result
	return nil
}

func (s *activeSession) drain() error {
	s.mu.Lock()
	if s.state == StateClosed {
		s.mu.Unlock()
		return nil
	}
	s.state = StateDraining
	operations := make([]*operation, 0, len(s.operations))
	for _, op := range s.operations {
		if op.terminal.CompareAndSwap(false, true) {
			operations = append(operations, op)
			<-s.executeSlots
		}
	}
	s.operations = make(map[uint64]*operation)
	intercepts := make([]*pendingIntercept, 0, len(s.intercepts))
	for _, pending := range s.intercepts {
		if pending.done.CompareAndSwap(false, true) {
			intercepts = append(intercepts, pending)
			<-s.interceptSlots
		}
	}
	s.intercepts = make(map[uint64]*pendingIntercept)
	s.mu.Unlock()
	for _, op := range operations {
		op.cancel()
	}
	for _, pending := range intercepts {
		pending.result <- protocol.CompleteIntercept{StatusCode: http.StatusServiceUnavailable,
			ErrorCode: protocol.ErrorCancelled, Body: []byte("bridge session draining")}
	}
	s.manager.executor.CloseIdleConnections()
	if err := s.send(frameForType(s.id, s.nextID(), 0, protocol.MessageSessionDrained, nil, nil)); err != nil {
		return err
	}
	s.mu.Lock()
	s.state = StateClosed
	s.mu.Unlock()
	s.cancel()
	return nil
}

func (s *activeSession) protocolFailure(code uint16, message string) {
	s.sendBestEffort(frameFor(s.id, s.nextID(), 0, protocol.ProtocolError{Code: code, Message: message}))
	s.fatal(errors.New(message))
}

func (s *activeSession) fatal(reason error) {
	s.fatalOnce.Do(func() {
		s.mu.Lock()
		s.state = StateFatal
		s.fatalReason = reason.Error()
		s.mu.Unlock()
		s.manager.logger.Error("bridge session failed", "session", s.id, "error", reason)
		s.cancel()
		_ = s.drainAfterFatal()
	})
}

func (s *activeSession) drainAfterFatal() error {
	s.mu.Lock()
	operations := make([]*operation, 0, len(s.operations))
	for _, op := range s.operations {
		if op.terminal.CompareAndSwap(false, true) {
			operations = append(operations, op)
			<-s.executeSlots
		}
	}
	s.operations = make(map[uint64]*operation)
	intercepts := make([]*pendingIntercept, 0, len(s.intercepts))
	for _, pending := range s.intercepts {
		if pending.done.CompareAndSwap(false, true) {
			intercepts = append(intercepts, pending)
			<-s.interceptSlots
		}
	}
	s.intercepts = make(map[uint64]*pendingIntercept)
	s.mu.Unlock()
	for _, op := range operations {
		op.cancel()
	}
	for _, pending := range intercepts {
		pending.result <- protocol.CompleteIntercept{StatusCode: http.StatusServiceUnavailable,
			ErrorCode: protocol.ErrorInternal, Body: []byte("bridge session failed")}
	}
	s.manager.executor.CloseIdleConnections()
	return nil
}

func (s *activeSession) send(frame protocol.Frame) error {
	s.mu.Lock()
	if len(s.lanes) == 0 {
		s.mu.Unlock()
		return fmt.Errorf("bridge session has no connected lanes")
	}
	index := uint32(frame.Header.CorrelationID % uint64(s.laneCount))
	lane := s.lanes[index]
	if lane == nil {
		lane = s.lanes[0]
	}
	s.mu.Unlock()
	if lane == nil {
		return fmt.Errorf("bridge lane unavailable")
	}
	select {
	case lane.outbound <- frame:
		return nil
	case <-lane.closed:
		return fmt.Errorf("bridge lane closed")
	case <-s.context.Done():
		return s.context.Err()
	default:
		return fmt.Errorf("bridge lane outbound queue full")
	}
}

func (s *activeSession) sendOn(index uint32, frame protocol.Frame) error {
	s.mu.Lock()
	lane := s.lanes[index]
	s.mu.Unlock()
	if lane == nil {
		return fmt.Errorf("bridge lane %d unavailable", index)
	}
	select {
	case lane.outbound <- frame:
		return nil
	case <-lane.closed:
		return fmt.Errorf("bridge lane closed")
	}
}

func (s *activeSession) sendBestEffort(frame protocol.Frame) {
	_ = s.send(frame)
}

func (s *activeSession) nextID() uint64 {
	return s.nextMessage.Add(1)
}

func frameFor(sessionID, messageID, correlationID uint64, message any) protocol.Frame {
	typ, metadata, body, err := protocol.EncodeMessage(message)
	if err != nil {
		panic(err)
	}
	return frameForType(sessionID, messageID, correlationID, typ, metadata, body)
}

func frameForType(sessionID, messageID, correlationID uint64, typ protocol.MessageType,
	metadata, body []byte) protocol.Frame {
	return protocol.Frame{Header: protocol.Header{Type: typ, SessionID: sessionID,
		MessageID: messageID, CorrelationID: correlationID}, Metadata: metadata, Body: body}
}

func randomUint64() (uint64, error) {
	var value [8]byte
	if _, err := rand.Read(value[:]); err != nil {
		return 0, err
	}
	result := binary.BigEndian.Uint64(value[:])
	if result == 0 {
		result = 1
	}
	return result, nil
}

func writeAll(writer io.Writer, value []byte) error {
	for len(value) > 0 {
		count, err := writer.Write(value)
		if err != nil {
			return err
		}
		if count <= 0 || count > len(value) {
			return io.ErrShortWrite
		}
		value = value[count:]
	}
	return nil
}

func remoteIP(address string) (string, error) {
	host, _, err := net.SplitHostPort(address)
	if err != nil {
		return "", err
	}
	parsed := net.ParseIP(strings.Trim(host, "[]"))
	if parsed == nil {
		return "", fmt.Errorf("invalid remote IP %q", host)
	}
	return parsed.String(), nil
}
