#pragma once

#include <cstddef>

namespace nvj::onnx {

enum class Kernel { Auto = 0, Generic = 1, Avx2 = 2 };

constexpr int kRowBlock = 4;
constexpr int kColumnBlock = 16;

bool avx2Supported();
void setKernel(Kernel kernel);
Kernel requestedKernel();
Kernel activeKernel();
const char* kernelName(Kernel kernel);

void gemmGeneric(const float* packed, int rows, int depth, const float* columns, int columnStride, int columnCount, const float* bias, float* out, std::size_t outStride);
void gemmAvx2(const float* packed, int rows, int depth, const float* columns, int columnStride, int columnCount, const float* bias, float* out, std::size_t outStride);

}
