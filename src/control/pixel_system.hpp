#pragma once

#include "control/pixel_out.hpp"

namespace nvj {

class PixelSystem {
public:
    PixelSystem() = default;
    ~PixelSystem();
    PixelSystem(const PixelSystem&) = delete;
    PixelSystem& operator=(const PixelSystem&) = delete;

    void configure(PixelMode mode);
    void setConfig(const PixelMapConfig& config);
    const PixelMapConfig& config() const { return output_.config(); }
    void update(double dt, double now);
    void stop();

    PixelOutput& output() { return output_; }
    const PixelOutput& output() const { return output_; }

    bool load();
    bool save();
    void markDirty() { dirty_ = true; dirtyFor_ = 0.0; }
    bool loaded() const { return loaded_; }

private:
    PixelOutput output_;
    bool dirty_ = false;
    double dirtyFor_ = 0.0;
    bool loaded_ = false;
};

}
