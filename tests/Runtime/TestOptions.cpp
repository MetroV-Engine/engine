#include <boost/ut.hpp>

#include <string>
#include <vector>

#include "Options.hpp"

using namespace boost::ut;
using runtime::parseOptions;

namespace {
    using Args = std::vector<std::string>;

    // The error of a command line that must be refused ("" when it is accepted).
    std::string refusal(const Args& args) {
        const runtime::ParseResult result = parseOptions(args);
        return result.options ? std::string{} : result.error;
    }

    bool contains(const std::string& text, const std::string& part) {
        return text.find(part) != std::string::npos;
    }
}

void run_options_tests() {
    // ---- parseSize

    "parseSize reads WxH"_test = [] {
        const auto size = runtime::parseSize("1280x720");
        expect((size.has_value()) >> fatal);
        expect(size->first == 1280_u);
        expect(size->second == 720_u);
    };

    "parseSize accepts 1x1 and the largest size"_test = [] {
        expect(runtime::parseSize("1x1").has_value());
        const std::string largest = std::to_string(runtime::MaxSize) + "x" + std::to_string(runtime::MaxSize);
        expect(runtime::parseSize(largest).has_value());
    };

    "parseSize refuses a 0 size, a missing side and other text"_test = [] {
        for (const char* text : {"0x10", "10x0", "10x", "x10", "10x10x1", "axb", "10", "10X10", "-1x10", " 10x10", ""})
            expect(!runtime::parseSize(text).has_value()) << text;
    };

    "parseSize refuses a side over MaxSize or over 32 bits"_test = [] {
        const std::string over = std::to_string(runtime::MaxSize + 1);
        expect(!runtime::parseSize(over + "x10").has_value());
        expect(!runtime::parseSize("10x" + over).has_value());
        expect(!runtime::parseSize("99999999999x10").has_value());
    };

    // ---- parseFps

    "parseFps reads a number, 0 included"_test = [] {
        expect(runtime::parseFps("60") == 60.0);
        expect(runtime::parseFps("29.97") == 29.97);
        expect(runtime::parseFps("0") == 0.0);
    };

    "parseFps refuses negative, infinite, NaN and other text"_test = [] {
        for (const char* text : {"-1", "inf", "nan", "abc", "60fps", "+60", " 60", ""})
            expect(!runtime::parseFps(text).has_value()) << text;
    };

    // ---- parseBackend

    "parseBackend reads sdl and bgfx"_test = [] {
        expect(runtime::parseBackend("sdl") == gfx::Backend::Sdl3Cpu);
        expect(runtime::parseBackend("bgfx") == gfx::Backend::Bgfx);
    };

    "parseBackend refuses any other name"_test = [] {
        for (const char* text : {"SDL", "null", "vulkan", "sdl ", ""})
            expect(!runtime::parseBackend(text).has_value()) << text;
    };

    // ---- parseOptions: accepted

    "parseOptions takes a scene file with the defaults"_test = [] {
        const runtime::ParseResult result = parseOptions({"level.json"});
        expect((result.options.has_value()) >> fatal);
        expect(result.error.empty());
        expect(result.options->target == "level.json");
        expect(result.options->fps == 60.0);
        expect(result.options->backend == gfx::Backend::Bgfx);   // bgfx is the main renderer
        expect(result.options->width == 1280_u);
        expect(result.options->height == 720_u);
        expect(!result.options->help);
    };

    "parseOptions takes a game folder or a project file as it is, without reading it"_test = [] {
        expect(parseOptions({"apps/playground"}).options->target == "apps/playground");
        expect(parseOptions({"games/sokoban/project.json"}).options->target == "games/sokoban/project.json");
        expect(parseOptions({"no/such/folder"}).options->target == "no/such/folder");   // checked when run
    };

    "usage names the three things the runtime runs"_test = [] {
        const std::string text = runtime::usage("runtime");
        expect(contains(text, "A game folder (or its project.json)"));
        expect(contains(text, "A scene file alone runs without any game's code installed"));
    };

    "parseOptions reads every option, in any order"_test = [] {
        const runtime::ParseResult result =
            parseOptions({"--size", "800x600", "--backend=sdl", "level.json", "--fps", "0"});
        expect((result.options.has_value()) >> fatal);
        expect(result.options->target == "level.json");
        expect(result.options->fps == 0.0);
        expect(result.options->backend == gfx::Backend::Sdl3Cpu);
        expect(result.options->width == 800_u);
        expect(result.options->height == 600_u);
    };

    "parseOptions keeps the last value of an option given twice"_test = [] {
        const runtime::ParseResult result = parseOptions({"a.json", "--fps", "30", "--fps", "10"});
        expect((result.options.has_value()) >> fatal);
        expect(result.options->fps == 10.0);
    };

    "parseOptions accepts --help and -h without a scene file"_test = [] {
        for (const char* help : {"--help", "-h"}) {
            const runtime::ParseResult result = parseOptions({help});
            expect((result.options.has_value()) >> fatal);
            expect(result.options->help);
        }
    };

    // ---- parseOptions: refused

    "parseOptions refuses nothing to run"_test = [] {
        expect(contains(refusal({}), "no game folder, project file or scene file"));
        expect(contains(refusal({"--fps", "30"}), "no game folder, project file or scene file"));
    };

    "parseOptions refuses a second thing to run"_test = [] {
        expect(contains(refusal({"a.json", "b.json"}), "only one game or scene file"));
    };

    "parseOptions refuses an unknown argument"_test = [] {
        for (const char* arg : {"--frames", "-x", "--backend", "--fullscreen"})
            expect(contains(refusal({"a.json", arg}), "unknown argument")) << arg;
    };

    "parseOptions refuses an option without its value"_test = [] {
        expect(contains(refusal({"a.json", "--fps"}), "--fps needs a value"));
        expect(contains(refusal({"a.json", "--size"}), "--size needs a value"));
    };

    "parseOptions refuses an invalid value"_test = [] {
        expect(contains(refusal({"a.json", "--fps", "-1"}), "invalid --fps value: -1"));
        expect(contains(refusal({"a.json", "--size", "0x1"}), "invalid --size value: 0x1"));
        expect(contains(refusal({"a.json", "--backend=gl"}), "unknown backend: gl"));
        expect(contains(refusal({"a.json", "--backend="}), "unknown backend"));
    };

    // ---- usage

    "--backend=bgfx keeps the default, the last --backend wins"_test = [] {
        expect(parseOptions({"a.json", "--backend=bgfx"}).options->backend == gfx::Backend::Bgfx);
        expect(parseOptions({"a.json", "--backend=sdl", "--backend=bgfx"}).options->backend == gfx::Backend::Bgfx);
        expect(parseOptions({"a.json", "--backend=bgfx", "--backend=sdl"}).options->backend == gfx::Backend::Sdl3Cpu);
    };

    "usage says bgfx draws by default and sdl is the fallback"_test = [] {
        const std::string text = runtime::usage("./runtime");
        expect(contains(text, "default bgfx"));
        expect(contains(text, "sdl when bgfx cannot start"));
    };

    "usage names the program and every option"_test = [] {
        const std::string text = runtime::usage("./runtime");
        expect(contains(text, "Usage: ./runtime <game folder | project.json | scene file>"));
        for (const char* option : {"--fps", "--backend=bgfx|sdl", "--size", "--help"})
            expect(contains(text, option)) << option;
    };
}
