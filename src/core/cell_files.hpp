#pragma once

#include "core/composition.hpp"

#include <filesystem>
#include <string>
#include <vector>

namespace nvj::cellfile {

constexpr std::size_t kMaxFileBytes = 4u * 1024u * 1024u;

std::filesystem::path cellsFolder();
std::filesystem::path columnsFolder();
bool validName(const std::string& name);

std::string columnToText(const Composition& comp, int column);
bool columnFromText(const std::string& text, Composition& comp, int column, std::string& error, std::vector<std::string>* warnings = nullptr);

bool saveCell(const std::filesystem::path& folder, const std::string& name, const Layer& layer, int column, std::string& error);
bool loadCell(const std::filesystem::path& folder, const std::string& name, Layer& layer, int column, std::string& error);
bool saveColumn(const std::filesystem::path& folder, const std::string& name, const Composition& comp, int column, std::string& error);
bool loadColumn(const std::filesystem::path& folder, const std::string& name, Composition& comp, int column, std::string& error);
std::vector<std::string> listSaved(const std::filesystem::path& folder, const char* extension);

struct PickedCell {
    int layer = 0;
    int column = 0;
};
int buildColumnFromCells(Composition& comp, const std::vector<PickedCell>& picked);

struct SlideshowResult {
    int placed = 0;
    int first = -1;
    int last = -1;
};
SlideshowResult placeSlideshow(Layer& layer, const std::vector<int>& clips, int startColumn, int beats, float fadeSeconds);

}
