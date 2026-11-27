#ifndef GOCPP_STD_UNICODE_UNICODE_HPP
#define GOCPP_STD_UNICODE_UNICODE_HPP

// unicode package helpers for c++ emitted by the go to c++ compiler.

#include <cstdint>

namespace gocpp {

// unicode package. the classification follows go for ascii and the latin-1
// letters, which covers the text a command line tool usually validates. a
// rune outside those ranges is not classified as a letter or digit.
inline bool unicode_is_letter(std::int32_t r) {
    if ((r >= 'a' && r <= 'z') || (r >= 'A' && r <= 'Z')) {
        return true;
    }
    return (r >= 0x00c0 && r <= 0x00d6) || (r >= 0x00d8 && r <= 0x00f6)
        || (r >= 0x00f8 && r <= 0x00ff);
}

inline bool unicode_is_digit(std::int32_t r) {
    return r >= '0' && r <= '9';
}

inline bool unicode_is_space(std::int32_t r) {
    return r == ' ' || r == '\t' || r == '\n' || r == '\r' || r == '\v'
        || r == '\f' || r == 0x0085 || r == 0x00a0;
}

inline bool unicode_is_upper(std::int32_t r) {
    return (r >= 'A' && r <= 'Z') || (r >= 0x00c0 && r <= 0x00d6)
        || (r >= 0x00d8 && r <= 0x00de);
}

inline bool unicode_is_lower(std::int32_t r) {
    return (r >= 'a' && r <= 'z') || (r >= 0x00df && r <= 0x00f6)
        || (r >= 0x00f8 && r <= 0x00ff);
}

inline bool unicode_is_punct(std::int32_t r) {
    return (r >= '!' && r <= '/') || (r >= ':' && r <= '@')
        || (r >= '[' && r <= '`') || (r >= '{' && r <= '~');
}

inline bool unicode_is_control(std::int32_t r) {
    return (r >= 0 && r < 0x20) || r == 0x7f;
}

inline bool unicode_is_print(std::int32_t r) {
    return r >= 0x20 && r != 0x7f;
}

inline std::int32_t unicode_to_upper(std::int32_t r) {
    if (r >= 'a' && r <= 'z') {
        return r - 32;
    }
    if (r >= 0x00e0 && r <= 0x00fe && r != 0x00f7) {
        return r - 32;
    }
    return r;
}

inline std::int32_t unicode_to_lower(std::int32_t r) {
    if (r >= 'A' && r <= 'Z') {
        return r + 32;
    }
    if (r >= 0x00c0 && r <= 0x00de && r != 0x00d7) {
        return r + 32;
    }
    return r;
}

inline std::int32_t unicode_to_title(std::int32_t r) {
    return unicode_to_upper(r);
}

} // namespace gocpp

#endif // GOCPP_STD_UNICODE_UNICODE_HPP
