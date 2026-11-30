#include "core/graph_workspace.hpp"

#include "core/graph_workspace_json.hpp"

#include <cmath>

namespace nvj {

namespace {

float clampFinite(float value, float low, float high, float fallback) {
    if (!std::isfinite(value)) {
        return fallback;
    }
    return std::clamp(value, low, high);
}

char lowerAscii(char c) {
    return (c >= 'A' && c <= 'Z') ? static_cast<char>(c - 'A' + 'a') : c;
}

std::string lowerText(const std::string& text) {
    std::string out = text;
    for (char& c : out) {
        c = lowerAscii(c);
    }
    return out;
}

bool wordStart(const std::string& text, size_t position) {
    if (position == 0) {
        return true;
    }
    const char before = text[position - 1];
    return before == ' ' || before == '_' || before == '-' || before == '/' || before == ':' || before == '.';
}

int scoreToken(const std::string& hay, const std::string& token) {
    if (token.empty()) {
        return 0;
    }
    if (hay == token) {
        return 1000;
    }
    const size_t first = hay.find(token);
    if (first != std::string::npos) {
        size_t at = first;
        while (at != std::string::npos) {
            if (wordStart(hay, at)) {
                return at == 0 ? 800 : 600 - static_cast<int>(std::min<size_t>(at, 100));
            }
            at = hay.find(token, at + 1);
        }
        return 400 - static_cast<int>(std::min<size_t>(first, 100));
    }
    size_t cursor = 0;
    size_t gaps = 0;
    size_t last = 0;
    for (size_t i = 0; i < token.size(); ++i) {
        const size_t found = hay.find(token[i], cursor);
        if (found == std::string::npos) {
            return -1;
        }
        if (i > 0) {
            gaps += found - last - 1;
        }
        last = found;
        cursor = found + 1;
    }
    return std::max(10, 200 - static_cast<int>(std::min<size_t>(gaps, 180)));
}

}

std::string cleanCommentText(const std::string& text) {
    std::string out;
    out.reserve(std::min(text.size(), kMaxCommentBytes));
    for (size_t i = 0; i < text.size(); ++i) {
        const unsigned char c = static_cast<unsigned char>(text[i]);
        if (c == '\r') {
            continue;
        }
        if (c < 0x20 && c != '\n') {
            continue;
        }
        if (c == 0x7F) {
            continue;
        }
        out.push_back(static_cast<char>(c));
    }
    if (out.size() > kMaxCommentBytes) {
        size_t cut = kMaxCommentBytes;
        while (cut > 0 && (static_cast<unsigned char>(out[cut]) & 0xC0) == 0x80) {
            --cut;
        }
        out.resize(cut);
    }
    return out;
}

void clampComment(GraphComment& comment) {
    comment.x = clampFinite(comment.x, -kCanvasLimit, kCanvasLimit, 0.0f);
    comment.y = clampFinite(comment.y, -kCanvasLimit, kCanvasLimit, 0.0f);
    comment.w = clampFinite(comment.w, kCommentMinSize, kCommentMaxSize, 240.0f);
    comment.h = clampFinite(comment.h, kCommentMinSize, kCommentMaxSize, 120.0f);
    comment.colour = std::clamp(comment.colour, 0, kCommentColours - 1);
    comment.text = cleanCommentText(comment.text);
}

int addGraphComment(std::vector<GraphComment>& comments, float x, float y, const std::string& text) {
    if (comments.size() >= kMaxGraphComments) {
        return 0;
    }
    int next = 1;
    for (const GraphComment& comment : comments) {
        next = std::max(next, comment.id + 1);
    }
    GraphComment comment;
    comment.id = next;
    comment.x = x;
    comment.y = y;
    comment.text = text;
    clampComment(comment);
    comments.push_back(comment);
    return next;
}

bool removeGraphComment(std::vector<GraphComment>& comments, int id) {
    for (size_t i = 0; i < comments.size(); ++i) {
        if (comments[i].id == id) {
            comments.erase(comments.begin() + static_cast<std::ptrdiff_t>(i));
            return true;
        }
    }
    return false;
}

GraphComment* findGraphComment(std::vector<GraphComment>& comments, int id) {
    for (GraphComment& comment : comments) {
        if (comment.id == id) {
            return &comment;
        }
    }
    return nullptr;
}

const GraphComment* findGraphComment(const std::vector<GraphComment>& comments, int id) {
    for (const GraphComment& comment : comments) {
        if (comment.id == id) {
            return &comment;
        }
    }
    return nullptr;
}

bool commentContains(const GraphComment& comment, float x, float y) {
    return x >= comment.x && x <= comment.x + comment.w && y >= comment.y && y <= comment.y + comment.h;
}

bool commentCoversRect(const GraphComment& comment, float x, float y, float w, float h) {
    return x >= comment.x && y >= comment.y && x + w <= comment.x + comment.w && y + h <= comment.y + comment.h;
}

std::vector<LayoutPoint> layoutLayers(size_t count, const std::vector<std::pair<int, int>>& edges, const std::vector<float>& heights, const LayoutSpec& spec) {
    std::vector<LayoutPoint> points(count);
    if (count == 0) {
        return points;
    }
    std::vector<std::pair<int, int>> valid;
    valid.reserve(edges.size());
    for (const auto& edge : edges) {
        if (edge.first >= 0 && edge.second >= 0 && static_cast<size_t>(edge.first) < count && static_cast<size_t>(edge.second) < count && edge.first != edge.second) {
            valid.push_back(edge);
        }
    }
    std::vector<int> column(count, 0);
    const size_t rounds = std::min<size_t>(count, 256);
    for (size_t round = 0; round < rounds; ++round) {
        bool changed = false;
        for (const auto& edge : valid) {
            const int wanted = column[static_cast<size_t>(edge.first)] + 1;
            if (column[static_cast<size_t>(edge.second)] < wanted && wanted < static_cast<int>(rounds) + 1) {
                column[static_cast<size_t>(edge.second)] = wanted;
                changed = true;
            }
        }
        if (!changed) {
            break;
        }
    }
    int columns = 0;
    for (int c : column) {
        columns = std::max(columns, c + 1);
    }
    std::vector<std::vector<size_t>> members(static_cast<size_t>(columns));
    for (size_t i = 0; i < count; ++i) {
        members[static_cast<size_t>(column[i])].push_back(i);
    }
    std::vector<float> row(count, 0.0f);
    for (size_t c = 0; c < members.size(); ++c) {
        std::vector<size_t>& list = members[c];
        if (c > 0) {
            std::vector<std::pair<float, size_t>> keyed;
            keyed.reserve(list.size());
            for (size_t node : list) {
                float sum = 0.0f;
                int n = 0;
                for (const auto& edge : valid) {
                    if (static_cast<size_t>(edge.second) == node && column[static_cast<size_t>(edge.first)] < static_cast<int>(c)) {
                        sum += row[static_cast<size_t>(edge.first)];
                        ++n;
                    }
                }
                keyed.push_back({n > 0 ? sum / static_cast<float>(n) : 1.0e9f, node});
            }
            std::stable_sort(keyed.begin(), keyed.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
            for (size_t i = 0; i < keyed.size(); ++i) {
                list[i] = keyed[i].second;
            }
        }
        float y = spec.originY;
        for (size_t node : list) {
            const float height = node < heights.size() && heights[node] > 0.0f ? heights[node] : spec.defaultHeight;
            points[node].x = spec.originX + static_cast<float>(c) * spec.columnWidth;
            points[node].y = y;
            row[node] = y;
            y += height + spec.rowGap;
        }
    }
    return points;
}

std::vector<SearchHit> searchRank(const std::vector<std::string>& items, const std::string& query, size_t limit) {
    std::vector<SearchHit> hits;
    std::vector<std::string> tokens;
    {
        const std::string lowered = lowerText(query);
        size_t start = 0;
        while (start < lowered.size()) {
            while (start < lowered.size() && lowered[start] == ' ') {
                ++start;
            }
            size_t end = start;
            while (end < lowered.size() && lowered[end] != ' ') {
                ++end;
            }
            if (end > start) {
                tokens.push_back(lowered.substr(start, end - start));
            }
            start = end;
            if (tokens.size() >= 8) {
                break;
            }
        }
    }
    if (tokens.empty()) {
        for (size_t i = 0; i < items.size() && hits.size() < limit; ++i) {
            hits.push_back({i, 0});
        }
        return hits;
    }
    for (size_t i = 0; i < items.size(); ++i) {
        const std::string hay = lowerText(items[i]);
        int total = 0;
        bool all = true;
        for (const std::string& token : tokens) {
            const int score = scoreToken(hay, token);
            if (score < 0) {
                all = false;
                break;
            }
            total += score;
        }
        if (all) {
            hits.push_back({i, total});
        }
    }
    std::stable_sort(hits.begin(), hits.end(), [](const SearchHit& a, const SearchHit& b) { return a.score > b.score; });
    if (hits.size() > limit) {
        hits.resize(limit);
    }
    return hits;
}

bool hasErrors(const std::vector<GraphIssue>& issues) {
    for (const GraphIssue& issue : issues) {
        if (issue.level == IssueLevel::Error) {
            return true;
        }
    }
    return false;
}


nlohmann::json commentsToJson(const std::vector<GraphComment>& comments) {
    nlohmann::json list = nlohmann::json::array();
    for (const GraphComment& comment : comments) {
        list.push_back(nlohmann::json{{"id", comment.id}, {"x", comment.x}, {"y", comment.y}, {"w", comment.w}, {"h", comment.h}, {"colour", comment.colour}, {"text", comment.text}});
    }
    return list;
}

namespace {

bool readNumberField(const nlohmann::json& item, const char* key, float& out) {
    const auto it = item.find(key);
    if (it == item.end() || !it->is_number()) {
        return false;
    }
    const double v = it->get<double>();
    if (!std::isfinite(v)) {
        return false;
    }
    out = static_cast<float>(v);
    return true;
}

}

void commentsFromJson(const nlohmann::json& doc, std::vector<GraphComment>& out) {
    const auto it = doc.find("comments");
    if (it == doc.end() || !it->is_array()) {
        return;
    }
    for (const nlohmann::json& item : *it) {
        if (!item.is_object() || out.size() >= kMaxGraphComments) {
            continue;
        }
        const auto idField = item.find("id");
        if (idField == item.end() || !idField->is_number_integer()) {
            continue;
        }
        const long long id = idField->get<long long>();
        if (id <= 0 || id > 1000000 || findGraphComment(out, static_cast<int>(id))) {
            continue;
        }
        GraphComment comment;
        comment.id = static_cast<int>(id);
        readNumberField(item, "x", comment.x);
        readNumberField(item, "y", comment.y);
        readNumberField(item, "w", comment.w);
        readNumberField(item, "h", comment.h);
        const auto colour = item.find("colour");
        if (colour != item.end() && colour->is_number_integer()) {
            comment.colour = static_cast<int>(std::clamp<long long>(colour->get<long long>(), 0, kCommentColours - 1));
        }
        const auto text = item.find("text");
        if (text != item.end() && text->is_string()) {
            comment.text = text->get<std::string>();
        }
        clampComment(comment);
        out.push_back(std::move(comment));
    }
}

bool readCanvasPosition(const nlohmann::json& item, float& x, float& y) {
    float px = 0.0f;
    float py = 0.0f;
    if (!readNumberField(item, "x", px) || !readNumberField(item, "y", py)) {
        return false;
    }
    x = std::clamp(px, -kCanvasLimit, kCanvasLimit);
    y = std::clamp(py, -kCanvasLimit, kCanvasLimit);
    return true;
}

void writeCanvasPosition(nlohmann::json& item, float x, float y) {
    item["x"] = std::round(static_cast<double>(x) * 10.0) / 10.0;
    item["y"] = std::round(static_cast<double>(y) * 10.0) / 10.0;
}

}
