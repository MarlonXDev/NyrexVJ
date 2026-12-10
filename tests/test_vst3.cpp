#include "check.hpp"
#include "audio/vst3_host.hpp"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <string>
#include <vector>

using namespace nvj::audioplug;

namespace {

void testNames() {
    CHECK(vst3::isBundleName("Gain.vst3"));
    CHECK(vst3::isBundleName("GAIN.VST3"));
    CHECK(!vst3::isBundleName(".vst3"));
    CHECK(!vst3::isBundleName("Gain.clap"));
    CHECK(!vst3::isBundleName("Gain.vst3.zip"));
    const std::filesystem::path folder = std::filesystem::temp_directory_path() / "nvj-vst3-test" / "Echo.vst3";
    std::error_code ec;
    std::filesystem::create_directories(folder, ec);
    const std::filesystem::path binary = vst3::binaryPath(folder);
#if defined(_WIN32)
    CHECK(binary == folder / "Contents" / "x86_64-win" / "Echo.vst3");
#elif defined(__aarch64__)
    CHECK(binary == folder / "Contents" / "aarch64-linux" / "Echo.so");
#else
    CHECK(binary == folder / "Contents" / "x86_64-linux" / "Echo.so");
#endif
    std::string error;
    CHECK(vst3::Module::open(folder, error) == nullptr);
    CHECK(error == "The VST3 bundle has no library for this system");
    std::filesystem::remove_all(folder.parent_path(), ec);
}

double rms(const std::vector<float>& buffer) {
    double sum = 0.0;
    for (float v : buffer) {
        sum += static_cast<double>(v) * static_cast<double>(v);
    }
    return std::sqrt(sum / static_cast<double>(std::max<size_t>(buffer.size(), 1)));
}

int gainChecks = 0;
int stateTrips = 0;

void testRealPlugin(const std::filesystem::path& bundle) {
    std::string error;
    std::unique_ptr<vst3::Module> module = vst3::Module::open(bundle, error);
    if (!module) {
        std::fprintf(stderr, "open failed: %s\n", error.c_str());
    }
    CHECK(module != nullptr);
    if (!module) {
        return;
    }
    CHECK(!module->classes().empty());
    int created = 0;
    for (const vst3::ClassDesc& desc : module->classes()) {
        std::printf("class %s %s effect %d\n", desc.id.c_str(), desc.name.c_str(), desc.effect ? 1 : 0);
        CHECK(desc.id.size() == 32);
        if (!desc.effect) {
            continue;
        }
        std::unique_ptr<vst3::Plugin> plugin = vst3::Plugin::create(*module, desc.id, 48000, 1024, error);
        if (!plugin) {
            std::printf("  not created: %s\n", error.c_str());
            continue;
        }
        ++created;
        std::printf("  %zu parameters\n", plugin->params().size());
        std::vector<float> left(512);
        std::vector<float> right(512);
        double inputLevel = 0.0;
        double outputLevel = 0.0;
        for (int block = 0; block < 40; ++block) {
            for (size_t i = 0; i < left.size(); ++i) {
                const double t = static_cast<double>(block * 512 + static_cast<int>(i)) / 48000.0;
                left[i] = static_cast<float>(0.5 * std::sin(2.0 * 3.14159265 * 440.0 * t));
                right[i] = left[i];
            }
            inputLevel = rms(left);
            CHECK(plugin->process(left.data(), right.data(), left.size(), nullptr, 0));
            outputLevel = rms(left);
        }
        std::printf("  input level %.4f, output level %.4f\n", inputLevel, outputLevel);
        CHECK(std::isfinite(outputLevel));
        for (const ParamDesc& param : plugin->params()) {
            if (param.name != "Gain" || param.stepped || outputLevel < 0.01) {
                continue;
            }
            vst3::ParamChange change{param.id, 0.25};
            plugin->setControllerValue(param.id, 0.25);
            double shaped = 0.0;
            for (int block = 0; block < 8; ++block) {
                for (size_t i = 0; i < left.size(); ++i) {
                    const double t = static_cast<double>(block * 512 + static_cast<int>(i)) / 48000.0;
                    left[i] = static_cast<float>(0.5 * std::sin(2.0 * 3.14159265 * 440.0 * t));
                    right[i] = left[i];
                }
                CHECK(plugin->process(left.data(), right.data(), left.size(), block == 0 ? &change : nullptr, block == 0 ? 1 : 0));
                shaped = rms(left);
            }
            std::printf("  gain 0.25 gives output level %.4f\n", shaped);
            CHECK(std::fabs(shaped - 0.25 * inputLevel) < 0.03 * inputLevel);
            ++gainChecks;
        }
        for (const ParamDesc& param : plugin->params()) {
            if (param.stepped) {
                continue;
            }
            const double target = param.value > 0.5 ? 0.2 : 0.8;
            vst3::ParamChange change{param.id, target};
            plugin->setControllerValue(param.id, target);
            CHECK(plugin->process(left.data(), right.data(), left.size(), &change, 1));
            CHECK(std::fabs(plugin->controllerValue(param.id) - target) < 1e-6);
            std::string state;
            CHECK(plugin->getState(state));
            CHECK(state.size() >= 12 && state.compare(0, 4, "NVJ3") == 0);
            plugin->setControllerValue(param.id, param.value);
            const bool loaded = plugin->setState(state);
            const double after = plugin->controllerValue(param.id);
            std::printf("  state round trip of %s: %s, %.3f (wanted %.3f)\n", param.name.c_str(), loaded ? "loaded" : "refused by the plugin", after, target);
            if (loaded && std::fabs(after - target) < 0.02) {
                ++stateTrips;
            }
            CHECK(!plugin->setState("NVJ3"));
            CHECK(!plugin->setState(std::string("XXXX") + state.substr(4)));
            break;
        }
        plugin->stopProcessing();
    }
    CHECK(created > 0);
}

}

int main() {
    testNames();
    if (const char* bundles = std::getenv("NYREXVJ_VST3_TEST")) {
        std::string list = bundles;
        size_t start = 0;
        while (start <= list.size()) {
            const size_t end = list.find(';', start);
            const std::string one = list.substr(start, end == std::string::npos ? std::string::npos : end - start);
            if (!one.empty()) {
                std::printf("bundle %s\n", one.c_str());
                testRealPlugin(one);
            }
            if (end == std::string::npos) {
                break;
            }
            start = end + 1;
        }
        CHECK(stateTrips > 0);
    } else {
        std::printf("no real VST3 plugin given (NYREXVJ_VST3_TEST), only the name checks ran\n");
    }
    return testing::finish();
}
