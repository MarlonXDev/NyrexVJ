#include "check.hpp"
#include "core/expression.hpp"

#include <cmath>
#include <string>

namespace {

double eval(const std::string& text) {
    double value = -12345.0;
    std::string error;
    CHECK(nvj::expr::evaluate(text, value, &error));
    return value;
}

bool fails(const std::string& text) {
    double value = 0.0;
    std::string error;
    const bool ok = nvj::expr::evaluate(text, value, &error);
    return !ok && !error.empty();
}

bool near(double a, double b) {
    return std::fabs(a - b) < 1e-9;
}

}

int main() {
    CHECK(near(eval("-1920/4"), -480.0));
    CHECK(near(eval("1 + 2 * 3"), 7.0));
    CHECK(near(eval("(1 + 2) * 3"), 9.0));
    CHECK(near(eval("2^3^2"), 512.0));
    CHECK(near(eval("-2^2"), 4.0));
    CHECK(near(eval("10 % 4"), 2.0));
    CHECK(near(eval("sin(pi/2)"), 1.0));
    CHECK(near(eval("cos(0)"), 1.0));
    CHECK(near(eval("tan(0)"), 0.0));
    CHECK(near(eval("abs(-3.5)"), 3.5));
    CHECK(near(eval("sqrt(16)"), 4.0));
    CHECK(near(eval("min(3, 1, 2)"), 1.0));
    CHECK(near(eval("max(3; 7)"), 7.0));
    CHECK(near(eval("clamp(5, 0, 1)"), 1.0));
    CHECK(near(eval("pow(2, 10)"), 1024.0));
    CHECK(near(eval("tau/2"), 3.14159265358979323846));
    CHECK(near(eval("PI"), 3.14159265358979323846));
    CHECK(near(eval("0,5 * 4"), 2.0));
    CHECK(near(eval("1.5e2"), 150.0));
    CHECK(near(eval("  42  "), 42.0));
    CHECK(near(eval("round(2.6) + floor(2.6) + ceil(2.1)"), 8.0));
    CHECK(near(eval("max(1,5, 2)"), 5.0));
    CHECK(fails(""));
    CHECK(fails("1/0"));
    CHECK(fails("2 +"));
    CHECK(fails("(1 + 2"));
    CHECK(fails("foo(1)"));
    CHECK(fails("sqrt(-1)"));
    CHECK(fails("sin(1, 2)"));
    CHECK(fails("1 2"));
    CHECK(fails(std::string(300, '1')));
    CHECK(fails(std::string(200, '(') + "1" + std::string(200, ')')));
    CHECK(fails("pow(10, 400)"));
    CHECK(nvj::expr::isPlainNumber("12.5"));
    CHECK(nvj::expr::isPlainNumber(" -3 "));
    CHECK(!nvj::expr::isPlainNumber("1/2"));
    CHECK(!nvj::expr::isPlainNumber("pi"));
    CHECK(!nvj::expr::isPlainNumber("-"));
    CHECK(nvj::expr::formatNumber(-480.0) == "-480");
    CHECK(nvj::expr::formatNumber(0.25) == "0.25");
    return testing::finish();
}
