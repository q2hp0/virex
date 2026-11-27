#ifndef GOCPP_STD_FLAG_FLAG_HPP
#define GOCPP_STD_FLAG_FLAG_HPP

// flag package support for c++ emitted by the go to c++ compiler.
//
// the package level functions register a flag in one process wide store and
// return a pointer to its storage, exactly as go does. Parse walks os.Args[1:]
// and fills the registered pointers, then records the remaining arguments for
// Args, NArg, and Arg.
//
// the store is a vector of FlagDef, but the value storage is heap allocated per
// flag so the pointers handed to the caller survive the vector growing.
//
// parse errors follow go's ExitOnError behaviour: the message and the default
// usage go to stderr and the process exits with status 2.


#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <string>
#include <vector>

namespace gocpp {

enum FlagKind {
    flag_kind_string,
    flag_kind_int,
    flag_kind_int64,
    flag_kind_bool,
    flag_kind_float64,
    flag_kind_duration,
};

struct FlagDef {
    std::string name;
    std::string usage;
    std::string def;
    FlagKind kind = flag_kind_string;
    void* ptr = nullptr;
    bool changed = false;
};

inline std::vector<FlagDef>& flag_store() {
    static std::vector<FlagDef> defs;
    return defs;
}

inline bool& flag_parsed_state() {
    static bool parsed = false;
    return parsed;
}

inline std::vector<std::string>& flag_remaining() {
    static std::vector<std::string> rest;
    return rest;
}

inline FlagDef* flag_find(const std::string& name) {
    std::vector<FlagDef>& defs = flag_store();
    for (std::size_t i = 0; i < defs.size(); i++) {
        if (defs[i].name == name) {
            return &defs[i];
        }
    }
    return nullptr;
}

inline void flag_register(const std::string& name, const std::string& usage,
                          FlagKind kind, void* ptr, const std::string& def) {
    FlagDef d;
    d.name = name;
    d.usage = usage;
    d.def = def;
    d.kind = kind;
    d.ptr = ptr;
    flag_store().push_back(d);
}

// registration entry points. each returns the pointer to the flag's storage.
inline std::string* flag_string(const std::string& name,
                                const std::string& value,
                                const std::string& usage) {
    std::string* p = new std::string(value);
    flag_register(name, usage, flag_kind_string, p, value);
    return p;
}

inline void flag_string_var(std::string* p, const std::string& name,
                            const std::string& value,
                            const std::string& usage) {
    *p = value;
    flag_register(name, usage, flag_kind_string, p, value);
}

inline std::int64_t* flag_int(const std::string& name, std::int64_t value,
                              const std::string& usage) {
    std::int64_t* p = new std::int64_t(value);
    flag_register(name, usage, flag_kind_int, p, std::to_string(value));
    return p;
}

inline void flag_int_var(std::int64_t* p, const std::string& name,
                         std::int64_t value, const std::string& usage) {
    *p = value;
    flag_register(name, usage, flag_kind_int, p, std::to_string(value));
}

inline std::int64_t* flag_int64(const std::string& name, std::int64_t value,
                                const std::string& usage) {
    std::int64_t* p = new std::int64_t(value);
    flag_register(name, usage, flag_kind_int64, p, std::to_string(value));
    return p;
}

inline void flag_int64_var(std::int64_t* p, const std::string& name,
                           std::int64_t value, const std::string& usage) {
    *p = value;
    flag_register(name, usage, flag_kind_int64, p, std::to_string(value));
}

inline bool* flag_bool(const std::string& name, bool value,
                       const std::string& usage) {
    bool* p = new bool(value);
    flag_register(name, usage, flag_kind_bool, p,
                  value ? std::string("true") : std::string("false"));
    return p;
}

inline void flag_bool_var(bool* p, const std::string& name, bool value,
                          const std::string& usage) {
    *p = value;
    flag_register(name, usage, flag_kind_bool, p,
                  value ? std::string("true") : std::string("false"));
}

inline double* flag_float64(const std::string& name, double value,
                            const std::string& usage) {
    double* p = new double(value);
    flag_register(name, usage, flag_kind_float64, p, format_shortest(value));
    return p;
}

inline void flag_float64_var(double* p, const std::string& name, double value,
                             const std::string& usage) {
    *p = value;
    flag_register(name, usage, flag_kind_float64, p, format_shortest(value));
}

// time.Duration is an int64 nanosecond count, so the flag storage is an
// int64 and the default text uses the duration formatter.
inline std::int64_t* flag_duration(const std::string& name,
                                   std::int64_t value,
                                   const std::string& usage) {
    std::int64_t* p = new std::int64_t(value);
    flag_register(name, usage, flag_kind_duration, p,
                  time_duration_string(value));
    return p;
}

inline void flag_duration_var(std::int64_t* p, const std::string& name,
                              std::int64_t value, const std::string& usage) {
    *p = value;
    flag_register(name, usage, flag_kind_duration, p,
                  time_duration_string(value));
}

// go's flag values collapse a failed parse to one of two sentinels: errParse
// ("parse error") or errRange ("value out of range"). the detailed strconv
// text is never surfaced by Set, so every conversion funnels through here.
inline Error flag_parse_sentinel(const Error& err) {
    if (err.msg.find("value out of range") != std::string::npos) {
        return new_error("value out of range");
    }
    return new_error("parse error");
}

inline Error flag_assign(FlagDef& d, const std::string& value) {
    if (d.kind == flag_kind_string) {
        *static_cast<std::string*>(d.ptr) = value;
        return Error{};
    }
    if (d.kind == flag_kind_bool) {
        auto [b, err] = strconv_parse_bool(value);
        if (!err.is_nil()) {
            return flag_parse_sentinel(err);
        }
        *static_cast<bool*>(d.ptr) = b;
        return Error{};
    }
    if (d.kind == flag_kind_int || d.kind == flag_kind_int64) {
        auto [n, err] = strconv_parse_int(value, 0, 64);
        if (!err.is_nil()) {
            return flag_parse_sentinel(err);
        }
        *static_cast<std::int64_t*>(d.ptr) = n;
        return Error{};
    }
    if (d.kind == flag_kind_float64) {
        auto [f, err] = strconv_parse_float(value, 64);
        if (!err.is_nil()) {
            return flag_parse_sentinel(err);
        }
        *static_cast<double*>(d.ptr) = f;
        return Error{};
    }
    if (d.kind == flag_kind_duration) {
        auto [dur, err] = time_parse_duration(value);
        if (!err.is_nil()) {
            return flag_parse_sentinel(err);
        }
        *static_cast<std::int64_t*>(d.ptr) = dur;
        return Error{};
    }
    return new_error("invalid flag kind");
}

inline std::string flag_type_name(FlagKind kind) {
    if (kind == flag_kind_string) {
        return "string";
    }
    if (kind == flag_kind_int || kind == flag_kind_int64) {
        return "int";
    }
    if (kind == flag_kind_float64) {
        return "float";
    }
    if (kind == flag_kind_duration) {
        return "duration";
    }
    return "";
}

inline std::string flag_zero_text(FlagKind kind) {
    if (kind == flag_kind_string) {
        return "";
    }
    if (kind == flag_kind_bool) {
        return "false";
    }
    if (kind == flag_kind_duration) {
        return "0s";
    }
    return "0";
}

inline std::string flag_default_text(const FlagDef& d) {
    if (d.kind == flag_kind_string) {
        return quote_bytes(d.def);
    }
    return d.def;
}

inline void flag_print_defaults() {
    std::vector<FlagDef> defs = flag_store();
    // VisitAll walks the flags in lexicographical order, so PrintDefaults does
    // too regardless of registration order.
    std::sort(defs.begin(), defs.end(),
              [](const FlagDef& a, const FlagDef& b) {
                  return a.name < b.name;
              });
    for (std::size_t i = 0; i < defs.size(); i++) {
        const FlagDef& d = defs[i];
        std::string line = "  -" + d.name;
        const std::string type = flag_type_name(d.kind);
        if (!type.empty()) {
            line += " ";
            line += type;
        }
        if (line.size() <= 4) {
            line += "\t";
        } else {
            line += "\n    \t";
        }
        for (std::size_t j = 0; j < d.usage.size(); j++) {
            if (d.usage[j] == '\n') {
                line += "\n    \t";
            } else {
                line += d.usage[j];
            }
        }
        if (d.def != flag_zero_text(d.kind)) {
            line += " (default ";
            line += flag_default_text(d);
            line += ")";
        }
        std::cerr << line << "\n";
    }
}

inline std::string flag_program_name() {
    const std::vector<std::string>& args = os_arg_store();
    if (args.empty()) {
        return "";
    }
    return args[0];
}

inline void flag_usage() {
    std::cerr << "Usage of " << flag_program_name() << ":\n";
    flag_print_defaults();
}

[[noreturn]] inline void flag_fail(const std::string& message) {
    std::cerr << message << "\n";
    flag_usage();
    std::exit(2);
}

inline void flag_parse() {
    if (flag_parsed_state()) {
        return;
    }
    flag_parsed_state() = true;
    const std::vector<std::string>& argv = os_arg_store();
    std::size_t i = 1;
    while (i < argv.size()) {
        const std::string arg = argv[i];
        if (arg.size() < 2 || arg[0] != '-') {
            break;
        }
        std::size_t dashes = 1;
        if (arg[1] == '-') {
            dashes = 2;
            if (arg.size() == 2) {
                // "--" terminates the flags.
                i += 1;
                break;
            }
        }
        const std::string body = arg.substr(dashes);
        if (body.empty() || body[0] == '-' || body[0] == '=') {
            flag_fail("bad flag syntax: " + arg);
        }
        std::string name;
        std::string value;
        bool has_value = false;
        const std::size_t eq = body.find('=');
        if (eq != std::string::npos) {
            name = body.substr(0, eq);
            value = body.substr(eq + 1);
            has_value = true;
        } else {
            name = body;
        }
        FlagDef* d = flag_find(name);
        if (d == nullptr) {
            if (name == "help" || name == "h") {
                // go treats an undefined -help/-h as a request for usage and
                // exits successfully.
                flag_usage();
                std::exit(0);
            }
            flag_fail("flag provided but not defined: -" + name);
        }
        if (!has_value) {
            if (d->kind == flag_kind_bool) {
                value = "true";
            } else {
                if (i + 1 >= argv.size()) {
                    flag_fail("flag needs an argument: -" + name);
                }
                i += 1;
                value = argv[i];
            }
        }
        const Error err = flag_assign(*d, value);
        if (!err.is_nil()) {
            if (d->kind == flag_kind_bool) {
                flag_fail("invalid boolean value " + quote_bytes(value)
                          + " for -" + name + ": " + err.msg);
            }
            flag_fail("invalid value " + quote_bytes(value) + " for flag -"
                      + name + ": " + err.msg);
        }
        d->changed = true;
        i += 1;
    }
    std::vector<std::string>& rest = flag_remaining();
    rest.clear();
    while (i < argv.size()) {
        rest.push_back(argv[i]);
        i += 1;
    }
}

inline bool flag_parsed() {
    return flag_parsed_state();
}

inline Slice<std::string> flag_args() {
    const std::vector<std::string>& rest = flag_remaining();
    auto buf = std::make_shared<std::vector<std::string>>(rest);
    return Slice<std::string>(buf, 0, buf->size(), buf->size());
}

inline std::int64_t flag_narg() {
    return static_cast<std::int64_t>(flag_remaining().size());
}

inline std::string flag_arg(std::int64_t i) {
    const std::vector<std::string>& rest = flag_remaining();
    if (i < 0 || i >= static_cast<std::int64_t>(rest.size())) {
        return "";
    }
    return rest[static_cast<std::size_t>(i)];
}

inline std::int64_t flag_nflag() {
    const std::vector<FlagDef>& defs = flag_store();
    std::int64_t n = 0;
    for (std::size_t i = 0; i < defs.size(); i++) {
        if (defs[i].changed) {
            n += 1;
        }
    }
    return n;
}

inline Error flag_set(const std::string& name, const std::string& value) {
    FlagDef* d = flag_find(name);
    if (d == nullptr) {
        return new_error("no such flag -" + name);
    }
    const Error err = flag_assign(*d, value);
    if (!err.is_nil()) {
        // Set returns the raw sentinel, unlike Parse which wraps it in text.
        return err;
    }
    d->changed = true;
    return Error{};
}

} // namespace gocpp

#endif // GOCPP_STD_FLAG_FLAG_HPP
