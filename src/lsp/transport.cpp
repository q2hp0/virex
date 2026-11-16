#include "lsp/transport.h"

#include <cctype>
#include <istream>
#include <ostream>
#include <string>

namespace virex {
namespace lsp {

namespace {

std::string trim(const std::string& text) {
    std::size_t begin = 0;
    while (begin < text.size() &&
           std::isspace(static_cast<unsigned char>(text[begin])) != 0) {
        ++begin;
    }
    std::size_t end = text.size();
    while (end > begin &&
           std::isspace(static_cast<unsigned char>(text[end - 1])) != 0) {
        --end;
    }
    return text.substr(begin, end - begin);
}

std::string lowercase(std::string text) {
    for (char& c : text) {
        c = static_cast<char>(
            std::tolower(static_cast<unsigned char>(c)));
    }
    return text;
}

bool parse_length(const std::string& text, std::size_t& out) {
    if (text.empty()) {
        return false;
    }
    std::size_t value = 0;
    for (char c : text) {
        if (c < '0' || c > '9') {
            return false;
        }
        const std::size_t digit = static_cast<std::size_t>(c - '0');
        if (value > (max_frame_bytes - digit) / 10) {
            return false;
        }
        value = value * 10 + digit;
    }
    out = value;
    return true;
}

} // namespace

bool read_frame(std::istream& in, std::string& body, std::string& error) {
    body.clear();
    error.clear();

    std::size_t length = 0;
    bool have_length = false;
    bool any_header = false;
    std::string line;

    while (true) {
        if (!std::getline(in, line)) {
            if (!any_header && in.eof()) {
                return false;
            }
            error = "truncated header block";
            return false;
        }
        any_header = true;
        if (!line.empty() && line.back() == '\r') {
            line.pop_back();
        }
        if (line.empty()) {
            break;
        }
        const std::size_t colon = line.find(':');
        if (colon == std::string::npos) {
            error = "malformed header: " + line;
            return false;
        }
        const std::string name = lowercase(trim(line.substr(0, colon)));
        const std::string value = trim(line.substr(colon + 1));
        if (name == "content-length") {
            if (!parse_length(value, length)) {
                error = "invalid content-length: " + value;
                return false;
            }
            have_length = true;
        }
    }

    if (!have_length) {
        error = "missing content-length";
        return false;
    }

    body.resize(length);
    if (length != 0) {
        in.read(&body[0], static_cast<std::streamsize>(length));
        if (static_cast<std::size_t>(in.gcount()) != length) {
            body.clear();
            error = "truncated body";
            return false;
        }
    }
    return true;
}

bool write_frame(std::ostream& out, const std::string& body) {
    out << "Content-Length: " << body.size() << "\r\n\r\n";
    out.write(body.data(), static_cast<std::streamsize>(body.size()));
    out.flush();
    return static_cast<bool>(out);
}

} // namespace lsp
} // namespace virex
