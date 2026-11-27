# stats

pure-virex statistics recipes over the existing native summary functions.
import with `--include stdlib/stats/src` and `import "stats.vx";`.

the `stat_*` wrappers keep names short and add a few derived helpers. results
that are not whole numbers are printed as floats by the vm.

## functions

- `stat_summary(xs)` returns the full native summary map.
- `stat_count`, `stat_mean`, `stat_median`, `stat_variance`, `stat_stddev`,
  `stat_min`, `stat_max` and `stat_range` read single fields from it.
- `stat_percentile(xs, p)` and `stat_quartiles(xs)` cover ranked values.
- `stat_iqr(xs)` returns `q3 - q1`.
- `stat_outliers(xs)` uses the usual `1.5 * iqr` fences.
- `stat_mode(xs)` and `stat_rank(xs)` report repeated values and ranks.
- `stat_standardize(xs)` returns z scores for a whole list.
- `stat_zscore(value, mean, stddev)` scores one value.
- `stat_correlation(a, b)` and `stat_linear_fit(a, b)` compare two lists.
- `stat_moving_average(xs, width)` smooths a series.
- `stat_describe(xs)` keeps count, mean, median and stddev in one map.

## limits

empty lists are rejected by the underlying native functions. percentile `p`
is interpreted by the native implementation; callers should pass a value
between zero and one.
