package protocol

import (
	"crypto/hmac"
	"crypto/sha256"
	"encoding/binary"
)

const (
	clientAuthDomain = "hybrisim-bridge-client-hello-v1\x00"
	agentAuthDomain  = "hybrisim-bridge-agent-hello-v1\x00"
)

func ClientAuthTag(token []byte, hello ClientHello) [32]byte {
	mac := hmac.New(sha256.New, token)
	_, _ = mac.Write([]byte(clientAuthDomain))
	writeAuthString(mac, hello.ClientInstance)
	writeAuthUint64(mac, hello.ScenarioGeneration)
	writeAuthUint32(mac, hello.LaneIndex)
	writeAuthUint32(mac, hello.LaneCount)
	_, _ = mac.Write(hello.ClientNonce[:])
	var result [32]byte
	copy(result[:], mac.Sum(nil))
	return result
}

func ValidClientAuthTag(token []byte, hello ClientHello) bool {
	want := ClientAuthTag(token, hello)
	return hmac.Equal(want[:], hello.AuthTag[:])
}

func AgentAuthTag(token []byte, clientNonce, agentNonce [32]byte,
	sessionID uint64, agentInstance string) [32]byte {
	mac := hmac.New(sha256.New, token)
	_, _ = mac.Write([]byte(agentAuthDomain))
	_, _ = mac.Write(clientNonce[:])
	_, _ = mac.Write(agentNonce[:])
	writeAuthUint64(mac, sessionID)
	writeAuthString(mac, agentInstance)
	var result [32]byte
	copy(result[:], mac.Sum(nil))
	return result
}

func writeAuthString(mac interface{ Write([]byte) (int, error) }, value string) {
	writeAuthUint32(mac, uint32(len(value)))
	_, _ = mac.Write([]byte(value))
}

func writeAuthUint32(mac interface{ Write([]byte) (int, error) }, value uint32) {
	var data [4]byte
	binary.BigEndian.PutUint32(data[:], value)
	_, _ = mac.Write(data[:])
}

func writeAuthUint64(mac interface{ Write([]byte) (int, error) }, value uint64) {
	var data [8]byte
	binary.BigEndian.PutUint64(data[:], value)
	_, _ = mac.Write(data[:])
}
