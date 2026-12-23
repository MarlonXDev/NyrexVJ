#include "core/transition_names.hpp"

#include "core/composition.hpp"

#include <deque>
#include <mutex>
#include <unordered_map>

namespace nvj {

namespace {

struct NameTable {
    std::mutex mutex;
    std::deque<std::string> names;
    std::unordered_map<std::string, int> places;
};

NameTable& nameTable() {
    static NameTable table;
    return table;
}

}

bool isTransitionLibraryName(const std::string& name) {
    return name.size() <= kMaxTransitionName && name.size() > std::char_traits<char>::length(kTransitionPrefix) && name.rfind(kTransitionPrefix, 0) == 0 && name.find('\0') == std::string::npos;
}

int namedTransition(const std::string& name) {
    if (!isTransitionLibraryName(name)) {
        return -1;
    }
    NameTable& table = nameTable();
    std::lock_guard<std::mutex> lock(table.mutex);
    const auto found = table.places.find(name);
    if (found != table.places.end()) {
        return found->second;
    }
    if (table.names.size() >= kMaxNamedTransitions) {
        return -1;
    }
    const int type = kNamedTransitionBase + static_cast<int>(table.names.size());
    table.names.push_back(name);
    table.places.emplace(name, type);
    return type;
}

bool isNamedTransition(int type) {
    if (type < kNamedTransitionBase) {
        return false;
    }
    NameTable& table = nameTable();
    std::lock_guard<std::mutex> lock(table.mutex);
    return static_cast<size_t>(type - kNamedTransitionBase) < table.names.size();
}

const std::string& namedTransitionName(int type) {
    static const std::string none;
    if (type < kNamedTransitionBase) {
        return none;
    }
    NameTable& table = nameTable();
    std::lock_guard<std::mutex> lock(table.mutex);
    const size_t index = static_cast<size_t>(type - kNamedTransitionBase);
    return index < table.names.size() ? table.names[index] : none;
}

bool knownTransition(int type) {
    return (type >= 0 && type < TransitionTypeCount) || isNamedTransition(type);
}

}
