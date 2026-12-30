package protocol

import "time"

const (
	Magic      uint32 = 0x48425247 // HBRG
	Major      uint16 = 1
	HeaderSize        = 48
)

type MessageType uint16

const (
	MessageClientHello         MessageType = 1
	MessageAgentHello          MessageType = 2
	MessageRegisterManifest    MessageType = 3
	MessageTargetSnapshot      MessageType = 4
	MessageActivateSession     MessageType = 5
	MessageSessionReady        MessageType = 6
	MessageHeartbeat           MessageType = 7
	MessageHeartbeatAck        MessageType = 8
	MessageCreditUpdate        MessageType = 9
	MessageCancelSession       MessageType = 10
	MessageSessionDrained      MessageType = 11
	MessageProtocolError       MessageType = 12
	MessageTopologyInvalidated MessageType = 13
	MessageExecuteRequest      MessageType = 20
	MessageExecuteResult       MessageType = 21
	MessageCancelExecute       MessageType = 22
	MessageExecuteCancelled    MessageType = 23
	MessageInterceptRequest    MessageType = 24
	MessageCompleteIntercept   MessageType = 25
	MessageCancelIntercept     MessageType = 26
	MessageInterceptCancelled  MessageType = 27
	MessageDiagnosticsSnapshot MessageType = 28
)

type ErrorCode uint16

const (
	ErrorNone ErrorCode = iota
	ErrorTimeout
	ErrorRejected
	ErrorCancelled
	ErrorConnect
	ErrorProtocol
	ErrorBodyTooLarge
	ErrorTopology
	ErrorInternal
)

func (m MessageType) Valid() bool {
	switch m {
	case MessageClientHello, MessageAgentHello, MessageRegisterManifest,
		MessageTargetSnapshot, MessageActivateSession, MessageSessionReady,
		MessageHeartbeat, MessageHeartbeatAck, MessageCreditUpdate,
		MessageCancelSession, MessageSessionDrained, MessageProtocolError,
		MessageTopologyInvalidated, MessageExecuteRequest, MessageExecuteResult,
		MessageCancelExecute, MessageExecuteCancelled, MessageInterceptRequest,
		MessageCompleteIntercept, MessageCancelIntercept, MessageInterceptCancelled,
		MessageDiagnosticsSnapshot:
		return true
	default:
		return false
	}
}

type Header struct {
	Type          MessageType
	Flags         uint32
	MetadataBytes uint32
	BodyBytes     uint32
	SessionID     uint64
	MessageID     uint64
	CorrelationID uint64
}

type Frame struct {
	Header   Header
	Metadata []byte
	Body     []byte
}

type HTTPHeader struct {
	Name  string
	Value string
}

type TargetDefinition struct {
	ID               uint32
	Namespace        string
	Service          string
	PortName         string
	ExpectedReplicas uint32
}

type RouteDefinition struct {
	Service  string
	TargetID uint32 // zero denotes a simulated-only target
}

type Endpoint struct {
	PodUID  string
	PodName string
	PodIP   string
	Port    uint32
	Node    string
}

type ClientHello struct {
	ClientInstance     string
	ScenarioGeneration uint64
	LaneIndex          uint32
	LaneCount          uint32
	ClientNonce        [32]byte
	AuthTag            [32]byte
}

type AgentHello struct {
	AgentInstance string
	AgentNonce    [32]byte
	AuthTag       [32]byte
}

type RegisterManifest struct {
	ScenarioName string
	Targets      []TargetDefinition
	Routes       []RouteDefinition
}

type TargetSnapshot struct {
	TargetID          uint32
	BindingGeneration uint64
	Endpoints         []Endpoint
}

type SessionReady struct {
	BindingDigest string
}

type ExecuteRequest struct {
	TargetID          uint32
	LogicalReplica    uint32
	BindingGeneration uint64
	SimulationRequest uint64
	Timeout           time.Duration
	Method            string
	Path              string
	Headers           []HTTPHeader
	Body              []byte
}

type ExecuteResult struct {
	StatusCode       uint32
	ErrorCode        ErrorCode
	ErrorMessage     string
	Headers          []HTTPHeader
	QueueDuration    time.Duration
	ConnectDuration  time.Duration
	TransferDuration time.Duration
	Body             []byte
}

type InterceptRequest struct {
	CallerService  string
	CallerPodUID   string
	CallerPodIP    string
	TargetService  string
	LogicalReplica uint32
	Timeout        time.Duration
	Method         string
	Path           string
	Headers        []HTTPHeader
	Body           []byte
}

type CompleteIntercept struct {
	StatusCode uint32
	ErrorCode  ErrorCode
	Headers    []HTTPHeader
	Body       []byte
}

type Cancel struct {
	ReasonCode uint16
	Reason     string
}

type ProtocolError struct {
	Code    uint16
	Message string
}
