#include "stdlib/native/geo/geo_native.h"

#include "stdlib/native/native_util.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <string>

namespace virex {

namespace {

using native::real;
using native::set_text;
using native::text;
using native::want_real;
using native::want_text;
using native::want_int;

constexpr double pi = 3.14159265358979323846;
constexpr double earth_radius = 6371008.8;
constexpr int geohash_max = 12;
constexpr const char* geohash_alphabet = "0123456789bcdefghjkmnpqrstuvwxyz";

double rad(double degrees) { return degrees * pi / 180.0; }

double deg(double radians) { return radians * 180.0 / pi; }

double clamp(double value, double low, double high) {
    if (!(value >= low)) {
        return low;
    }
    if (value > high) {
        return high;
    }
    return value;
}

// folds a longitude back into [-180, 180). values exactly on the seam keep
// their sign so a caller can still tell east from west.
double wrap_lon(double lon) {
    double out = std::fmod(lon + 180.0, 360.0);
    if (out < 0.0) {
        out += 360.0;
    }
    out -= 180.0;
    if (out == -180.0 && lon > 0.0) {
        return 180.0;
    }
    return out;
}

void check_lat(native_context& ctx, double lat, const char* what) {
    if (!(lat >= -90.0 && lat <= 90.0)) {
        throw vm_error(std::string(what) + ": latitude must be within -90 and 90",
                       ctx.pc);
    }
}

void check_lon(native_context& ctx, double lon, const char* what) {
    if (!(lon >= -180.0 && lon <= 180.0)) {
        throw vm_error(
            std::string(what) + ": longitude must be within -180 and 180",
            ctx.pc);
    }
}

void check_radius(native_context& ctx, double radius, const char* what) {
    if (!(radius > 0.0)) {
        throw vm_error(std::string(what) + ": radius must be positive", ctx.pc);
    }
}

double radius_arg(native_context& ctx, const value* args, std::size_t argc,
                  std::size_t index, const char* what) {
    if (argc <= index) {
        return earth_radius;
    }
    const double radius = want_real(ctx, args[index], what);
    check_radius(ctx, radius, what);
    return radius;
}

// haversine keeps small distances accurate, unlike the law of cosines.
double distance_between(double lat1, double lon1, double lat2, double lon2,
                        double radius) {
    const double phi1 = rad(lat1);
    const double phi2 = rad(lat2);
    const double dphi = phi2 - phi1;
    const double dlambda = rad(lon2 - lon1);
    double a = std::sin(dphi / 2.0) * std::sin(dphi / 2.0) +
               std::cos(phi1) * std::cos(phi2) * std::sin(dlambda / 2.0) *
                   std::sin(dlambda / 2.0);
    a = clamp(a, 0.0, 1.0);
    return 2.0 * radius * std::atan2(std::sqrt(a), std::sqrt(1.0 - a));
}

double bearing_between(double lat1, double lon1, double lat2, double lon2) {
    const double phi1 = rad(lat1);
    const double phi2 = rad(lat2);
    const double dlambda = rad(lon2 - lon1);
    const double y = std::sin(dlambda) * std::cos(phi2);
    const double x = std::cos(phi1) * std::sin(phi2) -
                     std::sin(phi1) * std::cos(phi2) * std::cos(dlambda);
    double degrees = deg(std::atan2(y, x));
    degrees = std::fmod(degrees + 360.0, 360.0);
    return degrees;
}

void put_real(native_context& ctx, object_header* map, const char* key,
              double v) {
    set_text(ctx, map, key, real(ctx, v));
}

value point(native_context& ctx, double lat, double lon) {
    object_header* out = ctx.h.alloc_map();
    put_real(ctx, out, "lat", lat);
    put_real(ctx, out, "lon", lon);
    return make_obj(out);
}

struct cell {
    double lat = 0.0;
    double lon = 0.0;
    double error_lat = 0.0;
    double error_lon = 0.0;
    double min_lat = 0.0;
    double min_lon = 0.0;
    double max_lat = 0.0;
    double max_lon = 0.0;
    int precision = 0;
};

int precision_arg(native_context& ctx, const value* args, std::size_t argc,
                  std::size_t index, const char* what) {
    if (argc <= index) {
        return geohash_max;
    }
    const std::int64_t requested = want_int(ctx, args[index], what);
    if (requested < 1 || requested > geohash_max) {
        throw vm_error(std::string(what) + ": precision must be between 1 and " +
                           std::to_string(geohash_max),
                       ctx.pc);
    }
    return static_cast<int>(requested);
}

std::string geohash_encode(double lat, double lon, int precision) {
    double lat_min = -90.0;
    double lat_max = 90.0;
    double lon_min = -180.0;
    double lon_max = 180.0;
    bool even = true;
    int bits = 0;
    int value = 0;
    std::string out;
    out.reserve(static_cast<std::size_t>(precision));
    while (static_cast<int>(out.size()) < precision) {
        if (even) {
            const double mid = (lon_min + lon_max) / 2.0;
            if (lon >= mid) {
                value = (value << 1) | 1;
                lon_min = mid;
            } else {
                value <<= 1;
                lon_max = mid;
            }
        } else {
            const double mid = (lat_min + lat_max) / 2.0;
            if (lat >= mid) {
                value = (value << 1) | 1;
                lat_min = mid;
            } else {
                value <<= 1;
                lat_max = mid;
            }
        }
        even = !even;
        if (++bits == 5) {
            out.push_back(geohash_alphabet[value]);
            bits = 0;
            value = 0;
        }
    }
    return out;
}

int decode_character(char c) {
    if (c >= 'A' && c <= 'Z') {
        c = static_cast<char>(c - 'A' + 'a');
    }
    const char* found = geohash_alphabet;
    while (*found != '\0') {
        if (*found == c) {
            return static_cast<int>(found - geohash_alphabet);
        }
        ++found;
    }
    return -1;
}

cell geohash_decode(native_context& ctx, const std::string& hash,
                    const char* what) {
    if (hash.empty()) {
        throw vm_error(std::string(what) + ": empty geohash", ctx.pc);
    }
    if (hash.size() > static_cast<std::size_t>(geohash_max)) {
        throw vm_error(std::string(what) + ": a geohash has at most " +
                           std::to_string(geohash_max) + " characters",
                       ctx.pc);
    }
    cell out;
    double lat_min = -90.0;
    double lat_max = 90.0;
    double lon_min = -180.0;
    double lon_max = 180.0;
    bool even = true;
    for (char c : hash) {
        const int value = decode_character(c);
        if (value < 0) {
            throw vm_error(std::string(what) + ": invalid geohash character",
                           ctx.pc);
        }
        for (int bit = 4; bit >= 0; --bit) {
            const bool set = ((value >> bit) & 1) != 0;
            if (even) {
                const double mid = (lon_min + lon_max) / 2.0;
                if (set) {
                    lon_min = mid;
                } else {
                    lon_max = mid;
                }
            } else {
                const double mid = (lat_min + lat_max) / 2.0;
                if (set) {
                    lat_min = mid;
                } else {
                    lat_max = mid;
                }
            }
            even = !even;
        }
    }
    out.lat = (lat_min + lat_max) / 2.0;
    out.lon = (lon_min + lon_max) / 2.0;
    out.error_lat = (lat_max - lat_min) / 2.0;
    out.error_lon = (lon_max - lon_min) / 2.0;
    out.min_lat = lat_min;
    out.min_lon = lon_min;
    out.max_lat = lat_max;
    out.max_lon = lon_max;
    out.precision = static_cast<int>(hash.size());
    return out;
}

value n_distance(native_context& ctx, const value* args, std::size_t argc) {
    const double lat1 = want_real(ctx, args[0], "geo_distance");
    const double lon1 = want_real(ctx, args[1], "geo_distance");
    const double lat2 = want_real(ctx, args[2], "geo_distance");
    const double lon2 = want_real(ctx, args[3], "geo_distance");
    check_lat(ctx, lat1, "geo_distance");
    check_lon(ctx, lon1, "geo_distance");
    check_lat(ctx, lat2, "geo_distance");
    check_lon(ctx, lon2, "geo_distance");
    const double radius = radius_arg(ctx, args, argc, 4, "geo_distance");
    return real(ctx, distance_between(lat1, lon1, lat2, lon2, radius));
}

value n_bearing(native_context& ctx, const value* args, std::size_t) {
    const double lat1 = want_real(ctx, args[0], "geo_bearing");
    const double lon1 = want_real(ctx, args[1], "geo_bearing");
    const double lat2 = want_real(ctx, args[2], "geo_bearing");
    const double lon2 = want_real(ctx, args[3], "geo_bearing");
    check_lat(ctx, lat1, "geo_bearing");
    check_lon(ctx, lon1, "geo_bearing");
    check_lat(ctx, lat2, "geo_bearing");
    check_lon(ctx, lon2, "geo_bearing");
    return real(ctx, bearing_between(lat1, lon1, lat2, lon2));
}

value n_destination(native_context& ctx, const value* args, std::size_t argc) {
    const double lat = want_real(ctx, args[0], "geo_destination");
    const double lon = want_real(ctx, args[1], "geo_destination");
    const double bearing = want_real(ctx, args[2], "geo_destination");
    const double meters = want_real(ctx, args[3], "geo_destination");
    check_lat(ctx, lat, "geo_destination");
    check_lon(ctx, lon, "geo_destination");
    if (!(meters >= 0.0)) {
        throw vm_error("geo_destination: distance must not be negative", ctx.pc);
    }
    const double radius = radius_arg(ctx, args, argc, 4, "geo_destination");

    const double angular = meters / radius;
    const double phi = rad(lat);
    const double theta = rad(bearing);
    const double sin_phi = std::sin(phi);
    const double cos_phi = std::cos(phi);
    const double sin_angular = std::sin(angular);
    const double cos_angular = std::cos(angular);
    const double next_lat =
        std::asin(clamp(sin_phi * cos_angular +
                            cos_phi * sin_angular * std::cos(theta),
                        -1.0, 1.0));
    const double next_lon =
        rad(lon) + std::atan2(std::sin(theta) * sin_angular * cos_phi,
                              cos_angular - sin_phi * std::sin(next_lat));
    return point(ctx, deg(next_lat), wrap_lon(deg(next_lon)));
}

value n_midpoint(native_context& ctx, const value* args, std::size_t) {
    const double lat1 = want_real(ctx, args[0], "geo_midpoint");
    const double lon1 = want_real(ctx, args[1], "geo_midpoint");
    const double lat2 = want_real(ctx, args[2], "geo_midpoint");
    const double lon2 = want_real(ctx, args[3], "geo_midpoint");
    check_lat(ctx, lat1, "geo_midpoint");
    check_lon(ctx, lon1, "geo_midpoint");
    check_lat(ctx, lat2, "geo_midpoint");
    check_lon(ctx, lon2, "geo_midpoint");

    const double phi1 = rad(lat1);
    const double phi2 = rad(lat2);
    const double dlambda = rad(lon2 - lon1);
    const double bx = std::cos(phi2) * std::cos(dlambda);
    const double by = std::cos(phi2) * std::sin(dlambda);
    const double x = std::cos(phi1) + bx;
    const double y = std::sqrt(x * x + by * by);
    const double lat = std::atan2(std::sin(phi1) + std::sin(phi2), y);
    const double lon = rad(lon1) + std::atan2(by, x);
    return point(ctx, deg(lat), wrap_lon(deg(lon)));
}

value n_bounding_box(native_context& ctx, const value* args,
                     std::size_t argc) {
    const double lat = want_real(ctx, args[0], "geo_bounding_box");
    const double lon = want_real(ctx, args[1], "geo_bounding_box");
    const double meters = want_real(ctx, args[2], "geo_bounding_box");
    check_lat(ctx, lat, "geo_bounding_box");
    check_lon(ctx, lon, "geo_bounding_box");
    if (!(meters >= 0.0)) {
        throw vm_error("geo_bounding_box: distance must not be negative",
                       ctx.pc);
    }
    const double radius = radius_arg(ctx, args, argc, 3, "geo_bounding_box");
    const double angular = meters / radius;

    const double delta_lat = deg(angular);
    const double min_lat = std::max(-90.0, lat - delta_lat);
    const double max_lat = std::min(90.0, lat + delta_lat);
    double delta_lon = 180.0;
    if (min_lat > -90.0 && max_lat < 90.0) {
        const double ratio = std::sin(angular) / std::cos(rad(lat));
        if (ratio < 1.0) {
            delta_lon = deg(std::asin(ratio));
        }
    }
    double min_lon = lon - delta_lon;
    double max_lon = lon + delta_lon;
    int wraps = 0;
    if (delta_lon >= 180.0) {
        min_lon = -180.0;
        max_lon = 180.0;
    } else {
        if (min_lon < -180.0 || max_lon > 180.0) {
            wraps = 1;
        }
        min_lon = wrap_lon(min_lon);
        max_lon = wrap_lon(max_lon);
    }

    object_header* out = ctx.h.alloc_map();
    put_real(ctx, out, "min_lat", min_lat);
    put_real(ctx, out, "max_lat", max_lat);
    put_real(ctx, out, "min_lon", min_lon);
    put_real(ctx, out, "max_lon", max_lon);
    set_text(ctx, out, "wrap", make_int(wraps));
    return make_obj(out);
}

value n_valid(native_context& ctx, const value* args, std::size_t) {
    const double lat = want_real(ctx, args[0], "geo_valid");
    const double lon = want_real(ctx, args[1], "geo_valid");
    return make_int(lat >= -90.0 && lat <= 90.0 && lon >= -180.0 &&
                            lon <= 180.0
                        ? 1
                        : 0);
}

value n_geohash_encode(native_context& ctx, const value* args,
                       std::size_t argc) {
    const double lat = want_real(ctx, args[0], "geo_geohash_encode");
    const double lon = want_real(ctx, args[1], "geo_geohash_encode");
    check_lat(ctx, lat, "geo_geohash_encode");
    check_lon(ctx, lon, "geo_geohash_encode");
    const int precision =
        precision_arg(ctx, args, argc, 2, "geo_geohash_encode");
    return text(ctx, geohash_encode(lat, lon, precision));
}

value n_geohash_decode(native_context& ctx, const value* args, std::size_t) {
    const std::string hash =
        want_text(ctx, args[0], "geo_geohash_decode");
    const cell decoded = geohash_decode(ctx, hash, "geo_geohash_decode");
    object_header* out = ctx.h.alloc_map();
    put_real(ctx, out, "lat", decoded.lat);
    put_real(ctx, out, "lon", decoded.lon);
    put_real(ctx, out, "error_lat", decoded.error_lat);
    put_real(ctx, out, "error_lon", decoded.error_lon);
    set_text(ctx, out, "precision", make_int(decoded.precision));
    return make_obj(out);
}

value n_geohash_bbox(native_context& ctx, const value* args, std::size_t) {
    const std::string hash = want_text(ctx, args[0], "geo_geohash_bbox");
    const cell decoded = geohash_decode(ctx, hash, "geo_geohash_bbox");
    object_header* out = ctx.h.alloc_map();
    put_real(ctx, out, "min_lat", decoded.min_lat);
    put_real(ctx, out, "max_lat", decoded.max_lat);
    put_real(ctx, out, "min_lon", decoded.min_lon);
    put_real(ctx, out, "max_lon", decoded.max_lon);
    set_text(ctx, out, "precision", make_int(decoded.precision));
    return make_obj(out);
}

value n_geohash_neighbors(native_context& ctx, const value* args,
                          std::size_t) {
    const std::string hash =
        want_text(ctx, args[0], "geo_geohash_neighbors");
    const cell decoded = geohash_decode(ctx, hash, "geo_geohash_neighbors");
    const int precision = decoded.precision;
    const double step_lat = decoded.error_lat * 2.0;
    const double step_lon = decoded.error_lon * 2.0;

    struct direction {
        const char* name;
        double lat;
        double lon;
    };
    const direction directions[] = {
        {"n", step_lat, 0.0},   {"s", -step_lat, 0.0},
        {"e", 0.0, step_lon},   {"w", 0.0, -step_lon},
        {"ne", step_lat, step_lon}, {"nw", step_lat, -step_lon},
        {"se", -step_lat, step_lon}, {"sw", -step_lat, -step_lon},
    };

    object_header* out = ctx.h.alloc_map();
    set_text(ctx, out, "center", text(ctx, hash));
    for (const direction& item : directions) {
        const double lat = clamp(decoded.lat + item.lat, -90.0, 90.0);
        const double lon = wrap_lon(decoded.lon + item.lon);
        set_text(ctx, out, item.name,
                 text(ctx, geohash_encode(lat, lon, precision)));
    }
    return make_obj(out);
}

} // namespace

const native_entry geo_native_table[] = {
    {"geo_distance", 4, n_distance, 4, 5},
    {"geo_bearing", 4, n_bearing},
    {"geo_destination", 4, n_destination, 4, 5},
    {"geo_midpoint", 4, n_midpoint},
    {"geo_bounding_box", 3, n_bounding_box, 3, 4},
    {"geo_valid", 2, n_valid},
    {"geo_geohash_encode", 2, n_geohash_encode, 2, 3},
    {"geo_geohash_decode", 1, n_geohash_decode},
    {"geo_geohash_bbox", 1, n_geohash_bbox},
    {"geo_geohash_neighbors", 1, n_geohash_neighbors},
};

const std::size_t geo_native_count =
    sizeof(geo_native_table) / sizeof(geo_native_table[0]);

} // namespace virex
