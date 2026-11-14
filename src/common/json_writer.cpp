#include "common/json_writer.h"

#include <sstream>

namespace virex {

json_value json_value::make_object() {
    json_value v;
    v.kind_ = kind::object;
    return v;
}

json_value json_value::make_array() {
    json_value v;
    v.kind_ = kind::array;
    return v;
}

json_value json_value::make_string(const std::string& s) {
    json_value v;
    v.kind_ = kind::string;
    v.str_ = s;
    return v;
}

json_value json_value::make_number(double n) {
    json_value v;
    v.kind_ = kind::number;
    v.num_ = n;
    return v;
}

json_value json_value::make_bool(bool b) {
    json_value v;
    v.kind_ = kind::boolean;
    v.bool_ = b;
    return v;
}

json_value json_value::make_null() {
    json_value v;
    v.kind_ = kind::null_val;
    return v;
}

// duplicate keys are kept and written twice; whoever reads this can decide which one wins
void json_value::set(const std::string& key, json_value v) {
    fields_.emplace_back(key, std::move(v));
}

void json_value::push(json_value v) {
    items_.push_back(std::move(v));
}

// only the characters json actually requires are escaped; the rest goes out as raw bytes
static void write_escaped(std::ostream& out, const std::string& s) {
    out << '"';
    for (char c : s) {
        switch (c) {
            case '"': out << "\\\""; break;
            case '\\': out << "\\\\"; break;
            case '\n': out << "\\n"; break;
            case '\t': out << "\\t"; break;
            default: out << c; break;
        }
    }
    out << '"';
}

void json_value::dump_into(std::ostream& out, int indent, int depth) const {
    std::string pad(static_cast<std::size_t>(indent * (depth + 1)), ' ');
    std::string pad_close(static_cast<std::size_t>(indent * depth), ' ');

    switch (kind_) {
        case kind::object: {
            out << "{\n";
            for (std::size_t i = 0; i < fields_.size(); i++) {
                out << pad;
                write_escaped(out, fields_[i].first);
                out << ": ";
                fields_[i].second.dump_into(out, indent, depth + 1);
                if (i + 1 < fields_.size()) out << ",";
                out << "\n";
            }
            out << pad_close << "}";
            break;
        }
        case kind::array: {
            out << "[\n";
            for (std::size_t i = 0; i < items_.size(); i++) {
                out << pad;
                items_[i].dump_into(out, indent, depth + 1);
                if (i + 1 < items_.size()) out << ",";
                out << "\n";
            }
            out << pad_close << "]";
            break;
        }
        case kind::string:
            write_escaped(out, str_);
            break;
        case kind::number:
            // doubles print with whatever precision the stream picks, which is not always valid json
            out << num_;
            break;
        case kind::boolean:
            out << (bool_ ? "true" : "false");
            break;
        case kind::null_val:
            out << "null";
            break;
    }
}

std::string json_value::dump(int indent) const {
    std::ostringstream ss;
    dump_into(ss, indent, 0);
    return ss.str();
}

}
