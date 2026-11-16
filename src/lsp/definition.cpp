#include "lsp/definition.h"

namespace virex {
namespace lsp {

json_value definition_at(const document& doc, const symbol_index& symbols,
                         std::size_t offset) {
    std::size_t begin = 0;
    std::size_t length = 0;
    if (!doc.word_at(offset, begin, length)) {
        return json_value::make_null();
    }
    const std::string word = doc.text().substr(begin, length);
    const symbol* declaration = symbols.at(begin);
    if (declaration == nullptr || declaration->name != word) {
        declaration = symbols.resolve(word, begin);
    }
    if (declaration == nullptr || declaration->length == 0) {
        return json_value::make_null();
    }
    return location_to_json(
        doc.uri(), doc.range_of(declaration->offset, declaration->length));
}

} // namespace lsp
} // namespace virex
