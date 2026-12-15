#include "control/media_sync.hpp"

#include "control/tcp_socket.hpp"

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cstdio>
#include <fstream>
#include <system_error>
#include <vector>

namespace nvj::mediasync {

namespace {

std::string percentEncode(const std::string& text) {
    static const char* hex = "0123456789ABCDEF";
    std::string out;
    for (const unsigned char ch : text) {
        if (std::isalnum(ch) || ch == '-' || ch == '_' || ch == '.' || ch == '~') {
            out.push_back(static_cast<char>(ch));
        } else {
            out.push_back('%');
            out.push_back(hex[ch >> 4]);
            out.push_back(hex[ch & 15]);
        }
    }
    return out;
}

std::string lowered(std::string text) {
    std::transform(text.begin(), text.end(), text.begin(), [](unsigned char ch) { return static_cast<char>(std::tolower(ch)); });
    return text;
}

}

std::string safeFileName(const std::string& name) {
    std::string out;
    for (const char ch : name) {
        const unsigned char c = static_cast<unsigned char>(ch);
        if (c < 32 || ch == '/' || ch == '\\' || ch == ':' || ch == '*' || ch == '?' || ch == '"' || ch == '<' || ch == '>' || ch == '|') {
            continue;
        }
        out.push_back(ch);
    }
    while (!out.empty() && (out.front() == '.' || out.front() == ' ')) {
        out.erase(out.begin());
    }
    while (!out.empty() && (out.back() == '.' || out.back() == ' ')) {
        out.pop_back();
    }
    if (out.size() > 180) {
        out.resize(180);
    }
    return out;
}

std::string requestText(const std::string& host, int port, const std::string& token, const std::string& clipName, unsigned long long offset) {
    std::string text = "GET /api/v1/media/file?name=" + percentEncode(clipName) + "&offset=" + std::to_string(offset) + " HTTP/1.1\r\n";
    text += "Host: " + host + ":" + std::to_string(port) + "\r\n";
    if (!token.empty()) {
        text += "Authorization: Bearer " + token + "\r\n";
    }
    text += "Connection: close\r\n\r\n";
    return text;
}

bool parseResponse(const std::string& raw, Chunk& chunk, std::string& error) {
    const size_t end = raw.find("\r\n\r\n");
    if (end == std::string::npos || raw.compare(0, 9, "HTTP/1.1 ") != 0) {
        error = "The main computer did not answer like NyrexVJ";
        return false;
    }
    const int status = std::atoi(raw.c_str() + 9);
    long long length = -1;
    chunk = Chunk{};
    size_t at = raw.find("\r\n") + 2;
    while (at < end) {
        const size_t line = raw.find("\r\n", at);
        const std::string header = raw.substr(at, line - at);
        at = line + 2;
        const size_t colon = header.find(':');
        if (colon == std::string::npos) {
            continue;
        }
        const std::string key = lowered(header.substr(0, colon));
        std::string value = header.substr(colon + 1);
        while (!value.empty() && value.front() == ' ') {
            value.erase(value.begin());
        }
        if (key == "content-length") {
            length = std::atoll(value.c_str());
        } else if (key == "x-nyrexvj-size") {
            chunk.total = std::strtoull(value.c_str(), nullptr, 10);
        } else if (key == "x-nyrexvj-file") {
            chunk.fileName = safeFileName(value);
        }
    }
    std::string body = raw.substr(end + 4);
    if (length >= 0 && static_cast<long long>(body.size()) < length) {
        error = "The answer of the main computer was cut off";
        return false;
    }
    if (length >= 0) {
        body.resize(static_cast<size_t>(length));
    }
    if (status != 200) {
        error = status == 401 || status == 403 ? "The main computer wants the API key" : (status == 404 ? "The main computer does not have this clip as a file" : "The main computer answered " + std::to_string(status));
        return false;
    }
    if (chunk.total == 0 || chunk.total > kMaxFileBytes) {
        error = "The main computer gave no file size";
        return false;
    }
    chunk.data = std::move(body);
    return true;
}

bool fetchChunk(const std::string& host, int port, const std::string& token, const std::string& clipName, unsigned long long offset, Chunk& chunk, std::string& error) {
    std::unique_ptr<TcpConnection> connection = tcpConnect(host, port, 3000, error);
    if (!connection) {
        if (error.empty()) {
            error = "The main computer cannot be reached";
        }
        return false;
    }
    const std::string request = requestText(host, port, token, clipName, offset);
    size_t sent = 0;
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(30);
    while (sent < request.size()) {
        std::vector<TcpPollEntry> entries(1);
        entries[0].connection = connection.get();
        entries[0].wantWrite = true;
        tcpPoll(entries, 50);
        const int wrote = connection->send(request.data() + sent, static_cast<int>(request.size() - sent));
        if (wrote < 0 || std::chrono::steady_clock::now() > deadline) {
            error = "The request could not be sent";
            return false;
        }
        sent += static_cast<size_t>(wrote);
    }
    std::string raw;
    std::vector<char> buffer(256 * 1024);
    while (raw.size() < kChunkBytes + 64 * 1024) {
        std::vector<TcpPollEntry> entries(1);
        entries[0].connection = connection.get();
        tcpPoll(entries, 50);
        const int got = connection->receive(buffer.data(), static_cast<int>(buffer.size()));
        if (got < 0) {
            break;
        }
        raw.append(buffer.data(), static_cast<size_t>(got));
        if (std::chrono::steady_clock::now() > deadline) {
            error = "The main computer was too slow";
            return false;
        }
    }
    return parseResponse(raw, chunk, error);
}

bool fetchFile(const Fetcher& fetcher, const std::string& clipName, const std::filesystem::path& folder, std::filesystem::path& saved, const Progress& progress, std::string& error) {
    namespace fs = std::filesystem;
    std::error_code ec;
    fs::create_directories(folder, ec);
    unsigned long long offset = 0;
    unsigned long long total = 0;
    std::string fileName;
    fs::path part;
    std::ofstream out;
    do {
        Chunk chunk;
        if (!fetcher(clipName, offset, chunk, error)) {
            out.close();
            if (!part.empty()) {
                fs::remove(part, ec);
            }
            return false;
        }
        if (offset == 0) {
            total = chunk.total;
            fileName = chunk.fileName.empty() ? safeFileName(clipName) : chunk.fileName;
            if (fileName.empty()) {
                error = "The file has no usable name";
                return false;
            }
            part = folder / fs::u8path(fileName + ".part");
            out.open(part, std::ios::binary | std::ios::trunc);
            if (!out) {
                error = "The file cannot be written here";
                return false;
            }
        } else if (chunk.total != total) {
            error = "The file changed on the main computer while it was copied";
            out.close();
            fs::remove(part, ec);
            return false;
        }
        if (chunk.data.empty() && offset < total) {
            error = "The main computer sent an empty piece";
            out.close();
            fs::remove(part, ec);
            return false;
        }
        out.write(chunk.data.data(), static_cast<std::streamsize>(chunk.data.size()));
        offset += chunk.data.size();
        if (progress && !progress(offset, total)) {
            error = "Cancelled";
            out.close();
            fs::remove(part, ec);
            return false;
        }
    } while (offset < total);
    out.close();
    if (!out || offset != total) {
        error = "The file could not be written completely";
        fs::remove(part, ec);
        return false;
    }
    saved = folder / fs::u8path(fileName);
    fs::rename(part, saved, ec);
    if (ec) {
        error = "The finished file could not be renamed";
        fs::remove(part, ec);
        return false;
    }
    return true;
}

}
