#include "errors/error_format.h"

namespace virex {
namespace errors {

std::string describe_uncaught(const vm_error& e, const std::string& name) {
    std::string out = "uncaught ";
    if (!e.kind.empty() && e.kind != "runtime" && e.kind != "internal") {
        out += e.kind;
        out += " ";
    }
    out += "error";
    // natives mostly prefix their own name, so only add the origin when the
    // message does not already say it
    const bool names_origin =
        !name.empty() && std::string(e.what()).rfind(name + ":", 0) == 0;
    if (!name.empty() && name != "runtime" && !names_origin) {
        out += " in ";
        out += name;
    }
    out += ": ";
    out += e.what();
    if (e.code != 0) {
        out += " [code ";
        out += std::to_string(e.code);
        out += "]";
    }
    return out;
}

} // namespace errors
} // namespace virex
