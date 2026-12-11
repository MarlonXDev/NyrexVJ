#include "core/novelty.hpp"
#include "nyrexvj_build_info.h"

#include <cstdio>
#include <cstring>

#ifndef NYREXVJ_VERSION
#define NYREXVJ_VERSION "0.0.0-dev"
#endif

namespace nvj {

namespace {

struct Entry {
    const char* name;
    int major;
    int minor;
};

constexpr Entry kClips[] = {
    {"Neon Sigil", 0, 8},
    {"Neon Lattice", 0, 8},
    {"Neon Corridor", 0, 8},
    {"Chaos Smoke", 0, 8},
    {"Tesseract", 0, 8},
    {"Laser Web", 0, 8},
    {"Mandelbox Fly", 0, 8},
    {"Prism Bloom", 0, 8},
    {"Chrome Orbs Mesh", 0, 9},
    {"Neon Cubes Mesh", 0, 9},
    {"Gold Knot Mesh", 0, 9},
    {"Pulse Columns Mesh", 0, 9},
    {"Spout Input 1", 0, 10},
    {"Spout Input 2", 0, 10},
    {"Spout Input 3", 0, 10},
    {"Spout Input 4", 0, 10},
    {"NDI Input 1", 0, 22},
    {"NDI Input 2", 0, 22},
    {"NDI Input 3", 0, 22},
    {"NDI Input 4", 0, 22},
    {"Camera 1", 0, 22},
    {"Camera 2", 0, 22},
    {"Camera 3", 0, 22},
    {"Camera 4", 0, 22},
    {"Plugin Source 1", 0, 26},
    {"Plugin Source 2", 0, 26},
    {"Plugin Source 3", 0, 26},
    {"Plugin Source 4", 0, 26},
    {"Reactor Core 3D", 0, 127},
    {"Reactor Monitors", 0, 127},
    {"Riot Glitch", 0, 127},
    {"Brick Voxel Wall 3D", 0, 127},
    {"Brick Light Scan", 0, 127},
    {"Neon Square Tunnel 3D", 0, 127},
    {"Neon Glyphs", 0, 127},
    {"Primal Cave 3D", 0, 127},
    {"Primal Skies", 0, 127},
    {"Sci-Fi Hangar 3D", 0, 127},
    {"Hologram Globe 3D", 0, 127},
    {"Hex Columns 3D", 0, 127},
    {"Circuit Pulse", 0, 127},
    {"Warp Gate 3D", 0, 127},
    {"Orbit Rings 3D", 0, 127},
    {"Data Monolith 3D", 0, 127},
    {"Mandelbulb Pulse 3D", 0, 128},
    {"Menger Flight 3D", 0, 128},
    {"Gyroid Cathedral 3D", 0, 128},
    {"Volumetric Stage Beams", 0, 128},
    {"Chrome Blob Club 3D", 0, 128},
    {"Black Hole Lens", 0, 128},
    {"Crystal Kaleido Tunnel 3D", 0, 128},
    {"Laser Cathedral", 0, 128},
    {"Synth Canyon Flight 3D", 0, 128},
    {"Apollonian Dream 3D", 0, 128},
    {"Neon Rain City 3D", 0, 128},
    {"Plasma Orb Storm", 0, 128},
    {"Infinite Mirror Room 3D", 0, 128},
    {"DNA Helix Flight 3D", 0, 128},
    {"Hex Pillar Field 3D", 0, 128},
    {"Aurora Peaks", 0, 128},
    {"Fire Vortex", 0, 128},
    {"Torus Swarm 3D", 0, 128},
    {"Wormhole Flight 3D", 0, 128},
    {"Liquid Metal Ocean 3D", 0, 128},
    {"Sacred Geometry Bloom", 0, 128},
    {"Neon Polyhedra 3D", 0, 128},
    {"Code Rain Tunnel 3D", 0, 128},
    {"Spectrum Skyline 3D", 0, 128},
    {"Truchet Tube Maze 3D", 0, 128},
    {"Spiral Galaxy", 0, 128},
    {"Electric Grid Storm", 0, 128},
    {"Crystal Cave 3D", 0, 128},
    {"Speaker Wall 3D", 0, 128},
    {"Domino Cube Wave 3D", 0, 128},
    {"Neon Gate Run 3D", 0, 128},
    {"Chrome Tunnel Rush 3D", 0, 128},
    {"Lava Planet", 0, 128},
    {"Kaleido Mandala Machine", 0, 128},
    {"Moire Pulse", 0, 128},
    {"Torus Knot Flow 3D", 0, 128},
    {"Pyramid Laser Temple 3D", 0, 128},
    {"Nebula Flight", 0, 128},
    {"Solar Surface", 0, 128},
    {"Hyperbolic Neon Tiling", 0, 128},
    {"Shockwave Floor 3D", 0, 128},
    {"Glow Mushroom Forest 3D", 0, 128},
    {"Quantum Foam 3D", 0, 128},
    {"Warp Drive", 0, 128},
    {"Control Room Reactor 3D", 0, 128},
    {"Orbital Mechanics 3D", 0, 128},
    {"Riot Glitch Storm", 0, 128},
    {"Neon Keys 3D", 0, 128},
    {"Neon Garage 3D", 0, 128},
    {"Anti Gravity Race 3D", 0, 128},
    {"Hyper Lines 3D", 0, 128},
    {"Into The Glow", 0, 128},
    {"Particle Party 3D", 0, 128},
    {"Neon Tube Flow 3D", 0, 128},
    {"Square Pulse Tunnel", 0, 128},
    {"Sci-Fi Neon Frames 3D", 0, 128},
    {"Flicker Strobe Bars 3D", 0, 128},
    {"Storm Light", 0, 128},
    {"Lights Up Rig 3D", 0, 128},
    {"Splines And Cubes 3D", 0, 128},
    {"Floating Polygons 3D", 0, 128},
    {"Creature Feature 3D", 0, 128},
    {"Ultra Bursts", 0, 128},
    {"Hidden Sun", 0, 128},
    {"Neon Structures 3D", 0, 128},
    {"Tesla Arcs", 0, 128},
    {"Hologram Interface 3D", 0, 128},
    {"Subatomic Fields", 0, 128},
    {"Monumental Arches 3D", 0, 128},
    {"Techno Trip Grid", 0, 128},
    {"Tunnelled Frames 3D", 0, 128},
    {"Liquid Grid 3D", 0, 128},
    {"Fiber Glitch", 0, 128},
};

constexpr Entry kEffects[] = {
    {"Kaleido Neon", 0, 8},
    {"Mandala Fold", 0, 8},
    {"Hue Feedback", 0, 8},
    {"Star Burst", 0, 8},
    {"Chrome Liquid", 0, 8},
    {"Image Terrain", 0, 8},
    {"Hyperspace", 0, 8},
    {"Shatter", 0, 8},
    {"Prism Glass", 0, 60},
    {"Frosted Glass", 0, 60},
    {"Time Echo", 0, 66},
    {"Motion Smear", 0, 66},
    {"Feedback Transform", 0, 66},
    {"Accumulate", 0, 66},
    {"Vibrance", 0, 108},
    {"Channel Mask", 0, 108},
    {"Slit Scan", 0, 108},
    {"Smooth Transform", 0, 108},
    {"Person Cutout", 0, 109},
    {"Chroma Key", 0, 112},
    {"Edge Mask", 0, 112},
    {"Neon Contour", 0, 127},
    {"Glitch Riot", 0, 127},
    {"Reactor Glow", 0, 127},
    {"Voxelize", 0, 127},
    {"Hologram", 0, 127},
    {"Square Tunnel Map", 0, 127},
    {"Laser Grid", 0, 127},
    {"Light Sweep", 0, 127},
    {"Sci-Fi HUD", 0, 127},
    {"Prism Shards", 0, 127},
    {"Neon Bloom", 0, 128},
    {"Cube Screen 3D", 0, 128},
    {"Sphere Screen 3D", 0, 128},
    {"Voxel City 3D", 0, 128},
    {"Flip Tiles 3D", 0, 128},
    {"Cloth Wave 3D", 0, 128},
    {"Screen Tunnel 3D", 0, 128},
    {"Hologram Stage 3D", 0, 128},
    {"Point Cloud 3D", 0, 128},
    {"Mirror Ball 3D", 0, 128},
    {"Crystal Prism 3D", 0, 128},
    {"Shard Burst 3D", 0, 128},
    {"Ribbon Twist 3D", 0, 128},
    {"Glass Orbs 3D", 0, 128},
    {"Pixel Explode 3D", 0, 128},
    {"Accordion Fold 3D", 0, 128},
    {"Mirror Floor 3D", 0, 128},
    {"Fractal Kaleido", 0, 128},
    {"Slice Depth 3D", 0, 128},
    {"Vortex Funnel 3D", 0, 128},
    {"Luma Mesh 3D", 0, 128},
    {"Tiny Planet", 0, 128},
    {"Droste Spiral", 0, 128},
    {"Rain Glass", 0, 128},
    {"Anaglyph Depth 3D", 0, 128},
    {"Hex Bevel Pixels", 0, 128},
    {"Video Wall 3D", 0, 128},
    {"Torus Screen 3D", 0, 128},
    {"Twisted Pillar 3D", 0, 128},
    {"Shattered Pane", 0, 128},
    {"Layer Dive 3D", 0, 128},
    {"Kick Shockwave", 0, 128},
    {"Echo Zoom Burst", 0, 128},
    {"Sphere Dots 3D", 0, 128},
    {"Water Mirror 3D", 0, 128},
};

constexpr Entry kPresets[] = {
    {"Hyperdrive", 0, 8},
    {"Neon Cathedral", 0, 8},
    {"Chrome Meltdown", 0, 8},
    {"Shatter Storm", 0, 8},
    {"Mandala Machine", 0, 8},
    {"Terrain Flight", 0, 8},
    {"Tesseract Club", 0, 8},
    {"Feedback Galaxy", 0, 8},
    {"Reactor Room", 0, 127},
    {"Riot Glitch", 0, 127},
    {"Brick Voxel", 0, 127},
    {"Neon Signal", 0, 127},
    {"Primal Worlds", 0, 127},
    {"Hangar Flight", 0, 127},
    {"Fractal Overdrive", 0, 128},
    {"Reactor Control", 0, 128},
    {"Neon Underground", 0, 128},
    {"Orbit Station", 0, 128},
    {"Glitch Riot Club", 0, 128},
    {"Mirror Ball Party", 0, 128},
    {"Hologram Lab", 0, 128},
    {"Voxel Dreams", 0, 128},
    {"Infinite Mirrors", 0, 128},
    {"Storm Chaser", 0, 128},
    {"Add Subtract", 0, 129},
    {"Bendoscope", 0, 129},
    {"Blow", 0, 129},
    {"Circles", 0, 129},
    {"Colorize", 0, 129},
    {"Colour Pass", 0, 129},
    {"Cube Tiles", 0, 129},
    {"Delay RGB", 0, 129},
    {"Drop Shadow", 0, 129},
    {"Fragment", 0, 129},
    {"Freeze", 0, 129},
    {"Goo", 0, 129},
    {"Heat", 0, 129},
    {"Iterate", 0, 129},
    {"Snow", 0, 129},
    {"Static", 0, 129},
    {"Stop Motion", 0, 129},
    {"Suckr", 0, 129},
    {"Pixel High Pass", 0, 129},
    {"Kuwahara", 0, 129},
    {"Dilate", 0, 129},
    {"Grid Cloner", 0, 129},
    {"SearchLight", 0, 129},
    {"Warp Stars", 0, 129},
    {"UV Offset", 0, 129},
    {"Slice Delay", 0, 129},
    {"Depth Field", 0, 129},
    {"Recolour", 0, 129},
    {"Point Grid", 0, 129},
    {"Luma Waves", 0, 129},
    {"Pixels In Space", 0, 129},
    {"Shape Circle", 0, 129},
    {"Shape Rectangle", 0, 129},
    {"Shape Polygon", 0, 129},
    {"Shape Star", 0, 129},
    {"Spectral Shape", 0, 129},
    {"Test Card", 0, 129},
};

bool parseMajorMinor(const std::string& version, int& major, int& minor) {
    const char* text = version.c_str();
    if (*text == 'v' || *text == 'V') {
        ++text;
    }
    return std::sscanf(text, "%d.%d", &major, &minor) == 2;
}

template <size_t N>
bool listed(const Entry (&entries)[N], const std::string& name, const std::string& appVersion) {
    int major = 0;
    int minor = 0;
    if (!parseMajorMinor(appVersion, major, minor)) {
        return false;
    }
    for (const Entry& entry : entries) {
        if (name == entry.name) {
            return entry.major == major && entry.minor == minor;
        }
    }
    return false;
}

}

bool isNewClipIn(const std::string& name, const std::string& appVersion) {
    return listed(kClips, name, appVersion);
}

bool isNewEffectIn(const std::string& name, const std::string& appVersion) {
    return listed(kEffects, name, appVersion);
}

bool isNewPresetIn(const std::string& name, const std::string& appVersion) {
    return listed(kPresets, name, appVersion);
}

bool isNewClip(const std::string& name) {
    return isNewClipIn(name, NYREXVJ_VERSION);
}

bool isNewEffect(const std::string& name) {
    return isNewEffectIn(name, NYREXVJ_VERSION);
}

bool isNewPreset(const std::string& name) {
    return isNewPresetIn(name, NYREXVJ_VERSION);
}

}
