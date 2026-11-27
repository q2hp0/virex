# fmt

real runtime implementation for supported `fmt` package helpers now lives in `fmt.hpp` in this directory.

this module is included from the core runtime bridge (`compiler/runtime/gocpp_std.hpp`) and currently covers formatted output helpers wired for supported writer targets.

status: implemented here (supported subset; additional formatting/apis may still live in core runtime layers).
