# other editors / generic lsp

any editor that supports lsp or custom grammars can integrate virex.

## generic lsp

- command: `virex lsp`
- transport: stdio
- language id: `virex`
- file extension: `.vx`

## generic grammar

- textmate grammar: `grammars/textmate/virex.tmLanguage.json`
- tree-sitter grammar: `grammars/tree-sitter-virex/`

## zed / helix / lapce / others

most modern editors support either tree-sitter or lsp. use the provided grammar and point the lsp client at `virex lsp` with filetype `virex` and extension `.vx`.

if an editor needs a specific manifest format, add a small adapter under `editors/<editor>/` that reuses the canonical grammar/spec.
