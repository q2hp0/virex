#include "stdlib/native/stats/stats_native.h"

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

std::vector<double> read_numbers(native_context& ctx, value input,
                                 const char* what, bool allow_empty) {
    object_header* source = want_list(ctx, input, what);
    if (source->length == 0 && !allow_empty) {
        throw vm_error(std::string(what) + ": list must not be empty", ctx.pc);
    }
    std::vector<double> out;
    out.reserve(source->length);
    for (std::uint32_t i = 0; i < source->length; ++i) {
        out.push_back(want_real(ctx, list_data(source)[i], what));
    }
    return out;
}

double sum_of(const std::vector<double>& values) {
    double total = 0.0;
    for (double item : values) {
        total += item;
    }
    return total;
}

double mean_of(const std::vector<double>& values) {
    return sum_of(values) / static_cast<double>(values.size());
}

// population variance, matching math_variance.
double variance_of(const std::vector<double>& values, double mean) {
    double total = 0.0;
    for (double item : values) {
        const double delta = item - mean;
        total += delta * delta;
    }
    return total / static_cast<double>(values.size());
}

double median_of(const std::vector<double>& sorted) {
    const std::size_t middle = sorted.size() / 2;
    if (sorted.size() % 2 == 1) {
        return sorted[middle];
    }
    return (sorted[middle - 1] + sorted[middle]) / 2.0;
}

// r-7 / excel inclusive percentile: place the rank at (n - 1) * p / 100 and
// blend the two neighbouring samples.
double percentile_of(const std::vector<double>& sorted, double p) {
    if (sorted.size() == 1) {
        return sorted[0];
    }
    const double position =
        static_cast<double>(sorted.size() - 1) * p / 100.0;
    const std::size_t low = static_cast<std::size_t>(std::floor(position));
    const std::size_t high = static_cast<std::size_t>(std::ceil(position));
    if (low == high) {
        return sorted[low];
    }
    const double fraction = position - static_cast<double>(low);
    return sorted[low] + (sorted[high] - sorted[low]) * fraction;
}

double require_percentile(native_context& ctx, value input,
                          const char* what) {
    const double p = want_real(ctx, input, what);
    if (!(p >= 0.0 && p <= 100.0)) {
        throw vm_error(std::string(what) + ": percentile must be within 0 and 100",
                       ctx.pc);
    }
    return p;
}

value n_summary(native_context& ctx, const value* args, std::size_t) {
    const std::vector<double> values =
        read_numbers(ctx, args[0], "stats_summary", false);
    std::vector<double> sorted = values;
    std::sort(sorted.begin(), sorted.end());
    const double total = sum_of(values);
    const double mean = total / static_cast<double>(values.size());
    const double variance = variance_of(values, mean);
    const double q1 = percentile_of(sorted, 25.0);
    const double q3 = percentile_of(sorted, 75.0);

    object_header* out = ctx.h.alloc_map();
    set_text(ctx, out, "count",
             make_int(static_cast<std::int64_t>(values.size())));
    set_text(ctx, out, "sum", real(ctx, total));
    set_text(ctx, out, "mean", real(ctx, mean));
    set_text(ctx, out, "min", real(ctx, sorted.front()));
    set_text(ctx, out, "max", real(ctx, sorted.back()));
    set_text(ctx, out, "range", real(ctx, sorted.back() - sorted.front()));
    set_text(ctx, out, "median", real(ctx, median_of(sorted)));
    set_text(ctx, out, "variance", real(ctx, variance));
    set_text(ctx, out, "stddev", real(ctx, std::sqrt(variance)));
    set_text(ctx, out, "q1", real(ctx, q1));
    set_text(ctx, out, "q3", real(ctx, q3));
    return make_obj(out);
}

value n_percentile(native_context& ctx, const value* args, std::size_t) {
    std::vector<double> values =
        read_numbers(ctx, args[0], "stats_percentile", false);
    const double p = require_percentile(ctx, args[1], "stats_percentile");
    std::sort(values.begin(), values.end());
    return real(ctx, percentile_of(values, p));
}

value n_quartiles(native_context& ctx, const value* args, std::size_t) {
    std::vector<double> values =
        read_numbers(ctx, args[0], "stats_quartiles", false);
    std::sort(values.begin(), values.end());
    const double q1 = percentile_of(values, 25.0);
    const double q2 = percentile_of(values, 50.0);
    const double q3 = percentile_of(values, 75.0);
    object_header* out = ctx.h.alloc_map();
    set_text(ctx, out, "q1", real(ctx, q1));
    set_text(ctx, out, "q2", real(ctx, q2));
    set_text(ctx, out, "q3", real(ctx, q3));
    set_text(ctx, out, "iqr", real(ctx, q3 - q1));
    return make_obj(out);
}

value n_mode(native_context& ctx, const value* args, std::size_t) {
    std::vector<double> values =
        read_numbers(ctx, args[0], "stats_mode", false);
    std::sort(values.begin(), values.end());
    double best = values.front();
    std::size_t best_count = 0;
    std::size_t at = 0;
    while (at < values.size()) {
        std::size_t end = at + 1;
        while (end < values.size() && values[end] == values[at]) {
            ++end;
        }
        const std::size_t count = end - at;
        // the list is sorted, so a strict comparison keeps the smallest value
        // when two runs have the same height.
        if (count > best_count) {
            best_count = count;
            best = values[at];
        }
        at = end;
    }
    return real(ctx, best);
}

value n_range(native_context& ctx, const value* args, std::size_t) {
    const std::vector<double> values =
        read_numbers(ctx, args[0], "stats_range", false);
    const auto bounds = std::minmax_element(values.begin(), values.end());
    return real(ctx, *bounds.second - *bounds.first);
}

value n_zscore(native_context& ctx, const value* args, std::size_t) {
    const double item = want_real(ctx, args[0], "stats_zscore");
    const double mean = want_real(ctx, args[1], "stats_zscore");
    const double deviation = want_real(ctx, args[2], "stats_zscore");
    if (!(deviation > 0.0)) {
        throw vm_error("stats_zscore: standard deviation must be positive",
                       ctx.pc);
    }
    return real(ctx, (item - mean) / deviation);
}

value n_normalize(native_context& ctx, const value* args, std::size_t) {
    const std::vector<double> values =
        read_numbers(ctx, args[0], "stats_normalize", false);
    const double mean = mean_of(values);
    const double variance = variance_of(values, mean);
    const double deviation = std::sqrt(variance);
    std::vector<value> items;
    items.reserve(values.size());
    for (double item : values) {
        // a constant series has no spread, so every z score is zero rather
        // than a division by zero.
        items.push_back(real(ctx, deviation == 0.0 ? 0.0
                                                   : (item - mean) / deviation));
    }
    return list(ctx, items);
}

std::pair<std::vector<double>, std::vector<double>> paired_series(
    native_context& ctx, const value* args, const char* what,
    std::size_t minimum) {
    const std::vector<double> xs = read_numbers(ctx, args[0], what, false);
    const std::vector<double> ys = read_numbers(ctx, args[1], what, false);
    if (xs.size() != ys.size()) {
        throw vm_error(std::string(what) + ": series must have equal length",
                       ctx.pc);
    }
    if (xs.size() < minimum) {
        throw vm_error(std::string(what) + ": series is too short", ctx.pc);
    }
    return {xs, ys};
}

value n_covariance(native_context& ctx, const value* args, std::size_t) {
    const auto pair = paired_series(ctx, args, "stats_covariance", 1);
    const double mean_x = mean_of(pair.first);
    const double mean_y = mean_of(pair.second);
    double total = 0.0;
    for (std::size_t i = 0; i < pair.first.size(); ++i) {
        total += (pair.first[i] - mean_x) * (pair.second[i] - mean_y);
    }
    return real(ctx, total / static_cast<double>(pair.first.size()));
}

value n_correlation(native_context& ctx, const value* args, std::size_t) {
    const auto pair = paired_series(ctx, args, "stats_correlation", 2);
    const double mean_x = mean_of(pair.first);
    const double mean_y = mean_of(pair.second);
    double sxx = 0.0;
    double syy = 0.0;
    double sxy = 0.0;
    for (std::size_t i = 0; i < pair.first.size(); ++i) {
        const double dx = pair.first[i] - mean_x;
        const double dy = pair.second[i] - mean_y;
        sxx += dx * dx;
        syy += dy * dy;
        sxy += dx * dy;
    }
    if (!(sxx > 0.0) || !(syy > 0.0)) {
        throw vm_error("stats_correlation: a series has no spread", ctx.pc);
    }
    return real(ctx, sxy / std::sqrt(sxx * syy));
}

value n_linear_fit(native_context& ctx, const value* args, std::size_t) {
    const auto pair = paired_series(ctx, args, "stats_linear_fit", 2);
    const double mean_x = mean_of(pair.first);
    const double mean_y = mean_of(pair.second);
    double sxx = 0.0;
    double syy = 0.0;
    double sxy = 0.0;
    for (std::size_t i = 0; i < pair.first.size(); ++i) {
        const double dx = pair.first[i] - mean_x;
        const double dy = pair.second[i] - mean_y;
        sxx += dx * dx;
        syy += dy * dy;
        sxy += dx * dy;
    }
    if (!(sxx > 0.0)) {
        throw vm_error("stats_linear_fit: x values have no spread", ctx.pc);
    }
    const double slope = sxy / sxx;
    const double intercept = mean_y - slope * mean_x;
    const double r2 = syy > 0.0 ? (sxy * sxy) / (sxx * syy) : 0.0;
    object_header* out = ctx.h.alloc_map();
    set_text(ctx, out, "slope", real(ctx, slope));
    set_text(ctx, out, "intercept", real(ctx, intercept));
    set_text(ctx, out, "r2", real(ctx, r2));
    return make_obj(out);
}

value n_histogram(native_context& ctx, const value* args, std::size_t argc) {
    const std::vector<double> values =
        read_numbers(ctx, args[0], "stats_histogram", false);
    const std::int64_t requested = want_int(ctx, args[1], "stats_histogram");
    if (requested < 1 || requested > 10000) {
        throw vm_error("stats_histogram: bins must be between 1 and 10000",
                       ctx.pc);
    }
    const std::size_t bins = static_cast<std::size_t>(requested);

    double low = 0.0;
    double high = 0.0;
    if (argc == 3) {
        throw vm_error("stats_histogram: low and high must be given together",
                       ctx.pc);
    }
    if (argc == 4) {
        low = want_real(ctx, args[2], "stats_histogram");
        high = want_real(ctx, args[3], "stats_histogram");
    } else {
        const auto bounds = std::minmax_element(values.begin(), values.end());
        low = *bounds.first;
        high = *bounds.second;
    }
    if (!(low < high)) {
        throw vm_error("stats_histogram: low must be below high", ctx.pc);
    }

    std::vector<value> counts(bins, make_int(0));
    const double width = (high - low) / static_cast<double>(bins);
    for (double item : values) {
        if (item < low || item > high) {
            continue;
        }
        double position = (item - low) / width;
        if (!(position >= 0.0)) {
            position = 0.0;
        }
        std::size_t bin = static_cast<std::size_t>(std::floor(position));
        if (bin >= bins) {
            bin = bins - 1;
        }
        counts[bin] = make_int(int_of(counts[bin]) + 1);
    }
    return list(ctx, counts);
}

value n_moving_average(native_context& ctx, const value* args,
                       std::size_t) {
    const std::vector<double> values =
        read_numbers(ctx, args[0], "stats_moving_average", false);
    const std::int64_t requested =
        want_int(ctx, args[1], "stats_moving_average");
    if (requested < 1 ||
        requested > static_cast<std::int64_t>(values.size())) {
        throw vm_error(
            "stats_moving_average: window must be between 1 and the length",
            ctx.pc);
    }
    const std::size_t window = static_cast<std::size_t>(requested);
    std::vector<value> out;
    out.reserve(values.size() - window + 1);
    double total = 0.0;
    for (std::size_t i = 0; i < values.size(); ++i) {
        total += values[i];
        if (i >= window) {
            total -= values[i - window];
        }
        if (i + 1 >= window) {
            out.push_back(real(ctx, total / static_cast<double>(window)));
        }
    }
    return list(ctx, out);
}

value n_rank(native_context& ctx, const value* args, std::size_t) {
    const std::vector<double> values =
        read_numbers(ctx, args[0], "stats_rank", false);
    std::vector<std::pair<double, std::size_t>> ordered;
    ordered.reserve(values.size());
    for (std::size_t i = 0; i < values.size(); ++i) {
        ordered.push_back({values[i], i});
    }
    std::sort(ordered.begin(), ordered.end(),
              [](const std::pair<double, std::size_t>& a,
                 const std::pair<double, std::size_t>& b) {
                  if (a.first != b.first) {
                      return a.first < b.first;
                  }
                  return a.second < b.second;
              });
    std::vector<value> out(values.size(), make_int(0));
    std::size_t at = 0;
    while (at < ordered.size()) {
        std::size_t end = at + 1;
        while (end < ordered.size() &&
               ordered[end].first == ordered[at].first) {
            ++end;
        }
        const double rank =
            (static_cast<double>(at + 1) + static_cast<double>(end)) / 2.0;
        for (std::size_t i = at; i < end; ++i) {
            out[ordered[i].second] = real(ctx, rank);
        }
        at = end;
    }
    return list(ctx, out);
}

} // namespace

const native_entry stats_native_table[] = {
    {"stats_summary", 1, n_summary},
    {"stats_percentile", 2, n_percentile},
    {"stats_quartiles", 1, n_quartiles},
    {"stats_mode", 1, n_mode},
    {"stats_range", 1, n_range},
    {"stats_zscore", 3, n_zscore},
    {"stats_normalize", 1, n_normalize},
    {"stats_covariance", 2, n_covariance},
    {"stats_correlation", 2, n_correlation},
    {"stats_linear_fit", 2, n_linear_fit},
    {"stats_histogram", 2, n_histogram, 2, 4},
    {"stats_moving_average", 2, n_moving_average},
    {"stats_rank", 1, n_rank},
};

const std::size_t stats_native_count =
    sizeof(stats_native_table) / sizeof(stats_native_table[0]);

} // namespace virex
