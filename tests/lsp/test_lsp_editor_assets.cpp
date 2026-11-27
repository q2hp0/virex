#include "test_harness.h"

#include "common/json_writer.h"

#include <fstream>
#include <sstream>
#include <string>

namespace {

std::string read_file(const std::string& path) {
    std::ifstream in(path);
    std::ostringstream ss;
    ss << in.rdbuf();
    return ss.str();
}

bool contains(const std::string& hay, const std::string& needle) {
    return hay.find(needle) != std::string::npos;
}

} // namespace

void test_lsp_editor_assets() {
    const std::string root = VIREX_SOURCE_DIR;

    // language spec exists and mentions core constructs
    {
        const std::string spec = read_file(root + "/language-spec/virex-language.md");
        require(!spec.empty(), "language spec readable");
        require(contains(spec, "fn type interface var let import"), "spec keywords");
        require(contains(spec, "true false null"), "spec literals");
        require(contains(spec, ".vx"), "spec extension");
        require(contains(spec, "`++ --`"), "spec increment operators");
        require(contains(spec, "defer f(args)"), "spec defer statement");
        require(contains(spec, "&&= ||="), "spec logical assignments");
    }

    // editor docs list the lsp features that the server really advertises
    {
        const std::string docs = read_file(root + "/docs/editor-support/README.md");
        require(contains(docs, "folding ranges"), "editor docs mention folding ranges");
        require(contains(docs, "document links"), "editor docs mention document links");
        require(contains(docs, "selection ranges"), "editor docs mention selection ranges");
        require(contains(docs, "inlay hints"), "editor docs mention inlay hints");
        require(contains(docs, "code actions"), "editor docs mention code actions");
    }

    // textmate grammar is valid json and contains core patterns
    {
        const std::string g = read_file(root + "/grammars/textmate/virex.tmLanguage.json");
        require(!g.empty(), "textmate grammar readable");
        virex::json_value out;
        std::string err;
        require(virex::json_value::parse(g, out, err), "textmate grammar is valid json");
        require(contains(g, "source.virex"), "textmate scope");
        require(contains(g, "keyword.control.virex"), "textmate keyword scope");
        require(contains(g, "comment.line.double-slash.virex"), "textmate comment scope");
        require(contains(g, "entity.name.function.virex"), "textmate function scope");
        require(contains(g, "fn|type|interface|let|var|import|implements"), "textmate decl keywords");
        require(contains(g, "throw|defer|in"), "textmate defer keyword");
        require(contains(g, "--"), "textmate decrement operator");
    }

    // tree-sitter grammar and queries exist
    {
        const std::string grammar = read_file(root + "/grammars/tree-sitter-virex/grammar.js");
        require(!grammar.empty(), "tree-sitter grammar readable");
        require(contains(grammar, "name: 'virex'"), "tree-sitter name");
        require(contains(grammar, "source_file"), "tree-sitter source_file");
        require(contains(grammar, "function_declaration"), "tree-sitter function");
        require(contains(grammar, "type_declaration"), "tree-sitter type");
        require(contains(grammar, "interface_declaration"), "tree-sitter interface");
        require(contains(grammar, "update_expression"), "tree-sitter update expression");
        require(contains(grammar, "defer_statement"), "tree-sitter defer statement");
        require(contains(grammar, "'&&='"), "tree-sitter logical assignments");

        const std::string hl = read_file(root + "/grammars/tree-sitter-virex/queries/highlights.scm");
        require(!hl.empty(), "tree-sitter highlights readable");
        require(contains(hl, "@keyword"), "highlights keyword");
        require(contains(hl, "@function"), "highlights function");
        require(contains(hl, "@type"), "highlights type");
        require(contains(hl, "\"++\" \"--\""), "highlights update operators");
        require(contains(hl, "\"&&=\" \"||=\""), "highlights logical assignments");
    }

    // editor integration files exist
    {
        require(!read_file(root + "/editors/vscode/package.json").empty(), "vscode package");
        require(!read_file(root + "/editors/vscode/syntaxes/virex.tmLanguage.json").empty(), "vscode syntax");
        require(!read_file(root + "/editors/vim/ftdetect/virex.vim").empty(), "vim ftdetect");
        require(!read_file(root + "/editors/vim/syntax/virex.vim").empty(), "vim syntax");
        require(!read_file(root + "/editors/neovim/lua/virex/init.lua").empty(), "neovim lua");
        require(!read_file(root + "/editors/sublime/Virex.sublime-syntax").empty(), "sublime syntax");
        require(!read_file(root + "/editors/emacs/virex-mode.el").empty(), "emacs mode");
        require(!read_file(root + "/editors/jetbrains/virex.tmbundle/Syntaxes/virex.tmLanguage.json").empty(), "jetbrains bundle");
        require(!read_file(root + "/editors/visual-studio/Grammars/virex.tmLanguage.json").empty(), "visual studio grammar");
    }
}
