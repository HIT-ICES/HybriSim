package protocol

import (
	"encoding/binary"
	"fmt"
	"math"
	"time"
	"unicode/utf8"
)

const (
	maxStringBytes = 1 << 20
	maxListItems   = 1 << 16
)

type encoder struct {
	data []byte
}

func (e *encoder) u8(v uint8)       { e.data = append(e.data, v) }
func (e *encoder) u16(v uint16)     { e.data = binary.BigEndian.AppendUint16(e.data, v) }
func (e *encoder) u32(v uint32)     { e.data = binary.BigEndian.AppendUint32(e.data, v) }
func (e *encoder) u64(v uint64)     { e.data = binary.BigEndian.AppendUint64(e.data, v) }
func (e *encoder) fixed(v [32]byte) { e.data = append(e.data, v[:]...) }

func (e *encoder) bytes(v []byte) error {
	if len(v) > math.MaxUint32 {
		return fmt.Errorf("bridge protocol: byte field too large")
	}
	e.u32(uint32(len(v)))
	e.data = append(e.data, v...)
	return nil
}

func (e *encoder) str(v string) error {
	if !utf8.ValidString(v) || len(v) > maxStringBytes {
		return fmt.Errorf("bridge protocol: invalid or oversized UTF-8 string")
	}
	return e.bytes([]byte(v))
}

func (e *encoder) duration(v time.Duration) error {
	if v < 0 {
		return fmt.Errorf("bridge protocol: negative duration")
	}
	e.u64(uint64(v))
	return nil
}

func (e *encoder) headers(values []HTTPHeader) error {
	if len(values) > maxListItems {
		return fmt.Errorf("bridge protocol: too many headers")
	}
	e.u32(uint32(len(values)))
	for _, value := range values {
		if err := e.str(value.Name); err != nil {
			return err
		}
		if err := e.str(value.Value); err != nil {
			return err
		}
	}
	return nil
}

type decoder struct {
	data []byte
	pos  int
}

func (d *decoder) take(n int) ([]byte, error) {
	if n < 0 || d.pos > len(d.data)-n {
		return nil, fmt.Errorf("bridge protocol: truncated metadata")
	}
	out := d.data[d.pos : d.pos+n]
	d.pos += n
	return out, nil
}

func (d *decoder) u8() (uint8, error) {
	v, err := d.take(1)
	if err != nil {
		return 0, err
	}
	return v[0], nil
}

func (d *decoder) u16() (uint16, error) {
	v, err := d.take(2)
	if err != nil {
		return 0, err
	}
	return binary.BigEndian.Uint16(v), nil
}

func (d *decoder) u32() (uint32, error) {
	v, err := d.take(4)
	if err != nil {
		return 0, err
	}
	return binary.BigEndian.Uint32(v), nil
}

func (d *decoder) u64() (uint64, error) {
	v, err := d.take(8)
	if err != nil {
		return 0, err
	}
	return binary.BigEndian.Uint64(v), nil
}

func (d *decoder) fixed() ([32]byte, error) {
	var out [32]byte
	v, err := d.take(len(out))
	if err != nil {
		return out, err
	}
	copy(out[:], v)
	return out, nil
}

func (d *decoder) bytes(max int) ([]byte, error) {
	n, err := d.u32()
	if err != nil {
		return nil, err
	}
	if uint64(n) > uint64(max) {
		return nil, fmt.Errorf("bridge protocol: byte field exceeds limit")
	}
	return d.take(int(n))
}

func (d *decoder) str() (string, error) {
	v, err := d.bytes(maxStringBytes)
	if err != nil {
		return "", err
	}
	if !utf8.Valid(v) {
		return "", fmt.Errorf("bridge protocol: invalid UTF-8")
	}
	return string(v), nil
}

func (d *decoder) duration() (time.Duration, error) {
	v, err := d.u64()
	if err != nil {
		return 0, err
	}
	if v > math.MaxInt64 {
		return 0, fmt.Errorf("bridge protocol: duration overflow")
	}
	return time.Duration(v), nil
}

func (d *decoder) headers() ([]HTTPHeader, error) {
	n, err := d.u32()
	if err != nil {
		return nil, err
	}
	if n > maxListItems {
		return nil, fmt.Errorf("bridge protocol: too many headers")
	}
	out := make([]HTTPHeader, 0, int(n))
	for range n {
		name, err := d.str()
		if err != nil {
			return nil, err
		}
		value, err := d.str()
		if err != nil {
			return nil, err
		}
		out = append(out, HTTPHeader{Name: name, Value: value})
	}
	return out, nil
}

func (d *decoder) done() error {
	if d.pos != len(d.data) {
		return fmt.Errorf("bridge protocol: trailing metadata bytes")
	}
	return nil
}
