# strconv

real runtime implementation for supported `strconv` package helpers now lives in `strconv.hpp` in this directory.

this module is included from the core runtime bridge (`compiler/runtime/gocpp_std.hpp`) and aggregated in `compiler/runtime/std/all.hpp`, keeping behavior compatible with generated code while making the std runtime tree more modular.

status: implemented here (supported subset used by the compiler/runtime).
