#ifndef GOCPP_STD_SYNC_ATOMIC_ATOMIC_HPP
#define GOCPP_STD_SYNC_ATOMIC_ATOMIC_HPP

// sync/atomic support for c++ emitted by the go to c++ compiler.
//
// the typed atomics (atomic.Int32 and friends) are plain copyable records so
// they can live inside ordinary structs, exactly as in go. the operations use
// the gcc __atomic_* builtins with sequential consistency, which is what go's
// sync/atomic promises. every helper has a reference and a pointer overload so
// a value receiver and a *atomic.Int32 receiver both reach the same code.
//
// this header is included after gocpp_std.hpp, so Any, Error and panic are
// already available.


#include <cstdint>
#include <memory>
#include <mutex>

namespace gocpp {

[[noreturn]] inline void atomic_nil_panic() {
    panic(std::string("runtime error: invalid memory address or nil pointer "
                      "dereference"));
}

inline void atomic_check(const void* p) {
    if (p == nullptr) {
        atomic_nil_panic();
    }
}

struct AtomicInt32 {
    std::int32_t v = 0;
};

struct AtomicInt64 {
    std::int64_t v = 0;
};

struct AtomicUint32 {
    std::uint32_t v = 0;
};

struct AtomicUint64 {
    std::uint64_t v = 0;
};

struct AtomicUintptr {
    std::uintptr_t v = 0;
};

// go stores a bool in a 32 bit word so the atomic operation is well defined on
// every architecture. the visible type is still bool.
struct AtomicBool {
    std::uint32_t v = 0;
};

inline std::int32_t atomic_int32_add(AtomicInt32& a, std::int32_t d) {
    return __atomic_add_fetch(&a.v, d, __ATOMIC_SEQ_CST);
}

inline std::int32_t atomic_int32_add(AtomicInt32* a, std::int32_t d) {
    atomic_check(a);
    return atomic_int32_add(*a, d);
}

inline std::int32_t atomic_int32_load(const AtomicInt32& a) {
    return __atomic_load_n(&a.v, __ATOMIC_SEQ_CST);
}

inline std::int32_t atomic_int32_load(const AtomicInt32* a) {
    atomic_check(a);
    return atomic_int32_load(*a);
}

inline void atomic_int32_store(AtomicInt32& a, std::int32_t x) {
    __atomic_store_n(&a.v, x, __ATOMIC_SEQ_CST);
}

inline void atomic_int32_store(AtomicInt32* a, std::int32_t x) {
    atomic_check(a);
    atomic_int32_store(*a, x);
}

inline std::int32_t atomic_int32_swap(AtomicInt32& a, std::int32_t x) {
    return __atomic_exchange_n(&a.v, x, __ATOMIC_SEQ_CST);
}

inline std::int32_t atomic_int32_swap(AtomicInt32* a, std::int32_t x) {
    atomic_check(a);
    return atomic_int32_swap(*a, x);
}

inline bool atomic_int32_compare_and_swap(AtomicInt32& a, std::int32_t oldv,
                                          std::int32_t newv) {
    std::int32_t expected = oldv;
    return __atomic_compare_exchange_n(&a.v, &expected, newv, false,
                                       __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST);
}

inline bool atomic_int32_compare_and_swap(AtomicInt32* a, std::int32_t oldv,
                                          std::int32_t newv) {
    atomic_check(a);
    return atomic_int32_compare_and_swap(*a, oldv, newv);
}

inline std::int64_t atomic_int64_add(AtomicInt64& a, std::int64_t d) {
    return __atomic_add_fetch(&a.v, d, __ATOMIC_SEQ_CST);
}

inline std::int64_t atomic_int64_add(AtomicInt64* a, std::int64_t d) {
    atomic_check(a);
    return atomic_int64_add(*a, d);
}

inline std::int64_t atomic_int64_load(const AtomicInt64& a) {
    return __atomic_load_n(&a.v, __ATOMIC_SEQ_CST);
}

inline std::int64_t atomic_int64_load(const AtomicInt64* a) {
    atomic_check(a);
    return atomic_int64_load(*a);
}

inline void atomic_int64_store(AtomicInt64& a, std::int64_t x) {
    __atomic_store_n(&a.v, x, __ATOMIC_SEQ_CST);
}

inline void atomic_int64_store(AtomicInt64* a, std::int64_t x) {
    atomic_check(a);
    atomic_int64_store(*a, x);
}

inline std::int64_t atomic_int64_swap(AtomicInt64& a, std::int64_t x) {
    return __atomic_exchange_n(&a.v, x, __ATOMIC_SEQ_CST);
}

inline std::int64_t atomic_int64_swap(AtomicInt64* a, std::int64_t x) {
    atomic_check(a);
    return atomic_int64_swap(*a, x);
}

inline bool atomic_int64_compare_and_swap(AtomicInt64& a, std::int64_t oldv,
                                          std::int64_t newv) {
    std::int64_t expected = oldv;
    return __atomic_compare_exchange_n(&a.v, &expected, newv, false,
                                       __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST);
}

inline bool atomic_int64_compare_and_swap(AtomicInt64* a, std::int64_t oldv,
                                          std::int64_t newv) {
    atomic_check(a);
    return atomic_int64_compare_and_swap(*a, oldv, newv);
}

inline std::uint32_t atomic_uint32_add(AtomicUint32& a, std::uint32_t d) {
    return __atomic_add_fetch(&a.v, d, __ATOMIC_SEQ_CST);
}

inline std::uint32_t atomic_uint32_add(AtomicUint32* a, std::uint32_t d) {
    atomic_check(a);
    return atomic_uint32_add(*a, d);
}

inline std::uint32_t atomic_uint32_load(const AtomicUint32& a) {
    return __atomic_load_n(&a.v, __ATOMIC_SEQ_CST);
}

inline std::uint32_t atomic_uint32_load(const AtomicUint32* a) {
    atomic_check(a);
    return atomic_uint32_load(*a);
}

inline void atomic_uint32_store(AtomicUint32& a, std::uint32_t x) {
    __atomic_store_n(&a.v, x, __ATOMIC_SEQ_CST);
}

inline void atomic_uint32_store(AtomicUint32* a, std::uint32_t x) {
    atomic_check(a);
    atomic_uint32_store(*a, x);
}

inline std::uint32_t atomic_uint32_swap(AtomicUint32& a, std::uint32_t x) {
    return __atomic_exchange_n(&a.v, x, __ATOMIC_SEQ_CST);
}

inline std::uint32_t atomic_uint32_swap(AtomicUint32* a, std::uint32_t x) {
    atomic_check(a);
    return atomic_uint32_swap(*a, x);
}

inline bool atomic_uint32_compare_and_swap(AtomicUint32& a,
                                           std::uint32_t oldv,
                                           std::uint32_t newv) {
    std::uint32_t expected = oldv;
    return __atomic_compare_exchange_n(&a.v, &expected, newv, false,
                                       __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST);
}

inline bool atomic_uint32_compare_and_swap(AtomicUint32* a,
                                           std::uint32_t oldv,
                                           std::uint32_t newv) {
    atomic_check(a);
    return atomic_uint32_compare_and_swap(*a, oldv, newv);
}

inline std::uint64_t atomic_uint64_add(AtomicUint64& a, std::uint64_t d) {
    return __atomic_add_fetch(&a.v, d, __ATOMIC_SEQ_CST);
}

inline std::uint64_t atomic_uint64_add(AtomicUint64* a, std::uint64_t d) {
    atomic_check(a);
    return atomic_uint64_add(*a, d);
}

inline std::uint64_t atomic_uint64_load(const AtomicUint64& a) {
    return __atomic_load_n(&a.v, __ATOMIC_SEQ_CST);
}

inline std::uint64_t atomic_uint64_load(const AtomicUint64* a) {
    atomic_check(a);
    return atomic_uint64_load(*a);
}

inline void atomic_uint64_store(AtomicUint64& a, std::uint64_t x) {
    __atomic_store_n(&a.v, x, __ATOMIC_SEQ_CST);
}

inline void atomic_uint64_store(AtomicUint64* a, std::uint64_t x) {
    atomic_check(a);
    atomic_uint64_store(*a, x);
}

inline std::uint64_t atomic_uint64_swap(AtomicUint64& a, std::uint64_t x) {
    return __atomic_exchange_n(&a.v, x, __ATOMIC_SEQ_CST);
}

inline std::uint64_t atomic_uint64_swap(AtomicUint64* a, std::uint64_t x) {
    atomic_check(a);
    return atomic_uint64_swap(*a, x);
}

inline bool atomic_uint64_compare_and_swap(AtomicUint64& a,
                                           std::uint64_t oldv,
                                           std::uint64_t newv) {
    std::uint64_t expected = oldv;
    return __atomic_compare_exchange_n(&a.v, &expected, newv, false,
                                       __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST);
}

inline bool atomic_uint64_compare_and_swap(AtomicUint64* a,
                                           std::uint64_t oldv,
                                           std::uint64_t newv) {
    atomic_check(a);
    return atomic_uint64_compare_and_swap(*a, oldv, newv);
}

inline std::uintptr_t atomic_uintptr_add(AtomicUintptr& a,
                                         std::uintptr_t d) {
    return __atomic_add_fetch(&a.v, d, __ATOMIC_SEQ_CST);
}

inline std::uintptr_t atomic_uintptr_add(AtomicUintptr* a,
                                         std::uintptr_t d) {
    atomic_check(a);
    return atomic_uintptr_add(*a, d);
}

inline std::uintptr_t atomic_uintptr_load(const AtomicUintptr& a) {
    return __atomic_load_n(&a.v, __ATOMIC_SEQ_CST);
}

inline std::uintptr_t atomic_uintptr_load(const AtomicUintptr* a) {
    atomic_check(a);
    return atomic_uintptr_load(*a);
}

inline void atomic_uintptr_store(AtomicUintptr& a, std::uintptr_t x) {
    __atomic_store_n(&a.v, x, __ATOMIC_SEQ_CST);
}

inline void atomic_uintptr_store(AtomicUintptr* a, std::uintptr_t x) {
    atomic_check(a);
    atomic_uintptr_store(*a, x);
}

inline std::uintptr_t atomic_uintptr_swap(AtomicUintptr& a,
                                          std::uintptr_t x) {
    return __atomic_exchange_n(&a.v, x, __ATOMIC_SEQ_CST);
}

inline std::uintptr_t atomic_uintptr_swap(AtomicUintptr* a,
                                          std::uintptr_t x) {
    atomic_check(a);
    return atomic_uintptr_swap(*a, x);
}

inline bool atomic_uintptr_compare_and_swap(AtomicUintptr& a,
                                            std::uintptr_t oldv,
                                            std::uintptr_t newv) {
    std::uintptr_t expected = oldv;
    return __atomic_compare_exchange_n(&a.v, &expected, newv, false,
                                       __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST);
}

inline bool atomic_uintptr_compare_and_swap(AtomicUintptr* a,
                                            std::uintptr_t oldv,
                                            std::uintptr_t newv) {
    atomic_check(a);
    return atomic_uintptr_compare_and_swap(*a, oldv, newv);
}

inline bool atomic_bool_load(const AtomicBool& a) {
    return __atomic_load_n(&a.v, __ATOMIC_SEQ_CST) != 0;
}

inline bool atomic_bool_load(const AtomicBool* a) {
    atomic_check(a);
    return atomic_bool_load(*a);
}

inline void atomic_bool_store(AtomicBool& a, bool x) {
    __atomic_store_n(&a.v, x ? std::uint32_t(1) : std::uint32_t(0),
                     __ATOMIC_SEQ_CST);
}

inline void atomic_bool_store(AtomicBool* a, bool x) {
    atomic_check(a);
    atomic_bool_store(*a, x);
}

inline bool atomic_bool_swap(AtomicBool& a, bool x) {
    return __atomic_exchange_n(&a.v, x ? std::uint32_t(1) : std::uint32_t(0),
                               __ATOMIC_SEQ_CST) != 0;
}

inline bool atomic_bool_swap(AtomicBool* a, bool x) {
    atomic_check(a);
    return atomic_bool_swap(*a, x);
}

inline bool atomic_bool_compare_and_swap(AtomicBool& a, bool oldv,
                                         bool newv) {
    std::uint32_t expected = oldv ? 1u : 0u;
    return __atomic_compare_exchange_n(&a.v, &expected,
                                       newv ? 1u : 0u, false,
                                       __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST);
}

inline bool atomic_bool_compare_and_swap(AtomicBool* a, bool oldv, bool newv) {
    atomic_check(a);
    return atomic_bool_compare_and_swap(*a, oldv, newv);
}

// atomic.Value stores one dynamically typed value. go forbids changing the
// concrete type after the first store, and forbids storing nil. the mutex is
// shared so the record stays copyable, matching the plain value spelling the
// emitter uses.
struct AtomicValue {
    std::shared_ptr<std::mutex> mu = std::make_shared<std::mutex>();
    Any value;
    const void* tag = nullptr;
    bool has = false;
};

inline void atomic_value_store(AtomicValue& v, const Any& x) {
    if (x.is_nil()) {
        panic(std::string("sync/atomic: store of nil value into Value"));
    }
    std::lock_guard<std::mutex> lock(*v.mu);
    if (!v.has) {
        v.value = x;
        v.tag = x.tag;
        v.has = true;
        return;
    }
    if (v.tag != x.tag) {
        panic(std::string("sync/atomic: store of inconsistently typed value "
                          "into Value"));
    }
    v.value = x;
}

inline void atomic_value_store(AtomicValue* v, const Any& x) {
    atomic_check(v);
    atomic_value_store(*v, x);
}

inline Any atomic_value_load(const AtomicValue& v) {
    std::lock_guard<std::mutex> lock(*v.mu);
    if (!v.has) {
        return Any();
    }
    return v.value;
}

inline Any atomic_value_load(const AtomicValue* v) {
    atomic_check(v);
    return atomic_value_load(*v);
}

inline Any atomic_value_swap(AtomicValue& v, const Any& x) {
    if (x.is_nil()) {
        panic(std::string("sync/atomic: swap of nil value into Value"));
    }
    std::lock_guard<std::mutex> lock(*v.mu);
    if (!v.has) {
        v.value = x;
        v.tag = x.tag;
        v.has = true;
        return Any();
    }
    if (v.tag != x.tag) {
        panic(std::string("sync/atomic: swap of inconsistently typed value "
                          "into Value"));
    }
    Any old = v.value;
    v.value = x;
    return old;
}

inline Any atomic_value_swap(AtomicValue* v, const Any& x) {
    atomic_check(v);
    return atomic_value_swap(*v, x);
}

inline bool atomic_value_compare_and_swap(AtomicValue& v, const Any& oldv,
                                          const Any& newv) {
    if (newv.is_nil()) {
        panic(std::string("sync/atomic: compare and swap of nil value into "
                          "Value"));
    }
    if (!oldv.is_nil() && oldv.tag != newv.tag) {
        panic(std::string("sync/atomic: compare and swap of inconsistently "
                          "typed values"));
    }
    std::lock_guard<std::mutex> lock(*v.mu);
    if (!v.has) {
        if (!oldv.is_nil()) {
            return false;
        }
        v.value = newv;
        v.tag = newv.tag;
        v.has = true;
        return true;
    }
    if (v.tag != newv.tag) {
        panic(std::string("sync/atomic: compare and swap of inconsistently "
                          "typed value into Value"));
    }
    if (!any_equal(v.value, oldv)) {
        return false;
    }
    v.value = newv;
    return true;
}

inline bool atomic_value_compare_and_swap(AtomicValue* v, const Any& oldv,
                                          const Any& newv) {
    atomic_check(v);
    return atomic_value_compare_and_swap(*v, oldv, newv);
}

// the package level functions operate on a pointer to a plain scalar. they are
// the pre-1.19 spelling and stay useful for struct fields.
inline std::int32_t atomic_add_int32(std::int32_t* p, std::int32_t d) {
    atomic_check(p);
    return __atomic_add_fetch(p, d, __ATOMIC_SEQ_CST);
}

inline std::int64_t atomic_add_int64(std::int64_t* p, std::int64_t d) {
    atomic_check(p);
    return __atomic_add_fetch(p, d, __ATOMIC_SEQ_CST);
}

inline std::uint32_t atomic_add_uint32(std::uint32_t* p, std::uint32_t d) {
    atomic_check(p);
    return __atomic_add_fetch(p, d, __ATOMIC_SEQ_CST);
}

inline std::uint64_t atomic_add_uint64(std::uint64_t* p, std::uint64_t d) {
    atomic_check(p);
    return __atomic_add_fetch(p, d, __ATOMIC_SEQ_CST);
}

inline std::uintptr_t atomic_add_uintptr(std::uintptr_t* p,
                                         std::uintptr_t d) {
    atomic_check(p);
    return __atomic_add_fetch(p, d, __ATOMIC_SEQ_CST);
}

inline std::int32_t atomic_load_int32(const std::int32_t* p) {
    atomic_check(p);
    return __atomic_load_n(p, __ATOMIC_SEQ_CST);
}

inline std::int64_t atomic_load_int64(const std::int64_t* p) {
    atomic_check(p);
    return __atomic_load_n(p, __ATOMIC_SEQ_CST);
}

inline std::uint32_t atomic_load_uint32(const std::uint32_t* p) {
    atomic_check(p);
    return __atomic_load_n(p, __ATOMIC_SEQ_CST);
}

inline std::uint64_t atomic_load_uint64(const std::uint64_t* p) {
    atomic_check(p);
    return __atomic_load_n(p, __ATOMIC_SEQ_CST);
}

inline std::uintptr_t atomic_load_uintptr(const std::uintptr_t* p) {
    atomic_check(p);
    return __atomic_load_n(p, __ATOMIC_SEQ_CST);
}

inline void atomic_store_int32(std::int32_t* p, std::int32_t x) {
    atomic_check(p);
    __atomic_store_n(p, x, __ATOMIC_SEQ_CST);
}

inline void atomic_store_int64(std::int64_t* p, std::int64_t x) {
    atomic_check(p);
    __atomic_store_n(p, x, __ATOMIC_SEQ_CST);
}

inline void atomic_store_uint32(std::uint32_t* p, std::uint32_t x) {
    atomic_check(p);
    __atomic_store_n(p, x, __ATOMIC_SEQ_CST);
}

inline void atomic_store_uint64(std::uint64_t* p, std::uint64_t x) {
    atomic_check(p);
    __atomic_store_n(p, x, __ATOMIC_SEQ_CST);
}

inline void atomic_store_uintptr(std::uintptr_t* p, std::uintptr_t x) {
    atomic_check(p);
    __atomic_store_n(p, x, __ATOMIC_SEQ_CST);
}

inline std::int32_t atomic_swap_int32(std::int32_t* p, std::int32_t x) {
    atomic_check(p);
    return __atomic_exchange_n(p, x, __ATOMIC_SEQ_CST);
}

inline std::int64_t atomic_swap_int64(std::int64_t* p, std::int64_t x) {
    atomic_check(p);
    return __atomic_exchange_n(p, x, __ATOMIC_SEQ_CST);
}

inline std::uint32_t atomic_swap_uint32(std::uint32_t* p, std::uint32_t x) {
    atomic_check(p);
    return __atomic_exchange_n(p, x, __ATOMIC_SEQ_CST);
}

inline std::uint64_t atomic_swap_uint64(std::uint64_t* p, std::uint64_t x) {
    atomic_check(p);
    return __atomic_exchange_n(p, x, __ATOMIC_SEQ_CST);
}

inline std::uintptr_t atomic_swap_uintptr(std::uintptr_t* p,
                                          std::uintptr_t x) {
    atomic_check(p);
    return __atomic_exchange_n(p, x, __ATOMIC_SEQ_CST);
}

inline bool atomic_compare_and_swap_int32(std::int32_t* p, std::int32_t oldv,
                                          std::int32_t newv) {
    atomic_check(p);
    return __atomic_compare_exchange_n(p, &oldv, newv, false,
                                       __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST);
}

inline bool atomic_compare_and_swap_int64(std::int64_t* p, std::int64_t oldv,
                                          std::int64_t newv) {
    atomic_check(p);
    return __atomic_compare_exchange_n(p, &oldv, newv, false,
                                       __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST);
}

inline bool atomic_compare_and_swap_uint32(std::uint32_t* p,
                                           std::uint32_t oldv,
                                           std::uint32_t newv) {
    atomic_check(p);
    return __atomic_compare_exchange_n(p, &oldv, newv, false,
                                       __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST);
}

inline bool atomic_compare_and_swap_uint64(std::uint64_t* p,
                                           std::uint64_t oldv,
                                           std::uint64_t newv) {
    atomic_check(p);
    return __atomic_compare_exchange_n(p, &oldv, newv, false,
                                       __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST);
}

inline bool atomic_compare_and_swap_uintptr(std::uintptr_t* p,
                                            std::uintptr_t oldv,
                                            std::uintptr_t newv) {
    atomic_check(p);
    return __atomic_compare_exchange_n(p, &oldv, newv, false,
                                       __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST);
}

// the records print as a one field struct. go shows its internal noCopy and
// alignment fields too, which are an implementation detail we do not model.
inline void write_value(std::ostream& out, const AtomicInt32& a) {
    out << "{" << atomic_int32_load(a) << "}";
}

inline void write_value(std::ostream& out, const AtomicInt64& a) {
    out << "{" << atomic_int64_load(a) << "}";
}

inline void write_value(std::ostream& out, const AtomicUint32& a) {
    out << "{" << atomic_uint32_load(a) << "}";
}

inline void write_value(std::ostream& out, const AtomicUint64& a) {
    out << "{" << atomic_uint64_load(a) << "}";
}

inline void write_value(std::ostream& out, const AtomicUintptr& a) {
    out << "{" << atomic_uintptr_load(a) << "}";
}

inline void write_value(std::ostream& out, const AtomicBool& a) {
    out << "{" << (atomic_bool_load(a) ? 1 : 0) << "}";
}

inline void write_value(std::ostream& out, const AtomicValue& v) {
    out << "{";
    write_value(out, atomic_value_load(v));
    out << "}";
}

} // namespace gocpp

#endif // GOCPP_STD_SYNC_ATOMIC_ATOMIC_HPP
