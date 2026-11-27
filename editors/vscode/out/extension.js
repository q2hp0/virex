"use strict";
Object.defineProperty(exports, "__esModule", { value: true });
exports.activate = activate;
exports.deactivate = deactivate;
const vscode_1 = require("vscode");
const node_1 = require("vscode-languageclient/node");
let client;
function activate(context) {
    const config = vscode_1.workspace.getConfiguration("virex");
    const command = config.get("lsp.path", "virex");
    const args = config.get("lsp.args", ["lsp"]);
    const serverOptions = {
        command,
        args,
        options: {},
    };
    const clientOptions = {
        documentSelector: [{ scheme: "file", language: "virex" }],
        synchronize: {
            fileEvents: vscode_1.workspace.createFileSystemWatcher("**/*.vx"),
        },
    };
    client = new node_1.LanguageClient("virex", "Virex Language Server", serverOptions, clientOptions);
    void client.start();
    context.subscriptions.push({
        dispose: () => {
            void client?.stop();
        },
    });
}
function deactivate() {
    if (!client) {
        return undefined;
    }
    return client.stop();
}
//# sourceMappingURL=extension.js.map