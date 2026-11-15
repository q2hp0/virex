#include "test_harness.h"

#include "stdlib/native/eval.h"

void test_native_stats() {
    require_str(native_test::eval_output(R"VX(fn main() {
    let data = [2, 4, 4, 4, 5, 5, 7, 9];
    let s = stats_summary(data);
    println(get(s, "count"));
    println(get(s, "sum"));
    println(get(s, "mean"));
    println(get(s, "min"));
    println(get(s, "max"));
    println(get(s, "range"));
    println(get(s, "median"));
    println(get(s, "variance"));
    println(get(s, "stddev"));
    println(get(s, "q1"));
    println(get(s, "q3"));

    println(stats_percentile(data, 0));
    println(stats_percentile(data, 25));
    println(stats_percentile(data, 50));
    println(stats_percentile(data, 75));
    println(stats_percentile(data, 100));
    println(stats_percentile(data, 90) > 7.59);
    println(stats_percentile(data, 90) < 7.61);
    println(stats_percentile([1], 37));

    let q = stats_quartiles(data);
    println(get(q, "q1"));
    println(get(q, "q2"));
    println(get(q, "q3"));
    println(get(q, "iqr"));

    println(stats_mode(data));
    println(stats_mode([1, 1, 2, 2, 3]));
    println(stats_mode([5]));
    println(stats_range(data));

    println(stats_zscore(7, 5, 2));
    let z = stats_normalize(data);
    println(len(z));
    println(z[0]);
    println(z[1]);
    println(z[4]);
    println(z[6]);
    println(z[7]);
    let flat = stats_normalize([3, 3, 3]);
    println(flat[0]);
    println(flat[1]);
    println(flat[2]);

    let cov = stats_covariance([1, 2, 3], [2, 4, 6]);
    println(cov > 1.33);
    println(cov < 1.34);
    println(stats_covariance([4], [9]));
    let corr = stats_correlation([1, 2, 3], [2, 4, 6]);
    println(corr > 0.999);
    println(corr < 1.001);
    let back = stats_correlation([1, 2, 3], [6, 4, 2]);
    println(back < -0.999);
    println(back > -1.001);

    let fit = stats_linear_fit([1, 2, 3], [3, 5, 7]);
    println(get(fit, "slope"));
    println(get(fit, "intercept"));
    println(get(fit, "r2"));
    let noisy = stats_linear_fit([1, 2, 3], [2, 4, 5]);
    println(get(noisy, "slope"));
    println(get(noisy, "intercept") > 0.66);
    println(get(noisy, "intercept") < 0.67);
    println(get(noisy, "r2") > 0.964);
    println(get(noisy, "r2") < 0.965);
    let level = stats_linear_fit([1, 2, 3], [7, 7, 7]);
    println(get(level, "slope"));
    println(get(level, "intercept"));
    println(get(level, "r2"));

    let hist = stats_histogram([1, 2, 2, 3, 5, 9], 4, 0, 8);
    println(len(hist));
    println(hist[0]);
    println(hist[1]);
    println(hist[2]);
    println(hist[3]);
    let auto = stats_histogram([1, 2, 3], 3);
    println(auto[0]);
    println(auto[1]);
    println(auto[2]);
    let pair = stats_histogram([0, 1, 2, 3], 2);
    println(pair[0]);
    println(pair[1]);

    let move = stats_moving_average([1, 2, 3, 4, 5], 3);
    println(len(move));
    println(move[0]);
    println(move[1]);
    println(move[2]);
    let single = stats_moving_average([1, 2], 1);
    println(single[0]);
    println(single[1]);

    let ranks = stats_rank([10, 20, 20, 30]);
    println(len(ranks));
    println(ranks[0]);
    println(ranks[1]);
    println(ranks[2]);
    println(ranks[3]);
    let order = stats_rank([3, 1, 2]);
    println(order[0]);
    println(order[1]);
    println(order[2]);

    let one = stats_summary([5]);
    println(get(one, "count"));
    println(get(one, "variance"));
    println(get(one, "q1"));
    println(get(one, "q3"));
}
)VX"),
                "8\n40.0\n5.0\n2.0\n9.0\n7.0\n4.5\n4.0\n2.0\n4.0\n5.5\n2.0\n4.0\n4.5\n5.5\n9.0\n1\n1\n1.0\n4.0\n4.5\n5.5\n1.5\n4.0\n1.0\n5.0\n7.0\n1.0\n8\n-1.5\n-0.5\n0.0\n1.0\n2.0\n0.0\n0.0\n0.0\n1\n1\n0.0\n1\n1\n1\n1\n2.0\n1.0\n1.0\n1.5\n1\n1\n1\n1\n0.0\n7.0\n0.0\n4\n1\n3\n1\n0\n1\n1\n1\n2\n2\n3\n2.0\n3.0\n4.0\n1.0\n2.0\n4\n1.0\n2.5\n2.5\n4.0\n3.0\n1.0\n2.0\n1\n0.0\n5.0\n5.0\n",
                "descriptive statistics, fits and buckets agree");

    require(native_test::run_fails("fn main() { stats_summary([]); }\n"),
            "summary rejects an empty list");
    require(native_test::run_fails("fn main() { stats_summary(1); }\n"),
            "summary expects a list");
    require(native_test::run_fails("fn main() { stats_summary([1, \"x\"]); }\n"),
            "summary expects numbers");
    require(native_test::run_fails("fn main() { stats_percentile([], 50); }\n"),
            "percentile rejects an empty list");
    require(native_test::run_fails("fn main() { stats_percentile([1, 2], -1); }\n"),
            "a percentile below zero raises");
    require(native_test::run_fails("fn main() { stats_percentile([1, 2], 101); }\n"),
            "a percentile above one hundred raises");
    require(native_test::run_fails("fn main() { stats_percentile([1, 2], \"x\"); }\n"),
            "a percentile must be a number");
    require(native_test::run_fails("fn main() { stats_quartiles([]); }\n"),
            "quartiles reject an empty list");
    require(native_test::run_fails("fn main() { stats_mode([]); }\n"),
            "mode rejects an empty list");
    require(native_test::run_fails("fn main() { stats_range([]); }\n"),
            "range rejects an empty list");
    require(native_test::run_fails("fn main() { stats_zscore(1, 0, 0); }\n"),
            "a zero deviation raises");
    require(native_test::run_fails("fn main() { stats_zscore(1, 0, -2); }\n"),
            "a negative deviation raises");
    require(native_test::run_fails("fn main() { stats_zscore(\"x\", 0, 1); }\n"),
            "zscore expects numbers");
    require(native_test::run_fails("fn main() { stats_normalize([]); }\n"),
            "normalize rejects an empty list");
    require(native_test::run_fails("fn main() { stats_covariance([1, 2], [1]); }\n"),
            "covariance checks lengths");
    require(native_test::run_fails("fn main() { stats_covariance([], []); }\n"),
            "covariance rejects empty series");
    require(native_test::run_fails("fn main() { stats_correlation([1, 1], [2, 3]); }\n"),
            "correlation needs x spread");
    require(native_test::run_fails("fn main() { stats_correlation([1, 2], [2, 2]); }\n"),
            "correlation needs y spread");
    require(native_test::run_fails("fn main() { stats_correlation([1], [2]); }\n"),
            "correlation needs two points");
    require(native_test::run_fails("fn main() { stats_linear_fit([1, 1], [2, 3]); }\n"),
            "a fit needs x spread");
    require(native_test::run_fails("fn main() { stats_linear_fit([1, 2], [2]); }\n"),
            "a fit checks lengths");
    require(native_test::run_fails("fn main() { stats_linear_fit([1], [2]); }\n"),
            "a fit needs two points");
    require(native_test::run_fails("fn main() { stats_histogram([], 2); }\n"),
            "histogram rejects an empty list");
    require(native_test::run_fails("fn main() { stats_histogram([1, 2], 0); }\n"),
            "a zero bin count raises");
    require(native_test::run_fails("fn main() { stats_histogram([1, 2], 10001); }\n"),
            "a bin count above the limit raises");
    require(native_test::run_fails("fn main() { stats_histogram([1, 2], 2, 0); }\n"),
            "low without high raises");
    require(native_test::run_fails("fn main() { stats_histogram([1, 2], 2, 1, 1); }\n"),
            "an equal low and high raise");
    require(native_test::run_fails("fn main() { stats_histogram([1, 2], 2, 3, 1); }\n"),
            "low above high raises");
    require(native_test::run_fails("fn main() { stats_histogram([1, 2], 2, \"x\", 3); }\n"),
            "bounds must be numbers");
    require(native_test::run_fails("fn main() { stats_histogram([1, 2], \"x\"); }\n"),
            "bins must be an int");
    require(native_test::run_fails("fn main() { stats_moving_average([], 1); }\n"),
            "moving average rejects an empty list");
    require(native_test::run_fails("fn main() { stats_moving_average([1, 2], 0); }\n"),
            "a zero window raises");
    require(native_test::run_fails("fn main() { stats_moving_average([1, 2], 3); }\n"),
            "a window past the length raises");
    require(native_test::run_fails("fn main() { stats_moving_average([1, 2], \"x\"); }\n"),
            "a window must be an int");
    require(native_test::run_fails("fn main() { stats_rank([]); }\n"),
            "rank rejects an empty list");
    require(native_test::run_fails("fn main() { stats_rank([1, \"x\"]); }\n"),
            "rank expects numbers");
}
