#pragma once

#include <algorithm>
#include <cstddef>
#include <deque>
#include <string>
#include <utility>
#include <vector>

namespace nvj {

constexpr size_t kMaxGraphComments = 32;
constexpr size_t kMaxCommentBytes = 200;
constexpr int kCommentColours = 6;
constexpr float kCommentMinSize = 60.0f;
constexpr float kCommentMaxSize = 4000.0f;
constexpr float kCanvasLimit = 100000.0f;
constexpr size_t kHistoryDepth = 64;
constexpr size_t kSearchLimit = 50;
constexpr size_t kMaxClipboardBytes = 256u * 1024u;

struct GraphComment {
    int id = 0;
    float x = 0.0f;
    float y = 0.0f;
    float w = 240.0f;
    float h = 120.0f;
    int colour = 0;
    std::string text;
    bool operator==(const GraphComment&) const = default;
};

std::string cleanCommentText(const std::string& text);
void clampComment(GraphComment& comment);
int addGraphComment(std::vector<GraphComment>& comments, float x, float y, const std::string& text);
bool removeGraphComment(std::vector<GraphComment>& comments, int id);
GraphComment* findGraphComment(std::vector<GraphComment>& comments, int id);
const GraphComment* findGraphComment(const std::vector<GraphComment>& comments, int id);
bool commentContains(const GraphComment& comment, float x, float y);
bool commentCoversRect(const GraphComment& comment, float x, float y, float w, float h);

struct LayoutPoint {
    float x = 0.0f;
    float y = 0.0f;
};

struct LayoutSpec {
    float columnWidth = 240.0f;
    float rowGap = 24.0f;
    float originX = 0.0f;
    float originY = 0.0f;
    float defaultHeight = 90.0f;
};

std::vector<LayoutPoint> layoutLayers(size_t count, const std::vector<std::pair<int, int>>& edges, const std::vector<float>& heights, const LayoutSpec& spec = {});

struct SearchHit {
    size_t index = 0;
    int score = 0;
};

std::vector<SearchHit> searchRank(const std::vector<std::string>& items, const std::string& query, size_t limit = kSearchLimit);

enum class IssueLevel { Error, Warning };

struct GraphIssue {
    IssueLevel level = IssueLevel::Error;
    std::string node;
    std::string message;
    bool operator==(const GraphIssue&) const = default;
};

bool hasErrors(const std::vector<GraphIssue>& issues);

template <typename T>
class History {
public:
    explicit History(size_t depth = kHistoryDepth) : depth_(depth == 0 ? 1 : depth) {}

    void clear() {
        undo_.clear();
        redo_.clear();
    }

    template <typename Change>
    void rewrite(Change change) {
        for (std::deque<T>* steps : {&undo_, &redo_}) {
            for (T& step : *steps) {
                change(step);
            }
        }
    }

    void record(const T& before) {
        undo_.push_back(before);
        while (undo_.size() > depth_) {
            undo_.pop_front();
        }
        redo_.clear();
    }

    bool undo(T& current) {
        if (undo_.empty()) {
            return false;
        }
        redo_.push_back(current);
        while (redo_.size() > depth_) {
            redo_.pop_front();
        }
        current = std::move(undo_.back());
        undo_.pop_back();
        return true;
    }

    bool redo(T& current) {
        if (redo_.empty()) {
            return false;
        }
        undo_.push_back(current);
        while (undo_.size() > depth_) {
            undo_.pop_front();
        }
        current = std::move(redo_.back());
        redo_.pop_back();
        return true;
    }

    bool canUndo() const { return !undo_.empty(); }
    bool canRedo() const { return !redo_.empty(); }
    size_t undoCount() const { return undo_.size(); }
    size_t redoCount() const { return redo_.size(); }
    size_t depth() const { return depth_; }

private:
    size_t depth_;
    std::deque<T> undo_;
    std::deque<T> redo_;
};

}
