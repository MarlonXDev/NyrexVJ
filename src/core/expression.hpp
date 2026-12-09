#pragma once

#include <string>
#include <string_view>

namespace nvj::expr {

bool evaluate(std::string_view text, double& result, std::string* error = nullptr);
bool isPlainNumber(std::string_view text);
std::string formatNumber(double value);

}
