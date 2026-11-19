// runtime support for c++ emitted by the go to c++ compiler.
//
// this header is included by every generated translation unit. it provides
// the pieces that are awkward to spell inline: go style printing, rune and
// byte conversions, checked integer operations, and panics. it is header only
// so a build needs no extra object files, only this include directory.
//
// the formatting functions follow go's fmt package closely enough for a
// byte for byte differential test. verbs outside the documented subset fall
// back to a visible marker rather than silently printing something wrong.

#pragma once

#include <algorithm>
#include <array>
#include <atomic>
#include <charconv>
#include <cmath>
#include <condition_variable>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <exception>
#include <functional>
#include <initializer_list>
#include <iostream>
#include <limits>
#include <memory>
#include <mutex>
#include <shared_mutex>
#include <sstream>
#include <string>
#include <system_error>
#include <thread>
#include <tuple>
#include <type_traits>
#include <unordered_map>
#include <utility>
#include <vector>

namespace gocpp {

// a panic unwinds with a c++ exception so deferred calls and recover can run.
// the top level wrapper turns an uncaught panic into one line on standard
// error and exit status two, which is what the go runtime does. stack traces
// are not reproduced, so callers that compare stderr must treat that
// difference as expected.
struct Panic {
    std::string text;
    bool recovered = false;
};

// the panic currently being handled by a deferred call. recover only reports
// a value while a deferred call runs under an active panic.
inline thread_local Panic* active_panic = nullptr;

[[noreturn]] inline void panic(const std::string& text) {
    throw Panic{text, false};
}

[[noreturn]] inline void panic(std::nullptr_t) {
    panic(std::string("nil"));
}

[[noreturn]] inline void report_panic(const Panic& p) {
    std::cerr << "panic: " << p.text << '\n';
    std::cerr.flush();
    // _Exit avoids running static destructors from a detached goroutine thread,
    // where destruction can race live channel waiters and deadlock shutdown.
    _Exit(2);
}

// a panic can escape from a global initializer before main runs. installing a
// terminate handler keeps that case on the same one line, status two path
// instead of letting the c++ runtime abort with its own message.
[[noreturn]] inline void panic_terminate() {
    try {
        if (std::current_exception() != nullptr) {
            std::rethrow_exception(std::current_exception());
        }
    } catch (const Panic& p) {
        report_panic(p);
    } catch (...) {
    }
    std::cerr << "panic: unknown panic\n";
    std::cerr.flush();
    std::exit(2);
}

inline void install_panic_handler() {
    std::set_terminate(panic_terminate);
}

// deferred calls run last in first out. a panic that escapes one deferred
// call replaces the active panic and the remaining calls still run, matching
// go's unwinding rules closely enough for the subset.
class DeferStack {
public:
    using task = std::function<void()>;

    void push(task f) { items_.push_back(std::move(f)); }

    void run() {
        while (!items_.empty()) {
            task f = std::move(items_.back());
            items_.pop_back();
            try {
                f();
            } catch (Panic& p) {
                run_panic(p);
                return;
            }
        }
    }

    void run_panic(Panic& p) {
        Panic* prev = active_panic;
        active_panic = &p;
        while (!items_.empty()) {
            task f = std::move(items_.back());
            items_.pop_back();
            try {
                f();
            } catch (Panic& nested) {
                p.text = nested.text;
                p.recovered = nested.recovered;
                active_panic = &p;
            }
        }
        active_panic = prev;
        if (!p.recovered) {
            throw p;
        }
    }

private:
    std::vector<task> items_;
};

// marks the end of a function the checker proved terminating. it keeps the
// host compiler from warning about a path that cannot happen.
[[noreturn]] inline void unreachable() {
    std::abort();
}

// recognises std::function without matching every other callable, so call_func
// can test for the nil value that go panics on.
template <typename F>
struct is_std_function : std::false_type {};

template <typename R, typename... A>
struct is_std_function<std::function<R(A...)>> : std::true_type {};

// invokes a function value. a nil std::function would throw
// std::bad_function_call, which is not the go behaviour, so it becomes the
// same panic the go runtime raises. named functions and lambdas pass straight
// through, so one spelling covers every callable.
template <typename F, typename... Args>
auto call_func(const F& f, Args&&... args)
    -> decltype(f(std::forward<Args>(args)...)) {
    if constexpr (is_std_function<std::decay_t<F>>::value) {
        if (!f) {
            panic(std::string(
                "runtime error: invalid memory address or nil pointer "
                "dereference"));
        }
    }
    return f(std::forward<Args>(args)...);
}

inline std::int64_t len(const std::string& s) {
    return static_cast<std::int64_t>(s.size());
}

inline std::uint8_t byte_at(const std::string& s, std::int64_t i) {
    if (i < 0 || static_cast<std::uint64_t>(i) >= s.size()) {
        panic("index out of range");
    }
    return static_cast<std::uint8_t>(s[static_cast<std::size_t>(i)]);
}

// slices and arrays are checked through this shared helper so the message
// stays in one place when the collection runtime grows.
inline std::int64_t check_index(std::int64_t i, std::int64_t n) {
    if (i < 0 || i >= n) {
        panic("index out of range");
    }
    return i;
}

inline void check_slice_bounds(std::int64_t low, std::int64_t high,
                               std::int64_t max) {
    if (low < 0 || high < low || high > max) {
        panic("slice bounds out of range");
    }
}

// a go slice is a header over shared storage: copying the header shares the
// elements, while append may replace the storage when capacity runs out. the
// buffer is a vector so element construction and destruction stay in the
// standard library, and the offset keeps two index slices alias the same data.
template <typename T>
struct Slice {
    std::shared_ptr<std::vector<T>> buf;
    std::size_t off = 0;
    std::size_t len = 0;
    std::size_t cap = 0;

    using value_type = T;

    Slice() = default;

    // nil is the zero slice: no buffer, length zero. comparisons and append
    // both have to treat it as a normal empty value.
    Slice(std::nullptr_t) {}

    Slice(std::shared_ptr<std::vector<T>> b, std::size_t o, std::size_t n,
          std::size_t c)
        : buf(std::move(b)), off(o), len(n), cap(c) {}

    // assigns a slice header after validating it against the backing buffer. a
    // reader or decoder callback that reports n elements must not be allowed to
    // describe a window that reaches past the buffer it supplied.
    void assign_checked(std::size_t o, std::size_t n, std::size_t c) {
        if (buf == nullptr) {
            if (o == 0 && n == 0 && c == 0) {
                off = 0;
                len = 0;
                cap = 0;
                return;
            }
            panic("slice bounds out of range");
        }
        const std::size_t total = buf->size();
        if (o > total || c > total - o || n > c) {
            panic("slice bounds out of range");
        }
        off = o;
        len = n;
        cap = c;
    }

    // assigning nil is how a returned or cleared slice is spelled. resetting
    // the header gives the same zero slice the constructor produces.
    Slice& operator=(std::nullptr_t) {
        buf.reset();
        off = 0;
        len = 0;
        cap = 0;
        return *this;
    }

    // decltype(auto) keeps a plain reference for ordinary element types while
    // still accepting std::vector<bool>, whose operator[] returns a proxy.
    decltype(auto) operator[](std::size_t i) { return (*buf)[off + i]; }
    decltype(auto) operator[](std::size_t i) const { return (*buf)[off + i]; }

    std::size_t size() const { return len; }
};

// constructs a slice header only when the window [o, o+c) lies inside b and n
// fits within c. used to safely wrap lengths returned by external readers.
template <typename T>
inline Slice<T> slice_checked(std::shared_ptr<std::vector<T>> b, std::size_t o,
                              std::size_t n, std::size_t c) {
    Slice<T> s(std::move(b), 0, 0, 0);
    s.assign_checked(o, n, c);
    return s;
}

// clamps an untrusted element count to the slice header and buffer so helpers
// that index by s[i] cannot walk past either bound.
template <typename T>
inline std::size_t slice_read_limit(const Slice<T>& s, std::size_t n) {
    std::size_t limit = n < s.len ? n : s.len;
    if (s.buf == nullptr) {
        return limit == 0 ? 0 : static_cast<std::size_t>(panic("slice bounds out of range"), 0);
    }
    if (s.off > s.buf->size()) {
        panic("slice bounds out of range");
    }
    const std::size_t avail = s.buf->size() - s.off;
    if (limit > avail) {
        limit = avail;
    }
    return limit;
}

// emitted structs provide operator<<, but the print and format templates need
// a way to select it without competing with the scalar and collection writers.
// the trait is instantiated at the call site, so later namespace-scope stream
// operators are visible through argument-dependent lookup.
template <typename T, typename = void>
struct is_stream_insertable : std::false_type {};

template <typename T>
struct is_stream_insertable<T,
    decltype(void(std::declval<std::ostream&>() << std::declval<const T&>()))>
    : std::true_type {};

template <typename T>
struct is_slice_value : std::false_type {};

template <typename T>
struct is_slice_value<Slice<T>> : std::true_type {};

template <typename T>
struct is_std_array_value : std::false_type {};

template <typename T, std::size_t N>
struct is_std_array_value<std::array<T, N>> : std::true_type {};

template <typename T>
struct is_struct_value : std::integral_constant<bool,
    is_stream_insertable<T>::value
        && !std::is_arithmetic<T>::value
        && !std::is_same<typename std::decay<T>::type, std::string>::value
        && !std::is_pointer<typename std::decay<T>::type>::value
        && !std::is_array<typename std::decay<T>::type>::value
        && !is_slice_value<typename std::decay<T>::type>::value
        && !is_std_array_value<typename std::decay<T>::type>::value> {};

// go types control how fmt prints them by defining String() string, or
// Error() string for errors. the emitter declares one virex_go_string overload
// in the package namespace for each such nominal type, and the writers below
// pick it up through argument dependent lookup. that keeps the method working
// even when the value sits inside a slice or map.
template <typename T, typename = void>
struct has_go_string : std::false_type {};

template <typename T>
struct has_go_string<
    T, std::void_t<decltype(virex_go_string(std::declval<const T&>()))>>
    : std::true_type {};

// pointer receivers need their own probe: fmt takes the address only when the
// operand already is a pointer, and the method then takes a non-const pointer.
template <typename T, typename = void>
struct has_go_string_ptr : std::false_type {};

template <typename T>
struct has_go_string_ptr<
    T, std::void_t<decltype(virex_go_string(std::declval<T*>()))>>
    : std::true_type {};

// fmt applies a String method only to the verbs v, s, q, x and X, and prints
// the underlying value for numeric verbs. a named basic type has no distinct
// c++ representation, so the emitter wraps it in this holder and keeps both
// choices available to the format engine.
template <typename T>
struct stringer_value {
    T raw;
    std::string text;
};

// go's error is an interface with one method. the subset does not model
// arbitrary interfaces, so a value assigned to error is adapted here: the
// message is captured once through the value's Error() string method. the
// templated constructor accepts any type whose package declared a
// virex_go_string overload, which is exactly the set of error types the
// checker allowed. a typed nil pointer stays non-nil like go, but prints
// <nil> instead of calling the method.
template <typename T, typename = void>
struct is_error_value : std::false_type {};

template <typename T>
struct is_error_value<
    T, std::void_t<decltype(virex_go_string(std::declval<const T&>()))>>
    : std::true_type {};

// a pointer whose pointee only has a value receiver method still belongs to
// the pointer's method set, so the adapter dereferences it.
template <typename T>
struct is_error_pointer : std::integral_constant<bool,
    std::is_pointer<T>::value
        && !is_error_value<T>::value
        && is_error_value<typename std::remove_pointer<T>::type>::value> {};

// declared before Error so the templated constructor can record the dynamic
// type of a custom error for errors.As.
template <typename T>
inline const void* any_tag();

struct Error {
    bool nil = true;
    std::string msg;
    // the errno that produced an os error, so os.IsNotExist and errors.Is with
    // os.ErrNotExist can recognise it after the message is formatted.
    int sys = 0;
    // a unique identity for errors.New and fmt.Errorf, which errors.Is
    // compares. zero means the error has no identity of its own.
    std::int64_t ident = 0;
    // the wrapped errors of a fmt.Errorf("%w", ...) chain or an errors.Join.
    // a single cause means Unwrap() error; a multi error exposes Unwrap()
    // []error instead, which errors.Unwrap does not follow.
    std::vector<std::shared_ptr<Error>> causes;
    bool multi = false;
    // the dynamic type and a copy of the original value, used by errors.As to
    // recover a concrete error type from the chain.
    const void* tag = nullptr;
    std::shared_ptr<void> payload;

    Error() = default;

    Error(std::nullptr_t) {}

    template <typename T,
              typename std::enable_if<
                  !std::is_same<typename std::decay<T>::type, Error>::value
                      && (is_error_value<typename std::decay<T>::type>::value
                          || is_error_pointer<
                                 typename std::decay<T>::type>::value),
                  int>::type = 0>
    Error(const T& value) : nil(false) {
        using U = typename std::decay<T>::type;
        if constexpr (is_error_pointer<U>::value) {
            if (value == nullptr) {
                msg = "<nil>";
            } else {
                msg = virex_go_string(*value);
            }
        } else if constexpr (std::is_pointer<U>::value) {
            if (value == nullptr) {
                msg = "<nil>";
            } else {
                msg = virex_go_string(value);
            }
        } else {
            msg = virex_go_string(value);
        }
        tag = any_tag<U>();
        payload = std::make_shared<U>(value);
    }

    bool is_nil() const { return nil; }
};

// a defined type whose underlying c++ spelling is a plain container has no
// nominal virex_go_string overload. the emitter calls the Error method at the
// assignment site and wraps its text with this helper instead.
inline Error error_from_string(std::string msg) {
    Error e;
    e.nil = false;
    e.msg = std::move(msg);
    return e;
}

struct format_spec;

// detects whether a stored type supports go equality. the test runs before
// any is declared, so the any comparison helpers below cannot turn an
// uncomparable type into a comparable one through an implicit conversion.
template <typename T, typename = void>
struct any_has_equals : std::false_type {};

template <typename T>
struct any_has_equals<
    T, std::void_t<decltype(std::declval<const T&>()
                            == std::declval<const T&>())>>
    : std::true_type {};

template <typename T>
inline std::string any_format(const format_spec& spec, const T& value);

struct Any;
inline bool operator==(const Any& a, const Any& b);

// a stable identity per c++ type. one generated translation unit holds every
// go type, so the address of a local static is enough to tell dynamic types
// apart without rtti.
template <typename T>
inline const void* any_tag() {
    static const char marker = 0;
    return &marker;
}

// a generic function boxes a type parameter without knowing its concrete go
// type. the emitter threads the concrete type's dynamic tag through a second
// template argument, so a defined type keeps its identity even when its c++
// spelling matches another type. Tag = void means the c++ type is unique and
// its own address is the tag.
template <typename Tag, typename T>
inline const void* generic_tag() {
    if constexpr (std::is_void<Tag>::value) {
        return any_tag<T>();
    } else {
        return any_tag<Tag>();
    }
}

struct IfaceTable;

// an ordinary type registers its method table in a static initializer. a
// generic type cannot, because every instantiation has its own dynamic type.
// the emitter instead defines an overload of this hook next to the template,
// and argument dependent lookup finds it the first time a value is boxed into
// an any. the fallback covers every type without an interface table.
template <typename T>
inline const IfaceTable* virex_iface_table_for(T*) {
    return nullptr;
}

// the json counterpart: the emitter defines an overload for every struct type
// it knows how to encode. the fallback leaves a type without json support.
struct JsonOps;

template <typename T>
inline const JsonOps* virex_json_ops_for(T*) {
    return nullptr;
}

inline bool register_iface_table(const void* tag, const IfaceTable* vt);

template <typename T>
inline void register_iface_type();

// encoding/json support. the json runtime lives in a later header, but boxing
// a value is the natural moment to remember how to encode its dynamic type.
// the definitions are templates, so the declaration is enough here.
template <typename T>
inline void register_json_type();

template <typename T>
inline void register_json_tagged(const void* tag);

template <typename T>
inline const char* any_type_name() {
    using U = typename std::decay<T>::type;
    if constexpr (std::is_same<U, bool>::value) {
        return "bool";
    } else if constexpr (std::is_same<U, std::string>::value) {
        return "string";
    } else if constexpr (std::is_same<U, Error>::value) {
        return "error";
    } else if constexpr (std::is_same<U, char>::value) {
        return "int8";
    } else if constexpr (std::is_same<U, signed char>::value) {
        return "int8";
    } else if constexpr (std::is_same<U, unsigned char>::value) {
        return "uint8";
    } else if constexpr (std::is_same<U, short>::value) {
        return "int16";
    } else if constexpr (std::is_same<U, unsigned short>::value) {
        return "uint16";
    } else if constexpr (std::is_same<U, int>::value) {
        return "int32";
    } else if constexpr (std::is_same<U, unsigned int>::value) {
        return "uint32";
    } else if constexpr (std::is_same<U, long>::value
                         || std::is_same<U, long long>::value) {
        return "int";
    } else if constexpr (std::is_same<U, unsigned long>::value
                         || std::is_same<U, unsigned long long>::value) {
        return "uint";
    } else if constexpr (std::is_same<U, float>::value) {
        return "float32";
    } else if constexpr (std::is_same<U, double>::value) {
        return "float64";
    } else if constexpr (std::is_pointer<U>::value) {
        return "pointer";
    } else {
        return "value";
    }
}

// any is go's empty interface. the payload is stored behind a shared pointer so
// copies of an any value keep one dynamic object, and the tag identifies the
// concrete go type for assertions and type switches. format_fn renders the
// payload for the fmt verbs without a virtual table per type.
struct Any {
    std::shared_ptr<void> data;
    const void* tag = nullptr;
    const char* name = "value";
    std::string (*format_fn)(const format_spec&, const void*) = nullptr;
    bool (*equals_fn)(const void*, const void*) = nullptr;

    Any() = default;
    Any(std::nullptr_t) {}

    template <typename T,
              typename std::enable_if<
                  !std::is_same<typename std::decay<T>::type, Any>::value
                      && !std::is_same<typename std::decay<T>::type,
                                       std::nullptr_t>::value,
                  int>::type = 0>
    Any(const T& value) {
        using U = typename std::decay<T>::type;
        data = std::make_shared<U>(value);
        tag = any_tag<U>();
        register_iface_type<U>();
        register_json_type<U>();
        name = any_type_name<U>();
        format_fn = +[](const format_spec& spec, const void* p) {
            return any_format<U>(spec, *static_cast<const U*>(p));
        };
        if constexpr (any_has_equals<U>::value) {
            equals_fn = +[](const void* a, const void* b) {
                return *static_cast<const U*>(a) == *static_cast<const U*>(b);
            };
        }
    }

    bool is_nil() const { return data == nullptr; }

    template <typename T>
    bool holds() const {
        return !is_nil()
            && tag == any_tag<typename std::decay<T>::type>();
    }

    template <typename T>
    bool equals_value(const T& value) const {
        const Any other(value);
        return *this == other;
    }
};

template <typename T>
inline std::string any_format(const format_spec& spec, const T& value);

inline bool operator==(const Any& a, const Any& b) {
    if (a.is_nil() || b.is_nil()) {
        return a.is_nil() && b.is_nil();
    }
    if (a.tag != b.tag) {
        return false;
    }
    if (a.equals_fn == nullptr) {
        panic(std::string("comparing uncomparable type ") + a.name);
    }
    return a.equals_fn(a.data.get(), b.data.get());
}

inline bool operator!=(const Any& a, const Any& b) { return !(a == b); }

// go allows comparing an interface value with a concrete value of a
// comparable type. the emitter routes those comparisons here so the generic
// operator== overloads do not interfere with compile time equality detection.
inline bool any_equal(const Any& a, const Any& b) { return a == b; }

template <typename T>
inline bool any_equal(const Any& a, const T& b) {
    return a.equals_value(b);
}

template <typename T>
inline bool any_equal(const T& a, const Any& b) {
    return b.equals_value(a);
}

// an assertion to a concrete type panics when the dynamic type differs, and a
// nil interface always panics. comma ok assertions use the _ok form instead.
template <typename T>
inline T any_assert(const Any& a) {
    using U = typename std::decay<T>::type;
    if (a.is_nil()) {
        panic(std::string("interface conversion: interface {} is nil, not ")
              + any_type_name<U>());
    }
    if (a.tag != any_tag<U>()) {
        panic(std::string("interface conversion: interface {} is ") + a.name
              + ", not " + any_type_name<U>());
    }
    return *static_cast<const U*>(a.data.get());
}

inline Any any_assert_any(const Any& a) {
    if (a.is_nil()) {
        panic(std::string("interface conversion: interface {} is nil, not "
                          "interface {}"));
    }
    return a;
}

template <typename T>
inline std::tuple<T, bool> any_assert_ok(const Any& a) {
    using U = typename std::decay<T>::type;
    if (a.is_nil() || a.tag != any_tag<U>()) {
        return std::tuple<T, bool>(T(), false);
    }
    return std::tuple<T, bool>(*static_cast<const U*>(a.data.get()), true);
}

inline std::tuple<Any, bool> any_assert_any_ok(const Any& a) {
    if (a.is_nil()) {
        return std::tuple<Any, bool>(Any(), false);
    }
    return std::tuple<Any, bool>(a, true);
}

// a defined go type may share its c++ spelling with another defined type (for
// example type ByAge []Person and type ByName []Person). the emitter passes a
// per-type marker tag so the dynamic identity stays the go type, not the c++
// type. assertions compare that tag and unbox the shared payload type.
template <typename T>
inline T any_assert_tagged(const Any& a, const void* tag) {
    using U = typename std::decay<T>::type;
    if (a.is_nil()) {
        panic(std::string("interface conversion: interface {} is nil, not ")
              + any_type_name<U>());
    }
    if (a.tag != tag) {
        panic(std::string("interface conversion: interface {} is ") + a.name
              + ", not " + any_type_name<U>());
    }
    return *static_cast<const U*>(a.data.get());
}

template <typename T>
inline std::tuple<T, bool> any_assert_tagged_ok(const Any& a,
                                                const void* tag) {
    using U = typename std::decay<T>::type;
    if (a.is_nil() || a.tag != tag) {
        return std::tuple<T, bool>(T(), false);
    }
    return std::tuple<T, bool>(*static_cast<const U*>(a.data.get()), true);
}

// a non-empty go interface is a dynamic value plus a dispatch table for the
// concrete type. the table is emitted once per concrete type that has methods,
// and registered by the identity tag of its c++ type. this keeps interface
// calls independent of the static type at the call site.
struct IfaceTable {
    const char* const* names;
    std::size_t count;
    std::vector<Any> (*invoke)(const void* self, const char* method,
                               const std::vector<Any>& args);

    bool has(const char* method) const {
        std::size_t i = 0;
        while (i < count) {
            if (std::strcmp(names[i], method) == 0) {
                return true;
            }
            i += 1;
        }
        return false;
    }
};

inline std::unordered_map<const void*, const IfaceTable*>& iface_tables() {
    static std::unordered_map<const void*, const IfaceTable*> table;
    return table;
}

inline bool register_iface_table(const void* tag, const IfaceTable* vt) {
    iface_tables()[tag] = vt;
    return true;
}

inline const IfaceTable* iface_table_for(const void* tag) {
    if (tag == nullptr) {
        return nullptr;
    }
    auto& table = iface_tables();
    auto it = table.find(tag);
    if (it == table.end()) {
        return nullptr;
    }
    return it->second;
}

// box a value of a generic instantiation for the first time. the emitter's
// overload of virex_iface_table_for returns the table for this instantiation,
// and registering it by tag makes later assertions and interface assignments
// see the same method set.
template <typename T>
inline void register_iface_type() {
    const IfaceTable* table = virex_iface_table_for(static_cast<T*>(nullptr));
    if (table != nullptr) {
        register_iface_table(any_tag<T>(), table);
    }
}

// iface is derived from any so a type switch, an assertion, a nil comparison,
// and the formatter all see the same dynamic payload. vt adds the method
// dispatch for a concrete type that declared methods.
struct Iface : Any {
    const IfaceTable* vt = nullptr;

    Iface() = default;

    Iface(const Any& a) : Any(a) { vt = iface_table_for(a.tag); }

    template <typename T,
              typename std::enable_if<
                  !std::is_same<typename std::decay<T>::type, Any>::value
                      && !std::is_same<typename std::decay<T>::type,
                                       Iface>::value
                      && !std::is_same<typename std::decay<T>::type,
                                       std::nullptr_t>::value,
                  int>::type = 0>
    Iface(const T& value) : Any(value) {
        using U = typename std::decay<T>::type;
        vt = iface_table_for(any_tag<U>());
    }

    const IfaceTable* table() const {
        if (vt != nullptr) {
            return vt;
        }
        return iface_table_for(tag);
    }

    bool has_method(const char* method) const {
        const IfaceTable* t = table();
        return t != nullptr && t->has(method);
    }
};

// boxing a concrete value for an interface keeps the dynamic type and records
// the dispatch table for the concrete c++ type.
template <typename T>
inline Iface make_iface(const T& value) {
    Iface f;
    static_cast<Any&>(f) = Any(value);
    using U = typename std::decay<T>::type;
    f.vt = iface_table_for(any_tag<U>());
    return f;
}

// a defined go type over a shared c++ spelling carries its own tag. the
// payload still uses the c++ type, only the dynamic identity changes, so the
// interface table registered for the go type is the one dispatch finds.
template <typename T>
inline Any any_of_tagged(const T& value, const void* tag) {
    Any a(value);
    a.tag = tag;
    register_json_tagged<T>(tag);
    return a;
}

template <typename T>
inline Iface iface_of_tagged(const T& value, const void* tag) {
    Iface f;
    static_cast<Any&>(f) = any_of_tagged(value, tag);
    f.vt = iface_table_for(tag);
    return f;
}

// any_of converts a concrete value or an interface value into the empty
// interface without re-boxing the interface wrapper itself.
inline Any any_of(const Any& v) { return v; }

inline Any any_of(const Iface& v) { return static_cast<const Any&>(v); }

template <typename T>
inline Any any_of(const T& v) {
    return Any(v);
}

inline bool any_equal(const Iface& a, const Iface& b) {
    return static_cast<const Any&>(a) == static_cast<const Any&>(b);
}

inline bool any_equal(const Iface& a, const Any& b) {
    return static_cast<const Any&>(a) == b;
}

inline bool any_equal(const Any& a, const Iface& b) {
    return a == static_cast<const Any&>(b);
}

// a runtime check that the dynamic type provides every method of a target
// interface. the empty list matches every non-nil value.
inline bool iface_implements(const Any& v,
                             std::initializer_list<const char*> methods) {
    if (v.is_nil()) {
        return false;
    }
    if (methods.size() == 0) {
        return true;
    }
    const IfaceTable* t = iface_table_for(v.tag);
    if (t == nullptr) {
        return false;
    }
    for (const char* method : methods) {
        if (!t->has(method)) {
            return false;
        }
    }
    return true;
}

inline Iface iface_from_any(const Any& v) {
    return Iface(v);
}

inline Iface iface_assert(const Any& v, const char* target,
                          std::initializer_list<const char*> methods) {
    if (v.is_nil()) {
        panic(std::string("interface conversion: interface is nil, not ")
              + target);
    }
    const IfaceTable* t = iface_table_for(v.tag);
    for (const char* method : methods) {
        if (t == nullptr || !t->has(method)) {
            panic(std::string("interface conversion: interface {} is ")
                  + v.name + ", not " + target + ": missing method "
                  + method);
        }
    }
    Iface f;
    static_cast<Any&>(f) = v;
    f.vt = t;
    return f;
}

inline std::tuple<Iface, bool> iface_assert_ok(
    const Any& v, std::initializer_list<const char*> methods) {
    if (v.is_nil()) {
        return std::tuple<Iface, bool>(Iface(), false);
    }
    const IfaceTable* t = iface_table_for(v.tag);
    for (const char* method : methods) {
        if (t == nullptr || !t->has(method)) {
            return std::tuple<Iface, bool>(Iface(), false);
        }
    }
    Iface f;
    static_cast<Any&>(f) = v;
    f.vt = t;
    return std::tuple<Iface, bool>(f, true);
}

// dispatch one interface method call. the concrete table converts the boxed
// arguments back to the declared parameter types and calls the method.
inline std::vector<Any> iface_dispatch(const Any& v, const char* method,
                                       std::vector<Any> args) {
    if (v.is_nil()) {
        panic(std::string("runtime error: invalid memory address or nil "
                          "pointer dereference"));
    }
    const IfaceTable* t = iface_table_for(v.tag);
    if (t == nullptr) {
        panic(std::string("interface method ") + method + " not found");
    }
    return t->invoke(v.data.get(), method, args);
}

// unbox one value returned by a dynamic method call. a result whose declared
// type is itself a non-empty interface keeps its dynamic payload.
template <typename T>
inline T any_unbox(const Any& v) {
    using U = typename std::decay<T>::type;
    if constexpr (std::is_same<U, Iface>::value) {
        return iface_from_any(v);
    } else if constexpr (std::is_same<U, Any>::value) {
        // a method that returns any already boxed its result, so the dynamic
        // value is the payload itself and a nil any stays nil.
        return v;
    } else {
        return any_assert<T>(v);
    }
}

inline void iface_call_void(const Any& v, const char* method,
                            std::vector<Any> args) {
    iface_dispatch(v, method, std::move(args));
}

template <typename T>
inline T iface_call1(const Any& v, const char* method, std::vector<Any> args) {
    std::vector<Any> results = iface_dispatch(v, method, std::move(args));
    if (results.empty()) {
        panic(std::string("interface method ") + method + " returned no value");
    }
    return any_unbox<T>(results[0]);
}

template <typename... Ts, std::size_t... Is>
inline std::tuple<Ts...> iface_calln_impl(const std::vector<Any>& results,
                                          std::index_sequence<Is...>) {
    return std::tuple<Ts...>(any_unbox<Ts>(results[Is])...);
}

template <typename... Ts>
inline std::tuple<Ts...> iface_calln(const Any& v, const char* method,
                                     std::vector<Any> args) {
    std::vector<Any> results = iface_dispatch(v, method, std::move(args));
    return iface_calln_impl<Ts...>(results, std::index_sequence_for<Ts...>{});
}

inline std::int64_t next_error_ident() {
    static std::atomic<std::int64_t> counter{0};
    return counter.fetch_add(1, std::memory_order_relaxed) + 1;
}

inline Error new_error(const std::string& text) {
    Error e;
    e.nil = false;
    e.msg = text;
    e.ident = next_error_ident();
    return e;
}

// an os error keeps the errno so os.IsNotExist and errors.Is can classify it
// after the go style "op path: reason" text has been built.
inline Error new_sys_error(const std::string& text, int code) {
    Error e;
    e.nil = false;
    e.msg = text;
    e.sys = code;
    // every constructed error gets its own identity so err == err holds and two
    // separate failures never compare equal, matching go's pointer comparison.
    e.ident = next_error_ident();
    return e;
}

inline Error new_wrapped_error(const std::string& text, const Error& cause) {
    Error e;
    e.nil = false;
    e.msg = text;
    e.ident = next_error_ident();
    if (!cause.nil) {
        e.causes.push_back(std::make_shared<Error>(cause));
    }
    return e;
}

// an error with Unwrap() []error: a fmt.Errorf with several %w verbs or an
// errors.Join. the text is supplied by the caller, so Errorf keeps its full
// formatted message while Join uses the newline separated messages.
inline Error new_multi_error(const std::string& text,
                             const std::vector<Error>& errs) {
    Error e;
    e.nil = false;
    e.msg = text;
    e.ident = next_error_ident();
    e.multi = true;
    std::size_t i = 0;
    while (i < errs.size()) {
        if (!errs[i].nil) {
            e.causes.push_back(std::make_shared<Error>(errs[i]));
        }
        i += 1;
    }
    return e;
}

// errors.Join returns nil when every operand is nil, the sole operand when
// there is only one non-nil error, and a joined error with newline separated
// messages otherwise. even a single non-nil operand is wrapped, so the result
// is never identical to an argument and errors.Unwrap reports nil.
inline Error errors_join(const std::vector<Error>& errs) {
    std::vector<Error> non_nil;
    std::size_t i = 0;
    while (i < errs.size()) {
        if (!errs[i].nil) {
            non_nil.push_back(errs[i]);
        }
        i += 1;
    }
    if (non_nil.empty()) {
        return Error{};
    }
    std::string text = non_nil[0].msg;
    i = 1;
    while (i < non_nil.size()) {
        text += "\n" + non_nil[i].msg;
        i += 1;
    }
    return new_multi_error(text, non_nil);
}

// errors.Is follows the same rule as the go package: identity first, then the
// wrapped chain. os errors compare by errno so the exported sentinels work
// without a distinct payload type. a multi error visits every cause.
inline bool errors_is(const Error& err, const Error& target) {
    if (target.nil) {
        return err.nil;
    }
    if (err.nil) {
        return false;
    }
    if (err.ident != 0 && err.ident == target.ident) {
        return true;
    }
    if (target.sys != 0 && err.sys == target.sys) {
        return true;
    }
    std::size_t i = 0;
    while (i < err.causes.size()) {
        if (errors_is(*err.causes[i], target)) {
            return true;
        }
        i += 1;
    }
    return false;
}

// go compares two error interfaces by dynamic identity, which for this runtime
// means the unique identity stamped on every constructed error. a sentinel such
// as io.EOF keeps a fixed negative identity so err == io.EOF works.
inline bool error_equal(const Error& a, const Error& b) {
    if (a.nil || b.nil) {
        return a.nil && b.nil;
    }
    return a.ident != 0 && a.ident == b.ident;
}

// errors.As recovers a concrete error value from the chain. the template
// argument is the pointee of the caller's target variable, which is exactly
// the dynamic type recorded when the value was assigned to error.
template <typename T>
inline bool errors_as(const Error& err, T* target) {
    std::vector<const Error*> pending;
    pending.push_back(&err);
    while (!pending.empty()) {
        const Error* cur = pending.back();
        pending.pop_back();
        if (cur == nullptr || cur->nil) {
            continue;
        }
        if constexpr (std::is_same<T, Error>::value) {
            *target = *cur;
            return true;
        } else {
            if (cur->tag == any_tag<T>() && cur->payload) {
                *target = *static_cast<const T*>(cur->payload.get());
                return true;
            }
        }
        // depth first preorder: push the causes in reverse so the first one
        // is examined first, matching go's walk over Unwrap() []error.
        std::size_t i = cur->causes.size();
        while (i > 0) {
            i -= 1;
            pending.push_back(cur->causes[i].get());
        }
    }
    return false;
}

inline Error errors_unwrap(const Error& err) {
    // a multi error implements Unwrap() []error, which errors.Unwrap does not
    // recognise; it returns nil rather than the first cause.
    if (err.nil || err.multi || err.causes.empty()) {
        return Error{};
    }
    return *err.causes[0];
}

// recover reports the panic that is currently being handled by a deferred
// call, and nil when no panic is active. go returns any, but the subset has no
// general interfaces, so the panic text is exposed through error instead. a
// second recover in the same deferred call sees nil, as in go.
inline Error recover_panic() {
    if (active_panic == nullptr || active_panic->recovered) {
        return Error{};
    }
    active_panic->recovered = true;
    return new_error(active_panic->text);
}

// calling Error() on a nil error dereferences a nil interface in go, which
// panics. the text matches the runtime message closely enough for stderr.
inline std::string error_text(const Error& e) {
    if (e.nil) {
        panic("runtime error: invalid memory address or nil pointer dereference");
    }
    return e.msg;
}

// a value stored in any satisfies the error interface when its dynamic type
// has an Error() string method. an Error already holds the captured message,
// while any other type is adapted by calling the method once.
inline bool is_error_any(const Any& v) {
    if (v.is_nil()) {
        return false;
    }
    if (v.tag == any_tag<Error>()) {
        return true;
    }
    return iface_implements(v, { "Error" });
}

inline Error error_from_any(const Any& v) {
    if (v.is_nil()) {
        panic(std::string("interface conversion: interface {} is nil, not "
                          "error"));
    }
    if (v.tag == any_tag<Error>()) {
        return any_assert<Error>(v);
    }
    if (iface_implements(v, { "Error" })) {
        Error e;
        e.nil = false;
        e.msg = iface_call1<std::string>(v, "Error", {});
        e.tag = v.tag;
        e.payload = v.data;
        return e;
    }
    panic(std::string("interface conversion: interface {} is ") + v.name
          + ", not error");
}

inline std::tuple<Error, bool> error_assert_ok(const Any& v) {
    if (!is_error_any(v)) {
        return std::tuple<Error, bool>(Error(), false);
    }
    return std::tuple<Error, bool>(error_from_any(v), true);
}

template <typename T>
inline std::int64_t len(const Slice<T>& s) {
    return static_cast<std::int64_t>(s.len);
}

template <typename T>
inline std::int64_t cap(const Slice<T>& s) {
    return static_cast<std::int64_t>(s.cap);
}

template <typename T>
inline void clear(Slice<T>& s) {
    if (s.buf == nullptr) {
        return;
    }
    for (std::size_t i = 0; i < s.len; ++i) {
        (*s.buf)[s.off + i] = T{};
    }
}

template <typename T, std::size_t N>
inline std::int64_t len(const std::array<T, N>&) {
    return static_cast<std::int64_t>(N);
}

template <typename T, std::size_t N>
inline std::int64_t cap(const std::array<T, N>&) {
    return static_cast<std::int64_t>(N);
}

template <typename T>
inline Slice<T> make_slice_cap(std::int64_t n, std::int64_t c) {
    if (n < 0 || c < n) {
        panic("runtime error: makeslice: len out of range");
    }
    auto buf = std::make_shared<std::vector<T>>(static_cast<std::size_t>(c));
    return Slice<T>(buf, 0, static_cast<std::size_t>(n),
                    static_cast<std::size_t>(c));
}

template <typename T>
inline Slice<T> make_slice(std::int64_t n) {
    return make_slice_cap<T>(n, n);
}

template <typename T>
inline Slice<T> slice_lit(std::initializer_list<T> xs) {
    auto buf = std::make_shared<std::vector<T>>(xs);
    return Slice<T>(buf, 0, xs.size(), xs.size());
}

// go's &T{...} allocates the literal. c++ must not take the address of a
// temporary because the pointer would outlive the full expression.
template <typename T>
inline T* heap_new(T value) {
    return new T(std::move(value));
}

// ---------------------------------------------------------------------------
// goroutines
// ---------------------------------------------------------------------------

// go runs each goroutine on its own os thread here. the thread is detached
// because go never joins a goroutine: returning from main ends the process
// whatever the other goroutines are doing. an unrecovered panic inside a
// goroutine terminates the whole program with status two, which is what the go
// runtime does, so the panic is reported from the worker instead of unwinding
// into the spawning function.
inline void spawn(std::function<void()> fn) {
    std::function<void()> body = std::move(fn);
    try {
        std::thread worker([body = std::move(body)]() mutable {
            try {
                body();
            } catch (const Panic& p) {
                report_panic(p);
            } catch (const std::exception& e) {
                report_panic(Panic{std::string("runtime error: ") + e.what(),
                                   false});
            } catch (...) {
                report_panic(Panic{std::string("runtime error: unknown"),
                                   false});
            }
        });
        worker.detach();
    } catch (const std::system_error&) {
        // go treats an exhausted thread limit as a fatal runtime error rather
        // than a recoverable panic, and so does this bridge.
        report_panic(Panic{std::string("runtime: failed to create new OS thread"),
                           false});
    }
}

// ---------------------------------------------------------------------------
// channels
// ---------------------------------------------------------------------------

// every channel shares one mutex and one condition variable. that is the
// simplest way to make select wait on several channels at once: a single
// version counter is bumped whenever any channel changes state, and a waiter
// wakes when the counter moves. the trade off is contention between unrelated
// channels, which the documented limitations accept in exchange for a select
// that is easy to reason about.
//
// the objects are allocated once and never freed. go ends the process as soon
// as main returns, without waiting for other goroutines, so a detached worker
// can still be blocked on this condition variable while static destructors
// run. leaking it avoids destroying a condition variable with live waiters,
// which would hang the exit.
inline std::mutex& chan_mutex() {
    static std::mutex* m = new std::mutex();
    return *m;
}

inline std::condition_variable& chan_cv() {
    static std::condition_variable* cv = new std::condition_variable();
    return *cv;
}

inline std::uint64_t& chan_version() {
    static std::uint64_t* v = new std::uint64_t(0);
    return *v;
}

// callers hold chan_mutex(). notifying while the lock is held is allowed and
// keeps the version bump and the wakeup in one step.
inline void chan_changed() {
    ++chan_version();
    chan_cv().notify_all();
}

struct ChanProbeReg {
    std::shared_ptr<void> state;
    void (*undo)(const std::shared_ptr<void>&) = nullptr;
};

inline thread_local std::vector<ChanProbeReg> chan_probe_regs;
inline thread_local bool chan_probe_active = false;

inline void chan_clear_probe_regs_locked() {
    for (auto& r : chan_probe_regs) {
        if (r.undo) {
            r.undo(r.state);
        }
    }
    chan_probe_regs.clear();
}

inline std::uint64_t chan_mark() {
    std::lock_guard<std::mutex> lock(chan_mutex());
    // a new select probe round replaces any registrations left by the previous
    // round. this keeps probe waiters active only while a select is armed.
    chan_clear_probe_regs_locked();
    chan_probe_active = true;
    return chan_version();
}

// waits until some channel changes state. a spurious wakeup only costs a retry
// because select re-examines every arm after this returns.
inline void chan_wait_change(std::uint64_t seen) {
    std::unique_lock<std::mutex> lock(chan_mutex());
    chan_cv().wait(lock, [seen] { return chan_version() != seen; });
}

// blocks forever, which is what an operation on a nil channel does.
[[noreturn]] inline void chan_block_forever() {
    std::unique_lock<std::mutex> lock(chan_mutex());
    for (;;) {
        chan_cv().wait(lock);
    }
}

// one buffered value plus, for an unbuffered send, the flag that tells the
// sender its value has been taken by a receiver.
template <typename T>
struct ChanItem {
    T value{};
    bool taken = false;
};

template <typename T>
struct ChanState {
    std::deque<ChanItem<T>> buf;
    std::size_t cap = 0;
    bool closed = false;
    std::size_t recv_waiters = 0;
    // select probes advertise interest without blocking. an unbuffered probe
    // receiver must be visible so a probe sender can rendezvous, and both sides
    // must wake the other to recheck.
    std::size_t probe_recv_waiters = 0;
    // unbuffered senders waiting for a receiver. buffered channels never use
    // this queue, so its presence costs nothing for them.
    std::deque<std::shared_ptr<ChanItem<T>>> pending;
};

// a go channel. copying the header shares the same channel, exactly like go.
// the zero value is nil, and every operation on it blocks forever.
template <typename T>
struct Chan {
    std::shared_ptr<ChanState<T>> st;

    using value_type = T;

    Chan() = default;

    Chan(std::nullptr_t) {}

    bool is_nil() const { return st == nullptr; }
};

template <typename T>
inline bool operator==(const Chan<T>& a, const Chan<T>& b) {
    return a.st == b.st;
}

template <typename T>
inline bool operator!=(const Chan<T>& a, const Chan<T>& b) {
    return a.st != b.st;
}

template <typename T>
inline Chan<T> make_chan(std::int64_t cap) {
    if (cap < 0) {
        panic("makechan: size out of range");
    }
    Chan<T> c;
    c.st = std::make_shared<ChanState<T>>();
    c.st->cap = static_cast<std::size_t>(cap);
    return c;
}

template <typename T>
inline std::int64_t len(const Chan<T>& c) {
    if (!c.st) {
        return 0;
    }
    std::lock_guard<std::mutex> lock(chan_mutex());
    return static_cast<std::int64_t>(c.st->buf.size());
}

template <typename T>
inline std::int64_t cap(const Chan<T>& c) {
    if (!c.st) {
        return 0;
    }
    return static_cast<std::int64_t>(c.st->cap);
}

// receives one value. the comma ok form uses the int result: 0 means the
// channel was not ready (only possible through select), 1 means a value was
// received, and 2 means the channel is closed and the zero value was returned.
template <typename T>
inline int chan_try_recv(Chan<T> c, T& out) {
    if (!c.st) {
        return 0;
    }
    std::lock_guard<std::mutex> lock(chan_mutex());
    if (!c.st->buf.empty()) {
        out = std::move(c.st->buf.front().value);
        c.st->buf.pop_front();
        chan_clear_probe_regs_locked();
        chan_probe_active = false;
        chan_changed();
        return 1;
    }
    if (!c.st->pending.empty()) {
        std::shared_ptr<ChanItem<T>> item = c.st->pending.front();
        c.st->pending.pop_front();
        out = std::move(item->value);
        item->taken = true;
        chan_clear_probe_regs_locked();
        chan_probe_active = false;
        chan_changed();
        return 1;
    }
    if (c.st->closed) {
        out = T{};
        chan_clear_probe_regs_locked();
        chan_probe_active = false;
        return 2;
    }
    if (chan_probe_active) {
        c.st->probe_recv_waiters += 1;
        std::shared_ptr<ChanState<T>> st = c.st;
        chan_probe_regs.push_back(ChanProbeReg{
            std::shared_ptr<void>(st, st.get()),
            [](const std::shared_ptr<void>& p) {
                auto s = static_cast<ChanState<T>*>(p.get());
                if (s->probe_recv_waiters > 0) {
                    s->probe_recv_waiters -= 1;
                }
            }});
        // advertise receiver presence so a select/probe sender on an unbuffered
        // channel can rendezvous, then wake peers to recheck.
        chan_changed();
    }
    return 0;
}

template <typename T>
inline bool chan_recv_ok(Chan<T> c, T& out) {
    if (!c.st) {
        chan_block_forever();
    }
    std::unique_lock<std::mutex> lock(chan_mutex());
    for (;;) {
        if (!c.st->buf.empty()) {
            out = std::move(c.st->buf.front().value);
            c.st->buf.pop_front();
            chan_changed();
            return true;
        }
        if (!c.st->pending.empty()) {
            std::shared_ptr<ChanItem<T>> item = c.st->pending.front();
            c.st->pending.pop_front();
            out = std::move(item->value);
            item->taken = true;
            chan_changed();
            return true;
        }
        if (c.st->closed) {
            out = T{};
            return false;
        }
        c.st->recv_waiters += 1;
        // tell any select that is waiting for a send partner that a receiver
        // has arrived. without this bump the sender would sleep through the
        // rendezvous and both sides would wait forever.
        chan_changed();
        chan_cv().wait(lock);
        c.st->recv_waiters -= 1;
    }
}

template <typename T>
inline T chan_recv(Chan<T> c) {
    T out{};
    chan_recv_ok(c, out);
    return out;
}

// the comma ok form returns the value and the open flag together so a two
// value assignment can bind both from one receive.
template <typename T>
inline std::tuple<T, bool> chan_recv_pair(Chan<T> c) {
    T out{};
    const bool ok = chan_recv_ok(c, out);
    return std::tuple<T, bool>(out, ok);
}

// a send on a buffered channel completes once the value is in the buffer. on
// an unbuffered channel it completes once a receiver has taken the value, so
// the sender really does rendezvous with a receiver.
template <typename T>
inline void chan_send(Chan<T> c, T value) {
    if (!c.st) {
        chan_block_forever();
    }
    std::unique_lock<std::mutex> lock(chan_mutex());
    if (c.st->closed) {
        panic("send on closed channel");
    }
    if (c.st->cap == 0) {
        auto item = std::make_shared<ChanItem<T>>();
        item->value = std::move(value);
        c.st->pending.push_back(item);
        chan_changed();
        while (!item->taken) {
            if (c.st->closed) {
                panic("send on closed channel");
            }
            chan_cv().wait(lock);
        }
        return;
    }
    while (c.st->buf.size() >= c.st->cap) {
        if (c.st->closed) {
            panic("send on closed channel");
        }
        chan_cv().wait(lock);
    }
    if (c.st->closed) {
        panic("send on closed channel");
    }
    ChanItem<T> item;
    item.value = std::move(value);
    c.st->buf.push_back(std::move(item));
    chan_changed();
}

// the non blocking send used by a select arm. an unbuffered send is only ready
// when a receiver is already waiting or a select probe has advertised one.
template <typename T>
inline bool chan_try_send(Chan<T> c, T value) {
    if (!c.st) {
        return false;
    }
    std::lock_guard<std::mutex> lock(chan_mutex());
    if (c.st->closed) {
        chan_clear_probe_regs_locked();
        chan_probe_active = false;
        panic("send on closed channel");
    }
    if (c.st->cap == 0) {
        if (c.st->recv_waiters == 0 && c.st->probe_recv_waiters == 0) {
            return false;
        }
        auto item = std::make_shared<ChanItem<T>>();
        item->value = std::move(value);
        c.st->pending.push_back(item);
        chan_clear_probe_regs_locked();
        chan_probe_active = false;
        chan_changed();
        return true;
    }
    if (c.st->buf.size() >= c.st->cap) {
        return false;
    }
    ChanItem<T> item;
    item.value = std::move(value);
    c.st->buf.push_back(std::move(item));
    chan_clear_probe_regs_locked();
    chan_probe_active = false;
    chan_changed();
    return true;
}

template <typename T>
inline void chan_close(Chan<T> c) {
    if (!c.st) {
        panic("close of nil channel");
    }
    std::lock_guard<std::mutex> lock(chan_mutex());
    if (c.st->closed) {
        panic("close of closed channel");
    }
    c.st->closed = true;
    chan_changed();
}

// ---------------------------------------------------------------------------
// sync
// ---------------------------------------------------------------------------

// the sync package types map onto the c++ standard primitives. the state lives
// behind a shared pointer so copying the handle shares the same lock, which is
// what a goroutine capture needs: a go statement copies its operands, and the
// copy must still guard the one lock the program uses. sharing is also safer
// than go's undefined behaviour when a sync value is copied.
struct GoMutexState {
    std::mutex mu;
};

struct GoMutex {
    std::shared_ptr<GoMutexState> st = std::make_shared<GoMutexState>();

    void Lock() { st->mu.lock(); }

    void Unlock() { st->mu.unlock(); }

    bool TryLock() { return st->mu.try_lock(); }
};

struct GoRWMutexState {
    std::shared_mutex mu;
};

struct GoRWMutex {
    std::shared_ptr<GoRWMutexState> st = std::make_shared<GoRWMutexState>();

    void Lock() { st->mu.lock(); }

    void Unlock() { st->mu.unlock(); }

    void RLock() { st->mu.lock_shared(); }

    void RUnlock() { st->mu.unlock_shared(); }

    bool TryLock() { return st->mu.try_lock(); }

    bool TryRLock() { return st->mu.try_lock_shared(); }
};

struct GoWaitGroupState {
    std::mutex mu;
    std::condition_variable cv;
    std::int64_t count = 0;
};

struct GoWaitGroup {
    std::shared_ptr<GoWaitGroupState> st = std::make_shared<GoWaitGroupState>();

    void Add(std::int64_t delta) {
        std::unique_lock<std::mutex> lock(st->mu);
        if (delta < 0 && st->count + delta < 0) {
            panic("sync: negative WaitGroup counter");
        }
        st->count += delta;
        if (st->count == 0) {
            st->cv.notify_all();
        }
    }

    void Done() { Add(-1); }

    void Wait() {
        std::unique_lock<std::mutex> lock(st->mu);
        st->cv.wait(lock, [this] { return st->count == 0; });
    }
};

struct GoOnceState {
    std::once_flag flag;
};

struct GoOnce {
    std::shared_ptr<GoOnceState> st = std::make_shared<GoOnceState>();

    void Do(const std::function<void()>& fn) { std::call_once(st->flag, fn); }
};

// sync.Map is a concurrent map. the subset keeps a flat vector of entries
// behind one mutex: go's implementation is an optimisation for read-heavy
// workloads, not an observable difference for a single-process program.
// Range copies the entries first so the callback may call back into the map.
struct GoSyncMapState {
    std::mutex mu;
    std::vector<std::pair<Any, Any>> entries;
};

struct GoSyncMap {
    std::shared_ptr<GoSyncMapState> st = std::make_shared<GoSyncMapState>();

    static std::size_t find_entry(
        const std::vector<std::pair<Any, Any>>& entries, const Any& key) {
        std::size_t i = 0;
        while (i < entries.size()) {
            if (entries[i].first == key) {
                return i;
            }
            i += 1;
        }
        return entries.size();
    }

    void Store(const Any& key, const Any& value) {
        std::lock_guard<std::mutex> lock(st->mu);
        const std::size_t i = find_entry(st->entries, key);
        if (i == st->entries.size()) {
            st->entries.push_back(std::make_pair(key, value));
        } else {
            st->entries[i].second = value;
        }
    }

    std::tuple<Any, bool> Load(const Any& key) const {
        std::lock_guard<std::mutex> lock(st->mu);
        const std::size_t i = find_entry(st->entries, key);
        if (i == st->entries.size()) {
            return std::make_tuple(Any(), false);
        }
        return std::make_tuple(st->entries[i].second, true);
    }

    std::tuple<Any, bool> LoadOrStore(const Any& key, const Any& value) {
        std::lock_guard<std::mutex> lock(st->mu);
        const std::size_t i = find_entry(st->entries, key);
        if (i != st->entries.size()) {
            return std::make_tuple(st->entries[i].second, true);
        }
        st->entries.push_back(std::make_pair(key, value));
        return std::make_tuple(value, false);
    }

    std::tuple<Any, bool> LoadAndDelete(const Any& key) {
        std::lock_guard<std::mutex> lock(st->mu);
        const std::size_t i = find_entry(st->entries, key);
        if (i == st->entries.size()) {
            return std::make_tuple(Any(), false);
        }
        Any value = st->entries[i].second;
        st->entries.erase(st->entries.begin()
            + static_cast<std::ptrdiff_t>(i));
        return std::make_tuple(value, true);
    }

    void Delete(const Any& key) {
        std::lock_guard<std::mutex> lock(st->mu);
        const std::size_t i = find_entry(st->entries, key);
        if (i != st->entries.size()) {
            st->entries.erase(st->entries.begin()
                + static_cast<std::ptrdiff_t>(i));
        }
    }

    std::tuple<Any, bool> Swap(const Any& key, const Any& value) {
        std::lock_guard<std::mutex> lock(st->mu);
        const std::size_t i = find_entry(st->entries, key);
        if (i == st->entries.size()) {
            st->entries.push_back(std::make_pair(key, value));
            return std::make_tuple(Any(), false);
        }
        Any previous = st->entries[i].second;
        st->entries[i].second = value;
        return std::make_tuple(previous, true);
    }

    bool CompareAndSwap(const Any& key, const Any& old_value,
                        const Any& new_value) {
        std::lock_guard<std::mutex> lock(st->mu);
        const std::size_t i = find_entry(st->entries, key);
        if (i == st->entries.size()) {
            return false;
        }
        if (!(st->entries[i].second == old_value)) {
            return false;
        }
        st->entries[i].second = new_value;
        return true;
    }

    bool CompareAndDelete(const Any& key, const Any& old_value) {
        std::lock_guard<std::mutex> lock(st->mu);
        const std::size_t i = find_entry(st->entries, key);
        if (i == st->entries.size()) {
            return false;
        }
        if (!(st->entries[i].second == old_value)) {
            return false;
        }
        st->entries.erase(st->entries.begin()
            + static_cast<std::ptrdiff_t>(i));
        return true;
    }

    void Range(const std::function<bool(Any, Any)>& fn) const {
        std::vector<std::pair<Any, Any>> snapshot;
        {
            std::lock_guard<std::mutex> lock(st->mu);
            snapshot = st->entries;
        }
        std::size_t i = 0;
        while (i < snapshot.size()) {
            if (!fn(snapshot[i].first, snapshot[i].second)) {
                return;
            }
            i += 1;
        }
    }

    void Clear() {
        std::lock_guard<std::mutex> lock(st->mu);
        st->entries.clear();
    }
};

// sync.Pool keeps a free list and an optional New constructor. the New field
// is a proxy over shared state so assigning through a copied handle updates
// the same pool, matching the shared lock and free list.
struct GoPoolNewField {
    std::shared_ptr<std::function<Any()>> fn =
        std::make_shared<std::function<Any()>>();

    GoPoolNewField() = default;

    GoPoolNewField& operator=(const std::function<Any()>& value) {
        *fn = value;
        return *this;
    }

    Any operator()() const {
        if (fn && *fn) {
            return (*fn)();
        }
        return Any();
    }

    operator std::function<Any()>() const {
        if (fn && *fn) {
            return *fn;
        }
        return std::function<Any()>();
    }

    bool is_nil() const { return !fn || !*fn; }
};

struct GoPoolState {
    std::mutex mu;
    std::vector<Any> items;
};

struct GoPool {
    std::shared_ptr<GoPoolState> st = std::make_shared<GoPoolState>();
    GoPoolNewField New;

    GoPool() = default;

    explicit GoPool(const std::function<Any()>& fn) { New = fn; }

    Any Get() {
        {
            std::lock_guard<std::mutex> lock(st->mu);
            if (!st->items.empty()) {
                Any value = st->items.back();
                st->items.pop_back();
                return value;
            }
        }
        return New();
    }

    void Put(const Any& value) {
        std::lock_guard<std::mutex> lock(st->mu);
        st->items.push_back(value);
    }
};

// sync.Cond waits on an internal condition variable and unlocks the user
// locker around the wait, which is what go's runtime does. the internal lock
// is released before re-locking the user locker so a signaler that already
// holds the user lock cannot deadlock against the woken waiter.
struct GoCondState {
    std::mutex mu;
    std::condition_variable cv;
    std::function<void()> unlock;
    std::function<void()> lock;
};

struct GoCond {
    std::shared_ptr<GoCondState> st = std::make_shared<GoCondState>();

    void Wait() {
        std::unique_lock<std::mutex> guard(st->mu);
        st->unlock();
        st->cv.wait(guard);
        guard.unlock();
        st->lock();
    }

    void Signal() {
        std::lock_guard<std::mutex> guard(st->mu);
        st->cv.notify_one();
    }

    void Broadcast() {
        std::lock_guard<std::mutex> guard(st->mu);
        st->cv.notify_all();
    }
};

inline GoCond* sync_new_cond(GoMutex* locker) {
    GoCond* cond = new GoCond();
    cond->st->lock = [locker] { locker->Lock(); };
    cond->st->unlock = [locker] { locker->Unlock(); };
    return cond;
}

inline GoCond* sync_new_cond(GoRWMutex* locker) {
    GoCond* cond = new GoCond();
    cond->st->lock = [locker] { locker->Lock(); };
    cond->st->unlock = [locker] { locker->Unlock(); };
    return cond;
}

// a sync value behind a pointer is nil-checked before dispatch: a go program
// that calls a method on a nil *sync.Mutex panics rather than crashing.
template <typename T>
inline T* sync_recv(T* p) {
    if (p == nullptr) {
        panic("runtime error: invalid memory address or nil pointer dereference");
    }
    return p;
}

// grows the receiver in place when the header owns spare capacity. the copy
// makes the shared buffer stable before the caller reads the old elements.
// go's allocator rounds allocation sizes to a small set of classes, which is
// observable through cap after append. the common classes below cover the
// small and medium sizes that this subset can reach in practice.
inline std::size_t size_class(std::size_t bytes) {
    static const std::size_t classes[] = {
        8, 16, 24, 32, 48, 64, 80, 96, 112, 128, 160, 192, 224, 256,
        320, 384, 448, 512, 640, 768, 896, 1024, 1280, 1536, 1792,
        2048, 2560, 3072, 3584, 4096,
    };
    for (std::size_t c : classes) {
        if (bytes <= c) {
            return c;
        }
    }
    return ((bytes + 4095) / 4096) * 4096;
}

template <typename T>
inline void slice_grow(Slice<T>& s, std::size_t extra) {
    const std::size_t limit = std::numeric_limits<std::size_t>::max();
    if (extra > limit - s.len) {
        panic("append: slice too large");
    }
    const std::size_t need = s.len + extra;
    if (need <= s.cap) {
        return;
    }
    std::size_t next = s.cap > limit / 2 ? limit : s.cap * 2;
    if (next < need) {
        next = need;
    }
    if (next > limit / sizeof(T)) {
        panic("append: slice too large");
    }
    const std::size_t bytes = next * sizeof(T);
    if (bytes > limit - 4095) {
        panic("append: slice too large");
    }
    next = size_class(bytes) / sizeof(T);
    auto buf = std::make_shared<std::vector<T>>(next);
    if (s.buf != nullptr) {
        std::copy(s.buf->begin() + static_cast<std::ptrdiff_t>(s.off),
                  s.buf->begin() + static_cast<std::ptrdiff_t>(s.off + s.len),
                  buf->begin());
    }
    s.buf = buf;
    s.off = 0;
    s.cap = next;
}

template <typename T>
inline void append_unchecked(Slice<T>& s, const T& v) {
    (*s.buf)[s.off + s.len] = v;
    s.len += 1;
}

// go grows once for the whole append, not once per element, so capacity is
// observable after appending several values at the same time.
template <typename T, typename... U>
inline Slice<T> append(const Slice<T>& s, const U&... xs) {
    Slice<T> out = s;
    slice_grow(out, sizeof...(xs));
    (append_unchecked(out, static_cast<T>(xs)), ...);
    return out;
}

template <typename T>
inline Slice<T> append_slice(const Slice<T>& s, const Slice<T>& other) {
    Slice<T> out = s;
    slice_grow(out, other.len);
    std::size_t i = 0;
    while (i < other.len) {
        (*out.buf)[out.off + out.len + i] = other[i];
        i += 1;
    }
    out.len += other.len;
    return out;
}

template <typename T>
inline std::int64_t copy_slice(Slice<T> dst, const Slice<T>& src) {
    const std::size_t n = dst.len < src.len ? dst.len : src.len;
    std::size_t i = 0;
    while (i < n) {
        dst[i] = src[i];
        i += 1;
    }
    return static_cast<std::int64_t>(n);
}

template <typename T>
inline Slice<T> slice_of(const Slice<T>& s, std::int64_t low,
                         std::int64_t high, std::int64_t max) {
    if (low < 0) {
        low = 0;
    }
    if (high < 0) {
        high = static_cast<std::int64_t>(s.len);
    }
    if (max < 0) {
        max = static_cast<std::int64_t>(s.cap);
    }
    check_slice_bounds(low, high, max);
    if (static_cast<std::uint64_t>(max) > s.cap) {
        panic("slice bounds out of range");
    }
    return Slice<T>(s.buf, s.off + static_cast<std::size_t>(low),
                    static_cast<std::size_t>(high - low),
                    static_cast<std::size_t>(max - low));
}

// slicing an array copies into fresh storage. go aliases the original array,
// but the emitted array is a value on the stack, so a copy is the only safe
// choice until arrays get an addressable representation.
template <typename T, std::size_t N>
inline Slice<T> slice_of(const std::array<T, N>& a, std::int64_t low,
                         std::int64_t high, std::int64_t max) {
    if (low < 0) {
        low = 0;
    }
    if (high < 0) {
        high = static_cast<std::int64_t>(N);
    }
    if (max < 0) {
        max = static_cast<std::int64_t>(N);
    }
    if (max > static_cast<std::int64_t>(N)) {
        // a three index expression may not raise the capacity past the array.
        panic("slice bounds out of range");
    }
    check_slice_bounds(low, high, max);
    auto buf = std::make_shared<std::vector<T>>(
        static_cast<std::size_t>(max - low));
    std::size_t i = 0;
    while (i < static_cast<std::size_t>(high - low)) {
        (*buf)[i] = a[static_cast<std::size_t>(low) + i];
        i += 1;
    }
    return Slice<T>(buf, 0, static_cast<std::size_t>(high - low),
                    static_cast<std::size_t>(max - low));
}

inline std::string substr(const std::string& s, std::int64_t low,
                          std::int64_t high) {
    if (low < 0) {
        low = 0;
    }
    if (high < 0) {
        high = static_cast<std::int64_t>(s.size());
    }
    check_slice_bounds(low, high, static_cast<std::int64_t>(s.size()));
    return s.substr(static_cast<std::size_t>(low),
                    static_cast<std::size_t>(high - low));
}

// appends one code point as utf-8. invalid code points become the replacement
// character, which is what go does for string(rune) and for %c.
inline void append_rune(std::string& out, std::int64_t cp) {
    std::uint32_t c = static_cast<std::uint32_t>(cp);
    if (cp < 0 || cp > 0x10ffff || (cp >= 0xd800 && cp <= 0xdfff)) {
        c = 0xfffd;
    }
    if (c < 0x80) {
        out.push_back(static_cast<char>(c));
    } else if (c < 0x800) {
        out.push_back(static_cast<char>(0xc0 | (c >> 6)));
        out.push_back(static_cast<char>(0x80 | (c & 0x3f)));
    } else if (c < 0x10000) {
        out.push_back(static_cast<char>(0xe0 | (c >> 12)));
        out.push_back(static_cast<char>(0x80 | ((c >> 6) & 0x3f)));
        out.push_back(static_cast<char>(0x80 | (c & 0x3f)));
    } else {
        out.push_back(static_cast<char>(0xf0 | (c >> 18)));
        out.push_back(static_cast<char>(0x80 | ((c >> 12) & 0x3f)));
        out.push_back(static_cast<char>(0x80 | ((c >> 6) & 0x3f)));
        out.push_back(static_cast<char>(0x80 | (c & 0x3f)));
    }
}

inline std::string string_from_rune(std::int64_t cp) {
    std::string out;
    append_rune(out, cp);
    return out;
}

inline std::size_t decode_rune(const std::string& s, std::size_t pos,
                               std::int64_t& cp);

inline Slice<std::int32_t> runes_from_string(const std::string& s) {
    std::size_t count = 0;
    std::size_t at = 0;
    while (at < s.size()) {
        std::int64_t cp = 0;
        std::size_t w = decode_rune(s, at, cp);
        at += w == 0 ? 1 : w;
        count += 1;
    }
    auto buf = std::make_shared<std::vector<std::int32_t>>(count);
    at = 0;
    std::size_t i = 0;
    while (at < s.size()) {
        std::int64_t cp = 0;
        std::size_t w = decode_rune(s, at, cp);
        if (w == 0) {
            cp = 0xfffd;
            w = 1;
        }
        (*buf)[i] = static_cast<std::int32_t>(cp);
        at += w;
        i += 1;
    }
    return Slice<std::int32_t>(buf, 0, i, i);
}

inline Slice<std::uint8_t> bytes_from_string(const std::string& s) {
    auto buf = std::make_shared<std::vector<std::uint8_t>>(s.size());
    std::size_t i = 0;
    while (i < s.size()) {
        (*buf)[i] = static_cast<std::uint8_t>(s[i]);
        i += 1;
    }
    return Slice<std::uint8_t>(buf, 0, s.size(), s.size());
}

inline std::string string_from_bytes(const Slice<std::uint8_t>& s) {
    std::string out(s.len, '\0');
    std::size_t i = 0;
    while (i < s.len) {
        out[i] = static_cast<char>(s[i]);
        i += 1;
    }
    return out;
}

inline std::string string_from_runes(const Slice<std::int32_t>& s) {
    std::string out;
    std::size_t i = 0;
    while (i < s.len) {
        append_rune(out, static_cast<std::int64_t>(s[i]));
        i += 1;
    }
    return out;
}

inline std::int64_t copy_bytes(Slice<std::uint8_t> dst,
                               const std::string& src) {
    const std::size_t n = dst.len < src.size() ? dst.len : src.size();
    std::size_t i = 0;
    while (i < n) {
        dst[i] = static_cast<std::uint8_t>(src[i]);
        i += 1;
    }
    return static_cast<std::int64_t>(n);
}

// decodes one rune from s at pos. returns the byte width, or zero when the
// bytes are not a valid encoding.
inline std::size_t decode_rune(const std::string& s, std::size_t pos,
                               std::int64_t& cp) {
    if (pos >= s.size()) {
        return 0;
    }
    const unsigned char b0 = static_cast<unsigned char>(s[pos]);
    if (b0 < 0x80) {
        cp = b0;
        return 1;
    }
    std::size_t need = 0;
    std::int64_t value = 0;
    if ((b0 & 0xe0) == 0xc0) {
        need = 1;
        value = b0 & 0x1f;
    } else if ((b0 & 0xf0) == 0xe0) {
        need = 2;
        value = b0 & 0x0f;
    } else if ((b0 & 0xf8) == 0xf0) {
        need = 3;
        value = b0 & 0x07;
    } else {
        return 0;
    }
    if (pos + need >= s.size()) {
        return 0;
    }
    for (std::size_t k = 1; k <= need; ++k) {
        const unsigned char b = static_cast<unsigned char>(s[pos + k]);
        if ((b & 0xc0) != 0x80) {
            return 0;
        }
        value = (value << 6) | (b & 0x3f);
    }
    // reject overlong encodings, surrogate halves and values outside the
    // unicode range. go's utf8 decoder treats each of these as invalid.
    if ((need == 1 && value < 0x80)
        || (need == 2 && value < 0x800)
        || (need == 3 && value < 0x10000)
        || (value >= 0xd800 && value <= 0xdfff)
        || value > 0x10ffff) {
        return 0;
    }
    cp = value;
    return need + 1;
}

// returns the byte position after the next rune. invalid bytes consume one
// byte and produce the replacement rune, which is what a go range loop does.
inline std::int64_t next_rune(const std::string& s, std::int64_t pos,
                              std::int64_t& cp) {
    std::int64_t value = 0;
    const std::size_t w = decode_rune(s, static_cast<std::size_t>(pos), value);
    if (w == 0) {
        cp = 0xfffd;
        return pos + 1;
    }
    cp = value;
    return pos + static_cast<std::int64_t>(w);
}

inline std::int64_t skip_rune(const std::string& s, std::int64_t pos) {
    std::int64_t value = 0;
    return next_rune(s, pos, value);
}

inline std::string itoa(std::int64_t v) {
    char buf[32];
    const auto res = std::to_chars(buf, buf + sizeof(buf), v);
    return std::string(buf, res.ptr);
}

inline std::string getenv(const std::string& key) {
    const char* value = std::getenv(key.c_str());
    return value != nullptr ? std::string(value) : std::string();
}

// checked integer division, because go panics while c++ traps with a signal
// that would not match the expected exit status. the minimum value divided by
// -1 wraps back to itself in go instead of overflowing.
inline std::int64_t idiv(std::int64_t a, std::int64_t b) {
    if (b == 0) {
        panic("integer divide by zero");
    }
    if (b == -1) {
        return static_cast<std::int64_t>(static_cast<std::uint64_t>(0)
                                         - static_cast<std::uint64_t>(a));
    }
    return a / b;
}

inline std::int64_t irem(std::int64_t a, std::int64_t b) {
    if (b == 0) {
        panic("integer divide by zero");
    }
    if (b == -1) {
        return 0;
    }
    return a % b;
}

// go defines shifts by large or negative counts. c++ makes both undefined.
template <typename T>
inline T shift_left(T v, std::int64_t n) {
    using U = typename std::make_unsigned<T>::type;
    if (n < 0) {
        panic("negative shift count");
    }
    if (static_cast<std::uint64_t>(n) >= sizeof(T) * 8u) {
        return 0;
    }
    return static_cast<T>(static_cast<U>(v) << n);
}

template <typename T>
inline T shift_right(T v, std::int64_t n) {
    if (n < 0) {
        panic("negative shift count");
    }
    if (static_cast<std::uint64_t>(n) >= sizeof(T) * 8u) {
        return v < 0 ? static_cast<T>(-1) : static_cast<T>(0);
    }
    return static_cast<T>(v >> n);
}

// go's shortest form uses the %g rule with the digit count as the exponent
// threshold. std::to_chars switches to exponent form one decimal place
// earlier (1e-04 instead of 0.0001), so the exponent case is re-rendered when
// go would have stayed in fixed notation.
inline std::string fixed_from_parts(std::string digits, std::int64_t dp,
                                    bool neg) {
    std::string out;
    if (neg) {
        out += '-';
    }
    if (dp <= 0) {
        out += "0.";
        out.append(static_cast<std::size_t>(-dp), '0');
        out += digits;
    } else if (dp >= static_cast<std::int64_t>(digits.size())) {
        out += digits;
        out.append(static_cast<std::size_t>(dp
                    - static_cast<std::int64_t>(digits.size())), '0');
    } else {
        out.append(digits, 0, static_cast<std::size_t>(dp));
        out += '.';
        out.append(digits, static_cast<std::size_t>(dp), std::string::npos);
    }
    return out;
}

// go's shortest form is the %g rule with the precision fixed at six digits
// for the exponent decision. std::to_chars uses a different threshold and may
// choose fixed where go chooses exponent or the reverse, so the digits are
// parsed once and re-rendered in go's style.
inline std::string normalize_exponent(const std::string& in) {
    std::string s = in;
    bool neg = false;
    if (!s.empty() && (s[0] == '-' || s[0] == '+')) {
        neg = s[0] == '-';
        s.erase(s.begin());
    }
    std::string digits;
    std::int64_t dp = 0;
    const std::size_t eat = s.find('e');
    if (eat == std::string::npos) {
        const std::size_t dot = s.find('.');
        const std::string whole = dot == std::string::npos ? s : s.substr(0, dot);
        const std::string frac =
            dot == std::string::npos ? std::string() : s.substr(dot + 1);
        digits = whole + frac;
        dp = static_cast<std::int64_t>(whole.size());
    } else {
        const std::string mantissa = s.substr(0, eat);
        std::string exponent = s.substr(eat + 1);
        bool exp_neg = false;
        if (!exponent.empty() && (exponent[0] == '+' || exponent[0] == '-')) {
            exp_neg = exponent[0] == '-';
            exponent.erase(exponent.begin());
        }
        std::int64_t exp = 0;
        for (const char c : exponent) {
            if (c >= '0' && c <= '9') {
                exp = exp * 10 + (c - '0');
            }
        }
        if (exp_neg) {
            exp = -exp;
        }
        const std::size_t dot = mantissa.find('.');
        const std::string whole =
            dot == std::string::npos ? mantissa : mantissa.substr(0, dot);
        const std::string frac =
            dot == std::string::npos ? std::string() : mantissa.substr(dot + 1);
        digits = whole + frac;
        dp = static_cast<std::int64_t>(whole.size()) + exp;
    }
    bool all_zero = true;
    for (const char c : digits) {
        if (c != '0') {
            all_zero = false;
            break;
        }
    }
    if (all_zero) {
        return neg ? "-0" : "0";
    }
    std::size_t lead = 0;
    while (lead < digits.size() && digits[lead] == '0') {
        lead += 1;
    }
    digits.erase(0, lead);
    dp -= static_cast<std::int64_t>(lead);
    while (digits.size() > 1 && digits.back() == '0') {
        digits.pop_back();
    }
    const std::int64_t exp = dp - 1;
    if (exp < -4 || exp >= 6) {
        std::string mantissa = digits.substr(0, 1);
        if (digits.size() > 1) {
            mantissa += '.';
            mantissa += digits.substr(1);
        }
        std::string exp_text = std::to_string(exp < 0 ? -exp : exp);
        while (exp_text.size() < 2) {
            exp_text.insert(exp_text.begin(), '0');
        }
        std::string out;
        if (neg) {
            out += '-';
        }
        out += mantissa;
        out += 'e';
        out += exp < 0 ? '-' : '+';
        out += exp_text;
        return out;
    }
    return fixed_from_parts(digits, dp, neg);
}

inline std::string format_shortest(double v) {
    if (std::isnan(v)) {
        return "NaN";
    }
    if (std::isinf(v)) {
        return v < 0 ? "-Inf" : "+Inf";
    }
    char buf[64];
    const auto res = std::to_chars(buf, buf + sizeof(buf), v);
    return normalize_exponent(std::string(buf, res.ptr));
}

inline std::string format_shortest(float v) {
    if (std::isnan(v)) {
        return "NaN";
    }
    if (std::isinf(v)) {
        return v < 0 ? "-Inf" : "+Inf";
    }
    char buf[64];
    const auto res = std::to_chars(buf, buf + sizeof(buf), v);
    return normalize_exponent(std::string(buf, res.ptr));
}

inline char hex_digit(unsigned v, bool upper) {
    if (v < 10) {
        return static_cast<char>('0' + v);
    }
    return static_cast<char>((upper ? 'A' : 'a') + (v - 10));
}

// the printable test approximates go's unicode category tables: control,
// format, surrogate, and private use runes are not graphic, and the space
// separators other than ascii space are not printable. every other code point
// is treated as a letter, mark, number, punctuation, or symbol.
inline bool is_graphic_rune(std::int64_t cp) {
    if (cp < 0 || cp > 0x10ffff) {
        return false;
    }
    if (cp < 0x20 || (cp >= 0x7f && cp <= 0x9f)) {
        return false;
    }
    if (cp == 0xad || cp == 0x61c || cp == 0x180e) {
        return false;
    }
    if (cp >= 0x600 && cp <= 0x605) {
        return false;
    }
    if (cp == 0x6dd || cp == 0x70f || cp == 0x8e2 || cp == 0x110bd) {
        return false;
    }
    if (cp >= 0xd800 && cp <= 0xdfff) {
        return false;
    }
    if ((cp >= 0x200b && cp <= 0x200f)
        || (cp >= 0x2028 && cp <= 0x202e)
        || (cp >= 0x2060 && cp <= 0x2064)
        || (cp >= 0x2066 && cp <= 0x206f)) {
        return false;
    }
    if (cp == 0xfeff || (cp >= 0xfff9 && cp <= 0xfffb)) {
        return false;
    }
    if (cp >= 0xe000 && cp <= 0xf8ff) {
        return false;
    }
    if (cp >= 0xf0000) {
        return false;
    }
    return true;
}

inline bool is_print_rune(std::int64_t cp) {
    if (!is_graphic_rune(cp)) {
        return false;
    }
    if (cp == 0x20) {
        return true;
    }
    if (cp == 0xa0 || cp == 0x1680 || (cp >= 0x2000 && cp <= 0x200a)
        || cp == 0x202f || cp == 0x205f || cp == 0x3000) {
        return false;
    }
    return true;
}

inline std::string quote_bytes(const std::string& s) {
    std::string out = "\"";
    std::size_t i = 0;
    while (i < s.size()) {
        const unsigned char c = static_cast<unsigned char>(s[i]);
        if (c == '"') {
            out += "\\\"";
            i += 1;
        } else if (c == '\\') {
            out += "\\\\";
            i += 1;
        } else if (c == '\a') {
            out += "\\a";
            i += 1;
        } else if (c == '\b') {
            out += "\\b";
            i += 1;
        } else if (c == '\f') {
            out += "\\f";
            i += 1;
        } else if (c == '\n') {
            out += "\\n";
            i += 1;
        } else if (c == '\r') {
            out += "\\r";
            i += 1;
        } else if (c == '\t') {
            out += "\\t";
            i += 1;
        } else if (c == '\v') {
            out += "\\v";
            i += 1;
        } else if (c < 0x20 || c == 0x7f) {
            out += "\\x";
            out += hex_digit((c >> 4) & 0xf, false);
            out += hex_digit(c & 0xf, false);
            i += 1;
        } else if (c < 0x80) {
            out.push_back(static_cast<char>(c));
            i += 1;
        } else {
            std::int64_t cp = 0;
            const std::size_t width = decode_rune(s, i, cp);
            if (width == 0) {
                out += "\\x";
                out += hex_digit((c >> 4) & 0xf, false);
                out += hex_digit(c & 0xf, false);
                i += 1;
            } else if (!is_print_rune(cp)) {
                // go escapes a non printable rune with \u or \U instead of
                // writing its utf-8 bytes.
                if (cp < 0x10000) {
                    out += "\\u";
                    int shift = 12;
                    while (shift >= 0) {
                        out += hex_digit(
                            (static_cast<unsigned>(cp) >> shift) & 0xf, false);
                        shift -= 4;
                    }
                } else {
                    out += "\\U";
                    int shift = 28;
                    while (shift >= 0) {
                        out += hex_digit(
                            (static_cast<unsigned>(cp) >> shift) & 0xf, false);
                        shift -= 4;
                    }
                }
                i += width;
            } else {
                out.append(s, i, width);
                i += width;
            }
        }
    }
    out += "\"";
    return out;
}

inline std::string quote_rune(std::int64_t cp) {
    std::string out = "'";
    if (cp == '\'') {
        out += "\\'";
    } else if (cp == '\\') {
        out += "\\\\";
    } else if (cp == '\a') {
        out += "\\a";
    } else if (cp == '\b') {
        out += "\\b";
    } else if (cp == '\f') {
        out += "\\f";
    } else if (cp == '\n') {
        out += "\\n";
    } else if (cp == '\r') {
        out += "\\r";
    } else if (cp == '\t') {
        out += "\\t";
    } else if (cp == '\v') {
        out += "\\v";
    } else if (cp >= 0x20 && cp < 0x7f) {
        out.push_back(static_cast<char>(cp));
    } else if (cp >= 0 && (cp < 0x20 || cp == 0x7f)) {
        out += "\\x";
        out += hex_digit((static_cast<unsigned>(cp) >> 4) & 0xf, false);
        out += hex_digit(static_cast<unsigned>(cp) & 0xf, false);
    } else {
        append_rune(out, cp);
    }
    out += "'";
    return out;
}

// value writers shared by print, println, and the formatting verbs. the
// overload set is the only place that decides how a c++ type prints.
inline void write_value(std::ostream& out, const std::string& v) {
    out << v;
}

inline void write_value(std::ostream& out, const char* v) {
    out << (v != nullptr ? v : "");
}

// an error prints as its message, and a nil error prints as <nil>. a typed nil
// pointer error already carries the <nil> text from its constructor.
inline void write_value(std::ostream& out, const Error& v) {
    out << (v.nil ? std::string("<nil>") : v.msg);
}

inline void write_value(std::ostream& out, bool v) {
    out << (v ? "true" : "false");
}

template <typename T>
inline typename std::enable_if<std::is_integral<T>::value
                                   && !std::is_same<T, bool>::value,
                               void>::type
write_value(std::ostream& out, T v) {
    if (std::is_signed<T>::value) {
        out << static_cast<std::int64_t>(v);
    } else {
        out << static_cast<std::uint64_t>(v);
    }
}

inline void write_value(std::ostream& out, double v) {
    out << format_shortest(v);
}

inline void write_value(std::ostream& out, float v) {
    out << format_shortest(v);
}

// go prints a function value as the address of its code, which is not
// reproducible between builds. a stable marker keeps structs and slices that
// contain function fields printable without pretending to match that address.
template <typename R, typename... A>
inline void write_value(std::ostream& out, const std::function<R(A...)>& v) {
    out << (v ? "<func>" : "<nil>");
}

template <typename T>
inline typename std::enable_if<is_struct_value<T>::value, void>::type
write_value(std::ostream& out, const T& v) {
    if constexpr (has_go_string<T>::value) {
        out << virex_go_string(v);
    } else {
        out << v;
    }
}

// a wrapped named basic value prints its String() text, matching the verb v
// path that fmt uses for Print and Println.
template <typename T>
inline void write_value(std::ostream& out, const stringer_value<T>& v) {
    out << v.text;
}

template <typename T>
inline void write_value(std::ostream& out, const Slice<T>& v) {
    out << '[';
    std::size_t i = 0;
    while (i < v.len) {
        if (i != 0) {
            out << ' ';
        }
        write_value(out, v[i]);
        i += 1;
    }
    out << ']';
}

template <typename T, std::size_t N>
inline void write_value(std::ostream& out, const std::array<T, N>& v) {
    out << '[';
    std::size_t i = 0;
    while (i < N) {
        if (i != 0) {
            out << ' ';
        }
        write_value(out, v[i]);
        i += 1;
    }
    out << ']';
}

// fmt prints a nil pointer as <nil>. a pointer to a struct, slice, or array
// prints with a leading & before the pointee, other pointers print their
// address. a String or Error method on the pointee wins over both rules.
template <typename T>
inline void write_value(std::ostream& out, T* v) {
    if (v == nullptr) {
        out << "<nil>";
        return;
    }
    if constexpr (has_go_string_ptr<T>::value) {
        out << virex_go_string(v);
    } else if constexpr (has_go_string<T>::value) {
        out << virex_go_string(*v);
    } else if constexpr (is_struct_value<T>::value
                         || is_slice_value<T>::value
                         || is_std_array_value<T>::value) {
        out << '&';
        write_value(out, *v);
    } else {
        out << static_cast<const void*>(v);
    }
}

// a channel prints as the address of its shared state, like go prints the
// channel pointer. the exact value cannot match go, so tests never compare it.
template <typename T>
inline void write_value(std::ostream& out, const Chan<T>& c) {
    if (!c.st) {
        out << "<nil>";
        return;
    }
    out << "0x" << std::hex
        << reinterpret_cast<std::uintptr_t>(c.st.get()) << std::dec;
}

// the sync types have no go visible fields worth reproducing, so printing them
// only has to stay compilable for a struct that happens to contain one.
inline void write_value(std::ostream& out, const GoMutex&) { out << "{}"; }

inline void write_value(std::ostream& out, const GoRWMutex&) { out << "{}"; }

inline void write_value(std::ostream& out, const GoWaitGroup& w) {
    out << '{' << w.st->count << '}';
}

inline void write_value(std::ostream& out, const GoOnce&) { out << "{}"; }

inline bool is_string_operand(const std::string&) {
    return true;
}

inline bool is_string_operand(const char*) {
    return true;
}

template <std::size_t N>
inline bool is_string_operand(const char (&)[N]) {
    return true;
}

template <typename T>
inline bool is_string_operand(const T&) {
    return false;
}

// Print inserts a space between two operands only when neither is a go string.
// a Stringer over a named string still has string kind, so report that.
template <typename T>
inline bool is_string_operand(const stringer_value<T>&) {
    return std::is_same<typename std::decay<T>::type, std::string>::value;
}

// fmt.Print adds a space between two operands only when neither is a string.
inline void print_to(std::ostream&) {}

template <typename T>
inline void print_to(std::ostream& out, const T& v) {
    write_value(out, v);
}

template <typename T, typename U, typename... Rest>
inline void print_to(std::ostream& out, const T& v, const U& u,
                     const Rest&... rest) {
    write_value(out, v);
    if (!is_string_operand(v) && !is_string_operand(u)) {
        out << ' ';
    }
    print_to(out, u, rest...);
}

// fmt.Println separates every pair with one space.
inline void println_to(std::ostream&) {}

template <typename T>
inline void println_to(std::ostream& out, const T& v) {
    write_value(out, v);
}

template <typename T, typename... Rest>
inline void println_to(std::ostream& out, const T& v, const Rest&... rest) {
    write_value(out, v);
    if (sizeof...(rest) > 0) {
        out << ' ';
    }
    println_to(out, rest...);
}

template <typename... Args>
inline std::int64_t print(const Args&... args) {
    std::ostringstream out;
    print_to(out, args...);
    const std::string text = out.str();
    std::cout << text;
    return static_cast<std::int64_t>(text.size());
}

template <typename... Args>
inline std::int64_t println(const Args&... args) {
    std::ostringstream out;
    println_to(out, args...);
    out << '\n';
    const std::string text = out.str();
    std::cout << text;
    return static_cast<std::int64_t>(text.size());
}

template <typename... Args>
inline void eprint(const Args&... args) {
    print_to(std::cerr, args...);
}

template <typename... Args>
inline void eprintln(const Args&... args) {
    println_to(std::cerr, args...);
    std::cerr << '\n';
}

template <typename... Args>
inline std::string sprint(const Args&... args) {
    std::ostringstream out;
    print_to(out, args...);
    return out.str();
}

template <typename... Args>
inline std::string sprintln(const Args&... args) {
    std::ostringstream out;
    println_to(out, args...);
    out << '\n';
    return out.str();
}

template <typename T>
inline std::string sprint_slice(const Slice<T>& args) {
    std::ostringstream out;
    for (std::size_t i = 0; i < args.len; ++i) {
        write_value(out, args[static_cast<std::int64_t>(i)]);
    }
    return out.str();
}

template <typename T>
inline std::string sprintln_slice(const Slice<T>& args) {
    std::ostringstream out;
    for (std::size_t i = 0; i < args.len; ++i) {
        if (i > 0) out << ' ';
        write_value(out, args[static_cast<std::int64_t>(i)]);
    }
    out << '\n';
    return out.str();
}

// padding follows printf: '-' pads on the right, '0' pads after a sign, and
// a precision on an integer turns the zero flag off.
inline std::string pad_field(const std::string& body, bool left, bool zero,
                             int width) {
    if (width <= static_cast<int>(body.size())) {
        return body;
    }
    const std::size_t count =
        static_cast<std::size_t>(width) - body.size();
    if (left) {
        return body + std::string(count, ' ');
    }
    if (!zero) {
        return std::string(count, ' ') + body;
    }
    if (!body.empty() && (body[0] == '-' || body[0] == '+')) {
        return body.substr(0, 1) + std::string(count, '0') + body.substr(1);
    }
    return std::string(count, '0') + body;
}

inline std::string unsigned_digits(std::uint64_t v, unsigned base,
                                   bool upper) {
    if (v == 0) {
        return "0";
    }
    std::string out;
    while (v > 0) {
        out.insert(out.begin(), hex_digit(static_cast<unsigned>(v % base),
                                          upper));
        v /= base;
    }
    return out;
}

inline std::string signed_digits(std::int64_t v, unsigned base, bool upper) {
    if (v < 0) {
        const std::uint64_t mag =
            static_cast<std::uint64_t>(-(v + 1)) + 1u;
        return "-" + unsigned_digits(mag, base, upper);
    }
    return unsigned_digits(static_cast<std::uint64_t>(v), base, upper);
}

struct format_spec {
    bool left = false;
    bool zero = false;
    bool plus = false;
    bool space = false;
    bool alt = false;
    int width = 0;
    int precision = -1;
    char verb = 'v';
};

inline std::string apply_int_format(const format_spec& spec,
                                    std::string digits,
                                    const std::string& prefix) {
    if (spec.precision >= 0
        && spec.precision > static_cast<int>(digits.size())) {
        const std::size_t fill =
            static_cast<std::size_t>(spec.precision) - digits.size();
        if (!digits.empty() && digits[0] == '-') {
            digits = "-" + std::string(fill, '0') + digits.substr(1);
        } else {
            digits = std::string(fill, '0') + digits;
        }
    }
    std::string body = prefix + digits;
    if (!digits.empty() && digits[0] == '-') {
        body = "-" + prefix + digits.substr(1);
    } else if (spec.plus) {
        body = "+" + prefix + digits;
    } else if (spec.space) {
        body = " " + prefix + digits;
    }
    return pad_field(body, spec.left, spec.zero && spec.precision < 0,
                     spec.width);
}

// approximates strconv.IsPrint closely enough for the %#U annotation. control,
// format, surrogate and private-use code points are rejected; the common
// printable blocks are accepted. the exact unicode tables live in the go
// standard library and are intentionally not duplicated here.
inline bool is_print_rune(std::uint64_t cp) {
    if (cp > 0x10ffff) {
        return false;
    }
    if (cp < 0x20 || (cp >= 0x7f && cp < 0xa0)) {
        return false;
    }
    if (cp >= 0xd800 && cp <= 0xdfff) {
        return false;
    }
    if (cp == 0xad || cp == 0x061c || cp == 0x180e) {
        return false;
    }
    if (cp >= 0x200b && cp <= 0x200f) {
        return false;
    }
    if (cp >= 0x202a && cp <= 0x202e) {
        return false;
    }
    if (cp >= 0x2060 && cp <= 0x206f) {
        return false;
    }
    if (cp >= 0xfe00 && cp <= 0xfe0f) {
        return false;
    }
    if (cp == 0xfeff) {
        return false;
    }
    if (cp >= 0xe000 && cp <= 0xf8ff) {
        return false;
    }
    if (cp >= 0xe0000 && cp <= 0xe007f) {
        return false;
    }
    return true;
}

// %U prints U+XXXX with at least four uppercase hex digits. the precision
// raises the minimum digit count and the zero flag is ignored, matching go.
inline std::string format_unicode(const format_spec& spec, std::uint64_t v) {
    int prec = spec.precision > 4 ? spec.precision : 4;
    std::string hex = unsigned_digits(v, 16, true);
    if (static_cast<int>(hex.size()) < prec) {
        hex.insert(0, static_cast<std::size_t>(prec) - hex.size(), '0');
    }
    std::string body = "U+" + hex;
    if (spec.alt && v <= 0x10ffff && is_print_rune(v)) {
        body += " ";
        body += quote_rune(static_cast<std::int64_t>(v));
    }
    return pad_field(body, spec.left, false, spec.width);
}

inline std::string format_integer(const format_spec& spec, std::int64_t v,
                                  bool upper) {
    switch (spec.verb) {
    case 'd':
        return apply_int_format(spec,
                                signed_digits(v, 10, false), "");
    case 'v':
        return apply_int_format(spec,
                                signed_digits(v, 10, false), "");
    case 'x':
        return apply_int_format(spec, signed_digits(v, 16, upper),
                                spec.alt ? "0x" : "");
    case 'X':
        return apply_int_format(spec, signed_digits(v, 16, true),
                                spec.alt ? "0X" : "");
    case 'o':
        return apply_int_format(spec, signed_digits(v, 8, false),
                                spec.alt ? "0" : "");
    case 'b':
        return apply_int_format(spec, signed_digits(v, 2, false),
                                spec.alt ? "0b" : "");
    case 'c':
        return pad_field(string_from_rune(v), spec.left, false, spec.width);
    case 'q':
        return pad_field(quote_rune(v), spec.left, false, spec.width);
    case 'U':
        return format_unicode(spec, static_cast<std::uint64_t>(v));
    default:
        return std::string("%!") + spec.verb + "(int64=" + itoa(v) + ")";
    }
}

inline std::string format_string(const format_spec& spec,
                                 const std::string& v) {
    if (spec.verb == 'v' || spec.verb == 's') {
        std::string body = v;
        if (spec.precision >= 0
            && static_cast<std::size_t>(spec.precision) < body.size()) {
            body = body.substr(0, static_cast<std::size_t>(spec.precision));
        }
        return pad_field(body, spec.left, false, spec.width);
    }
    if (spec.verb == 'q') {
        return pad_field(quote_bytes(v), spec.left, false, spec.width);
    }
    if (spec.verb == 'x' || spec.verb == 'X') {
        const bool upper = spec.verb == 'X';
        std::string body;
        for (const char ch : v) {
            const unsigned c = static_cast<unsigned char>(ch);
            body += hex_digit((c >> 4) & 0xf, upper);
            body += hex_digit(c & 0xf, upper);
        }
        if (spec.space && !body.empty()) {
            body.insert(body.begin(), ' ');
        }
        return pad_field(body, spec.left, spec.zero, spec.width);
    }
    return std::string("%!") + spec.verb + "(string=" + v + ")";
}

inline std::string format_bool(const format_spec& spec, bool v) {
    if (spec.verb == 't' || spec.verb == 'v') {
        return pad_field(v ? "true" : "false", spec.left, false, spec.width);
    }
    return std::string("%!") + spec.verb + "(bool=" + (v ? "true" : "false")
        + ")";
}

inline std::string float_with_printf(const format_spec& spec, double v,
                                     char verb) {
    if (std::isnan(v)) {
        return pad_field("NaN", spec.left, false, spec.width);
    }
    if (std::isinf(v)) {
        return pad_field(v < 0 ? "-Inf" : "+Inf", spec.left, false,
                         spec.width);
    }
    std::string fmt = "%";
    if (spec.left) {
        fmt += '-';
    }
    if (spec.plus) {
        fmt += '+';
    }
    if (spec.space) {
        fmt += ' ';
    }
    if (spec.alt) {
        fmt += '#';
    }
    if (spec.zero) {
        fmt += '0';
    }
    if (spec.width > 0) {
        fmt += std::to_string(spec.width);
    }
    if (spec.precision >= 0) {
        fmt += '.';
        fmt += std::to_string(spec.precision);
    }
    fmt += verb;
    char buf[512];
    const int n = std::snprintf(buf, sizeof(buf), fmt.c_str(), v);
    if (n < 0) {
        return std::string("%!") + verb + "(float64)";
    }
    const std::size_t size = static_cast<std::size_t>(n);
    if (size < sizeof(buf)) {
        return std::string(buf, size);
    }
    // snprintf reports the length it would have written. the fixed buffer is
    // too small, so allocate exactly that size instead of reading past it.
    std::vector<char> large(size + 1);
    const int written =
        std::snprintf(large.data(), large.size(), fmt.c_str(), v);
    if (written < 0) {
        return std::string("%!") + verb + "(float64)";
    }
    return std::string(large.data(),
                       static_cast<std::size_t>(written) < large.size()
                           ? static_cast<std::size_t>(written)
                           : size);
}

inline std::string format_double(const format_spec& spec, double v,
                                 bool as_float) {
    if (spec.verb == 'v') {
        return pad_field(as_float ? format_shortest(static_cast<float>(v))
                                  : format_shortest(v),
                         spec.left, false, spec.width);
    }
    if (spec.verb == 'f' || spec.verb == 'F' || spec.verb == 'e'
        || spec.verb == 'E') {
        return float_with_printf(spec, v, spec.verb);
    }
    if (spec.verb == 'g' || spec.verb == 'G') {
        if (spec.precision < 0) {
            return pad_field(as_float ? format_shortest(static_cast<float>(v))
                                      : format_shortest(v),
                             spec.left, false, spec.width);
        }
        return float_with_printf(spec, v, spec.verb);
    }
    return std::string("%!") + spec.verb + "(float64=" + format_shortest(v)
        + ")";
}

// dispatch overloads keep the template below small. the float overload exists
// so that %v of a float32 keeps 32 bit shortest output instead of widening.
inline std::string format_value(const format_spec& spec, const std::string& v) {
    return format_string(spec, v);
}

inline std::string format_value(const format_spec& spec, const char* v) {
    return format_string(spec, v != nullptr ? std::string(v) : std::string());
}

// fmt prints an error through its message. nil and typed nil both render as
// <nil>, matching the value writer above.
inline std::string format_value(const format_spec& spec, const Error& v) {
    if (v.nil) {
        return pad_field("<nil>", spec.left, false, spec.width);
    }
    return format_string(spec, v.msg);
}

inline std::string format_value(const format_spec& spec, bool v) {
    return format_bool(spec, v);
}

inline std::string format_value(const format_spec& spec, double v) {
    return format_double(spec, v, false);
}

inline std::string format_value(const format_spec& spec, float v) {
    return format_double(spec, static_cast<double>(v), true);
}

template <typename T>
inline typename std::enable_if<is_struct_value<T>::value, std::string>::type
format_value(const format_spec& spec, const T& v) {
    if constexpr (has_go_string<T>::value) {
        if (!spec.alt && (spec.verb == 'v' || spec.verb == 's'
                          || spec.verb == 'q' || spec.verb == 'x'
                          || spec.verb == 'X')) {
            return format_string(spec, virex_go_string(v));
        }
    }
    std::ostringstream out;
    out << v;
    if (spec.verb == 'v') {
        return pad_field(out.str(), spec.left, false, spec.width);
    }
    return std::string("%!") + spec.verb + "(struct=" + out.str() + ")";
}

// a wrapped named basic value defers to its String() text for the string
// verbs and to the raw value for numeric verbs, which is exactly what fmt
// does when it checks for a Stringer before formatting.
template <typename T>
inline std::string format_value(const format_spec& spec,
                                const stringer_value<T>& v) {
    if (!spec.alt && (spec.verb == 'v' || spec.verb == 's'
                      || spec.verb == 'q' || spec.verb == 'x'
                      || spec.verb == 'X')) {
        return format_string(spec, v.text);
    }
    return format_value(spec, v.raw);
}

// an any value formats as its dynamic value, exactly as fmt does once it has
// unpacked the interface.
inline std::string format_value(const format_spec& spec, const Any& v) {
    if (v.is_nil()) {
        return pad_field("<nil>", spec.left, false, spec.width);
    }
    return v.format_fn(spec, v.data.get());
}

template <typename T>
inline std::string any_format(const format_spec& spec, const T& value) {
    return format_value(spec, value);
}

inline void write_value(std::ostream& out, const Any& v) {
    if (v.is_nil()) {
        out << "<nil>";
        return;
    }
    const format_spec spec;
    out << v.format_fn(spec, v.data.get());
}

// a non-empty interface prints through the same dynamic value as any. the
// concrete format hook already honours a generated String or Error method.
inline std::string format_value(const format_spec& spec, const Iface& v) {
    return format_value(spec, static_cast<const Any&>(v));
}

inline void write_value(std::ostream& out, const Iface& v) {
    write_value(out, static_cast<const Any&>(v));
}

// %p always prints the address, even when the pointee has a String method.
// the string verbs use that method, and %v falls back to the value writer.
template <typename T>
inline std::string format_value(const format_spec& spec, T* v) {
    if (v == nullptr) {
        return pad_field("<nil>", spec.left, false, spec.width);
    }
    if (spec.verb == 'p') {
        std::ostringstream out;
        out << static_cast<const void*>(v);
        return pad_field(out.str(), spec.left, false, spec.width);
    }
    if (!spec.alt && (spec.verb == 'v' || spec.verb == 's'
                      || spec.verb == 'q' || spec.verb == 'x'
                      || spec.verb == 'X')) {
        if constexpr (has_go_string_ptr<T>::value) {
            return format_string(spec, virex_go_string(v));
        } else if constexpr (has_go_string<T>::value) {
            return format_string(spec, virex_go_string(*v));
        }
    }
    std::ostringstream out;
    write_value(out, v);
    if (spec.verb == 'v') {
        return pad_field(out.str(), spec.left, false, spec.width);
    }
    return std::string("%!") + spec.verb + "(*" + out.str() + ")";
}

template <typename T>
inline std::string collection_text(const Slice<T>& v) {
    std::ostringstream out;
    write_value(out, v);
    return out.str();
}

template <typename T, std::size_t N>
inline std::string collection_text(const std::array<T, N>& v) {
    std::ostringstream out;
    write_value(out, v);
    return out.str();
}

template <typename T>
inline std::string format_value(const format_spec& spec, const Slice<T>& v) {
    if (spec.verb == 'v') {
        return pad_field(collection_text(v), spec.left, false, spec.width);
    }
    return std::string("%!") + spec.verb + "(slice=" + collection_text(v)
        + ")";
}

// a byte slice formats like a string for the string verbs and like a run of
// hex digits for %x, which is what go does for []byte.
inline std::string format_byte_run(const format_spec& spec,
                                   const std::uint8_t* data,
                                   std::size_t n) {
    if (spec.verb == 's' || spec.verb == 'v') {
        return pad_field(
            std::string(n == 0 ? "" : reinterpret_cast<const char*>(data), n),
            spec.left, false, spec.width);
    }
    if (spec.verb == 'q') {
        return pad_field(
            quote_bytes(std::string(
                n == 0 ? "" : reinterpret_cast<const char*>(data), n)),
            spec.left, false, spec.width);
    }
    if (spec.verb == 'x' || spec.verb == 'X') {
        const bool upper = spec.verb == 'X';
        const char* digits = upper ? "0123456789ABCDEF" : "0123456789abcdef";
        std::string out;
        std::size_t i = 0;
        while (i < n) {
            if (spec.space && i != 0) {
                out.push_back(' ');
            }
            out.push_back(digits[data[i] >> 4]);
            out.push_back(digits[data[i] & 0x0f]);
            i += 1;
        }
        return pad_field(out, spec.left, false, spec.width);
    }
    return std::string("%!") + spec.verb + "(slice="
        + collection_text(Slice<std::uint8_t>(
              std::make_shared<std::vector<std::uint8_t>>(data, data + n), 0, n,
              n))
        + ")";
}

inline std::string format_value(const format_spec& spec,
                                const Slice<std::uint8_t>& v) {
    return format_byte_run(spec, v.buf == nullptr ? nullptr
                                                  : v.buf->data() + v.off,
                           v.len);
}

template <typename T>
inline std::string format_opaque_value(const format_spec& spec,
                                       const T& v) {
    if (spec.verb == 'v') {
        std::ostringstream out;
        write_value(out, v);
        return pad_field(out.str(), spec.left, false, spec.width);
    }
    return std::string("%!") + spec.verb + "(value)";
}

template <typename T>
inline std::string format_value(const format_spec& spec, const Chan<T>& v) {
    return format_opaque_value(spec, v);
}

inline std::string format_value(const format_spec& spec, const GoMutex& v) {
    return format_opaque_value(spec, v);
}

inline std::string format_value(const format_spec& spec, const GoRWMutex& v) {
    return format_opaque_value(spec, v);
}

inline std::string format_value(const format_spec& spec,
                                const GoWaitGroup& v) {
    return format_opaque_value(spec, v);
}

inline std::string format_value(const format_spec& spec, const GoOnce& v) {
    return format_opaque_value(spec, v);
}

template <typename T, std::size_t N>
inline std::string format_value(const format_spec& spec,
                                const std::array<T, N>& v) {
    if (spec.verb == 'v') {
        return pad_field(collection_text(v), spec.left, false, spec.width);
    }
    return std::string("%!") + spec.verb + "(array=" + collection_text(v)
        + ")";
}

template <std::size_t N>
inline std::string format_value(const format_spec& spec,
                                const std::array<std::uint8_t, N>& v) {
    return format_byte_run(spec, v.data(), N);
}

inline std::string format_unsigned_integer(const format_spec& spec,
                                           std::uint64_t v) {
    switch (spec.verb) {
    case 'd':
    case 'v':
        return apply_int_format(spec, unsigned_digits(v, 10, false), "");
    case 'x':
        return apply_int_format(spec, unsigned_digits(v, 16, false),
                                spec.alt ? "0x" : "");
    case 'X':
        return apply_int_format(spec, unsigned_digits(v, 16, true),
                                spec.alt ? "0X" : "");
    case 'o':
        return apply_int_format(spec, unsigned_digits(v, 8, false),
                                spec.alt ? "0" : "");
    case 'b':
        return apply_int_format(spec, unsigned_digits(v, 2, false),
                                spec.alt ? "0b" : "");
    case 'c':
        return pad_field(string_from_rune(static_cast<std::int64_t>(v)),
                         spec.left, false, spec.width);
    case 'q':
        return pad_field(quote_rune(static_cast<std::int64_t>(v)),
                         spec.left, false, spec.width);
    case 'U':
        return format_unicode(spec, v);
    default:
        return std::string("%!") + spec.verb + "(uint64="
            + unsigned_digits(v, 10, false) + ")";
    }
}

template <typename T>
inline typename std::enable_if<std::is_integral<T>::value
                                   && !std::is_same<T, bool>::value,
                               std::string>::type
format_value(const format_spec& spec, T v) {
    if (std::is_signed<T>::value) {
        return format_integer(spec, static_cast<std::int64_t>(v),
                              spec.verb == 'X');
    }
    return format_unsigned_integer(spec, static_cast<std::uint64_t>(v));
}

// the printf engine keeps every argument behind a small type-erased closure so
// that indexed operands (%[2]d) and width/precision taken from arguments
// (%*.*f) work without compiling a different formatter for every ordering.
struct format_arg {
    std::function<std::string(const format_spec&)> format;
    std::function<bool(std::int64_t&)> as_int;
    // fmt.Errorf uses this to recover the operand of %w without making every
    // argument carry an error payload.
    std::function<bool(Error&)> as_error;
};

template <typename T>
inline format_arg make_format_arg(const T& value) {
    format_arg arg;
    arg.format = [&value](const format_spec& spec) {
        return format_value(spec, value);
    };
    if constexpr (std::is_same<typename std::decay<T>::type, Error>::value) {
        arg.as_error = [&value](Error& out) {
            out = value;
            return !value.nil;
        };
    } else if constexpr (is_error_value<typename std::decay<T>::type>::value
                         || is_error_pointer<
                                typename std::decay<T>::type>::value) {
        arg.as_error = [&value](Error& out) {
            out = Error(value);
            return !out.nil;
        };
    } else {
        arg.as_error = [](Error&) { return false; };
    }
    if constexpr (std::is_integral<T>::value
                  && !std::is_same<T, bool>::value) {
        arg.as_int = [&value](std::int64_t& out) {
            if constexpr (std::is_signed<T>::value) {
                out = static_cast<std::int64_t>(value);
                return true;
            } else {
                const std::uint64_t u = static_cast<std::uint64_t>(value);
                if (u > static_cast<std::uint64_t>(
                            std::numeric_limits<std::int64_t>::max())) {
                    return false;
                }
                out = static_cast<std::int64_t>(u);
                return true;
            }
        };
    } else {
        arg.as_int = [](std::int64_t&) { return false; };
    }
    return arg;
}

inline void collect_format_args(std::vector<format_arg>&) {}

template <typename T, typename... Rest>
inline void collect_format_args(std::vector<format_arg>& out,
                                const T& value, const Rest&... rest) {
    out.push_back(make_format_arg(value));
    collect_format_args(out, rest...);
}

// fmt caps widths and precisions at one million. keeping the same cap here
// stops a hostile format string from turning into a multi gigabyte allocation.
inline constexpr std::int64_t format_limit = 1000000;

struct bracket_index {
    std::size_t next = 0;
    std::size_t index = 0;
    bool syntax_ok = false;
};

inline bracket_index parse_bracket_index(const std::string& fmt,
                                         std::size_t at) {
    bracket_index result;
    const std::size_t n = fmt.size();
    std::size_t close = n;
    for (std::size_t i = at + 1; i < n; i += 1) {
        if (fmt[i] == ']') {
            close = i;
            break;
        }
    }
    if (close == n) {
        result.next = at + 1;
        return result;
    }
    std::size_t value = 0;
    bool any = false;
    bool overflow = false;
    for (std::size_t i = at + 1; i < close; i += 1) {
        const char c = fmt[i];
        if (c < '0' || c > '9') {
            result.next = close + 1;
            return result;
        }
        if (value > static_cast<std::size_t>(format_limit)) {
            overflow = true;
        }
        value = value * 10 + static_cast<std::size_t>(c - '0');
        any = true;
    }
    result.next = close + 1;
    if (!any || overflow) {
        return result;
    }
    result.index = value;
    result.syntax_ok = true;
    return result;
}

// returns 0 when there is no bracket, 1 for an in range index and 2 for a
// malformed or out of range index. the caller mirrors fmt's goodArgNum flag.
inline int take_arg_number(const std::string& fmt, std::size_t& at,
                           std::size_t arg_count, std::size_t& arg_num) {
    if (at >= fmt.size() || fmt[at] != '[') {
        return 0;
    }
    const bracket_index b = parse_bracket_index(fmt, at);
    at = b.next;
    if (b.syntax_ok && b.index >= 1 && b.index <= arg_count) {
        arg_num = b.index - 1;
        return 1;
    }
    return 2;
}

inline void parse_digits(const std::string& fmt, std::size_t& at,
                         int& value, bool& present) {
    const std::size_t n = fmt.size();
    std::int64_t parsed = 0;
    bool any = false;
    bool overflow = false;
    while (at < n && fmt[at] >= '0' && fmt[at] <= '9') {
        if (parsed > format_limit) {
            overflow = true;
        }
        parsed = parsed * 10 + (fmt[at] - '0');
        at += 1;
        any = true;
    }
    if (!any || overflow) {
        return;
    }
    value = static_cast<int>(parsed);
    present = true;
}

inline bool take_format_int(const std::vector<format_arg>& args,
                            std::size_t& arg_num, std::int64_t& value) {
    if (arg_num >= args.size()) {
        return false;
    }
    const bool ok = args[arg_num].as_int(value);
    arg_num += 1;
    return ok && value <= format_limit && value >= -format_limit;
}

// formats one format string. this follows the operand ordering of go's fmt:
// flags, an optional [n] index, width, precision, another optional [n] index,
// then the verb. explicit indices are one based.
inline std::string format_apply(const std::string& fmt,
                                const std::vector<format_arg>& args) {
    std::string out;
    std::size_t at = 0;
    std::size_t arg_num = 0;
    const std::size_t n = fmt.size();
    while (at < n) {
        const std::size_t p = fmt.find('%', at);
        if (p == std::string::npos) {
            out.append(fmt, at, std::string::npos);
            break;
        }
        out.append(fmt, at, p - at);
        at = p + 1;
        if (at >= n) {
            out += "%!(NOVERB)";
            break;
        }
        if (fmt[at] == '%') {
            out += '%';
            at += 1;
            continue;
        }

        format_spec spec;
        bool after_index = false;
        bool good_index = true;

        while (at < n) {
            const char c = fmt[at];
            if (c == '-') {
                spec.left = true;
            } else if (c == '0') {
                spec.zero = true;
            } else if (c == '+') {
                spec.plus = true;
            } else if (c == ' ') {
                spec.space = true;
            } else if (c == '#') {
                spec.alt = true;
            } else {
                break;
            }
            at += 1;
        }

        int taken = take_arg_number(fmt, at, args.size(), arg_num);
        if (taken != 0) {
            after_index = true;
            if (taken == 2) {
                good_index = false;
            }
        }

        if (at < n && fmt[at] == '*') {
            at += 1;
            std::int64_t width = 0;
            if (!take_format_int(args, arg_num, width)) {
                out += "%!(BADWIDTH)";
            } else {
                if (width < 0) {
                    spec.left = true;
                    spec.zero = false;
                    width = -width;
                }
                spec.width = static_cast<int>(width);
            }
            after_index = false;
        } else {
            bool width_present = false;
            parse_digits(fmt, at, spec.width, width_present);
            if (after_index && width_present) {
                good_index = false;
            }
        }

        if (at + 1 < n && fmt[at] == '.') {
            at += 1;
            if (after_index) {
                good_index = false;
            }
            taken = take_arg_number(fmt, at, args.size(), arg_num);
            if (taken != 0) {
                after_index = true;
                if (taken == 2) {
                    good_index = false;
                }
            }
            if (at < n && fmt[at] == '*') {
                at += 1;
                std::int64_t precision = 0;
                if (!take_format_int(args, arg_num, precision)) {
                    out += "%!(BADPREC)";
                } else if (precision >= 0) {
                    spec.precision = static_cast<int>(precision);
                }
                after_index = false;
            } else {
                bool precision_present = false;
                parse_digits(fmt, at, spec.precision, precision_present);
                if (!precision_present) {
                    spec.precision = 0;
                }
            }
        }

        if (!after_index) {
            taken = take_arg_number(fmt, at, args.size(), arg_num);
            if (taken != 0) {
                after_index = true;
                if (taken == 2) {
                    good_index = false;
                }
            }
        }

        if (at >= n) {
            out += "%!(NOVERB)";
            break;
        }
        spec.verb = fmt[at];
        at += 1;

        // %w only wraps the error in fmt.Errorf. errors.Is and Unwrap are not
        // modelled, so the verb formats like %v instead of printing a marker.
        if (spec.verb == 'w') {
            spec.verb = 'v';
        }

        if (spec.verb == '%') {
            out += '%';
            continue;
        }
        if (!good_index) {
            out += "%!";
            out += spec.verb;
            out += "(BADINDEX)";
            continue;
        }
        if (arg_num >= args.size()) {
            out += "%!";
            out += spec.verb;
            out += "(MISSING)";
            continue;
        }
        out += args[arg_num].format(spec);
        arg_num += 1;
    }
    return out;
}

template <typename... Args>
inline std::string sprintf(const std::string& fmt, const Args&... args) {
    std::vector<format_arg> collected;
    collect_format_args(collected, args...);
    return format_apply(fmt, collected);
}

template <typename T>
inline std::string sprintf_slice(const std::string& fmt, const Slice<T>& args) {
    std::vector<format_arg> collected;
    collected.reserve(args.len);
    for (std::size_t i = 0; i < args.len; ++i) {
        collected.push_back(make_format_arg(args[static_cast<std::int64_t>(i)]));
    }
    return format_apply(fmt, collected);
}

template <typename... Args>
inline std::int64_t printf(const std::string& fmt, const Args&... args) {
    const std::string text = sprintf(fmt, args...);
    std::cout << text;
    return static_cast<std::int64_t>(text.size());
}

// finds the argument consumed by the first %w so fmt.Errorf can keep the
// wrapped error alongside the formatted text. indexed and star operands are
// handled because they change which argument the verb refers to.
struct errorf_wraps {
    std::vector<std::size_t> indices;
    bool reordered = false;
};

inline errorf_wraps errorf_wrap_indices(const std::string& fmt) {
    errorf_wraps wraps;
    std::size_t arg = 0;
    std::size_t i = 0;
    while (i < fmt.size()) {
        if (fmt[i] != '%') {
            i += 1;
            continue;
        }
        i += 1;
        if (i < fmt.size() && fmt[i] == '%') {
            i += 1;
            continue;
        }
        bool explicit_index = false;
        std::size_t explicit_arg = 0;
        while (i < fmt.size()
               && (fmt[i] == '-' || fmt[i] == '+' || fmt[i] == '#'
                   || fmt[i] == '0' || fmt[i] == ' ')) {
            i += 1;
        }
        if (i < fmt.size() && fmt[i] == '[') {
            std::size_t j = i + 1;
            std::size_t value = 0;
            bool any = false;
            while (j < fmt.size() && fmt[j] >= '0' && fmt[j] <= '9') {
                value = value * 10 + static_cast<std::size_t>(fmt[j] - '0');
                j += 1;
                any = true;
            }
            if (any && j < fmt.size() && fmt[j] == ']') {
                explicit_index = true;
                wraps.reordered = true;
                explicit_arg = value > 0 ? value - 1 : 0;
                i = j + 1;
            }
        }
        if (i < fmt.size() && fmt[i] == '*') {
            i += 1;
            arg += 1;
        } else {
            while (i < fmt.size() && fmt[i] >= '0' && fmt[i] <= '9') {
                i += 1;
            }
        }
        if (i < fmt.size() && fmt[i] == '.') {
            i += 1;
            if (i < fmt.size() && fmt[i] == '*') {
                i += 1;
                arg += 1;
            } else {
                while (i < fmt.size() && fmt[i] >= '0' && fmt[i] <= '9') {
                    i += 1;
                }
            }
        }
        if (i >= fmt.size()) {
            break;
        }
        const char verb = fmt[i];
        i += 1;
        if (verb == 'w') {
            wraps.indices.push_back(explicit_index ? explicit_arg : arg);
        }
        if (explicit_index) {
            arg = explicit_arg + 1;
        } else {
            arg += 1;
        }
    }
    return wraps;
}

// fmt.Errorf builds an error whose message is the formatted text. every %w
// records its operand: one becomes the single cause of a wrapError, several
// become the Unwrap() []error list of a wrapErrors. repeated operands are
// deduplicated, as in go.
template <typename... Args>
inline Error errorf(const std::string& fmt, const Args&... args) {
    std::vector<format_arg> collected;
    collect_format_args(collected, args...);
    errorf_wraps wraps = errorf_wrap_indices(fmt);
    if (wraps.reordered) {
        std::sort(wraps.indices.begin(), wraps.indices.end());
    }
    std::vector<Error> causes;
    std::size_t previous = static_cast<std::size_t>(-1);
    std::size_t i = 0;
    while (i < wraps.indices.size()) {
        const std::size_t index = wraps.indices[i];
        if (index != previous && index < collected.size()) {
            Error cause;
            if (collected[index].as_error(cause) && !cause.nil) {
                causes.push_back(cause);
            }
        }
        previous = index;
        i += 1;
    }
    const std::string text = format_apply(fmt, collected);
    if (causes.size() == 1) {
        return new_wrapped_error(text, causes[0]);
    }
    if (causes.size() > 1) {
        return new_multi_error(text, causes);
    }
    return new_error(text);
}

// panic accepts any scalar that the printing layer understands. the string
// overload above is an exact match, so this only handles the other cases.
template <typename T>
[[noreturn]] inline void panic(const T& value) {
    panic(sprint(value));
}

// math wrappers keep generated code free of overload resolution surprises.
// Go's Min, Max, and Dim have NaN and signed-zero rules that std::fmin and
// std::fmax do not share, so they are spelled out explicitly.
inline double math_abs(double v) { return std::fabs(v); }
inline double math_floor(double v) { return std::floor(v); }
inline double math_ceil(double v) { return std::ceil(v); }
inline double math_trunc(double v) { return std::trunc(v); }
inline double math_sqrt(double v) { return std::sqrt(v); }
inline double math_log(double v) { return std::log(v); }
inline double math_exp(double v) { return std::exp(v); }
inline double math_sin(double v) { return std::sin(v); }
inline double math_cos(double v) { return std::cos(v); }
inline double math_tan(double v) { return std::tan(v); }
inline double math_asin(double v) { return std::asin(v); }
inline double math_acos(double v) { return std::acos(v); }
inline double math_atan(double v) { return std::atan(v); }
inline double math_atan2(double a, double b) { return std::atan2(a, b); }
inline double math_sinh(double v) { return std::sinh(v); }
inline double math_cosh(double v) { return std::cosh(v); }
inline double math_tanh(double v) { return std::tanh(v); }
inline double math_asinh(double v) { return std::asinh(v); }
inline double math_acosh(double v) { return std::acosh(v); }
inline double math_atanh(double v) { return std::atanh(v); }
inline double math_pow(double a, double b) { return std::pow(a, b); }
inline double math_mod(double a, double b) { return std::fmod(a, b); }
inline double math_hypot(double a, double b) { return std::hypot(a, b); }
inline double math_round(double v) { return std::round(v); }
inline double math_round_to_even(double v) { return std::nearbyint(v); }
inline double math_log10(double v) { return std::log10(v); }
inline double math_log2(double v) { return std::log2(v); }
inline double math_log1p(double v) { return std::log1p(v); }
inline double math_exp2(double v) { return std::exp2(v); }
inline double math_expm1(double v) { return std::expm1(v); }
inline double math_cbrt(double v) { return std::cbrt(v); }
inline bool math_signbit(double v) { return std::signbit(v); }
inline double math_copysign(double a, double b) { return std::copysign(a, b); }
inline double math_remainder(double a, double b) {
    return std::remainder(a, b);
}
inline double math_inf(int sign) {
    return sign >= 0 ? std::numeric_limits<double>::infinity()
                     : -std::numeric_limits<double>::infinity();
}
inline double math_nan() {
    return std::numeric_limits<double>::quiet_NaN();
}
inline bool math_is_nan(double v) { return std::isnan(v); }
inline bool math_is_inf(double v, int sign) {
    if (!std::isinf(v)) {
        return false;
    }
    if (sign > 0) {
        return v > 0;
    }
    if (sign < 0) {
        return v < 0;
    }
    return true;
}
inline double math_max(double a, double b) {
    if (std::isinf(a) || std::isinf(b)) {
        if (std::isinf(a) && a > 0) {
            return a;
        }
        if (std::isinf(b) && b > 0) {
            return b;
        }
    }
    if (std::isnan(a) || std::isnan(b)) {
        return math_nan();
    }
    if (a == 0 && a == b) {
        return std::signbit(a) ? b : a;
    }
    return a < b ? b : a;
}
inline double math_min(double a, double b) {
    if (std::isinf(a) || std::isinf(b)) {
        if (std::isinf(a) && a < 0) {
            return a;
        }
        if (std::isinf(b) && b < 0) {
            return b;
        }
    }
    if (std::isnan(a) || std::isnan(b)) {
        return math_nan();
    }
    if (a == 0 && a == b) {
        return std::signbit(a) ? a : b;
    }
    return a < b ? a : b;
}
inline double math_dim(double a, double b) {
    if (a < b) {
        return 0.0;
    }
    if (std::isnan(a) || std::isnan(b)) {
        return math_nan();
    }
    return a - b;
}
inline std::tuple<double, double> math_modf(double v) {
    if (std::isinf(v)) {
        return std::make_tuple(v, math_nan());
    }
    if (std::isnan(v)) {
        return std::make_tuple(math_nan(), math_nan());
    }
    double ip = 0.0;
    const double fp = std::modf(v, &ip);
    return std::make_tuple(ip, fp);
}
inline std::tuple<double, std::int64_t> math_frexp(double v) {
    if (!std::isfinite(v)) {
        return std::make_tuple(v, std::int64_t(0));
    }
    int e = 0;
    const double frac = std::frexp(v, &e);
    return std::make_tuple(frac, static_cast<std::int64_t>(e));
}
inline double math_ldexp(double frac, std::int64_t exp) {
    // std::ldexp takes an int; clamp so a huge exponent still saturates the
    // way go reports it instead of truncating to a bogus 32 bit value.
    if (exp > 100000) {
        exp = 100000;
    }
    if (exp < -100000) {
        exp = -100000;
    }
    return std::ldexp(frac, static_cast<int>(exp));
}
inline double math_pow10(std::int64_t n) {
    if (n > 308) {
        return std::numeric_limits<double>::infinity();
    }
    if (n < -323) {
        return 0.0;
    }
    // glibc's strtod is correctly rounded, so this matches go's exact table
    // for the whole documented range.
    char buf[16];
    std::snprintf(buf, sizeof(buf), "1e%lld", static_cast<long long>(n));
    return std::strtod(buf, nullptr);
}
inline double math_gamma(double v) { return std::tgamma(v); }
inline double math_erf(double v) { return std::erf(v); }
inline double math_erfc(double v) { return std::erfc(v); }
inline double math_j0(double v) { return std::cyl_bessel_j(0.0, v); }
inline double math_j1(double v) { return std::cyl_bessel_j(1.0, v); }
inline double math_y0(double v) { return std::cyl_neumann(0.0, v); }
inline double math_y1(double v) { return std::cyl_neumann(1.0, v); }
inline std::uint32_t math_float32bits(double v) {
    const float f = static_cast<float>(v);
    std::uint32_t bits = 0;
    std::memcpy(&bits, &f, sizeof(bits));
    return bits;
}
inline double math_float32frombits(std::uint32_t bits) {
    float f = 0.0f;
    std::memcpy(&f, &bits, sizeof(f));
    return static_cast<double>(f);
}
inline std::uint64_t math_float64bits(double v) {
    std::uint64_t bits = 0;
    std::memcpy(&bits, &v, sizeof(bits));
    return bits;
}
inline double math_float64frombits(std::uint64_t bits) {
    double v = 0.0;
    std::memcpy(&v, &bits, sizeof(v));
    return v;
}

// the min and max builtins take homogeneous arguments in the checked subset,
// so one template covers every numeric and string case. they compare with <
// and > rather than std::min so the emitted call reads like the source.
template <typename T>
inline T go_min(const T& a, const T& b) {
    return b < a ? b : a;
}

template <typename T>
inline T go_max(const T& a, const T& b) {
    return a < b ? b : a;
}

constexpr double math_pi = 3.14159265358979323846264338327950288419716939937510582097494459;
constexpr double math_e = 2.71828182845904523536028747135266249775724709369995957496696763;
constexpr double math_phi = 1.61803398874989484820458683436563811772030917980576286213544862;
constexpr double math_sqrt2 = 1.41421356237309504880168872420969807856967187537694807317667974;
constexpr double math_sqrt_e = 1.64872127070012814684865078781416357165377610071014801157507931;
constexpr double math_sqrt_pi = 1.77245385090551602729816748334114518279754945612238712821380779;
constexpr double math_sqrt_phi = 1.27201964951406896425242246173749149171560804184009624861664038;
constexpr double math_ln2 = 0.693147180559945309417232121458176568075500134360255254120680009;
// go evaluates 1/Ln2 and 1/Ln10 with arbitrary precision constant
// arithmetic, so the literals below are the correctly rounded results rather
// than a runtime double division of the rounded Ln values.
constexpr double math_log2_e = 1.4426950408889634073599246810018921374266459541529859341354494069;
constexpr double math_ln10 = 2.30258509299404568401799145468436420760110148862877297603332790;
constexpr double math_log10_e = 0.4342944819032518276511289189166050822943970058036665661144537831;
constexpr double math_max_float32 = 3.40282346638528859811704183484516925440e+38;
constexpr double math_smallest_nonzero_float32 = 1.401298464324817070923729583289916131280e-45;
constexpr double math_max_float64 = 1.79769313486231570814527423731704356798070e+308;
constexpr double math_smallest_nonzero_float64 = 4.9406564584124654417656879286822137236505980e-324;

} // namespace gocpp

// the standard library bridge needs the slice and printing layers above, so
// it is included after them and opens the same namespace itself.
#include "gocpp_std.hpp"
