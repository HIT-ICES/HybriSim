package protocol

import (
	"encoding/binary"
	"errors"
	"fmt"
	"io"
)

var (
	ErrInvalidMagic   = errors.New("bridge protocol: invalid magic")
	ErrInvalidVersion = errors.New("bridge protocol: unsupported major version")
	ErrInvalidType    = errors.New("bridge protocol: invalid message type")
	ErrInvalidFrame   = errors.New("bridge protocol: invalid frame")
)

func WriteFrame(w io.Writer, frame Frame, maxFrameBytes uint32) error {
	metadataLen := len(frame.Metadata)
	bodyLen := len(frame.Body)
	if metadataLen > int(^uint32(0)) || bodyLen > int(^uint32(0)) {
		return fmt.Errorf("%w: field exceeds u32", ErrInvalidFrame)
	}
	total := uint64(HeaderSize) + uint64(metadataLen) + uint64(bodyLen)
	if maxFrameBytes < HeaderSize || total > uint64(maxFrameBytes) {
		return fmt.Errorf("%w: %d bytes exceeds limit %d", ErrInvalidFrame, total, maxFrameBytes)
	}
	if !frame.Header.Type.Valid() {
		return ErrInvalidType
	}

	header := make([]byte, HeaderSize)
	binary.BigEndian.PutUint32(header[0:4], Magic)
	binary.BigEndian.PutUint16(header[4:6], Major)
	binary.BigEndian.PutUint16(header[6:8], uint16(frame.Header.Type))
	binary.BigEndian.PutUint32(header[8:12], frame.Header.Flags)
	binary.BigEndian.PutUint32(header[12:16], uint32(metadataLen))
	binary.BigEndian.PutUint32(header[16:20], uint32(bodyLen))
	binary.BigEndian.PutUint32(header[20:24], 0)
	binary.BigEndian.PutUint64(header[24:32], frame.Header.SessionID)
	binary.BigEndian.PutUint64(header[32:40], frame.Header.MessageID)
	binary.BigEndian.PutUint64(header[40:48], frame.Header.CorrelationID)

	if err := writeAll(w, header); err != nil {
		return err
	}
	if err := writeAll(w, frame.Metadata); err != nil {
		return err
	}
	return writeAll(w, frame.Body)
}

func ReadFrame(r io.Reader, maxFrameBytes uint32) (Frame, error) {
	var frame Frame
	header := make([]byte, HeaderSize)
	if _, err := io.ReadFull(r, header); err != nil {
		return frame, err
	}
	if binary.BigEndian.Uint32(header[0:4]) != Magic {
		return frame, ErrInvalidMagic
	}
	if binary.BigEndian.Uint16(header[4:6]) != Major {
		return frame, ErrInvalidVersion
	}
	typ := MessageType(binary.BigEndian.Uint16(header[6:8]))
	if !typ.Valid() {
		return frame, ErrInvalidType
	}
	if binary.BigEndian.Uint32(header[20:24]) != 0 {
		return frame, fmt.Errorf("%w: reserved field is non-zero", ErrInvalidFrame)
	}

	metadataLen := binary.BigEndian.Uint32(header[12:16])
	bodyLen := binary.BigEndian.Uint32(header[16:20])
	total := uint64(HeaderSize) + uint64(metadataLen) + uint64(bodyLen)
	if maxFrameBytes < HeaderSize || total > uint64(maxFrameBytes) {
		return frame, fmt.Errorf("%w: %d bytes exceeds limit %d", ErrInvalidFrame, total, maxFrameBytes)
	}

	frame.Header = Header{
		Type:          typ,
		Flags:         binary.BigEndian.Uint32(header[8:12]),
		MetadataBytes: metadataLen,
		BodyBytes:     bodyLen,
		SessionID:     binary.BigEndian.Uint64(header[24:32]),
		MessageID:     binary.BigEndian.Uint64(header[32:40]),
		CorrelationID: binary.BigEndian.Uint64(header[40:48]),
	}
	frame.Metadata = make([]byte, int(metadataLen))
	frame.Body = make([]byte, int(bodyLen))
	if _, err := io.ReadFull(r, frame.Metadata); err != nil {
		return Frame{}, err
	}
	if _, err := io.ReadFull(r, frame.Body); err != nil {
		return Frame{}, err
	}
	return frame, nil
}

func writeAll(w io.Writer, value []byte) error {
	for len(value) != 0 {
		n, err := w.Write(value)
		if err != nil {
			return err
		}
		if n <= 0 || n > len(value) {
			return io.ErrShortWrite
		}
		value = value[n:]
	}
	return nil
}
