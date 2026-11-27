# testing

a tiny test framework written in virex. import with
`--include stdlib/testing/src` and `import "testing.vx";`.

checks accumulate into a `Report` record. `finish` prints a summary and returns
the failure count, which works as a process exit status when returned from
`main`.

## functions

- `report_new()` returns an empty report.
- `check(r, name, condition)` records one check and returns `1` on success.
- `expect_true(r, name, value)` and `expect_false(r, name, value)` check a condition.
- `expect_eq(r, name, got, want)` compares values and prints got/want on failure.
- `expect_throws(r, name, f)` passes when the callback raises anything.
- `run_suite(cases)` runs a list of `Case(name, run)` records and returns a report.
- `finish(r)` prints `passed/total checks passed` and returns the failure count.

## limits

`expect_eq` uses the language `==`, so it is exact for strings, numbers and
null. list and record equality follows the runtime's identity rules rather than
deep comparison. the module's own test deliberately triggers two failures so
the failure path is covered too.
