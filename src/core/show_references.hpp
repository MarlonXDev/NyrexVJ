#pragma once

#include "core/show_package.hpp"

#include <map>
#include <set>
#include <string>
#include <vector>

namespace nvj::show {

struct References {
    std::set<std::string> clips;
    std::set<std::string> effects;
    std::set<std::string> transitions;
    std::set<std::string> mixers;
    std::set<std::string> luts;
    std::set<std::string> masks;
    std::set<std::string> fonts;
    std::set<std::string> subtitles;
    std::set<std::string> nodePictures;
    std::set<std::string> live;
};

using NameMap = std::map<std::string, std::string>;

struct Renames {
    NameMap clips;
    NameMap effects;
    NameMap mixers;
    NameMap luts;
    NameMap masks;
    NameMap fonts;
    NameMap subtitles;
    NameMap nodePictures;

    bool empty() const;
};

bool collectReferences(const std::string& jsonText, References& out, std::string& error);
bool renameReferences(const std::string& jsonText, const NameMap& clips, const NameMap& effects, std::string& out, std::string& error);

bool collectReferencesOf(Kind kind, const std::string& text, References& out, std::string& error);
bool renameReferencesOf(Kind kind, const std::string& text, const Renames& renames, std::string& out, std::string& error);
std::string renamedOwnName(Kind kind, const std::string& text, const std::string& stem, const std::string& newStem);

void collectShaderMediaReferences(const std::string& shaderText, std::set<std::string>& clips);
std::vector<std::string> gltfExternalFiles(const std::string& gltfText);
std::vector<std::string> venueMaskImages(const std::string& venueText);

}
