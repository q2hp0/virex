# textwrap

pure-virex greedy text wrapping. import with `--include stdlib/textwrap/src`
and `import "textwrap.vx";`.

words are kept whole and existing lines are wrapped independently. a word
longer than the requested width stays on its own line.

## functions

- `wrap_words(text)` splits on ascii whitespace and drops empty fields.
- `wrap_line(text, width)` wraps one line into a list of lines.
- `wrap_text(text, width)` wraps every input line and flattens the result.
- `wrap_indent(lines, prefix)` prefixes each line.
- `wrap_bullets(lines, marker)` prefixes each line with a marker and a space.
- `wrap_join(lines)` joins lines with newlines.

## limits

the wrapper counts string bytes, so wide unicode glyphs may look shorter than
their display width. there is no hyphenation or hanging indent support.
