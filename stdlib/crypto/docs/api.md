# crypto

pure-virex hashing recipes over the existing native primitives. import with
`--include stdlib/crypto/src` and `import "crypto.vx";`.

this module provides digests, hmac, crc32, constant time comparison and uuid
creation. it does not provide encryption, password derivation or key storage.

## functions

- `crypto_sha256_hex(text)` and `crypto_sha1_hex(text)` return hex digests.
- `crypto_hmac_hex(key, text)` returns an hmac-sha256 hex digest.
- `crypto_crc32_value(text)` returns the numeric crc32.
- `crypto_equal(a, b)` compares two strings in constant time.
- `crypto_new_uuid()` returns a random version 4 uuid.
- `crypto_token(parts)` hashes colon joined parts with sha256.
- `crypto_digest_map(text)` returns sha256, sha1 and crc32 in one map.
- `crypto_checksum(text, algorithm)` dispatches by name and returns `""` for
  an unknown algorithm.

## limits

hashes are safe for fingerprints, not for passwords. `crypto_new_uuid` is the
only non-deterministic helper here, so tests check its form instead of its
value.
