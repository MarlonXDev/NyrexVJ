#include "check.hpp"
#include "core/display_claim.hpp"

#include <string>
#include <vector>

namespace {

using namespace nvj;

MonitorInfo display(const std::string& name, int width, int height, int x, int y) {
    MonitorInfo info;
    info.name = name;
    info.width = width;
    info.height = height;
    info.x = x;
    info.y = y;
    return info;
}

DisplayWish wish(bool active, int index, const MonitorInfo& monitor) {
    DisplayWish item;
    item.active = active;
    item.index = index;
    item.id = monitorIdOf(monitor);
    return item;
}

DisplayWish oldWish(int index) {
    DisplayWish item;
    item.active = true;
    item.index = index;
    return item;
}

void testTwinsWithOneConnected() {
    const MonitorInfo left = display("BEAMER", 1920, 1080, 0, 0);
    const MonitorInfo right = display("BEAMER", 1920, 1080, 1920, 0);
    const std::vector<DisplayWish> wishes = {wish(true, 0, left), wish(true, 1, right)};

    const DisplayClaims both = resolveDisplayClaims(wishes, {left, right});
    CHECK(both.resolved[0].index == 0 && both.resolved[0].how == MonitorMatch::Exact);
    CHECK(both.resolved[1].index == 1 && both.resolved[1].how == MonitorMatch::Exact);
    CHECK(!both.demoted[0] && !both.demoted[1] && both.sharedPairs == 0);

    const DisplayClaims onlyLeft = resolveDisplayClaims(wishes, {left});
    CHECK(onlyLeft.resolved[0].index == 0 && onlyLeft.resolved[0].how == MonitorMatch::Exact);
    CHECK(!onlyLeft.resolved[1].found() && onlyLeft.demoted[1]);
    CHECK(!onlyLeft.demoted[0] && onlyLeft.sharedPairs == 0);

    const DisplayClaims onlyRight = resolveDisplayClaims(wishes, {right});
    CHECK(!onlyRight.resolved[0].found() && onlyRight.demoted[0]);
    CHECK(onlyRight.resolved[1].index == 0 && onlyRight.resolved[1].how == MonitorMatch::Exact);

    const MonitorInfo moved = display("BEAMER", 1920, 1080, 3840, 0);
    const DisplayClaims neither = resolveDisplayClaims(wishes, {moved});
    CHECK(neither.resolved[0].found() && neither.resolved[1].found());
    CHECK(neither.resolved[0].index == 0 && neither.resolved[1].index == 0);
    CHECK(neither.shared[0] && neither.shared[1] && neither.sharedPairs == 1);
    CHECK(!neither.demoted[0] && !neither.demoted[1]);
}

void testSwappedOrderStaysCorrect() {
    const MonitorInfo left = display("BEAMER", 1920, 1080, 0, 0);
    const MonitorInfo right = display("BEAMER", 1920, 1080, 1920, 0);
    const std::vector<DisplayWish> wishes = {wish(true, 0, left), wish(true, 1, right)};
    const DisplayClaims swapped = resolveDisplayClaims(wishes, {right, left});
    CHECK(swapped.resolved[0].index == 1 && swapped.resolved[1].index == 0);
    CHECK(swapped.sharedPairs == 0 && !swapped.demoted[0] && !swapped.demoted[1]);
}

void testDifferentModelsAreUntouched() {
    const MonitorInfo a = display("DELL U2720Q", 3840, 2160, 0, 0);
    const MonitorInfo b = display("EPSON PJ", 1920, 1080, 3840, 0);
    const std::vector<DisplayWish> wishes = {wish(true, 0, a), wish(true, 1, b)};
    const DisplayClaims onlyA = resolveDisplayClaims(wishes, {a});
    CHECK(onlyA.resolved[0].index == 0);
    CHECK(!onlyA.resolved[1].found() && !onlyA.demoted[1]);
    CHECK(onlyA.sharedPairs == 0);
}

void testOldFilesKeepWorking() {
    const MonitorInfo a = display("DELL", 1920, 1080, 0, 0);
    const std::vector<DisplayWish> wishes = {oldWish(0), oldWish(0)};
    const DisplayClaims claims = resolveDisplayClaims(wishes, {a});
    CHECK(claims.resolved[0].index == 0 && claims.resolved[1].index == 0);
    CHECK(claims.sharedPairs == 0 && !claims.demoted[0] && !claims.demoted[1]);
    const std::vector<DisplayWish> mixed = {oldWish(0), wish(true, 1, a)};
    const DisplayClaims mixedClaims = resolveDisplayClaims(mixed, {a});
    CHECK(mixedClaims.resolved[0].index == 0 && mixedClaims.resolved[1].index == 0);
    CHECK(mixedClaims.sharedPairs == 0);
}

void testSameIdentityIsDeliberate() {
    const MonitorInfo a = display("DELL", 1920, 1080, 0, 0);
    const std::vector<DisplayWish> wishes = {wish(true, 0, a), wish(true, 0, a)};
    const DisplayClaims claims = resolveDisplayClaims(wishes, {a});
    CHECK(claims.resolved[0].index == 0 && claims.resolved[1].index == 0);
    CHECK(claims.sharedPairs == 0 && !claims.demoted[0] && !claims.demoted[1]);
}

void testInactiveAndMissing() {
    const MonitorInfo a = display("DELL", 1920, 1080, 0, 0);
    const MonitorInfo gone = display("GONE", 1280, 720, 1920, 0);
    std::vector<DisplayWish> wishes = {wish(true, 0, a), wish(false, 1, gone), wish(true, 2, gone)};
    const DisplayClaims claims = resolveDisplayClaims(wishes, {a});
    CHECK(claims.resolved[0].index == 0);
    CHECK(!claims.resolved[1].found());
    CHECK(!claims.resolved[2].found() && !claims.demoted[2]);
    const DisplayClaims none = resolveDisplayClaims(wishes, {});
    CHECK(!none.resolved[0].found() && !none.resolved[2].found());
    const DisplayClaims empty = resolveDisplayClaims({}, {a});
    CHECK(empty.resolved.empty() && empty.sharedPairs == 0);
}

void testThreeTwins() {
    const MonitorInfo a = display("WALL", 1920, 1080, 0, 0);
    const MonitorInfo b = display("WALL", 1920, 1080, 1920, 0);
    const MonitorInfo c = display("WALL", 1920, 1080, 3840, 0);
    const std::vector<DisplayWish> wishes = {wish(true, 0, a), wish(true, 1, b), wish(true, 2, c)};
    const DisplayClaims onlyB = resolveDisplayClaims(wishes, {b});
    CHECK(onlyB.demoted[0] && !onlyB.demoted[1] && onlyB.demoted[2]);
    CHECK(onlyB.resolved[1].index == 0 && !onlyB.resolved[0].found() && !onlyB.resolved[2].found());
    const DisplayClaims bAndC = resolveDisplayClaims(wishes, {b, c});
    CHECK(bAndC.demoted[0] && !bAndC.demoted[1] && !bAndC.demoted[2]);
    CHECK(bAndC.resolved[1].index == 0 && bAndC.resolved[2].index == 1);
}

}

int main() {
    testTwinsWithOneConnected();
    testSwappedOrderStaysCorrect();
    testDifferentModelsAreUntouched();
    testOldFilesKeepWorking();
    testSameIdentityIsDeliberate();
    testInactiveAndMissing();
    testThreeTwins();
    return testing::finish();
}
