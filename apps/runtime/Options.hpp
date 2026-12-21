#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "Renderer/RendererFactory/RendererFactory.hpp"

/**
 * @file
 * @brief The runtime's command line.
 */
namespace runtime {
    /** @brief The options of one run. */
    struct Options {
        std::string target;                               ///< what to run: a game folder, a project.json or a scene file
        double fps = 60.0;                                ///< --fps: frames per second, 0: as fast as possible
        gfx::Backend backend = gfx::Backend::Bgfx;        ///< --backend=bgfx|sdl: what draws in the window
        uint32_t width = 1280;                            ///< --size WxH: the window's size
        uint32_t height = 720;
        bool help = false;                                ///< --help / -h
    };

    /** @brief Options, or why they are invalid. */
    struct ParseResult {
        std::optional<Options> options;   ///< set when the command line is valid
        std::string error;                ///< set when it is not
    };

    /** @brief Largest width or height accepted by --size. */
    inline constexpr uint32_t MaxSize = 16384;

    /**
     * @brief Reads the arguments (without the program name).
     *
     * Invalid: an unknown option, a second thing to run, an option without
     * its value, an invalid value, nothing to run (unless --help). Whether the
     * chosen backend is built is not checked here (see gfx::isBackendBuilt).
     */
    ParseResult parseOptions(const std::vector<std::string>& args);

    /** @brief "WxH", both from 1 to MaxSize ("1280x720"); none otherwise. */
    std::optional<std::pair<uint32_t, uint32_t>> parseSize(std::string_view text);

    /** @brief A finite number of frames per second, 0 or more; none otherwise. */
    std::optional<double> parseFps(std::string_view text);

    /** @brief "sdl" or "bgfx"; none otherwise. */
    std::optional<gfx::Backend> parseBackend(std::string_view text);

    /** @brief The help text. */
    std::string usage(std::string_view program);
}
