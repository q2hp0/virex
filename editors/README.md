# virex editor integrations

this directory contains editor and ide integrations for virex (`.vx`).

## structure

- `vscode/` - vscode extension (textmate grammar + lsp client)
- `neovim/` - neovim filetype/syntax and lsp setup helpers
- `vim/` - vim filetype/syntax
- `sublime/` - sublime text syntax
- `emacs/` - emacs major mode
- `jetbrains/` - textmate bundle for jetbrains ides
- `visual-studio/` - textmate grammar and integration notes for visual studio
- `zed/` - zed lsp/tree-sitter setup notes
- `helix/` - helix languages.toml and tree-sitter setup notes
- `lapce/` - lapce lsp/tree-sitter setup notes

## shared assets

canonical grammars live in `grammars/`:

- `grammars/textmate/virex.tmLanguage.json`
- `grammars/tree-sitter-virex/`

language spec lives in `language-spec/virex-language.md`.

when virex syntax changes, update the spec and grammars first, then sync editor copies.
