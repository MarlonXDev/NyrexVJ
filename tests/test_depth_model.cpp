#include "check.hpp"
#include "media/depth_model.hpp"

#include <cmath>
#include <cstdint>
#include <limits>
#include <vector>

using namespace nvj::depth;

int main() {
    std::vector<float> values = {2.0f, 4.0f, 6.0f, std::numeric_limits<float>::quiet_NaN()};
    normalizeDepth(values);
    CHECK(values[0] == 0.0f && values[1] == 0.5f && values[2] == 1.0f && values[3] == 0.0f);
    std::vector<float> flat = {3.0f, 3.0f};
    normalizeDepth(flat);
    CHECK(flat[0] == 0.0f && flat[1] == 0.0f);
    std::vector<float> empty;
    normalizeDepth(empty);
    CHECK(empty.empty());

    const std::uint8_t rgba[2 * 2 * 4] = {255, 0, 0, 255, 0, 255, 0, 255, 0, 0, 255, 255, 51, 102, 153, 255};
    std::vector<float> planar;
    rgbaToPlanar(rgba, 2, 2, planar);
    CHECK(planar.size() == 12);
    CHECK(planar[0] == 0.0f && planar[8] == 1.0f);
    CHECK(std::fabs(planar[1] - 0.2f) < 1e-6f && std::fabs(planar[5] - 0.4f) < 1e-6f && std::fabs(planar[9] - 0.6f) < 1e-6f);
    CHECK(planar[2] == 1.0f && planar[6] == 0.0f && planar[10] == 0.0f);
    rgbaToPlanar(nullptr, 2, 2, planar);
    CHECK(planar.size() == 12 && planar[0] == 0.0f);

    const ModelInfo& info = modelInfo();
    CHECK(info.sha256.size() == 64);
    CHECK(info.sizeBytes > 1000000ull && info.sizeBytes < kModelFileLimit);
    CHECK(info.downloadUrl.rfind("https://github.com/", 0) == 0);
    CHECK(modelFile().filename() == info.fileName);
    std::string problem;
    CHECK(checkModelFile(modelFolder() / "does-not-exist.onnx", problem) == FileStatus::Missing);

    Estimator& estimator = Estimator::instance();
    CHECK(!estimator.enabled());
    CHECK(!estimator.wantsPicture(1000.0));
    CHECK(!estimator.submit(rgba, 2, 2, 1.0));
    std::vector<float> latest;
    std::uint64_t sequence = 0;
    CHECK(!estimator.latest(latest, sequence));
    return testing::finish();
}
