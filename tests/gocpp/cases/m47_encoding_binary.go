// contributor: zenobiatranoss
package main

import (
	"bytes"
	"encoding/binary"
	"fmt"
)

func main() {
	buf := new(bytes.Buffer)
	_ = binary.Write(buf, binary.LittleEndian, uint16(0x0102))
	b := buf.Bytes()
	fmt.Println(len(b), b[0], b[1])
	var v uint16
	_ = binary.Read(bytes.NewReader(b), binary.LittleEndian, &v)
	fmt.Println(v)
}
