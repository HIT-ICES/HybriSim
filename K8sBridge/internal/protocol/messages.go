package protocol

import (
	"fmt"
	"time"
)

func EncodeMessage(message any) (MessageType, []byte, []byte, error) {
	var e encoder
	var body []byte
	switch value := message.(type) {
	case ClientHello:
		if err := e.str(value.ClientInstance); err != nil {
			return 0, nil, nil, err
		}
		e.u64(value.ScenarioGeneration)
		e.u32(value.LaneIndex)
		e.u32(value.LaneCount)
		e.fixed(value.ClientNonce)
		e.fixed(value.AuthTag)
		return MessageClientHello, e.data, nil, nil
	case AgentHello:
		if err := e.str(value.AgentInstance); err != nil {
			return 0, nil, nil, err
		}
		e.fixed(value.AgentNonce)
		e.fixed(value.AuthTag)
		return MessageAgentHello, e.data, nil, nil
	case RegisterManifest:
		if err := e.str(value.ScenarioName); err != nil {
			return 0, nil, nil, err
		}
		if len(value.Targets) > maxListItems || len(value.Routes) > maxListItems {
			return 0, nil, nil, fmt.Errorf("bridge protocol: manifest list too large")
		}
		e.u32(uint32(len(value.Targets)))
		for _, target := range value.Targets {
			e.u32(target.ID)
			if err := e.str(target.Namespace); err != nil {
				return 0, nil, nil, err
			}
			if err := e.str(target.Service); err != nil {
				return 0, nil, nil, err
			}
			if err := e.str(target.PortName); err != nil {
				return 0, nil, nil, err
			}
			e.u32(target.ExpectedReplicas)
		}
		e.u32(uint32(len(value.Routes)))
		for _, route := range value.Routes {
			if err := e.str(route.Service); err != nil {
				return 0, nil, nil, err
			}
			e.u32(route.TargetID)
		}
		return MessageRegisterManifest, e.data, nil, nil
	case TargetSnapshot:
		e.u32(value.TargetID)
		e.u64(value.BindingGeneration)
		if len(value.Endpoints) > maxListItems {
			return 0, nil, nil, fmt.Errorf("bridge protocol: endpoint list too large")
		}
		e.u32(uint32(len(value.Endpoints)))
		for _, endpoint := range value.Endpoints {
			for _, text := range []string{endpoint.PodUID, endpoint.PodName, endpoint.PodIP} {
				if err := e.str(text); err != nil {
					return 0, nil, nil, err
				}
			}
			e.u32(endpoint.Port)
			if err := e.str(endpoint.Node); err != nil {
				return 0, nil, nil, err
			}
		}
		return MessageTargetSnapshot, e.data, nil, nil
	case SessionReady:
		if err := e.str(value.BindingDigest); err != nil {
			return 0, nil, nil, err
		}
		return MessageSessionReady, e.data, nil, nil
	case ExecuteRequest:
		e.u32(value.TargetID)
		e.u32(value.LogicalReplica)
		e.u64(value.BindingGeneration)
		e.u64(value.SimulationRequest)
		if err := e.duration(value.Timeout); err != nil {
			return 0, nil, nil, err
		}
		if err := e.str(value.Method); err != nil {
			return 0, nil, nil, err
		}
		if err := e.str(value.Path); err != nil {
			return 0, nil, nil, err
		}
		if err := e.headers(value.Headers); err != nil {
			return 0, nil, nil, err
		}
		body = value.Body
		return MessageExecuteRequest, e.data, body, nil
	case ExecuteResult:
		e.u32(value.StatusCode)
		e.u16(uint16(value.ErrorCode))
		if err := e.str(value.ErrorMessage); err != nil {
			return 0, nil, nil, err
		}
		if err := e.headers(value.Headers); err != nil {
			return 0, nil, nil, err
		}
		for _, duration := range []time.Duration{
			value.QueueDuration, value.ConnectDuration, value.TransferDuration,
		} {
			if err := e.duration(duration); err != nil {
				return 0, nil, nil, err
			}
		}
		body = value.Body
		return MessageExecuteResult, e.data, body, nil
	case InterceptRequest:
		for _, text := range []string{value.CallerService, value.CallerPodUID, value.CallerPodIP,
			value.TargetService} {
			if err := e.str(text); err != nil {
				return 0, nil, nil, err
			}
		}
		e.u32(value.LogicalReplica)
		if err := e.duration(value.Timeout); err != nil {
			return 0, nil, nil, err
		}
		if err := e.str(value.Method); err != nil {
			return 0, nil, nil, err
		}
		if err := e.str(value.Path); err != nil {
			return 0, nil, nil, err
		}
		if err := e.headers(value.Headers); err != nil {
			return 0, nil, nil, err
		}
		body = value.Body
		return MessageInterceptRequest, e.data, body, nil
	case CompleteIntercept:
		e.u32(value.StatusCode)
		e.u16(uint16(value.ErrorCode))
		if err := e.headers(value.Headers); err != nil {
			return 0, nil, nil, err
		}
		body = value.Body
		return MessageCompleteIntercept, e.data, body, nil
	case Cancel:
		e.u16(value.ReasonCode)
		if err := e.str(value.Reason); err != nil {
			return 0, nil, nil, err
		}
		return 0, e.data, nil, nil
	case ProtocolError:
		e.u16(value.Code)
		if err := e.str(value.Message); err != nil {
			return 0, nil, nil, err
		}
		return MessageProtocolError, e.data, nil, nil
	default:
		return 0, nil, nil, fmt.Errorf("bridge protocol: unsupported message %T", message)
	}
}

func DecodeMessage(frame Frame, maxBodyBytes int) (any, error) {
	if len(frame.Body) > maxBodyBytes {
		return nil, fmt.Errorf("bridge protocol: body exceeds configured limit")
	}
	d := decoder{data: frame.Metadata}
	var result any
	var err error
	switch frame.Header.Type {
	case MessageClientHello:
		var value ClientHello
		value.ClientInstance, err = d.str()
		if err == nil {
			value.ScenarioGeneration, err = d.u64()
		}
		if err == nil {
			value.LaneIndex, err = d.u32()
		}
		if err == nil {
			value.LaneCount, err = d.u32()
		}
		if err == nil {
			value.ClientNonce, err = d.fixed()
		}
		if err == nil {
			value.AuthTag, err = d.fixed()
		}
		result = value
	case MessageAgentHello:
		var value AgentHello
		value.AgentInstance, err = d.str()
		if err == nil {
			value.AgentNonce, err = d.fixed()
		}
		if err == nil {
			value.AuthTag, err = d.fixed()
		}
		result = value
	case MessageRegisterManifest:
		result, err = decodeManifest(&d)
	case MessageTargetSnapshot:
		result, err = decodeSnapshot(&d)
	case MessageActivateSession, MessageHeartbeat, MessageHeartbeatAck,
		MessageCancelSession, MessageSessionDrained, MessageTopologyInvalidated,
		MessageDiagnosticsSnapshot, MessageCreditUpdate:
		result = struct{}{}
	case MessageSessionReady:
		var value SessionReady
		value.BindingDigest, err = d.str()
		result = value
	case MessageExecuteRequest:
		result, err = decodeExecuteRequest(&d, frame.Body)
	case MessageExecuteResult:
		result, err = decodeExecuteResult(&d, frame.Body)
	case MessageInterceptRequest:
		result, err = decodeInterceptRequest(&d, frame.Body)
	case MessageCompleteIntercept:
		result, err = decodeCompleteIntercept(&d, frame.Body)
	case MessageCancelExecute, MessageExecuteCancelled,
		MessageCancelIntercept, MessageInterceptCancelled:
		var value Cancel
		value.ReasonCode, err = d.u16()
		if err == nil {
			value.Reason, err = d.str()
		}
		result = value
	case MessageProtocolError:
		var value ProtocolError
		value.Code, err = d.u16()
		if err == nil {
			value.Message, err = d.str()
		}
		result = value
	default:
		return nil, ErrInvalidType
	}
	if err != nil {
		return nil, err
	}
	if err := d.done(); err != nil {
		return nil, err
	}
	return result, nil
}

func decodeManifest(d *decoder) (RegisterManifest, error) {
	var value RegisterManifest
	var err error
	value.ScenarioName, err = d.str()
	if err != nil {
		return value, err
	}
	targetCount, err := d.u32()
	if err != nil || targetCount > maxListItems {
		return value, fmt.Errorf("bridge protocol: invalid target count")
	}
	value.Targets = make([]TargetDefinition, 0, int(targetCount))
	for range targetCount {
		var target TargetDefinition
		target.ID, err = d.u32()
		if err == nil {
			target.Namespace, err = d.str()
		}
		if err == nil {
			target.Service, err = d.str()
		}
		if err == nil {
			target.PortName, err = d.str()
		}
		if err == nil {
			target.ExpectedReplicas, err = d.u32()
		}
		if err != nil {
			return value, err
		}
		value.Targets = append(value.Targets, target)
	}
	routeCount, err := d.u32()
	if err != nil || routeCount > maxListItems {
		return value, fmt.Errorf("bridge protocol: invalid route count")
	}
	value.Routes = make([]RouteDefinition, 0, int(routeCount))
	for range routeCount {
		service, readErr := d.str()
		if readErr != nil {
			return value, readErr
		}
		targetID, readErr := d.u32()
		if readErr != nil {
			return value, readErr
		}
		value.Routes = append(value.Routes, RouteDefinition{Service: service, TargetID: targetID})
	}
	return value, nil
}

func decodeSnapshot(d *decoder) (TargetSnapshot, error) {
	var value TargetSnapshot
	var err error
	value.TargetID, err = d.u32()
	if err == nil {
		value.BindingGeneration, err = d.u64()
	}
	if err != nil {
		return value, err
	}
	count, err := d.u32()
	if err != nil || count > maxListItems {
		return value, fmt.Errorf("bridge protocol: invalid endpoint count")
	}
	value.Endpoints = make([]Endpoint, 0, int(count))
	for range count {
		var endpoint Endpoint
		endpoint.PodUID, err = d.str()
		if err == nil {
			endpoint.PodName, err = d.str()
		}
		if err == nil {
			endpoint.PodIP, err = d.str()
		}
		if err == nil {
			endpoint.Port, err = d.u32()
		}
		if err == nil {
			endpoint.Node, err = d.str()
		}
		if err != nil {
			return value, err
		}
		value.Endpoints = append(value.Endpoints, endpoint)
	}
	return value, nil
}

func decodeExecuteRequest(d *decoder, body []byte) (ExecuteRequest, error) {
	var value ExecuteRequest
	var err error
	value.TargetID, err = d.u32()
	if err == nil {
		value.LogicalReplica, err = d.u32()
	}
	if err == nil {
		value.BindingGeneration, err = d.u64()
	}
	if err == nil {
		value.SimulationRequest, err = d.u64()
	}
	if err == nil {
		value.Timeout, err = d.duration()
	}
	if err == nil {
		value.Method, err = d.str()
	}
	if err == nil {
		value.Path, err = d.str()
	}
	if err == nil {
		value.Headers, err = d.headers()
	}
	value.Body = append([]byte(nil), body...)
	return value, err
}

func decodeExecuteResult(d *decoder, body []byte) (ExecuteResult, error) {
	var value ExecuteResult
	var err error
	value.StatusCode, err = d.u32()
	if err == nil {
		var errorCode uint16
		errorCode, err = d.u16()
		value.ErrorCode = ErrorCode(errorCode)
	}
	if err == nil {
		value.ErrorMessage, err = d.str()
	}
	if err == nil {
		value.Headers, err = d.headers()
	}
	if err == nil {
		value.QueueDuration, err = d.duration()
	}
	if err == nil {
		value.ConnectDuration, err = d.duration()
	}
	if err == nil {
		value.TransferDuration, err = d.duration()
	}
	value.Body = append([]byte(nil), body...)
	return value, err
}

func decodeInterceptRequest(d *decoder, body []byte) (InterceptRequest, error) {
	var value InterceptRequest
	var err error
	value.CallerService, err = d.str()
	if err == nil {
		value.CallerPodUID, err = d.str()
	}
	if err == nil {
		value.CallerPodIP, err = d.str()
	}
	if err == nil {
		value.TargetService, err = d.str()
	}
	if err == nil {
		value.LogicalReplica, err = d.u32()
	}
	if err == nil {
		value.Timeout, err = d.duration()
	}
	if err == nil {
		value.Method, err = d.str()
	}
	if err == nil {
		value.Path, err = d.str()
	}
	if err == nil {
		value.Headers, err = d.headers()
	}
	value.Body = append([]byte(nil), body...)
	return value, err
}

func decodeCompleteIntercept(d *decoder, body []byte) (CompleteIntercept, error) {
	var value CompleteIntercept
	var err error
	value.StatusCode, err = d.u32()
	if err == nil {
		var errorCode uint16
		errorCode, err = d.u16()
		value.ErrorCode = ErrorCode(errorCode)
	}
	if err == nil {
		value.Headers, err = d.headers()
	}
	value.Body = append([]byte(nil), body...)
	return value, err
}
