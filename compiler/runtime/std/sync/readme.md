# sync

real runtime implementation for supported `sync` package types and helpers now lives in `sync.hpp` in this directory.

this module is included from the core runtime (`compiler/runtime/gocpp.hpp`) and provides shared-state synchronization primitives compatible with generated code for the supported subset.

status: implemented here (supported subset).
