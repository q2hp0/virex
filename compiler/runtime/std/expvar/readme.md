# expvar

real runtime implementation for the supported `expvar` package subset lives in `expvar.hpp` in this directory.

supported pieces include `NewInt`, `NewFloat`, `NewString`, `NewMap`, `Get`, `Publish`, and the common methods on `*Int`, `*Float`, `*String`, and `*Map` used by generated code.

status: implemented here (supported subset; behavior follows go for covered cases).
