#include "control/dj_show_system.hpp"

#include "core/log.hpp"

#include <cmath>
#include <fstream>
#include <sstream>
#include <system_error>

namespace nvj {

namespace {

constexpr double kDjSaveDelay = 0.5;

bool writeAtomic(const std::filesystem::path& path, const std::string& text) {
    std::filesystem::path temporary = path;
    temporary += ".tmp";
    {
        std::ofstream file(temporary, std::ios::binary | std::ios::trunc);
        if (!file) {
            return false;
        }
        file << text;
        file.flush();
        if (!file) {
            file.close();
            std::error_code removeEc;
            std::filesystem::remove(temporary, removeEc);
            return false;
        }
    }
    std::error_code ec;
    std::filesystem::rename(temporary, path, ec);
    if (ec) {
        std::filesystem::remove(temporary, ec);
        return false;
    }
    return true;
}

}

DjShowStore::DjShowStore(std::filesystem::path path) : path_(std::move(path)) {
    if (path_.empty()) {
        path_ = std::filesystem::path(userDataDir()) / "djshow.json";
    }
}

DjShowStore::~DjShowStore() {
    if (dirty_) {
        save();
    }
}

bool DjShowStore::load() {
    std::ifstream file(path_, std::ios::binary);
    if (!file) {
        loaded_ = true;
        return false;
    }
    std::ostringstream buffer;
    buffer << file.rdbuf();
    file.close();
    DjLibrary parsed;
    if (!djLibraryFromJson(buffer.str(), parsed)) {
        std::error_code ec;
        std::filesystem::path damagedCopy = path_;
        damagedCopy += ".damaged";
        std::filesystem::copy_file(path_, damagedCopy, std::filesystem::copy_options::overwrite_existing, ec);
        logLine("The DJ show file could not be read. A copy was kept as djshow.json.damaged");
        damaged_ = true;
        loaded_ = true;
        return false;
    }
    library_ = parsed;
    loaded_ = true;
    return true;
}

bool DjShowStore::save() {
    dirty_ = false;
    dirtyFor_ = 0.0;
    return writeAtomic(path_, djLibraryToJson(library_));
}

void DjShowStore::update(double dt) {
    if (!dirty_) {
        return;
    }
    dirtyFor_ += dt;
    if (dirtyFor_ >= kDjSaveDelay) {
        save();
    }
}

void DjShowStore::setLibrary(const DjLibrary& library) {
    if (library == library_) {
        return;
    }
    library_ = library;
    dirty_ = true;
    dirtyFor_ = 0.0;
}

bool DjShowStore::exportSet(const std::filesystem::path& path, const DjSet& set, std::string& error) {
    const std::string text = djSetExport(set);
    if (text.size() > kDjOneMax) {
        error = "The set is too large to export";
        return false;
    }
    if (!writeAtomic(path, text)) {
        error = "The file could not be written";
        return false;
    }
    return true;
}

bool DjShowStore::importSet(const std::filesystem::path& path, DjSet& set, std::string& error) {
    std::error_code ec;
    const auto size = std::filesystem::file_size(path, ec);
    if (ec) {
        error = "The file could not be read";
        return false;
    }
    if (size > kDjOneMax) {
        error = "The file is too large";
        return false;
    }
    std::ifstream file(path, std::ios::binary);
    if (!file) {
        error = "The file could not be read";
        return false;
    }
    std::ostringstream buffer;
    buffer << file.rdbuf();
    if (!djSetImport(buffer.str(), set)) {
        error = "This is not a DJ show set file";
        return false;
    }
    return true;
}

DjTargetKind djTargetKindOf(const std::string& target) {
    const int index = controlTargetIndex(target);
    if (index < 0) {
        return DjTargetKind::Unknown;
    }
    const ControlTarget& info = controlTargets()[static_cast<size_t>(index)];
    if (info.item == ControlItem::Bpm || info.item == ControlItem::Tap || info.item == ControlItem::Resync) {
        return DjTargetKind::Unknown;
    }
    switch (info.kind) {
    case ControlKind::Trigger:
        return DjTargetKind::Trigger;
    case ControlKind::Toggle:
        return DjTargetKind::Toggle;
    case ControlKind::Continuous:
        return DjTargetKind::Continuous;
    }
    return DjTargetKind::Unknown;
}

DjShowSystem::DjShowSystem(ControlSystem& control, std::filesystem::path path) : control_(control), store_(std::move(path)) {
    control_.setTap(this);
}

DjShowSystem::~DjShowSystem() {
    control_.setTap(nullptr);
}

void DjShowSystem::load() {
    store_.load();
    applied_ = false;
}

void DjShowSystem::applyActive() {
    const DjLibrary& library = store_.library();
    const int index = library.find(activeSet_);
    if (index < 0) {
        if (runner_.hasSet()) {
            runner_.clearSet();
        }
    } else {
        runner_.setSet(library.sets[static_cast<size_t>(index)]);
    }
    appliedSet_ = activeSet_;
    applied_ = true;
}

void DjShowSystem::configure(DjMode mode, const std::string& activeSet) {
    activeSet_ = activeSet;
    if (!applied_ || appliedSet_ != activeSet_) {
        applyActive();
    }
    runner_.setMode(mode);
}

void DjShowSystem::setLibrary(const DjLibrary& library) {
    store_.setLibrary(library);
    applyActive();
}

void DjShowSystem::update(DjFrame frame) {
    time_ += frame.dt;
    frame.time = time_;
    store_.update(frame.dt);
    releaseTitles();
    runner_.update(frame, *this);
}

void DjShowSystem::startLearn() {
    learning_ = true;
    haveLearned_ = false;
}

void DjShowSystem::cancelLearn() {
    learning_ = false;
    haveLearned_ = false;
}

bool DjShowSystem::takeLearned(DjTrigger& trigger) {
    if (!haveLearned_) {
        return false;
    }
    trigger = learned_;
    haveLearned_ = false;
    learning_ = false;
    return true;
}

void DjShowSystem::midi(const MidiMessage& message) {
    ++tapped_;
    DjMessage converted;
    converted.status = message.status;
    converted.data1 = message.data1;
    converted.data2 = message.data2;
    if (learning_) {
        const int type = message.status & 0xF0;
        DjTrigger trigger;
        trigger.kind = DjTriggerKind::Midi;
        trigger.channel = (message.status & 0x0F) + 1;
        trigger.number = message.data1 & 0x7F;
        if (type == 0x90 && message.data2 > 0) {
            trigger.midi = DjMidiKind::Note;
        } else if (type == 0xC0) {
            trigger.midi = DjMidiKind::Program;
        } else if (type == 0xB0 && message.data2 >= 64) {
            trigger.midi = DjMidiKind::Controller;
        } else {
            return;
        }
        learned_ = trigger;
        haveLearned_ = true;
        return;
    }
    runner_.push(converted);
}

bool DjShowSystem::title(const std::string& text) {
    const std::string clean = djCleanTitle(text);
    if (clean.empty() || clean == newestTitle_) {
        return false;
    }
    newestTitle_ = clean;
    if (titleDelay_.active()) {
        titleDelay_.push(time_, clean);
    } else {
        showTitle(clean);
    }
    return true;
}

void DjShowSystem::clearTitle() {
    lastTitle_.clear();
    newestTitle_.clear();
    titleDelay_.clear();
}

void DjShowSystem::setTitleDelay(double seconds) {
    const bool delayed = titleDelay_.active();
    if (delayed && !(seconds > 0.0) && titleDelay_.size() > 0) {
        showTitle(newestTitle_);
    }
    titleDelay_.setDelay(seconds);
}

void DjShowSystem::releaseTitles() {
    std::string clean;
    double late = 0.0;
    while (titleDelay_.pop(time_, clean, late)) {
        showTitle(clean);
    }
}

void DjShowSystem::showTitle(const std::string& clean) {
    lastTitle_ = clean;
    ++titles_;
    DjMessage converted;
    converted.title = true;
    converted.text = clean;
    runner_.push(converted);
}

void DjShowSystem::pollTitleFile(const std::string& path, double dt) {
    if (path.empty()) {
        titleFileText_.clear();
        return;
    }
    titleWait_ -= dt;
    if (titleWait_ > 0.0) {
        return;
    }
    titleWait_ = 1.0;
    std::error_code ec;
    const std::filesystem::path file(std::u8string(path.begin(), path.end()));
    if (!std::filesystem::is_regular_file(file, ec) || std::filesystem::file_size(file, ec) > 64u * 1024u) {
        return;
    }
    std::ifstream in(file, std::ios::binary);
    std::string text(4096, '\0');
    in.read(text.data(), static_cast<std::streamsize>(text.size()));
    text.resize(static_cast<size_t>(in.gcount()));
    if (text == titleFileText_) {
        return;
    }
    titleFileText_ = text;
    title(text);
}

void DjShowSystem::osc(const OscMessage& message) {
    ++tapped_;
    if (message.address == kDjTitleAddress) {
        for (const OscArgument& argument : message.arguments) {
            if (argument.type == OscArgument::Type::Text) {
                title(argument.text);
                return;
            }
        }
        return;
    }
    DjMessage converted;
    converted.osc = true;
    converted.address = message.address;
    for (const OscArgument& argument : message.arguments) {
        if (argument.type == OscArgument::Type::Float || argument.type == OscArgument::Type::Int) {
            converted.hasArgument = true;
            converted.argument = argument.number;
            break;
        }
        if (argument.type == OscArgument::Type::True) {
            converted.hasArgument = true;
            converted.argument = 1.0f;
            break;
        }
        if (argument.type == OscArgument::Type::False) {
            converted.hasArgument = true;
            converted.argument = 0.0f;
            break;
        }
    }
    if (learning_) {
        if (converted.address.empty() || converted.address.size() > kDjMaxAddress || converted.address[0] != '/' || (converted.hasArgument && converted.argument <= 0.0f)) {
            return;
        }
        DjTrigger trigger;
        trigger.kind = DjTriggerKind::Osc;
        trigger.address = converted.address;
        learned_ = trigger;
        haveLearned_ = true;
        return;
    }
    runner_.push(converted);
}

DjTargetKind DjShowSystem::kind(const std::string& target) const {
    return djTargetKindOf(target);
}

bool DjShowSystem::read(const std::string& target, float& value) const {
    const int index = controlTargetIndex(target);
    if (index < 0) {
        return false;
    }
    value = control_.router().value(index);
    return true;
}

bool DjShowSystem::write(const std::string& target, float value, bool exactLaunch) {
    const WriteScope scope(control_, WriteSource::Timeline);
    control_.setExactLaunch(exactLaunch);
    const bool done = control_.fireTarget(target, value);
    control_.setExactLaunch(false);
    return done;
}

}
