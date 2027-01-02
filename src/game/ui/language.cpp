#include "game/ui/language.h"
#include "game/ui/french.h"
#include <cctype>
#include <utility>
#include <unordered_map>

namespace {
    using Words = std::unordered_map<std::string, std::string>;
    Language now = Language::English;
    Words known;  // what was already asked for: the same texts come back in every frame

    const Words& french() {
        static const Words w = [] {
            Words all;
            for (const auto& [from, to] : kFrench) all.emplace(from, to);
            return all;
        }();
        return w;
    }

    // 12, 3.50, 1,000
    std::string withoutNumbers(const std::string& t, std::vector<std::string>& numbers) {
        const auto isDigit = [&](size_t i) { return i < t.size() && std::isdigit(static_cast<unsigned char>(t[i])); };
        std::string r;
        for (size_t i = 0; i < t.size();) {
            if (!isDigit(i)) {
                r += t[i++];
                continue;
            }
            const size_t from = i;
            while (isDigit(i) || ((t[i] == '.' || t[i] == ',') && isDigit(i + 1))) i++;
            numbers.push_back(t.substr(from, i - from));
            r += '#';
        }
        return r;
    }
}

void speak(Language l) {
    if (std::exchange(now, l) != l) known.clear();
}

const std::string& said(const std::string& text) {
    if (now == Language::English || text.empty()) return text;
    if (const auto k = known.find(text); k != known.end()) return k->second;
    constexpr size_t kMost = 4000;  // texts with a clock in them never repeat
    if (known.size() > kMost) known.clear();
    const Words& words = french();
    std::string r = text;
    if (const auto w = words.find(text); w != words.end()) r = w->second;
    else {
        std::vector<std::string> numbers;
        const auto shape = words.find(withoutNumbers(text, numbers));
        if (!numbers.empty() && shape != words.end()) {
            r.clear();
            size_t k = 0;
            for (const char c : shape->second) c == '#' && k < numbers.size() ? r += numbers[k++] : r += c;
        }
    }
    return known.emplace(text, std::move(r)).first->second;
}
