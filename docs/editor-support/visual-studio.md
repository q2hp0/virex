# visual studio

## syntax highlighting

visual studio can consume textmate grammars through a vsix extension. the grammar is provided at `editors/visual-studio/Grammars/virex.tmLanguage.json`.

a minimal integration path:

1. create a vsix extensibility project.
2. include the grammar file as content.
3. register it via a `.pkgdef` for `.vx` content type.
4. build and install the vsix.

## lsp

visual studio supports language servers via `ILanguageClient` (`Microsoft.VisualStudio.LanguageServer.Client`).

1. create a vsix that implements `ILanguageClient`.
2. launch `virex lsp`.
3. activate on `.vx` content type.

## notes

this repo provides the grammar and integration guidance; a full prebuilt vsix is not included yet. the lsp command is the same cross-editor: `virex lsp`.
