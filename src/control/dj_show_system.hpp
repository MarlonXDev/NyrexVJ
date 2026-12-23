#pragma once

#include "control/control_system.hpp"
#include "core/delay_line.hpp"
#include "core/dj_show.hpp"

#include <filesystem>
#include <string>

namespace nvj {

class DjShowStore {
public:
    explicit DjShowStore(std::filesystem::path path = {});
    ~DjShowStore();

    DjShowStore(const DjShowStore&) = delete;
    DjShowStore& operator=(const DjShowStore&) = delete;

    bool load();
    bool save();
    void update(double dt);
    void setLibrary(const DjLibrary& library);
    const DjLibrary& library() const { return library_; }
    bool dirty() const { return dirty_; }
    bool loaded() const { return loaded_; }
    bool damaged() const { return damaged_; }
    const std::filesystem::path& path() const { return path_; }
    void setPath(std::filesystem::path path) { path_ = std::move(path); }

    static bool exportSet(const std::filesystem::path& path, const DjSet& set, std::string& error);
    static bool importSet(const std::filesystem::path& path, DjSet& set, std::string& error);

private:
    std::filesystem::path path_;
    DjLibrary library_;
    bool dirty_ = false;
    bool loaded_ = false;
    bool damaged_ = false;
    double dirtyFor_ = 0.0;
};

DjTargetKind djTargetKindOf(const std::string& target);

class DjShowSystem final : private ControlTap, private DjShowHost {
public:
    explicit DjShowSystem(ControlSystem& control, std::filesystem::path path = {});
    ~DjShowSystem();

    void load();
    void configure(DjMode mode, const std::string& activeSet);
    void update(DjFrame frame);

    void setLibrary(const DjLibrary& library);
    const DjLibrary& library() const { return store_.library(); }
    const DjShowStore& store() const { return store_; }
    DjShowStore& store() { return store_; }
    DjShowRunner& runner() { return runner_; }
    const DjShowRunner& runner() const { return runner_; }
    const std::string& activeSet() const { return activeSet_; }
    double time() const { return time_; }

    void startLearn();
    void cancelLearn();
    bool learning() const { return learning_; }
    bool takeLearned(DjTrigger& trigger);

    unsigned long long tapped() const { return tapped_; }

    bool title(const std::string& text);
    void clearTitle() { lastTitle_.clear(); }
    void setTitleDelay(double seconds);
    const std::string& lastTitle() const { return lastTitle_; }
    unsigned long long titles() const { return titles_; }
    void pollTitleFile(const std::string& path, double dt);

private:
    void showTitle(const std::string& clean);
    void releaseTitles();

    std::string lastTitle_;
    std::string newestTitle_;
    DelayLine<std::string> titleDelay_{64};
    unsigned long long titles_ = 0;
    double titleWait_ = 0.0;
    std::string titleFileText_;
    void midi(const MidiMessage& message) override;
    void osc(const OscMessage& message) override;
    DjTargetKind kind(const std::string& target) const override;
    bool read(const std::string& target, float& value) const override;
    bool write(const std::string& target, float value, bool exactLaunch) override;

    void applyActive();

    ControlSystem& control_;
    DjShowStore store_;
    DjShowRunner runner_;
    std::string activeSet_;
    std::string appliedSet_;
    bool applied_ = false;
    double time_ = 0.0;
    bool learning_ = false;
    bool haveLearned_ = false;
    DjTrigger learned_;
    unsigned long long tapped_ = 0;
};

}
