#include <algorithm>
#include <charconv>
#include <cstdint>
#include <fstream>
#include <iostream>
#include <map>
#include <optional>
#include <set>
#include <stdexcept>
#include <string>
#include <vector>

using Int = std::int64_t;
using Counts = std::uint64_t;
constexpr Int bound = 1000000000000LL;
constexpr std::size_t max_rows = 100000;
constexpr std::size_t max_cells = 1000000;

Int number(const std::string& s, Int lo, Int hi) {
    Int result = 0;
    const auto conv = std::from_chars(s.data(), s.data() + s.size(), result);
    if (conv.ec != std::errc{} || conv.ptr != s.data() + s.size() || result < lo || result > hi)
        throw std::runtime_error("invalid or out-of-range integer");
    return result;
}
std::string line(std::istream& in) {
    // Bound memory for malformed input, including giant records.
    std::string s;
    char c;
    while (in.get(c) && c != '\n') {
        if (s.size() == 512) throw std::runtime_error("line longer than 512 bytes");
        s.push_back(c);
    }
    if (!s.empty() && s.back() == '\r') s.pop_back();
    if (in.bad()) throw std::runtime_error("read failure");
    return s;
}
std::vector<std::string> split(const std::string& s) {
    std::vector<std::string> out;
    auto start = std::size_t{0};
    while (true) {
        const auto end = s.find(',', start);
        out.push_back(s.substr(start, end == std::string::npos ? end : end - start));
        if (end == std::string::npos) return out;
        start = end + 1;
    }
}
bool valid_cycle(const std::string& s) {
    return !s.empty() && s.size() <= 48 &&
        std::all_of(s.begin(), s.end(), [](char c) {
            return (c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z') ||
                   (c >= 'a' && c <= 'z') || c == '_' || c == '-';
        });
}
struct Pair { std::optional<Int> up, down; };
using Bench = std::map<std::string, std::map<Int, Pair>>;
struct Range {
    std::optional<Int> low, high;
    Counts n = 0;
    void add(std::optional<Int> v) {
        if (!v) return;
        low = low ? std::min(*low, *v) : *v;
        high = high ? std::max(*high, *v) : *v;
        ++n;
    }
    std::optional<Int> span() const {
        if (n < 2) return std::nullopt;
        return *high - *low;
    }
};
std::string show(std::optional<Int> v) { return v ? std::to_string(*v) : "NA"; }
Bench load(const char* path, std::set<Int>& levels) {
    std::ifstream in(path, std::ios::binary);
    if (!in) throw std::runtime_error("cannot open sweeps CSV");
    if (line(in) != "cycle,direction,setpoint,reading")
        throw std::runtime_error("expected header cycle,direction,setpoint,reading");
    Bench bench;
    std::size_t row = 1;
    while (in.peek() != EOF) {
        ++row;
        if (row > max_rows + 1) throw std::runtime_error("too many observations");
        try {
            const auto cols = split(line(in));
            if (cols.size() != 4 || !valid_cycle(cols[0]) || (cols[1] != "up" && cols[1] != "down"))
                throw std::runtime_error("expected cycle ID, up/down, setpoint, reading");
            const Int target = number(cols[2], -bound, bound);
            const Int value = number(cols[3], -bound, bound);
            auto& pair = bench[cols[0]][target];
            auto& sample = cols[1] == "up" ? pair.up : pair.down;
            if (sample) throw std::runtime_error("duplicate cycle/direction/setpoint");
            sample = value;
            levels.insert(target);
        } catch (const std::runtime_error& e) {
            throw std::runtime_error("line " + std::to_string(row) + ": " + e.what());
        }
    }
    if (in.bad()) throw std::runtime_error("read failure");
    if (bench.empty()) throw std::runtime_error("no observations");
    if (bench.size() > max_cells / levels.size())
        throw std::runtime_error("cycle × setpoint coverage grid exceeds 1000000");
    return bench;
}
int audit(const Bench& bench, const std::set<Int>& levels, Int hysteresis, Int repeatability, Counts minimum) {
    bool failed = false;
    std::cout << "setpoint,up_n,down_n,paired_n,max_abs_hysteresis,worst_cycle,up_span,down_span,missing_up,missing_down,status\n";
    for (const Int target : levels) {
        Range rising, falling;
        Counts paired = 0;
        std::optional<Int> max_gap;
        std::string worst = "NA", missing_up, missing_down, flags;
        for (const auto& entry : bench) {
            const auto it = entry.second.find(target);
            const Pair p = it == entry.second.end() ? Pair{} : it->second;
            rising.add(p.up);
            falling.add(p.down);
            if (!p.up) missing_up += (missing_up.empty() ? "" : ";") + entry.first;
            if (!p.down) missing_down += (missing_down.empty() ? "" : ";") + entry.first;
            if (p.up && p.down) {
                ++paired;
                const Int gap = *p.up >= *p.down ? *p.up - *p.down : *p.down - *p.up;
                if (!max_gap || gap > *max_gap) {
                    max_gap = gap;
                    worst = entry.first;
                }
            }
        }
        const auto flag = [&](const std::string& s) {
            if (!flags.empty()) flags += ';';
            flags += s;
            failed = true;
        };
        const auto up_span = rising.span(), down_span = falling.span();
        if (paired < minimum) flag("INSUFFICIENT_PAIRS");
        if (!missing_up.empty() || !missing_down.empty()) flag("MISSING_SWEEPS");
        if (max_gap && *max_gap > hysteresis) flag("HYSTERESIS");
        if (up_span && *up_span > repeatability) flag("UP_REPEATABILITY");
        if (down_span && *down_span > repeatability) flag("DOWN_REPEATABILITY");
        std::cout << target << ',' << rising.n << ',' << falling.n << ',' << paired << ','
                  << show(max_gap) << ',' << worst << ',' << show(up_span) << ',' << show(down_span)
                  << ',' << missing_up << ',' << missing_down << ',' << (flags.empty() ? "PASS" : flags) << '\n';
    }
    if (!std::cout) throw std::runtime_error("output failure");
    return failed ? 1 : 0;
}
int main(int argc, char** argv) {
    if (argc == 2 && std::string(argv[1]) == "--help") {
        std::cout << "Usage: gauge-cycle-audit SWEEPS.csv HYST_LIMIT REPEAT_LIMIT MIN_PAIRS\n";
        return 0;
    }
    if (argc != 5) {
        std::cerr << "Usage: gauge-cycle-audit SWEEPS.csv HYST_LIMIT REPEAT_LIMIT MIN_PAIRS\n";
        return 2;
    }
    try {
        const auto hysteresis = number(argv[2], 0, 2 * bound);
        const auto repeatability = number(argv[3], 0, 2 * bound);
        const auto minimum = static_cast<Counts>(number(argv[4], 2, static_cast<Int>(max_rows)));
        std::set<Int> levels;
        const auto bench = load(argv[1], levels);
        return audit(bench, levels, hysteresis, repeatability, minimum);
    } catch (const std::runtime_error& e) {
        std::cerr << "gauge-cycle-audit: " << e.what() << '\n';
        return 2;
    }
}
