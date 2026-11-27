#ifndef GOCPP_STD_ERRORS_ERRORS_HPP
#define GOCPP_STD_ERRORS_ERRORS_HPP

namespace gocpp {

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

// errors.ErrUnsupported is a sentinel used by optional operations.
inline Error errors_err_unsupported() {
    Error e;
    e.nil = false;
    e.msg = "unsupported operation";
    e.ident = -33;
    return e;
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

} // namespace gocpp

#endif // GOCPP_STD_ERRORS_ERRORS_HPP
