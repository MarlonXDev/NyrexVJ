#include "core/lineup_json.hpp"

#include "core/show_schedule.hpp"

#include <nlohmann/json.hpp>

#include <cmath>

namespace nvj {

namespace {

using Json = nlohmann::json;

std::string textOf(const Json& item, const char* key) {
    const auto found = item.find(key);
    return found != item.end() && found->is_string() ? found->get<std::string>() : std::string();
}

int indexOf(const Json& item, const char* key) {
    const auto found = item.find(key);
    if (found == item.end() || !found->is_number_integer()) {
        return -1;
    }
    const long long value = found->get<long long>();
    return value >= 1 && value <= 100000 ? static_cast<int>(value) - 1 : -1;
}

Json colorToJson(const std::array<float, 3>& color) {
    Json list = Json::array();
    for (const float part : color) {
        list.push_back(std::round(static_cast<double>(part) * 10000.0) / 10000.0);
    }
    return list;
}

void colorFromJson(const Json& item, const char* key, std::array<float, 3>& color) {
    const auto found = item.find(key);
    if (found == item.end() || !found->is_array() || found->size() != color.size()) {
        return;
    }
    for (const Json& part : *found) {
        if (!part.is_number()) {
            return;
        }
    }
    for (size_t i = 0; i < color.size(); ++i) {
        color[i] = static_cast<float>((*found)[i].get<double>());
    }
}

Json entryToJson(const LineUpEntry& entry) {
    Json item;
    item["id"] = entry.id;
    item["name"] = entry.name;
    if (entry.minutes >= 0) {
        item["time"] = planTimeText(entry.minutes);
    }
    if (entry.deck >= 0) {
        item["deck"] = entry.deck + 1;
    }
    if (entry.column >= 0) {
        item["column"] = entry.column + 1;
    }
    if (!entry.logo.empty()) {
        item["logo"] = entry.logo;
    }
    if (!entry.source.empty()) {
        item["source"] = entry.source;
    }
    if (entry.ownColors) {
        item["colors"] = Json::array({colorToJson(entry.colorA), colorToJson(entry.colorB)});
    }
    if (!entry.note.empty()) {
        item["note"] = entry.note;
    }
    return item;
}

LineUpEntry entryFromJson(const Json& item) {
    LineUpEntry entry;
    const auto id = item.find("id");
    entry.id = id != item.end() && id->is_number_unsigned() && id->get<unsigned long long>() <= 0xFFFFFFu ? id->get<std::uint32_t>() : 0u;
    entry.name = textOf(item, "name");
    entry.minutes = parsePlanTime(textOf(item, "time"));
    entry.deck = indexOf(item, "deck");
    entry.column = indexOf(item, "column");
    entry.logo = textOf(item, "logo");
    entry.source = textOf(item, "source");
    entry.note = textOf(item, "note");
    const auto colors = item.find("colors");
    if (colors != item.end() && colors->is_array() && colors->size() == 2) {
        entry.ownColors = true;
        const Json pair = {{"a", (*colors)[0]}, {"b", (*colors)[1]}};
        colorFromJson(pair, "a", entry.colorA);
        colorFromJson(pair, "b", entry.colorB);
    }
    return entry;
}

void entriesFromJson(const Json& doc, LineUp& lineup, const std::function<void(const Json&, LineUpEntry&)>& finish) {
    lineup.title = textOf(doc, "title");
    const auto list = doc.find("djs");
    if (list == doc.end() || !list->is_array()) {
        return;
    }
    for (const Json& item : *list) {
        if (!item.is_object() || lineup.full()) {
            continue;
        }
        LineUpEntry entry = entryFromJson(item);
        if (finish) {
            finish(item, entry);
        }
        lineup.entries.push_back(std::move(entry));
    }
}

}

Json lineUpToJson(const LineUp& lineup, const LineUpProgress& progress) {
    Json doc;
    if (!lineup.title.empty()) {
        doc["title"] = lineup.title;
    }
    Json list = Json::array();
    for (const LineUpEntry& entry : lineup.entries) {
        list.push_back(entryToJson(entry));
    }
    doc["djs"] = list;
    if (progress.playing != 0) {
        doc["playing"] = progress.playing;
        doc["since"] = progress.since;
    }
    return doc;
}

void lineUpFromJson(const Json& doc, LineUp& lineup, LineUpProgress& progress, int deckCount, int columnCount) {
    lineup = LineUp{};
    progress = LineUpProgress{};
    if (!doc.is_object()) {
        return;
    }
    entriesFromJson(doc, lineup, {});
    tidyLineUp(lineup, deckCount, columnCount);
    const auto playing = doc.find("playing");
    const auto since = doc.find("since");
    if (playing != doc.end() && playing->is_number_unsigned() && since != doc.end() && since->is_number_integer()) {
        progress.playing = playing->get<unsigned long long>() <= 0xFFFFFFFFull ? playing->get<std::uint32_t>() : 0u;
        progress.since = since->get<std::int64_t>();
        if (lineup.indexOf(progress.playing) < 0) {
            progress = LineUpProgress{};
        }
    }
}

std::string lineUpFileText(const LineUp& lineup, const std::function<std::string(int deck)>& deckName) {
    Json doc = lineUpToJson(lineup, LineUpProgress{});
    doc["format"] = kLineUpFormat;
    doc["version"] = kLineUpVersion;
    for (size_t i = 0; i < lineup.entries.size(); ++i) {
        const int deck = lineup.entries[i].deck;
        const std::string name = deck >= 0 && deckName ? deckName(deck) : std::string();
        if (!name.empty()) {
            doc["djs"][i]["deckName"] = name;
        }
    }
    return doc.dump(2, ' ', false, Json::error_handler_t::replace);
}

bool lineUpFromFileText(const std::string& text, const std::function<int(const std::string& name)>& deckByName, int deckCount, int columnCount, LineUp& lineup, std::string& error) {
    if (text.size() > kLineUpFileMax) {
        error = "The file is too large";
        return false;
    }
    const Json doc = Json::parse(text, nullptr, false);
    if (!doc.is_object() || textOf(doc, "format") != kLineUpFormat) {
        error = "This is not a line-up file";
        return false;
    }
    const auto version = doc.find("version");
    if (version == doc.end() || !version->is_number_integer() || version->get<long long>() < 1) {
        error = "This is not a line-up file";
        return false;
    }
    if (version->get<long long>() > kLineUpVersion) {
        error = "This line-up was saved by a newer version of NyrexVJ";
        return false;
    }
    LineUp loaded;
    entriesFromJson(doc, loaded, [&deckByName](const Json& item, LineUpEntry& entry) {
        const std::string name = textOf(item, "deckName");
        const int deck = !name.empty() && deckByName ? deckByName(name) : -1;
        entry.deck = deck >= 0 ? deck : entry.deck;
    });
    tidyLineUp(loaded, deckCount, columnCount);
    lineup = std::move(loaded);
    return true;
}

}
