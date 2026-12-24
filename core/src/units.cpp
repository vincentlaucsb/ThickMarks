#include <sstream>
#include <stdexcept>
#include <thickmarks/engine.hpp>
namespace thickmarks {
namespace {
constexpr Dimension length{1}, timeDim{0, 1}, mass{0, 0, 1}, current{0, 0, 0, 1},
    currency{0, 0, 0, 0, 1}, powerDim{2, -3, 1}, energy{2, -2, 1}, speed{1, -1}, flow{3, -1},
    voltage{2, -3, 1, -1}, charge{0, 1, 0, 1};
int bounded(int n) {
    if (n < -64 || n > 64)
        throw std::domain_error("Unit exponent exceeds 64");
    return n;
}
int half(int n) {
    if (n % 2)
        throw std::domain_error("Square root requires even unit powers");
    return n / 2;
}
std::vector<Unit> registry() {
    std::vector<Unit> v;
    auto add = [&](std::string id, std::string symbol, std::string category, Dimension d,
                   Rational factor, std::string names) {
        Unit u{id, symbol, category, d, factor, {}};
        std::istringstream stream(names);
        for (std::string word; stream >> word;)
            u.aliases.push_back(word);
        v.push_back(std::move(u));
    };
    add("deg", "deg", "Angle", {0, 0, 0, 0, 0, 1}, 1, "degree degrees");
    Rational inch(127, 5000), foot = 12 * inch, mile = 5280 * foot, pound(45359237, 100000000);
    auto linear = [&](std::string id, std::string name, std::string plural, Rational scale,
                      std::string aliases = "") {
        add(id, id, "Length", length, scale, name + " " + plural + " " + aliases);
        const auto spellings = v.back().aliases;
        for (int p : {2, 3}) {
            std::string exp = std::to_string(p), prefix = p == 2 ? "square" : "cubic";
            std::string abbreviation = p == 2 ? "sq" : "cu";
            auto names = abbreviation + id + " " + prefix + id;
            if (id == "cm" && p == 3)
                names += " cc";
            for (const auto& word : spellings)
                if (word != "'" && word != "\"")
                    names += " " + prefix + word + " " + abbreviation + word + " " + word + exp;
            add(id + exp, id + (p == 2 ? "²" : "³"), p == 2 ? "Area" : "Volume", length.scale(p),
                p == 2 ? Rational(scale * scale) : Rational(scale * scale * scale), names);
        }
    };
    linear("in", "inch", "inches", inch, "\"");
    linear("ft", "foot", "feet", foot, "'");
    linear("yd", "yard", "yards", 3 * foot);
    linear("mi", "mile", "miles", mile);
    linear("mm", "millimeter", "millimeters", Rational(1, 1000), "millimetre millimetres");
    linear("cm", "centimeter", "centimeters", Rational(1, 100), "centimetre centimetres");
    linear("m", "meter", "meters", 1, "metre metres");
    linear("km", "kilometer", "kilometers", 1000, "kilometre kilometres");
    add("acre", "ac", "Area", {2}, 43560 * foot * foot, "acres");
    const Rational liter(1, 1000);
    add("L", "L", "Volume", {3}, liter, "l liter liters litre litres");
    add("dL", "dL", "Volume", {3}, liter / 10, "dl deciliter deciliters decilitre decilitres");
    add("cL", "cL", "Volume", {3}, liter / 100, "cl centiliter centiliters centilitre centilitres");
    add("mL", "mL", "Volume", {3}, liter / 1000,
        "ml milliliter milliliters millilitre millilitres");
    const Rational gallon = 231 * inch * inch * inch;
    add("gal", "gal", "Volume", {3}, gallon, "gallon gallons usgal USgal USgallon USgallons");
    auto liquid = [&](std::string id, int perGallon, std::string names) {
        add(id, id == "floz" ? "fl oz" : id, "Volume", {3}, gallon / perGallon, names);
        auto& aliases = v.back().aliases;
        const auto count = aliases.size();
        aliases.push_back("US" + id);
        for (size_t i = 0; i < count; ++i)
            aliases.push_back("US" + aliases[i]);
    };
    liquid("qt", 4, "quart quarts qts");
    liquid("pt", 8, "pint pints pts");
    liquid("cup", 16, "cups");
    liquid("floz", 128, "FLOZ flOz FlOz fluidounce fluidounces fluidoz");
    liquid("tbsp", 256, "tablespoon tablespoons tbsps Tbsp tbs Tbs");
    liquid("tsp", 768, "teaspoon teaspoons tsps");
    add("bf", "board ft", "Volume", {3}, 144 * inch * inch * inch,
        "boardfoot boardfeet boardft bdft");
    add("s", "s", "Time", timeDim, 1, "second seconds sec secs");
    add("ms", "ms", "Time", timeDim, Rational(1, 1000), "millisecond milliseconds");
    add("min", "min", "Time", timeDim, 60, "minute minutes mins");
    add("h", "h", "Time", timeDim, 3600, "hour hours hr hrs");
    add("d", "d", "Time", timeDim, 86400, "day days");
    add("wk", "wk", "Time", timeDim, 7 * 86400, "week weeks wks");
    add("g", "g", "Mass", mass, Rational(1, 1000), "gram grams");
    add("mg", "mg", "Mass", mass, Rational(1, 1000000), "milligram milligrams");
    add("kg", "kg", "Mass", mass, 1, "kilogram kilograms");
    add("oz", "oz", "Mass", mass, pound / 16, "ounce ounces");
    add("lb", "lb", "Mass", mass, pound, "pound pounds lbs");
    add("V", "V", "Voltage", voltage, 1, "v volt volts");
    add("mV", "mV", "Voltage", voltage, Rational(1, 1000), "mv millivolt millivolts");
    add("kV", "kV", "Voltage", voltage, 1000, "kv kilovolt kilovolts");
    add("A", "A", "Current", current, 1, "a amp amps ampere amperes");
    add("mA", "mA", "Current", current, Rational(1, 1000),
        "ma milliamp milliamps milliampere milliamperes");
    add("W", "W", "Power", powerDim, 1, "w watt watts");
    add("mW", "mW", "Power", powerDim, Rational(1, 1000), "mw milliwatt milliwatts");
    add("kW", "kW", "Power", powerDim, 1000, "kw kilowatt kilowatts");
    add("MW", "MW", "Power", powerDim, 1000000, "megawatt megawatts");
    add("Wh", "Wh", "Energy", energy, 3600, "wh watthour watthours");
    add("mWh", "mWh", "Energy", energy, Rational(3600, 1000), "mwh milliwatthour milliwatthours");
    add("kWh", "kWh", "Energy", energy, 3600000, "kwh kilowatthour kilowatthours");
    add("MWh", "MWh", "Energy", energy, Rational(3600000) * 1000, "megawatthour megawatthours");
    add("Ah", "Ah", "Charge", charge, 3600, "ah amphour amphours amperehour amperehours");
    add("mAh", "mAh", "Charge", charge, Rational(3600, 1000),
        "mah milliamphour milliamphours milliamperehour milliamperehours");
    add("J", "J", "Energy", energy, 1, "j joule joules");
    add("kJ", "kJ", "Energy", energy, 1000, "kj kilojoule kilojoules");
    add("MJ", "MJ", "Energy", energy, 1000000, "megajoule megajoules");
    add("USD", "USD", "Cost", currency, 1, "usd dollar dollars");
    add("mph", "mph", "Speed", speed, mile / 3600, "");
    add("kph", "km/h", "Speed", speed, Rational(5, 18), "kmh");
    add("mps", "m/s", "Speed", speed, 1, "");
    add("fps", "ft/s", "Speed", speed, foot, "");
    add("fpm", "ft/min", "Speed", speed, foot / 60, "");
    add("ips", "in/s", "Speed", speed, inch, "");
    add("cmps", "cm/s", "Speed", speed, Rational(1, 100), "");
    // Copy the basis before appending to the registry can reallocate its storage.
    auto rates = [&](std::string id, std::string symbol, Rational scale, std::string perMin = "",
                     std::string perHour = "", std::string perSecond = "") {
        add(id + "/min", symbol + "/min", "Flow", flow, scale / 60, perMin);
        add(id + "/h", symbol + "/h", "Flow", flow, scale / 3600, perHour);
        add(id + "/s", symbol + "/s", "Flow", flow, scale, perSecond);
    };
    // Prices and flows use the exact factors already registered for their units.
    const auto count = v.size();
    for (size_t i = 0; i < count; ++i) {
        const auto& basis = v[i];
        if (basis.dim == currency || basis.dim == speed)
            continue;
        add("USD/" + basis.id, "USD/" + basis.symbol, "Unit price", currency + basis.dim.scale(-1),
            Rational(1) / basis.factor, "");
        const auto& u = v[i];
        if (u.id == "gal")
            rates(u.id, u.symbol, u.factor, "gpm GPM", "gph GPH");
        else if (u.id == "L")
            rates(u.id, u.symbol, u.factor, "lpm LPM", "lph LPH");
        else if (u.id == "ft3")
            rates(u.id, u.symbol, u.factor, "cfm CFM", "", "cfs CFS");
        else if (u.id == "mL" || u.id == "floz" || u.id == "cup" || u.id == "m3")
            rates(u.id, u.symbol, u.factor);
    }
    return v;
}
std::string choose(const Quantity& q, std::string a, std::string b = {}) {
    auto d = q.dim;
    if (d == Dimension{})
        return {};
    auto has = [&](std::string_view s) { return a == s || b == s; };
    if (d == energy) {
        if (has("h") || has("Wh") || has("kWh") || has("Ah") || has("mAh"))
            return (q.value.compare(3600000) >= 0 || q.value.compare(-3600000) <= 0) ? "kWh" : "Wh";
        return "J";
    }
    if (d == charge)
        return has("mA") ? "mAh" : "Ah";
    if (d == powerDim)
        return q.value.compare(1000) >= 0 || q.value.compare(-1000) <= 0 ? "kW" : "W";
    if (d == speed)
        return has("mi") ? "mph" : has("km") && has("h") ? "kph" : "mps";
    if (d == Dimension{2} || d == Dimension{3} || d == length) {
        for (std::string id : {"in", "ft", "yd", "mi", "mm", "cm", "km", "m"}) {
            if (has(id) || has(id + "2") || has(id + "3") || (has("ft-in") && id == "in"))
                return d == length ? id : id + std::to_string(d.length);
        }
    }
    for (auto& u : units())
        if (u.dim == d && u.factor == 1)
            return u.id;
    return {};
}
} // namespace
Dimension Dimension::scale(int n) const {
    return {bounded(length * n),  bounded(time * n),     bounded(mass * n),
            bounded(current * n), bounded(currency * n), bounded(angle * n)};
}
Dimension Dimension::operator+(Dimension b) const {
    return Dimension{length + b.length,   time + b.time,         mass + b.mass,
                     current + b.current, currency + b.currency, angle + b.angle}
        .scale(1);
}
Dimension Dimension::root() const {
    return {half(length), half(time), half(mass), half(current), half(currency), half(angle)};
}
const std::vector<Unit>& units() {
    static const auto table = registry();
    return table;
}
const Unit* unit(std::string_view name) {
    static const auto lookup = []() {
        std::map<std::string, const Unit*, std::less<>> m;
        for (auto& u : units()) {
            m[u.id] = m[u.symbol] = &u;
            for (auto& s : u.aliases)
                m[s] = &u;
        }
        return m;
    }();
    auto it = lookup.find(name);
    return it == lookup.end() ? nullptr : it->second;
}
Number Quantity::in(std::string_view id) const {
    auto u = unit(id);
    if (!u || u->dim != dim)
        throw std::domain_error("Incompatible unit");
    return value / Number(u->factor);
}
Quantity Quantity::product(const Quantity& b, bool divide) const {
    Quantity q{divide ? value / b.value : value * b.value, dim + b.dim.scale(divide ? -1 : 1)};
    if (divide && (dim == currency || q.dim == speed || q.dim == flow)) {
        auto ratio = unit(preferred + "/" + b.preferred);
        if (ratio && ratio->dim == q.dim) {
            q.preferred = ratio->id;
            return q;
        }
    }
    if (b.dim == Dimension{})
        q.preferred = preferred;
    else if (!divide && dim == Dimension{})
        q.preferred = b.preferred;
    else if (!divide && q.dim == Dimension{3} && (dim == flow || b.dim == flow)) {
        const auto& rate = dim == flow ? preferred : b.preferred;
        q.preferred = rate.substr(0, rate.find('/'));
    } else
        q.preferred = choose(q, preferred, b.preferred);
    return q;
}
Quantity Quantity::sum(const Quantity& b, bool subtract) const {
    if (dim != b.dim)
        throw std::domain_error("Cannot add or subtract different dimensions");
    Quantity q{subtract ? value - b.value : value + b.value, dim, preferred};
    if (dim == length) {
        if (preferred == "ft-in" || b.preferred == "ft-in")
            q.preferred = "ft-in";
        else if (preferred == "ft" && b.preferred == "in")
            q.preferred = "in";
    }
    return q;
}
Quantity Quantity::power(int n) const {
    Quantity q{value.power(n), dim.scale(n)};
    q.preferred = n == 1 ? preferred : choose(q, preferred);
    return q;
}
Quantity Quantity::root() const {
    Quantity q{value.root(), dim.root()};
    q.preferred = choose(q, preferred);
    return q;
}
} // namespace thickmarks
