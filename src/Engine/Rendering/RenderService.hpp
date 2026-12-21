#pragma once

#include <cstdint>
#include <memory>
#include <string>

#include "Engine/Rendering/TextureCache.hpp"
#include "Renderer/IRenderer.hpp"
#include "Renderer/RendererTypes.hpp"

namespace gfx {
    class Font;
}

namespace metrov {
    /**
     * @brief What the draw systems draw with: the host's renderer, the textures
     *        and the font of the game, the viewport size and the clear colour.
     *
     * The host (the runtime, a test, the editor) creates the renderer, and the
     * window or the context behind it; the service only references it:
     * @code
     * auto renderer = gfx::makeRenderer(gfx::Backend::Null, nullptr, 1280, 720);
     * RenderService& render = engine.addService<RenderService>(*renderer, "assets/");
     * render.resize(1280, 720);
     * @endcode
     *
     * The textures and the font are created on the renderer: **the service must
     * be destroyed before the renderer**. Engine::shutdown() destroys the
     * services (after the scenes), and so does the Engine's destructor: create
     * the renderer before the Engine, or call shutdown() before destroying it.
     */
    class RenderService {
        public:
            /**
             * @param renderer The host's renderer; never owned, never destroyed.
             * @param assetDirectory Folder the textures and the font are read from.
             */
            RenderService(gfx::IRenderer& renderer, std::string assetDirectory);
            ~RenderService();

            RenderService(const RenderService&) = delete;
            RenderService& operator=(const RenderService&) = delete;

            /** @brief The host's renderer. */
            gfx::IRenderer& renderer() const { return _renderer; }

            /** @brief The textures of the game, by asset name. */
            TextureCache& textures() { return _textures; }

            /** @brief The default font, or null when none was loaded. */
            const gfx::Font* font() const { return _font.get(); }

            /**
             * @brief Loads the default font from a TTF file of the asset folder,
             *        which must be a trusted font file (see gfx::Font::create).
             * @return false (logged on std::cerr, the current font is kept) when
             *         the file cannot be read or is not a usable font, or when
             *         pixelHeight is not a positive number.
             */
            bool loadFont(const std::string& name, float pixelHeight);

            /**
             * @brief Resizes the renderer's target and stores the size, which
             *        draw systems read with viewport().
             * @return false (nothing changed) when a size is 0 (a minimized window).
             */
            bool resize(uint32_t width, uint32_t height);

            /** @brief Size of the target in pixels: (0, 0) until resize() is called. */
            gfx::Vec2 viewport() const { return _viewport; }

            /** @brief Colour the frame is cleared with (black by default). */
            gfx::Color clearColor() const { return _clearColor; }
            void setClearColor(gfx::Color color) { _clearColor = color; }

        private:
            gfx::IRenderer& _renderer;
            // Both hold textures of the renderer. Destroyed in reverse order:
            // the font, then the textures.
            TextureCache _textures;
            std::unique_ptr<gfx::Font> _font;
            gfx::Vec2 _viewport;
            gfx::Color _clearColor = gfx::Black;
    };
}
