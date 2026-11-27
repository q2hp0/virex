#ifndef GOCPP_STD_ENCODING_BINARY_BINARY_RW_HPP
#define GOCPP_STD_ENCODING_BINARY_BINARY_RW_HPP

#ifndef GOCPP_BINARY_HPP
#define GOCPP_BINARY_HPP

// encoding/binary support.
//
// go's binary.Read, binary.Write, and binary.Size work on a fixed-size value:
// a numeric scalar, a bool, a complex number, an array of fixed-size values, a
// struct whose fields are all fixed-size, or a slice/pointer of those. the
// compiler resolves the static type of the argument and builds a small runtime
// descriptor (BinType) for it, so the encode and decode loops are shared by
// every call site instead of being spelled out in the generated program.
//
// the byte order is a plain value (ByteOrder) rather than an interface. that
// keeps binary.BigEndian and binary.LittleEndian usable as ordinary values,
// struct fields, and function arguments, which is how real go code uses them.

namespace gocpp {

// ------------------------------------------------------------ binary.ByteOrder

struct ByteOrder {
    bool big = false;
    // native marks the NativeEndian value, whose String() reports
    // "NativeEndian" even though its encoding follows the host order.
    bool native = false;
};

inline ByteOrder binary_big_endian() {
    return ByteOrder{true, false};
}

inline ByteOrder binary_little_endian() {
    return ByteOrder{false, false};
}

inline ByteOrder binary_native_endian() {
    const std::uint16_t probe = 1;
    const bool big = *reinterpret_cast<const std::uint8_t*>(&probe) == 0;
    return ByteOrder{big, true};
}

inline std::string binary_order_string(ByteOrder o) {
    if (o.native) {
        return std::string("NativeEndian");
    }
    return o.big ? std::string("BigEndian") : std::string("LittleEndian");
}

// the ByteOrder methods. the slice is bounds checked exactly like an index
// expression, so a short buffer panics instead of reading past the end.
inline std::uint16_t binary_order_uint16(ByteOrder o, Slice<std::uint8_t> b) {
    binary_need(b, 2);
    return binary_uint16(b, o.big);
}

inline std::uint32_t binary_order_uint32(ByteOrder o, Slice<std::uint8_t> b) {
    binary_need(b, 4);
    return binary_uint32(b, o.big);
}

inline std::uint64_t binary_order_uint64(ByteOrder o, Slice<std::uint8_t> b) {
    binary_need(b, 8);
    return binary_uint64(b, o.big);
}

inline void binary_order_put_uint16(ByteOrder o, Slice<std::uint8_t> b,
                                    std::uint16_t v) {
    binary_put_uint16(b, v, o.big);
}

inline void binary_order_put_uint32(ByteOrder o, Slice<std::uint8_t> b,
                                    std::uint32_t v) {
    binary_put_uint32(b, v, o.big);
}

inline void binary_order_put_uint64(ByteOrder o, Slice<std::uint8_t> b,
                                    std::uint64_t v) {
    binary_put_uint64(b, v, o.big);
}

// the Append methods write through a raw pointer, so the put helpers are also
// exposed without a slice.
inline void binary_put_uint16_at(std::uint8_t* p, std::uint16_t v, bool big) {
    if (big) {
        p[0] = static_cast<std::uint8_t>(v >> 8);
        p[1] = static_cast<std::uint8_t>(v);
    } else {
        p[0] = static_cast<std::uint8_t>(v);
        p[1] = static_cast<std::uint8_t>(v >> 8);
    }
}

inline void binary_put_uint32_at(std::uint8_t* p, std::uint32_t v, bool big) {
    int i = 0;
    while (i < 4) {
        const unsigned shift = big ? static_cast<unsigned>(24 - 8 * i)
                                   : static_cast<unsigned>(8 * i);
        p[i] = static_cast<std::uint8_t>(v >> shift);
        i += 1;
    }
}

inline void binary_put_uint64_at(std::uint8_t* p, std::uint64_t v, bool big) {
    int i = 0;
    while (i < 8) {
        const unsigned shift = big ? static_cast<unsigned>(56 - 8 * i)
                                   : static_cast<unsigned>(8 * i);
        p[i] = static_cast<std::uint8_t>(v >> shift);
        i += 1;
    }
}

// the AppendByteOrder methods grow the destination once, like append.
inline Slice<std::uint8_t> binary_order_append_uint16(
    ByteOrder o, const Slice<std::uint8_t>& dst, std::uint16_t v) {
    Slice<std::uint8_t> out = dst;
    slice_grow(out, 2);
    binary_put_uint16_at(out.buf->data() + out.off + out.len, v, o.big);
    out.len += 2;
    return out;
}

inline Slice<std::uint8_t> binary_order_append_uint32(
    ByteOrder o, const Slice<std::uint8_t>& dst, std::uint32_t v) {
    Slice<std::uint8_t> out = dst;
    slice_grow(out, 4);
    binary_put_uint32_at(out.buf->data() + out.off + out.len, v, o.big);
    out.len += 4;
    return out;
}

inline Slice<std::uint8_t> binary_order_append_uint64(
    ByteOrder o, const Slice<std::uint8_t>& dst, std::uint64_t v) {
    Slice<std::uint8_t> out = dst;
    slice_grow(out, 8);
    binary_put_uint64_at(out.buf->data() + out.off + out.len, v, o.big);
    out.len += 8;
    return out;
}

// ------------------------------------------------------------ value descriptors

enum BinKind {
    BIN_BOOL,
    BIN_I8,
    BIN_U8,
    BIN_I16,
    BIN_U16,
    BIN_I32,
    BIN_U32,
    BIN_I64,
    BIN_U64,
    BIN_F32,
    BIN_F64,
    BIN_C64,
    BIN_C128,
    BIN_ARRAY,
    BIN_STRUCT,
};

struct BinType;

struct BinField {
    std::size_t offset = 0;
    const BinType* type = nullptr;
};

struct BinType {
    BinKind kind = BIN_U8;
    const BinType* elem = nullptr;
    std::int64_t count = 1;
    // size is the number of bytes the value occupies in go's encoding. cpp_size
    // is the size of the c++ object, which can be larger because c++ inserts
    // alignment padding. decoding writes into the c++ object, so it strides by
    // cpp_size while reading the packed go bytes.
    std::int64_t size = 0;
    std::int64_t cpp_size = 0;
    std::vector<BinField> fields;
};

inline const BinType* bin_type_basic(BinKind kind, std::int64_t size) {
    static std::vector<const BinType*> cache;
    const std::size_t at = static_cast<std::size_t>(kind);
    while (cache.size() <= at) {
        cache.push_back(nullptr);
    }
    if (cache[at] == nullptr) {
        auto* t = new BinType();
        t->kind = kind;
        t->size = size;
        t->cpp_size = size;
        cache[at] = t;
    }
    return cache[at];
}

inline const BinType* bin_type_array(const BinType* elem, std::int64_t n) {
    auto* t = new BinType();
    t->kind = BIN_ARRAY;
    t->elem = elem;
    t->count = n;
    t->size = elem->size * n;
    t->cpp_size = elem->cpp_size * n;
    return t;
}

inline const BinType* bin_type_struct(std::vector<BinField> fields,
                                      std::int64_t cpp_size) {
    auto* t = new BinType();
    t->kind = BIN_STRUCT;
    t->size = 0;
    for (const BinField& f : fields) {
        t->size += f.type->size;
    }
    t->cpp_size = cpp_size;
    t->fields = std::move(fields);
    return t;
}

// ------------------------------------------------------------ byte primitives

inline std::uint16_t bin_get_u16(const std::uint8_t* p, bool big) {
    if (big) {
        return static_cast<std::uint16_t>((static_cast<std::uint16_t>(p[0]) << 8)
                                          | p[1]);
    }
    return static_cast<std::uint16_t>((static_cast<std::uint16_t>(p[1]) << 8)
                                      | p[0]);
}

inline std::uint32_t bin_get_u32(const std::uint8_t* p, bool big) {
    std::uint32_t out = 0;
    int i = 0;
    while (i < 4) {
        const unsigned at = big ? static_cast<unsigned>(i)
                                : static_cast<unsigned>(3 - i);
        out = (out << 8) | static_cast<std::uint32_t>(p[at]);
        i += 1;
    }
    return out;
}

inline std::uint64_t bin_get_u64(const std::uint8_t* p, bool big) {
    std::uint64_t out = 0;
    int i = 0;
    while (i < 8) {
        const unsigned at = big ? static_cast<unsigned>(i)
                                : static_cast<unsigned>(7 - i);
        out = (out << 8) | static_cast<std::uint64_t>(p[at]);
        i += 1;
    }
    return out;
}

inline void bin_put_u16(std::uint8_t* p, std::uint16_t v, bool big) {
    if (big) {
        p[0] = static_cast<std::uint8_t>(v >> 8);
        p[1] = static_cast<std::uint8_t>(v);
    } else {
        p[0] = static_cast<std::uint8_t>(v);
        p[1] = static_cast<std::uint8_t>(v >> 8);
    }
}

inline void bin_put_u32(std::uint8_t* p, std::uint32_t v, bool big) {
    int i = 0;
    while (i < 4) {
        const unsigned shift = big ? static_cast<unsigned>(24 - 8 * i)
                                   : static_cast<unsigned>(8 * i);
        p[i] = static_cast<std::uint8_t>(v >> shift);
        i += 1;
    }
}

inline void bin_put_u64(std::uint8_t* p, std::uint64_t v, bool big) {
    int i = 0;
    while (i < 8) {
        const unsigned shift = big ? static_cast<unsigned>(56 - 8 * i)
                                   : static_cast<unsigned>(8 * i);
        p[i] = static_cast<std::uint8_t>(v >> shift);
        i += 1;
    }
}

// ------------------------------------------------------------ value descriptors

inline void bin_decode_one(const BinType* t, const std::uint8_t* buf,
                           std::size_t& off, bool big, std::uint8_t* p) {
    switch (t->kind) {
    case BIN_BOOL: {
        const bool v = buf[off] != 0;
        std::memcpy(p, &v, sizeof(v));
        off += 1;
        break;
    }
    case BIN_I8:
    case BIN_U8: {
        p[0] = buf[off];
        off += 1;
        break;
    }
    case BIN_I16:
    case BIN_U16: {
        const std::uint16_t v = bin_get_u16(buf + off, big);
        std::memcpy(p, &v, sizeof(v));
        off += 2;
        break;
    }
    case BIN_I32:
    case BIN_U32: {
        const std::uint32_t v = bin_get_u32(buf + off, big);
        std::memcpy(p, &v, sizeof(v));
        off += 4;
        break;
    }
    case BIN_I64:
    case BIN_U64: {
        const std::uint64_t v = bin_get_u64(buf + off, big);
        std::memcpy(p, &v, sizeof(v));
        off += 8;
        break;
    }
    case BIN_F32: {
        const std::uint32_t bits = bin_get_u32(buf + off, big);
        float v = 0;
        std::memcpy(&v, &bits, sizeof(v));
        std::memcpy(p, &v, sizeof(v));
        off += 4;
        break;
    }
    case BIN_F64: {
        const std::uint64_t bits = bin_get_u64(buf + off, big);
        double v = 0;
        std::memcpy(&v, &bits, sizeof(v));
        std::memcpy(p, &v, sizeof(v));
        off += 8;
        break;
    }
    case BIN_C64: {
        std::uint32_t re = bin_get_u32(buf + off, big);
        std::uint32_t im = bin_get_u32(buf + off + 4, big);
        float r = 0;
        float m = 0;
        std::memcpy(&r, &re, sizeof(r));
        std::memcpy(&m, &im, sizeof(m));
        std::memcpy(p, &r, sizeof(r));
        std::memcpy(p + 4, &m, sizeof(m));
        off += 8;
        break;
    }
    case BIN_C128: {
        std::uint64_t re = bin_get_u64(buf + off, big);
        std::uint64_t im = bin_get_u64(buf + off + 8, big);
        double r = 0;
        double m = 0;
        std::memcpy(&r, &re, sizeof(r));
        std::memcpy(&m, &im, sizeof(m));
        std::memcpy(p, &r, sizeof(r));
        std::memcpy(p + 8, &m, sizeof(m));
        off += 16;
        break;
    }
    case BIN_ARRAY: {
        const std::size_t stride = static_cast<std::size_t>(t->elem->cpp_size);
        std::int64_t i = 0;
        while (i < t->count) {
            bin_decode_one(t->elem, buf, off, big,
                           p + static_cast<std::size_t>(i) * stride);
            i += 1;
        }
        break;
    }
    case BIN_STRUCT: {
        for (const BinField& f : t->fields) {
            bin_decode_one(f.type, buf, off, big, p + f.offset);
        }
        break;
    }
    }
}

inline void bin_encode_one(const BinType* t, std::uint8_t* buf,
                           std::size_t& off, bool big, const std::uint8_t* p) {
    switch (t->kind) {
    case BIN_BOOL: {
        bool v = false;
        std::memcpy(&v, p, sizeof(v));
        buf[off] = v ? 1 : 0;
        off += 1;
        break;
    }
    case BIN_I8:
    case BIN_U8: {
        buf[off] = p[0];
        off += 1;
        break;
    }
    case BIN_I16:
    case BIN_U16: {
        std::uint16_t v = 0;
        std::memcpy(&v, p, sizeof(v));
        bin_put_u16(buf + off, v, big);
        off += 2;
        break;
    }
    case BIN_I32:
    case BIN_U32: {
        std::uint32_t v = 0;
        std::memcpy(&v, p, sizeof(v));
        bin_put_u32(buf + off, v, big);
        off += 4;
        break;
    }
    case BIN_I64:
    case BIN_U64: {
        std::uint64_t v = 0;
        std::memcpy(&v, p, sizeof(v));
        bin_put_u64(buf + off, v, big);
        off += 8;
        break;
    }
    case BIN_F32: {
        float v = 0;
        std::memcpy(&v, p, sizeof(v));
        std::uint32_t bits = 0;
        std::memcpy(&bits, &v, sizeof(bits));
        bin_put_u32(buf + off, bits, big);
        off += 4;
        break;
    }
    case BIN_F64: {
        double v = 0;
        std::memcpy(&v, p, sizeof(v));
        std::uint64_t bits = 0;
        std::memcpy(&bits, &v, sizeof(bits));
        bin_put_u64(buf + off, bits, big);
        off += 8;
        break;
    }
    case BIN_C64: {
        float r = 0;
        float m = 0;
        std::memcpy(&r, p, sizeof(r));
        std::memcpy(&m, p + 4, sizeof(m));
        std::uint32_t re = 0;
        std::uint32_t im = 0;
        std::memcpy(&re, &r, sizeof(re));
        std::memcpy(&im, &m, sizeof(im));
        bin_put_u32(buf + off, re, big);
        bin_put_u32(buf + off + 4, im, big);
        off += 8;
        break;
    }
    case BIN_C128: {
        double r = 0;
        double m = 0;
        std::memcpy(&r, p, sizeof(r));
        std::memcpy(&m, p + 8, sizeof(m));
        std::uint64_t re = 0;
        std::uint64_t im = 0;
        std::memcpy(&re, &r, sizeof(re));
        std::memcpy(&im, &m, sizeof(im));
        bin_put_u64(buf + off, re, big);
        bin_put_u64(buf + off + 8, im, big);
        off += 16;
        break;
    }
    case BIN_ARRAY: {
        const std::size_t stride = static_cast<std::size_t>(t->elem->cpp_size);
        std::int64_t i = 0;
        while (i < t->count) {
            bin_encode_one(t->elem, buf, off, big,
                           p + static_cast<std::size_t>(i) * stride);
            i += 1;
        }
        break;
    }
    case BIN_STRUCT: {
        for (const BinField& f : t->fields) {
            bin_encode_one(f.type, buf, off, big, p + f.offset);
        }
        break;
    }
    }
}

// ------------------------------------------------------------ read and write

// binary_read_ptr reads count values of type t into p. it uses io.ReadFull, so
// a source that ends early reports io.EOF for an empty read and
// io.ErrUnexpectedEOF for a partial one, exactly like go.
template <typename Src>
inline Error binary_read_ptr(Src* r, ByteOrder order, void* p,
                             std::int64_t count, const BinType* t) {
    const std::int64_t size = t->size * count;
    Slice<std::uint8_t> buf = make_slice<std::uint8_t>(size);
    auto [n, err] = io_read_full(r, buf);
    (void)n;
    if (!err.nil) {
        return err;
    }
    std::size_t off = 0;
    auto* base = static_cast<std::uint8_t*>(p);
    const std::size_t stride = static_cast<std::size_t>(t->cpp_size);
    std::int64_t i = 0;
    while (i < count) {
        bin_decode_one(t, buf.buf->data() + buf.off, off, order.big,
                       base + static_cast<std::size_t>(i) * stride);
        i += 1;
    }
    return Error{};
}

// binary_read_scalar_ptr decodes one scalar after a successful read. go's fast
// path reads the bytes first and only then dereferences the destination, so a
// nil destination panics only when the source actually produced the bytes.
template <typename Src>
inline Error binary_read_scalar_ptr(Src* r, ByteOrder order, void* p,
                                    const BinType* t) {
    const std::int64_t size = t->size;
    Slice<std::uint8_t> buf = make_slice<std::uint8_t>(size);
    auto [n, err] = io_read_full(r, buf);
    (void)n;
    if (!err.nil) {
        return err;
    }
    if (p == nullptr) {
        panic("runtime error: invalid memory address or nil pointer dereference");
    }
    std::size_t off = 0;
    bin_decode_one(t, buf.buf->data() + buf.off, off, order.big,
                   static_cast<std::uint8_t*>(p));
    return Error{};
}

template <typename Src, typename T>
inline Error binary_read_slice(Src* r, ByteOrder order, Slice<T> s,
                               const BinType* t) {
    void* base = s.len == 0
        ? nullptr
        : static_cast<void*>(s.buf->data() + s.off);
    return binary_read_ptr(r, order, base, static_cast<std::int64_t>(s.len), t);
}

// a pointer to a slice reads into the existing elements, matching go's
// reflect.Indirect path. a nil pointer is an invalid type, not a panic.
template <typename Src, typename T>
inline Error binary_read_slice_ptr(Src* r, ByteOrder order, Slice<T>* p,
                                   const BinType* t,
                                   const std::string& type_name) {
    if (p == nullptr) {
        return new_error("binary.Read: invalid type " + type_name);
    }
    return binary_read_slice(r, order, *p, t);
}

template <typename Dst>
inline Error binary_write_bytes(Dst* w, ByteOrder order, const void* p,
                                std::int64_t count, const BinType* t) {
    const std::int64_t size = t->size * count;
    if (size == 0) {
        return Error{};
    }
    Slice<std::uint8_t> buf = make_slice<std::uint8_t>(size);
    std::size_t off = 0;
    const auto* base = static_cast<const std::uint8_t*>(p);
    const std::size_t stride = static_cast<std::size_t>(t->cpp_size);
    std::int64_t i = 0;
    while (i < count) {
        bin_encode_one(t, buf.buf->data() + buf.off, off, order.big,
                       base + static_cast<std::size_t>(i) * stride);
        i += 1;
    }
    auto [n, err] = io_write_raw(w, buf.buf->data() + buf.off, buf.len);
    (void)n;
    return err;
}

template <typename Dst, typename T>
inline Error binary_write_ptr(Dst* w, ByteOrder order, T* p, const BinType* t,
                              const std::string& type_name) {
    if (p == nullptr) {
        return new_error("binary.Write: some values are not fixed-sized in "
                         "type " + type_name);
    }
    return binary_write_bytes(w, order, p, 1, t);
}

template <typename Dst, typename T>
inline Error binary_write_slice(Dst* w, ByteOrder order, Slice<T> s,
                                const BinType* t) {
    const void* base = s.len == 0
        ? nullptr
        : static_cast<const void*>(s.buf->data() + s.off);
    return binary_write_bytes(w, order, base, static_cast<std::int64_t>(s.len),
                              t);
}

template <typename Dst, typename T>
inline Error binary_write_slice_ptr(Dst* w, ByteOrder order, Slice<T>* p,
                                    const BinType* t,
                                    const std::string& type_name) {
    if (p == nullptr) {
        return new_error("binary.Write: some values are not fixed-sized in "
                         "type " + type_name);
    }
    return binary_write_slice(w, order, *p, t);
}

template <typename Dst, typename T>
inline Error binary_write_scalar(Dst* w, ByteOrder order, const T& v,
                                 const BinType* t) {
    return binary_write_bytes(w, order, &v, 1, t);
}

} // namespace gocpp

#endif // GOCPP_BINARY_HPP

#endif // GOCPP_STD_ENCODING_BINARY_BINARY_RW_HPP
