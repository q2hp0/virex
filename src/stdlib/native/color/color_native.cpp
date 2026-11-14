#include "stdlib/native/color/color_native.h"

#include "stdlib/native/native_util.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <string>

namespace virex {

namespace {

using native::set_text;
using native::text;
using native::want_int;
using native::want_real;
using native::want_text;

struct rgba {
    int r = 0;
    int g = 0;
    int b = 0;
    int a = 255;
};

int hex_digit(char c) {
    if (c >= '0' && c <= '9') {
        return c - '0';
    }
    if (c >= 'a' && c <= 'f') {
        return c - 'a' + 10;
    }
    if (c >= 'A' && c <= 'F') {
        return c - 'A' + 10;
    }
    return -1;
}

std::string lowered(const std::string& source) {
    std::string out = source;
    for (char& c : out) {
        if (c >= 'A' && c <= 'Z') {
            c = static_cast<char>(c - 'A' + 'a');
        }
    }
    return out;
}

bool named(const std::string& name, rgba& out) {
    static const struct {
        const char* name;
        rgba color;
    } table[] = {
        {"black", {0, 0, 0, 255}},       {"white", {255, 255, 255, 255}},
        {"red", {255, 0, 0, 255}},       {"green", {0, 128, 0, 255}},
        {"lime", {0, 255, 0, 255}},      {"blue", {0, 0, 255, 255}},
        {"yellow", {255, 255, 0, 255}},  {"cyan", {0, 255, 255, 255}},
        {"aqua", {0, 255, 255, 255}},    {"magenta", {255, 0, 255, 255}},
        {"fuchsia", {255, 0, 255, 255}}, {"gray", {128, 128, 128, 255}},
        {"grey", {128, 128, 128, 255}},  {"silver", {192, 192, 192, 255}},
        {"maroon", {128, 0, 0, 255}},    {"olive", {128, 128, 0, 255}},
        {"teal", {0, 128, 128, 255}},    {"navy", {0, 0, 128, 255}},
        {"purple", {128, 0, 128, 255}},  {"orange", {255, 165, 0, 255}},
        {"transparent", {0, 0, 0, 0}},
    };
    for (const auto& entry : table) {
        if (name == entry.name) {
            out = entry.color;
            return true;
        }
    }
    return false;
}

void parse_hex(native_context& ctx, const std::string& source, rgba& out,
               const char* what) {
    std::string body = source;
    if (!body.empty() && body[0] == '#') {
        body.erase(0, 1);
    }
    if (body.size() != 3 && body.size() != 4 && body.size() != 6 &&
        body.size() != 8) {
        throw vm_error(std::string(what) + ": expected #rgb, #rgba, #rrggbb or "
                                         "#rrggbbaa",
                       ctx.pc);
    }
    int digits[8] = {};
    for (std::size_t i = 0; i < body.size(); ++i) {
        digits[i] = hex_digit(body[i]);
        if (digits[i] < 0) {
            throw vm_error(std::string(what) + ": not a hex colour", ctx.pc);
        }
    }
    if (body.size() <= 4) {
        out.r = digits[0] * 17;
        out.g = digits[1] * 17;
        out.b = digits[2] * 17;
        out.a = body.size() == 4 ? digits[3] * 17 : 255;
        return;
    }
    out.r = digits[0] * 16 + digits[1];
    out.g = digits[2] * 16 + digits[3];
    out.b = digits[4] * 16 + digits[5];
    out.a = body.size() == 8 ? digits[6] * 16 + digits[7] : 255;
}

int channel(native_context& ctx, object_header* map, const char* key,
            const char* what, int fallback, bool required) {
    value found = null_value;
    if (!ctx.h.map_get(map, text(ctx, key), found)) {
        if (required) {
            throw vm_error(std::string(what) + ": missing " + key, ctx.pc);
        }
        return fallback;
    }
    const std::int64_t value = want_int(ctx, found, what);
    if (value < 0 || value > 255) {
        throw vm_error(std::string(what) + ": " + key +
                           " must be between 0 and 255",
                       ctx.pc);
    }
    return static_cast<int>(value);
}

rgba color_value(native_context& ctx, value v, const char* what) {
    object_header* object = ctx.h.object_of(v);
    if (object != nullptr && object->kind == obj_kind::string) {
        const std::string source = want_text(ctx, v, what);
        const std::string name = lowered(source);
        rgba out;
        if (named(name, out)) {
            return out;
        }
        parse_hex(ctx, source, out, what);
        return out;
    }
    if (object != nullptr && object->kind == obj_kind::map) {
        rgba out;
        out.r = channel(ctx, object, "r", what, 0, true);
        out.g = channel(ctx, object, "g", what, 0, true);
        out.b = channel(ctx, object, "b", what, 0, true);
        out.a = channel(ctx, object, "a", what, 255, false);
        return out;
    }
    throw vm_error(std::string(what) + " expects a colour string or map",
                   ctx.pc);
}

value color_map(native_context& ctx, const rgba& color) {
    object_header* out = ctx.h.alloc_map();
    set_text(ctx, out, "r", make_int(color.r));
    set_text(ctx, out, "g", make_int(color.g));
    set_text(ctx, out, "b", make_int(color.b));
    set_text(ctx, out, "a", make_int(color.a));
    return make_obj(out);
}

int clamp_channel(double value) {
    const long rounded = std::lround(value);
    return static_cast<int>(std::clamp(rounded, 0L, 255L));
}

void rgb_to_hsl(const rgba& color, double& hue, double& saturation,
                double& lightness) {
    const double r = color.r / 255.0;
    const double g = color.g / 255.0;
    const double b = color.b / 255.0;
    const double high = std::max({r, g, b});
    const double low = std::min({r, g, b});
    const double span = high - low;
    lightness = (high + low) / 2.0;
    if (span == 0.0) {
        hue = 0.0;
        saturation = 0.0;
        return;
    }
    saturation = lightness > 0.5 ? span / (2.0 - high - low)
                                 : span / (high + low);
    double h = 0.0;
    if (high == r) {
        h = (g - b) / span + (g < b ? 6.0 : 0.0);
    } else if (high == g) {
        h = (b - r) / span + 2.0;
    } else {
        h = (r - g) / span + 4.0;
    }
    hue = h / 6.0;
}

double hue_to_channel(double p, double q, double t) {
    if (t < 0.0) t += 1.0;
    if (t > 1.0) t -= 1.0;
    if (t < 1.0 / 6.0) return p + (q - p) * 6.0 * t;
    if (t < 1.0 / 2.0) return q;
    if (t < 2.0 / 3.0) return p + (q - p) * (2.0 / 3.0 - t) * 6.0;
    return p;
}

value n_parse(native_context& ctx, const value* args, std::size_t) {
    return color_map(ctx, color_value(ctx, args[0], "color_parse"));
}

value n_hex(native_context& ctx, const value* args, std::size_t argc) {
    const rgba color = color_value(ctx, args[0], "color_hex");
    const bool with_alpha = argc > 1 && want_int(ctx, args[1], "color_hex") != 0;
    static const char digits[] = "0123456789abcdef";
    std::string out = "#";
    const int channels[4] = {color.r, color.g, color.b, color.a};
    const int count = with_alpha ? 4 : 3;
    for (int i = 0; i < count; ++i) {
        out.push_back(digits[(channels[i] >> 4) & 0x0f]);
        out.push_back(digits[channels[i] & 0x0f]);
    }
    return text(ctx, out);
}

value n_rgb(native_context& ctx, const value* args, std::size_t) {
    rgba color;
    color.r = static_cast<int>(want_int(ctx, args[0], "color_rgb"));
    color.g = static_cast<int>(want_int(ctx, args[1], "color_rgb"));
    color.b = static_cast<int>(want_int(ctx, args[2], "color_rgb"));
    if (color.r < 0 || color.r > 255 || color.g < 0 || color.g > 255 ||
        color.b < 0 || color.b > 255) {
        throw vm_error("color_rgb expects channels between 0 and 255", ctx.pc);
    }
    return color_map(ctx, color);
}

value n_hsl(native_context& ctx, const value* args, std::size_t) {
    const rgba color = color_value(ctx, args[0], "color_hsl");
    double hue = 0.0;
    double saturation = 0.0;
    double lightness = 0.0;
    rgb_to_hsl(color, hue, saturation, lightness);
    object_header* out = ctx.h.alloc_map();
    set_text(ctx, out, "h", native::real(ctx, hue * 360.0));
    set_text(ctx, out, "s", native::real(ctx, saturation * 100.0));
    set_text(ctx, out, "l", native::real(ctx, lightness * 100.0));
    set_text(ctx, out, "a", make_int(color.a));
    return make_obj(out);
}

value n_from_hsl(native_context& ctx, const value* args, std::size_t argc) {
    const double hue = want_real(ctx, args[0], "color_from_hsl");
    const double saturation = want_real(ctx, args[1], "color_from_hsl");
    const double lightness = want_real(ctx, args[2], "color_from_hsl");
    if (saturation < 0.0 || saturation > 100.0 || lightness < 0.0 ||
        lightness > 100.0) {
        throw vm_error("color_from_hsl expects saturation and lightness "
                       "between 0 and 100",
                       ctx.pc);
    }
    const std::int64_t alpha =
        argc > 3 ? want_int(ctx, args[3], "color_from_hsl") : 255;
    if (alpha < 0 || alpha > 255) {
        throw vm_error("color_from_hsl expects alpha between 0 and 255",
                       ctx.pc);
    }
    double h = std::fmod(hue, 360.0);
    if (h < 0.0) {
        h += 360.0;
    }
    h /= 360.0;
    const double s = saturation / 100.0;
    const double l = lightness / 100.0;
    rgba out;
    if (s == 0.0) {
        out.r = clamp_channel(l * 255.0);
        out.g = out.r;
        out.b = out.r;
    } else {
        const double q = l < 0.5 ? l * (1.0 + s) : l + s - l * s;
        const double p = 2.0 * l - q;
        out.r = clamp_channel(hue_to_channel(p, q, h + 1.0 / 3.0) * 255.0);
        out.g = clamp_channel(hue_to_channel(p, q, h) * 255.0);
        out.b = clamp_channel(hue_to_channel(p, q, h - 1.0 / 3.0) * 255.0);
    }
    out.a = static_cast<int>(alpha);
    return color_map(ctx, out);
}

value n_blend(native_context& ctx, const value* args, std::size_t) {
    const rgba first = color_value(ctx, args[0], "color_blend");
    const rgba second = color_value(ctx, args[1], "color_blend");
    const double amount = want_real(ctx, args[2], "color_blend");
    if (amount < 0.0 || amount > 1.0) {
        throw vm_error("color_blend expects an amount between 0 and 1", ctx.pc);
    }
    rgba out;
    out.r = clamp_channel(first.r + (second.r - first.r) * amount);
    out.g = clamp_channel(first.g + (second.g - first.g) * amount);
    out.b = clamp_channel(first.b + (second.b - first.b) * amount);
    out.a = clamp_channel(first.a + (second.a - first.a) * amount);
    return color_map(ctx, out);
}

value n_lighten(native_context& ctx, const value* args, std::size_t) {
    const rgba color = color_value(ctx, args[0], "color_lighten");
    const double amount = want_real(ctx, args[1], "color_lighten");
    if (amount < 0.0 || amount > 1.0) {
        throw vm_error("color_lighten expects an amount between 0 and 1",
                       ctx.pc);
    }
    rgba out;
    const rgba white{255, 255, 255, color.a};
    out.r = clamp_channel(color.r + (white.r - color.r) * amount);
    out.g = clamp_channel(color.g + (white.g - color.g) * amount);
    out.b = clamp_channel(color.b + (white.b - color.b) * amount);
    out.a = color.a;
    return color_map(ctx, out);
}

value n_darken(native_context& ctx, const value* args, std::size_t) {
    const rgba color = color_value(ctx, args[0], "color_darken");
    const double amount = want_real(ctx, args[1], "color_darken");
    if (amount < 0.0 || amount > 1.0) {
        throw vm_error("color_darken expects an amount between 0 and 1", ctx.pc);
    }
    rgba out;
    out.r = clamp_channel(color.r * (1.0 - amount));
    out.g = clamp_channel(color.g * (1.0 - amount));
    out.b = clamp_channel(color.b * (1.0 - amount));
    out.a = color.a;
    return color_map(ctx, out);
}

value n_invert(native_context& ctx, const value* args, std::size_t) {
    const rgba color = color_value(ctx, args[0], "color_invert");
    return color_map(ctx, rgba{255 - color.r, 255 - color.g, 255 - color.b,
                              color.a});
}

double linear_channel(int value) {
    const double c = value / 255.0;
    return c <= 0.03928 ? c / 12.92
                        : std::pow((c + 0.055) / 1.055, 2.4);
}

value n_luminance(native_context& ctx, const value* args, std::size_t) {
    const rgba color = color_value(ctx, args[0], "color_luminance");
    const double value = 0.2126 * linear_channel(color.r) +
                         0.7152 * linear_channel(color.g) +
                         0.0722 * linear_channel(color.b);
    return native::real(ctx, value);
}

value n_contrast(native_context& ctx, const value* args, std::size_t) {
    const rgba first = color_value(ctx, args[0], "color_contrast");
    const rgba second = color_value(ctx, args[1], "color_contrast");
    const double one = 0.2126 * linear_channel(first.r) +
                       0.7152 * linear_channel(first.g) +
                       0.0722 * linear_channel(first.b);
    const double two = 0.2126 * linear_channel(second.r) +
                       0.7152 * linear_channel(second.g) +
                       0.0722 * linear_channel(second.b);
    const double high = std::max(one, two);
    const double low = std::min(one, two);
    return native::real(ctx, (high + 0.05) / (low + 0.05));
}

} // namespace

const native_entry color_native_table[] = {
    {"color_parse", 1, n_parse},
    {"color_hex", 1, n_hex, 1, 2},
    {"color_rgb", 3, n_rgb},
    {"color_hsl", 1, n_hsl},
    {"color_from_hsl", 3, n_from_hsl, 3, 4},
    {"color_blend", 3, n_blend},
    {"color_lighten", 2, n_lighten},
    {"color_darken", 2, n_darken},
    {"color_invert", 1, n_invert},
    {"color_luminance", 1, n_luminance},
    {"color_contrast", 2, n_contrast},
};

const std::size_t color_native_count =
    sizeof(color_native_table) / sizeof(color_native_table[0]);

} // namespace virex
