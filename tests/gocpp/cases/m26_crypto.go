// contributor: zenobiatranoss
package main

import (
	"crypto/aes"
	"crypto/cipher"
	"encoding/hex"
	"fmt"
)

func mustHex(s string) []byte {
	b, err := hex.DecodeString(s)
	if err != nil {
		panic(err)
	}
	return b
}

func main() {
	fmt.Println("block", aes.BlockSize)

	// FIPS-197 known-answer vectors for all three key sizes.
	keys := []string{
		"000102030405060708090a0b0c0d0e0f",
		"000102030405060708090a0b0c0d0e0f1011121314151617",
		"000102030405060708090a0b0c0d0e0f101112131415161718191a1b1c1d1e1f",
	}
	plain := mustHex("00112233445566778899aabbccddeeff")
	for _, k := range keys {
		block, err := aes.NewCipher(mustHex(k))
		if err != nil {
			panic(err)
		}
		fmt.Println("size", block.BlockSize())
		ct := make([]byte, 16)
		block.Encrypt(ct, plain)
		fmt.Println("enc", hex.EncodeToString(ct))
		back := make([]byte, 16)
		block.Decrypt(back, ct)
		fmt.Println("dec", hex.EncodeToString(back))
	}

	if _, err := aes.NewCipher([]byte("short")); err != nil {
		fmt.Println("badkey", err)
	}
	if _, err := aes.NewCipher(make([]byte, 20)); err != nil {
		fmt.Println("badkey20", err)
	}

	block, _ := aes.NewCipher(mustHex("2b7e151628aed2a6abf7158809cf4f3c"))
	iv := mustHex("000102030405060708090a0b0c0d0e0f")
	pt := mustHex("6bc1bee22e409f96e93d7e117393172aae2d8a571e03ac9c9eb76fac45af8e51")

	cbc := make([]byte, len(pt))
	mode := cipher.NewCBCEncrypter(block, iv)
	fmt.Println("cbcbs", mode.BlockSize())
	mode.CryptBlocks(cbc, pt)
	fmt.Println("cbc", hex.EncodeToString(cbc))
	dec := make([]byte, len(pt))
	cipher.NewCBCDecrypter(block, iv).CryptBlocks(dec, cbc)
	fmt.Println("cbcdec", hex.EncodeToString(dec))

	ctr := make([]byte, len(pt))
	cipher.NewCTR(block, iv).XORKeyStream(ctr, pt)
	fmt.Println("ctr", hex.EncodeToString(ctr))
	ofb := make([]byte, len(pt))
	cipher.NewOFB(block, iv).XORKeyStream(ofb, pt)
	fmt.Println("ofb", hex.EncodeToString(ofb))
	cfb := make([]byte, len(pt))
	cipher.NewCFBEncrypter(block, iv).XORKeyStream(cfb, pt)
	fmt.Println("cfb", hex.EncodeToString(cfb))
	cfbp := make([]byte, len(pt))
	cipher.NewCFBDecrypter(block, iv).XORKeyStream(cfbp, cfb)
	fmt.Println("cfbdec", hex.EncodeToString(cfbp))

	// A single stream must survive being driven in two chunks.
	s := cipher.NewCTR(block, iv)
	a := make([]byte, 5)
	s.XORKeyStream(a, pt[:5])
	b := make([]byte, len(pt)-5)
	s.XORKeyStream(b, pt[5:])
	fmt.Println("ctrpart", hex.EncodeToString(append(a, b...)))

	aad := mustHex("feedfacedeadbeeffeedfacedeadbeefabaddad2")
	nonce := mustHex("000102030405060708090a0b")
	gcm, err := cipher.NewGCM(block)
	if err != nil {
		panic(err)
	}
	fmt.Println("gcm sizes", gcm.NonceSize(), gcm.Overhead())
	sealed := gcm.Seal(nil, nonce, pt, aad)
	fmt.Println("gcm", hex.EncodeToString(sealed))
	opened, err := gcm.Open(nil, nonce, sealed, aad)
	fmt.Println("gcmopen", hex.EncodeToString(opened), err)
	bad := append([]byte{}, sealed...)
	bad[0] ^= 1
	if _, err := gcm.Open(nil, nonce, bad, aad); err != nil {
		fmt.Println("gcmbad", err)
	}
	if _, err := gcm.Open(nil, nonce, sealed[:10], aad); err != nil {
		fmt.Println("gcmtrunc", err)
	}
	// Seal appends to a non-empty destination.
	prefix := []byte{0xaa, 0xbb}
	appended := gcm.Seal(prefix, nonce, pt[:4], nil)
	fmt.Println("gcmappend", hex.EncodeToString(appended))

	long, err := cipher.NewGCMWithNonceSize(block, 16)
	if err != nil {
		panic(err)
	}
	lnonce := make([]byte, 16)
	ls := long.Seal(nil, lnonce, pt, aad)
	fmt.Println("gcm16", long.NonceSize(), hex.EncodeToString(ls))
	lo, err := long.Open(nil, lnonce, ls, aad)
	fmt.Println("gcm16open", hex.EncodeToString(lo), err)

	short, err := cipher.NewGCMWithTagSize(block, 12)
	if err != nil {
		panic(err)
	}
	ss := short.Seal(nil, nonce, pt, aad)
	fmt.Println("gcm12tag", short.Overhead(), hex.EncodeToString(ss))
	so, err := short.Open(nil, nonce, ss, aad)
	fmt.Println("gcm12open", hex.EncodeToString(so), err)

	if _, err := cipher.NewGCMWithTagSize(block, 8); err != nil {
		fmt.Println("badtag", err)
	}
	if _, err := cipher.NewGCMWithTagSize(block, 17); err != nil {
		fmt.Println("badtag17", err)
	}
	if _, err := cipher.NewGCMWithNonceSize(block, 0); err != nil {
		fmt.Println("badnonce", err)
	}

	// A nil destination and source are valid empty slices: the modes must
	// treat the call as a no-op instead of dereferencing the nil buffer.
	cbcMode := cipher.NewCBCEncrypter(block, iv)
	cbcMode.CryptBlocks(nil, nil)
	ctrStream := cipher.NewCTR(block, iv)
	ctrStream.XORKeyStream(nil, nil)
	fmt.Println("noop ok")

	// The four cipher types are interfaces in Go, so a zero value compares
	// equal to nil while a constructed one does not.
	var nilBlock cipher.Block
	var nilMode cipher.BlockMode
	var nilStream cipher.Stream
	var nilAead cipher.AEAD
	fmt.Println("nilcmp", nilBlock == nil, nilMode == nil, nilStream == nil,
		nilAead == nil)
	fmt.Println("livecmp", block != nil, gcm != nil)
}
