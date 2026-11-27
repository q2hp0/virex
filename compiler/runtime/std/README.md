# std runtime extensions

this tree holds extra runtime support for go standard library packages that are wired by the compiler. files are grouped by package family so additions stay organized as coverage grows.

some package directories contain real runtime headers used by generated c++ code, and some contain honest status notes when a package is implemented elsewhere in core runtime headers or is not feasible yet. the goal is to keep this place useful and not full of empty, confusing bullshit.
