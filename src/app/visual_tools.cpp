#include "app/app.hpp"
#include "app/look_window.hpp"
#include "app/picture_size.hpp"
#include "app/slice_view.hpp"
#include "app/transition_window.hpp"
#include "app/ui_common.hpp"
#include "core/venue_setup.hpp"
#include "render/effect_library.hpp"

#include <algorithm>
#include <memory>

namespace nvj {

void App::makeVisualTools() {
    transitionWindow_ = std::make_shared<TransitionWindow>(*this);
    lookWindow_ = std::make_shared<LookWindow>(*this);
    sliceView_ = std::make_shared<SliceView>(*this);
    pictureSizeForm_ = std::make_shared<PictureSizeForm>(*this);
}

void App::drawVisualTools() {
    transitionWindow_->draw();
    lookWindow_->draw();
}

bool App::sliceEnabled(int output, int slice) const {
    if (output < 0 || output >= kMaxOutputs) {
        return false;
    }
    const OutputSpec& spec = outputs_.specs()[static_cast<size_t>(output)];
    return slice < sliceCount(spec) && sliceShown(spec, slice);
}

void App::setSliceEnabled(int output, int slice, bool on) {
    if (output >= 0 && output < kMaxOutputs) {
        showSlice(outputs_.specs()[static_cast<size_t>(output)], slice, on);
    }
}

void App::requestVenue(int index) {
    venueWanted_ = index;
}

void App::serviceVenueRequest() {
    if (venueLoad_.busy()) {
        return;
    }
    if (venueWanted_ >= 0) {
        const int request = venueRequest_ + 1;
        const bool started = venueLoad_.refresh(steadyNowSeconds(), 0.0, [index = venueWanted_, request, specs = outputs_.specs()]() -> std::shared_ptr<const VenueLoad> {
            auto load = std::make_shared<VenueLoad>();
            load->request = request;
            load->set = specs;
            const std::filesystem::path folder = venuesDirectory();
            const std::vector<std::string> names = listVenues(folder);
            if (index >= static_cast<int>(names.size())) {
                load->missing = true;
                return load;
            }
            load->name = names[static_cast<size_t>(index)];
            loadVenue(folder, load->name, load->set, load->error);
            return load;
        });
        if (started) {
            venueRequest_ = request;
            venueWanted_ = -1;
        }
        return;
    }
    if (!venueLoad_.known() || venueTaken_ == venueRequest_) {
        return;
    }
    const std::shared_ptr<const VenueLoad> load = venueLoad_.value();
    if (!load || load->request != venueRequest_) {
        return;
    }
    venueTaken_ = venueRequest_;
    if (load->missing || !load->error.empty()) {
        warn(load->missing ? std::string(tr("Venue setup")) + ": " + tr("Nothing found") : trMessage(load->error));
        return;
    }
    applyVenue(load->set);
    toast(std::string(tr("Venue setup loaded: ")) + load->name);
}

bool App::setLayerText(int layer, const std::string& text) {
    if (layer < 0 || layer >= kLayerCount) {
        return false;
    }
    Layer& target = engine_.comp.layers[static_cast<size_t>(layer)];
    const std::string value = utf::cut(text, text::kMaxTextBytes);
    const int column = target.activeColumn;
    if (column >= 0 && column < kColumnCount && engine_.setClipText(target.cells[static_cast<size_t>(column)], value)) {
        return true;
    }
    const int effect = effectIndexByName("Text");
    if (effect < 0) {
        return false;
    }
    const auto put = [&](auto& chain) {
        for (EffectSlot& slot : chain) {
            if (slot.effect == effect) {
                EditHistory::Transaction batch(history_, engine_.comp);
                slot.resource = utf::cut(value, 240);
                return true;
            }
        }
        return false;
    };
    return (column >= 0 && column < kColumnCount && put(target.clipFx[static_cast<size_t>(column)])) || put(target.fx);
}

}
