#include "core/offline_render.hpp"
#include "core/utf.hpp"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <cmath>

namespace nvj::offline {

namespace {

using Json = nlohmann::json;

constexpr const char* kFormat = "nyrexvj-render-queue";
constexpr int kVersion = 1;
constexpr size_t kErrorLimit = 800;
constexpr size_t kDetailLimit = 2000;
constexpr size_t kAreaLimit = 80;
constexpr size_t kFindingLimit = 800;
constexpr size_t kFindingCount = 64;

std::string fitted(const std::string& text, size_t limit) {
    return utf::cut(utf::repaired(text), limit);
}

bool readText(const Json& item, const char* key, size_t limit, std::string& out) {
    const auto it = item.find(key);
    if (it == item.end()) {
        return true;
    }
    if (!it->is_string()) {
        return false;
    }
    const std::string value = it->get<std::string>();
    if (value.size() > limit) {
        return false;
    }
    out = value;
    return true;
}

bool readNumber(const Json& item, const char* key, double low, double high, double& out) {
    const auto it = item.find(key);
    if (it == item.end()) {
        return true;
    }
    if (!it->is_number()) {
        return false;
    }
    const double value = it->get<double>();
    if (!std::isfinite(value) || value < low || value > high) {
        return false;
    }
    out = value;
    return true;
}

bool readInt(const Json& item, const char* key, long long low, long long high, long long& out) {
    const auto it = item.find(key);
    if (it == item.end()) {
        return true;
    }
    if (!it->is_number_integer()) {
        return false;
    }
    const long long value = it->get<long long>();
    if (value < low || value > high) {
        return false;
    }
    out = value;
    return true;
}

bool readBool(const Json& item, const char* key, bool& out) {
    const auto it = item.find(key);
    if (it == item.end()) {
        return true;
    }
    if (!it->is_boolean()) {
        return false;
    }
    out = it->get<bool>();
    return true;
}

Json specNode(const JobSpec& spec) {
    Json node = Json::object();
    node["name"] = spec.name;
    node["folder"] = spec.folder;
    node["format"] = recordProfileInfo(spec.profile).id;
    node["width"] = spec.width;
    node["height"] = spec.height;
    node["fps"] = spec.fps;
    node["quality"] = spec.quality;
    node["alpha"] = spec.alpha;
    node["start"] = spec.startSeconds;
    node["length"] = spec.durationSeconds;
    node["audio"] = audioModeName(spec.audio == AudioMode::Clips ? AudioMode::Demo : spec.audio);
    if (spec.audio == AudioMode::Clips) {
        node["clipsDrive"] = true;
    }
    node["audioFile"] = spec.audioPath;
    node["clipSound"] = spec.clipSound;
    node["timeline"] = spec.timeline;
    node["cues"] = spec.cues;
    node["timecode"] = spec.timecode;
    node["vrslStrip"] = spec.vrslStrip;
    node["layer"] = spec.selectedLayer;
    node["column"] = spec.selectedColumn;
    node["allowMissing"] = spec.allowMissing;
    node["warmup"] = spec.warmupFrames;
    node["show"] = spec.show;
    node["timelineText"] = spec.timelineText;
    return node;
}

bool specFromNode(const Json& node, JobSpec& spec, std::string& problem) {
    if (!node.is_object()) {
        problem = "A job is not an object";
        return false;
    }
    JobSpec out;
    std::string format;
    std::string audio;
    long long number = 0;
    bool ok = readText(node, "name", kNameLimit, out.name) && readText(node, "folder", kPathLimit, out.folder) && readText(node, "format", 32, format) && readText(node, "audio", 16, audio) && readText(node, "audioFile", kPathLimit, out.audioPath) && readText(node, "show", kShowLimitBytes, out.show) && readText(node, "timelineText", kShowLimitBytes, out.timelineText);
    ok = ok && readBool(node, "alpha", out.alpha) && readBool(node, "timeline", out.timeline) && readBool(node, "timecode", out.timecode) && readBool(node, "allowMissing", out.allowMissing);
    bool clipsDrive = false;
    ok = ok && readBool(node, "clipSound", out.clipSound) && readBool(node, "cues", out.cues) && readBool(node, "vrslStrip", out.vrslStrip) && readBool(node, "clipsDrive", clipsDrive);
    ok = ok && readNumber(node, "start", 0.0, kLatestStartSeconds, out.startSeconds) && readNumber(node, "length", kShortestSeconds, kLongestSeconds, out.durationSeconds);
    if (ok) {
        number = out.width;
        ok = readInt(node, "width", 16, kMaxRecordDimension, number);
        out.width = static_cast<int>(number);
    }
    if (ok) {
        number = out.height;
        ok = readInt(node, "height", 16, kMaxRecordDimension, number);
        out.height = static_cast<int>(number);
    }
    if (ok) {
        number = out.fps;
        ok = readInt(node, "fps", 1, 240, number);
        out.fps = static_cast<int>(number);
    }
    if (ok) {
        number = out.quality;
        ok = readInt(node, "quality", 0, 100, number);
        out.quality = static_cast<int>(number);
    }
    if (ok) {
        number = out.warmupFrames;
        ok = readInt(node, "warmup", 0, kWarmupLimit, number);
        out.warmupFrames = static_cast<int>(number);
    }
    if (ok) {
        number = out.selectedLayer;
        ok = readInt(node, "layer", 0, 63, number);
        out.selectedLayer = static_cast<int>(number);
    }
    if (ok) {
        number = out.selectedColumn;
        ok = readInt(node, "column", 0, 255, number);
        out.selectedColumn = static_cast<int>(number);
    }
    if (!ok) {
        problem = "A job has a value that is missing, of the wrong kind or out of range";
        return false;
    }
    if (!format.empty()) {
        const RecordProfileInfo* info = findRecordProfile(format);
        if (info == nullptr) {
            problem = "A job names a format that does not exist";
            return false;
        }
        out.profile = info->profile;
    }
    if (!audio.empty()) {
        if (audio != "demo" && audio != "silent" && audio != "file") {
            problem = "A job names an audio source that does not exist";
            return false;
        }
        out.audio = audioModeFromName(audio);
    }
    if (clipsDrive) {
        out.audio = AudioMode::Clips;
    }
    spec = out;
    return true;
}

Json findingNode(const Finding& finding) {
    Json node = Json::object();
    node["severity"] = severityName(finding.severity);
    node["area"] = fitted(finding.area, kAreaLimit);
    node["text"] = fitted(finding.text, kFindingLimit);
    return node;
}

bool findingFromNode(const Json& node, Finding& out) {
    if (!node.is_object()) {
        return false;
    }
    std::string severity;
    Finding finding;
    if (!readText(node, "severity", 16, severity) || !readText(node, "area", kAreaLimit, finding.area) || !readText(node, "text", kFindingLimit, finding.text)) {
        return false;
    }
    finding.severity = severity == "blocking" ? Severity::Blocking : (severity == "warning" ? Severity::Warning : Severity::Info);
    out = finding;
    return true;
}

}

std::string specToJson(const JobSpec& spec) {
    return specNode(spec).dump(-1, ' ', false, nlohmann::json::error_handler_t::replace);
}

bool specFromJson(const std::string& text, JobSpec& spec, std::string& problem) {
    const Json root = Json::parse(text, nullptr, false);
    if (root.is_discarded()) {
        problem = "The job text is not valid JSON";
        return false;
    }
    return specFromNode(root, spec, problem);
}

std::string queueToJson(const Queue& queue) {
    Json root = Json::object();
    root["format"] = kFormat;
    root["version"] = kVersion;
    root["holding"] = queue.holding();
    root["nextId"] = queue.nextId();
    Json jobs = Json::array();
    for (const Job& job : queue.jobs()) {
        Json node = Json::object();
        node["id"] = job.id;
        node["state"] = jobStateName(job.state);
        node["frames"] = job.frames;
        node["done"] = job.done;
        node["renderSeconds"] = job.renderSeconds;
        node["bytes"] = job.bytes;
        node["attempts"] = job.attempts;
        node["path"] = fitted(job.path, kPathLimit);
        node["error"] = fitted(job.error, kErrorLimit);
        node["detail"] = fitted(job.detail, kDetailLimit);
        node["spec"] = specNode(job.spec);
        Json findings = Json::array();
        for (const Finding& finding : job.findings) {
            if (finding.severity != Severity::Info && findings.size() < kFindingCount) {
                findings.push_back(findingNode(finding));
            }
        }
        node["findings"] = findings;
        jobs.push_back(std::move(node));
    }
    root["jobs"] = std::move(jobs);
    return root.dump(1, ' ', false, nlohmann::json::error_handler_t::replace);
}

bool queueFromJson(const std::string& text, Queue& queue, std::string& problem) {
    if (text.size() > kQueueFileLimitBytes) {
        problem = "The queue file is too large";
        return false;
    }
    const Json root = Json::parse(text, nullptr, false);
    if (root.is_discarded() || !root.is_object()) {
        problem = "The queue file is not valid JSON";
        return false;
    }
    const auto format = root.find("format");
    if (format == root.end() || !format->is_string() || format->get<std::string>() != kFormat) {
        problem = "This is not a render queue file";
        return false;
    }
    const auto version = root.find("version");
    if (version == root.end() || !version->is_number_integer() || version->get<int>() != kVersion) {
        problem = "The render queue file has a version this program does not know";
        return false;
    }
    bool holding = false;
    long long nextId = 1;
    if (!readBool(root, "holding", holding) || !readInt(root, "nextId", 1, 4000000000ll, nextId)) {
        problem = "The queue file has a value that is of the wrong kind or out of range";
        return false;
    }
    const auto list = root.find("jobs");
    if (list == root.end() || !list->is_array() || static_cast<int>(list->size()) > kQueueLimit) {
        problem = "The queue file has no job list or too many jobs";
        return false;
    }
    std::vector<Job> jobs;
    for (const Json& node : *list) {
        if (!node.is_object()) {
            problem = "A job is not an object";
            return false;
        }
        Job job;
        std::string state;
        long long id = 0;
        long long frames = 0;
        long long done = 0;
        long long attempts = 0;
        double bytes = 0.0;
        bool ok = readInt(node, "id", 1, 4000000000ll, id) && readInt(node, "frames", 0, kFrameLimit, frames) && readInt(node, "done", 0, kFrameLimit, done) && readInt(node, "attempts", 0, 100000, attempts);
        ok = ok && readText(node, "state", 16, state) && readNumber(node, "renderSeconds", 0.0, 1.0e9, job.renderSeconds) && readNumber(node, "bytes", 0.0, 1.0e15, bytes) && readText(node, "path", kPathLimit, job.path) && readText(node, "error", kErrorLimit, job.error) && readText(node, "detail", kDetailLimit, job.detail);
        if (!ok || id == 0) {
            problem = "A job has a value that is missing, of the wrong kind or out of range";
            return false;
        }
        const JobState parsed = jobStateFromName(state, JobState::Failed);
        if (parsed == JobState::Failed && state != "failed") {
            problem = "A job has a state this program does not know";
            return false;
        }
        const auto specItem = node.find("spec");
        if (specItem == node.end() || !specFromNode(*specItem, job.spec, problem)) {
            if (problem.empty()) {
                problem = "A job has no description";
            }
            return false;
        }
        const SpecCheck check = checkSpec(job.spec);
        if (!check.valid) {
            problem = check.problem;
            return false;
        }
        job.spec = check.spec;
        job.id = static_cast<uint32_t>(id);
        job.state = parsed;
        job.frames = jobFrames(job.spec);
        job.done = std::min<long long>(done, job.frames);
        job.attempts = static_cast<int>(attempts);
        job.bytes = static_cast<uint64_t>(bytes);
        const auto findings = node.find("findings");
        if (findings != node.end()) {
            if (!findings->is_array() || findings->size() > kFindingCount) {
                problem = "A job has a finding list that is not valid";
                return false;
            }
            for (const Json& item : *findings) {
                Finding finding;
                if (!findingFromNode(item, finding)) {
                    problem = "A job has a finding that is not valid";
                    return false;
                }
                job.findings.push_back(std::move(finding));
            }
        }
        for (const Job& other : jobs) {
            if (other.id == job.id) {
                problem = "Two jobs have the same number";
                return false;
            }
        }
        jobs.push_back(std::move(job));
    }
    if (!queue.replace(std::move(jobs), static_cast<uint32_t>(nextId), holding)) {
        problem = "The queue file has too many jobs";
        return false;
    }
    return true;
}

}
