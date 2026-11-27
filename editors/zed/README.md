# zed setup for virex

zed has built-in lsp support and can use tree-sitter grammars through extensions.

## quick setup (lsp)

1. install/build `virex` and make sure `virex lsp` works.
2. configure zed to use `virex lsp` for `.vx` files via zed lsp settings/extension as appropriate for your zed version.

example lsp settings shape (adjust to your zed version):

```json
{
  "lsp": {
    "virex-lsp": {
      "binary": {
        "path": "/absolute/path/to/virex/build/virex",
        "arguments": ["lsp"]
      }
    }
  },
  "languages": {
    "Virex": {
      "language_servers": ["virex-lsp"]
    }
  }
}
```

## tree-sitter

the canonical grammar lives in `grammars/tree-sitter-virex/`. a full zed extension can package this grammar + highlights; until then, lsp gives diagnostics, hover, symbols, rename, formatting, and more.

## notes

- file extension: `.vx`
- keep grammar synced with `language-spec/virex-language.md`
