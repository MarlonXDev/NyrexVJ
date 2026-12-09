#include "core/expression.hpp"

#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <vector>

namespace nvj::expr {

namespace {

constexpr int kMaxDepth = 64;
constexpr size_t kMaxLength = 256;

class Parser {
public:
    explicit Parser(std::string_view text) : text_(text) {}

    bool run(double& out, std::string& error) {
        skip();
        if (!parseSum(out, 0)) {
            error = error_.empty() ? "Could not read the formula" : error_;
            return false;
        }
        skip();
        if (pos_ != text_.size()) {
            error = "Unexpected text in the formula";
            return false;
        }
        if (!std::isfinite(out)) {
            error = "The result is not a finite number";
            return false;
        }
        return true;
    }

private:
    void skip() {
        while (pos_ < text_.size() && std::isspace(static_cast<unsigned char>(text_[pos_]))) {
            ++pos_;
        }
    }

    bool eat(char c) {
        skip();
        if (pos_ < text_.size() && text_[pos_] == c) {
            ++pos_;
            return true;
        }
        return false;
    }

    bool parseSum(double& out, int depth) {
        if (depth > kMaxDepth) {
            error_ = "The formula is nested too deep";
            return false;
        }
        if (!parseProduct(out, depth + 1)) {
            return false;
        }
        while (true) {
            if (eat('+')) {
                double right = 0.0;
                if (!parseProduct(right, depth + 1)) {
                    return false;
                }
                out += right;
            } else if (eat('-')) {
                double right = 0.0;
                if (!parseProduct(right, depth + 1)) {
                    return false;
                }
                out -= right;
            } else {
                return true;
            }
        }
    }

    bool parseProduct(double& out, int depth) {
        if (!parsePower(out, depth + 1)) {
            return false;
        }
        while (true) {
            if (eat('*')) {
                double right = 0.0;
                if (!parsePower(right, depth + 1)) {
                    return false;
                }
                out *= right;
            } else if (eat('/')) {
                double right = 0.0;
                if (!parsePower(right, depth + 1)) {
                    return false;
                }
                if (right == 0.0) {
                    error_ = "Division by zero";
                    return false;
                }
                out /= right;
            } else if (eat('%')) {
                double right = 0.0;
                if (!parsePower(right, depth + 1)) {
                    return false;
                }
                if (right == 0.0) {
                    error_ = "Division by zero";
                    return false;
                }
                out = std::fmod(out, right);
            } else {
                return true;
            }
        }
    }

    bool parsePower(double& out, int depth) {
        if (!parseUnary(out, depth + 1)) {
            return false;
        }
        if (eat('^')) {
            double exponent = 0.0;
            if (!parsePower(exponent, depth + 1)) {
                return false;
            }
            out = std::pow(out, exponent);
        }
        return true;
    }

    bool parseUnary(double& out, int depth) {
        if (depth > kMaxDepth) {
            error_ = "The formula is nested too deep";
            return false;
        }
        if (eat('-')) {
            if (!parseUnary(out, depth + 1)) {
                return false;
            }
            out = -out;
            return true;
        }
        if (eat('+')) {
            return parseUnary(out, depth + 1);
        }
        return parseAtom(out, depth + 1);
    }

    bool parseNumber(double& out) {
        skip();
        const size_t start = pos_;
        std::string digits;
        bool point = false;
        while (pos_ < text_.size()) {
            const char c = text_[pos_];
            if (std::isdigit(static_cast<unsigned char>(c))) {
                digits.push_back(c);
            } else if ((c == '.' || (c == ',' && args_ == 0)) && !point) {
                point = true;
                digits.push_back('.');
            } else {
                break;
            }
            ++pos_;
        }
        if (pos_ < text_.size() && (text_[pos_] == 'e' || text_[pos_] == 'E') && pos_ > start) {
            size_t look = pos_ + 1;
            if (look < text_.size() && (text_[look] == '+' || text_[look] == '-')) {
                ++look;
            }
            if (look < text_.size() && std::isdigit(static_cast<unsigned char>(text_[look]))) {
                digits.append(text_.substr(pos_, look - pos_));
                pos_ = look;
                while (pos_ < text_.size() && std::isdigit(static_cast<unsigned char>(text_[pos_]))) {
                    digits.push_back(text_[pos_++]);
                }
            }
        }
        if (digits.empty() || digits == ".") {
            pos_ = start;
            return false;
        }
        out = std::strtod(digits.c_str(), nullptr);
        return true;
    }

    bool parseArguments(std::vector<double>& values, int depth) {
        if (!eat('(')) {
            error_ = "A function needs brackets";
            return false;
        }
        ++args_;
        if (eat(')')) {
            --args_;
            return true;
        }
        while (true) {
            double value = 0.0;
            if (!parseSum(value, depth + 1)) {
                --args_;
                return false;
            }
            values.push_back(value);
            if (eat(',') || eat(';')) {
                continue;
            }
            if (eat(')')) {
                --args_;
                return true;
            }
            --args_;
            error_ = "A closing bracket is missing";
            return false;
        }
    }

    bool parseAtom(double& out, int depth) {
        skip();
        if (eat('(')) {
            const int saved = args_;
            args_ = 0;
            const bool ok = parseSum(out, depth + 1);
            args_ = saved;
            if (!ok) {
                return false;
            }
            if (!eat(')')) {
                error_ = "A closing bracket is missing";
                return false;
            }
            return true;
        }
        if (pos_ < text_.size() && std::isalpha(static_cast<unsigned char>(text_[pos_]))) {
            std::string name;
            while (pos_ < text_.size() && std::isalnum(static_cast<unsigned char>(text_[pos_]))) {
                name.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(text_[pos_]))));
                ++pos_;
            }
            if (name == "pi") {
                out = 3.14159265358979323846;
                return true;
            }
            if (name == "tau") {
                out = 6.28318530717958647692;
                return true;
            }
            if (name == "e") {
                out = 2.71828182845904523536;
                return true;
            }
            std::vector<double> values;
            if (!parseArguments(values, depth + 1)) {
                return false;
            }
            const auto need = [&](size_t count) {
                if (values.size() != count) {
                    error_ = "Wrong number of values for " + name;
                    return false;
                }
                return true;
            };
            if (name == "sin" && need(1)) {
                out = std::sin(values[0]);
            } else if (name == "cos" && need(1)) {
                out = std::cos(values[0]);
            } else if (name == "tan" && need(1)) {
                out = std::tan(values[0]);
            } else if (name == "abs" && need(1)) {
                out = std::fabs(values[0]);
            } else if (name == "sqrt" && need(1)) {
                if (values[0] < 0.0) {
                    error_ = "No square root of a negative number";
                    return false;
                }
                out = std::sqrt(values[0]);
            } else if (name == "floor" && need(1)) {
                out = std::floor(values[0]);
            } else if (name == "ceil" && need(1)) {
                out = std::ceil(values[0]);
            } else if (name == "round" && need(1)) {
                out = std::round(values[0]);
            } else if (name == "pow" && need(2)) {
                out = std::pow(values[0], values[1]);
            } else if ((name == "min" || name == "max") && !values.empty()) {
                out = values[0];
                for (double value : values) {
                    out = name == "min" ? std::min(out, value) : std::max(out, value);
                }
            } else if (name == "clamp" && need(3)) {
                out = std::min(std::max(values[0], values[1]), values[2]);
            } else {
                if (error_.empty()) {
                    error_ = "Unknown function: " + name;
                }
                return false;
            }
            return true;
        }
        if (!parseNumber(out)) {
            error_ = "A number is missing";
            return false;
        }
        return true;
    }

    std::string_view text_;
    size_t pos_ = 0;
    int args_ = 0;
    std::string error_;
};

}

bool evaluate(std::string_view text, double& result, std::string* error) {
    std::string message;
    if (text.size() > kMaxLength) {
        if (error) {
            *error = "The formula is too long";
        }
        return false;
    }
    Parser parser(text);
    double value = 0.0;
    if (!parser.run(value, message)) {
        if (error) {
            *error = message;
        }
        return false;
    }
    result = value;
    return true;
}

bool isPlainNumber(std::string_view text) {
    size_t i = 0;
    while (i < text.size() && std::isspace(static_cast<unsigned char>(text[i]))) {
        ++i;
    }
    if (i < text.size() && (text[i] == '-' || text[i] == '+')) {
        ++i;
    }
    bool digit = false;
    bool point = false;
    for (; i < text.size(); ++i) {
        const char c = text[i];
        if (std::isdigit(static_cast<unsigned char>(c))) {
            digit = true;
        } else if (c == '.' && !point) {
            point = true;
        } else if (std::isspace(static_cast<unsigned char>(c))) {
            continue;
        } else {
            return false;
        }
    }
    return digit;
}

std::string formatNumber(double value) {
    char text[48];
    std::snprintf(text, sizeof(text), "%.9g", value);
    return text;
}

}
