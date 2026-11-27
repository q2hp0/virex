# virex for visual studio

## syntax highlighting

visual studio supports textmate grammars through an extension. you can use this folder as a starting point:

1. create a vsix project (visual studio extensibility project).
2. include `Grammars/virex.tmLanguage.json`.
3. add a `pkgdef` that registers the grammar for the `.vx` extension.
4. build and install the vsix.

## lsp support

visual studio 2019+ supports language servers via `Microsoft.VisualStudio.LanguageServer.Client`:

1. create a vsix that implements `ILanguageClient`.
2. set the server command to `virex lsp`.
3. activate on `.vx` content type.

## quick setup (textmate)

if you have a textmate grammar extension installed, register `Grammars/virex.tmLanguage.json` and associate `.vx` with `source.virex`.
