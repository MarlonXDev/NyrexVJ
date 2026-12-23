#pragma once

#include "core/background_value.hpp"
#include "core/job_pool.hpp"
#include "core/video_transition.hpp"
#include "render/gl_util.hpp"
#include "render/shader_source.hpp"

#include <imgui.h>

#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

namespace nvj {

class App;
struct ClipTransport;
struct DeckSettings;
struct Layer;

std::string transitionKey(int type);
std::string transitionLabel(int type);
std::string deckTransitionLabel(const DeckSettings& settings);
void chooseClipTransition(ClipTransport& clip, const Layer& layer, int type);

struct TransitionWindow {
    enum class Filter { All, Favorites, BuiltIn, Collection, Own, Video };

    struct Entry {
        std::string name;
        std::string title;
        std::string search;
        int builtin = -1;
        size_t def = 0;
        Filter group = Filter::BuiltIn;
    };

    struct Sheet {
        int width = 0;
        int height = 0;
        std::vector<unsigned char> rgba;
        std::unordered_map<std::string, int> cells;
    };

    explicit TransitionWindow(App& owner) : app(owner) {}
    ~TransitionWindow();

    void draw();
    void show(int layer, int column);
    void select(const std::string& name);
    int typeOf(const std::string& name) const;
    void refresh();
    void release();
    void drawDeckControls();

    App& app;
    bool open = false;
    Filter filter = Filter::All;
    std::string selected;
    int layer = -1;
    int column = -1;
    char search[64] = {};
    std::vector<size_t> shown;
    std::vector<Entry> entries;

private:
    void rebuild();
    void applyFilter();
    void serviceSheet();
    void drawFilters();
    void drawGrid();
    bool drawTile(const Entry& entry, float width, bool chosen);
    void drawPicture(const Entry& entry, const ImVec2& from, const ImVec2& to);
    void drawDetails(const Entry& entry);
    void drawAbout(const Entry& entry);
    void drawUse(const Entry& entry);
    void drawControls(const Entry& entry);
    void drawVideo(const Entry& entry);
    void drawNewVideo();
    void saveVideo(const std::string& name, const videotrans::Doc& doc);
    void writeVideo();
    int clipOf(const Entry& entry);

    struct ClipPlace {
        int index = -1;
        int lookedAt = -1;
    };

    std::string applied;
    size_t librarySize = 0;
    std::string language;
    std::unordered_map<std::string, ClipPlace> clipPlaces;
    JobPool files{"Transition files", 1, 64};
    BackgroundValue<std::shared_ptr<const Sheet>> sheetLoad;
    std::shared_ptr<const Sheet> sheet;
    GLuint sheetTexture = 0;
    double previewStart = 0.0;
    std::string previewed;
    char clipSearch[64] = {};
    bool saveWaits = false;
    double saveAt = 0.0;
    std::string saveName;
    videotrans::Doc saveDoc;
};

}
