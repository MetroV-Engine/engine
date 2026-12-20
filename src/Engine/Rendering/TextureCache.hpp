#pragma once

#include <string>
#include <string_view>
#include <unordered_map>
#include <unordered_set>

#include "Renderer/IRenderer.hpp"

namespace metrov {
    /**
     * @brief Textures by asset name, loaded on first use from PNG files, owned
     *        until the cache is destroyed.
     *
     * It holds textures of a renderer it only references: it must be destroyed
     * before that renderer. The RenderService owns one (RenderService::textures()).
     */
    class TextureCache {
        public:
            /**
             * @param renderer Creates and destroys the textures; must outlive the cache.
             * @param assetDirectory Folder the names are read from (with or
             *        without a trailing separator). Empty: names are paths.
             */
            TextureCache(gfx::IRenderer& renderer, std::string assetDirectory);
            ~TextureCache();

            TextureCache(const TextureCache&) = delete;
            TextureCache& operator=(const TextureCache&) = delete;

            /**
             * @brief The texture of an asset (e.g. "bull.png"), loaded the first
             *        time it is asked for.
             * @return gfx::TextureHandle::Invalid for an empty name, or for a file
             *         that cannot be loaded: this one is logged on std::cerr the
             *         first time, and never read again.
             */
            gfx::TextureHandle get(std::string_view name);

            /** @brief Number of textures loaded (the failed names are not counted). */
            std::size_t size() const { return _textures.size(); }

            /** @brief The folder the names are read from. */
            const std::string& directory() const { return _directory; }

        private:
            gfx::IRenderer& _renderer;
            std::string _directory;
            std::unordered_map<std::string, gfx::TextureHandle> _textures;
            std::unordered_set<std::string> _failed;
    };
}
