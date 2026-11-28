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
- lsp: completion, hover, definition and declaration across open buffers, type definition, implementation, references across open buffers, diagnostics, document symbols, workspace symbols, semantic tokens (full, range and delta), call hierarchy (incoming and outgoing calls), rename, signature help, formatting including selected ranges, folding ranges, document links, selection ranges, inlay hints, code actions, reference-count code lenses
