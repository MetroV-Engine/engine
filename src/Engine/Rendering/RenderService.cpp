#include "Engine/Rendering/RenderService.hpp"

#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <utility>
#include <vector>

#include "Renderer/Font/Font.hpp"

namespace metrov {
    namespace {
        // The bytes of a regular file; empty when it cannot be read (missing, a
        // folder, an I/O error).
        std::vector<uint8_t> readFile(const std::filesystem::path& path)
        {
            std::error_code error;
            if (!std::filesystem::is_regular_file(path, error))
                return {};
            std::ifstream file(path, std::ios::binary);
            if (!file)
                return {};
            std::vector<uint8_t> bytes((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
            return file.bad() ? std::vector<uint8_t>{} : bytes;
        }
    }

    RenderService::RenderService(gfx::IRenderer& renderer, std::string assetDirectory)
        : _renderer(renderer), _textures(renderer, std::move(assetDirectory))
    {
    }

    // Here, where gfx::Font is complete. The font, then the textures, are
    // destroyed by the members' destructors.
    RenderService::~RenderService() = default;

    bool RenderService::loadFont(const std::string& name, float pixelHeight)
    {
        const std::filesystem::path path = std::filesystem::path(_textures.directory()) / name;
        // Through std::cerr until the engine has its logger.
        if (!std::isfinite(pixelHeight) || pixelHeight <= 0.0f) {
            std::cerr << "[render] warning: font '" << name << "': the pixel height must be positive\n";
            return false;
        }
        std::unique_ptr<gfx::Font> font;
        const std::vector<uint8_t> ttf = readFile(path);
        if (!ttf.empty())
            font = gfx::Font::create(_renderer, ttf, pixelHeight);
        if (!font) {
            std::cerr << "[render] warning: no font from '" << name << "' (" << path.string() << ")\n";
            return false;
        }
        _font = std::move(font);
        return true;
    }

    bool RenderService::resize(uint32_t width, uint32_t height)
    {
        if (width == 0 || height == 0)
            return false;
        _renderer.resize(width, height);
        _viewport = gfx::Vec2{static_cast<float>(width), static_cast<float>(height)};
        return true;
    }
}
