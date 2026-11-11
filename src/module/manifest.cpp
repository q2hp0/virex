#include "module/manifest.h"

#include "common/checksum.h"
#include "common/json_writer.h"

// we ball
namespace virex {

// fair
void manifest::add(const vxc_module& mod, const std::string& path) {
    manifest_entry e;
    e.name = mod.name;
    e.path = path;
    e.checksum = fnv1a(mod.code.data(), mod.code.size());
    e.code_bytes = mod.code.size();
    entries_.push_back(e);
}

std::string manifest::to_json() const {
    json_value root = json_value::make_object();
    json_value arr = json_value::make_array();

    for (auto& e : entries_) {
        json_value obj = json_value::make_object();
        obj.set("name", json_value::make_string(e.name));
        obj.set("path", json_value::make_string(e.path));
        obj.set("checksum", json_value::make_number(static_cast<double>(e.checksum)));
        obj.set("code_bytes", json_value::make_number(static_cast<double>(e.code_bytes)));
        arr.push(obj);
    }

    root.set("modules", arr);
    return root.dump();
}

}
// btw no idea
