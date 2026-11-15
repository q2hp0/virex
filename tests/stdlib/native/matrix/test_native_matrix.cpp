#include "test_harness.h"

#include "stdlib/native/eval.h"

void test_native_matrix() {
    require_str(native_test::eval_output(R"VX(fn main() {
    let a = [[1, 2], [3, 4]];
    let b = [[5, 6], [7, 8]];
    println(matrix_rows(a));
    println(matrix_cols(a));
    let shape = matrix_shape(a);
    println(get(shape, "rows"));
    println(get(shape, "cols"));

    let sum = matrix_add(a, b);
    println(matrix_get(sum, 0, 0));
    println(matrix_get(sum, 1, 1));
    let diff = matrix_sub(a, b);
    println(matrix_get(diff, 0, 1));
    let product = matrix_mul(a, b);
    println(matrix_get(product, 0, 0));
    println(matrix_get(product, 0, 1));
    println(matrix_get(product, 1, 0));
    println(matrix_get(product, 1, 1));

    let scaled = matrix_scale(a, 2.5);
    println(matrix_get(scaled, 1, 0) > 7.49);
    println(matrix_get(scaled, 1, 0) < 7.51);

    let t = matrix_transpose(a);
    println(matrix_get(t, 0, 1));
    println(matrix_get(t, 1, 0));

    println(matrix_trace(a));
    println(matrix_determinant(a) < -1.99);
    println(matrix_determinant(a) > -2.01);
    println(matrix_norm(a) > 5.47);
    println(matrix_norm(a) < 5.48);

    let three = [[6, 1, 1], [4, -2, 5], [2, 8, 7]];
    println(matrix_determinant(three) < -305.9);
    println(matrix_determinant(three) > -306.1);

    let id = matrix_identity(2);
    println(matrix_get(id, 0, 0));
    println(matrix_get(id, 0, 1));
    println(matrix_get(id, 1, 1));
    let inv = matrix_inverse(a);
    println(matrix_get(inv, 0, 0) < -1.99);
    println(matrix_get(inv, 0, 0) > -2.01);
    println(matrix_get(inv, 0, 1));
    println(matrix_get(inv, 1, 0));
    println(matrix_get(inv, 1, 1) > -0.51);
    println(matrix_get(inv, 1, 1) < -0.49);
    let check = matrix_mul(a, inv);
    println(matrix_get(check, 0, 0) > 0.999);
    println(matrix_get(check, 0, 0) < 1.001);
    println(matrix_get(check, 0, 1) > -0.001);
    println(matrix_get(check, 0, 1) < 0.001);
    println(matrix_get(check, 1, 1) > 0.999);
    println(matrix_get(check, 1, 1) < 1.001);

    let system = [[2, 1], [1, 3]];
    let solution = matrix_solve(system, [5, 10]);
    println(solution[0] > 0.999);
    println(solution[0] < 1.001);
    println(solution[1] > 2.999);
    println(solution[1] < 3.001);
    let many = matrix_solve(system, [[5, 2], [10, 1]]);
    println(matrix_get(many, 0, 0) > 0.999);
    println(matrix_get(many, 0, 0) < 1.001);
    println(matrix_get(many, 0, 1) > 0.999);
    println(matrix_get(many, 0, 1) < 1.001);
    println(matrix_get(many, 1, 0) > 2.999);
    println(matrix_get(many, 1, 0) < 3.001);
    println(matrix_get(many, 1, 1) > -0.001);
    println(matrix_get(many, 1, 1) < 0.001);

    let square = matrix_pow(a, 2);
    println(matrix_get(square, 0, 0));
    println(matrix_get(square, 1, 1));
    let cube = matrix_pow(a, 3);
    println(matrix_get(cube, 0, 0));
    println(matrix_get(cube, 0, 1));
    let power_zero = matrix_pow(a, 0);
    println(matrix_get(power_zero, 0, 0));
    println(matrix_get(power_zero, 0, 1));

    let filled = matrix_new(2, 3, 7);
    println(matrix_rows(filled));
    println(matrix_cols(filled));
    println(matrix_get(filled, 0, 2));
    println(matrix_get(matrix_new(2, 2), 1, 1));
    println(get(matrix_shape(filled), "cols"));

    let edited = matrix_new(2, 2);
    matrix_set(edited, 0, 1, 9);
    println(matrix_get(edited, 0, 1));

    println(matrix_dot([1, 2, 3], [4, 5, 6]));
    let cross = matrix_cross([1, 0, 0], [0, 1, 0]);
    println(cross[0]);
    println(cross[1]);
    println(cross[2]);
    println(matrix_dot([], []) == 0.0);
}
)VX"),
                "2\n2\n2\n2\n6.0\n12.0\n-4.0\n19.0\n22.0\n43.0\n50.0\n1\n1\n3.0\n2.0\n5.0\n1\n1\n1\n1\n1\n1\n1.0\n0.0\n1.0\n1\n1\n0.9999999999999998\n1.4999999999999998\n1\n1\n1\n1\n1\n1\n1\n1\n1\n1\n1\n1\n1\n1\n1\n1\n1\n1\n1\n1\n7.0\n22.0\n37.0\n54.0\n1.0\n0.0\n2\n3\n7.0\n0.0\n3\n9.0\n32.0\n0.0\n0.0\n1.0\n1\n",
                "matrix arithmetic, decompositions and powers agree");

    require(native_test::run_fails("fn main() { matrix_new(0, 2); }\n"),
            "a zero row count raises");
    require(native_test::run_fails("fn main() { matrix_new(2, 0); }\n"),
            "a zero column count raises");
    require(native_test::run_fails("fn main() { matrix_new(1001, 1); }\n"),
            "a row above the limit raises");
    require(native_test::run_fails("fn main() { matrix_new(2, 2, \"x\"); }\n"),
            "the fill value must be numeric");
    require(native_test::run_fails("fn main() { matrix_new(\"a\", 2); }\n"),
            "dimensions must be ints");
    require(native_test::run_fails("fn main() { matrix_identity(0); }\n"),
            "an empty identity raises");
    require(native_test::run_fails("fn main() { matrix_identity(1001); }\n"),
            "an identity above the limit raises");
    require(native_test::run_fails("fn main() { matrix_shape([]); }\n"),
            "a matrix needs rows");
    require(native_test::run_fails("fn main() { matrix_shape([[1, 2], [3]]); }\n"),
            "a ragged matrix raises");
    require(native_test::run_fails("fn main() { matrix_shape([[]]); }\n"),
            "an empty row raises");
    require(native_test::run_fails("fn main() { matrix_shape([[1, \"x\"]]); }\n"),
            "cells must be numeric");
    require(native_test::run_fails("fn main() { matrix_shape(1); }\n"),
            "a matrix must be a list");
    require(native_test::run_fails("fn main() { matrix_rows([[1], [2, 3]]); }\n"),
            "rows rejects a ragged matrix");
    require(native_test::run_fails("fn main() { matrix_cols([[]]); }\n"),
            "cols rejects an empty row");
    require(native_test::run_fails("fn main() { matrix_get([[1]], 1, 0); }\n"),
            "a row index past the end raises");
    require(native_test::run_fails("fn main() { matrix_get([[1]], 0, 1); }\n"),
            "a column index past the end raises");
    require(native_test::run_fails("fn main() { matrix_get([[1]], -1, 0); }\n"),
            "a negative row index raises");
    require(native_test::run_fails("fn main() { matrix_get(1, 0, 0); }\n"),
            "get expects a matrix");
    require(native_test::run_fails("fn main() { matrix_set([[1]], 1, 0, 2); }\n"),
            "set rejects a row past the end");
    require(native_test::run_fails("fn main() { matrix_set([[1]], 0, 1, 2); }\n"),
            "set rejects a column past the end");
    require(native_test::run_fails("fn main() { matrix_set([[1]], 0, 0, \"x\"); }\n"),
            "set stores numbers only");
    require(native_test::run_fails("fn main() { matrix_add([[1, 2]], [[1]]); }\n"),
            "add rejects different widths");
    require(native_test::run_fails("fn main() { matrix_add([[1]], [[1, 2]]); }\n"),
            "add rejects different shapes");
    require(native_test::run_fails("fn main() { matrix_sub([[1, 2]], [[1]]); }\n"),
            "sub rejects different shapes");
    require(native_test::run_fails("fn main() { matrix_mul([[1, 2]], [[1, 2]]); }\n"),
            "mul rejects a bad inner size");
    require(native_test::run_fails("fn main() { matrix_mul([[1, 2]], [[1], [2], [3]]); }\n"),
            "mul rejects mismatched inner sizes");
    require(native_test::run_fails("fn main() { matrix_transpose([]); }\n"),
            "transpose rejects an empty matrix");
    require(native_test::run_fails("fn main() { matrix_dot([1, 2], [1]); }\n"),
            "dot rejects unequal lengths");
    require(native_test::run_fails("fn main() { matrix_dot([1, \"x\"], [1, 2]); }\n"),
            "dot expects numbers");
    require(native_test::run_fails("fn main() { matrix_cross([1, 2], [1, 2]); }\n"),
            "cross needs three components");
    require(native_test::run_fails("fn main() { matrix_cross([1, 2, 3], [1, 2]); }\n"),
            "cross rejects a short vector");
    require(native_test::run_fails("fn main() { matrix_norm([[1], [2, 3]]); }\n"),
            "norm rejects a ragged matrix");
    require(native_test::run_fails("fn main() { matrix_trace([[1, 2]]); }\n"),
            "trace needs a square matrix");
    require(native_test::run_fails("fn main() { matrix_determinant([[1, 2]]); }\n"),
            "determinant needs a square matrix");
    require(native_test::run_fails("fn main() { matrix_inverse([[1, 2], [2, 4]]); }\n"),
            "inverse rejects a singular matrix");
    require(native_test::run_fails("fn main() { matrix_inverse([[0]]); }\n"),
            "inverse rejects a zero pivot");
    require(native_test::run_fails("fn main() { matrix_solve([[1, 2], [2, 4]], [1, 2]); }\n"),
            "solve rejects a singular matrix");
    require(native_test::run_fails("fn main() { matrix_solve([[1, 0], [0, 1]], [1, 2, 3]); }\n"),
            "solve checks the vector length");
    require(native_test::run_fails("fn main() { matrix_solve([[1, 0], [0, 1]], [[1, 2]]); }\n"),
            "solve checks the right hand rows");
    require(native_test::run_fails("fn main() { matrix_solve([[0]], [1]); }\n"),
            "solve rejects a zero pivot");
    require(native_test::run_fails("fn main() { matrix_pow([[1, 2]], 2); }\n"),
            "pow needs a square matrix");
    require(native_test::run_fails("fn main() { matrix_pow([[1]], -1); }\n"),
            "pow rejects a negative exponent");
    require(native_test::run_fails("fn main() { matrix_pow([[1]], \"x\"); }\n"),
            "pow expects an int exponent");
    require(native_test::run_fails("fn main() { matrix_add(1, [[1]]); }\n"),
            "add expects matrices");
}
