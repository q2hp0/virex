# textstats

pure-virex text counts and word frequencies. import with
`--include stdlib/textstats/src` and `import "textstats.vx";`.

words are lower case alphanumeric runs, and punctuation only separates them.

## functions

- `ts_line_count(text)`, `ts_word_count(text)` and `ts_char_count(text)` count
  simple units.
- `ts_words(text)` returns the token list.
- `ts_frequencies(text)` returns a map of word counts.
- `ts_top(frequencies, limit)` returns `[count, word]` pairs sorted by count
  and then word.
- `ts_average_word_length(text)` returns a rounded down average.

## limits

there is no unicode segmentation, stemming or sentence detection. wide glyphs
count as multiple bytes because strings are byte oriented.
