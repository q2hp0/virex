# html

pure-virex html text helpers. import with `--include stdlib/html/src` and
`import "html.vx";`.

these helpers escape and assemble markup text. they do not parse html and they
do not validate tag names.

## functions

- `html_escape(text)` escapes the five common markup characters.
- `html_unescape(text)` reverses those entities, with `&amp;` handled last.
- `html_attrs(attrs)` renders sorted attributes from a map.
- `html_attr(name, value)` renders one attribute.
- `html_tag(name, attrs, body)` renders an element around escaped plain text.
- `html_self(name, attrs)` renders a self closing element.
- `html_comment(text)` renders a comment and splits double dashes.
- `html_link(url, label)` renders an anchor with an escaped href.

## limits

`html_tag` treats the body as plain text, so pass already built markup through
a different path when nesting elements. attribute names are written as given.
