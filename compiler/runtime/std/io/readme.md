# io

real runtime implementation for supported core `io` package helpers now lives in `io.hpp` in this directory (for example discard/copy/read-all/write-string helpers used by generated code).

subpackages such as `io/fs` may have their own implementations in their directories. this module is included from the core runtime bridge (`compiler/runtime/gocpp_std.hpp`).

status: implemented here in part (supported subset).

additional implementation moved here as `io_compose.hpp` (wired via `compiler/runtime/gocpp_io.hpp`).
