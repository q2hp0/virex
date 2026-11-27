# time

core `time` package runtime implementation from the std bridge (durations, `Time`/`Location`/`Month`/`Weekday`, formatting/parsing helpers, and related functions) now lives in `time.hpp` in this directory.

timer/ticker/after helpers remain in `compiler/runtime/gocpp_time.hpp` where they fit existing layering, while this module makes the main time implementation part of the organized std runtime tree.

status: implemented here (core subset; timer/ticker layer remains in `gocpp_time.hpp`).
