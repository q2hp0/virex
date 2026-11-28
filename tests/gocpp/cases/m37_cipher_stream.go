// contributor: zenobiatranoss
package main

import (
	"bytes"
	"crypto/aes"
	"crypto/cipher"
	"errors"
	"fmt"
	"io"
)

func main() {
	key := []byte("0123456789abcdef")
	iv := []byte("abcdefghijklmnop")
	block, err := aes.NewCipher(key)
	fmt.Println("cipher", err)
	plain := []byte("attack at dawn, and more text to cross blocks")
	ref := make([]byte, len(plain))
	cipher.NewCTR(block, iv).XORKeyStream(ref, plain)

	// the go api is a plain struct: &cipher.StreamWriter{S:..., W:...}.
	var enc bytes.Buffer
	w := &cipher.StreamWriter{S: cipher.NewCTR(block, iv), W: &enc}
	n, err := w.Write(plain[:10])
	fmt.Println("w1", n, err, enc.Len())
	n, err = w.Write(plain[10:])
	fmt.Println("w2", n, err, enc.Len())
	fmt.Println("close", w.Close())
	fmt.Println("match", bytes.Equal(enc.Bytes(), ref))

	// pointer reader literal and io.ReadAll.
	r := &cipher.StreamReader{R: bytes.NewBuffer(enc.Bytes()), S: cipher.NewCTR(block, iv)}
	out, err := io.ReadAll(r)
	fmt.Println("read all", string(out), err, bytes.Equal(out, plain))

	// value reader literal: small reads preserve the underlying n and err.
	r2 := cipher.StreamReader{S: cipher.NewCTR(block, iv), R: bytes.NewBuffer(enc.Bytes())}
	buf := make([]byte, 7)
	var all []byte
	for i := 0; i < 10; i++ {
		n, err := r2.Read(buf)
		all = append(all, buf[:n]...)
		fmt.Println("read", i, n, err)
		if err != nil {
			break
		}
	}
	fmt.Println("small", bytes.Equal(all, plain))

	// value writer literal with the exported Err field, fmt and io.WriteString.
	sentinel := errors.New("sentinel")
	var f bytes.Buffer
	fw := cipher.StreamWriter{W: &f, S: cipher.NewCTR(block, iv), Err: sentinel}
	fmt.Fprintf(fw, "%d-%s", 7, "z")
	io.WriteString(fw, "!")
	fmt.Println("err field", fw.Err == sentinel, fw.S != nil)
	fr := cipher.StreamReader{R: bytes.NewBuffer(f.Bytes()), S: cipher.NewCTR(block, iv)}
	text, err := io.ReadAll(fr)
	fmt.Println("fmt", string(text), err)

	// unkeyed literals follow the declaration order S,R and S,W,Err.
	var raw bytes.Buffer
	rw := cipher.StreamWriter{cipher.NewCTR(block, iv), &raw, nil}
	io.WriteString(rw, "unkeyed")
	rr := cipher.StreamReader{cipher.NewCTR(block, iv), bytes.NewBuffer(raw.Bytes())}
	got, err := io.ReadAll(rr)
	fmt.Println("unkeyed", string(got), err)

	// io.Copy accepts both value and pointer handles.
	var copied bytes.Buffer
	cr := cipher.StreamReader{R: bytes.NewBuffer(enc.Bytes()), S: cipher.NewCTR(block, iv)}
	cn, err := io.Copy(&copied, cr)
	fmt.Println("copy reader", cn, err, bytes.Equal(copied.Bytes(), plain))
	var src bytes.Buffer
	cw := cipher.StreamWriter{W: &src, S: cipher.NewCTR(block, iv)}
	cn, err = io.Copy(cw, bytes.NewBufferString("via copy"))
	dec := cipher.StreamReader{R: bytes.NewBuffer(src.Bytes()), S: cipher.NewCTR(block, iv)}
	decoded, err := io.ReadAll(dec)
	fmt.Println("copy writer", cn, err, string(decoded))

	// a pointer to a value handle also has the value receiver methods.
	addr := &r2
	again, err := io.ReadAll(addr)
	fmt.Println("addr", len(again), err)

	// every stream mode works through the same wrappers.
	msg := []byte("a message long enough to cross several aes blocks!")
	for i := 0; i < 3; i++ {
		var mode string
		var ws cipher.Stream
		var rs cipher.Stream
		if i == 0 {
			mode = "ctr"
			ws = cipher.NewCTR(block, iv)
			rs = cipher.NewCTR(block, iv)
		} else if i == 1 {
			mode = "ofb"
			ws = cipher.NewOFB(block, iv)
			rs = cipher.NewOFB(block, iv)
		} else {
			mode = "cfb"
			ws = cipher.NewCFBEncrypter(block, iv)
			rs = cipher.NewCFBEncrypter(block, iv)
		}
		var modeBuf bytes.Buffer
		mw := cipher.StreamWriter{S: ws, W: &modeBuf}
		mw.Write(msg[:5])
		mw.Write(msg[5:20])
		mw.Write(msg[20:])
		mr := cipher.StreamReader{S: rs, R: bytes.NewBuffer(modeBuf.Bytes())}
		back, err := io.ReadAll(mr)
		fmt.Println(mode, bytes.Equal(back, msg), err)
	}

	// cfb decryption needs the matching decrypter stream.
	var cfb bytes.Buffer
	ew := cipher.StreamWriter{S: cipher.NewCFBEncrypter(block, iv), W: &cfb}
	ew.Write([]byte("cfb decrypt path"))
	dw := cipher.StreamReader{S: cipher.NewCFBDecrypter(block, iv), R: bytes.NewBuffer(cfb.Bytes())}
	back, err := io.ReadAll(dw)
	fmt.Println("cfb decrypt", string(back), err)

	// nil and empty writes, and a read at end of file.
	en, ee := w.Write(nil)
	fmt.Println("nil write", en, ee)
	var empty bytes.Buffer
	er := cipher.StreamReader{S: cipher.NewCTR(block, iv), R: bytes.NewBuffer(empty.Bytes())}
	small := make([]byte, 4)
	rn, re := er.Read(small)
	fmt.Println("eof read", rn, re)
}
