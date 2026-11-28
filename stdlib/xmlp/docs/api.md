# xmlp

pure-virex reader for small xml documents. import with
`--include stdlib/xmlp/src` and `import "xmlp.vx";`.

the prefix keeps these helpers separate from the host xml natives. a parsed
node keeps its name, attribute map, direct text and child nodes.

## functions

- `xmlp_parse(text)` returns the root node, or `null` for malformed input.
- `xmlp_attr(node, key)` reads one attribute or `null`.
- `xmlp_find(node, name)` returns the first child with that name.
- `xmlp_to_string(node)` serializes the node back to compact xml.

## limits

there is no namespace support, entity decoding beyond escaping on output, or
mixed content handling. text directly around child elements is concatenated
into one text field, and an xml declaration is skipped.
