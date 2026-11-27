# bufio

real runtime implementation for supported `bufio` package types and helpers now lives in `bufio.hpp` in this directory.

this module is included from the core runtime bridge (`compiler/runtime/gocpp_std.hpp`) and provides buffered reader/writer/scanner/readwriter behavior compatible with generated code for the supported subset.

status: implemented here (supported subset; behavior follows go for covered cases).
