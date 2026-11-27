# path/filepath

real runtime implementation for supported `path/filepath` helpers now lives in `filepath.hpp` in this directory.

this module is included from the core runtime bridge (`compiler/runtime/gocpp_std.hpp`) before `std/path/path.hpp` so `path` package wrappers can delegate correctly.

status: implemented here (supported subset; behavior aims to match go for covered cases).
