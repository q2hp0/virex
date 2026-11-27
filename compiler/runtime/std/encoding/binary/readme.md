# encoding/binary

real runtime implementation for supported `encoding/binary` primitive helpers now lives in `binary.hpp` in this directory.

higher-level `binary.Read`, `binary.Write`, and `binary.Size` support is provided by `compiler/runtime/gocpp_binary.hpp` (included from the core runtime bridge), building on these primitives.

status: implemented here in part (primitives extracted; higher-level behavior wired via core runtime).

additional implementation moved here as `binary_rw.hpp` (wired via `compiler/runtime/gocpp_binary.hpp`).
