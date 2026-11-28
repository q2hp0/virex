# template

pure-virex runtime string templates. import with `--include stdlib/template/src`
and `import "template.vx";`.

placeholders look like `${name}` and are replaced from a map at render time.
because the language itself interpolates `${...}` in source strings, write a
literal placeholder in source as `\${name}`.

## functions

- `template_render(source, values)` replaces each placeholder with
  `str(get(values, name))`, or leaves it untouched when the key is missing.
- `template_names(source)` returns placeholder names in first-seen order with
  duplicates removed.
- `template_escape(value)` escapes the five html-sensitive characters.

## limits

a placeholder without a closing brace keeps the remaining text verbatim.
nested placeholders are not supported, and names are matched exactly with no
trimming or default values.
