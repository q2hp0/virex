#include "stdlib/native/matrix/matrix_native.h"

#include "stdlib/native/native_util.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace virex {

namespace {

using native::list;
using native::real;
using native::set_text;
using native::want_int;
using native::want_list;
using native::want_real;

constexpr std::size_t max_dimension = 1000;
constexpr std::size_t max_elements = 1000000;
constexpr double pivot_epsilon = 1e-12;

struct matrix_view {
    std::size_t rows = 0;
    std::size_t cols = 0;
    std::vector<std::vector<double>> values;
};

void check_shape(native_context& ctx, std::size_t rows, std::size_t cols,
                 const char* what) {
    if (rows == 0 || cols == 0) {
        throw vm_error(std::string(what) + ": dimensions must be positive",
                       ctx.pc);
    }
    if (rows > max_dimension || cols > max_dimension ||
        rows > max_elements / cols) {
        throw vm_error(std::string(what) + ": matrix is too large", ctx.pc);
    }
}

// reads a list of rows into a dense copy. a ragged or empty matrix, or a
// non numeric cell, raises with the calling native's name.
matrix_view read_matrix(native_context& ctx, value input, const char* what) {
    object_header* outer = want_list(ctx, input, what);
    if (outer->length == 0) {
        throw vm_error(std::string(what) + ": matrix must have rows", ctx.pc);
    }
    matrix_view out;
    out.rows = outer->length;
    for (std::uint32_t r = 0; r < outer->length; ++r) {
        object_header* row = want_list(ctx, list_data(outer)[r], what);
        if (row->length == 0) {
            throw vm_error(std::string(what) + ": rows must not be empty",
                           ctx.pc);
        }
        if (r == 0) {
            out.cols = row->length;
        } else if (row->length != out.cols) {
            throw vm_error(std::string(what) + ": rows must have equal length",
                           ctx.pc);
        }
        std::vector<double> values;
        values.reserve(row->length);
        for (std::uint32_t c = 0; c < row->length; ++c) {
            values.push_back(want_real(ctx, list_data(row)[c], what));
        }
        out.values.push_back(std::move(values));
    }
    check_shape(ctx, out.rows, out.cols, what);
    return out;
}

std::vector<double> read_vector(native_context& ctx, value input,
                                const char* what) {
    object_header* source = want_list(ctx, input, what);
    std::vector<double> out;
    out.reserve(source->length);
    for (std::uint32_t i = 0; i < source->length; ++i) {
        out.push_back(want_real(ctx, list_data(source)[i], what));
    }
    return out;
}

std::vector<std::vector<double>> empty_grid(std::size_t rows,
                                            std::size_t cols) {
    std::vector<std::vector<double>> out(rows, std::vector<double>(cols, 0.0));
    return out;
}

std::vector<std::vector<double>> transpose(
    const std::vector<std::vector<double>>& source) {
    const std::size_t rows = source.size();
    const std::size_t cols = source[0].size();
    std::vector<std::vector<double>> out = empty_grid(cols, rows);
    for (std::size_t r = 0; r < rows; ++r) {
        for (std::size_t c = 0; c < cols; ++c) {
            out[c][r] = source[r][c];
        }
    }
    return out;
}

std::vector<std::vector<double>> multiply(
    const std::vector<std::vector<double>>& a,
    const std::vector<std::vector<double>>& b) {
    const std::size_t rows = a.size();
    const std::size_t inner = a[0].size();
    const std::size_t cols = b[0].size();
    std::vector<std::vector<double>> out = empty_grid(rows, cols);
    for (std::size_t r = 0; r < rows; ++r) {
        for (std::size_t k = 0; k < inner; ++k) {
            const double factor = a[r][k];
            if (factor == 0.0) {
                continue;
            }
            for (std::size_t c = 0; c < cols; ++c) {
                out[r][c] += factor * b[k][c];
            }
        }
    }
    return out;
}

std::vector<std::vector<double>> identity(std::size_t n) {
    std::vector<std::vector<double>> out = empty_grid(n, n);
    for (std::size_t i = 0; i < n; ++i) {
        out[i][i] = 1.0;
    }
    return out;
}

value from_values(native_context& ctx,
                  const std::vector<std::vector<double>>& values) {
    std::vector<value> rows;
    rows.reserve(values.size());
    for (const std::vector<double>& source : values) {
        object_header* row = ctx.h.alloc_list(source.size());
        for (std::size_t c = 0; c < source.size(); ++c) {
            list_data(row)[c] = real(ctx, source[c]);
        }
        rows.push_back(make_obj(row));
    }
    return list(ctx, rows);
}

void require_square(const matrix_view& m, const char* what, native_context& ctx) {
    if (m.rows != m.cols) {
        throw vm_error(std::string(what) + ": matrix must be square", ctx.pc);
    }
}

std::size_t dimension_arg(native_context& ctx, value v, const char* what) {
    const std::int64_t requested = want_int(ctx, v, what);
    if (requested < 1 || requested > static_cast<std::int64_t>(max_dimension)) {
        throw vm_error(std::string(what) + ": dimension must be between 1 and " +
                           std::to_string(max_dimension),
                       ctx.pc);
    }
    return static_cast<std::size_t>(requested);
}

// eliminates into row echelon form, optionally carrying extra right hand side
// columns, and returns the determinant of the square block.
double reduce(std::vector<std::vector<double>>& a, std::size_t extra_cols,
              bool& singular) {
    const std::size_t n = a.size();
    const std::size_t width = n + extra_cols;
    double determinant = 1.0;
    singular = false;
    for (std::size_t col = 0; col < n; ++col) {
        std::size_t pivot = col;
        for (std::size_t r = col + 1; r < n; ++r) {
            if (std::fabs(a[r][col]) > std::fabs(a[pivot][col])) {
                pivot = r;
            }
        }
        if (std::fabs(a[pivot][col]) <= pivot_epsilon) {
            singular = true;
            return 0.0;
        }
        if (pivot != col) {
            std::swap(a[pivot], a[col]);
            determinant = -determinant;
        }
        determinant *= a[col][col];
        for (std::size_t r = col + 1; r < n; ++r) {
            const double factor = a[r][col] / a[col][col];
            if (factor == 0.0) {
                continue;
            }
            for (std::size_t c = col; c < width; ++c) {
                a[r][c] -= factor * a[col][c];
            }
        }
    }
    return determinant;
}

// solves a square system with gaussian elimination and back substitution. the
// pivot search runs down the column so a zero leading entry does not stop the
// pass, and a pivot at or below the tolerance reports a singular matrix.
std::vector<std::vector<double>> solve_system(
    native_context& ctx, std::vector<std::vector<double>> a,
    std::vector<std::vector<double>> rhs) {
    const std::size_t n = a.size();
    const std::size_t k = rhs[0].size();
    std::vector<std::vector<double>> work = empty_grid(n, n + k);
    for (std::size_t r = 0; r < n; ++r) {
        for (std::size_t c = 0; c < n; ++c) {
            work[r][c] = a[r][c];
        }
        for (std::size_t c = 0; c < k; ++c) {
            work[r][n + c] = rhs[r][c];
        }
    }
    bool singular = false;
    reduce(work, k, singular);
    if (singular) {
        throw vm_error("matrix_solve: matrix is singular", ctx.pc);
    }
    // the forward pass leaves an upper triangular block. solve from the last
    // row up, one right hand side column at a time.
    std::vector<std::vector<double>> out = empty_grid(n, k);
    for (std::size_t r = n; r > 0; --r) {
        const std::size_t row = r - 1;
        for (std::size_t c = 0; c < k; ++c) {
            double value = work[row][n + c];
            for (std::size_t j = row + 1; j < n; ++j) {
                value -= work[row][j] * out[j][c];
            }
            out[row][c] = value / work[row][row];
        }
    }
    return out;
}

value n_new(native_context& ctx, const value* args, std::size_t argc) {
    const std::size_t rows = dimension_arg(ctx, args[0], "matrix_new");
    const std::size_t cols = dimension_arg(ctx, args[1], "matrix_new");
    check_shape(ctx, rows, cols, "matrix_new");
    const double fill = argc > 2 ? want_real(ctx, args[2], "matrix_new") : 0.0;
    std::vector<std::vector<double>> values = empty_grid(rows, cols);
    for (std::vector<double>& row : values) {
        std::fill(row.begin(), row.end(), fill);
    }
    return from_values(ctx, values);
}

value n_identity(native_context& ctx, const value* args, std::size_t) {
    const std::size_t n = dimension_arg(ctx, args[0], "matrix_identity");
    return from_values(ctx, identity(n));
}

value n_shape(native_context& ctx, const value* args, std::size_t) {
    const matrix_view m = read_matrix(ctx, args[0], "matrix_shape");
    object_header* out = ctx.h.alloc_map();
    set_text(ctx, out, "rows", make_int(static_cast<std::int64_t>(m.rows)));
    set_text(ctx, out, "cols", make_int(static_cast<std::int64_t>(m.cols)));
    return make_obj(out);
}

value n_rows(native_context& ctx, const value* args, std::size_t) {
    const matrix_view m = read_matrix(ctx, args[0], "matrix_rows");
    return make_int(static_cast<std::int64_t>(m.rows));
}

value n_cols(native_context& ctx, const value* args, std::size_t) {
    const matrix_view m = read_matrix(ctx, args[0], "matrix_cols");
    return make_int(static_cast<std::int64_t>(m.cols));
}

value n_get(native_context& ctx, const value* args, std::size_t) {
    object_header* outer = want_list(ctx, args[0], "matrix_get");
    const std::int64_t r = want_int(ctx, args[1], "matrix_get");
    const std::int64_t c = want_int(ctx, args[2], "matrix_get");
    if (r < 0 || r >= static_cast<std::int64_t>(outer->length)) {
        throw vm_error("matrix_get: row index out of range", ctx.pc);
    }
    object_header* row =
        want_list(ctx, list_data(outer)[static_cast<std::uint32_t>(r)],
                  "matrix_get");
    if (c < 0 || c >= static_cast<std::int64_t>(row->length)) {
        throw vm_error("matrix_get: column index out of range", ctx.pc);
    }
    return list_data(row)[static_cast<std::uint32_t>(c)];
}

value n_set(native_context& ctx, const value* args, std::size_t) {
    const matrix_view check = read_matrix(ctx, args[0], "matrix_set");
    const std::int64_t r = want_int(ctx, args[1], "matrix_set");
    const std::int64_t c = want_int(ctx, args[2], "matrix_set");
    if (r < 0 || r >= static_cast<std::int64_t>(check.rows)) {
        throw vm_error("matrix_set: row index out of range", ctx.pc);
    }
    if (c < 0 || c >= static_cast<std::int64_t>(check.cols)) {
        throw vm_error("matrix_set: column index out of range", ctx.pc);
    }
    const value item = real(ctx, want_real(ctx, args[3], "matrix_set"));
    object_header* outer = want_list(ctx, args[0], "matrix_set");
    object_header* row = want_list(
        ctx, list_data(outer)[static_cast<std::uint32_t>(r)], "matrix_set");
    list_data(row)[static_cast<std::uint32_t>(c)] = item;
    return args[0];
}

value n_add(native_context& ctx, const value* args, std::size_t) {
    const matrix_view a = read_matrix(ctx, args[0], "matrix_add");
    const matrix_view b = read_matrix(ctx, args[1], "matrix_add");
    if (a.rows != b.rows || a.cols != b.cols) {
        throw vm_error("matrix_add: shapes must match", ctx.pc);
    }
    std::vector<std::vector<double>> out = empty_grid(a.rows, a.cols);
    for (std::size_t r = 0; r < a.rows; ++r) {
        for (std::size_t c = 0; c < a.cols; ++c) {
            out[r][c] = a.values[r][c] + b.values[r][c];
        }
    }
    return from_values(ctx, out);
}

value n_sub(native_context& ctx, const value* args, std::size_t) {
    const matrix_view a = read_matrix(ctx, args[0], "matrix_sub");
    const matrix_view b = read_matrix(ctx, args[1], "matrix_sub");
    if (a.rows != b.rows || a.cols != b.cols) {
        throw vm_error("matrix_sub: shapes must match", ctx.pc);
    }
    std::vector<std::vector<double>> out = empty_grid(a.rows, a.cols);
    for (std::size_t r = 0; r < a.rows; ++r) {
        for (std::size_t c = 0; c < a.cols; ++c) {
            out[r][c] = a.values[r][c] - b.values[r][c];
        }
    }
    return from_values(ctx, out);
}

value n_scale(native_context& ctx, const value* args, std::size_t) {
    const matrix_view a = read_matrix(ctx, args[0], "matrix_scale");
    const double factor = want_real(ctx, args[1], "matrix_scale");
    std::vector<std::vector<double>> out = empty_grid(a.rows, a.cols);
    for (std::size_t r = 0; r < a.rows; ++r) {
        for (std::size_t c = 0; c < a.cols; ++c) {
            out[r][c] = a.values[r][c] * factor;
        }
    }
    return from_values(ctx, out);
}

value n_mul(native_context& ctx, const value* args, std::size_t) {
    const matrix_view a = read_matrix(ctx, args[0], "matrix_mul");
    const matrix_view b = read_matrix(ctx, args[1], "matrix_mul");
    if (a.cols != b.rows) {
        throw vm_error("matrix_mul: inner dimensions must match", ctx.pc);
    }
    return from_values(ctx, multiply(a.values, b.values));
}

value n_transpose(native_context& ctx, const value* args, std::size_t) {
    const matrix_view a = read_matrix(ctx, args[0], "matrix_transpose");
    return from_values(ctx, transpose(a.values));
}

value n_dot(native_context& ctx, const value* args, std::size_t) {
    const std::vector<double> a = read_vector(ctx, args[0], "matrix_dot");
    const std::vector<double> b = read_vector(ctx, args[1], "matrix_dot");
    if (a.size() != b.size()) {
        throw vm_error("matrix_dot: vectors must have equal length", ctx.pc);
    }
    double total = 0.0;
    for (std::size_t i = 0; i < a.size(); ++i) {
        total += a[i] * b[i];
    }
    return real(ctx, total);
}

value n_cross(native_context& ctx, const value* args, std::size_t) {
    const std::vector<double> a = read_vector(ctx, args[0], "matrix_cross");
    const std::vector<double> b = read_vector(ctx, args[1], "matrix_cross");
    if (a.size() != 3 || b.size() != 3) {
        throw vm_error("matrix_cross: vectors must have length three", ctx.pc);
    }
    std::vector<double> out(3);
    out[0] = a[1] * b[2] - a[2] * b[1];
    out[1] = a[2] * b[0] - a[0] * b[2];
    out[2] = a[0] * b[1] - a[1] * b[0];
    std::vector<value> items;
    items.reserve(3);
    for (double item : out) {
        items.push_back(real(ctx, item));
    }
    return list(ctx, items);
}

value n_norm(native_context& ctx, const value* args, std::size_t) {
    const matrix_view a = read_matrix(ctx, args[0], "matrix_norm");
    double total = 0.0;
    for (const std::vector<double>& row : a.values) {
        for (double item : row) {
            total += item * item;
        }
    }
    return real(ctx, std::sqrt(total));
}

value n_trace(native_context& ctx, const value* args, std::size_t) {
    const matrix_view a = read_matrix(ctx, args[0], "matrix_trace");
    require_square(a, "matrix_trace", ctx);
    double total = 0.0;
    for (std::size_t i = 0; i < a.rows; ++i) {
        total += a.values[i][i];
    }
    return real(ctx, total);
}

value n_determinant(native_context& ctx, const value* args, std::size_t) {
    const matrix_view a = read_matrix(ctx, args[0], "matrix_determinant");
    require_square(a, "matrix_determinant", ctx);
    std::vector<std::vector<double>> work = a.values;
    bool singular = false;
    const double determinant = reduce(work, 0, singular);
    return real(ctx, singular ? 0.0 : determinant);
}

value n_inverse(native_context& ctx, const value* args, std::size_t) {
    const matrix_view a = read_matrix(ctx, args[0], "matrix_inverse");
    require_square(a, "matrix_inverse", ctx);
    std::vector<std::vector<double>> left = a.values;
    std::vector<std::vector<double>> right = identity(a.rows);
    const std::size_t n = a.rows;
    for (std::size_t col = 0; col < n; ++col) {
        std::size_t pivot = col;
        for (std::size_t r = col + 1; r < n; ++r) {
            if (std::fabs(left[r][col]) > std::fabs(left[pivot][col])) {
                pivot = r;
            }
        }
        if (std::fabs(left[pivot][col]) <= pivot_epsilon) {
            throw vm_error("matrix_inverse: matrix is singular", ctx.pc);
        }
        if (pivot != col) {
            std::swap(left[pivot], left[col]);
            std::swap(right[pivot], right[col]);
        }
        const double scale = left[col][col];
        for (std::size_t c = 0; c < n; ++c) {
            left[col][c] /= scale;
            right[col][c] /= scale;
        }
        for (std::size_t r = 0; r < n; ++r) {
            if (r == col) {
                continue;
            }
            const double factor = left[r][col];
            if (factor == 0.0) {
                continue;
            }
            for (std::size_t c = 0; c < n; ++c) {
                left[r][c] -= factor * left[col][c];
                right[r][c] -= factor * right[col][c];
            }
        }
    }
    return from_values(ctx, right);
}

value n_solve(native_context& ctx, const value* args, std::size_t) {
    const matrix_view a = read_matrix(ctx, args[0], "matrix_solve");
    require_square(a, "matrix_solve", ctx);
    const std::size_t n = a.rows;

    object_header* b = want_list(ctx, args[1], "matrix_solve");
    if (b->length == 0) {
        throw vm_error("matrix_solve: right hand side is empty", ctx.pc);
    }
    const object_header* first = ctx.h.object_of(list_data(b)[0]);
    const bool vector_rhs =
        first == nullptr || first->kind != obj_kind::list;
    std::vector<std::vector<double>> rhs;
    if (vector_rhs) {
        std::vector<double> column = read_vector(ctx, args[1], "matrix_solve");
        if (column.size() != n) {
            throw vm_error("matrix_solve: right hand side length must match",
                           ctx.pc);
        }
        rhs = empty_grid(n, 1);
        for (std::size_t r = 0; r < n; ++r) {
            rhs[r][0] = column[r];
        }
    } else {
        const matrix_view matrix_b = read_matrix(ctx, args[1], "matrix_solve");
        if (matrix_b.rows != n) {
            throw vm_error("matrix_solve: right hand side rows must match",
                           ctx.pc);
        }
        rhs = matrix_b.values;
    }

    std::vector<std::vector<double>> out;
    out = solve_system(ctx, a.values, rhs);
    if (vector_rhs) {
        std::vector<value> items;
        items.reserve(n);
        for (std::size_t r = 0; r < n; ++r) {
            items.push_back(real(ctx, out[r][0]));
        }
        return list(ctx, items);
    }
    return from_values(ctx, out);
}

value n_pow(native_context& ctx, const value* args, std::size_t) {
    const matrix_view a = read_matrix(ctx, args[0], "matrix_pow");
    require_square(a, "matrix_pow", ctx);
    const std::int64_t exponent = want_int(ctx, args[1], "matrix_pow");
    if (exponent < 0) {
        throw vm_error("matrix_pow: exponent must not be negative", ctx.pc);
    }
    std::vector<std::vector<double>> result = identity(a.rows);
    std::vector<std::vector<double>> base = a.values;
    std::uint64_t remaining = static_cast<std::uint64_t>(exponent);
    while (remaining != 0) {
        if ((remaining & 1U) != 0) {
            result = multiply(result, base);
        }
        remaining >>= 1;
        if (remaining != 0) {
            base = multiply(base, base);
        }
    }
    return from_values(ctx, result);
}

} // namespace

const native_entry matrix_native_table[] = {
    {"matrix_new", 2, n_new, 2, 3},
    {"matrix_identity", 1, n_identity},
    {"matrix_shape", 1, n_shape},
    {"matrix_rows", 1, n_rows},
    {"matrix_cols", 1, n_cols},
    {"matrix_get", 3, n_get},
    {"matrix_set", 4, n_set},
    {"matrix_add", 2, n_add},
    {"matrix_sub", 2, n_sub},
    {"matrix_scale", 2, n_scale},
    {"matrix_mul", 2, n_mul},
    {"matrix_transpose", 1, n_transpose},
    {"matrix_dot", 2, n_dot},
    {"matrix_cross", 2, n_cross},
    {"matrix_norm", 1, n_norm},
    {"matrix_trace", 1, n_trace},
    {"matrix_determinant", 1, n_determinant},
    {"matrix_inverse", 1, n_inverse},
    {"matrix_solve", 2, n_solve},
    {"matrix_pow", 2, n_pow},
};

const std::size_t matrix_native_count =
    sizeof(matrix_native_table) / sizeof(matrix_native_table[0]);

} // namespace virex
