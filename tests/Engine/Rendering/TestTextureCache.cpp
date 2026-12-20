#include <boost/ut.hpp>

#include <memory>
#include <string>
#include <type_traits>

#include "Engine/Rendering/TextureCache.hpp"
#include "Renderer/NullRenderer/NullRenderer.hpp"
#include "Support/CaptureCerr.hpp"
#include "Support/SpyRenderer.hpp"

using namespace boost::ut;
using namespace metrov;

namespace {
    static_assert(!std::is_copy_constructible_v<TextureCache>, "a cache owns textures: not copyable");

    const std::string Assets = ENGINE_TEST_ASSETS_DIR;
    const std::string Sheet = "bongo_repos_spritesheet.png";
    const std::string OtherSheet = "bongo_marche_spritesheet.png";
}

void run_texture_cache_tests() {
    // ---- constructor, directory

    "the cache keeps its asset directory and starts empty"_test = [] {
        gfx::NullRenderer renderer(64, 64);
        TextureCache cache(renderer, Assets);
        expect(cache.directory() == Assets);
        expect(cache.size() == 0_u);
    };

    // ---- get

    "get loads a texture from the asset directory"_test = [] {
        gfx::NullRenderer renderer(64, 64);
        TextureCache cache(renderer, Assets);

        const gfx::TextureHandle texture = cache.get(Sheet);

        expect(texture != gfx::TextureHandle::Invalid);
        expect(renderer.textureSize(texture).x > 0.0f);
        expect(cache.size() == 1_u);
    };

    "get loads a texture once and gives the same handle again"_test = [] {
        SpyRenderer renderer;
        TextureCache cache(renderer, Assets);

        const gfx::TextureHandle first = cache.get(Sheet);
        renderer.failTextures = true;   // a second load would fail
        const gfx::TextureHandle second = cache.get(Sheet);

        expect(first == second);
        expect(second != gfx::TextureHandle::Invalid);
        expect(cache.size() == 1_u);
    };

    "get gives two textures for two names"_test = [] {
        gfx::NullRenderer renderer(64, 64);
        TextureCache cache(renderer, Assets);
        const gfx::TextureHandle a = cache.get(Sheet);
        const gfx::TextureHandle b = cache.get(OtherSheet);
        expect(a != b);
        expect(cache.size() == 2_u);
    };

    "get works with or without a trailing separator"_test = [] {
        gfx::NullRenderer renderer(64, 64);
        TextureCache withSlash(renderer, Assets + "/");
        TextureCache without(renderer, Assets);
        expect(withSlash.get(Sheet) != gfx::TextureHandle::Invalid);
        expect(without.get(Sheet) != gfx::TextureHandle::Invalid);
    };

    "with an empty directory, names are paths"_test = [] {
        gfx::NullRenderer renderer(64, 64);
        TextureCache cache(renderer, "");
        expect(cache.get(Assets + "/" + Sheet) != gfx::TextureHandle::Invalid);
    };

    "get of a missing file is Invalid, logged once, and not counted"_test = [] {
        gfx::NullRenderer renderer(64, 64);
        TextureCache cache(renderer, Assets);
        CaptureCerr cerr;

        expect(cache.get("missing.png") == gfx::TextureHandle::Invalid);
        expect(cache.get("missing.png") == gfx::TextureHandle::Invalid);

        expect(cerr.count("no texture for 'missing.png'") == 1_u);
        expect(cache.size() == 0_u);
    };

    "get of a file that is not a PNG is Invalid"_test = [] {
        gfx::NullRenderer renderer(64, 64);
        TextureCache cache(renderer, Assets);
        CaptureCerr cerr;
        expect(cache.get("DejaVuSans.ttf") == gfx::TextureHandle::Invalid);
        expect(cerr.count("no texture for 'DejaVuSans.ttf'") == 1_u);
    };

    "get is Invalid when the renderer cannot create the texture, logged once"_test = [] {
        SpyRenderer renderer;
        renderer.failTextures = true;
        TextureCache cache(renderer, Assets);
        CaptureCerr cerr;

        expect(cache.get(Sheet) == gfx::TextureHandle::Invalid);
        renderer.failTextures = false;   // a failed name is never read again
        expect(cache.get(Sheet) == gfx::TextureHandle::Invalid);

        expect(cerr.count("no texture for") == 1_u);
        expect(cache.size() == 0_u);
    };

    "get of an empty name is Invalid, and logs nothing"_test = [] {
        gfx::NullRenderer renderer(64, 64);
        TextureCache cache(renderer, Assets);
        CaptureCerr cerr;
        expect(cache.get("") == gfx::TextureHandle::Invalid);
        expect(cerr.text().empty());
        expect(cache.size() == 0_u);
    };

    // ---- destructor

    "the destructor destroys the textures, not the renderer"_test = [] {
        gfx::NullRenderer renderer(64, 64);
        gfx::TextureHandle texture = gfx::TextureHandle::Invalid;
        {
            TextureCache cache(renderer, Assets);
            texture = cache.get(Sheet);
            expect(renderer.textureSize(texture).x > 0.0f);
        }
        expect(renderer.textureSize(texture).x == 0.0f);
        renderer.beginFrame(gfx::Black);   // still usable
        renderer.endFrame();
        expect(renderer.framesPresented() == 1_u);
    };

    "destroying an empty cache destroys nothing"_test = [] {
        gfx::NullRenderer renderer(64, 64);
        const std::uint8_t pixel[4] = {1, 2, 3, 4};
        const gfx::TextureHandle own = renderer.createTexture(pixel, 1, 1);
        { TextureCache cache(renderer, Assets); }
        expect(renderer.textureSize(own).x == 1.0f);
    };
}
