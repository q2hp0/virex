// contributor: zenobiatranoss
package main

import (
	"crypto/cipher"
	"crypto/des"
	"encoding/hex"
	"fmt"
)

func main() {
	key8 := []byte("12345678")
	block, err := des.NewCipher(key8)
	fmt.Println(err == nil)
	fmt.Println(block.BlockSize())
	fmt.Println(des.BlockSize)

	src8 := []byte("abcdefgh")
	dst8 := make([]byte, 8)
	block.Encrypt(dst8, src8)
	fmt.Println(hex.EncodeToString(dst8))
	out8 := make([]byte, 8)
	block.Decrypt(out8, dst8)
	fmt.Println(string(out8))

	_, bad := des.NewCipher([]byte("short"))
	fmt.Println(bad != nil)

	key24 := []byte("123456781234567812345678")
	b3, err := des.NewTripleDESCipher(key24)
	fmt.Println(err == nil)
	fmt.Println(b3.BlockSize())
	d3 := make([]byte, 8)
	b3.Encrypt(d3, src8)
	fmt.Println(hex.EncodeToString(d3))
	o3 := make([]byte, 8)
	b3.Decrypt(o3, d3)
	fmt.Println(string(o3))

	_, bad3 := des.NewTripleDESCipher([]byte("short"))
	fmt.Println(bad3 != nil)

	// cbc with des
	iv := make([]byte, 8)
	src16 := []byte("abcdefgh12345678")
	enc := make([]byte, len(src16))
	cipher.NewCBCEncrypter(block, iv).CryptBlocks(enc, src16)
	fmt.Println(hex.EncodeToString(enc))
	dec := make([]byte, len(src16))
	cipher.NewCBCDecrypter(block, iv).CryptBlocks(dec, enc)
	fmt.Println(string(dec))

	// ctr with des
	ctr := cipher.NewCTR(block, iv)
	msg := []byte("hello des ctr!!")
	ct := make([]byte, len(msg))
	ctr.XORKeyStream(ct, msg)
	ctr2 := cipher.NewCTR(block, iv)
	pt := make([]byte, len(msg))
	ctr2.XORKeyStream(pt, ct)
	fmt.Println(string(pt))

	// ofb with des
	ofb1 := cipher.NewOFB(block, iv)
	ofb2 := cipher.NewOFB(block, iv)
	ct2 := make([]byte, len(msg))
	ofb1.XORKeyStream(ct2, msg)
	pt2 := make([]byte, len(msg))
	ofb2.XORKeyStream(pt2, ct2)
	fmt.Println(string(pt2))

	// cfb with des
	cfbEnc := cipher.NewCFBEncrypter(block, iv)
	cfbDec := cipher.NewCFBDecrypter(block, iv)
	ct3 := make([]byte, len(msg))
	cfbEnc.XORKeyStream(ct3, msg)
	pt3 := make([]byte, len(msg))
	cfbDec.XORKeyStream(pt3, ct3)
	fmt.Println(string(pt3))

	// gcm must reject non-128-bit block
	_, gerr := cipher.NewGCM(block)
	fmt.Println(gerr != nil)
	if gerr != nil {
		fmt.Println(gerr.Error())
	}
}
