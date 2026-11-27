# matrix

pure-virex dense matrices with plain list storage. import with
`--include stdlib/matrix/src` and `import "matrix.vx";`.

a matrix is a `Matrix` record with `rows`, `cols` and `data`. `data` is a list
of row lists. helpers use the `mx_` prefix so they do not shadow the native
matrix functions already available without an import.

## functions

- `mx_new(rows, cols, fill)` builds a matrix with every cell set to `fill`.
- `mx_identity(n)` builds a square matrix with ones on the diagonal.
- `mx_from(nested)` copies a nested list into a matrix and rejects ragged rows.
- `mx_rows(m)` and `mx_cols(m)` return the dimensions.
- `mx_get(m, r, c)` reads a cell and rejects out-of-range indexes.
- `mx_set(m, r, c, value)` writes a cell in place and returns `m`.
- `mx_row(m, r)` and `mx_col(m, c)` return fresh one-dimensional lists.
- `mx_values(m)` returns a fresh nested list.
- `mx_add(a, b)` and `mx_scale(m, factor)` build a new matrix.
- `mx_transpose(m)` swaps rows and columns in a new matrix.
- `mx_mul(a, b)` multiplies two matrices when `a.cols == b.rows`.

## limits

this module stores values in ordinary virex lists, so every cell can hold any
value that `+` and `*` support. it is meant for small, readable matrix code;
the native matrix module is the better choice for large numeric workloads.
