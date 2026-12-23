#pragma once

#include "render/engine.hpp"

namespace nvj {

class PreparedDeckScope {
public:
    explicit PreparedDeckScope(Engine& engine) : engine_(engine), opened_(engine.enterPreparedDeck()) {}
    ~PreparedDeckScope() {
        if (opened_) {
            engine_.leavePreparedDeck();
        }
    }
    PreparedDeckScope(const PreparedDeckScope&) = delete;
    PreparedDeckScope& operator=(const PreparedDeckScope&) = delete;

private:
    Engine& engine_;
    bool opened_;
};

bool playsBehindTheView(const Engine& engine, int layer, int column);
void explainWhyItStays(bool playsOnAir);

}
