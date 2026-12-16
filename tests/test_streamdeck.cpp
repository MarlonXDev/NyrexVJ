#include "check.hpp"

#include "control/streamdeck_system.hpp"
#include "core/streamdeck.hpp"
#include "scene3d/image_decode.hpp"

#include <chrono>
#include <deque>
#include <memory>
#include <mutex>
#include <thread>

using namespace nvj;

namespace {

struct FakeDeck {
    std::mutex mutex;
    std::vector<std::vector<std::uint8_t>> writes;
    std::vector<std::vector<std::uint8_t>> features;
    std::deque<std::vector<std::uint8_t>> input;
    bool unplug = false;
    int opened = 0;
};

class FakeTransport final : public HidTransport {
public:
    explicit FakeTransport(std::shared_ptr<FakeDeck> deck) : deck_(std::move(deck)) {}
    bool write(const std::vector<std::uint8_t>& report) override {
        std::lock_guard<std::mutex> lock(deck_->mutex);
        if (deck_->unplug) {
            return false;
        }
        deck_->writes.push_back(report);
        return true;
    }
    bool sendFeature(const std::vector<std::uint8_t>& report) override {
        std::lock_guard<std::mutex> lock(deck_->mutex);
        deck_->features.push_back(report);
        return !deck_->unplug;
    }
    int read(std::uint8_t* buffer, int capacity, int timeoutMs) override {
        {
            std::lock_guard<std::mutex> lock(deck_->mutex);
            if (deck_->unplug) {
                return -1;
            }
            if (!deck_->input.empty()) {
                std::vector<std::uint8_t> report = deck_->input.front();
                deck_->input.pop_front();
                const int n = std::min(capacity, static_cast<int>(report.size()));
                std::copy(report.begin(), report.begin() + n, buffer);
                return n;
            }
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(std::min(timeoutMs, 5)));
        return 0;
    }

private:
    std::shared_ptr<FakeDeck> deck_;
};

template <typename Ready>
bool waitFor(Ready ready) {
    for (int i = 0; i < 400; ++i) {
        if (ready()) {
            return true;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
    return false;
}

void testModels() {
    const streamdeck::Model* mk2 = streamdeck::modelFor(0x0080);
    CHECK(mk2 != nullptr);
    CHECK(mk2->keys == 15 && mk2->columns == 5 && mk2->rows == 3 && mk2->keyPixels == 72 && mk2->jpeg && mk2->flipX && mk2->flipY);
    const streamdeck::Model* xl = streamdeck::modelFor(0x008F);
    CHECK(xl != nullptr && xl->keys == 32 && xl->keyPixels == 96);
    const streamdeck::Model* mini = streamdeck::modelFor(0x0063);
    CHECK(mini != nullptr && mini->family == streamdeck::Family::Mini && !mini->jpeg && mini->rotation == 90 && mini->keyPixels == 80);
    const streamdeck::Model* plus = streamdeck::modelFor(0x0084);
    CHECK(plus != nullptr && plus->dials == 4 && plus->keyPixels == 120 && !plus->flipX && !plus->flipY);
    CHECK(streamdeck::modelFor(0x0060) == nullptr);
    CHECK(streamdeck::modelFor(0x1234) == nullptr);
}

void testImageReports() {
    const streamdeck::Model& mk2 = *streamdeck::modelFor(0x0080);
    std::vector<std::uint8_t> image(2500);
    for (size_t i = 0; i < image.size(); ++i) {
        image[i] = static_cast<std::uint8_t>(i * 7);
    }
    const auto reports = streamdeck::keyImageReports(mk2, 4, image);
    CHECK(reports.size() == 3);
    CHECK(reports[0].size() == 1024 && reports[2].size() == 1024);
    CHECK(reports[0][0] == 0x02 && reports[0][1] == 0x07 && reports[0][2] == 4);
    CHECK(reports[0][3] == 0 && reports[1][3] == 0 && reports[2][3] == 1);
    CHECK(reports[0][4] == (1016 & 0xff) && reports[0][5] == (1016 >> 8));
    CHECK(reports[2][4] == ((2500 - 2032) & 0xff) && reports[2][5] == ((2500 - 2032) >> 8));
    CHECK(reports[1][6] == 1 && reports[2][6] == 2 && reports[2][7] == 0);
    CHECK(reports[0][8] == image[0] && reports[1][8] == image[1016] && reports[2][8 + 467] == image[2499]);
    CHECK(reports[2][8 + 468] == 0);
    CHECK(streamdeck::keyImageReports(mk2, 15, image).empty());
    CHECK(streamdeck::keyImageReports(mk2, -1, image).empty());

    const streamdeck::Model& mini = *streamdeck::modelFor(0x0063);
    std::vector<std::uint8_t> bmp(19254, 3);
    const auto miniReports = streamdeck::keyImageReports(mini, 2, bmp);
    CHECK(miniReports.size() == (19254 + 1007) / 1008);
    CHECK(miniReports[0][0] == 0x02 && miniReports[0][1] == 0x01 && miniReports[0][2] == 0 && miniReports[0][4] == 0 && miniReports[0][5] == 3);
    CHECK(miniReports.back()[4] == 1 && miniReports.back()[2] == miniReports.size() - 1);
    CHECK(miniReports[0][16] == 3);

    const auto bright = streamdeck::brightnessReport(mk2, 140);
    CHECK(bright.size() == 32 && bright[0] == 0x03 && bright[1] == 0x08 && bright[2] == 100);
    const auto miniBright = streamdeck::brightnessReport(mini, 40);
    CHECK(miniBright.size() == 17 && miniBright[0] == 0x05 && miniBright[1] == 0x55 && miniBright[2] == 0xAA && miniBright[3] == 0xD1 && miniBright[4] == 0x01 && miniBright[5] == 40);
    const auto reset = streamdeck::resetStreamReport(mk2);
    CHECK(reset.size() == 1024 && reset[0] == 0x02 && reset[1] == 0);
}

void testInput() {
    const streamdeck::Model& mk2 = *streamdeck::modelFor(0x0080);
    streamdeck::InputState state;
    std::vector<std::uint8_t> report(4 + 15, 0);
    report[0] = 0x01;
    report[4 + 3] = 1;
    auto events = streamdeck::parseInput(mk2, report.data(), report.size(), state);
    CHECK(events.size() == 1 && events[0].kind == streamdeck::InputEvent::Kind::Key && events[0].index == 3 && events[0].down);
    events = streamdeck::parseInput(mk2, report.data(), report.size(), state);
    CHECK(events.empty());
    report[4 + 3] = 0;
    report[4 + 14] = 1;
    events = streamdeck::parseInput(mk2, report.data(), report.size(), state);
    CHECK(events.size() == 2);
    CHECK(events[0].index == 3 && !events[0].down && events[1].index == 14 && events[1].down);

    const streamdeck::Model& mini = *streamdeck::modelFor(0x0063);
    streamdeck::InputState miniState;
    std::vector<std::uint8_t> miniReport(1 + 6, 0);
    miniReport[0] = 0x01;
    miniReport[1 + 5] = 1;
    events = streamdeck::parseInput(mini, miniReport.data(), miniReport.size(), miniState);
    CHECK(events.size() == 1 && events[0].index == 5 && events[0].down);

    const streamdeck::Model& plus = *streamdeck::modelFor(0x0084);
    streamdeck::InputState plusState;
    std::vector<std::uint8_t> keys(14, 0);
    keys[0] = 0x01;
    keys[1] = 0x00;
    keys[4 + 7] = 1;
    events = streamdeck::parseInput(plus, keys.data(), keys.size(), plusState);
    CHECK(events.size() == 1 && events[0].kind == streamdeck::InputEvent::Kind::Key && events[0].index == 7);
    std::vector<std::uint8_t> turn(14, 0);
    turn[0] = 0x01;
    turn[1] = 0x03;
    turn[4] = 0x01;
    turn[5] = 2;
    turn[7] = 0xFF;
    events = streamdeck::parseInput(plus, turn.data(), turn.size(), plusState);
    CHECK(events.size() == 2);
    CHECK(events[0].kind == streamdeck::InputEvent::Kind::DialTurn && events[0].index == 0 && events[0].delta == 2);
    CHECK(events[1].index == 2 && events[1].delta == -1);
    std::vector<std::uint8_t> press(14, 0);
    press[0] = 0x01;
    press[1] = 0x03;
    press[4] = 0x00;
    press[5 + 1] = 1;
    events = streamdeck::parseInput(plus, press.data(), press.size(), plusState);
    CHECK(events.size() == 1 && events[0].kind == streamdeck::InputEvent::Kind::DialPress && events[0].index == 1 && events[0].down);
    press[5 + 1] = 0;
    events = streamdeck::parseInput(plus, press.data(), press.size(), plusState);
    CHECK(events.size() == 1 && !events[0].down);
    CHECK(streamdeck::parseInput(plus, press.data(), 3, plusState).empty());
    CHECK(streamdeck::parseInput(plus, nullptr, 14, plusState).empty());
}

void testTransform() {
    streamdeck::Model model;
    model.keyPixels = 2;
    std::vector<std::uint8_t> rgba = {
        1, 0, 0, 255, 2, 0, 0, 255,
        3, 0, 0, 255, 4, 0, 0, 255,
    };
    model.flipX = false;
    model.flipY = false;
    auto out = streamdeck::transformedKey(model, rgba);
    CHECK(out.size() == 12 && out[0] == 1 && out[3] == 2 && out[6] == 3 && out[9] == 4);
    model.flipX = true;
    model.flipY = true;
    out = streamdeck::transformedKey(model, rgba);
    CHECK(out[0] == 4 && out[3] == 3 && out[6] == 2 && out[9] == 1);
    model.flipX = false;
    model.flipY = true;
    model.rotation = 90;
    out = streamdeck::transformedKey(model, rgba);
    CHECK(out[0] == 1 && out[3] == 3 && out[6] == 2 && out[9] == 4);

    const streamdeck::Model& mk2 = *streamdeck::modelFor(0x0080);
    std::vector<std::uint8_t> picture(static_cast<size_t>(40 * 40 * 4), 0);
    for (int y = 0; y < 40; ++y) {
        for (int x = 0; x < 40; ++x) {
            std::uint8_t* p = picture.data() + static_cast<size_t>((y * 40 + x) * 4);
            p[0] = x < 20 ? 250 : 0;
            p[1] = 0;
            p[2] = x < 20 ? 0 : 250;
            p[3] = 255;
        }
    }
    const std::vector<std::uint8_t> jpeg = streamdeck::nativeKeyImage(mk2, picture, 40, 40);
    CHECK(jpeg.size() > 100 && jpeg[0] == 0xFF && jpeg[1] == 0xD8);
    SceneImage decoded;
    std::string error;
    CHECK(decodeMediaImage(jpeg.data(), jpeg.size(), 4096, 64u << 20, decoded, error));
    CHECK(decoded.width == 72 && decoded.height == 72);
    if (decoded.width == 72) {
        const std::uint8_t* left = decoded.rgba.data() + static_cast<size_t>((36 * 72 + 5) * 4);
        const std::uint8_t* right = decoded.rgba.data() + static_cast<size_t>((36 * 72 + 66) * 4);
        CHECK(left[2] > 180 && left[0] < 80);
        CHECK(right[0] > 180 && right[2] < 80);
    }
    const streamdeck::Model& mini = *streamdeck::modelFor(0x0063);
    const std::vector<std::uint8_t> bmp = streamdeck::nativeKeyImage(mini, picture, 40, 40);
    CHECK(bmp.size() == 54 + 80 * 80 * 3 && bmp[0] == 'B' && bmp[1] == 'M');
    CHECK(bmp[18] == 80 && bmp[22] == 80 && bmp[28] == 24);
}

void testGrid() {
    const streamdeck::Model& mk2 = *streamdeck::modelFor(0x0080);
    CHECK(streamDeckGridColumns(mk2) == 4);
    StreamDeckGridKey key = streamDeckGridKey(mk2, 0, 0, 0);
    CHECK(key.layer == 2 && key.column == 0);
    key = streamDeckGridKey(mk2, 11, 0, 0);
    CHECK(key.layer == 0 && key.column == 1);
    key = streamDeckGridKey(mk2, 7, 2, 1);
    CHECK(key.layer == 3 && key.column == 6);
    key = streamDeckGridKey(mk2, 4, 0, 0);
    CHECK(key.pageStep == -1 && key.layer < 0);
    key = streamDeckGridKey(mk2, 14, 0, 0);
    CHECK(key.pageStep == 1);
    key = streamDeckGridKey(mk2, 9, 5, 0);
    CHECK(key.clearLayer == 6 && key.pageStep == 0);
    key = streamDeckGridKey(mk2, 0, 0, 8);
    CHECK(key.column == 32 || key.layer < 0);
    key = streamDeckGridKey(mk2, 0, 15, 0);
    CHECK(key.layer < 0);
    key = streamDeckGridKey(mk2, 10, 15, 0);
    CHECK(key.layer == 15);
    const streamdeck::Model& mini = *streamdeck::modelFor(0x0063);
    CHECK(streamDeckGridColumns(mini) == 3);
    key = streamDeckGridKey(mini, 5, 0, 1);
    CHECK(key.layer == 0 && key.column == 5);
}

void testSettings() {
    StreamDeckSettings deck;
    CHECK(defaultStreamDeck(deck));
    deck.brightness = 300;
    deck.firstLayer = 40;
    deck.keys.resize(40);
    deck.keys[0].target = "layer/1/clear";
    deck.keys[0].value = 4.0f;
    deck.dials.resize(2);
    deck.dials[0].step = 9.0f;
    deck.dials[0].target = "layer/1/opacity";
    const StreamDeckSettings clean = sanitisedStreamDeck(deck);
    CHECK(clean.brightness == 100 && clean.firstLayer == 15);
    CHECK(clean.keys.size() == 1 && clean.keys[0].value == 1.0f);
    CHECK(clean.dials.size() == 1 && clean.dials[0].step == 0.25f);
    CHECK(!defaultStreamDeck(clean));
    CHECK(streamDeckModeFromName(streamDeckModeName(StreamDeckMode::Buttons)) == StreamDeckMode::Buttons);
    CHECK(streamDeckModeFromName("nonsense") == StreamDeckMode::ClipGrid);
}

void testSystem() {
    auto deck = std::make_shared<FakeDeck>();
    StreamDeckSystem system;
    int scans = 0;
    system.setBackend([&]() {
        ++scans;
        std::vector<HidInfo> list;
        HidInfo other;
        other.path = "fake-other";
        other.vendor = 0x1234;
        other.product = 0x0080;
        list.push_back(other);
        HidInfo info;
        info.path = "fake-mk2";
        info.vendor = streamdeck::kVendor;
        info.product = 0x0080;
        info.serial = "CL123";
        list.push_back(info);
        return list;
    }, [deck](const std::string& path, std::string& error) -> std::unique_ptr<HidTransport> {
        if (path != "fake-mk2") {
            error = "wrong";
            return nullptr;
        }
        ++deck->opened;
        return std::make_unique<FakeTransport>(deck);
    });
    system.update(false, std::string(), 50, 0.0);
    CHECK(!system.connected() && scans == 0);
    system.update(true, "OTHER", 50, 0.0);
    CHECK(!system.connected() && system.message() == "The chosen Stream Deck is not connected");
    CHECK(system.devices().size() == 1);
    system.update(true, "OTHER", 50, 1.0);
    CHECK(scans == 1);
    system.update(true, "CL123", 70, 2.5);
    CHECK(system.connected());
    CHECK(system.model() != nullptr && system.model()->product == 0x0080);
    CHECK(system.deviceSerial() == "CL123" && system.deviceName() == "Stream Deck MK.2");
    CHECK(waitFor([&]() {
        std::lock_guard<std::mutex> lock(deck->mutex);
        return !deck->features.empty() && !deck->writes.empty();
    }));
    {
        std::lock_guard<std::mutex> lock(deck->mutex);
        CHECK(deck->features[0][0] == 0x03 && deck->features[0][1] == 0x08 && deck->features[0][2] == 70);
        CHECK(deck->writes[0][0] == 0x02 && deck->writes[0].size() == 1024);
        deck->writes.clear();
        deck->features.clear();
    }
    system.setKey(2, std::vector<std::uint8_t>(1500, 9));
    system.setKey(99, std::vector<std::uint8_t>(10, 9));
    CHECK(waitFor([&]() { return system.imagesSent() == 1; }));
    {
        std::lock_guard<std::mutex> lock(deck->mutex);
        CHECK(deck->writes.size() == 2);
        CHECK(deck->writes[0][2] == 2 && deck->writes[1][3] == 1);
    }
    system.update(true, "CL123", 30, 3.0);
    CHECK(waitFor([&]() {
        std::lock_guard<std::mutex> lock(deck->mutex);
        return !deck->features.empty();
    }));
    {
        std::lock_guard<std::mutex> lock(deck->mutex);
        CHECK(deck->features.back()[2] == 30);
        std::vector<std::uint8_t> report(19, 0);
        report[0] = 1;
        report[4 + 6] = 1;
        deck->input.push_back(report);
        report[4 + 6] = 0;
        deck->input.push_back(report);
    }
    std::vector<streamdeck::InputEvent> events;
    CHECK(waitFor([&]() {
        system.takeEvents(events);
        return events.size() >= 2;
    }));
    CHECK(events.size() == 2 && events[0].index == 6 && events[0].down && !events[1].down);
    {
        std::lock_guard<std::mutex> lock(deck->mutex);
        deck->unplug = true;
    }
    CHECK(waitFor([&]() { return !system.connected(); }));
    system.update(true, "CL123", 30, 3.5);
    CHECK(system.message() == "The Stream Deck was disconnected");
    {
        std::lock_guard<std::mutex> lock(deck->mutex);
        deck->unplug = false;
    }
    system.update(true, "CL123", 30, 4.0);
    CHECK(!system.connected());
    system.update(true, "CL123", 30, 6.0);
    CHECK(system.connected() && deck->opened == 2);
    {
        std::lock_guard<std::mutex> lock(deck->mutex);
        deck->features.clear();
    }
    system.update(false, "CL123", 30, 6.1);
    CHECK(!system.connected());
    {
        std::lock_guard<std::mutex> lock(deck->mutex);
        CHECK(!deck->features.empty() && deck->features.back()[2] == 0);
    }
}

}

int main() {
    testModels();
    testImageReports();
    testInput();
    testTransform();
    testGrid();
    testSettings();
    testSystem();
    return testing::finish();
}
