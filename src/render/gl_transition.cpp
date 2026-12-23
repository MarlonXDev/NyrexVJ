#include "render/gl_transition.hpp"

#include "core/utf.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <optional>

namespace nvj {

namespace {

constexpr size_t kMaxInfoText = 400;
constexpr size_t kMaxTagText = 32;
constexpr size_t kMaxUniforms = 64;
constexpr int kMaxExpressionDepth = 16;

bool wordChar(char c) {
    return std::isalnum(static_cast<unsigned char>(c)) || c == '_';
}

std::string lowered(std::string text) {
    std::transform(text.begin(), text.end(), text.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return text;
}

std::string trimmed(const std::string& text) {
    size_t begin = 0;
    size_t end = text.size();
    while (begin < end && std::isspace(static_cast<unsigned char>(text[begin]))) {
        ++begin;
    }
    while (end > begin && std::isspace(static_cast<unsigned char>(text[end - 1]))) {
        --end;
    }
    return text.substr(begin, end - begin);
}

std::string codeOnly(const std::string& text) {
    std::string out;
    out.reserve(text.size());
    size_t i = 0;
    while (i < text.size()) {
        if (text.compare(i, 2, "//") == 0) {
            while (i < text.size() && text[i] != '\n') {
                ++i;
            }
        } else if (text.compare(i, 2, "/*") == 0) {
            i += 2;
            while (i < text.size() && text.compare(i, 2, "*/") != 0) {
                if (text[i] == '\n') {
                    out.push_back('\n');
                }
                ++i;
            }
            i = std::min(i + 2, text.size());
            out.push_back(' ');
        } else {
            out.push_back(text[i]);
            ++i;
        }
    }
    return out;
}

bool hasWord(const std::string& text, const std::string& word) {
    size_t at = 0;
    while ((at = text.find(word, at)) != std::string::npos) {
        const size_t end = at + word.size();
        if ((at == 0 || !wordChar(text[at - 1])) && (end >= text.size() || !wordChar(text[end]))) {
            return true;
        }
        at = end;
    }
    return false;
}

bool definesFunction(const std::string& code, const std::string& returns, const std::string& name) {
    size_t at = 0;
    while ((at = code.find(name, at)) != std::string::npos) {
        const size_t end = at + name.size();
        const bool alone = (at == 0 || !wordChar(code[at - 1])) && (end >= code.size() || !wordChar(code[end]));
        size_t open = end;
        while (open < code.size() && std::isspace(static_cast<unsigned char>(code[open]))) {
            ++open;
        }
        if (alone && open < code.size() && code[open] == '(') {
            size_t back = at;
            while (back > 0 && std::isspace(static_cast<unsigned char>(code[back - 1]))) {
                --back;
            }
            if (back >= returns.size() && code.compare(back - returns.size(), returns.size(), returns) == 0 && (back == returns.size() || !wordChar(code[back - returns.size() - 1]))) {
                return true;
            }
        }
        at = end;
    }
    return false;
}

class Expression {
public:
    explicit Expression(const std::string& text) : text_(text) {}

    std::optional<std::vector<double>> read() {
        std::vector<double> value;
        if (!sum(value, 0)) {
            return std::nullopt;
        }
        skip();
        if (at_ < text_.size() && text_[at_] != ';' && text_[at_] != ',' && text_[at_] != '/') {
            return std::nullopt;
        }
        for (const double part : value) {
            if (!std::isfinite(part) || std::fabs(part) > 1.0e6) {
                return std::nullopt;
            }
        }
        return value;
    }

private:
    void skip() {
        while (at_ < text_.size() && std::isspace(static_cast<unsigned char>(text_[at_]))) {
            ++at_;
        }
    }

    bool sum(std::vector<double>& value, int depth) {
        if (depth > kMaxExpressionDepth || !product(value, depth)) {
            return false;
        }
        while (true) {
            skip();
            if (at_ >= text_.size() || (text_[at_] != '+' && text_[at_] != '-')) {
                return true;
            }
            const double sign = text_[at_++] == '+' ? 1.0 : -1.0;
            std::vector<double> other;
            if (!product(other, depth) || !join(value, other, [sign](double a, double b) { return a + sign * b; })) {
                return false;
            }
        }
    }

    bool product(std::vector<double>& value, int depth) {
        if (!factor(value, depth)) {
            return false;
        }
        while (true) {
            skip();
            if (at_ >= text_.size() || (text_[at_] != '*' && text_[at_] != '/') || text_.compare(at_, 2, "//") == 0 || text_.compare(at_, 2, "*/") == 0) {
                return true;
            }
            const bool divide = text_[at_++] == '/';
            std::vector<double> other;
            if (!factor(other, depth) || !join(value, other, [divide](double a, double b) { return divide ? (b != 0.0 ? a / b : 0.0) : a * b; })) {
                return false;
            }
        }
    }

    template <typename Combine>
    static bool join(std::vector<double>& a, std::vector<double> b, Combine combine) {
        if (a.size() == 1 && b.size() > 1) {
            a.resize(b.size(), a[0]);
        }
        if (b.size() == 1 && a.size() > 1) {
            b.resize(a.size(), b[0]);
        }
        if (a.size() != b.size()) {
            return false;
        }
        for (size_t i = 0; i < a.size(); ++i) {
            a[i] = combine(a[i], b[i]);
        }
        return true;
    }

    bool factor(std::vector<double>& value, int depth) {
        skip();
        if (at_ >= text_.size() || depth > kMaxExpressionDepth) {
            return false;
        }
        const char c = text_[at_];
        if (c == '-' || c == '+') {
            ++at_;
            if (!factor(value, depth + 1)) {
                return false;
            }
            if (c == '-') {
                for (double& part : value) {
                    part = -part;
                }
            }
            return true;
        }
        if (c == '(') {
            ++at_;
            if (!sum(value, depth + 1)) {
                return false;
            }
            return close();
        }
        if (std::isdigit(static_cast<unsigned char>(c)) || c == '.') {
            char* end = nullptr;
            const double number = std::strtod(text_.c_str() + at_, &end);
            const size_t next = static_cast<size_t>(end - text_.c_str());
            if (next == at_) {
                return false;
            }
            at_ = next;
            if (at_ < text_.size() && (text_[at_] == 'f' || text_[at_] == 'F')) {
                ++at_;
            }
            value.assign(1, number);
            return true;
        }
        std::string word;
        while (at_ < text_.size() && wordChar(text_[at_])) {
            word.push_back(text_[at_++]);
        }
        if (word == "true" || word == "false") {
            value.assign(1, word == "true" ? 1.0 : 0.0);
            return true;
        }
        size_t parts = 0;
        if (word == "vec2" || word == "ivec2") {
            parts = 2;
        } else if (word == "vec3" || word == "ivec3") {
            parts = 3;
        } else if (word == "vec4" || word == "ivec4") {
            parts = 4;
        } else if (word == "float" || word == "int" || word == "bool") {
            parts = 1;
        } else {
            return false;
        }
        skip();
        if (at_ >= text_.size() || text_[at_] != '(') {
            return false;
        }
        ++at_;
        value.clear();
        while (true) {
            std::vector<double> part;
            if (!sum(part, depth + 1)) {
                return false;
            }
            value.insert(value.end(), part.begin(), part.end());
            skip();
            if (at_ < text_.size() && text_[at_] == ',') {
                ++at_;
                continue;
            }
            break;
        }
        if (value.size() == 1 && parts > 1) {
            value.resize(parts, value[0]);
        }
        if (value.size() != parts) {
            return false;
        }
        return close();
    }

    bool close() {
        skip();
        if (at_ >= text_.size() || text_[at_] != ')') {
            return false;
        }
        ++at_;
        return true;
    }

    const std::string& text_;
    size_t at_ = 0;
};

struct Hints {
    std::vector<double> range;
    bool color = false;
};

struct Uniform {
    std::string type;
    std::string name;
    std::vector<double> value;
    bool given = false;
    Hints hints;
};

void readHint(const std::string& comment, Hints& hints) {
    const std::string text = trimmed(comment);
    if (text.rfind("@color", 0) == 0) {
        hints.color = true;
        return;
    }
    if (text.rfind("@range(", 0) != 0) {
        return;
    }
    const size_t close = text.find(')');
    if (close == std::string::npos) {
        return;
    }
    const std::string inner = "vec" + std::to_string(1 + std::count(text.begin(), text.begin() + static_cast<std::ptrdiff_t>(close), ',')) + text.substr(6, close - 5);
    if (const auto values = Expression(inner).read(); values && values->size() >= 2) {
        hints.range = *values;
    }
}

std::optional<std::string> defaultIn(const std::string& comment) {
    const std::string text = trimmed(comment);
    if (text.empty() || text[0] != '=') {
        return std::nullopt;
    }
    return trimmed(text.substr(1));
}

struct Scan {
    std::string body;
    std::vector<Uniform> uniforms;
    std::string error;
};

size_t partsOf(const std::string& type) {
    const char last = type.empty() ? '1' : type.back();
    return last >= '2' && last <= '4' ? static_cast<size_t>(last - '0') : 1u;
}

Scan scanUniforms(const std::string& text) {
    Scan scan;
    scan.body.reserve(text.size());
    Hints hints;
    size_t i = 0;
    while (i < text.size()) {
        if (text.compare(i, 2, "//") == 0) {
            const size_t end = std::min(text.find('\n', i), text.size());
            readHint(text.substr(i + 2, end - i - 2), hints);
            scan.body.append(text, i, end - i);
            i = end;
            continue;
        }
        if (text.compare(i, 2, "/*") == 0) {
            const size_t close = text.find("*/", i + 2);
            const size_t end = close == std::string::npos ? text.size() : close + 2;
            scan.body.append(text, i, end - i);
            i = end;
            continue;
        }
        const bool uniform = text.compare(i, 7, "uniform") == 0 && (i == 0 || !wordChar(text[i - 1])) && i + 7 < text.size() && !wordChar(text[i + 7]);
        if (!uniform) {
            if (!std::isspace(static_cast<unsigned char>(text[i]))) {
                hints = Hints{};
            }
            scan.body.push_back(text[i]);
            ++i;
            continue;
        }
        i += 7;
        std::string type;
        std::vector<Uniform> found;
        std::string word;
        std::optional<std::string> last;
        bool done = false;
        const auto finishName = [&]() {
            if (word.empty()) {
                return;
            }
            if (type.empty()) {
                if (word != "lowp" && word != "mediump" && word != "highp") {
                    type = word;
                }
            } else {
                Uniform item;
                item.type = type;
                item.name = word;
                found.push_back(item);
            }
            word.clear();
        };
        while (i < text.size() && !done) {
            if (text.compare(i, 2, "/*") == 0) {
                finishName();
                const size_t close = text.find("*/", i + 2);
                const size_t end = close == std::string::npos ? text.size() : close;
                last = defaultIn(text.substr(i + 2, end - i - 2));
                if (last && !found.empty()) {
                    if (const auto value = Expression(*last).read()) {
                        found.back().value = *value;
                        found.back().given = true;
                    }
                }
                i = std::min(end + 2, text.size());
            } else if (text.compare(i, 2, "//") == 0) {
                while (i < text.size() && text[i] != '\n') {
                    ++i;
                }
            } else if (text[i] == ';') {
                finishName();
                done = true;
                ++i;
            } else if (wordChar(text[i])) {
                word.push_back(text[i]);
                ++i;
            } else if (text[i] == '=' || text[i] == '[') {
                finishName();
                const bool list = text[i] == '[';
                const size_t from = ++i;
                int depth = 0;
                while (i < text.size() && text[i] != ';' && (list ? text[i] != ']' : text[i] != ',' || depth > 0) && text.compare(i, 2, "//") != 0 && text.compare(i, 2, "/*") != 0) {
                    depth += text[i] == '(' ? 1 : (text[i] == ')' ? -1 : 0);
                    if (text[i] == '\n') {
                        scan.body.push_back('\n');
                    }
                    ++i;
                }
                if (list) {
                    (found.empty() ? type : found.back().type) += "[]";
                } else if (!found.empty()) {
                    if (const auto value = Expression(text.substr(from, i - from)).read()) {
                        found.back().value = *value;
                        found.back().given = true;
                    }
                }
            } else {
                finishName();
                if (text[i] == '\n') {
                    scan.body.push_back('\n');
                }
                ++i;
            }
        }
        size_t rest = i;
        while (rest < text.size() && text[rest] != '\n' && std::isspace(static_cast<unsigned char>(text[rest]))) {
            ++rest;
        }
        std::string trailing;
        if (text.compare(rest, 2, "//") == 0) {
            const size_t end = std::min(text.find('\n', rest), text.size());
            trailing = text.substr(rest + 2, end - rest - 2);
            i = end;
        } else if (text.compare(rest, 2, "/*") == 0) {
            const size_t close = text.find("*/", rest + 2);
            const size_t end = close == std::string::npos ? text.size() : close;
            trailing = text.substr(rest + 2, end - rest - 2);
            i = std::min(end + 2, text.size());
        }
        if (const auto shared = defaultIn(trailing)) {
            if (const auto value = Expression(*shared).read()) {
                for (Uniform& item : found) {
                    if (!item.given) {
                        item.value = *value;
                        item.given = true;
                    }
                }
            }
        }
        for (Uniform& item : found) {
            item.hints = hints;
            const size_t parts = partsOf(item.type);
            if (item.value.size() == 1 && parts > 1) {
                item.value.resize(parts, item.value[0]);
            }
            if (item.value.size() != parts) {
                item.value.assign(parts, 0.0);
            }
            scan.uniforms.push_back(item);
        }
        hints = Hints{};
        if (scan.uniforms.size() > kMaxUniforms) {
            scan.error = "The transition has more than " + std::to_string(kMaxUniforms) + " parameters";
            return scan;
        }
    }
    return scan;
}

std::string shortNumber(double value) {
    char buffer[48];
    std::snprintf(buffer, sizeof(buffer), "%.6g", value);
    return buffer;
}

std::string glslNumber(double value) {
    std::string text = shortNumber(value);
    if (text.find_first_of(".en") == std::string::npos) {
        text += ".0";
    }
    return text;
}

std::string constantOf(const Uniform& item) {
    std::string text = "const " + item.type + " " + item.name + " = ";
    if (item.type == "bool") {
        return text + (item.value[0] >= 0.5 ? "true" : "false") + ";\n";
    }
    if (item.type == "int") {
        return text + std::to_string(static_cast<long>(std::lround(item.value[0]))) + ";\n";
    }
    if (item.type == "float") {
        return text + glslNumber(item.value[0]) + ";\n";
    }
    text += item.type + "(";
    for (size_t i = 0; i < item.value.size(); ++i) {
        text += (i ? ", " : "") + (item.type[0] == 'i' ? std::to_string(static_cast<long>(std::lround(item.value[i]))) : glslNumber(item.value[i]));
    }
    return text + ");\n";
}

struct Bounds {
    double low = 0.0;
    double high = 1.0;
};

Bounds boundsFor(const Uniform& item) {
    Bounds bounds;
    double most = 0.0;
    bool negative = false;
    for (const double part : item.value) {
        most = std::max(most, std::fabs(part));
        negative = negative || part < 0.0;
    }
    const bool whole = item.type[0] == 'i';
    if (item.hints.range.size() >= 2 && item.hints.range[0] < item.hints.range[1]) {
        bounds = {item.hints.range[0], item.hints.range[1]};
    } else if (whole) {
        bounds = {negative ? -std::max(most * 2.0, 10.0) : (most >= 1.0 ? 1.0 : 0.0), std::max(most * 2.0, 10.0)};
    } else {
        const double reach = most <= 1.0 ? 1.0 : (most <= 5.0 ? 10.0 : most * 2.0);
        bounds = {negative ? -reach : 0.0, reach};
    }
    for (const double part : item.value) {
        bounds.low = std::min(bounds.low, part);
        bounds.high = std::max(bounds.high, part);
    }
    if (whole) {
        bounds.low = std::floor(bounds.low);
        bounds.high = std::ceil(bounds.high);
    }
    if (!(bounds.low < bounds.high)) {
        bounds.high = bounds.low + 1.0;
    }
    return bounds;
}

bool withinUnit(const Uniform& item) {
    return std::all_of(item.value.begin(), item.value.end(), [](double part) { return part >= 0.0 && part <= 1.0; });
}

std::string labelText(const std::string& name) {
    std::string label = spacedName(name);
    std::string clean;
    for (const char c : label) {
        if (static_cast<unsigned char>(c) >= 32 && static_cast<unsigned char>(c) < 127 && c != '"' && c != '\\') {
            clean.push_back(c);
        }
    }
    if (clean.size() > 40) {
        clean.resize(40);
    }
    return clean.empty() ? std::string("Value") : clean;
}

std::string headerValue(const std::string& line, const char* key) {
    size_t i = 0;
    while (i < line.size() && (std::isspace(static_cast<unsigned char>(line[i])) || line[i] == '/' || line[i] == '*')) {
        ++i;
    }
    const std::string wanted = key;
    if (lowered(line.substr(i, wanted.size())) != wanted) {
        return std::string();
    }
    i += wanted.size();
    while (i < line.size() && line[i] == ' ') {
        ++i;
    }
    if (i >= line.size() || line[i] != ':') {
        return std::string();
    }
    return trimmed(line.substr(i + 1));
}

const char* kWrapperHead = R"glsl(#define progress uProgress
#define texture2D texture
float nyrexRatio;
#define ratio nyrexRatio
vec4 nyrexStraight(vec4 c) {
    return c.a > 0.0001 ? vec4(c.rgb / c.a, c.a) : vec4(0.0);
}
vec4 getFromColor(vec2 uv) {
    return nyrexStraight(texture(uChannel0, uv));
}
vec4 getToColor(vec2 uv) {
    return nyrexStraight(texture(uChannel1, uv));
}
)glsl";

const char* kWrapperTail = R"glsl(    vec4 nyrexShown = transition(vUv);
    if (any(isnan(nyrexShown)) || any(isinf(nyrexShown))) {
        nyrexShown = uProgress < 0.5 ? getFromColor(vUv) : getToColor(vUv);
    }
    nyrexShown = clamp(nyrexShown, 0.0, 1.0);
    fragColor = vec4(nyrexShown.rgb * nyrexShown.a, nyrexShown.a);
}
)glsl";

}

std::string spacedName(const std::string& identifier) {
    std::string name = identifier;
    if (name.size() > 2 && name[0] == 'u' && std::isupper(static_cast<unsigned char>(name[1])) && std::islower(static_cast<unsigned char>(name[2]))) {
        name.erase(0, 1);
    }
    std::string out;
    for (size_t i = 0; i < name.size(); ++i) {
        const char c = name[i];
        if (c == '_' || c == ' ') {
            if (!out.empty() && out.back() != ' ') {
                out.push_back(' ');
            }
            continue;
        }
        const bool upper = std::isupper(static_cast<unsigned char>(c)) != 0;
        const bool afterLower = i > 0 && (std::islower(static_cast<unsigned char>(name[i - 1])) || std::isdigit(static_cast<unsigned char>(name[i - 1])));
        const bool beforeLower = i > 0 && i + 1 < name.size() && std::isupper(static_cast<unsigned char>(name[i - 1])) && std::islower(static_cast<unsigned char>(name[i + 1]));
        if (upper && (afterLower || beforeLower) && !out.empty() && out.back() != ' ') {
            out.push_back(' ');
        }
        out.push_back(c);
    }
    while (!out.empty() && out.back() == ' ') {
        out.pop_back();
    }
    if (!out.empty()) {
        out[0] = static_cast<char>(std::toupper(static_cast<unsigned char>(out[0])));
    }
    return out;
}

bool looksLikeGlTransition(const std::string& text) {
    if (text.find("transition") == std::string::npos || text.find("getToColor") == std::string::npos) {
        return false;
    }
    const std::string code = codeOnly(text);
    return definesFunction(code, "vec4", "transition") && hasWord(code, "getToColor") && !definesFunction(code, "void", "main") && !definesFunction(code, "vec4", "getToColor");
}

ShaderInfo readGlTransitionInfo(const std::string& text) {
    ShaderInfo info;
    info.format = "GL Transitions";
    size_t start = 0;
    while (start < text.size()) {
        const size_t end = std::min(text.find('\n', start), text.size());
        const std::string line = text.substr(start, std::min<size_t>(end - start, 2000));
        start = end + 1;
        if (info.credit.empty()) {
            const std::string author = headerValue(line, "author");
            info.credit = utf::cut(trimmed(author.substr(0, author.find('<'))), 120);
        }
        if (info.license.empty()) {
            info.license = utf::cut(headerValue(line, "license"), 60);
        }
        if (info.description.empty()) {
            info.description = utf::cut(headerValue(line, "description"), kMaxInfoText);
        }
        if (info.categories.empty()) {
            const std::string tags = headerValue(line, "tags");
            size_t from = 0;
            while (!tags.empty() && from <= tags.size() && info.categories.size() < kMaxGlTransitionTags) {
                const size_t comma = std::min(tags.find(',', from), tags.size());
                const std::string tag = utf::cut(trimmed(tags.substr(from, comma - from)), kMaxTagText);
                if (!tag.empty()) {
                    info.categories.push_back(tag);
                }
                from = comma + 1;
            }
        }
        const std::string still = headerValue(line, "preview");
        if (!still.empty()) {
            const double value = std::strtod(still.c_str(), nullptr);
            if (value > 0.0 && value < 1.0) {
                info.still = static_cast<float>(value);
            }
        }
    }
    return info;
}

GlTransitionResult translateGlTransition(const std::string& text) {
    GlTransitionResult result;
    result.info = readGlTransitionInfo(text);
    Scan scan = scanUniforms(text);
    if (!scan.error.empty()) {
        result.error = scan.error;
        return result;
    }
    std::string pragmas = "#pragma nyrexvj transition\n#pragma nyrexvj plain\n";
    std::string globals;
    std::string assigned;
    std::string fixedNames;
    int slots = 0;
    int count = 0;
    std::vector<std::string> taken;
    for (const Uniform& item : scan.uniforms) {
        const std::string& type = item.type;
        if (type.rfind("sampler", 0) == 0) {
            result.error = "This transition needs one more picture (" + item.name + "). NyrexVJ shows GL transitions that use the two pictures only. For a picture that sets the order use a luma matte";
            return result;
        }
        if (item.name == "progress" || item.name == "ratio" || std::find(taken.begin(), taken.end(), item.name) != taken.end()) {
            continue;
        }
        taken.push_back(item.name);
        if (item.name == "resolution" && type == "vec2") {
            globals += "vec2 resolution;\n";
            assigned += "    resolution = uRes;\n";
            continue;
        }
        const bool scalar = type == "float" || type == "int" || type == "bool";
        const bool point = type == "vec2" || type == "ivec2";
        const bool color = (type == "vec3" || type == "vec4") && withinUnit(item);
        if (!scalar && !point && !color) {
            if (type != "vec3" && type != "vec4" && type != "ivec3" && type != "ivec4") {
                result.error = "The parameter '" + item.name + "' has the type " + utf::cut(type, 24) + ", which a transition cannot have";
                return result;
            }
            globals += constantOf(item);
            continue;
        }
        const int parts = point ? 2 : (color ? 4 : 1);
        if (count >= kMaxShaderParams || slots + parts > kShaderValueCount) {
            globals += constantOf(item);
            fixedNames += (fixedNames.empty() ? "" : ", ") + item.name;
            continue;
        }
        ++count;
        slots += parts;
        std::string shown = item.name;
        const bool renamed = isReservedShaderName(shown) || shown.size() > 32 || shown.find("__") != std::string::npos || type == "ivec2" || type == "vec3" || shown[0] == '_';
        if (renamed) {
            shown = "nyrexIn" + std::to_string(count);
            globals += type + " " + item.name + ";\n";
            if (type == "vec3") {
                assigned += "    " + item.name + " = " + shown + ".rgb;\n";
            } else if (type == "ivec2") {
                assigned += "    " + item.name + " = ivec2(floor(" + shown + " + 0.5));\n";
            } else {
                assigned += "    " + item.name + " = " + shown + ";\n";
            }
        }
        pragmas += "#pragma nyrexvj param " + shown + " ";
        const std::string label = "\"" + labelText(item.name) + "\"";
        if (type == "bool") {
            pragmas += "bool " + label + (item.value[0] >= 0.5 ? " on\n" : " off\n");
            continue;
        }
        if (color) {
            pragmas += "color " + label;
            for (size_t c = 0; c < 4; ++c) {
                pragmas += " " + shortNumber(c < item.value.size() ? item.value[c] : 1.0);
            }
            pragmas += "\n";
            continue;
        }
        const Bounds bounds = boundsFor(item);
        if (point) {
            pragmas += "point " + label + " " + shortNumber(bounds.low) + " " + shortNumber(bounds.low) + " " + shortNumber(bounds.high) + " " + shortNumber(bounds.high) + " " + shortNumber(item.value[0]) + " " + shortNumber(item.value[1]) + "\n";
        } else {
            pragmas += type + " " + label + " " + shortNumber(bounds.low) + " " + shortNumber(bounds.high) + " " + shortNumber(type == "int" ? std::round(item.value[0]) : item.value[0]) + "\n";
        }
    }
    if (!fixedNames.empty()) {
        result.info.notes.push_back("A transition has room for " + std::to_string(kMaxShaderParams) + " controls. These parameters keep their default: " + fixedNames + ".");
    }
    result.text = pragmas + kWrapperHead + globals + "#line 1\n" + scan.body;
    if (result.text.back() != '\n') {
        result.text.push_back('\n');
    }
    result.text += "void main() {\n    nyrexRatio = uRes.x / max(uRes.y, 1.0);\n" + assigned + kWrapperTail;
    result.ok = true;
    return result;
}

}
