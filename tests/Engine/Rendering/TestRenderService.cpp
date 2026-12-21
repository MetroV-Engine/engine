#include <boost/ut.hpp>

#include <cmath>
#include <limits>
#include <string>
#include <type_traits>

#include "Engine/Rendering/RenderService.hpp"
#include "Renderer/Font/Font.hpp"
#include "Renderer/NullRenderer/NullRenderer.hpp"
#include "Support/CaptureCerr.hpp"
#include "Support/SpyRenderer.hpp"

using namespace boost::ut;
using namespace metrov;

namespace {
    static_assert(!std::is_copy_constructible_v<RenderService>, "a service owns textures: not copyable");

    const std::string Assets = ENGINE_TEST_ASSETS_DIR;
    const std::string FontFile = "DejaVuSans.ttf";
}

void run_render_service_tests() {
    // ---- constructor, renderer, textures

    "the service references the host's renderer"_test = [] {
        gfx::NullRenderer renderer(64, 64);
        RenderService render(renderer, Assets);
        expect(&render.renderer() == &renderer);
    };

    "the service reads its textures from the asset directory"_test = [] {
        gfx::NullRenderer renderer(64, 64);
        RenderService render(renderer, Assets);
        expect(render.textures().directory() == Assets);
        expect(render.textures().get("bongo_repos_spritesheet.png") != gfx::TextureHandle::Invalid);
    };

    "a missing texture is Invalid through the service too"_test = [] {
        gfx::NullRenderer renderer(64, 64);
        RenderService render(renderer, Assets);
        CaptureCerr cerr;
        expect(render.textures().get("missing.png") == gfx::TextureHandle::Invalid);
    };

    // ---- destructor

    "destroying the service destroys its textures and font, not the renderer"_test = [] {
        gfx::NullRenderer renderer(64, 64);
        gfx::TextureHandle texture = gfx::TextureHandle::Invalid;
        gfx::TextureHandle atlas = gfx::TextureHandle::Invalid;
        {
            RenderService render(renderer, Assets);
            texture = render.textures().get("bongo_repos_spritesheet.png");
            expect(render.loadFont(FontFile, 16.0f) >> fatal);
            atlas = render.font()->texture();
            expect(renderer.textureSize(atlas).x > 0.0f);
        }
        expect(renderer.textureSize(texture).x == 0.0f);
        expect(renderer.textureSize(atlas).x == 0.0f);
        renderer.beginFrame(gfx::Black);   // the renderer is still usable
        renderer.endFrame();
        expect(renderer.framesPresented() == 1_u);
    };

    // ---- font, loadFont

    "the service has no font until one is loaded"_test = [] {
        gfx::NullRenderer renderer(64, 64);
        RenderService render(renderer, Assets);
        expect(render.font() == nullptr);
    };

    "loadFont loads the default font from the asset directory"_test = [] {
        gfx::NullRenderer renderer(64, 64);
        RenderService render(renderer, Assets);
        expect(render.loadFont(FontFile, 24.0f));
        expect(render.font() != nullptr);
    };

    "loadFont replaces the font"_test = [] {
        gfx::NullRenderer renderer(64, 64);
        RenderService render(renderer, Assets);
        expect(render.loadFont(FontFile, 12.0f) >> fatal);
        const float small = render.font()->lineHeight();
        expect(render.loadFont(FontFile, 48.0f));
        expect(render.font()->lineHeight() > small);
    };

    "loadFont of a missing file fails, logged, without a font"_test = [] {
        gfx::NullRenderer renderer(64, 64);
        RenderService render(renderer, Assets);
        CaptureCerr cerr;
        expect(!render.loadFont("missing.ttf", 24.0f));
        expect(render.font() == nullptr);
        expect(cerr.count("no font from 'missing.ttf'") == 1_u);
    };

    "a failed loadFont keeps the current font"_test = [] {
        gfx::NullRenderer renderer(64, 64);
        RenderService render(renderer, Assets);
        expect(render.loadFont(FontFile, 24.0f) >> fatal);
        const gfx::Font* before = render.font();
        CaptureCerr cerr;
        expect(!render.loadFont("missing.ttf", 24.0f));
        expect(render.font() == before);
    };

    "loadFont refuses a pixel height that is not a positive number"_test = [] {
        gfx::NullRenderer renderer(64, 64);
        RenderService render(renderer, Assets);
        CaptureCerr cerr;
        expect(!render.loadFont(FontFile, 0.0f));
        expect(!render.loadFont(FontFile, -12.0f));
        expect(!render.loadFont(FontFile, std::numeric_limits<float>::quiet_NaN()));
        expect(!render.loadFont(FontFile, std::numeric_limits<float>::infinity()));
        expect(render.font() == nullptr);
        expect(cerr.count("the pixel height must be positive") == 4_u);
    };

    "loadFont of a folder fails, without throwing"_test = [] {
        gfx::NullRenderer renderer(64, 64);
        RenderService render(renderer, Assets);
        CaptureCerr cerr;
        expect(!render.loadFont("", 24.0f));   // the asset folder itself
        expect(render.font() == nullptr);
        expect(cerr.count("no font from") == 1_u);
    };

    // ---- resize, viewport

    "the viewport is (0, 0) until resize is called"_test = [] {
        gfx::NullRenderer renderer(64, 64);
        RenderService render(renderer, Assets);
        expect(render.viewport().x == 0.0f);
        expect(render.viewport().y == 0.0f);
    };

    "resize resizes the renderer and stores the viewport"_test = [] {
        SpyRenderer renderer;
        RenderService render(renderer, Assets);
        expect(render.resize(1280, 720));
        expect(renderer.resizes == 1);
        expect(renderer.width == 1280_u);
        expect(renderer.height == 720_u);
        expect(render.viewport().x == 1280.0f);
        expect(render.viewport().y == 720.0f);
    };

    "resize with a 0 size changes nothing"_test = [] {
        SpyRenderer renderer;
        RenderService render(renderer, Assets);
        expect(render.resize(800, 600) >> fatal);

        expect(!render.resize(0, 600));
        expect(!render.resize(800, 0));
        expect(!render.resize(0, 0));

        expect(renderer.resizes == 1);
        expect(render.viewport().x == 800.0f);
        expect(render.viewport().y == 600.0f);
    };

    "resize to 1 by 1 is a valid size"_test = [] {
        SpyRenderer renderer;
        RenderService render(renderer, Assets);
        expect(render.resize(1, 1));
        expect(render.viewport().x == 1.0f);
    };

    // ---- clear colour

    "the clear colour is black by default"_test = [] {
        gfx::NullRenderer renderer(64, 64);
        RenderService render(renderer, Assets);
        const gfx::Color color = render.clearColor();
        expect(color.r == 0_u && color.g == 0_u && color.b == 0_u && color.a == 255_u);
    };

    "setClearColor changes the clear colour"_test = [] {
        gfx::NullRenderer renderer(64, 64);
        RenderService render(renderer, Assets);
        render.setClearColor(gfx::Color{10, 20, 30, 40});
        const gfx::Color color = render.clearColor();
        expect(color.r == 10_u && color.g == 20_u && color.b == 30_u && color.a == 40_u);
    };
}
