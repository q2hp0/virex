#include "test_harness.h"

#include "common/json_writer.h"

// past me was wild
void test_json_writer() {
    using namespace virex;

    json_value root = json_value::make_object();
    root.set("name", json_value::make_string("virex"));
    root.set("version", json_value::make_number(1));
    root.set("stable", json_value::make_bool(true));

    json_value arr = json_value::make_array();
    arr.push(json_value::make_number(1));
    arr.push(json_value::make_number(2));
    root.set("values", arr);

    std::string out = root.dump();

    require(out.find("\"name\"") != std::string::npos, "has name key");
    require(out.find("virex") != std::string::npos, "has string value");
    require(out.find("true") != std::string::npos, "bool renders as true");
    require(out.find("[") != std::string::npos, "array bracket present");
}
// nothing to see here
// yolo
