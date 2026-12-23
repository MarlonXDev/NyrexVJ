#include "render/node_binding.hpp"

#include "core/log.hpp"
#include "core/node_files.hpp"
#include "render/generators.hpp"
#include "scene3d/image_decode.hpp"

#include <condition_variable>
#include <deque>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <mutex>

namespace nvj {

NodeLocations::NodeLocations() {
    picture.fill(-1);
    pictureOn.fill(-1);
    lut.fill(-1);
    lutOn.fill(-1);
    lutScale.fill(-1);
    lutOffset.fill(-1);
}

NodeLocations nodeLocationsFor(GLuint program) {
    NodeLocations at;
    if (program == 0) {
        return at;
    }
    const auto find = [&at, program](const std::string& name) {
        const GLint location = glGetUniformLocation(program, name.c_str());
        at.any = at.any || location >= 0;
        return location;
    };
    at.signals = find("uSignals");
    at.macros = find("uMacros");
    at.flux = find("uFlux");
    at.memory = find("uNodeMemory");
    at.start = find("uNodeStart");
    at.previous = find("uPrev");
    at.person = find("uPerson");
    at.personOn = find("uPersonOn");
    at.personFit = find("uPersonFit");
    at.depth = find("uDepth");
    at.depthOn = find("uDepthOn");
    for (size_t i = 0; i < kMaxNodePictures; ++i) {
        const std::string name = "uNodePicture" + std::to_string(i);
        at.picture[i] = find(name);
        at.pictureOn[i] = find(name + "On");
    }
    for (size_t i = 0; i < kMaxNodeLuts; ++i) {
        const std::string name = "uNodeLut" + std::to_string(i);
        at.lut[i] = find(name);
        at.lutOn[i] = find(name + "On");
        at.lutScale[i] = find(name + "Scale");
        at.lutOffset[i] = find(name + "Offset");
    }
    at.textures = at.memory >= 0 || at.previous >= 0 || at.person >= 0 || at.depth >= 0;
    for (const GLint location : at.picture) {
        at.textures = at.textures || location >= 0;
    }
    for (const GLint location : at.lut) {
        at.textures = at.textures || location >= 0;
    }
    return at;
}

namespace {

constexpr int kNodeImageSide = 4096;
constexpr size_t kNodeImageBytes = 256u * 1024u * 1024u;
constexpr std::uintmax_t kNodeImageFileBytes = 64u * 1024u * 1024u;

void loadNodeImage(NodeImageJob& job) {
    std::filesystem::path file(std::u8string(job.path.begin(), job.path.end()));
    std::error_code ec;
    auto time = std::filesystem::last_write_time(file, ec);
    if (ec) {
        const std::filesystem::path beside = pictureBeside(graphsFolder(), job.path);
        if (!beside.empty()) {
            file = beside;
            time = std::filesystem::last_write_time(file, ec);
        }
    }
    job.stamp = ec ? -1 : static_cast<long long>(time.time_since_epoch().count());
    if (job.knownStamp != 0 && job.stamp == job.knownStamp) {
        job.unchanged = true;
        return;
    }
    const std::uintmax_t size = ec ? 0 : std::filesystem::file_size(file, ec);
    if (ec || size == 0) {
        job.error = "The file is not there";
        return;
    }
    if (size > kNodeImageFileBytes) {
        job.error = "the file is larger than allowed";
        return;
    }
    std::ifstream stream(file, std::ios::binary);
    const std::vector<uint8_t> bytes((std::istreambuf_iterator<char>(stream)), std::istreambuf_iterator<char>());
    if (!decodeMediaImage(bytes.data(), bytes.size(), kNodeImageSide, kNodeImageBytes, job.image, job.error) || job.image.width <= 0 || job.image.height <= 0) {
        job.image = SceneImage{};
        if (job.error.empty()) {
            job.error = "The picture could not be read";
        }
    }
}

}

struct NodeImageLoader::Queue {
    std::mutex mutex;
    std::condition_variable wake;
    std::deque<std::shared_ptr<NodeImageJob>> jobs;
    bool stop = false;
};

NodeImageLoader::NodeImageLoader() = default;

NodeImageLoader::~NodeImageLoader() {
    stop();
}

void NodeImageLoader::stop() {
    if (!queue_) {
        return;
    }
    {
        std::lock_guard<std::mutex> lock(queue_->mutex);
        queue_->stop = true;
        queue_->jobs.clear();
    }
    queue_->wake.notify_all();
    thread_.stop(3.0);
    queue_.reset();
}

std::shared_ptr<NodeImageJob> NodeImageLoader::request(const std::string& path, long long knownStamp, bool wait) {
    std::shared_ptr<NodeImageJob> job = std::make_shared<NodeImageJob>();
    job->path = path;
    job->knownStamp = knownStamp;
    if (wait) {
        loadNodeImage(*job);
        job->done.store(true);
        return job;
    }
    if (!queue_) {
        queue_ = std::make_shared<Queue>();
        thread_.start([queue = queue_]() {
            while (true) {
                std::shared_ptr<NodeImageJob> next;
                {
                    std::unique_lock<std::mutex> lock(queue->mutex);
                    queue->wake.wait(lock, [&queue]() { return queue->stop || !queue->jobs.empty(); });
                    if (queue->stop) {
                        return;
                    }
                    next = queue->jobs.front();
                    queue->jobs.pop_front();
                }
                try {
                    loadNodeImage(*next);
                } catch (const std::exception& error) {
                    next->image = SceneImage{};
                    next->error = error.what();
                }
                next->done.store(true);
            }
        });
    }
    {
        std::lock_guard<std::mutex> lock(queue_->mutex);
        queue_->jobs.push_back(job);
    }
    queue_->wake.notify_one();
    return job;
}

NodePictureState::NodePictureState() = default;
NodePictureState::~NodePictureState() = default;

bool NodePictureState::loading() const {
    return job != nullptr || (text && text->baking());
}

void NodePictureState::release() {
    target.destroy();
    if (image != 0) {
        glDeleteTextures(1, &image);
        image = 0;
    }
    if (text) {
        text->release();
        text.reset();
    }
    job.reset();
    ok = false;
    drawn = ~0ull;
}

}
