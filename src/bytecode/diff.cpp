#include "bytecode/diff.h"

#include "bytecode/disassembler.h"
#include "bytecode/opcode.h"

#include <algorithm>
#include <sstream>
#include <unordered_map>
#include <vector>

namespace virex {

namespace {

enum class edit_kind { equal, removed, inserted };

struct edit {
    edit_kind kind;
    std::string text;
};

std::vector<std::string> rendered_function(const program& p,
                                           const function_info& f) {
    std::unordered_map<std::uint32_t, line_info> line_at;
    for (const auto& entry : p.lines) {
        line_at[entry.offset] = entry;
    }

    // labels are numbered by first reference inside this function. a branch
    // that keeps its shape keeps its label even when everything after it moved,
    // so an inserted instruction does not light up every jump in the diff
    std::unordered_map<std::uint32_t, std::string> labels;
    std::uint32_t pc = f.entry;
    while (pc < f.end) {
        instruction in = decode(p.code.data(), p.code.size(), pc);
        if (in.size == 0) {
            break;
        }
        if (has_target(in.code) && labels.find(in.target) == labels.end()) {
            labels[in.target] = "L" + std::to_string(labels.size());
        }
        pc += in.size;
    }

    std::vector<std::string> out;
    std::int64_t current_file = -1;
    pc = f.entry;
    while (pc < f.end) {
        auto line = line_at.find(pc);
        if (line != line_at.end()) {
            if (line->second.file != current_file) {
                const std::string* name = p.source_file(&line->second);
                if (name != nullptr) {
                    out.push_back(".file " + quote_assembly_string(*name));
                }
                current_file = line->second.file;
            }
            out.push_back(".line " + std::to_string(line->second.line));
        }
        instruction in = decode(p.code.data(), p.code.size(), pc);
        if (in.size == 0) {
            break;
        }
        out.push_back(format_instruction(p, in, &labels));
        pc += in.size;
    }
    return out;
}

std::vector<edit> diff_lines(const std::vector<std::string>& a,
                             const std::vector<std::string>& b) {
    std::size_t pre = 0;
    const std::size_t overlap = std::min(a.size(), b.size());
    while (pre < overlap && a[pre] == b[pre]) {
        ++pre;
    }
    std::size_t suf = 0;
    while (suf + pre < a.size() && suf + pre < b.size() &&
           a[a.size() - 1 - suf] == b[b.size() - 1 - suf]) {
        ++suf;
    }

    std::vector<edit> out;
    out.reserve(a.size() + b.size());
    for (std::size_t i = 0; i < pre; ++i) {
        out.push_back({edit_kind::equal, a[i]});
    }

    const std::size_t n = a.size() - pre - suf;
    const std::size_t m = b.size() - pre - suf;
    constexpr std::size_t cell_limit = 4u * 1024u * 1024u;

    if (n == 0 || m == 0 || n > cell_limit / m) {
        // a function that changed everywhere does not deserve a quadratic
        // table just to tell us that
        for (std::size_t i = 0; i < n; ++i) {
            out.push_back({edit_kind::removed, a[pre + i]});
        }
        for (std::size_t j = 0; j < m; ++j) {
            out.push_back({edit_kind::inserted, b[pre + j]});
        }
    } else {
        const std::size_t width = m + 1;
        std::vector<std::uint32_t> dp((n + 1) * width, 0);
        auto cell = [width](std::size_t i, std::size_t j) {
            return i * width + j;
        };
        for (std::size_t i = 1; i <= n; ++i) {
            for (std::size_t j = 1; j <= m; ++j) {
                if (a[pre + i - 1] == b[pre + j - 1]) {
                    dp[cell(i, j)] = dp[cell(i - 1, j - 1)] + 1;
                } else {
                    dp[cell(i, j)] =
                        std::max(dp[cell(i - 1, j)], dp[cell(i, j - 1)]);
                }
            }
        }

        std::vector<edit> middle;
        std::size_t i = n;
        std::size_t j = m;
        while (i > 0 || j > 0) {
            if (i > 0 && j > 0 && a[pre + i - 1] == b[pre + j - 1]) {
                middle.push_back({edit_kind::equal, a[pre + i - 1]});
                --i;
                --j;
            } else if (j > 0 &&
                       (i == 0 || dp[cell(i, j - 1)] >= dp[cell(i - 1, j)])) {
                middle.push_back({edit_kind::inserted, b[pre + j - 1]});
                --j;
            } else {
                middle.push_back({edit_kind::removed, a[pre + i - 1]});
                --i;
            }
        }
        out.insert(out.end(), middle.rbegin(), middle.rend());
    }

    for (std::size_t i = a.size() - suf; i < a.size(); ++i) {
        out.push_back({edit_kind::equal, a[i]});
    }
    return out;
}

void emit_edits(std::ostringstream& out, const std::vector<edit>& edits,
                std::size_t context) {
    std::vector<std::size_t> changed;
    for (std::size_t i = 0; i < edits.size(); ++i) {
        if (edits[i].kind != edit_kind::equal) {
            changed.push_back(i);
        }
    }
    if (changed.empty()) {
        return;
    }

    std::size_t at = 0;
    while (at < changed.size()) {
        const std::size_t first = changed[at];
        std::size_t last = first;
        std::size_t next = at + 1;
        // hunks closer than twice the context belong together, otherwise the
        // output is mostly "..." with a change squeezed between them
        while (next < changed.size() &&
               changed[next] <= last + 2 * context + 1) {
            last = changed[next];
            ++next;
        }

        const std::size_t begin = first > context ? first - context : 0;
        const std::size_t end =
            std::min(edits.size(), last + context + 1);
        if (begin != 0) {
            out << "    ...\n";
        }
        for (std::size_t i = begin; i < end; ++i) {
            char mark = ' ';
            if (edits[i].kind == edit_kind::removed) {
                mark = '-';
            } else if (edits[i].kind == edit_kind::inserted) {
                mark = '+';
            }
            out << "  " << mark << " " << edits[i].text << "\n";
        }
        at = next;
    }
}

std::string metadata_change(const function_info& a, const function_info& b) {
    std::string out;
    auto add = [&out](const char* field, auto old_value, auto new_value) {
        if (old_value == new_value) {
            return;
        }
        if (!out.empty()) {
            out += ", ";
        }
        out += field;
        out += " ";
        out += std::to_string(old_value);
        out += " -> ";
        out += std::to_string(new_value);
    };
    add("arity", a.arity, b.arity);
    add("min_arity", a.min_arity, b.min_arity);
    add("locals", a.locals, b.locals);
    add("slots", a.slots, b.slots);
    add("max_stack", a.max_stack, b.max_stack);
    return out;
}

void append_name_changes(std::ostringstream& out, const char* label,
                         const std::vector<std::string>& before,
                         const std::vector<std::string>& after) {
    std::unordered_map<std::string, int> balance;
    for (const auto& name : before) {
        --balance[name];
    }
    for (const auto& name : after) {
        ++balance[name];
    }
    if (balance.empty()) {
        return;
    }

    std::vector<std::string> added;
    std::vector<std::string> removed;
    for (const auto& name : after) {
        auto it = balance.find(name);
        if (it != balance.end() && it->second > 0) {
            added.push_back(name);
            it->second = 0;
        }
    }
    for (const auto& name : before) {
        auto it = balance.find(name);
        if (it != balance.end() && it->second < 0) {
            removed.push_back(name);
            it->second = 0;
        }
    }
    if (added.empty() && removed.empty()) {
        return;
    }

    out << "  " << label << ":";
    for (const auto& name : added) {
        out << " +" << name;
    }
    for (const auto& name : removed) {
        out << " -" << name;
    }
    out << "\n";
}

bool has_body_change(const std::vector<edit>& edits) {
    return std::any_of(edits.begin(), edits.end(), [](const edit& e) {
        return e.kind != edit_kind::equal;
    });
}

} // namespace

diff_result diff_programs(const program& before, const program& after,
                          const std::string& before_label,
                          const std::string& after_label,
                          const diff_options& options) {
    diff_result result;

    bool same = before.code == after.code;
    same = same && before.global_count == after.global_count;
    same = same && before.functions.size() == after.functions.size();
    same = same && before.members == after.members;
    same = same && before.structs.size() == after.structs.size();

    std::vector<std::string> before_structs;
    for (const auto& s : before.structs) {
        before_structs.push_back(s.name);
    }
    std::vector<std::string> after_structs;
    for (const auto& s : after.structs) {
        after_structs.push_back(s.name);
    }
    same = same && before_structs == after_structs;

    std::ostringstream detail;
    bool printed_change = false;

    std::unordered_map<std::string, std::vector<std::size_t>> after_by_name;
    for (std::size_t i = 0; i < after.functions.size(); ++i) {
        after_by_name[after.functions[i].name].push_back(i);
    }
    std::unordered_map<std::string, std::size_t> cursor;
    std::vector<bool> matched(after.functions.size(), false);

    for (const auto& f : before.functions) {
        auto found = after_by_name.find(f.name);
        if (found == after_by_name.end() ||
            cursor[f.name] >= found->second.size()) {
            detail << "\n- " << f.name << " (removed)\n";
            same = false;
            printed_change = true;
            continue;
        }

        const std::size_t index = found->second[cursor[f.name]++];
        matched[index] = true;
        const function_info& g = after.functions[index];

        std::vector<edit> edits =
            diff_lines(rendered_function(before, f), rendered_function(after, g));
        const bool body = has_body_change(edits);
        const std::string meta = metadata_change(f, g);
        if (!body && meta.empty()) {
            continue;
        }

        same = false;
        printed_change = true;
        detail << "\n~ " << f.name;
        if (!meta.empty()) {
            detail << " (" << meta << ")";
        }
        detail << "\n";
        emit_edits(detail, edits, options.context);
    }

    for (std::size_t i = 0; i < after.functions.size(); ++i) {
        if (!matched[i]) {
            detail << "\n+ " << after.functions[i].name << " (added)\n";
            same = false;
            printed_change = true;
        }
    }

    std::ostringstream out;
    out << "--- " << before_label << "\n";
    out << "+++ " << after_label << "\n";

    if (same) {
        out << "  identical (" << before.code.size() << " bytes, "
            << before.functions.size() << " functions)\n";
        result.identical = true;
        result.text = out.str();
        return result;
    }

    out << "  code: " << before.code.size();
    if (before.code.size() != after.code.size()) {
        out << " -> " << after.code.size() << " bytes";
    } else {
        out << " bytes";
    }
    out << "\n";
    out << "  functions: " << before.functions.size();
    if (before.functions.size() != after.functions.size()) {
        out << " -> " << after.functions.size();
    }
    out << "\n";
    if (before.global_count != after.global_count) {
        out << "  globals: " << before.global_count << " -> "
            << after.global_count << "\n";
    }
    append_name_changes(out, "structs", before_structs, after_structs);
    append_name_changes(out, "members", before.members, after.members);

    if (!printed_change && before.code != after.code) {
        out << "\n  code differs outside the function table\n";
    }
    out << detail.str();

    result.identical = false;
    result.text = out.str();
    return result;
}

} // namespace virex
