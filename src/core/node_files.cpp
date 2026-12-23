#include "core/node_files.hpp"

#include "core/color_lut.hpp"
#include "core/log.hpp"
#include "core/node_transition.hpp"
#include "core/recovery.hpp"
#include "core/utf.hpp"
#include "core/venue_setup.hpp"

#include <algorithm>
#include <cctype>
#include <functional>
#include <map>
#include <set>

namespace nvj {

namespace fs = std::filesystem;

namespace {

fs::path utf8Path(const std::string& text) {
    return fs::path(std::u8string(text.begin(), text.end()));
}

std::string utf8String(const fs::path& path) {
    return utf::fromPath(path);
}

std::string lower(const std::string& text) {
    std::string out = text;
    std::transform(out.begin(), out.end(), out.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return out;
}

constexpr std::uintmax_t kMaxCarriedBytes = 64u * 1024u * 1024u;

using FindPicture = std::function<fs::path(const std::string&)>;

void eachNode(GraphDocument& graph, const std::function<void(GraphNode&)>& visit) {
    for (GraphNode& node : graph.nodes) {
        visit(node);
    }
    for (GraphDocument& body : graph.subgraphs) {
        for (GraphNode& node : body.nodes) {
            visit(node);
        }
    }
}

bool isFile(const fs::path& path) {
    std::error_code ec;
    return !path.empty() && fs::is_regular_file(path, ec);
}

bool isPicture(const fs::path& path) {
    const std::string kind = lower(utf8String(path.extension()));
    return isFile(path) && (kind == ".png" || kind == ".jpg" || kind == ".jpeg" || kind == ".bmp" || kind == ".tga" || kind == ".gif" || kind == ".tif" || kind == ".tiff" || kind == ".webp");
}

bool carryFile(const fs::path& from, const fs::path& to) {
    std::error_code ec;
    if (fs::equivalent(from, to, ec)) {
        return true;
    }
    const std::uintmax_t size = fs::file_size(from, ec);
    if (ec || size > kMaxCarriedBytes) {
        return false;
    }
    fs::create_directories(to.parent_path(), ec);
    return fs::copy_file(from, to, fs::copy_options::overwrite_existing, ec) && !ec;
}

std::string freeName(const fs::path& file, const std::function<bool(const std::string&)>& taken) {
    std::string name = utf8String(file.filename());
    for (int n = 2; n < 1000 && taken(name); ++n) {
        name = utf8String(file.stem()) + " " + std::to_string(n) + utf8String(file.extension());
    }
    return name;
}

int carryPictures(GraphDocument& graph, const fs::path& into, const std::string& prefix, bool replace, const FindPicture& find) {
    std::map<fs::path, std::string> placed;
    std::set<std::string> used;
    eachNode(graph, [&](GraphNode& node) {
        const fs::path from = node.type == "image" && !node.code.empty() ? find(node.code) : fs::path();
        if (!isPicture(from)) {
            return;
        }
        if (placed.count(from) == 0) {
            const std::string name = freeName(from, [&](const std::string& wanted) { return used.count(lower(wanted)) > 0 || (!replace && isFile(into / utf8Path(wanted))); });
            if (!carryFile(from, into / utf8Path(name))) {
                return;
            }
            used.insert(lower(name));
            placed[from] = prefix.empty() ? utf8String(into / utf8Path(name)) : prefix + name;
        }
        node.code = placed[from];
    });
    return static_cast<int>(placed.size());
}

int carryLuts(GraphDocument& graph, const fs::path& from, const fs::path& to, bool replace) {
    std::set<std::string> done;
    int carried = 0;
    eachNode(graph, [&](GraphNode& node) {
        if (node.type != "lut" || !safeCubeName(node.code) || !done.insert(node.code).second) {
            return;
        }
        const fs::path name = utf8Path(node.code);
        carried += isFile(from / name) && (replace || !isFile(to / name)) && carryFile(from / name, to / name) ? 1 : 0;
    });
    return carried;
}

}

std::string graphFilesFolder(const std::string& name) {
    return name + " files";
}

fs::path graphsFolder() {
    fs::path folder = utf8Path(graphDirectory());
    std::error_code ec;
    fs::create_directories(folder, ec);
    return folder;
}

std::string sanitizeGraphName(const std::string& name) {
    return sanitizeVenueName(name);
}

fs::path graphPath(const fs::path& folder, const std::string& name, GraphMode mode) {
    const std::string clean = sanitizeGraphName(name);
    return folder / utf8Path(graphFileNameFor(clean, mode));
}

fs::path findGraphPath(const fs::path& folder, const std::string& name) {
    std::error_code ec;
    for (GraphMode mode : {GraphMode::Effect, GraphMode::Transition, GraphMode::Source, GraphMode::Mixer}) {
        const fs::path path = graphPath(folder, name, mode);
        if (fs::is_regular_file(path, ec)) {
            return path;
        }
    }
    return fs::path();
}

std::vector<GraphFileInfo> scanGraphFiles(const fs::path& folder, bool includeTransitions) {
    std::vector<GraphFileInfo> files;
    std::error_code ec;
    for (fs::directory_iterator it(folder, ec), end; !ec && it != end; it.increment(ec)) {
        std::error_code entryEc;
        if (!it->is_regular_file(entryEc) || entryEc) {
            continue;
        }
        const std::string name = utf8String(it->path().filename());
        GraphMode mode = GraphMode::Effect;
        if (!graphFileModeOf(name, mode) || (mode != GraphMode::Effect && !includeTransitions)) {
            continue;
        }
        GraphFileInfo info;
        info.transition = mode != GraphMode::Effect;
        info.mode = mode;
        info.stem = utf8String(it->path().stem());
        info.path = it->path();
        info.bytes = static_cast<unsigned long long>(it->file_size(entryEc));
        const auto time = fs::last_write_time(it->path(), entryEc);
        info.stamp = entryEc ? 0 : static_cast<long long>(time.time_since_epoch().count());
        files.push_back(std::move(info));
    }
    std::sort(files.begin(), files.end(), [](const GraphFileInfo& a, const GraphFileInfo& b) {
        const std::string la = lower(a.stem);
        const std::string lb = lower(b.stem);
        return la != lb ? la < lb : a.stem < b.stem;
    });
    if (files.size() > kMaxNodeEffects) {
        files.resize(kMaxNodeEffects);
    }
    return files;
}

bool graphExists(const fs::path& folder, const std::string& name) {
    if (sanitizeGraphName(name).empty()) {
        return false;
    }
    return !findGraphPath(folder, name).empty();
}

std::string uniqueGraphName(const fs::path& folder, const std::string& wanted) {
    std::string base = sanitizeGraphName(wanted);
    if (base.empty()) {
        base = "Effect";
    }
    if (!graphExists(folder, base)) {
        return base;
    }
    utf::clamp(base, 54);
    for (int n = 2; n < 1000; ++n) {
        const std::string candidate = sanitizeGraphName(base + " " + std::to_string(n));
        if (!graphExists(folder, candidate)) {
            return candidate;
        }
    }
    return base + " copy";
}

bool readGraphFile(const fs::path& file, GraphDocument& graph, std::string& error) {
    std::error_code ec;
    if (!fs::is_regular_file(file, ec)) {
        error = "The effect file was not found";
        return false;
    }
    const std::uintmax_t size = fs::file_size(file, ec);
    if (ec || size > kMaxGraphFileBytes) {
        error = "The effect file is larger than 256 KiB";
        return false;
    }
    std::string text;
    if (!readWholeFile(file, text)) {
        error = "The file could not be read";
        return false;
    }
    return graphFromJson(text, graph, error);
}

bool saveGraph(const fs::path& folder, const std::string& name, const GraphDocument& graph, std::string& error) {
    const std::string clean = sanitizeGraphName(name);
    if (clean.empty()) {
        error = "Please enter a name";
        return false;
    }
    std::error_code ec;
    fs::create_directories(folder, ec);
    GraphDocument copy = graph;
    copy.name = clean;
    const std::string text = graphToJson(copy);
    if (text.size() > kMaxGraphFileBytes) {
        error = "The effect file is larger than 256 KiB";
        return false;
    }
    const fs::path existing = findGraphPath(folder, clean);
    const fs::path target = graphPath(folder, clean, graph.mode);
    if (!existing.empty() && existing != target) {
        error = "A graph with this name already exists";
        return false;
    }
    if (!writeFileAtomic(target, text)) {
        error = "The file could not be written";
        return false;
    }
    return true;
}

bool deleteGraph(const fs::path& folder, const std::string& name, std::string& error) {
    if (!graphExists(folder, name)) {
        error = "The effect file was not found";
        return false;
    }
    std::error_code ec;
    if (!fs::remove(findGraphPath(folder, name), ec) || ec) {
        error = "The file could not be deleted";
        return false;
    }
    return true;
}

fs::path pictureBeside(const fs::path& folder, const std::string& picture) {
    const size_t cut = picture.find_last_of("/\\");
    if (cut == std::string::npos || cut == 0) {
        return fs::path();
    }
    const size_t before = picture.find_last_of("/\\", cut - 1);
    const size_t start = before == std::string::npos ? 0 : before + 1;
    const std::string parent = picture.substr(start, cut - start);
    const std::string name = picture.substr(cut + 1);
    const auto plain = [](const std::string& part) { return !part.empty() && part != "." && part != ".." && part.find(':') == std::string::npos; };
    return plain(parent) && plain(name) ? folder / utf8Path(parent) / utf8Path(name) : fs::path();
}

int keepGraphFiles(GraphDocument& graph, const fs::path& folder, const std::string& name, const fs::path& luts) {
    const fs::path own = folder / utf8Path(graphFilesFolder(name));
    const int pictures = carryPictures(graph, own, std::string(), false, [&own](const std::string& picture) {
        const fs::path from = utf8Path(picture);
        return from.parent_path() == own ? fs::path() : from;
    });
    return pictures + (luts.empty() ? 0 : carryLuts(graph, luts, own, true));
}

bool exportGraph(const fs::path& folder, const std::string& name, const fs::path& destination, std::string& error, const fs::path& luts) {
    GraphDocument graph;
    if (!readGraphFile(findGraphPath(folder, name), graph, error)) {
        return false;
    }
    if (destination.empty()) {
        error = "Please enter a file name";
        return false;
    }
    fs::path target = destination;
    std::error_code ec;
    if (fs::is_directory(target, ec)) {
        target /= utf8Path(graphFileNameFor(sanitizeGraphName(name), graph.mode));
    }
    if (target.extension().empty()) {
        target += graphFileExtension(graph.mode);
    }
    if (!target.parent_path().empty()) {
        fs::create_directories(target.parent_path(), ec);
    }
    const std::string files = graphFilesFolder(utf8String(target.stem()));
    carryPictures(graph, target.parent_path() / utf8Path(files), files + "/", true, [&folder](const std::string& picture) {
        const fs::path from = utf8Path(picture);
        return isFile(from) ? from : pictureBeside(folder, picture);
    });
    if (!luts.empty()) {
        carryLuts(graph, luts, target.parent_path() / utf8Path(files), true);
    }
    if (!writeFileAtomic(target, graphToJson(graph))) {
        error = "Could not write the file";
        return false;
    }
    return true;
}

bool importGraph(const fs::path& folder, const fs::path& source, std::string& importedName, std::string& error, const fs::path& luts) {
    GraphDocument graph;
    if (!readGraphFile(source, graph, error)) {
        return false;
    }
    std::string wanted = graph.name.empty() ? utf8String(source.stem()) : graph.name;
    importedName = uniqueGraphName(folder, wanted);
    const fs::path beside = source.parent_path();
    carryPictures(graph, folder / utf8Path(graphFilesFolder(importedName)), std::string(), false, [&beside](const std::string& picture) {
        const fs::path known = utf8Path(picture);
        return known.is_absolute() && isFile(known) ? fs::path() : pictureBeside(beside, picture);
    });
    if (!luts.empty()) {
        carryLuts(graph, beside / utf8Path(graphFilesFolder(utf8String(source.stem()))), luts, false);
        carryLuts(graph, beside / utf8Path(graphFilesFolder(sanitizeGraphName(graph.name))), luts, false);
    }
    return saveGraph(folder, importedName, graph, error);
}

int writeExampleGraphs(const fs::path& folder, const fs::path& shaders) {
    int written = 0;
    for (const ExampleGraph& example : exampleGraphs()) {
        if (graphExists(folder, example.name)) {
            continue;
        }
        std::string error;
        GraphDocument graph = example.build();
        arrangeGraph(graph);
        if (saveGraph(folder, example.name, graph, error)) {
            ++written;
            if (!shaders.empty()) {
                saveGraphShader(shaders, example.name, graph, error);
            }
        }
    }
    return written;
}

}
