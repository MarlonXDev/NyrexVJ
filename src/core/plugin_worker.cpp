#include "core/plugin_worker.hpp"

#include "core/dynlib.hpp"
#include "core/plugin_manifest.hpp"
#include "core/plugin_table.hpp"
#include "core/plugin_worker_process.hpp"
#include "core/plugin_worker_protocol.hpp"
#include "core/utf.hpp"

#include "nyrexvj_plugin.h"

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

namespace nvj::worker {

namespace {

constexpr int kExitProtocol = 4;
constexpr int kExitNoChannel = 2;

double nowSeconds() {
    return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
}

class Worker {
public:
    Worker(Endpoint& endpoint, const WorkerArguments& arguments) : endpoint_(endpoint), arguments_(arguments) {
        context_.snapshot = std::make_shared<plugintable::SnapshotBox>();
        context_.params = std::make_shared<plugintable::ParamBlock>();
        context_.isolated = true;
        context_.logSink = &Worker::logThunk;
        context_.logSinkContext = this;
        table_ = plugintable::makeHostTable(&context_);
    }

    int run() {
        StreamDecoder decoder(kProtocolVersion);
        std::vector<uint8_t> chunk(16384);
        while (true) {
            const long got = endpoint_.read(chunk.data(), chunk.size());
            if (got <= 0) {
                return 0;
            }
            decoder.feed(chunk.data(), static_cast<size_t>(got));
            while (true) {
                Message message;
                const DecodeStatus status = decoder.next(message);
                if (status == DecodeStatus::NeedMore) {
                    break;
                }
                if (status == DecodeStatus::Bad) {
                    if (decoder.foundProtocol() != 0 && decoder.foundProtocol() != kProtocolVersion) {
                        sendHelloError(PluginErrorKind::Incompatible, decoder.error());
                    }
                    std::fprintf(stderr, "plugin process: %s\n", decoder.error().c_str());
                    return kExitProtocol;
                }
                int code = 0;
                if (!handle(message, code)) {
                    return code;
                }
            }
        }
    }

private:
    static void logThunk(void* self, int level, const std::string& text) {
        static_cast<Worker*>(self)->sendLog(level, text);
    }

    bool send(MessageType type, uint32_t sequence, const std::vector<uint8_t>& payload) {
        const std::vector<uint8_t> bytes = encodeMessage(type, sequence, payload, kProtocolVersion);
        std::lock_guard<std::mutex> lock(writeMutex_);
        return endpoint_.write(bytes.data(), bytes.size());
    }

    void sendLog(int level, const std::string& text) {
        LogMessage log;
        log.level = static_cast<uint32_t>(level < 0 ? 0 : level);
        log.text = text;
        send(MessageType::Log, 0, encode(log));
    }

    void sendHelloError(PluginErrorKind kind, const std::string& text) {
        HelloReply reply;
        reply.ok = false;
        reply.kind = static_cast<uint32_t>(kind);
        reply.error = utf::cut(text, kMaxText);
        send(MessageType::HelloReply, 0, encode(reply));
    }

    void refillLogs() {
        const double now = nowSeconds();
        if (now - lastRefill_ >= 1.0) {
            lastRefill_ = now;
            context_.logBudget.store(kPluginLogsPerSecond);
        }
    }

    template <typename Fn>
    CallStatus guarded(Fn&& fn, uint32_t& micros) {
        refillLogs();
        const double begin = nowSeconds();
        CallStatus status = CallStatus::Ok;
        try {
            if (!fn()) {
                status = CallStatus::Failed;
            }
        } catch (...) {
            status = CallStatus::Exception;
        }
        const double spent = (nowSeconds() - begin) * 1.0e6;
        micros = spent < 0.0 ? 0u : (spent > 4.0e9 ? 4000000000u : static_cast<uint32_t>(spent));
        return status;
    }

    bool handle(const Message& message, int& code) {
        code = kExitProtocol;
        if (!greeted_) {
            if (message.type != MessageType::Hello) {
                return false;
            }
            return hello(message, code);
        }
        switch (message.type) {
        case MessageType::Create:
            return create(message);
        case MessageType::CallModulation:
            return callModulation(message);
        case MessageType::CallFrame:
            return callFrame(message);
        case MessageType::CallEffect:
            return callEffect(message);
        case MessageType::DescribeSource:
            return describeSource(message);
        case MessageType::CallSync:
            return callSync(message);
        case MessageType::SetParameter:
            return setParameter(message);
        case MessageType::Destroy:
            return destroy(message, code);
        case MessageType::Shutdown:
            code = 0;
            return false;
        default:
            return false;
        }
    }

    bool hello(const Message& message, int& code) {
        if (!decode(message.payload, hello_)) {
            return false;
        }
        greeted_ = true;
        HelloReply reply;
        PluginErrorKind kind = PluginErrorKind::Load;
        std::string error;
        bool ok = false;
        const bool run = hello_.mode == Mode::Run;
        const size_t frameBytes = static_cast<size_t>(hello_.width) * static_cast<size_t>(hello_.height) * 4u;
        const bool wantsImage = hello_.width > 0 || hello_.height > 0;
        const bool withInput = hello_.inputImage != 0;
        const uint32_t widthLimit = static_cast<uint32_t>(withInput ? kPluginEffectMaxWidth : kPluginFrameWidth);
        const uint32_t heightLimit = static_cast<uint32_t>(withInput ? kPluginEffectMaxHeight : kPluginFrameHeight);
        const size_t sharedNeeded = withInput ? 2 * (frameBytes + plugintable::kGuardBytes) : frameBytes + plugintable::kGuardBytes;
        if (run && (wantsImage || withInput) && (hello_.width == 0 || hello_.height == 0 || hello_.width > widthLimit || hello_.height > heightLimit || endpoint_.sharedBytes() < sharedNeeded)) {
            error = "the shared memory for the image is too small";
            kind = PluginErrorKind::Limit;
        } else if (hello_.maxInstances == 0 || hello_.maxInstances > 64) {
            error = "the instance limit is not valid";
            kind = PluginErrorKind::Limit;
        } else {
            context_.pluginId = hello_.pluginId;
            context_.maxInstances = static_cast<int>(hello_.maxInstances);
            PluginManifest manifest;
            manifest.id = hello_.pluginId;
            manifest.apiMajor = hello_.apiMajor;
            manifest.apiMinor = hello_.apiMinor;
            try {
                if (plugintable::openPlugin(pathFromText(hello_.library), table_, library_, raw_, error, kind)) {
                    api_ = raw_.value;
                    ok = plugintable::readPluginTable(api_, description_, error, kind, &manifest, false);
                }
            } catch (...) {
                ok = false;
                error = "the plugin threw an exception while loading";
                kind = PluginErrorKind::Exception;
            }
        }
        if (!ok) {
            const std::string said = context_.takeError();
            if (!said.empty()) {
                error += " (the plugin says: " + said + ")";
            }
            reply.ok = false;
            reply.kind = static_cast<uint32_t>(kind);
            reply.error = utf::cut(error, kMaxText);
            send(MessageType::HelloReply, message.sequence, encode(reply));
            code = 0;
            return false;
        }
        reply.ok = true;
        reply.description = description_;
        reply.sourceCount = static_cast<uint32_t>(description_.sources.size());
        if (!send(MessageType::HelloReply, message.sequence, encode(reply))) {
            code = kExitNoChannel;
            return false;
        }
        return true;
    }

    bool describeSource(const Message& message) {
        DescribeSourceRequest request;
        if (!decode(message.payload, request) || request.sourceIndex >= description_.sources.size()) {
            return false;
        }
        DescribeSourceReply reply;
        reply.ok = true;
        reply.source = description_.sources[request.sourceIndex];
        return send(MessageType::DescribeSourceReply, message.sequence, encode(reply));
    }

    bool replySync(const Message& message, CallStatus status, const PluginSyncState& state, uint32_t micros) {
        SyncReply out;
        out.status = status;
        out.callMicros = micros;
        out.state = state;
        if (status != CallStatus::Ok) {
            out.pluginError = utf::cut(context_.takeError(), kMaxText);
        }
        return send(MessageType::SyncReply, message.sequence, encode(out));
    }

    bool callSync(const Message& message) {
        SyncCall call;
        if (!created_ || !decode(message.payload, call)) {
            return false;
        }
        if (sourceKind_ != static_cast<uint32_t>(kPluginSourceKindSync) || api_.sync_update == nullptr) {
            return replySync(message, CallStatus::Failed, PluginSyncState(), 0);
        }
        applyInputs(call.call);
        NvjSyncRequest request;
        plugintable::toRawSyncRequest(call.request, request);
        plugintable::Guarded<NvjSyncState> stateBox;
        stateBox.value.size = sizeof(NvjSyncState);
        uint32_t micros = 0;
        CallStatus status = guarded([&]() { return api_.sync_update(instance_, &request, &stateBox.value) == NVJ_OK; }, micros);
        PluginSyncState state;
        if (status == CallStatus::Ok) {
            if (!stateBox.intact()) {
                status = CallStatus::Guard;
            } else {
                state = plugintable::fromRawSyncState(stateBox.value);
            }
        }
        return replySync(message, status, state, micros);
    }

    bool setParameter(const Message& message) {
        SetParameterRequest request;
        if (!created_ || !decode(message.payload, request)) {
            return false;
        }
        const std::vector<PluginParamDesc>& params = description_.sources[sourceIndex_].params;
        if (api_.set_parameter == nullptr || request.parameterIndex >= params.size() || request.type != static_cast<uint32_t>(params[request.parameterIndex].type)) {
            return reply(message, CallStatus::Failed, 0.0f, 0);
        }
        NvjValue value;
        plugintable::fillValue(params[request.parameterIndex], PluginValue{request.number, request.text}, value);
        uint32_t micros = 0;
        const CallStatus status = guarded([&]() { return api_.set_parameter(instance_, request.parameterIndex, &value) == NVJ_OK; }, micros);
        return reply(message, status, 0.0f, micros);
    }

    bool create(const Message& message) {
        CreateRequest request;
        if (hello_.mode != Mode::Run || created_ || !decode(message.payload, request) || request.sourceIndex >= description_.sources.size()) {
            return false;
        }
        sourceKind_ = description_.sources[request.sourceIndex].kind;
        sourceIndex_ = request.sourceIndex;
        uint32_t micros = 0;
        const CallStatus status = guarded(
            [&]() {
                instance_ = api_.create(request.sourceIndex, &table_);
                return instance_ != nullptr;
            },
            micros);
        CreateReply reply;
        reply.ok = status == CallStatus::Ok;
        if (!reply.ok) {
            reply.pluginError = utf::cut(context_.takeError(), kMaxText);
        } else {
            created_ = true;
        }
        return send(MessageType::CreateReply, message.sequence, encode(reply));
    }

    void applyInputs(const CallRequest& request) {
        {
            std::lock_guard<std::mutex> lock(context_.snapshot->mutex);
            context_.snapshot->data = request.snapshot;
        }
        for (size_t i = 0; i < request.parameters.size(); ++i) {
            context_.params->values[i].store(request.parameters[i]);
        }
    }

    bool reply(const Message& message, CallStatus status, float value, uint32_t micros) {
        CallReply out;
        out.status = status;
        out.value = value;
        out.callMicros = micros;
        if (status != CallStatus::Ok) {
            out.pluginError = utf::cut(context_.takeError(), kMaxText);
        }
        return send(MessageType::CallReply, message.sequence, encode(out));
    }

    bool callModulation(const Message& message) {
        CallRequest request;
        if (!created_ || !decode(message.payload, request)) {
            return false;
        }
        if (sourceKind_ != static_cast<uint32_t>(kPluginSourceKindModulation) || api_.modulation == nullptr) {
            return reply(message, CallStatus::Failed, 0.0f, 0);
        }
        applyInputs(request);
        float output = 0.0f;
        uint32_t micros = 0;
        const CallStatus status = guarded([&]() { return api_.modulation(instance_, request.time, request.delta, &output) == NVJ_OK; }, micros);
        return reply(message, status, output, micros);
    }

    bool callFrame(const Message& message) {
        CallRequest request;
        if (!created_ || !decode(message.payload, request)) {
            return false;
        }
        if (sourceKind_ != static_cast<uint32_t>(kPluginSourceKindFrame) || api_.frame == nullptr || hello_.width == 0 || hello_.height == 0) {
            return reply(message, CallStatus::Failed, 0.0f, 0);
        }
        applyInputs(request);
        const size_t frameBytes = static_cast<size_t>(hello_.width) * static_cast<size_t>(hello_.height) * 4u;
        uint8_t* memory = endpoint_.shared();
        std::memset(memory, 0, frameBytes);
        std::memset(memory + frameBytes, plugintable::kGuardByte, plugintable::kGuardBytes);
        NvjImage image{};
        image.size = sizeof(NvjImage);
        image.width = hello_.width;
        image.height = hello_.height;
        image.stride = hello_.width * 4u;
        image.data = memory;
        uint32_t micros = 0;
        CallStatus status = guarded([&]() { return api_.frame(instance_, request.time, request.delta, &image) == NVJ_OK; }, micros);
        if (status == CallStatus::Ok) {
            const bool same = image.width == hello_.width && image.height == hello_.height && image.stride == hello_.width * 4u && image.data == memory;
            if (!same) {
                status = CallStatus::BadImage;
            } else {
                for (size_t i = 0; i < plugintable::kGuardBytes; ++i) {
                    if (memory[frameBytes + i] != plugintable::kGuardByte) {
                        status = CallStatus::Guard;
                        break;
                    }
                }
            }
        }
        return reply(message, status, 0.0f, micros);
    }

    bool callEffect(const Message& message) {
        EffectCall call;
        if (!created_ || !decode(message.payload, call)) {
            return false;
        }
        if (sourceKind_ != static_cast<uint32_t>(kPluginSourceKindEffect) || api_.process_frame == nullptr || hello_.inputImage == 0) {
            return effectReply(message, CallStatus::Failed, 0);
        }
        if (!plugintable::effectPictureSizeValid(static_cast<int>(call.width), static_cast<int>(call.height))) {
            return false;
        }
        const size_t bytes = plugintable::effectPictureBytes(static_cast<int>(call.width), static_cast<int>(call.height));
        if (endpoint_.sharedBytes() < 2 * (bytes + plugintable::kGuardBytes)) {
            return false;
        }
        applyInputs(call.call);
        uint8_t* memory = endpoint_.shared();
        const uint8_t* input = memory;
        uint8_t* output = memory + bytes + plugintable::kGuardBytes;
        std::memset(output, 0, bytes);
        std::memset(output + bytes, plugintable::kGuardByte, plugintable::kGuardBytes);
        NvjEffectFrame frame{};
        frame.size = sizeof(NvjEffectFrame);
        frame.width = call.width;
        frame.height = call.height;
        frame.stride = call.width * 4u;
        frame.pixel_format = NVJ_PIXEL_RGBA8_STRAIGHT;
        frame.flags = 0;
        frame.time = call.call.time;
        frame.delta = call.call.delta;
        frame.input = input;
        frame.output = output;
        uint32_t micros = 0;
        CallStatus status = guarded([&]() { return api_.process_frame(instance_, &frame) == NVJ_OK; }, micros);
        if (status == CallStatus::Ok) {
            const bool same = frame.size == sizeof(NvjEffectFrame) && frame.width == call.width && frame.height == call.height && frame.stride == call.width * 4u && frame.pixel_format == NVJ_PIXEL_RGBA8_STRAIGHT && frame.flags == 0u && frame.input == input && frame.output == output;
            if (!same) {
                status = CallStatus::BadImage;
            } else {
                for (size_t i = 0; i < plugintable::kGuardBytes; ++i) {
                    if (output[bytes + i] != plugintable::kGuardByte) {
                        status = CallStatus::Guard;
                        break;
                    }
                }
            }
        }
        return effectReply(message, status, micros);
    }

    bool effectReply(const Message& message, CallStatus status, uint32_t micros) {
        CallReply out;
        out.status = status;
        out.callMicros = micros;
        if (status != CallStatus::Ok) {
            out.pluginError = utf::cut(context_.takeError(), kMaxText);
        }
        return send(MessageType::EffectReply, message.sequence, encode(out));
    }

    bool destroy(const Message& message, int& code) {
        if (created_ && api_.destroy != nullptr) {
            uint32_t micros = 0;
            guarded(
                [&]() {
                    api_.destroy(instance_);
                    return true;
                },
                micros);
            created_ = false;
        }
        send(MessageType::DestroyReply, message.sequence, std::vector<uint8_t>());
        code = 0;
        return false;
    }

    Endpoint& endpoint_;
    WorkerArguments arguments_;
    std::mutex writeMutex_;
    bool greeted_ = false;
    bool created_ = false;
    HelloRequest hello_;
    plugintable::HostContext context_;
    NvjHost table_{};
    DynamicLibrary library_;
    plugintable::Guarded<NvjPlugin> raw_;
    NvjPlugin api_{};
    plugintable::RawDescription description_;
    void* instance_ = nullptr;
    uint32_t sourceKind_ = 0;
    uint32_t sourceIndex_ = 0;
    double lastRefill_ = 0.0;
};

}

bool isWorkerCommand(int argc, char** argv) {
    return argc >= 2 && argv[1] != nullptr && std::strcmp(argv[1], "--plugin-worker") == 0;
}

int runPluginWorker(int argc, char** argv) {
    WorkerArguments arguments;
    std::unique_ptr<Endpoint> endpoint = openEndpoint(argc, argv, arguments);
    if (!endpoint || !arguments.valid) {
        std::fprintf(stderr, "plugin process: it was not started by NyrexVJ\n");
        std::fflush(stderr);
        std::_Exit(kExitNoChannel);
    }
    prepareWorkerProcess(arguments);
    int code = 0;
    {
        Worker worker(*endpoint, arguments);
        code = worker.run();
    }
    std::fflush(stderr);
    std::_Exit(code);
}

}
