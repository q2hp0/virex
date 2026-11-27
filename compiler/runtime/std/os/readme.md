# os

real runtime implementation for supported `os` package helpers and file/dir behavior now lives in `os.hpp` in this directory.

this module is included from the core runtime bridge (`compiler/runtime/gocpp_std.hpp`) and covers the supported subset (file open/create/read/write/stat/dir helpers, process args/env hooks as wired, mode bits, sentinels, etc., depending on compiler support).

status: implemented here in part (supported subset; behavior aims to match go for covered cases).
