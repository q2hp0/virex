# calendar module

a pure-virex calendar module, organized like every standard library unit:

```text
calendar/
  src/calendar.vx
  tests/test_calendar.vx
  tests/expected.txt
  tests/run.sh
  examples/basic.vx
  docs/api.md
```

run the test from the repository root:

```sh
./build/virex --no-jit -I stdlib/calendar/src stdlib/calendar/tests/test_calendar.vx
```

the ctest entry `virex_stdlib_calendar` runs the same script with the built binary
and compares the output byte for byte.
