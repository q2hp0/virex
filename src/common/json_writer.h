#pragma once

#include <ostream>
#include <string>
#include <utility>
#include <vector>

namespace virex {

// minimal json value tree. the writer is used for reports and manifests; the
// parser exists for protocols that speak json on stdin, where pulling a whole
// third party library into a stdlib-atop-posix project would be out of place.
class json_value {
public:
    static json_value make_object();
    static json_value make_array();
    static json_value make_string(const std::string& s);
    static json_value make_number(double n);
    static json_value make_bool(bool b);
    static json_value make_null();

    // parses one complete value. trailing whitespace is accepted, anything
    // else after the value is an error. the tree is left untouched on failure.
    static bool parse(const std::string& text, json_value& out,
                      std::string& error);

    void set(const std::string& key, json_value v);
    void push(json_value v);

    bool is_object() const { return kind_ == kind::object; }
    bool is_array() const { return kind_ == kind::array; }
    bool is_string() const { return kind_ == kind::string; }
    bool is_number() const { return kind_ == kind::number; }
    bool is_bool() const { return kind_ == kind::boolean; }
    bool is_null() const { return kind_ == kind::null_val; }

    const std::string& as_string() const { return str_; }
    double as_number() const { return num_; }
    bool as_bool() const { return bool_; }

    // object lookup. null when the key is absent or this is not an object.
    const json_value* find(const std::string& key) const;
    const std::vector<json_value>& items() const { return items_; }
    const std::vector<std::pair<std::string, json_value>>& fields() const {
        return fields_;
    }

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

}
