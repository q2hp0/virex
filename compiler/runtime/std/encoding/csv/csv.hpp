#ifndef GOCPP_STD_ENCODING_CSV_CSV_HPP
#define GOCPP_STD_ENCODING_CSV_CSV_HPP

// encoding/csv: a streaming reader and writer that follow go's parser.
//
// the reader keeps its own line buffer over one of the concrete readable
// streams in this runtime, so it never needs an io.Reader interface value. the
// parser mirrors go's readRecord step for step, including the bare quote and
// extraneous quote diagnostics and the field position bookkeeping.

#ifndef GOCPP_CSV_HPP
#define GOCPP_CSV_HPP

namespace gocpp {

inline Error csv_err_bare_quote() {
    Error e;
    e.nil = false;
    e.msg = "bare \" in non-quoted-field";
    e.ident = -14;
    return e;
}

inline Error csv_err_quote() {
    Error e;
    e.nil = false;
    e.msg = "extraneous or missing \" in quoted-field";
    e.ident = -15;
    return e;
}

inline Error csv_err_field_count() {
    Error e;
    e.nil = false;
    e.msg = "wrong number of fields";
    e.ident = -16;
    return e;
}

inline Error csv_err_trailing_comma() {
    Error e;
    e.nil = false;
    e.msg = "extra delimiter at end of line";
    e.ident = -17;
    return e;
}

inline Error csv_err_invalid_delim() {
    return error_from_string("csv: invalid field or comment delimiter");
}

// a ParseError keeps its underlying sentinel as the cause, so errors.Is with
// csv.ErrFieldCount and the others works the way go's ParseError.Unwrap does.
inline Error csv_parse_error(std::int64_t start_line, std::int64_t line,
                             std::int64_t col, const Error& cause) {
    std::string text;
    if (cause.ident == -16) {
        text = "record on line " + std::to_string(line) + ": " + cause.msg;
    } else if (start_line != line) {
        text = "record on line " + std::to_string(start_line)
            + "; parse error on line " + std::to_string(line) + ", column "
            + std::to_string(col) + ": " + cause.msg;
    } else {
        text = "parse error on line " + std::to_string(line) + ", column "
            + std::to_string(col) + ": " + cause.msg;
    }
    Error e = error_from_string(text);
    e.causes.push_back(std::make_shared<Error>(cause));
    return e;
}

struct CsvReader {
    std::function<std::tuple<std::int64_t, Error>(void*, std::size_t)> read;
    std::int32_t comma = ',';
    std::int32_t comment = 0;
    std::int64_t fields_per_record = 0;
    bool lazy_quotes = false;
    bool trim_leading_space = false;
    bool reuse_record = false;
    bool trailing_comma = false;

    std::string buf;
    std::size_t pos = 0;
    bool eof = false;
    Error err;

    std::int64_t num_line = 0;
    std::int64_t offset = 0;
    std::vector<std::pair<std::int64_t, std::int64_t>> positions;
};

struct CsvWriter {
    std::function<std::tuple<std::int64_t, Error>(const void*, std::size_t)>
        write;
    std::int32_t comma = ',';
    bool use_crlf = false;
    std::string buf;
    Error err;
};

inline bool csv_valid_delim(std::int64_t r) {
    if (r == 0 || r == '"' || r == '\r' || r == '\n') {
        return false;
    }
    if (r < 0 || r > 0x10ffff) {
        return false;
    }
    if (r >= 0xd800 && r <= 0xdfff) {
        return false;
    }
    return r != 0xfffd;
}

inline std::int64_t csv_next_rune(const std::string& b) {
    if (b.empty()) {
        return 0xfffd;
    }
    std::int64_t cp = 0;
    const std::size_t w = decode_rune(b, 0, cp);
    if (w == 0) {
        return 0xfffd;
    }
    return cp;
}

inline std::size_t csv_index_rune(const std::string& line, std::int64_t r) {
    return line.find(string_from_rune(r));
}

inline std::int64_t csv_length_nl(const std::string& b) {
    if (!b.empty() && b.back() == '\n') {
        return 1;
    }
    return 0;
}

inline bool csv_fill(CsvReader* r) {
    if (r->eof) {
        return false;
    }
    if (r->pos > 0) {
        r->buf.erase(0, r->pos);
        r->pos = 0;
    }
    std::uint8_t chunk[4096];
    auto [n, err] = r->read(chunk, sizeof(chunk));
    if (n < 0 || static_cast<std::uint64_t>(n) > sizeof(chunk)) {
        r->eof = true;
        if (err.nil) {
            r->err = error_from_string("invalid read result");
        } else {
            r->err = err;
        }
        return false;
    }
    if (n > 0) {
        r->buf.append(reinterpret_cast<const char*>(chunk),
                      static_cast<std::size_t>(n));
    }
    if (!err.nil) {
        r->eof = true;
        if (err.ident != -1) {
            r->err = err;
        }
    }
    return n > 0;
}

// readLine returns the next line including its trailing newline. at end of
// input the trailing newline may be absent; a partial final line turns the
// io.EOF into a nil error, and a lone trailing \r is dropped, matching go.
inline std::tuple<std::string, Error> csv_read_line(CsvReader* r) {
    std::size_t nl = r->buf.find('\n', r->pos);
    while (nl == std::string::npos) {
        if (!csv_fill(r)) {
            break;
        }
        nl = r->buf.find('\n', r->pos);
    }
    std::string line;
    Error err;
    if (nl != std::string::npos) {
        line.assign(r->buf, r->pos, nl - r->pos + 1);
        r->pos = nl + 1;
    } else {
        line.assign(r->buf, r->pos, std::string::npos);
        r->pos = r->buf.size();
        err = r->err.nil ? io_eof() : r->err;
    }
    const std::int64_t read_size = static_cast<std::int64_t>(line.size());
    if (read_size > 0 && err.ident == -1) {
        err = Error{};
        if (line.back() == '\r') {
            line.pop_back();
        }
    }
    r->num_line += 1;
    r->offset += read_size;
    if (line.size() >= 2 && line[line.size() - 2] == '\r'
        && line.back() == '\n') {
        line[line.size() - 2] = '\n';
        line.pop_back();
    }
    return std::make_tuple(line, err);
}

inline Slice<std::string> csv_build_record(const std::string& buffer,
                                           const std::vector<std::int64_t>& idx) {
    auto out = std::make_shared<std::vector<std::string>>();
    out->reserve(idx.size());
    std::size_t pre = 0;
    std::size_t i = 0;
    while (i < idx.size()) {
        const std::size_t end = static_cast<std::size_t>(idx[i]);
        out->push_back(buffer.substr(pre, end - pre));
        pre = end;
        i += 1;
    }
    return Slice<std::string>(out, 0, out->size(), out->size());
}

inline std::tuple<Slice<std::string>, Error> csv_read_record(CsvReader* r) {
    if (r->comma == r->comment || !csv_valid_delim(r->comma)
        || (r->comment != 0 && !csv_valid_delim(r->comment))) {
        return std::make_tuple(Slice<std::string>(), csv_err_invalid_delim());
    }

    std::string line;
    Error err_read;
    while (err_read.nil) {
        auto [ln, er] = csv_read_line(r);
        line = ln;
        err_read = er;
        if (r->comment != 0 && csv_next_rune(line) == r->comment) {
            line.clear();
            continue;
        }
        if (err_read.nil
            && line.size() == static_cast<std::size_t>(csv_length_nl(line))) {
            line.clear();
            continue;
        }
        break;
    }
    if (err_read.ident == -1) {
        return std::make_tuple(Slice<std::string>(), err_read);
    }

    std::string record_buffer;
    std::vector<std::int64_t> field_indexes;
    r->positions.clear();
    const std::int64_t rec_line = r->num_line;
    std::int64_t pos_line = r->num_line;
    std::int64_t pos_col = 1;
    Error err;
    const std::string comma_str = string_from_rune(r->comma);
    const std::size_t comma_len = comma_str.size();
    bool stop = false;

    while (!stop) {
        if (r->trim_leading_space) {
            std::size_t i = 0;
            while (i < line.size()) {
                std::int64_t cp = 0;
                std::size_t w = decode_rune(line, i, cp);
                if (w == 0) {
                    cp = 0xfffd;
                    w = 1;
                }
                if (!unicode_is_space(static_cast<std::int32_t>(cp))) {
                    break;
                }
                i += w;
            }
            if (i >= line.size()) {
                i = line.size();
                pos_col -= csv_length_nl(line);
            }
            line = line.substr(i);
            pos_col += static_cast<std::int64_t>(i);
        }

        if (line.empty() || line[0] != '"') {
            const std::size_t i = csv_index_rune(line, r->comma);
            std::string field;
            if (i != std::string::npos) {
                field = line.substr(0, i);
            } else {
                field = line.substr(
                    0, line.size() - static_cast<std::size_t>(csv_length_nl(line)));
            }
            if (!r->lazy_quotes) {
                const std::size_t j = field.find('"');
                if (j != std::string::npos) {
                    err = csv_parse_error(rec_line, r->num_line,
                        pos_col + static_cast<std::int64_t>(j),
                        csv_err_bare_quote());
                    stop = true;
                    break;
                }
            }
            record_buffer += field;
            field_indexes.push_back(
                static_cast<std::int64_t>(record_buffer.size()));
            r->positions.push_back(std::make_pair(pos_line, pos_col));
            if (i != std::string::npos) {
                line = line.substr(i + comma_len);
                pos_col += static_cast<std::int64_t>(i + comma_len);
                continue;
            }
            stop = true;
            break;
        }

        const std::int64_t field_line = pos_line;
        const std::int64_t field_col = pos_col;
        line = line.substr(1);
        pos_col += 1;
        bool next_field = false;
        while (true) {
            const std::size_t i = line.find('"');
            if (i != std::string::npos) {
                record_buffer.append(line, 0, i);
                line = line.substr(i + 1);
                pos_col += static_cast<std::int64_t>(i + 1);
                const std::int64_t rn = csv_next_rune(line);
                if (rn == '"') {
                    record_buffer.push_back('"');
                    line = line.substr(1);
                    pos_col += 1;
                } else if (rn == r->comma) {
                    line = line.substr(comma_len);
                    pos_col += static_cast<std::int64_t>(comma_len);
                    field_indexes.push_back(
                        static_cast<std::int64_t>(record_buffer.size()));
                    r->positions.push_back(
                        std::make_pair(field_line, field_col));
                    next_field = true;
                    break;
                } else if (static_cast<std::size_t>(csv_length_nl(line))
                    == line.size()) {
                    field_indexes.push_back(
                        static_cast<std::int64_t>(record_buffer.size()));
                    r->positions.push_back(
                        std::make_pair(field_line, field_col));
                    stop = true;
                    break;
                } else if (r->lazy_quotes) {
                    record_buffer.push_back('"');
                } else {
                    err = csv_parse_error(rec_line, r->num_line, pos_col - 1,
                        csv_err_quote());
                    stop = true;
                    break;
                }
            } else if (!line.empty()) {
                record_buffer += line;
                if (!err_read.nil) {
                    stop = true;
                    break;
                }
                pos_col += static_cast<std::int64_t>(line.size());
                auto [ln2, er2] = csv_read_line(r);
                line = ln2;
                err_read = er2;
                if (!line.empty()) {
                    pos_line += 1;
                    pos_col = 1;
                }
                if (err_read.ident == -1) {
                    err_read = Error{};
                }
            } else {
                if (!r->lazy_quotes && err_read.nil) {
                    err = csv_parse_error(rec_line, pos_line, pos_col,
                        csv_err_quote());
                    stop = true;
                    break;
                }
                field_indexes.push_back(
                    static_cast<std::int64_t>(record_buffer.size()));
                r->positions.push_back(std::make_pair(field_line, field_col));
                stop = true;
                break;
            }
        }
        if (next_field) {
            continue;
        }
        break;
    }

    if (err.nil) {
        err = err_read;
    }

    Slice<std::string> dst = csv_build_record(record_buffer, field_indexes);
    if (r->fields_per_record > 0) {
        if (static_cast<std::int64_t>(dst.len) != r->fields_per_record
            && err.nil) {
            err = csv_parse_error(rec_line, rec_line, 1, csv_err_field_count());
        }
    } else if (r->fields_per_record == 0) {
        r->fields_per_record = static_cast<std::int64_t>(dst.len);
    }
    return std::make_tuple(dst, err);
}

inline CsvReader* csv_new_reader(OsFile* src) {
    os_file_check(src);
    CsvReader* r = new CsvReader();
    r->read = [src](void* d, std::size_t n) { return io_read_raw(src, d, n); };
    return r;
}

inline CsvReader* csv_new_reader(BufReader* src) {
    bufio_reader_check(src);
    CsvReader* r = new CsvReader();
    r->read = [src](void* d, std::size_t n) { return io_read_raw(src, d, n); };
    return r;
}

inline CsvReader* csv_new_reader(StrReader* src) {
    strings_reader_check(src);
    CsvReader* r = new CsvReader();
    r->read = [src](void* d, std::size_t n) { return io_read_raw(src, d, n); };
    return r;
}

inline CsvReader* csv_new_reader(ByteBuffer* src) {
    bytes_buffer_check(src);
    CsvReader* r = new CsvReader();
    r->read = [src](void* d, std::size_t n) { return io_read_raw(src, d, n); };
    return r;
}

inline void csv_reader_check(const CsvReader* r) {
    if (r == nullptr) {
        panic(std::string("runtime error: invalid memory address or nil "
                          "pointer dereference"));
    }
}

inline std::tuple<Slice<std::string>, Error> csv_reader_read(CsvReader* r) {
    csv_reader_check(r);
    return csv_read_record(r);
}

inline std::tuple<Slice<Slice<std::string>>, Error> csv_reader_read_all(
    CsvReader* r) {
    csv_reader_check(r);
    auto out = std::make_shared<std::vector<Slice<std::string>>>();
    while (true) {
        auto [rec, err] = csv_read_record(r);
        if (!err.nil) {
            if (err.ident == -1) {
                return std::make_tuple(
                    Slice<Slice<std::string>>(out, 0, out->size(),
                                              out->size()),
                    Error{});
            }
            return std::make_tuple(Slice<Slice<std::string>>(), err);
        }
        out->push_back(rec);
    }
}

inline std::tuple<std::int64_t, std::int64_t> csv_reader_field_pos(
    CsvReader* r, std::int64_t field) {
    csv_reader_check(r);
    if (field < 0
        || static_cast<std::size_t>(field) >= r->positions.size()) {
        panic(std::string("out of range index passed to FieldPos"));
    }
    const auto& p = r->positions[static_cast<std::size_t>(field)];
    return std::make_tuple(p.first, p.second);
}

inline std::int64_t csv_reader_input_offset(CsvReader* r) {
    csv_reader_check(r);
    return r->offset;
}

inline CsvWriter* csv_new_writer(OsFile* dst) {
    os_file_check(dst);
    CsvWriter* w = new CsvWriter();
    w->write = [dst](const void* d, std::size_t n) {
        return io_write_raw(dst, d, n);
    };
    return w;
}

inline CsvWriter* csv_new_writer(BufWriter* dst) {
    bufio_writer_check(dst);
    CsvWriter* w = new CsvWriter();
    w->write = [dst](const void* d, std::size_t n) {
        return io_write_raw(dst, d, n);
    };
    return w;
}

inline CsvWriter* csv_new_writer(StrBuilder* dst) {
    strings_builder_check(dst);
    CsvWriter* w = new CsvWriter();
    w->write = [dst](const void* d, std::size_t n) {
        return io_write_raw(dst, d, n);
    };
    return w;
}

inline CsvWriter* csv_new_writer(ByteBuffer* dst) {
    bytes_buffer_check(dst);
    CsvWriter* w = new CsvWriter();
    w->write = [dst](const void* d, std::size_t n) {
        return io_write_raw(dst, d, n);
    };
    return w;
}

inline void csv_writer_check(const CsvWriter* w) {
    if (w == nullptr) {
        panic(std::string("runtime error: invalid memory address or nil "
                          "pointer dereference"));
    }
}

inline Error csv_writer_flush(CsvWriter* w) {
    csv_writer_check(w);
    if (!w->err.nil) {
        return w->err;
    }
    if (!w->buf.empty()) {
        auto [n, err] = w->write(w->buf.data(), w->buf.size());
        if (!err.nil) {
            w->err = err;
            w->buf.clear();
            return err;
        }
        if (static_cast<std::size_t>(n) != w->buf.size()) {
            w->err = new_error("io: short write");
            w->buf.clear();
            return w->err;
        }
        w->buf.clear();
    }
    return Error{};
}

inline void csv_writer_put(CsvWriter* w, const std::string& text) {
    if (!w->err.nil) {
        return;
    }
    w->buf += text;
    if (w->buf.size() >= 4096) {
        (void)csv_writer_flush(w);
    }
}

inline void csv_writer_put_rune(CsvWriter* w, std::int64_t r) {
    csv_writer_put(w, string_from_rune(r));
}

inline bool csv_field_needs_quotes(const CsvWriter* w,
                                   const std::string& field) {
    if (field.empty()) {
        return false;
    }
    if (field == "\\.") {
        return true;
    }
    if (w->comma < 0x80) {
        std::size_t i = 0;
        while (i < field.size()) {
            const char c = field[i];
            if (c == '\n' || c == '\r' || c == '"'
                || static_cast<unsigned char>(c)
                    == static_cast<unsigned char>(w->comma)) {
                return true;
            }
            i += 1;
        }
    } else {
        if (field.find(string_from_rune(w->comma)) != std::string::npos) {
            return true;
        }
        if (field.find_first_of("\"\r\n") != std::string::npos) {
            return true;
        }
    }
    std::int64_t cp = 0;
    const std::size_t width = decode_rune(field, 0, cp);
    if (width == 0) {
        cp = 0xfffd;
    }
    return unicode_is_space(static_cast<std::int32_t>(cp));
}

inline Error csv_writer_write(CsvWriter* w,
                              const Slice<std::string>& record) {
    csv_writer_check(w);
    if (!csv_valid_delim(w->comma)) {
        return csv_err_invalid_delim();
    }
    std::size_t n = 0;
    while (n < record.len) {
        if (n > 0) {
            csv_writer_put_rune(w, w->comma);
        }
        std::string field = record[n];
        if (!csv_field_needs_quotes(w, field)) {
            csv_writer_put(w, field);
        } else {
            csv_writer_put(w, "\"");
            while (!field.empty()) {
                std::size_t i = field.find_first_of("\"\r\n");
                if (i == std::string::npos) {
                    i = field.size();
                }
                csv_writer_put(w, field.substr(0, i));
                field = field.substr(i);
                if (!field.empty()) {
                    const char c = field[0];
                    if (c == '"') {
                        csv_writer_put(w, "\"\"");
                    } else if (c == '\r') {
                        if (!w->use_crlf) {
                            csv_writer_put(w, "\r");
                        }
                    } else if (c == '\n') {
                        if (w->use_crlf) {
                            csv_writer_put(w, "\r\n");
                        } else {
                            csv_writer_put(w, "\n");
                        }
                    }
                    field = field.substr(1);
                }
            }
            csv_writer_put(w, "\"");
        }
        n += 1;
    }
    if (w->use_crlf) {
        csv_writer_put(w, "\r\n");
    } else {
        csv_writer_put(w, "\n");
    }
    return w->err;
}

inline Error csv_writer_write_all(
    CsvWriter* w, const Slice<Slice<std::string>>& records) {
    csv_writer_check(w);
    std::size_t i = 0;
    while (i < records.len) {
        const Error err = csv_writer_write(w, records[i]);
        if (!err.nil) {
            return err;
        }
        i += 1;
    }
    return csv_writer_flush(w);
}

inline Error csv_writer_error(CsvWriter* w) {
    csv_writer_check(w);
    return w->err;
}

} // namespace gocpp

#endif // GOCPP_CSV_HPP

#endif // GOCPP_STD_ENCODING_CSV_CSV_HPP
