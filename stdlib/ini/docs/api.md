# ini

pure-virex ini documents. import with `--include stdlib/ini/src` and
`import "ini.vx";`.

the `ini` names conflict with the host ini natives, so this module uses the
`cfg_` prefix. a document keeps a map of section maps plus the order sections
first appeared, which makes writing a parsed document stable.

## functions

- `cfg_new()` builds a document with one empty `main` section.
- `cfg_read(text)` parses sections, comments and `key=value` lines.
- `cfg_set(config, section, key, value)` inserts or replaces a value.
- `cfg_has(config, section, key)` and `cfg_get(config, section, key)` read values.
- `cfg_sections(config)` lists section names in order.
- `cfg_keys(config, section)` lists the keys in one section.
- `cfg_to_string(config)` writes the document back to text.

## limits

values are plain strings and no type conversion happens during parsing. lines
without `=`, malformed section headers and comments starting with `#` or `;`
are skipped. key order follows the host map implementation.
