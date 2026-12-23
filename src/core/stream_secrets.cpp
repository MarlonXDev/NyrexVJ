#include "core/stream_secrets.hpp"

#include "control/api_security.hpp"
#include "core/log.hpp"
#include "core/redact.hpp"
#include "core/stream_url.hpp"
#include "core/workspace.hpp"

#include <nlohmann/json.hpp>

#include <filesystem>

namespace nvj {
namespace streamsecrets {

namespace {

constexpr const char* kFormatName = "nyrexvj-stream-secrets";
constexpr int kFormatVersion = 1;

struct Span {
    size_t begin = 0;
    size_t end = 0;
};

struct Layout {
    size_t authorityStart = 0;
    size_t authorityEnd = 0;
    size_t at = std::string::npos;
    size_t colon = std::string::npos;
    size_t query = std::string::npos;
    std::vector<Span> spans;
};

Layout layoutOf(const std::string& address) {
    Layout layout;
    const size_t scheme = address.find("://");
    layout.authorityStart = scheme == std::string::npos ? 0 : scheme + 3;
    layout.authorityEnd = address.find_first_of("/?", layout.authorityStart);
    if (layout.authorityEnd == std::string::npos) {
        layout.authorityEnd = address.size();
    }
    for (size_t i = layout.authorityStart; i < layout.authorityEnd; ++i) {
        if (address[i] == '@') {
            layout.at = i;
        }
    }
    if (layout.at != std::string::npos) {
        const size_t colon = address.find(':', layout.authorityStart);
        if (colon != std::string::npos && colon < layout.at) {
            layout.colon = colon;
            layout.spans.push_back({colon + 1, layout.at});
        }
    }
    layout.query = address.find('?', layout.authorityEnd);
    if (layout.query != std::string::npos) {
        size_t start = layout.query + 1;
        while (start <= address.size()) {
            size_t end = address.find('&', start);
            if (end == std::string::npos) {
                end = address.size();
            }
            const size_t equals = address.find('=', start);
            if (equals != std::string::npos && equals < end && stream::isSecretKey(address.substr(start, equals - start))) {
                layout.spans.push_back({equals + 1, end});
            }
            if (end >= address.size()) {
                break;
            }
            start = end + 1;
        }
    }
    return layout;
}

std::filesystem::path storePath() {
    return std::filesystem::path(userDataDir()) / kFileName;
}

bool knownToOlderVersions(const std::string& slot) {
    return slot == "out" || slot.rfind("in", 0) == 0;
}

bool readEntries(const nlohmann::json& list, size_t limit, std::map<std::string, Entry>& out) {
    if (!list.is_object() || list.size() > limit) {
        return false;
    }
    for (auto item = list.begin(); item != list.end(); ++item) {
        if (!item.value().is_object()) {
            return false;
        }
        const auto address = item.value().find("address");
        const auto values = item.value().find("values");
        if (address == item.value().end() || !address->is_string() || values == item.value().end() || !values->is_array() || values->size() > kMaxValues) {
            return false;
        }
        Entry entry;
        entry.address = address->get<std::string>();
        if (entry.address.size() > kMaxValueBytes) {
            return false;
        }
        for (const nlohmann::json& value : *values) {
            if (!value.is_string() || value.get<std::string>().size() > kMaxValueBytes) {
                return false;
            }
            entry.values.push_back(value.get<std::string>());
        }
        out[item.key()] = entry;
    }
    return true;
}

}

std::string inputSlot(int index) {
    return "in" + std::to_string(index);
}

std::string outputSlot(int index) {
    return index <= 0 ? std::string("out") : "out" + std::to_string(index + 1);
}

std::string keySlot(int index) {
    return "key" + std::to_string(index + 1);
}

std::string filePath() {
    return storePath().string();
}

Split split(const std::string& address) {
    Split out;
    const Layout layout = layoutOf(address);
    size_t cursor = 0;
    for (const Span& span : layout.spans) {
        out.clean.append(address, cursor, span.begin - cursor);
        out.values.push_back(address.substr(span.begin, span.end - span.begin));
        cursor = span.end;
    }
    out.clean.append(address, cursor, std::string::npos);
    return out;
}

std::string join(const std::string& clean, const std::vector<std::string>& values) {
    const Layout layout = layoutOf(clean);
    std::string out;
    size_t cursor = 0;
    for (size_t i = 0; i < layout.spans.size(); ++i) {
        out.append(clean, cursor, layout.spans[i].end - cursor);
        if (i < values.size() && layout.spans[i].begin == layout.spans[i].end) {
            out += values[i];
        }
        cursor = layout.spans[i].end;
    }
    out.append(clean, cursor, std::string::npos);
    return out;
}

bool hasSecret(const std::string& address) {
    for (const std::string& value : split(address).values) {
        if (!value.empty()) {
            return true;
        }
    }
    return false;
}

std::string withoutPlaceholders(const std::string& address) {
    const Layout layout = layoutOf(address);
    std::string head = address.substr(0, layout.query == std::string::npos ? address.size() : layout.query);
    if (layout.colon != std::string::npos && layout.colon + 1 == layout.at) {
        head.erase(layout.colon, 1);
    }
    if (layout.query == std::string::npos) {
        return head;
    }
    std::vector<std::string> kept;
    const std::string query = address.substr(layout.query + 1);
    size_t start = 0;
    while (start <= query.size()) {
        size_t end = query.find('&', start);
        if (end == std::string::npos) {
            end = query.size();
        }
        const std::string part = query.substr(start, end - start);
        const size_t equals = part.find('=');
        const bool placeholder = equals != std::string::npos && equals + 1 == part.size() && stream::isSecretKey(part.substr(0, equals));
        if (!placeholder && !part.empty()) {
            kept.push_back(part);
        }
        if (end >= query.size()) {
            break;
        }
        start = end + 1;
    }
    for (size_t i = 0; i < kept.size(); ++i) {
        head += (i == 0 ? "?" : "&") + kept[i];
    }
    return head;
}

std::string toText(const std::map<std::string, Entry>& entries) {
    nlohmann::json doc;
    doc["format"] = kFormatName;
    doc["version"] = kFormatVersion;
    nlohmann::json list = nlohmann::json::object();
    nlohmann::json extra = nlohmann::json::object();
    for (const auto& item : entries) {
        nlohmann::json& place = knownToOlderVersions(item.first) ? list : extra;
        place[item.first] = {{"address", item.second.address}, {"values", item.second.values}};
    }
    doc["entries"] = list;
    if (!extra.empty()) {
        doc["output"] = extra;
    }
    return doc.dump(2, ' ', false, nlohmann::json::error_handler_t::replace);
}

bool fromText(const std::string& text, std::map<std::string, Entry>& entries) {
    if (text.empty() || text.size() > kMaxFileBytes) {
        return false;
    }
    const nlohmann::json doc = nlohmann::json::parse(text, nullptr, false);
    if (!doc.is_object()) {
        return false;
    }
    const auto format = doc.find("format");
    const auto version = doc.find("version");
    const auto list = doc.find("entries");
    if (format == doc.end() || !format->is_string() || format->get<std::string>() != kFormatName) {
        return false;
    }
    if (version == doc.end() || !version->is_number_integer() || version->get<int>() != kFormatVersion) {
        return false;
    }
    std::map<std::string, Entry> parsed;
    if (list == doc.end() || !readEntries(*list, kMaxEntries, parsed)) {
        return false;
    }
    const auto extra = doc.find("output");
    if (extra != doc.end() && !readEntries(*extra, kMaxExtraEntries, parsed)) {
        return false;
    }
    entries = parsed;
    return true;
}

Store loadStore() {
    Store store;
    const std::filesystem::path path = storePath();
    std::error_code ec;
    if (!std::filesystem::exists(path, ec)) {
        return store;
    }
    store.present = true;
    std::string text;
    const std::uintmax_t size = std::filesystem::file_size(path, ec);
    const bool usable = !ec && size <= kMaxFileBytes && api::loadSecretFile(path.string(), text) && fromText(text, store.entries);
    if (!usable) {
        store.entries.clear();
        store.damaged = true;
        logLine("stream_secrets.json is not usable and was set aside as stream_secrets.json.bad, stream addresses are used without their passwords and passphrases");
        workspace::quarantine(path);
    }
    for (const auto& item : store.entries) {
        for (const std::string& value : item.second.values) {
            redact::registerSecret(value);
        }
    }
    return store;
}

std::string restore(const Store& store, const std::string& slot, const std::string& cleanAddress) {
    const Split parts = split(cleanAddress);
    bool placeholder = false;
    for (const std::string& value : parts.values) {
        placeholder = placeholder || value.empty();
    }
    if (!placeholder) {
        return cleanAddress;
    }
    const auto found = store.entries.find(slot);
    if (found != store.entries.end() && found->second.address == cleanAddress && found->second.values.size() == parts.values.size()) {
        return join(cleanAddress, found->second.values);
    }
    const std::string stripped = withoutPlaceholders(cleanAddress);
    const char* reason = store.damaged ? "stream_secrets.json was not usable" : (store.present ? "stream_secrets.json has no entry for it" : "stream_secrets.json is missing");
    logLine("Stream address " + slot + " was loaded without its password or passphrase: " + std::string(reason) + ": " + stream::maskUrl(stripped));
    return stripped;
}

std::string restoreKey(const Store& store, int index, const std::string& cleanAddress) {
    const auto found = store.entries.find(keySlot(index));
    if (found == store.entries.end() || found->second.address != cleanAddress || found->second.values.empty()) {
        return std::string();
    }
    return found->second.values.front();
}

SaveResult save(std::map<std::string, std::string>& addresses, const std::map<int, std::string>& keys) {
    SaveResult result;
    std::map<std::string, Entry> entries;
    for (auto& item : addresses) {
        const Split parts = split(item.second);
        bool any = false;
        for (const std::string& value : parts.values) {
            any = any || !value.empty();
        }
        if (any) {
            Entry entry;
            entry.address = parts.clean;
            entry.values = parts.values;
            for (const std::string& value : parts.values) {
                redact::registerSecret(value);
            }
            entries[item.first] = entry;
            item.second = parts.clean;
        }
    }
    for (const auto& item : keys) {
        if (item.second.empty()) {
            continue;
        }
        redact::registerSecret(item.second);
        const auto address = addresses.find(outputSlot(item.first));
        entries[keySlot(item.first)] = Entry{address == addresses.end() ? std::string() : address->second, {item.second}};
    }
    const std::filesystem::path path = storePath();
    std::error_code ec;
    if (entries.empty()) {
        if (std::filesystem::exists(path, ec)) {
            std::filesystem::remove(path, ec);
            if (ec) {
                logLine("stream_secrets.json could not be removed: " + ec.message());
            }
        }
        return result;
    }
    const std::string text = toText(entries);
    std::string current;
    if (api::loadSecretFile(path.string(), current) && current == text) {
        return result;
    }
    if (!api::saveSecretFile(path.string(), text)) {
        result.ok = false;
        result.error = "The password or passphrase of a stream address could not be saved. It is not written to settings.json and is missing the next time the program starts";
        logLine("stream_secrets.json could not be written, the passwords and passphrases of the stream addresses are not saved");
    }
    return result;
}

}
}
