/*
    Created on: 10/4/26
    Filename: ImageLoader.cpp
    Description: Decodes PNG files into tightly packed RGBA8 for IRenderer::createTexture.

    ███╗   ███╗███████╗████████╗██████╗  ██████╗ ██╗   ██╗
    ████╗ ████║██╔════╝╚══██╔══╝██╔══██╗██╔═══██╗██║   ██║
    ██╔████╔██║█████╗     ██║   ██████╔╝██║   ██║██║   ██║
    ██║╚██╔╝██║██╔══╝     ██║   ██╔══██╗██║   ██║╚██╗ ██╔╝
    ██║ ╚═╝ ██║███████╗   ██║   ██║  ██║╚██████╔╝ ╚████╔╝
    ╚═╝     ╚═╝╚══════╝   ╚═╝   ╚═╝  ╚═╝ ╚═════╝   ╚═══╝
*/

#include "Renderer/ImageLoader/ImageLoader.hpp"

// The one definition of stb_image in the program (stb_truetype's is in Font.cpp).
// PNG only: loadPng refuses the other formats stb could decode.
#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_PNG
#include <stb_image.h>

#include <cstring>
#include <iostream>

namespace tools {

    std::optional<Image> loadPng(const std::string& path)
    {
        int width = 0;
        int height = 0;
        int channels = 0;
        // 4: whatever the file stored (grey, RGB, palette...), the renderer wants RGBA8, top row first.
        stbi_uc* pixels = stbi_load(path.c_str(), &width, &height, &channels, 4);
        if (pixels == nullptr) {
            std::cerr << "[ImageLoader] ERROR: cannot load " << path << ": " << stbi_failure_reason() << "\n";
            return std::nullopt;
        }

        Image image;
        image.width = static_cast<uint32_t>(width);
        image.height = static_cast<uint32_t>(height);
        // stb returns the rows tightly packed (no padding): one copy.
        image.rgba.resize(static_cast<size_t>(image.width) * image.height * 4);
        std::memcpy(image.rgba.data(), pixels, image.rgba.size());
        stbi_image_free(pixels);

        return image;
    }

}
