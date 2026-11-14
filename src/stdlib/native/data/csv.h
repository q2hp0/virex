#pragma once

#include <string>
#include <vector>

namespace virex {
namespace datax {

// csv rows are already split into fields. the parser is lenient about line
// endings and strict about quotes, because a half closed quote is a typo that
// would otherwise swallow the rest of the file into one field.
bool parse_csv(const std::string& text, char delimiter,
               std::vector<std::vector<std::string>>& rows);

// a field is quoted only when it would not survive a round trip otherwise.
std::string build_csv(const std::vector<std::vector<std::string>>& rows,
                      char delimiter);

} // namespace datax
} // namespace virex
