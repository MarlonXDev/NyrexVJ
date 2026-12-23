#include "render/generators.hpp"

#include "core/log.hpp"
#include "core/text_sources.hpp"
#include "core/text_tokens.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <string_view>

namespace nvj {

namespace {

const char* kTextVertex = R"glsl(#version 330 core
layout(location = 0) in vec2 aPos;
layout(location = 1) in vec2 aUv;
layout(location = 2) in vec4 aColor;
uniform vec2 uSize;
out vec2 vUv;
out vec4 vColor;
void main() {
    vec2 n = aPos / uSize;
    gl_Position = vec4(n.x * 2.0 - 1.0, 1.0 - n.y * 2.0, 0.0, 1.0);
    vUv = aUv;
    vColor = aColor;
}
)glsl";

const char* kTextFragment = R"glsl(#version 330 core
in vec2 vUv;
in vec4 vColor;
uniform sampler2D uAtlas;
uniform int uLook;
uniform float uReach;
out vec4 fragColor;
const float kEdge = 180.0 / 255.0;
void main() {
    float value = texture(uAtlas, vUv).r;
    if (uLook == 0) {
        fragColor = vColor * value;
        return;
    }
    float away = (kEdge - value) / kEdge;
    if (uLook == 1) {
        float soft = max(fwidth(away) * 0.75, 0.0005);
        fragColor = vColor * (1.0 - smoothstep(uReach - soft, uReach + soft, away));
        return;
    }
    float near = clamp(1.0 - away / max(uReach, 0.001), 0.0, 1.0);
    fragColor = vColor * near * near * (value > 0.0 ? 1.0 : 0.0);
}
)glsl";

const char* kParticleVertex = R"glsl(#version 330 core
layout(location = 0) in vec4 aA;
layout(location = 1) in vec2 aB;
uniform float uAspect;
uniform float uScale;
uniform vec3 uColorA;
uniform vec3 uColorB;
uniform int uMode;
out vec2 vQuad;
out vec4 vColor;
vec3 rainbow(float h) {
    return clamp(abs(fract(h + vec3(0.0, 2.0 / 3.0, 1.0 / 3.0)) * 6.0 - 3.0) - 1.0, 0.0, 1.0);
}
void main() {
    vec2 corner = vec2(float(gl_VertexID & 1), float((gl_VertexID >> 1) & 1)) * 2.0 - 1.0;
    vec2 p = aA.xy + corner * aA.z * uScale;
    gl_Position = vec4(p.x / uAspect, p.y, 0.0, 1.0);
    vQuad = corner;
    vec3 c = uMode == 1 ? rainbow(aB.y) : (uMode == 2 ? vec3(1.0) : mix(uColorA, uColorB, aB.x));
    vColor = vec4(c, aA.w);
}
)glsl";

const char* kParticleFragment = R"glsl(#version 330 core
in vec2 vQuad;
in vec4 vColor;
uniform float uSoft;
out vec4 fragColor;
void main() {
    float d = length(vQuad);
    float m = 1.0 - smoothstep(1.0 - max(uSoft, 0.02), 1.0, d);
    float a = vColor.a * m;
    fragColor = vec4(vColor.rgb * a, a);
}
)glsl";

std::array<float, 3> hueColor(float h) {
    h -= std::floor(h);
    auto channel = [h](float offset) {
        const float x = std::fabs((h + offset) - std::floor(h + offset)) * 6.0f - 3.0f;
        return std::clamp(std::fabs(x) - 1.0f, 0.0f, 1.0f);
    };
    return {channel(0.0f), channel(2.0f / 3.0f), channel(1.0f / 3.0f)};
}

void pushVertex(std::vector<float>& out, float x, float y, float u, float v, const std::array<float, 3>& color, float alpha) {
    out.push_back(x);
    out.push_back(y);
    out.push_back(u);
    out.push_back(v);
    out.push_back(color[0] * alpha);
    out.push_back(color[1] * alpha);
    out.push_back(color[2] * alpha);
    out.push_back(alpha);
}

bool namesLineUp(const std::string& text) {
    return text.find("{dj}") != std::string::npos || text.find("{next}") != std::string::npos;
}

}

const char* particleFragmentSource() {
    return kParticleFragment;
}

GeneratorGl::~GeneratorGl() {
    release();
}

bool GeneratorGl::ensure(std::string& error) {
    if (ready()) {
        return true;
    }
    if (tried_) {
        error = failure_;
        return false;
    }
    tried_ = true;
    std::string log;
    textProgram = buildProgram(kTextVertex, kTextFragment, &log);
    if (textProgram) {
        textSize = glGetUniformLocation(textProgram, "uSize");
        textAtlas = glGetUniformLocation(textProgram, "uAtlas");
        textLook = glGetUniformLocation(textProgram, "uLook");
        textReach = glGetUniformLocation(textProgram, "uReach");
        particleProgram = buildProgram(kParticleVertex, kParticleFragment, &log);
    }
    if (!textProgram || !particleProgram) {
        failure_ = "The shaders of the text and particle clips did not compile";
        logLine("Text and particle shaders failed: " + log);
        release();
        tried_ = true;
        error = failure_;
        return false;
    }
    particleAspect = glGetUniformLocation(particleProgram, "uAspect");
    particleScale = glGetUniformLocation(particleProgram, "uScale");
    particleColorA = glGetUniformLocation(particleProgram, "uColorA");
    particleColorB = glGetUniformLocation(particleProgram, "uColorB");
    particleMode = glGetUniformLocation(particleProgram, "uMode");
    particleSoft = glGetUniformLocation(particleProgram, "uSoft");
    glGenVertexArrays(1, &vao);
    return true;
}

void GeneratorGl::simulateCompileFailure() {
    release();
    tried_ = true;
    failure_ = "The shaders of the text and particle clips did not compile";
}

void GeneratorGl::allowRetry() {
    if (!ready()) {
        tried_ = false;
        failure_.clear();
    }
}

void GeneratorGl::release() {
    if (textProgram) {
        glDeleteProgram(textProgram);
        textProgram = 0;
    }
    if (particleProgram) {
        glDeleteProgram(particleProgram);
        particleProgram = 0;
    }
    if (vao) {
        glDeleteVertexArrays(1, &vao);
        vao = 0;
    }
    gpuParticles.release();
}

int textBakeHeight(float neededPixels) {
    static const int buckets[] = {24, 32, 48, 64, 96, 128, 192, 256, 320};
    for (int bucket : buckets) {
        if (static_cast<float>(bucket) >= neededPixels) {
            return bucket;
        }
    }
    return buckets[sizeof(buckets) / sizeof(buckets[0]) - 1];
}

TextBakeOutput bakeText(const TextBakeInput& input) {
    TextBakeOutput out;
    out.text = input.text;
    out.requestedHeight = input.pixelHeight;
    text::FontEntry entry;
    std::string fontNote;
    if (!text::resolveFont(input.font, entry)) {
        if (!text::resolveFont(std::string(), entry)) {
            out.error = "No font was found on this computer";
            return out;
        }
        fontNote = "The chosen font was not found and another one is used";
    }
    text::FontFace primary;
    std::string error;
    if (!text::loadFontFile(entry.path, primary, error)) {
        out.error = error;
        return out;
    }
    text::BakeRequest request;
    request.text = input.text;
    request.pixelHeight = static_cast<float>(input.pixelHeight);
    request.useKerning = input.kerning;
    request.faces = {&primary};
    text::Atlas atlas;
    if (!text::bakeAtlas(request, atlas, error)) {
        out.error = error;
        return out;
    }
    text::FontFace fallback;
    if (!atlas.missing.empty()) {
        const std::filesystem::path path = text::firstExisting(text::cjkFontCandidates());
        std::string fallbackError;
        if (!path.empty() && text::loadFontFile(path, fallback, fallbackError)) {
            request.faces = {&primary, &fallback};
            text::Atlas second;
            if (text::bakeAtlas(request, second, fallbackError) && second.missing.size() < atlas.missing.size()) {
                atlas = std::move(second);
            }
        }
    }
    if (input.field && !text::bakeField(request, out.field, error)) {
        out.field = text::Atlas();
    }
    out.note = fontNote;
    if (!atlas.missing.empty()) {
        out.note = "Some characters are not in the font and show as a question mark";
    }
    out.atlas = std::move(atlas);
    return out;
}

TokenValues liveTextValues(const GeneratorFrame& frame) {
    TokenValues values;
    values.bpm = frame.bpm;
    values.beat = frame.beat;
    values.beatsPerBar = frame.beatsPerBar;
    values.timecodeSeconds = frame.timecodeSeconds;
    values.timecodeFps = frame.timecodeFps;
    values.clipSeconds = frame.clock;
    values.title = frame.title;
    if (frame.lineup != nullptr) {
        values.lineup = *frame.lineup;
    }
    const double subtitleSeconds = frame.timecodeSeconds >= 0.0 ? frame.timecodeSeconds : frame.clock;
    values.resolve = [subtitleSeconds](const std::string& token, std::string& value) {
        if (token.rfind("subtitle ", 0) == 0) {
            value = SubtitleFiles::instance().textAt(token.substr(9), subtitleSeconds);
            return true;
        }
        if (token.rfind("web ", 0) == 0) {
            const std::string rest = token.substr(4);
            const size_t space = rest.find(' ');
            value = WebTexts::instance().text(rest.substr(0, space), space == std::string::npos ? std::string() : rest.substr(space + 1));
            return true;
        }
        return false;
    };
    return values;
}

namespace {

GLuint uploadAtlas(text::Atlas& atlas) {
    GLuint texture = 0;
    glGenTextures(1, &texture);
    glBindTexture(GL_TEXTURE_2D, texture);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_R8, atlas.width, atlas.height, 0, GL_RED, GL_UNSIGNED_BYTE, atlas.pixels.data());
    glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glBindTexture(GL_TEXTURE_2D, 0);
    atlas.pixels.clear();
    atlas.pixels.shrink_to_fit();
    return texture;
}

constexpr float kWidestOutline = 0.28f;

}

TextPlayer::TextPlayer(std::string label, std::string name) : name_(std::move(name)) {
    label_ = std::move(label);
}

TextPlayer::~TextPlayer() {
    if (job_.valid()) {
        job_.wait();
    }
    freeTexture();
    if (buffer_) {
        glDeleteBuffers(1, &buffer_);
    }
}

void TextPlayer::adoptText() {
    const std::string& shown = sentText_.empty() ? doc_.text : sentText_;
    decoded_ = text::decodeUtf8(shown).text;
    hasTokens_ = sentText_.empty() && textHasTokens(shown);
    namesDj_ = namesLineUp(shown);
    liveText_.clear();
    upcomingDj_.clear();
    extraGlyphs_.clear();
}

void TextPlayer::setLiveText(const std::string& text) {
    if (sentText_ == text) {
        return;
    }
    sentText_ = text;
    if (docLoaded_) {
        adoptText();
        ++docVersion_;
    }
}

void TextPlayer::setDocument(const text::TextDoc& doc) {
    doc_ = doc;
    text::clampDoc(doc_);
    adoptText();
    fromFile_ = false;
    docLoaded_ = true;
    ++docVersion_;
}

void TextPlayer::reload() {
    if (fromFile_) {
        docLoaded_ = false;
    }
}

void TextPlayer::freeTexture() {
    if (texture_) {
        glDeleteTextures(1, &texture_);
        texture_ = 0;
    }
    if (fieldTexture_) {
        glDeleteTextures(1, &fieldTexture_);
        fieldTexture_ = 0;
    }
}

void TextPlayer::release() {
    if (job_.valid()) {
        job_.wait();
        job_ = std::future<TextBakeOutput>();
    }
    freeTexture();
    atlas_ = text::Atlas();
    layout_ = text::Layout();
    layoutKey_ = -1;
    bakedVersion_ = -1;
    thumbnailDone = thumbnailDone && false;
    state_ = GeneratorState::Idle;
}

unsigned long long TextPlayer::gpuBytes() const {
    const auto side = [](GLuint texture, const text::Atlas& atlas) { return texture ? static_cast<unsigned long long>(atlas.width) * static_cast<unsigned long long>(atlas.height) : 0ull; };
    return side(texture_, atlas_) + side(fieldTexture_, field_);
}

void TextPlayer::startBake(int pixelHeight) {
    TextBakeInput input;
    input.text = decoded_;
    if (hasTokens_) {
        input.text += U"0123456789:.-";
        input.text += extraGlyphs_;
    }
    input.font = doc_.font;
    input.pixelHeight = pixelHeight;
    input.kerning = doc_.kerning;
    input.field = wantsField();
    jobVersion_ = docVersion_;
    lastBake_ = std::chrono::steady_clock::now();
    job_ = std::async(std::launch::async, [input, shown = hasTokens_ ? bakedText_ : decoded_]() {
        TextBakeOutput output = bakeText(input);
        output.text = shown;
        return output;
    });
}

void TextPlayer::consume(TextBakeOutput output) {
    bakedVersion_ = jobVersion_;
    bakedRequest_ = output.requestedHeight;
    if (!output.error.empty()) {
        error_ = output.error;
        if (!texture_) {
            state_ = GeneratorState::Failed;
        }
        return;
    }
    freeTexture();
    atlas_ = std::move(output.atlas);
    field_ = std::move(output.field);
    bakedText_ = std::move(output.text);
    texture_ = uploadAtlas(atlas_);
    fieldTexture_ = field_.width > 0 ? uploadAtlas(field_) : 0;
    layoutKey_ = -1;
    note_ = output.note;
    error_.clear();
    ++bakeCount_;
    state_ = GeneratorState::Ready;
}

GeneratorState TextPlayer::poll(int outputHeight) {
    if (!docLoaded_) {
        text::TextDoc loaded;
        std::string error;
        if (!text::loadTextDoc(name_, loaded, error)) {
            error_ = error;
            state_ = GeneratorState::Failed;
            return state_;
        }
        doc_ = loaded;
        adoptText();
        docLoaded_ = true;
        ++docVersion_;
        error_.clear();
    }
    if (job_.valid() && job_.wait_for(std::chrono::seconds(0)) == std::future_status::ready) {
        TextBakeOutput output = job_.get();
        job_ = std::future<TextBakeOutput>();
        consume(std::move(output));
    }
    if (!job_.valid()) {
        const int wanted = std::max(wantedHeight_, textBakeHeight(doc_.size * static_cast<float>(std::max(outputHeight, 1))));
        const double since = std::chrono::duration<double>(std::chrono::steady_clock::now() - lastBake_).count();
        bool bake = false;
        if (bakedVersion_ != docVersion_) {
            bake = true;
        } else if (texture_ != 0 && wanted > bakedRequest_ && (exact_ || since > 1.0)) {
            bake = true;
        } else if (texture_ != 0 && wanted * 2 <= bakedRequest_ && (exact_ || since > 5.0)) {
            bake = true;
        }
        if (bake) {
            startBake(wanted);
        }
    }
    if (texture_ != 0) {
        state_ = GeneratorState::Ready;
    } else if (job_.valid()) {
        state_ = GeneratorState::Loading;
    }
    return state_;
}

text::TextColor TextPlayer::colorAt(const text::PlacedGlyph& glyph, const GeneratorFrame& frame, float x, float y) const {
    switch (doc_.color) {
    case text::ColorMode::White:
        return {1.0f, 1.0f, 1.0f};
    case text::ColorMode::Own:
        return doc_.colorA;
    case text::ColorMode::Gradient: {
        const float turn = doc_.gradientAngle * 0.0174532925f;
        const float across = std::cos(turn);
        const float down = std::sin(turn);
        const float middleX = (layout_.left + layout_.right) * 0.5f;
        const float middleY = (layout_.top + layout_.bottom) * 0.5f;
        const float reach = std::max(std::fabs(across) * (layout_.right - layout_.left) + std::fabs(down) * (layout_.bottom - layout_.top), 1.0f);
        const float share = std::clamp(((x - middleX) * across + (y - middleY) * down) / reach + 0.5f, 0.0f, 1.0f);
        text::TextColor color;
        for (size_t i = 0; i < color.size(); ++i) {
            color[i] = doc_.colorA[i] + (doc_.colorB[i] - doc_.colorA[i]) * share;
        }
        return color;
    }
    case text::ColorMode::Rainbow:
    case text::ColorMode::Layer:
        break;
    }
    if (doc_.color == text::ColorMode::Rainbow || frame.rainbow) {
        return hueColor(static_cast<float>(glyph.index) / static_cast<float>(std::max(layout_.visibleCount, 1)) + static_cast<float>(frame.clock) * 0.1f);
    }
    return frame.colorA;
}

void TextPlayer::leaveWithDeck(int layer) {
    moveInstances(beatStarts_, layer, 0, [](const BeatStart&) {});
}

bool TextPlayer::draw(GeneratorGl& gl, const GeneratorFrame& frame, int instance) {
    if (state_ != GeneratorState::Ready || texture_ == 0 || atlas_.pixelHeight <= 0.0f || frame.width <= 0 || frame.height <= 0) {
        return false;
    }
    const float scale = std::max(frame.scale, 0.05f);
    const float textPx = doc_.size * static_cast<float>(frame.height) * scale;
    wantedHeight_ = textBakeHeight(textPx);
    if (hasTokens_) {
        const long long wall = frame.wall >= 0 ? frame.wall : static_cast<long long>(std::time(nullptr));
        const TokenValues values = liveTextValues(frame);
        std::u32string live = text::decodeUtf8(expandTextTokens(doc_.text, values, wall)).text;
        const bool newNames = namesDj_ && upcomingDj_ != values.lineup.next;
        if (live != liveText_ || newNames) {
            bool missing = false;
            upcomingDj_ = values.lineup.next;
            for (const char32_t c : live + (namesDj_ ? text::decodeUtf8(upcomingDj_).text : std::u32string())) {
                if (c <= U' ' || extraGlyphs_.size() >= 4000) {
                    continue;
                }
                if (decoded_.find(c) == std::u32string::npos && extraGlyphs_.find(c) == std::u32string::npos && std::u32string_view(U"0123456789:.-").find(c) == std::u32string_view::npos) {
                    extraGlyphs_ += c;
                    missing = true;
                }
            }
            if (missing) {
                ++docVersion_;
            }
            liveText_ = std::move(live);
            layoutKey_ = -1;
        }
    }
    while (exact_ && bakedVersion_ != docVersion_) {
        if (!job_.valid()) {
            startBake(std::max(wantedHeight_, bakedRequest_));
        }
        consume(job_.get());
    }
    const float k = textPx / atlas_.pixelHeight;
    const float blockWidth = (doc_.wrap > 0.0f ? doc_.wrap : 1.0f) * static_cast<float>(frame.width);
    const bool example = hasTokens_ && liveText_.empty() && instance < 0;
    const long long key = (static_cast<long long>(example) << 62) ^ (static_cast<long long>(frame.width) << 40) ^ (static_cast<long long>(frame.height) << 24) ^ (static_cast<long long>(std::lround(scale * 100.0f)) << 8) ^ (static_cast<long long>(docVersion_) * 7919 + bakeCount_);
    if (key != layoutKey_) {
        text::LayoutParams params;
        params.wrapWidth = doc_.wrap > 0.0f ? blockWidth / k : 0.0f;
        params.lineSpacing = doc_.lineSpacing;
        params.tracking = doc_.tracking;
        params.hAlign = doc_.hAlign;
        params.vAlign = doc_.vAlign;
        params.kerning = doc_.kerning;
        const auto known = [this](char32_t c) { return c <= U' ' || atlas_.find(c) != nullptr; };
        if (hasTokens_ && (bakedVersion_ == docVersion_ || std::all_of(liveText_.begin(), liveText_.end(), known))) {
            bakedText_ = liveText_;
        }
        layout_ = text::layoutText(atlas_, example ? decoded_ : bakedText_, params);
        layoutKey_ = key;
    }
    if (layout_.glyphs.empty()) {
        return true;
    }
    float anchorX = static_cast<float>(frame.width) * 0.5f + doc_.posX * static_cast<float>(frame.width) * 0.5f;
    if (doc_.hAlign == text::HAlign::Left) {
        anchorX -= blockWidth * 0.5f;
    } else if (doc_.hAlign == text::HAlign::Right) {
        anchorX += blockWidth * 0.5f;
    }
    float anchorY = static_cast<float>(frame.height) * 0.5f;
    if (doc_.vAlign == text::VAlign::Top) {
        anchorY = static_cast<float>(frame.height) * 0.05f;
    } else if (doc_.vAlign == text::VAlign::Bottom) {
        anchorY = static_cast<float>(frame.height) * 0.95f;
    }
    anchorY -= doc_.posY * static_cast<float>(frame.height) * 0.5f;

    text::AnimationInput animation;
    animation.animation = doc_.animation;
    animation.time = frame.clock;
    animation.beat = frame.beat;
    animation.onBeat = doc_.animOnBeat;
    BeatStart& start = beatStarts_[instance];
    if (start.clock < 0.0 || frame.clock < start.clock - 1.0e-6) {
        start.beat = std::round(frame.beat - frame.clock * static_cast<double>(frame.bpm) / 60.0);
    }
    start.clock = frame.clock;
    animation.startBeat = start.beat;
    animation.level = frame.level;
    animation.speed = doc_.animSpeed;
    animation.amount = doc_.animAmount;
    animation.unit = doc_.animUnit;
    animation.order = doc_.animOrder;
    animation.delay = doc_.animDelay;
    animation.words = std::max(layout_.words, 1);
    animation.lines = std::max(layout_.lines, 1);
    if (textPx > 0.0f) {
        const float frameWidth = static_cast<float>(frame.width);
        animation.tickerSpan = std::max(frameWidth, layout_.width * k + textPx) / textPx + 1.0f;
        animation.tickerLeft = -frameWidth * 0.5f / textPx - 0.5f;
        animation.tickerOrigin = (anchorX - frameWidth * 0.5f) / textPx;
        animation.tickerScale = k / textPx;
    }
    const float textTurn = doc_.rotation * 0.0174532925f;
    const float textCos = std::cos(textTurn);
    const float textSin = std::sin(textTurn);

    vertices_.clear();
    batches_.clear();
    vertices_.reserve(layout_.glyphs.size() * 24 * 8);
    const auto addPass = [&](Look look, const text::TextColor* fixed, float strength, float shift) {
        Batch batch;
        batch.look = look;
        batch.first = vertices_.size() / 8;
        const float ratio = look == Look::Fill ? 1.0f : atlas_.pixelHeight / std::max(field_.pixelHeight, 1.0f);
        for (const text::PlacedGlyph& g : layout_.glyphs) {
            const text::GlyphPose pose = text::poseGlyph(g, layout_.visibleCount, animation);
            if (pose.alpha <= 0.002f) {
                continue;
            }
            text::GlyphInfo box;
            box.x0 = g.x0;
            box.y0 = g.y0;
            box.x1 = g.x1;
            box.y1 = g.y1;
            box.u0 = g.u0;
            box.v0 = g.v0;
            box.u1 = g.u1;
            box.v1 = g.v1;
            if (look != Look::Fill) {
                const text::GlyphInfo* found = field_.find(g.codepoint);
                if (found == nullptr) {
                    found = field_.find(U'?');
                }
                if (found == nullptr) {
                    continue;
                }
                box = *found;
                box.x0 = g.originX + found->x0 * ratio;
                box.x1 = g.originX + found->x1 * ratio;
                box.y0 = g.originY + found->y0 * ratio;
                box.y1 = g.originY + found->y1 * ratio;
            }
            const float offX = pose.offsetX * textPx + shift;
            const float offY = -pose.offsetY * textPx + shift;
            const float x0 = anchorX + (g.cx + (box.x0 - g.cx) * pose.scale) * k + offX;
            const float x1 = anchorX + (g.cx + (box.x1 - g.cx) * pose.scale) * k + offX;
            const float y0 = anchorY + (g.cy + (box.y0 - g.cy) * pose.scale) * k + offY;
            const float y1 = anchorY + (g.cy + (box.y1 - g.cy) * pose.scale) * k + offY;
            const float midX = (x0 + x1) * 0.5f;
            const float midY = (y0 + y1) * 0.5f;
            const float glyphCos = std::cos(pose.rotation);
            const float glyphSin = std::sin(pose.rotation);
            const float alpha = pose.alpha * strength;
            const auto place = [&](bool right, bool low) {
                const float px = right ? x1 : x0;
                const float py = low ? y1 : y0;
                const text::TextColor color = fixed ? *fixed : colorAt(g, frame, right ? box.x1 : box.x0, low ? box.y1 : box.y0);
                const float gx = pose.rotation == 0.0f ? px : midX + (px - midX) * glyphCos - (py - midY) * glyphSin;
                const float gy = pose.rotation == 0.0f ? py : midY + (px - midX) * glyphSin + (py - midY) * glyphCos;
                const float tx = textTurn == 0.0f ? gx : anchorX + (gx - anchorX) * textCos - (gy - anchorY) * textSin;
                const float ty = textTurn == 0.0f ? gy : anchorY + (gx - anchorX) * textSin + (gy - anchorY) * textCos;
                pushVertex(vertices_, tx, ty, right ? box.u1 : box.u0, low ? box.v1 : box.v0, color, alpha);
            };
            place(false, false);
            place(true, false);
            place(false, true);
            place(true, false);
            place(true, true);
            place(false, true);
        }
        batch.count = vertices_.size() / 8 - batch.first;
        if (batch.count > 0) {
            batches_.push_back(batch);
        }
    };
    const bool shaped = fieldTexture_ != 0 && field_.width > 0;
    if (doc_.glow > 0.0f && shaped) {
        addPass(Look::Glow, &doc_.glowColor, 1.0f, 0.0f);
    }
    if (doc_.shadow > 0.001f) {
        const text::TextColor black{0.0f, 0.0f, 0.0f};
        addPass(Look::Fill, &black, doc_.shadow * 0.8f, textPx * 0.04f);
    }
    if (doc_.outline > 0.0f && shaped) {
        addPass(Look::Outline, &doc_.outlineColor, 1.0f, 0.0f);
    }
    addPass(Look::Fill, nullptr, 1.0f, 0.0f);
    if (vertices_.empty()) {
        return true;
    }
    if (!buffer_) {
        glGenBuffers(1, &buffer_);
    }
    glBindVertexArray(gl.vao);
    glBindBuffer(GL_ARRAY_BUFFER, buffer_);
    glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(vertices_.size() * sizeof(float)), vertices_.data(), GL_STREAM_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 8 * sizeof(float), reinterpret_cast<const void*>(0));
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 8 * sizeof(float), reinterpret_cast<const void*>(2 * sizeof(float)));
    glEnableVertexAttribArray(2);
    glVertexAttribPointer(2, 4, GL_FLOAT, GL_FALSE, 8 * sizeof(float), reinterpret_cast<const void*>(4 * sizeof(float)));
    glUseProgram(gl.textProgram);
    glUniform2f(gl.textSize, static_cast<float>(frame.width), static_cast<float>(frame.height));
    glActiveTexture(GL_TEXTURE0);
    glUniform1i(gl.textAtlas, 0);
    glEnable(GL_BLEND);
    glBlendFuncSeparate(GL_ONE, GL_ONE_MINUS_SRC_ALPHA, GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    for (const Batch& batch : batches_) {
        glBindTexture(GL_TEXTURE_2D, batch.look == Look::Fill ? texture_ : fieldTexture_);
        glUniform1i(gl.textLook, static_cast<GLint>(batch.look));
        glUniform1f(gl.textReach, batch.look == Look::Outline ? doc_.outline * kWidestOutline : 0.15f + 0.83f * doc_.glow);
        glDrawArrays(GL_TRIANGLES, static_cast<GLint>(batch.first), static_cast<GLsizei>(batch.count));
    }
    glDisable(GL_BLEND);
    glBindTexture(GL_TEXTURE_2D, 0);
    glDisableVertexAttribArray(0);
    glDisableVertexAttribArray(1);
    glDisableVertexAttribArray(2);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    glBindVertexArray(0);
    glUseProgram(0);
    return true;
}

ParticlePlayer::ParticlePlayer(std::string label, std::string name, bool builtin, int limit) : name_(std::move(name)), builtin_(builtin), fromFile_(!builtin), limit_(particles::clampLimit(limit)) {
    label_ = std::move(label);
}

ParticlePlayer::~ParticlePlayer() {
    if (buffer_) {
        glDeleteBuffers(1, &buffer_);
    }
}

void ParticlePlayer::setParams(const particles::Params& params) {
    params_ = params;
    particles::clampParams(params_);
    fromFile_ = false;
    builtin_ = false;
    loaded_ = true;
    ++version_;
    state_ = GeneratorState::Ready;
}

void ParticlePlayer::setLimit(int limit) {
    limit_ = particles::clampLimit(limit);
}

void ParticlePlayer::setGpu(bool enabled) {
    if (gpuEnabled_ != enabled) {
        gpuEnabled_ = enabled;
        ++gpuEpoch_;
    }
}

GpuParticleSystem* ParticlePlayer::gpuSystem(int instance) {
    auto it = slots_.find(instance);
    return it == slots_.end() ? nullptr : it->second.gpu.get();
}

void ParticlePlayer::reload() {
    if (fromFile_) {
        loaded_ = false;
    }
}

void ParticlePlayer::release() {
    slots_.clear();
    thumbnailDone = false;
}

unsigned long long ParticlePlayer::gpuBytes() const {
    unsigned long long total = buffer_ ? static_cast<unsigned long long>(bufferCapacity_) : 0ull;
    for (const auto& entry : slots_) {
        if (entry.second.gpu) {
            total += entry.second.gpu->gpuBytes();
        }
    }
    return total;
}

int ParticlePlayer::alive(int instance) const {
    auto it = slots_.find(instance);
    return it == slots_.end() || !it->second.system ? 0 : it->second.system->alive();
}

long long ParticlePlayer::dropped() const {
    long long total = 0;
    for (const auto& entry : slots_) {
        if (entry.second.system) {
            total += entry.second.system->dropped();
        }
    }
    return total;
}

GeneratorState ParticlePlayer::poll(int) {
    if (!loaded_) {
        particles::Params loaded;
        std::string error;
        bool ok = false;
        if (builtin_) {
            ok = particles::findBuiltin(name_, loaded);
            if (!ok) {
                error = "The particle preset is not known";
            }
        } else {
            ok = particles::loadParticleDoc(name_, loaded, error);
        }
        if (!ok) {
            error_ = error;
            state_ = GeneratorState::Failed;
            return state_;
        }
        params_ = loaded;
        loaded_ = true;
        ++version_;
        error_.clear();
    }
    state_ = GeneratorState::Ready;
    return state_;
}

bool ParticlePlayer::drawSystem(GeneratorGl& gl, const GeneratorFrame& frame, particles::System& system, const particles::Drive& drive) {
    system.collect(vertices_, drive);
    if (vertices_.empty()) {
        return true;
    }
    if (!buffer_) {
        glGenBuffers(1, &buffer_);
    }
    const size_t bytes = vertices_.size() * sizeof(particles::Vertex);
    glBindVertexArray(gl.vao);
    glBindBuffer(GL_ARRAY_BUFFER, buffer_);
    const size_t capacity = particles::gpuBytes(limit_);
    glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(std::max(capacity, bytes)), nullptr, GL_STREAM_DRAW);
    bufferCapacity_ = std::max(capacity, bytes);
    glBufferSubData(GL_ARRAY_BUFFER, 0, static_cast<GLsizeiptr>(bytes), vertices_.data());
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 4, GL_FLOAT, GL_FALSE, sizeof(particles::Vertex), reinterpret_cast<const void*>(0));
    glVertexAttribDivisor(0, 1);
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, sizeof(particles::Vertex), reinterpret_cast<const void*>(4 * sizeof(float)));
    glVertexAttribDivisor(1, 1);
    glUseProgram(gl.particleProgram);
    glUniform1f(gl.particleAspect, static_cast<float>(frame.width) / static_cast<float>(std::max(frame.height, 1)));
    glUniform1f(gl.particleScale, std::max(frame.scale, 0.05f));
    glUniform3f(gl.particleColorA, frame.colorA[0], frame.colorA[1], frame.colorA[2]);
    glUniform3f(gl.particleColorB, frame.colorB[0], frame.colorB[1], frame.colorB[2]);
    int mode = params_.color == particles::ColorMode::Rainbow ? 1 : (params_.color == particles::ColorMode::White ? 2 : 0);
    if (frame.rainbow) {
        mode = 1;
    }
    glUniform1i(gl.particleMode, mode);
    glUniform1f(gl.particleSoft, params_.softness);
    glEnable(GL_BLEND);
    if (params_.additive) {
        glBlendFuncSeparate(GL_ONE, GL_ONE, GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    } else {
        glBlendFuncSeparate(GL_ONE, GL_ONE_MINUS_SRC_ALPHA, GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    }
    glDrawArraysInstanced(GL_TRIANGLE_STRIP, 0, 4, static_cast<GLsizei>(vertices_.size()));
    glDisable(GL_BLEND);
    glVertexAttribDivisor(0, 0);
    glVertexAttribDivisor(1, 0);
    glDisableVertexAttribArray(0);
    glDisableVertexAttribArray(1);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    glBindVertexArray(0);
    glUseProgram(0);
    return true;
}

void ParticlePlayer::rebuild(GeneratorGl& gl, Slot& slot) {
    if (slot.gpu && params_.gpu && gpuEnabled_ && slot.epoch == gpuEpoch_ && slot.gpu->reconfigure(params_)) {
        slot.version = version_;
        return;
    }
    slot.system.reset();
    slot.gpu.reset();
    slot.note.clear();
    if (params_.gpu) {
        if (!gpuEnabled_) {
            slot.note = "GPU particles are turned off in the settings, so this clip runs on the CPU with fewer particles";
        } else {
            std::string error;
            if (!gl.gpuParticles.ensure(error, kParticleFragment)) {
                slot.note = error;
            } else {
                auto gpu = std::make_unique<GpuParticleSystem>(gl.gpuParticles);
                if (gpu->create(params_, error)) {
                    slot.gpu = std::move(gpu);
                } else {
                    slot.note = error;
                }
            }
        }
    }
    if (!slot.gpu) {
        slot.system = std::make_unique<particles::System>(limit_);
        slot.system->setParams(params_.gpu ? particles::cpuEquivalent(params_, limit_) : params_);
        slot.system->reset();
    }
    slot.version = version_;
    slot.epoch = gpuEpoch_;
}

void ParticlePlayer::leaveWithDeck(int layer) {
    moveInstances(slots_, layer, 0, [](const Slot&) {});
}

bool ParticlePlayer::draw(GeneratorGl& gl, const GeneratorFrame& frame, int instance) {
    if (state_ != GeneratorState::Ready || frame.width <= 0 || frame.height <= 0) {
        return false;
    }
    auto found = slots_.find(instance);
    if (found == slots_.end()) {
        if (slots_.size() >= 16) {
            return false;
        }
        found = slots_.emplace(instance, Slot()).first;
    }
    Slot& slot = found->second;
    if (slot.version != version_ || slot.epoch != gpuEpoch_) {
        rebuild(gl, slot);
    }
    const float aspect = static_cast<float>(frame.width) / static_cast<float>(frame.height);
    particles::Drive drive;
    drive.clock = frame.clock;
    drive.beat = frame.beat;
    drive.level = frame.level;
    if (slot.gpu && !slot.gpu->advance(drive, aspect)) {
        slot.note = "The graphics driver reported an error in the GPU particles, so this clip runs on the CPU";
        slot.gpu.reset();
        slot.system = std::make_unique<particles::System>(limit_);
        slot.system->setParams(particles::cpuEquivalent(params_, limit_));
        slot.system->reset();
    }
    backend_.note = slot.note;
    if (slot.gpu) {
        backend_.gpu = true;
        backend_.capacity = slot.gpu->capacity();
        backend_.used = slot.gpu->used();
        backend_.recycled = slot.gpu->recycled();
        GpuParticleView view;
        view.aspect = aspect;
        view.scale = frame.scale;
        view.level = frame.level;
        view.colorA = frame.colorA;
        view.colorB = frame.colorB;
        view.rainbow = frame.rainbow;
        return slot.gpu->draw(view);
    }
    backend_.gpu = false;
    backend_.capacity = slot.system->limit();
    backend_.used = slot.system->alive();
    backend_.recycled = static_cast<std::uint64_t>(slot.system->dropped());
    particles::System& system = *slot.system;
    if (system.limit() != particles::clampLimit(limit_)) {
        system.setLimit(limit_);
    }
    system.setAspect(aspect);
    system.advance(drive);
    return drawSystem(gl, frame, system, drive);
}

bool ParticlePlayer::drawThumbnail(GeneratorGl& gl, const GeneratorFrame& frame) {
    if (state_ != GeneratorState::Ready || frame.width <= 0 || frame.height <= 0) {
        return false;
    }
    particles::System system(limit_);
    system.setParams(params_.gpu ? particles::cpuEquivalent(params_, limit_) : params_);
    system.setAspect(static_cast<float>(frame.width) / static_cast<float>(frame.height));
    system.reset();
    particles::Drive drive;
    drive.level = 0.6f;
    for (int i = 0; i <= 150; ++i) {
        drive.clock = static_cast<double>(i) / 60.0;
        drive.beat = drive.clock * 2.0;
        system.advance(drive);
    }
    return drawSystem(gl, frame, system, drive);
}

}
