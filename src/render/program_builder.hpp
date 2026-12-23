#pragma once

#include <glad/gl.h>

#include <cstddef>
#include <cstdint>
#include <string>

namespace nvj::programs {

using Key = std::uint64_t;

bool compilesInBackground();
void limitCompilerThreads();
Key keyOf(const std::string& vertexSource, const std::string& fragmentSource);
Key prepare(const std::string& vertexSource, const std::string& fragmentSource);
bool ready(Key key);
bool take(const std::string& vertexSource, const std::string& fragmentSource, GLuint& program, std::string& error);
void advance();
void dropAll();
std::size_t pending();

}
