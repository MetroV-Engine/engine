#include "Engine/Rendering/TextureCache.hpp"

#include <filesystem>
#include <iostream>
#include <optional>
#include <utility>

#include "Renderer/ImageLoader/ImageLoader.hpp"

namespace metrov {
    TextureCache::TextureCache(gfx::IRenderer& renderer, std::string assetDirectory)
        : _renderer(renderer), _directory(std::move(assetDirectory))
    {
    }

    TextureCache::~TextureCache()
    {
        for (const auto& [name, texture] : _textures)
            _renderer.destroyTexture(texture);
    }

    gfx::TextureHandle TextureCache::get(std::string_view name)
    {
        if (name.empty())
            return gfx::TextureHandle::Invalid;
        std::string key(name);
        if (const auto found = _textures.find(key); found != _textures.end())
            return found->second;
        if (_failed.contains(key))
            return gfx::TextureHandle::Invalid;

        const std::filesystem::path path = std::filesystem::path(_directory) / key;
        const std::optional<tools::Image> image = tools::loadPng(path.string());
        const gfx::TextureHandle texture = image
            ? _renderer.createTexture(image->rgba.data(), image->width, image->height)
            : gfx::TextureHandle::Invalid;
        if (texture == gfx::TextureHandle::Invalid) {
            // Through std::cerr until the engine has its logger.
            std::cerr << "[render] warning: no texture for '" << key << "' (" << path.string()
                      << "): it draws nothing\n";
            _failed.insert(std::move(key));
            return gfx::TextureHandle::Invalid;
        }
        _textures.emplace(std::move(key), texture);
        return texture;
    }
}
