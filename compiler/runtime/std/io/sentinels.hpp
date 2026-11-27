#ifndef GOCPP_STD_IO_SENTINELS_HPP
#define GOCPP_STD_IO_SENTINELS_HPP

namespace gocpp {

// io package sentinels. EOF is compared by identity, so it gets a fixed
// negative identity that errors.New can never hand out.
inline Error io_eof() {
    Error e;
    e.nil = false;
    e.msg = "EOF";
    e.ident = -1;
    return e;
}

inline Error io_err_unexpected_eof() {
    Error e;
    e.nil = false;
    e.msg = "unexpected EOF";
    e.ident = -12;
    return e;
}

inline Error io_err_short_buffer() {
    Error e;
    e.nil = false;
    e.msg = "short buffer";
    e.ident = -13;
    return e;
}

} // namespace gocpp

#endif // GOCPP_STD_IO_SENTINELS_HPP
