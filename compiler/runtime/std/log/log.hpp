#ifndef GOCPP_STD_LOG_LOG_HPP
#define GOCPP_STD_LOG_LOG_HPP

// log package support for c++ emitted by the go to c++ compiler.
//
// a logger is a small handle over shared state, so copying one copies the
// handle while both copies still write to the same sink. the standard logger
// is a process wide record. the header follows go's flag based header layout:
// prefix, date, time, microseconds, file, message.
//
// file and line flags cannot be resolved from generated code, so they print
// "???:0: " as an honest placeholder. the date and time fields use the same
// civil conversion as the time package.


#include <cstdint>
#include <cstdlib>
#include <functional>
#include <memory>
#include <mutex>
#include <string>

namespace gocpp {

// go's log flag bits.
constexpr int log_ldate = 1;
constexpr int log_ltime = 2;
constexpr int log_lmicroseconds = 4;
constexpr int log_llongfile = 8;
constexpr int log_lshortfile = 16;
constexpr int log_lutc = 32;
constexpr int log_lmsgprefix = 64;
constexpr int log_lstdflags = 3;

using LogSink = std::function<void(const std::string&)>;

struct LogCore {
    std::mutex mu;
    std::string prefix;
    int flags = log_lstdflags;
    LogSink sink;
};

struct GoLogger {
    std::shared_ptr<LogCore> core;
};

inline void log_stderr_sink(const std::string& text) {
    std::cerr << text;
    std::cerr.flush();
}

inline std::shared_ptr<LogCore> log_global_core() {
    static std::shared_ptr<LogCore> core = [] {
        std::shared_ptr<LogCore> c = std::make_shared<LogCore>();
        c->sink = log_stderr_sink;
        return c;
    }();
    return core;
}

inline GoLogger* log_default_logger() {
    static GoLogger* logger = [] {
        GoLogger* l = new GoLogger();
        l->core = log_global_core();
        return l;
    }();
    return logger;
}

inline std::shared_ptr<LogCore> log_logger_core(GoLogger& l) {
    if (!l.core) {
        panic(std::string("runtime error: invalid memory address or nil "
                          "pointer dereference"));
    }
    return l.core;
}

inline LogSink log_file_sink(OsFile* f) {
    return [f](const std::string& text) {
        (void)os_file_write_string(f, text);
    };
}

inline LogSink log_bufwriter_sink(BufWriter* w) {
    return [w](const std::string& text) {
        (void)bufio_writer_write_string(w, text);
    };
}

inline LogSink log_builder_sink(StrBuilder* b) {
    return [b](const std::string& text) {
        (void)strings_builder_write_string(b, text);
    };
}

inline LogSink log_buffer_sink(ByteBuffer* b) {
    return [b](const std::string& text) {
        (void)bytes_buffer_write_string(b, text);
    };
}

inline std::string log_pad(std::int64_t value, int width) {
    std::string s = std::to_string(value);
    while (static_cast<int>(s.size()) < width) {
        s = "0" + s;
    }
    return s;
}

inline std::string log_header(const LogCore& core) {
    std::string out;
    const int flag = core.flags;
    if ((flag & log_lmsgprefix) == 0) {
        out += core.prefix;
    }
    if ((flag & (log_ldate | log_ltime | log_lmicroseconds)) != 0) {
        GoTime t = time_now();
        if ((flag & log_lutc) != 0) {
            t = time_utc(t);
        }
        const GoCivil c = time_civil(t);
        if ((flag & log_ldate) != 0) {
            out += log_pad(c.year, 4);
            out += "/";
            out += log_pad(c.month, 2);
            out += "/";
            out += log_pad(c.day, 2);
            out += " ";
        }
        if ((flag & (log_ltime | log_lmicroseconds)) != 0) {
            out += log_pad(c.hour, 2);
            out += ":";
            out += log_pad(c.minute, 2);
            out += ":";
            out += log_pad(c.second, 2);
            if ((flag & log_lmicroseconds) != 0) {
                out += ".";
                out += log_pad(t.nsec / 1000, 6);
            }
            out += " ";
        }
    }
    if ((flag & (log_lshortfile | log_llongfile)) != 0) {
        out += "???:0: ";
    }
    if ((flag & log_lmsgprefix) != 0) {
        out += core.prefix;
    }
    return out;
}

inline void log_emit(const std::shared_ptr<LogCore>& core,
                     const std::string& message) {
    std::string header;
    LogSink sink;
    {
        std::lock_guard<std::mutex> lock(core->mu);
        header = log_header(*core);
        sink = core->sink;
    }
    std::string text = header + message;
    if (text.empty() || text.back() != '\n') {
        text += '\n';
    }
    if (sink) {
        sink(text);
    }
}

inline void log_set_output(OsFile* f) {
    std::lock_guard<std::mutex> lock(log_global_core()->mu);
    log_global_core()->sink = log_file_sink(f);
}

inline void log_set_output(BufWriter* w) {
    std::lock_guard<std::mutex> lock(log_global_core()->mu);
    log_global_core()->sink = log_bufwriter_sink(w);
}

inline void log_set_output(StrBuilder* b) {
    std::lock_guard<std::mutex> lock(log_global_core()->mu);
    log_global_core()->sink = log_builder_sink(b);
}

inline void log_set_output(ByteBuffer* b) {
    std::lock_guard<std::mutex> lock(log_global_core()->mu);
    log_global_core()->sink = log_buffer_sink(b);
}

inline void log_set_prefix(const std::string& prefix) {
    std::lock_guard<std::mutex> lock(log_global_core()->mu);
    log_global_core()->prefix = prefix;
}

inline std::string log_prefix() {
    std::lock_guard<std::mutex> lock(log_global_core()->mu);
    return log_global_core()->prefix;
}

inline void log_set_flags(int flags) {
    std::lock_guard<std::mutex> lock(log_global_core()->mu);
    log_global_core()->flags = flags;
}

inline int log_flags() {
    std::lock_guard<std::mutex> lock(log_global_core()->mu);
    return log_global_core()->flags;
}

inline GoLogger* log_new(OsFile* out, const std::string& prefix, int flag) {
    GoLogger* l = new GoLogger();
    l->core = std::make_shared<LogCore>();
    l->core->prefix = prefix;
    l->core->flags = flag;
    l->core->sink = log_file_sink(out);
    return l;
}

inline GoLogger* log_new(BufWriter* out, const std::string& prefix, int flag) {
    GoLogger* l = new GoLogger();
    l->core = std::make_shared<LogCore>();
    l->core->prefix = prefix;
    l->core->flags = flag;
    l->core->sink = log_bufwriter_sink(out);
    return l;
}

inline GoLogger* log_new(StrBuilder* out, const std::string& prefix,
                         int flag) {
    GoLogger* l = new GoLogger();
    l->core = std::make_shared<LogCore>();
    l->core->prefix = prefix;
    l->core->flags = flag;
    l->core->sink = log_builder_sink(out);
    return l;
}

inline GoLogger* log_new(ByteBuffer* out, const std::string& prefix,
                         int flag) {
    GoLogger* l = new GoLogger();
    l->core = std::make_shared<LogCore>();
    l->core->prefix = prefix;
    l->core->flags = flag;
    l->core->sink = log_buffer_sink(out);
    return l;
}

inline Error log_output(const std::string& message) {
    log_emit(log_global_core(), message);
    return Error{};
}

inline Error log_output(int calldepth, const std::string& message) {
    (void)calldepth;
    return log_output(message);
}

// package level printing functions.
template <typename... Args>
inline void log_print(const Args&... args) {
    log_emit(log_global_core(), sprint(args...));
}

template <typename... Args>
inline void log_println(const Args&... args) {
    log_emit(log_global_core(), sprintln(args...));
}

template <typename... Args>
inline void log_printf(const std::string& format, const Args&... args) {
    log_emit(log_global_core(), sprintf(format, args...));
}

template <typename... Args>
[[noreturn]] inline void log_fatal(const Args&... args) {
    log_emit(log_global_core(), sprint(args...));
    std::exit(1);
}

template <typename... Args>
[[noreturn]] inline void log_fatalln(const Args&... args) {
    log_emit(log_global_core(), sprintln(args...));
    std::exit(1);
}

template <typename... Args>
[[noreturn]] inline void log_fatalf(const std::string& format,
                                    const Args&... args) {
    log_emit(log_global_core(), sprintf(format, args...));
    std::exit(1);
}

template <typename... Args>
[[noreturn]] inline void log_panic(const Args&... args) {
    const std::string text = sprint(args...);
    log_emit(log_global_core(), text);
    panic(text);
}

template <typename... Args>
[[noreturn]] inline void log_panicln(const Args&... args) {
    const std::string text = sprintln(args...);
    log_emit(log_global_core(), text);
    panic(text);
}

template <typename... Args>
[[noreturn]] inline void log_panicf(const std::string& format,
                                    const Args&... args) {
    const std::string text = sprintf(format, args...);
    log_emit(log_global_core(), text);
    panic(text);
}

// logger methods. the receiver may be a value or a pointer.
template <typename... Args>
inline void log_logger_print(GoLogger& l, const Args&... args) {
    log_emit(log_logger_core(l), sprint(args...));
}

template <typename... Args>
inline void log_logger_print(GoLogger* l, const Args&... args) {
    if (l == nullptr) {
        panic(std::string("runtime error: invalid memory address or nil "
                          "pointer dereference"));
    }
    log_logger_print(*l, args...);
}

template <typename... Args>
inline void log_logger_println(GoLogger& l, const Args&... args) {
    log_emit(log_logger_core(l), sprintln(args...));
}

template <typename... Args>
inline void log_logger_println(GoLogger* l, const Args&... args) {
    if (l == nullptr) {
        panic(std::string("runtime error: invalid memory address or nil "
                          "pointer dereference"));
    }
    log_logger_println(*l, args...);
}

template <typename... Args>
inline void log_logger_printf(GoLogger& l, const std::string& format,
                              const Args&... args) {
    log_emit(log_logger_core(l), sprintf(format, args...));
}

template <typename... Args>
inline void log_logger_printf(GoLogger* l, const std::string& format,
                              const Args&... args) {
    if (l == nullptr) {
        panic(std::string("runtime error: invalid memory address or nil "
                          "pointer dereference"));
    }
    log_logger_printf(*l, format, args...);
}

template <typename... Args>
[[noreturn]] inline void log_logger_fatal(GoLogger& l, const Args&... args) {
    log_emit(log_logger_core(l), sprint(args...));
    std::exit(1);
}

template <typename... Args>
[[noreturn]] inline void log_logger_fatal(GoLogger* l, const Args&... args) {
    if (l == nullptr) {
        panic(std::string("runtime error: invalid memory address or nil "
                          "pointer dereference"));
    }
    log_logger_fatal(*l, args...);
}

template <typename... Args>
[[noreturn]] inline void log_logger_fatalln(GoLogger& l,
                                            const Args&... args) {
    log_emit(log_logger_core(l), sprintln(args...));
    std::exit(1);
}

template <typename... Args>
[[noreturn]] inline void log_logger_fatalln(GoLogger* l, const Args&... args) {
    if (l == nullptr) {
        panic(std::string("runtime error: invalid memory address or nil "
                          "pointer dereference"));
    }
    log_logger_fatalln(*l, args...);
}

template <typename... Args>
[[noreturn]] inline void log_logger_fatalf(GoLogger& l,
                                           const std::string& format,
                                           const Args&... args) {
    log_emit(log_logger_core(l), sprintf(format, args...));
    std::exit(1);
}

template <typename... Args>
[[noreturn]] inline void log_logger_fatalf(GoLogger* l,
                                           const std::string& format,
                                           const Args&... args) {
    if (l == nullptr) {
        panic(std::string("runtime error: invalid memory address or nil "
                          "pointer dereference"));
    }
    log_logger_fatalf(*l, format, args...);
}

template <typename... Args>
[[noreturn]] inline void log_logger_panic(GoLogger& l, const Args&... args) {
    const std::string text = sprint(args...);
    log_emit(log_logger_core(l), text);
    panic(text);
}

template <typename... Args>
[[noreturn]] inline void log_logger_panic(GoLogger* l, const Args&... args) {
    if (l == nullptr) {
        panic(std::string("runtime error: invalid memory address or nil "
                          "pointer dereference"));
    }
    log_logger_panic(*l, args...);
}

template <typename... Args>
[[noreturn]] inline void log_logger_panicln(GoLogger& l,
                                            const Args&... args) {
    const std::string text = sprintln(args...);
    log_emit(log_logger_core(l), text);
    panic(text);
}

template <typename... Args>
[[noreturn]] inline void log_logger_panicln(GoLogger* l,
                                            const Args&... args) {
    if (l == nullptr) {
        panic(std::string("runtime error: invalid memory address or nil "
                          "pointer dereference"));
    }
    log_logger_panicln(*l, args...);
}

template <typename... Args>
[[noreturn]] inline void log_logger_panicf(GoLogger& l,
                                           const std::string& format,
                                           const Args&... args) {
    const std::string text = sprintf(format, args...);
    log_emit(log_logger_core(l), text);
    panic(text);
}

template <typename... Args>
[[noreturn]] inline void log_logger_panicf(GoLogger* l,
                                           const std::string& format,
                                           const Args&... args) {
    if (l == nullptr) {
        panic(std::string("runtime error: invalid memory address or nil "
                          "pointer dereference"));
    }
    log_logger_panicf(*l, format, args...);
}

inline Error log_logger_output(GoLogger& l, int calldepth,
                               const std::string& message) {
    (void)calldepth;
    log_emit(log_logger_core(l), message);
    return Error{};
}

inline Error log_logger_output(GoLogger* l, int calldepth,
                               const std::string& message) {
    if (l == nullptr) {
        panic(std::string("runtime error: invalid memory address or nil "
                          "pointer dereference"));
    }
    return log_logger_output(*l, calldepth, message);
}

inline void log_logger_set_prefix(GoLogger& l, const std::string& prefix) {
    std::lock_guard<std::mutex> lock(log_logger_core(l)->mu);
    log_logger_core(l)->prefix = prefix;
}

inline void log_logger_set_prefix(GoLogger* l, const std::string& prefix) {
    if (l == nullptr) {
        panic(std::string("runtime error: invalid memory address or nil "
                          "pointer dereference"));
    }
    log_logger_set_prefix(*l, prefix);
}

inline std::string log_logger_prefix(GoLogger& l) {
    std::lock_guard<std::mutex> lock(log_logger_core(l)->mu);
    return log_logger_core(l)->prefix;
}

inline std::string log_logger_prefix(GoLogger* l) {
    if (l == nullptr) {
        panic(std::string("runtime error: invalid memory address or nil "
                          "pointer dereference"));
    }
    return log_logger_prefix(*l);
}

inline void log_logger_set_flags(GoLogger& l, int flags) {
    std::lock_guard<std::mutex> lock(log_logger_core(l)->mu);
    log_logger_core(l)->flags = flags;
}

inline void log_logger_set_flags(GoLogger* l, int flags) {
    if (l == nullptr) {
        panic(std::string("runtime error: invalid memory address or nil "
                          "pointer dereference"));
    }
    log_logger_set_flags(*l, flags);
}

inline int log_logger_flags(GoLogger& l) {
    std::lock_guard<std::mutex> lock(log_logger_core(l)->mu);
    return log_logger_core(l)->flags;
}

inline int log_logger_flags(GoLogger* l) {
    if (l == nullptr) {
        panic(std::string("runtime error: invalid memory address or nil "
                          "pointer dereference"));
    }
    return log_logger_flags(*l);
}


// slice-arg variants for method values of variadic log methods.
template <typename T>
inline void log_logger_print(GoLogger& l, const Slice<T>& args) {
    log_emit(log_logger_core(l), sprint_slice(args));
}
template <typename T>
inline void log_logger_print(GoLogger* l, const Slice<T>& args) {
    if (l == nullptr) {
        panic(std::string("runtime error: invalid memory address or nil "
                          "pointer dereference"));
    }
    log_logger_print(*l, args);
}
template <typename T>
inline void log_logger_println(GoLogger& l, const Slice<T>& args) {
    log_emit(log_logger_core(l), sprintln_slice(args));
}
template <typename T>
inline void log_logger_println(GoLogger* l, const Slice<T>& args) {
    if (l == nullptr) {
        panic(std::string("runtime error: invalid memory address or nil "
                          "pointer dereference"));
    }
    log_logger_println(*l, args);
}
template <typename T>
inline void log_logger_printf(GoLogger& l, const std::string& format,
                              const Slice<T>& args) {
    log_emit(log_logger_core(l), sprintf_slice(format, args));
}
template <typename T>
inline void log_logger_printf(GoLogger* l, const std::string& format,
                              const Slice<T>& args) {
    if (l == nullptr) {
        panic(std::string("runtime error: invalid memory address or nil "
                          "pointer dereference"));
    }
    log_logger_printf(*l, format, args);
}
template <typename T>
[[noreturn]] inline void log_logger_fatal(GoLogger& l, const Slice<T>& args) {
    log_emit(log_logger_core(l), sprint_slice(args));
    std::exit(1);
}
template <typename T>
[[noreturn]] inline void log_logger_fatal(GoLogger* l, const Slice<T>& args) {
    if (l == nullptr) {
        panic(std::string("runtime error: invalid memory address or nil "
                          "pointer dereference"));
    }
    log_logger_fatal(*l, args);
}
template <typename T>
[[noreturn]] inline void log_logger_fatalln(GoLogger& l, const Slice<T>& args) {
    log_emit(log_logger_core(l), sprintln_slice(args));
    std::exit(1);
}
template <typename T>
[[noreturn]] inline void log_logger_fatalln(GoLogger* l, const Slice<T>& args) {
    if (l == nullptr) {
        panic(std::string("runtime error: invalid memory address or nil "
                          "pointer dereference"));
    }
    log_logger_fatalln(*l, args);
}
template <typename T>
[[noreturn]] inline void log_logger_fatalf(GoLogger& l,
                                           const std::string& format,
                                           const Slice<T>& args) {
    log_emit(log_logger_core(l), sprintf_slice(format, args));
    std::exit(1);
}
template <typename T>
[[noreturn]] inline void log_logger_fatalf(GoLogger* l,
                                           const std::string& format,
                                           const Slice<T>& args) {
    if (l == nullptr) {
        panic(std::string("runtime error: invalid memory address or nil "
                          "pointer dereference"));
    }
    log_logger_fatalf(*l, format, args);
}
template <typename T>
[[noreturn]] inline void log_logger_panic(GoLogger& l, const Slice<T>& args) {
    const std::string text = sprint_slice(args);
    log_emit(log_logger_core(l), text);
    panic(text);
}
template <typename T>
[[noreturn]] inline void log_logger_panic(GoLogger* l, const Slice<T>& args) {
    if (l == nullptr) {
        panic(std::string("runtime error: invalid memory address or nil "
                          "pointer dereference"));
    }
    log_logger_panic(*l, args);
}
template <typename T>
[[noreturn]] inline void log_logger_panicln(GoLogger& l, const Slice<T>& args) {
    const std::string text = sprintln_slice(args);
    log_emit(log_logger_core(l), text);
    panic(text);
}
template <typename T>
[[noreturn]] inline void log_logger_panicln(GoLogger* l, const Slice<T>& args) {
    if (l == nullptr) {
        panic(std::string("runtime error: invalid memory address or nil "
                          "pointer dereference"));
    }
    log_logger_panicln(*l, args);
}
template <typename T>
[[noreturn]] inline void log_logger_panicf(GoLogger& l,
                                           const std::string& format,
                                           const Slice<T>& args) {
    const std::string text = sprintf_slice(format, args);
    log_emit(log_logger_core(l), text);
    panic(text);
}
template <typename T>
[[noreturn]] inline void log_logger_panicf(GoLogger* l,
                                           const std::string& format,
                                           const Slice<T>& args) {
    if (l == nullptr) {
        panic(std::string("runtime error: invalid memory address or nil "
                          "pointer dereference"));
    }
    log_logger_panicf(*l, format, args);
}

inline void write_value(std::ostream& out, const GoLogger&) {
    out << "{}";
}

} // namespace gocpp

#endif // GOCPP_STD_LOG_LOG_HPP
