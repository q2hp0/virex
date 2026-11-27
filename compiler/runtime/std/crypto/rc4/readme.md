# crypto/rc4

real runtime implementation for the supported `crypto/rc4` package subset lives in `rc4.hpp` in this directory.

supported pieces include `NewCipher`, `(*Cipher).XORKeyStream`, and `(*Cipher).Reset` for the covered cases.

status: implemented here (supported subset; behavior follows go for covered cases).
