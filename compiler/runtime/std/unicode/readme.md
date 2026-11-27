# unicode

real runtime implementation for supported `unicode` package helpers lives in `unicode.hpp` in this directory.

`unicode/utf8` has its own implementation in `utf8/utf8.hpp`. this module is included from the core runtime bridge (`compiler/runtime/gocpp_std.hpp`) for the supported subset.

status: implemented here in part (supported subset).
