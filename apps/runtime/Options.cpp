#include "Options.hpp"

#include <charconv>
#include <cmath>
#include <system_error>

namespace runtime {
    namespace {
        // The whole text is the number, nothing before or after it.
        template<typename Number>
        std::optional<Number> parseWhole(std::string_view text) {
            Number value{};
            const char* end = text.data() + text.size();
            const auto [stop, error] = std::from_chars(text.data(), end, value);
            if (text.empty() || error != std::errc{} || stop != end)
                return std::nullopt;
            return value;
        }

        // The value of an option given as "--name value": the next argument.
        bool takeValue(const std::vector<std::string>& args, std::size_t& i, std::string& value) {
            if (i + 1 >= args.size())
                return false;
            value = args[++i];
            return true;
        }
    }

    std::optional<std::pair<uint32_t, uint32_t>> parseSize(std::string_view text) {
        const std::size_t x = text.find('x');
        if (x == std::string_view::npos)
            return std::nullopt;
        const std::optional<uint32_t> width = parseWhole<uint32_t>(text.substr(0, x));
        const std::optional<uint32_t> height = parseWhole<uint32_t>(text.substr(x + 1));
        if (!width || !height || *width < 1 || *height < 1 || *width > MaxSize || *height > MaxSize)
            return std::nullopt;
        return std::pair{*width, *height};
    }

    std::optional<double> parseFps(std::string_view text) {
        const std::optional<double> fps = parseWhole<double>(text);
        if (!fps || !std::isfinite(*fps) || *fps < 0.0)
            return std::nullopt;
        return fps;
    }

    std::optional<gfx::Backend> parseBackend(std::string_view text) {
        if (text == "sdl")
            return gfx::Backend::Sdl3Cpu;
        if (text == "bgfx")
            return gfx::Backend::Bgfx;
        return std::nullopt;
    }

    ParseResult parseOptions(const std::vector<std::string>& args) {
        Options options;
        const auto fail = [](std::string message) { return ParseResult{std::nullopt, std::move(message)}; };
        for (std::size_t i = 0; i < args.size(); ++i) {
            const std::string& arg = args[i];
            std::string value;
            if (arg == "--help" || arg == "-h") {
                options.help = true;
            } else if (arg == "--fps") {
                if (!takeValue(args, i, value))
                    return fail("--fps needs a value");
                const std::optional<double> fps = parseFps(value);
                if (!fps)
                    return fail("invalid --fps value: " + value);
                options.fps = *fps;
            } else if (arg == "--size") {
                if (!takeValue(args, i, value))
                    return fail("--size needs a value");
                const auto size = parseSize(value);
                if (!size)
                    return fail("invalid --size value: " + value + " (WxH, from 1 to " + std::to_string(MaxSize) + ")");
                options.width = size->first;
                options.height = size->second;
            } else if (arg.rfind("--backend=", 0) == 0) {
                value = arg.substr(std::string_view("--backend=").size());
                const std::optional<gfx::Backend> backend = parseBackend(value);
                if (!backend)
                    return fail("unknown backend: " + value + " (sdl or bgfx)");
                options.backend = *backend;
            } else if (arg.rfind("-", 0) != 0) {
                if (!options.target.empty())
                    return fail("only one game or scene file: " + options.target + ", then " + arg);
                options.target = arg;
            } else {
                return fail("unknown argument: " + arg);
            }
        }
        if (!options.help && options.target.empty())
            return fail("no game folder, project file or scene file");
        return ParseResult{options, {}};
    }

    std::string usage(std::string_view program) {
        return "Usage: " + std::string(program) + " <game folder | project.json | scene file> [--fps N] [--backend=bgfx|sdl]"
               " [--size WxH]\n\n"
               "Runs a game with the engine. A game folder (or its project.json) names the game's code,\n"
               "its scenes and its assets: the start scene is pushed, the others can be asked by id.\n"
               "A scene file alone runs without any game's code installed (no service of a game).\n"
               "A scene that draws (its file lists \"drawSystems\") opens a window; closing it quits.\n"
               "Other scenes run without a window.\n\n"
               "  --fps N              Frames per second (default 60, 0: as fast as possible)\n"
               "  --backend=bgfx|sdl   What draws in the window (default bgfx; sdl when bgfx cannot start)\n"
               "  --size WxH           Size of the window, in pixels (default 1280x720)\n"
               "  --help, -h           Show this help\n";
    }
}
