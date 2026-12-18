#pragma once

#include <cstdint>
#include <utility>

#include "Renderer/IRenderer.hpp"
#include "Renderer/NullRenderer/NullRenderer.hpp"

// A NullRenderer that also counts the frame calls and records the last
// resize, which the NullRenderer does not expose. Everything is forwarded to
// the NullRenderer (null()), which records the draws.
class SpyRenderer final : public gfx::IRenderer {
    public:
        SpyRenderer(uint32_t width = 640, uint32_t height = 480) : _null(width, height) {}

        int beginFrames = 0;
        int endFrames = 0;
        int resizes = 0;
        uint32_t width = 0;     // of the last resize
        uint32_t height = 0;
        bool inFrame = false;

        gfx::NullRenderer& null() { return _null; }

        void resize(uint32_t w, uint32_t h) override {
            ++resizes;
            width = w;
            height = h;
            _null.resize(w, h);
        }
        void beginFrame(gfx::Color clear) override {
            ++beginFrames;
            inFrame = true;
            _null.beginFrame(clear);
        }
        void endFrame() override {
            ++endFrames;
            inFrame = false;
            _null.endFrame();
        }
        void setCamera(const gfx::Camera2D& camera) override { _null.setCamera(camera); }
        gfx::TextureHandle createTexture(const uint8_t* rgba, uint32_t w, uint32_t h) override {
            return failTextures ? gfx::TextureHandle::Invalid : _null.createTexture(rgba, w, h);
        }
        void destroyTexture(gfx::TextureHandle texture) override { _null.destroyTexture(texture); }
        gfx::Vec2 textureSize(gfx::TextureHandle texture) const override { return _null.textureSize(texture); }
        void drawRect(const gfx::RectDraw& draw) override { _null.drawRect(draw); }
        void drawSprite(const gfx::SpriteDraw& draw) override { _null.drawSprite(draw); }
        void drawLine(const gfx::LineDraw& draw) override { _null.drawLine(draw); }
        void drawTriangle(const gfx::TriangleDraw& draw) override { _null.drawTriangle(draw); }
        void drawQuad(const gfx::QuadDraw& draw) override { _null.drawQuad(draw); }
        void drawCircle(const gfx::CircleDraw& draw) override { _null.drawCircle(draw); }
        void drawPolygon(const gfx::PolygonDraw& draw) override { _null.drawPolygon(draw); }
        void drawMesh(const gfx::MeshDraw& draw) override { _null.drawMesh(draw); }
        void drawText(const gfx::TextDraw& draw) override { _null.drawText(draw); }
        const char* backendName() const override { return "spy"; }

        // Makes the next createTexture() calls fail (return Invalid).
        bool failTextures = false;

    private:
        gfx::NullRenderer _null;
};
