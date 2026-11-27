# crypto/subtle

real runtime implementation for the supported `crypto/subtle` package subset lives in `subtle.hpp` in this directory.

supported pieces include the constant-time helpers `ConstantTimeCompare`, `ConstantTimeByteEq`, `ConstantTimeEq`, `ConstantTimeCopy`, `ConstantTimeLessOrEq`, and `ConstantTimeSelect`.

status: implemented here (supported subset; behavior follows go for covered cases).
