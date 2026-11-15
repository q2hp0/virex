#include "stdlib/native/units/units_native.h"

#include "stdlib/native/native_util.h"

#include <cctype>
#include <cmath>
#include <cstddef>
#include <string>
#include <vector>

namespace virex {

namespace {

using native::list_of_text;
using native::real;
using native::set_text;
using native::text;
using native::want_real;
using native::want_text;

constexpr double pi = 3.14159265358979323846;

struct unit_def {
    const char* name;
    double factor;
    // base = value * factor + offset. only temperature uses a non zero offset.
    double offset;
};

struct category_def {
    const char* name;
    const unit_def* units;
    std::size_t count;
};

const unit_def length_units[] = {
    {"mm", 0.001, 0.0},     {"cm", 0.01, 0.0},    {"m", 1.0, 0.0},
    {"km", 1000.0, 0.0},    {"in", 0.0254, 0.0},  {"ft", 0.3048, 0.0},
    {"yd", 0.9144, 0.0},    {"mi", 1609.344, 0.0}, {"nmi", 1852.0, 0.0},
    {"au", 149597870700.0, 0.0}, {"ly", 9.4607304725808e15, 0.0},
};

const unit_def mass_units[] = {
    {"mg", 1e-6, 0.0},       {"g", 0.001, 0.0},       {"kg", 1.0, 0.0},
    {"t", 1000.0, 0.0},      {"oz", 0.028349523125, 0.0},
    {"lb", 0.45359237, 0.0}, {"st", 6.35029318, 0.0},
};

const unit_def temperature_units[] = {
    {"c", 1.0, 0.0},
    {"f", 5.0 / 9.0, -32.0 * 5.0 / 9.0},
    {"k", 1.0, -273.15},
};

const unit_def area_units[] = {
    {"mm2", 1e-6, 0.0},  {"cm2", 1e-4, 0.0},   {"m2", 1.0, 0.0},
    {"km2", 1e6, 0.0},   {"ha", 10000.0, 0.0},  {"acre", 4046.8564224, 0.0},
    {"in2", 0.00064516, 0.0}, {"ft2", 0.09290304, 0.0},
    {"mi2", 2589988.110336, 0.0},
};

const unit_def volume_units[] = {
    {"ml", 0.001, 0.0},   {"l", 1.0, 0.0},      {"m3", 1000.0, 0.0},
    {"cm3", 0.001, 0.0},  {"gal", 3.785411784, 0.0},
    {"qt", 0.946352946, 0.0}, {"pt", 0.473176473, 0.0},
    {"cup", 0.2365882365, 0.0}, {"floz", 0.0295735295625, 0.0},
    {"tbsp", 0.01478676478125, 0.0},
    {"tsp", 0.00492892159375, 0.0},
};

const unit_def speed_units[] = {
    {"mps", 1.0, 0.0},    {"kmh", 1.0 / 3.6, 0.0},
    {"mph", 0.44704, 0.0}, {"knot", 0.5144444444444445, 0.0},
    {"fps", 0.3048, 0.0},
};

const unit_def time_units[] = {
    {"ms", 0.001, 0.0}, {"s", 1.0, 0.0},     {"min", 60.0, 0.0},
    {"h", 3600.0, 0.0}, {"d", 86400.0, 0.0}, {"week", 604800.0, 0.0},
};

const unit_def data_units[] = {
    {"bit", 0.125, 0.0},    {"byte", 1.0, 0.0},  {"kb", 1e3, 0.0},
    {"mb", 1e6, 0.0},       {"gb", 1e9, 0.0},    {"tb", 1e12, 0.0},
    {"kib", 1024.0, 0.0},   {"mib", 1048576.0, 0.0},
    {"gib", 1073741824.0, 0.0}, {"tib", 1099511627776.0, 0.0},
};

const unit_def pressure_units[] = {
    {"pa", 1.0, 0.0},       {"kpa", 1000.0, 0.0},
    {"mpa", 1e6, 0.0},      {"bar", 1e5, 0.0},
    {"atm", 101325.0, 0.0}, {"psi", 6894.757293168, 0.0},
    {"torr", 133.32236842105263, 0.0},
    {"mmhg", 133.322387415, 0.0},
};

const unit_def energy_units[] = {
    {"j", 1.0, 0.0},       {"kj", 1000.0, 0.0},
    {"cal", 4.184, 0.0},   {"kcal", 4184.0, 0.0},
    {"wh", 3600.0, 0.0},   {"kwh", 3.6e6, 0.0},
    {"btu", 1055.05585262, 0.0},
    {"ev", 1.602176634e-19, 0.0},
};

const unit_def power_units[] = {
    {"w", 1.0, 0.0},
    {"kw", 1000.0, 0.0},
    {"hp", 745.6998715822702, 0.0},
    {"ps", 735.49875, 0.0},
};

const unit_def angle_units[] = {
    {"deg", pi / 180.0, 0.0},
    {"rad", 1.0, 0.0},
    {"grad", pi / 200.0, 0.0},
    {"turn", 2.0 * pi, 0.0},
};

const unit_def frequency_units[] = {
    {"hz", 1.0, 0.0},   {"khz", 1e3, 0.0}, {"mhz", 1e6, 0.0},
    {"ghz", 1e9, 0.0},  {"rpm", 1.0 / 60.0, 0.0},
};

const category_def categories[] = {
    {"length", length_units,
     sizeof(length_units) / sizeof(length_units[0])},
    {"mass", mass_units, sizeof(mass_units) / sizeof(mass_units[0])},
    {"temperature", temperature_units,
     sizeof(temperature_units) / sizeof(temperature_units[0])},
    {"area", area_units, sizeof(area_units) / sizeof(area_units[0])},
    {"volume", volume_units,
     sizeof(volume_units) / sizeof(volume_units[0])},
    {"speed", speed_units, sizeof(speed_units) / sizeof(speed_units[0])},
    {"time", time_units, sizeof(time_units) / sizeof(time_units[0])},
    {"data", data_units, sizeof(data_units) / sizeof(data_units[0])},
    {"pressure", pressure_units,
     sizeof(pressure_units) / sizeof(pressure_units[0])},
    {"energy", energy_units, sizeof(energy_units) / sizeof(energy_units[0])},
    {"power", power_units, sizeof(power_units) / sizeof(power_units[0])},
    {"angle", angle_units, sizeof(angle_units) / sizeof(angle_units[0])},
    {"frequency", frequency_units,
     sizeof(frequency_units) / sizeof(frequency_units[0])},
};

struct alias_def {
    const char* alias;
    const char* name;
};

// long forms and spelling variants. the canonical short name always wins, so
// an alias never shadows a unit that is already defined.
const alias_def aliases[] = {
    {"meter", "m"},          {"meters", "m"},
    {"metre", "m"},          {"metres", "m"},
    {"millimeter", "mm"},    {"millimeters", "mm"},
    {"millimetre", "mm"},    {"millimetres", "mm"},
    {"centimeter", "cm"},    {"centimeters", "cm"},
    {"centimetre", "cm"},    {"centimetres", "cm"},
    {"kilometer", "km"},     {"kilometers", "km"},
    {"kilometre", "km"},     {"kilometres", "km"},
    {"inch", "in"},          {"inches", "in"},
    {"foot", "ft"},          {"feet", "ft"},
    {"yard", "yd"},          {"yards", "yd"},
    {"mile", "mi"},          {"miles", "mi"},
    {"nauticalmile", "nmi"}, {"nauticalmiles", "nmi"},
    {"astronomicalunit", "au"},
    {"lightyear", "ly"},     {"lightyears", "ly"},
    {"milligram", "mg"},     {"milligrams", "mg"},
    {"gram", "g"},           {"grams", "g"},
    {"kilogram", "kg"},      {"kilograms", "kg"},
    {"tonne", "t"},          {"tonnes", "t"},
    {"ounce", "oz"},         {"ounces", "oz"},
    {"pound", "lb"},         {"pounds", "lb"},
    {"stone", "st"},         {"stones", "st"},
    {"celsius", "c"},        {"centigrade", "c"},
    {"fahrenheit", "f"},     {"kelvin", "k"},
    {"squaremillimeter", "mm2"}, {"squaremillimeters", "mm2"},
    {"squarecentimeter", "cm2"}, {"squarecentimeters", "cm2"},
    {"squaremeter", "m2"},   {"squaremeters", "m2"},
    {"squarekilometer", "km2"}, {"squarekilometers", "km2"},
    {"hectare", "ha"},       {"hectares", "ha"},
    {"acre", "acre"},        {"acres", "acre"},
    {"squareinch", "in2"},   {"squareinches", "in2"},
    {"squarefoot", "ft2"},   {"squarefeet", "ft2"},
    {"squaremile", "mi2"},   {"squaremiles", "mi2"},
    {"milliliter", "ml"},    {"milliliters", "ml"},
    {"millilitre", "ml"},    {"millilitres", "ml"},
    {"liter", "l"},          {"liters", "l"},
    {"litre", "l"},          {"litres", "l"},
    {"cubicmeter", "m3"},    {"cubicmeters", "m3"},
    {"cubiccentimeter", "cm3"}, {"cubiccentimeters", "cm3"},
    {"gallon", "gal"},       {"gallons", "gal"},
    {"quart", "qt"},         {"quarts", "qt"},
    {"pint", "pt"},          {"pints", "pt"},
    {"cup", "cup"},          {"cups", "cup"},
    {"fluidounce", "floz"},  {"fluidounces", "floz"},
    {"tablespoon", "tbsp"},  {"tablespoons", "tbsp"},
    {"teaspoon", "tsp"},     {"teaspoons", "tsp"},
    {"kmh", "kmh"},          {"kph", "kmh"},
    {"kilometersperhour", "kmh"}, {"kilometresperhour", "kmh"},
    {"milesperhour", "mph"}, {"knot", "knot"},  {"knots", "knot"},
    {"feetpersecond", "fps"},
    {"millisecond", "ms"},   {"milliseconds", "ms"},
    {"second", "s"},         {"seconds", "s"},
    {"sec", "s"},            {"secs", "s"},
    {"minute", "min"},       {"minutes", "min"},
    {"hour", "h"},           {"hours", "h"},
    {"hr", "h"},             {"hrs", "h"},
    {"day", "d"},            {"days", "d"},
    {"week", "week"},        {"weeks", "week"},
    {"bits", "bit"},         {"byte", "byte"},  {"bytes", "byte"},
    {"kilobyte", "kb"},      {"kilobytes", "kb"},
    {"megabyte", "mb"},      {"megabytes", "mb"},
    {"gigabyte", "gb"},      {"gigabytes", "gb"},
    {"terabyte", "tb"},      {"terabytes", "tb"},
    {"kibibyte", "kib"},     {"kibibytes", "kib"},
    {"mebibyte", "mib"},     {"mebibytes", "mib"},
    {"gibibyte", "gib"},     {"gibibytes", "gib"},
    {"tebibyte", "tib"},     {"tebibytes", "tib"},
    {"pascal", "pa"},        {"pascals", "pa"},
    {"kilopascal", "kpa"},   {"kilopascals", "kpa"},
    {"megapascal", "mpa"},   {"megapascals", "mpa"},
    {"bars", "bar"},         {"atmosphere", "atm"},
    {"atmospheres", "atm"},
    {"joule", "j"},          {"joules", "j"},
    {"kilojoule", "kj"},     {"kilojoules", "kj"},
    {"calorie", "cal"},      {"calories", "cal"},
    {"kilocalorie", "kcal"}, {"kilocalories", "kcal"},
    {"watthour", "wh"},      {"watthours", "wh"},
    {"kilowatthour", "kwh"}, {"kilowatthours", "kwh"},
    {"btus", "btu"},
    {"electronvolt", "ev"},  {"electronvolts", "ev"},
    {"watt", "w"},           {"watts", "w"},
    {"kilowatt", "kw"},      {"kilowatts", "kw"},
    {"horsepower", "hp"},
    {"degree", "deg"},       {"degrees", "deg"},
    {"radian", "rad"},       {"radians", "rad"},
    {"gradian", "grad"},     {"gradians", "grad"},
    {"turn", "turn"},        {"turns", "turn"},
    {"revolution", "turn"},  {"revolutions", "turn"},
    {"hertz", "hz"},         {"kilohertz", "khz"},
    {"megahertz", "mhz"},    {"gigahertz", "ghz"},
};

// lowercases and drops spaces, underscores and hyphens so "nautical mile",
// "nautical_mile" and "nauticalmile" all reach the same entry.
std::string key_of(const std::string& source) {
    std::string out;
    out.reserve(source.size());
    for (char c : source) {
        if (c == ' ' || c == '_' || c == '-') {
            continue;
        }
        out.push_back(static_cast<char>(
            std::tolower(static_cast<unsigned char>(c))));
    }
    return out;
}

const unit_def* find_unit(const category_def& category,
                          const std::string& name) {
    for (std::size_t i = 0; i < category.count; ++i) {
        if (name == category.units[i].name) {
            return &category.units[i];
        }
    }
    return nullptr;
}

const category_def* find_category(const std::string& name) {
    for (const category_def& category : categories) {
        if (name == category.name) {
            return &category;
        }
    }
    return nullptr;
}

std::string canonical_name(const std::string& key) {
    for (const category_def& category : categories) {
        for (std::size_t i = 0; i < category.count; ++i) {
            if (key == category.units[i].name) {
                return key;
            }
        }
    }
    for (const alias_def& entry : aliases) {
        if (key == entry.alias) {
            return entry.name;
        }
    }
    return std::string();
}

bool lookup(const std::string& source, const category_def*& category,
            const unit_def*& unit) {
    const std::string key = key_of(source);
    const std::string name = canonical_name(key);
    if (name.empty()) {
        return false;
    }
    for (const category_def& item : categories) {
        const unit_def* found = find_unit(item, name);
        if (found != nullptr) {
            category = &item;
            unit = found;
            return true;
        }
    }
    return false;
}

void require(const std::string& source, const category_def*& category,
             const unit_def*& unit, native_context& ctx, const char* what) {
    if (!lookup(source, category, unit)) {
        throw vm_error(std::string(what) + ": unknown unit: " + source,
                       ctx.pc);
    }
}

value n_convert(native_context& ctx, const value* args, std::size_t) {
    const double value = want_real(ctx, args[0], "units_convert");
    const std::string from = want_text(ctx, args[1], "units_convert");
    const std::string to = want_text(ctx, args[2], "units_convert");

    const category_def* from_category = nullptr;
    const unit_def* from_unit = nullptr;
    const category_def* to_category = nullptr;
    const unit_def* to_unit = nullptr;
    require(from, from_category, from_unit, ctx, "units_convert");
    require(to, to_category, to_unit, ctx, "units_convert");
    if (from_category != to_category) {
        throw vm_error(std::string("units_convert: ") + from_unit->name +
                           " and " + to_unit->name +
                           " measure different things",
                       ctx.pc);
    }
    const double base = value * from_unit->factor + from_unit->offset;
    return real(ctx, (base - to_unit->offset) / to_unit->factor);
}

value n_categories(native_context& ctx, const value*, std::size_t) {
    std::vector<std::string> names;
    names.reserve(sizeof(categories) / sizeof(categories[0]));
    for (const category_def& category : categories) {
        names.push_back(category.name);
    }
    return list_of_text(ctx, names);
}

value n_names(native_context& ctx, const value* args, std::size_t) {
    const std::string source = want_text(ctx, args[0], "units_names");
    const category_def* category = find_category(key_of(source));
    if (category == nullptr) {
        throw vm_error("units_names: unknown category: " + source, ctx.pc);
    }
    std::vector<std::string> names;
    names.reserve(category->count);
    for (std::size_t i = 0; i < category->count; ++i) {
        names.push_back(category->units[i].name);
    }
    return list_of_text(ctx, names);
}

value n_category(native_context& ctx, const value* args, std::size_t) {
    const std::string source = want_text(ctx, args[0], "units_category");
    const category_def* category = nullptr;
    const unit_def* unit = nullptr;
    if (!lookup(source, category, unit)) {
        return null_value;
    }
    return text(ctx, category->name);
}

value n_compatible(native_context& ctx, const value* args, std::size_t) {
    const std::string from = want_text(ctx, args[0], "units_compatible");
    const std::string to = want_text(ctx, args[1], "units_compatible");
    const category_def* from_category = nullptr;
    const unit_def* from_unit = nullptr;
    const category_def* to_category = nullptr;
    const unit_def* to_unit = nullptr;
    if (!lookup(from, from_category, from_unit) ||
        !lookup(to, to_category, to_unit)) {
        return make_int(0);
    }
    return make_int(from_category == to_category ? 1 : 0);
}

value n_describe(native_context& ctx, const value* args, std::size_t) {
    const std::string source = want_text(ctx, args[0], "units_describe");
    const category_def* category = nullptr;
    const unit_def* unit = nullptr;
    require(source, category, unit, ctx, "units_describe");
    object_header* out = ctx.h.alloc_map();
    set_text(ctx, out, "name", text(ctx, unit->name));
    set_text(ctx, out, "category", text(ctx, category->name));
    set_text(ctx, out, "factor", real(ctx, unit->factor));
    set_text(ctx, out, "offset", real(ctx, unit->offset));
    return make_obj(out);
}

value n_convert_all(native_context& ctx, const value* args, std::size_t) {
    const double value = want_real(ctx, args[0], "units_convert_all");
    const std::string from = want_text(ctx, args[1], "units_convert_all");
    const category_def* category = nullptr;
    const unit_def* unit = nullptr;
    require(from, category, unit, ctx, "units_convert_all");
    const double base = value * unit->factor + unit->offset;
    object_header* out = ctx.h.alloc_map();
    for (std::size_t i = 0; i < category->count; ++i) {
        const unit_def& target = category->units[i];
        set_text(ctx, out, target.name,
                 real(ctx, (base - target.offset) / target.factor));
    }
    return make_obj(out);
}

} // namespace

const native_entry units_native_table[] = {
    {"units_convert", 3, n_convert},
    {"units_convert_all", 2, n_convert_all},
    {"units_categories", 0, n_categories},
    {"units_names", 1, n_names},
    {"units_category", 1, n_category},
    {"units_compatible", 2, n_compatible},
    {"units_describe", 1, n_describe},
};

const std::size_t units_native_count =
    sizeof(units_native_table) / sizeof(units_native_table[0]);

} // namespace virex
