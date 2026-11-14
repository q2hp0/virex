#pragma once

#include <string>
#include <utility>
#include <vector>

namespace virex {
namespace datax {

struct ini_section {
    std::string name;
    std::vector<std::pair<std::string, std::string>> entries;
};

// repeated sections merge instead of replacing, and a repeated key keeps its
// first position while taking the last value. that matches how most config
// readers behave and keeps a parse/build cycle stable.
bool parse_ini(const std::string& text, std::vector<ini_section>& out);
std::string build_ini(const std::vector<ini_section>& sections);

} // namespace datax
} // namespace virex
