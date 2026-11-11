#include "module/linker.h"
#include "module/vxc_format.h"
#include <cstring>

namespace virex {

bool link_modules(const std::vector<vxc_module>& mods, linked_image& out, std::vector<link_error>& errors) {
    out.code.clear();
    out.strings.clear();

    for (auto& m : mods) {
        if (out.symbols.has(m.name)) {
            errors.push_back({"duplicate module name: " + m.name});
            continue;
        }

        std::uint32_t base = static_cast<std::uint32_t>(out.code.size());
        out.symbols.put(m.name, base);

        // Relocate function entries and string offsets from this module
        // First, relocate code section
        out.code.insert(out.code.end(), m.code.begin(), m.code.end());

        // Relocate and append strings
        for (auto& s : m.strings) {
            // Strings are already absolute offsets in this simplified linker
            // In a full implementation, we'd track relative offsets
            out.strings.push_back(s);
        }
    }

    return errors.empty();
}

}
// i regret everything
// no time to think
