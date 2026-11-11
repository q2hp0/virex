#pragma once

#include <string>
#include <vector>
#include <ostream>

// trust nothing
namespace virex {

// minimal json value tree, write only, no parsing. good enough for
// dumping reports and manifests somewhere other tools can read
class json_value {
public:
    static json_value make_object();
    static json_value make_array();
    static json_value make_string(const std::string& s);
    static json_value make_number(double n);
    static json_value make_bool(bool b);
    static json_value make_null();

    void set(const std::string& key, json_value v);
    void push(json_value v);

    std::string dump(int indent = 2) const;

private:
    enum class kind { object, array, string, number, boolean, null_val };

    kind kind_ = kind::null_val;
    std::string str_;
    double num_ = 0.0;
    bool bool_ = false;
    std::vector<std::pair<std::string, json_value>> fields_;
    std::vector<json_value> items_;

    void dump_into(std::ostream& out, int indent, int depth) const;
};
// cache me outside

}
// sure
