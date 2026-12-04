#pragma once

#include "core/stage_sim.hpp"

#include <glad/gl.h>

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace nvj {

class StageSimView {
public:
    StageSimView() = default;
    ~StageSimView();
    StageSimView(const StageSimView&) = delete;
    StageSimView& operator=(const StageSimView&) = delete;

    bool create(int width, int height, bool withDepth = true);
    void release();
    bool ready() const { return fbo_ != 0; }
    void setScene(const StageSimConfig& config, const StageScene& scene);
    void setPattern(StagePicture picture);
    void render(const SpatialDevice& camera, unsigned int programTexture, const std::vector<std::uint8_t>* ledRgba);
    bool readPixels(std::vector<std::uint8_t>& rgba) const;
    bool readDepth(std::vector<float>& depth) const;

    unsigned int texture() const { return color_; }
    int width() const { return width_; }
    int height() const { return height_; }
    int ledPixels() const { return ledCount_; }
    int triangles() const { return triangleCount_; }
    size_t bytes() const;
    double cpuMillis() const { return cpuMillis_; }
    double gpuMillis() const { return gpuMillis_; }
    const std::string& error() const { return error_; }
    bool depthRequested() const { return depthRequested_; }
    bool depthAvailable() const { return depth_ != 0; }
    bool depthFailed() const { return fbo_ != 0 && depthRequested_ && depth_ == 0; }
    int depthBits() const { return depthBits_; }
    StageDepthMode effectiveMode() const;
    const SpatialDevice& lastCamera() const { return lastCamera_; }

private:
    struct Range {
        int first = 0;
        int count = 0;
    };

    struct ProjectorBatch {
        int firstIndex = 0;
        int indexCount = 0;
        int baseVertex = 0;
        SpatialMatrix matrix{};
        Vec3f position;
        float blend[4] = {0.0f, 0.0f, 0.0f, 0.0f};
        float power = 2.0f;
        float gamma = 2.2f;
        float brightness = 1.0f;
    };

    struct WallBatch {
        int first = 0;
        int count = 0;
        float pitch = 0.0f;
        Vec3f centre;
        int bodyFirst = 0;
    };

    struct PaintPart {
        int batch = 0;
        int firstIndex = 0;
        int indexCount = 0;
        Vec3f centre;
    };

    struct PaintGroup {
        std::vector<PaintPart> members;
        Vec3f centre;
    };

    struct PlatformFace {
        int first = 0;
        Vec3f centre;
    };

    void freeScene();
    void uploadScene();
    void drawSorted(const SpatialMatrix& cameraMatrix, const SpatialDevice& camera, unsigned int pictureTexture, const std::vector<std::uint8_t>* ledRgba);
    void drawProjectorLit(const ProjectorBatch& batch, int firstIndex, int indexCount);
    void drawWallPoints(const WallBatch& wall, const SpatialDevice& camera);

    GLuint fbo_ = 0;
    GLuint color_ = 0;
    GLuint depth_ = 0;
    int depthBits_ = 0;
    bool depthRequested_ = true;
    int width_ = 0;
    int height_ = 0;

    GLuint flatProgram_ = 0;
    GLuint surfaceProgram_ = 0;
    GLuint pointProgram_ = 0;
    GLint flatCamera_ = -1;
    GLint surfaceCamera_ = -1;
    GLint surfaceProjector_ = -1;
    GLint surfaceProjectorPos_ = -1;
    GLint surfaceBlend_ = -1;
    GLint surfaceShape_ = -1;
    GLint surfaceBrightness_ = -1;
    GLint surfaceMode_ = -1;
    GLint surfaceTexture_ = -1;
    GLint pointCamera_ = -1;
    GLint pointSize_ = -1;

    GLuint lineVao_ = 0;
    GLuint lineVbo_ = 0;
    GLuint solidVao_ = 0;
    GLuint solidVbo_ = 0;
    GLuint surfaceVao_ = 0;
    GLuint surfaceVbo_ = 0;
    GLuint surfaceIbo_ = 0;
    GLuint pointVao_ = 0;
    GLuint pointPositions_ = 0;
    GLuint pointColors_ = 0;

    Range roomLines_;
    Range floorLines_;
    Range platformLines_;
    Range wallLines_;
    Range projectorLines_;
    Range coneLines_;
    Range surfaceLines_;
    Range floorSolid_;
    Range platformSolid_;
    Range wallSolid_;
    std::vector<ProjectorBatch> projectors_;
    std::vector<WallBatch> walls_;
    std::vector<PaintGroup> paintGroups_;
    std::vector<PlatformFace> platformFaces_;
    std::vector<Vec3f> fitPoints_;
    SpatialDevice lastCamera_;
    StageViewSettings settings_;
    int ledCount_ = 0;
    int triangleCount_ = 0;
    size_t sceneBytes_ = 0;

    std::vector<float> lineData_;
    std::vector<float> solidData_;
    std::vector<SpatialWorldVertex> surfaceVertices_;
    std::vector<std::uint32_t> surfaceIndices_;
    std::vector<float> pointData_;
    bool sceneDirty_ = false;

    GLuint patternTexture_ = 0;
    StagePicture pattern_ = StagePicture::Program;
    GLuint queries_[2] = {0, 0};
    int queryIndex_ = 0;
    bool queryPrimed_ = false;
    double cpuMillis_ = 0.0;
    double gpuMillis_ = 0.0;
    std::string error_;
};

}
