#include "lang/module.h"

#include "common/error.h"
#include "stdlib/native/fs/fs_io.h"

#include <algorithm>
#include <filesystem>
#include <stdexcept>
#include <string>
#include <system_error>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

namespace virex {

namespace {

namespace fs = std::filesystem;

struct loaded_module {
    fs::path path;
    std::string source;
    module_decls decls;
    module_unit unit;
    int state = 0; // 0 unvisited, 1 visiting, 2 done
};

bool read_text(const fs::path& path, std::string& out) {
    std::error_code ec;
    constexpr std::size_t max_module_read = 64 * 1024 * 1024;
    return fsx::read_file(path.string(), out, max_module_read, ec);
}

fs::path canonical_or_throw(const fs::path& path, const std::string& what) {
    std::error_code ec;
    fs::path result = fs::weakly_canonical(path, ec);
    if (ec) {
        throw std::runtime_error("cannot resolve " + what + ": " +
                                 path.string());
    }
    return result;
}

bool contained_in(const fs::path& path, const fs::path& root) {
    auto pit = path.begin();
    auto rit = root.begin();
    for (; rit != root.end(); ++rit, ++pit) {
        if (pit == path.end() || *pit != *rit) {
            return false;
        }
    }
    return true;
}

bool has_parent_component(const fs::path& p) {
    for (const auto& part : p) {
        if (part == "..") {
            return true;
        }
    }
    return false;
}

struct loader {
    module_options options;
    std::vector<fs::path> module_roots;
    std::vector<loaded_module> modules;
    std::unordered_map<std::string, std::size_t> index_of;
    std::vector<std::size_t> order;
    std::vector<std::string> stack;

    fs::path real_path(const fs::path& path) const {
        return canonical_or_throw(path, "path");
    }

    void init_roots(const fs::path& entry) {
        module_roots.clear();
        module_roots.push_back(real_path(entry.parent_path()));
        for (const auto& dir : options.include_dirs) {
            module_roots.push_back(real_path(fs::path(dir)));
        }
    }

    bool allowed(const fs::path& candidate) const {
        for (const auto& root : module_roots) {
            if (contained_in(candidate, root)) {
                return true;
            }
        }
        return false;
    }

    std::size_t intern(const fs::path& path) {
        fs::path canon = real_path(path);
        std::string key = canon.string();
        auto it = index_of.find(key);
        if (it != index_of.end()) {
            return it->second;
        }
        if (!allowed(canon)) {
            throw std::runtime_error("module path escapes allowed roots: " +
                                     canon.string());
        }
        std::size_t id = modules.size();
        loaded_module m;
        m.path = canon;
        if (!read_text(m.path, m.source)) {
            throw std::runtime_error("cannot read module: " + m.path.string());
        }
        m.decls = scan_module(m.source);
        modules.push_back(std::move(m));
        index_of[key] = id;
        return id;
    }

    fs::path resolve(const std::string& spec, const fs::path& importer) const {
        fs::path raw(spec);
        if (raw.is_absolute()) {
            throw std::runtime_error("absolute import paths are not allowed: " +
                                     spec);
        }
        if (has_parent_component(raw)) {
            throw std::runtime_error("import path escapes module root: " + spec);
        }
        auto try_candidate = [&](const fs::path& base, const fs::path& root,
                                 const fs::path& candidate,
                                 fs::path& out) -> bool {
            fs::path lex = candidate.lexically_normal();
            fs::path lex_base = base.lexically_normal();
            if (!contained_in(lex, lex_base)) {
                throw std::runtime_error("import path escapes module root: " +
                                         spec);
            }
            std::error_code ec;
            if (!fs::is_regular_file(candidate, ec) || ec) {
                return false;
            }
            fs::path canon = canonical_or_throw(candidate, "import");
            if (!contained_in(canon, root)) {
                throw std::runtime_error("import path escapes module root: " +
                                         spec);
            }
            out = canon;
            return true;
        };

        const fs::path base = importer.parent_path();
        const fs::path base_root = real_path(base);
        std::vector<std::pair<fs::path, fs::path>> search_bases;
        search_bases.push_back({base, base_root});
        for (std::size_t i = 0; i < options.include_dirs.size(); ++i) {
            // module_roots layout: [entry_dir, include_dir_0, include_dir_1, ...]
            search_bases.push_back(
                {fs::path(options.include_dirs[i]), module_roots[i + 1]});
        }

        for (const auto& sb : search_bases) {
            fs::path candidate = sb.first / raw;
            fs::path out;
            if (try_candidate(sb.first, sb.second, candidate, out)) {
                return out;
            }
            if (raw.extension().empty()) {
                candidate = sb.first / (spec + ".vx");
                if (try_candidate(sb.first, sb.second, candidate, out)) {
                    return out;
                }
            }
        }
        throw std::runtime_error("cannot resolve import \"" + spec +
                                 "\" from " + importer.string());
    }

    void visit(const fs::path& path) {
        std::size_t id = intern(path);
        loaded_module& m = modules[id];
        if (m.state == 2) {
            return;
        }
        // An active visit is a cycle, not a reason to recurse with more confidence.
        // state 1 means this file is already being visited. seeing it again means a cycle, not deja vu.
        // build the chain so the error tells us who dragged everyone into this.
        if (m.state == 1) {
            std::string chain;
            for (const auto& item : stack) {
                chain += item;
                chain += " -> ";
            }
            chain += m.path.string();
            throw std::runtime_error("import cycle: " + chain);
        }
        m.state = 1;
        stack.push_back(m.path.string());
        // copy the import list: recursive visits can grow modules and
        // invalidate references into it
        std::vector<std::string> imports = m.decls.imports;
        fs::path importer = m.path;
        for (const auto& spec : imports) {
            fs::path resolved = resolve(spec, importer);
            visit(resolved);
        }
        stack.pop_back();
        modules[id].state = 2;
        // every dependency has finished before this module gets added. that is the whole trick.
        // compile them in this order and global initializers have a fighting chance.
        order.push_back(id);
    }

    void load(const fs::path& entry) {
        visit(entry);
    }

    program compile(const fs::path& entry, const std::string& program_name) {
        std::unordered_map<std::string, std::size_t> unit_index;
        std::uint32_t global_base = 0;
        std::size_t entry_unit = 0;
        std::vector<module_unit> units;
        units.reserve(order.size());

        fs::path canon_entry = real_path(entry);
        std::size_t entry_id = intern(canon_entry);
        const fs::path entry_dir = canon_entry.parent_path();

        // Dependencies arrive first, so imported names have a real place to point.
        // dependencies first, importer after. compiling in random order would be a fun little disaster.
        for (std::size_t id : order) {
            fs::path module_path = modules[id].path;
            std::string source = modules[id].source;
            module_decls decls = modules[id].decls;

            module_compile_context context;
            context.module_name = module_path.filename().string();
            context.prefix = "m" + std::to_string(id);
            // file names stay relative to the entry directory. an absolute
            // checkout path in the line table would make the same tree hash
            // differently on every machine
            fs::path relative = module_path.lexically_relative(entry_dir);
            if (relative.empty() || relative == ".") {
                relative = module_path.filename();
            }
            context.source_name = relative.generic_string();
            context.global_base = global_base;
            context.require_main = (id == entry_id);

            std::unordered_map<std::string, std::string> visible;
            std::unordered_map<std::string, std::string> visible_types;
            std::unordered_map<std::string, interface_decl> visible_interfaces;
            for (const auto& spec : decls.imports) {
                fs::path resolved = resolve(spec, module_path);
                std::size_t dep = intern(resolved);
                auto dep_it = unit_index.find(real_path(resolved).string());
                if (dep_it == unit_index.end()) {
                    continue; // should not happen, dependencies come first
                }
                const module_unit& dep_unit = units[dep_it->second];
                for (const auto& name : modules[dep].decls.functions) {
                    std::string target = dep_unit.prefix.empty()
                                             ? name
                                             : dep_unit.prefix + "__" + name;
                    auto seen = visible.find(name);
                    if (seen != visible.end() && seen->second != target) {
                        throw std::runtime_error(
                            "ambiguous imported function: " + name);
                    }
                    visible[name] = target;
                }
                for (const auto& name : modules[dep].decls.types) {
                    std::string target = dep_unit.prefix.empty()
                                             ? name
                                             : dep_unit.prefix + "__" + name;
                    auto seen = visible_types.find(name);
                    if (seen != visible_types.end() && seen->second != target) {
                        throw std::runtime_error(
                            "ambiguous imported type: " + name);
                    }
                    visible_types[name] = target;
                }
                for (const auto& iface : dep_unit.interfaces) {
                    auto seen = visible_interfaces.find(iface.name);
                    if (seen != visible_interfaces.end()) {
                        throw std::runtime_error(
                            "ambiguous imported interface: " + iface.name);
                    }
                    visible_interfaces[iface.name] = iface;
                }
            }
            context.visible_functions.assign(visible.begin(), visible.end());
            std::sort(context.visible_functions.begin(),
                      context.visible_functions.end());
            context.visible_types.assign(visible_types.begin(),
                                         visible_types.end());
            std::sort(context.visible_types.begin(),
                      context.visible_types.end());
            context.visible_interfaces.clear();
            context.visible_interfaces.reserve(visible_interfaces.size());
            for (auto& entry_map : visible_interfaces) {
                context.visible_interfaces.push_back(
                    std::move(entry_map.second));
            }
            std::sort(context.visible_interfaces.begin(),
                      context.visible_interfaces.end(),
                      [](const interface_decl& a, const interface_decl& b) {
                          return a.name < b.name;
                      });

            module_unit unit = compile_module(source, context);
            global_base += unit.global_count;
            unit_index[module_path.string()] = units.size();
            if (id == entry_id) {
                entry_unit = units.size();
            }
            units.push_back(std::move(unit));
        }

        return link_module_units(std::move(units), entry_unit, program_name);
    }
};

} // namespace

program compile_module_file(const std::string& entry_path,
                            const module_options& options) {
    loader l;
    l.options = options;
    fs::path entry(entry_path);
    std::error_code ec;
    if (!fs::is_regular_file(entry, ec) || ec) {
        throw std::runtime_error("cannot read " + entry_path);
    }
    entry = canonical_or_throw(entry, "entry module");
    l.init_roots(entry);
    l.load(entry);
    return l.compile(entry, entry_path);
}

} // namespace virex
