#include "core/collab_session.hpp"

#include "platform/platform.hpp"

#include <algorithm>
#include <cctype>

namespace nvj::collab {

namespace {

constexpr const char* kUsersFormat = "nyrexvj-collab-users";
constexpr int kUsersVersion = 1;
constexpr const char* kInvitePrefix = "nvjc1-";
constexpr const char* kInviteTlsMark = "-tls-";

bool keyIsZero(const Key& key) {
    return std::all_of(key.begin(), key.end(), [](std::uint8_t value) { return value == 0; });
}

std::string lowerAscii(std::string text) {
    std::transform(text.begin(), text.end(), text.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return text;
}

}

RandomSource systemRandom() {
    return [](unsigned char* out, size_t size) { return platform::secureRandomBytes(out, size); };
}

std::string UserTable::cleanName(const std::string& name) {
    return cleanText(name, kMaxNameBytes, true);
}

bool UserTable::add(const std::string& name, Role role, const RandomSource& random, UserRecord& created, std::string& error) {
    const std::string clean = cleanName(name);
    if (clean.empty()) {
        error = "Give the person a name";
        return false;
    }
    if (role == Role::Owner) {
        error = "Only this computer can be the owner";
        return false;
    }
    if (users_.size() >= kMaxUsers) {
        error = "There are already eight people";
        return false;
    }
    for (const UserRecord& user : users_) {
        if (lowerAscii(user.name) == lowerAscii(clean)) {
            error = "This name is already used";
            return false;
        }
    }
    UserRecord record;
    for (int attempt = 0; attempt < 8; ++attempt) {
        const std::string id = makeUserId(random);
        if (id.empty()) {
            error = "No secure random numbers are available";
            return false;
        }
        if (find(id) == nullptr) {
            record.id = id;
            break;
        }
    }
    if (record.id.empty()) {
        error = "Could not make a new identity";
        return false;
    }
    if (!random(record.key.data(), record.key.size()) || keyIsZero(record.key)) {
        error = "No secure random numbers are available";
        return false;
    }
    record.name = clean;
    record.role = role;
    users_.push_back(record);
    created = record;
    return true;
}

const UserRecord* UserTable::find(const std::string& id) const {
    for (const UserRecord& user : users_) {
        if (user.id == id) {
            return &user;
        }
    }
    return nullptr;
}

bool UserTable::remove(const std::string& id) {
    const auto it = std::find_if(users_.begin(), users_.end(), [&](const UserRecord& user) { return user.id == id; });
    if (it == users_.end()) {
        return false;
    }
    users_.erase(it);
    return true;
}

bool UserTable::setRole(const std::string& id, Role role) {
    if (role == Role::Owner) {
        return false;
    }
    for (UserRecord& user : users_) {
        if (user.id == id) {
            user.role = role;
            return true;
        }
    }
    return false;
}

std::string UserTable::toJson() const {
    Json doc;
    doc["format"] = kUsersFormat;
    doc["version"] = kUsersVersion;
    Json list = Json::array();
    for (const UserRecord& user : users_) {
        Json entry;
        entry["id"] = user.id;
        entry["name"] = user.name;
        entry["role"] = roleName(user.role);
        entry["key"] = hexEncode(user.key.data(), user.key.size());
        list.push_back(entry);
    }
    doc["users"] = list;
    return jsonText(doc, 2);
}

bool UserTable::fromJson(const std::string& text, std::string& error) {
    if (text.size() > 64 * 1024) {
        error = "The people file is too large";
        return false;
    }
    const Json doc = Json::parse(text, nullptr, false);
    if (doc.is_discarded() || !doc.is_object()) {
        error = "The people file is not valid";
        return false;
    }
    const auto format = doc.find("format");
    const auto version = doc.find("version");
    const auto list = doc.find("users");
    if (format == doc.end() || !format->is_string() || format->get<std::string>() != kUsersFormat || version == doc.end() || !version->is_number_integer() || version->get<int>() != kUsersVersion || list == doc.end() || !list->is_array()) {
        error = "The people file has the wrong format";
        return false;
    }
    if (list->size() > kMaxUsers) {
        error = "The people file has too many people";
        return false;
    }
    std::vector<UserRecord> loaded;
    for (const Json& entry : *list) {
        if (!entry.is_object()) {
            error = "The people file has a wrong entry";
            return false;
        }
        UserRecord record;
        std::string roleText;
        std::string keyText;
        if (!readString(entry, "id", record.id, kUserIdChars) || !validUserId(record.id) || !readString(entry, "name", record.name, kMaxNameBytes) || !readString(entry, "role", roleText, 16) || !roleFromName(roleText, record.role) || record.role == Role::Owner || !readString(entry, "key", keyText, 64)) {
            error = "The people file has a wrong entry";
            return false;
        }
        std::vector<unsigned char> raw;
        if (!hexDecode(keyText, raw) || raw.size() != record.key.size()) {
            error = "The people file has a wrong key";
            return false;
        }
        std::copy(raw.begin(), raw.end(), record.key.begin());
        if (keyIsZero(record.key) || cleanName(record.name) != record.name || record.name.empty()) {
            error = "The people file has a wrong entry";
            return false;
        }
        for (const UserRecord& other : loaded) {
            if (other.id == record.id || lowerAscii(other.name) == lowerAscii(record.name)) {
                error = "The people file has a name or identity twice";
                return false;
            }
        }
        loaded.push_back(record);
    }
    users_ = std::move(loaded);
    return true;
}

std::string UserTable::inviteText(const UserRecord& user) {
    return std::string(kInvitePrefix) + user.id + "-" + hexEncode(user.key.data(), user.key.size());
}

std::string UserTable::inviteText(const UserRecord& user, const std::string& tlsFingerprint) {
    std::string text = inviteText(user);
    if (tlsFingerprint.size() == 64) {
        text += std::string(kInviteTlsMark) + tlsFingerprint;
    }
    return text;
}

bool UserTable::parseInvite(const std::string& text, std::string& id, Key& key) {
    std::string fingerprint;
    return parseInvite(text, id, key, fingerprint);
}

bool UserTable::parseInvite(const std::string& text, std::string& id, Key& key, std::string& tlsFingerprint) {
    std::string cleaned;
    for (const char c : text) {
        if (std::isspace(static_cast<unsigned char>(c)) == 0) {
            cleaned.push_back(c);
        }
    }
    std::string pin;
    const size_t mark = cleaned.find(kInviteTlsMark);
    if (mark != std::string::npos) {
        pin = cleaned.substr(mark + std::char_traits<char>::length(kInviteTlsMark));
        cleaned.erase(mark);
        if (pin.size() != 64) {
            return false;
        }
        for (char& c : pin) {
            if (std::isxdigit(static_cast<unsigned char>(c)) == 0) {
                return false;
            }
            c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        }
    }
    const size_t prefix = std::char_traits<char>::length(kInvitePrefix);
    if (cleaned.size() != prefix + kUserIdChars + 1 + key.size() * 2 || cleaned.compare(0, prefix, kInvitePrefix) != 0 || cleaned[prefix + kUserIdChars] != '-') {
        return false;
    }
    const std::string userId = cleaned.substr(prefix, kUserIdChars);
    if (!validUserId(userId)) {
        return false;
    }
    std::vector<unsigned char> raw;
    if (!hexDecode(cleaned.substr(prefix + kUserIdChars + 1), raw) || raw.size() != key.size()) {
        return false;
    }
    Key parsed{};
    std::copy(raw.begin(), raw.end(), parsed.begin());
    if (keyIsZero(parsed)) {
        return false;
    }
    id = userId;
    key = parsed;
    tlsFingerprint = pin;
    return true;
}

}
