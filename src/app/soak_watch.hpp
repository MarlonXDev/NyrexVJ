#pragma once

#include <string>

namespace nvj {

void setSoakWatchOptions(const std::string& watchSpec, const std::string& faultSpec);
const std::string& soakWatchSpec();
const std::string& soakFaultSpec();

}
