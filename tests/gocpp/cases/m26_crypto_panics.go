// contributor: zenobiatranoss
package main

import (
	"crypto/aes"
	"crypto/cipher"
	"fmt"
)

func try(name string, f func()) {
	defer func() {
		if r := recover(); r != nil {
			fmt.Println(name, r)
		}
	}()
	f()
	fmt.Println(name, "ok")
}

func main() {
	block, _ := aes.NewCipher(make([]byte, 16))
	shortIV := make([]byte, 8)
	full := make([]byte, 16)

	try("cbc-enc-iv", func() { cipher.NewCBCEncrypter(block, shortIV) })
	try("cbc-dec-iv", func() { cipher.NewCBCDecrypter(block, shortIV) })
	try("ctr-iv", func() { cipher.NewCTR(block, shortIV) })
	try("ofb-iv", func() { cipher.NewOFB(block, shortIV) })
	try("cfb-enc-iv", func() { cipher.NewCFBEncrypter(block, shortIV) })
	try("cfb-dec-iv", func() { cipher.NewCFBDecrypter(block, shortIV) })

	try("cbc-blocks", func() {
		m := cipher.NewCBCEncrypter(block, full)
		m.CryptBlocks(make([]byte, 16), make([]byte, 17))
	})
	try("cbc-small", func() {
		m := cipher.NewCBCEncrypter(block, full)
		m.CryptBlocks(make([]byte, 8), make([]byte, 16))
	})
	try("ctr-small", func() {
		s := cipher.NewCTR(block, full)
		s.XORKeyStream(make([]byte, 4), make([]byte, 8))
	})
	try("ofb-small", func() {
		s := cipher.NewOFB(block, full)
		s.XORKeyStream(make([]byte, 4), make([]byte, 8))
	})
	try("cfb-small", func() {
		s := cipher.NewCFBEncrypter(block, full)
		s.XORKeyStream(make([]byte, 4), make([]byte, 8))
	})

	try("enc-src", func() { block.Encrypt(make([]byte, 16), make([]byte, 8)) })
	try("enc-dst", func() { block.Encrypt(make([]byte, 8), make([]byte, 16)) })
	try("dec-src", func() { block.Decrypt(make([]byte, 16), make([]byte, 8)) })
	try("dec-dst", func() { block.Decrypt(make([]byte, 8), make([]byte, 16)) })

	gcm, _ := cipher.NewGCM(block)
	try("seal-nonce", func() { gcm.Seal(nil, shortIV, nil, nil) })
	try("open-nonce", func() { gcm.Open(nil, shortIV, make([]byte, 16), nil) })

	long, _ := cipher.NewGCMWithNonceSize(block, 16)
	try("long-nonce", func() { long.Seal(nil, full[:12], nil, nil) })

	// A nil interface value panics on any method call, exactly like Go.
	var nb cipher.Block
	var nm cipher.BlockMode
	var ns cipher.Stream
	var ng cipher.AEAD
	try("nil-block", func() { nb.BlockSize() })
	try("nil-mode", func() { nm.BlockSize() })
	try("nil-stream", func() { ns.XORKeyStream(nil, nil) })
	try("nil-aead", func() { ng.NonceSize() })
	try("nil-open", func() { ng.Open(nil, nil, nil, nil) })
}
