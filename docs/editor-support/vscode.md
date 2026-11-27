# vscode

## install

1. open `editors/vscode` in this repo.
2. install dependencies: `npm install`
3. compile: `npm run compile`
4. launch the extension in vscode extension development host, or package with `vsce package` and install the `.vsix`.

## configuration

- `virex.lsp.path`: path to `virex` executable (default: `virex`)
- `virex.lsp.args`: args for lsp (default: `["lsp"]`)

## features

- automatic `.vx` recognition
- textmate syntax highlighting
- lsp: completion, hover, definition, references, diagnostics, document symbols, workspace symbols, semantic tokens, rename, signature help, formatting, folding ranges, document links, selection ranges, inlay hints, code actions
