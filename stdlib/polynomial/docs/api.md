# polynomial

pure-virex polynomials with integer coefficients. import with
`--include stdlib/polynomial/src` and `import "polynomial.vx";`.

coefficients are stored from degree zero upward. trailing zeroes are removed
after each operation, so the degree of the zero polynomial is `-1`.

## functions

- `poly_new(coeff)` trims trailing zeroes and builds a polynomial.
- `poly_degree(poly)` returns the highest degree, or `-1` for zero.
- `poly_eval(poly, x)` uses horner's rule.
- `poly_add`, `poly_sub` and `poly_mul` return new polynomials.
- `poly_neg(poly)` flips every coefficient.
- `poly_to_string(poly)` prints terms from highest to lowest degree.

## limits

coefficients use the vm numeric type, so large products can overflow. there is
no division, factoring or rational coefficient support here.
