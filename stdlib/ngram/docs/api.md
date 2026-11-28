# ngram

pure-virex n-gram counts over plain text. import with
`--include stdlib/ngram/src` and `import "ngram.vx";`.

tokens are lower case alphanumeric runs, and a gram is the tokens joined by
one space. the default word splitter is shared with other text helpers only
by convention, not by import.

## functions

- `ng_words(text)` splits text into tokens.
- `ng_build(text, size)` returns a map of gram to count.
- `ng_count(model, gram)` reads a count safely.
- `ng_top(model, limit)` returns `[count, gram]` pairs sorted by frequency.
- `ng_overlap(left, right, size)` counts shared grams using the smaller count.

## limits

there is no padding, unicode segmentation or smoothing. a non positive size
builds an empty model.
