# markdown

pure-virex markdown readers. import with `--include stdlib/markdown/src` and
`import "markdown.vx";`.

these are line based helpers rather than a full commonmark parser. fenced code
blocks are skipped so headings and links inside examples do not leak into the
results.

## functions

- `md_headings(text)` returns pairs of heading level and title.
- `md_links(text)` returns pairs of label and url.
- `md_inline_code(text)` lists code spans outside fenced blocks.
- `md_plain(text)` joins prose lines and removes simple emphasis markers.

## limits

markdown inside a link label is not parsed. emphasis removal handles backticks,
asterisks and underscores only, and fenced blocks are detected by a line that
starts with three backticks.
