#include <boost/ut.hpp>

#include <filesystem>
#include <fstream>
#include <memory>
#include <string>
#include <vector>

#include "Engine/Components/Uuid.hpp"
#include "Engine/Project/Project.hpp"
#include "Engine/Scenes/SceneRegistry.hpp"
#include "Support/CaptureCerr.hpp"

using namespace boost::ut;
using namespace metrov;
namespace fs = std::filesystem;

namespace {
    const std::string EmptyScene = R"({"format":"metrov.world","version":1,"entities":[]})";

    // A game folder in the temporary directory, removed with the object.
    class GameFolder {
        public:
            GameFolder() : _root(fs::temp_directory_path() / ("metrov_project_" + uuid::toString(uuid::generate()))) {
                fs::create_directories(_root);
            }
            ~GameFolder() {
                std::error_code ignored;
                fs::remove_all(_root, ignored);
            }
            GameFolder(const GameFolder&) = delete;
            GameFolder& operator=(const GameFolder&) = delete;

            const fs::path& root() const { return _root; }

            fs::path write(const std::string& file, const std::string& text) const {
                const fs::path path = _root / file;
                fs::create_directories(path.parent_path());
                std::ofstream(path, std::ios::binary) << text;
                return path;
            }

            fs::path folder(const std::string& name) const {
                fs::create_directories(_root / name);
                return _root / name;
            }

        private:
            fs::path _root;
    };

    // A project text: the given members after the format and the version.
    std::string projectText(const std::string& members) {
        return R"({"format":"metrov.project","version":1)" + (members.empty() ? "" : "," + members) + "}";
    }

    // The members of a valid project whose only scene is scenes/level.json.
    const std::string Valid = R"("name":"Game","startScene":"level","scenes":{"level":"scenes/level.json"})";

    bool has(const std::vector<std::string>& messages, const std::string& part) {
        for (const std::string& message : messages)
            if (message.find(part) != std::string::npos)
                return true;
        return false;
    }

    std::optional<Project> parsed(const GameFolder& folder, const std::string& text, serial::Report& report) {
        return parseProject(text, folder.root(), report);
    }
}

void run_project_tests() {
    // ---- isProjectPath

    "isProjectPath: a folder or a file named project.json is a project"_test = [] {
        GameFolder folder;
        expect(isProjectPath(folder.root()));
        expect(isProjectPath(folder.root() / "project.json"));
        expect(isProjectPath("no/such/game/project.json"));   // the name is enough
    };

    "isProjectPath: any other file is a scene file, existing or not"_test = [] {
        GameFolder folder;
        expect(!isProjectPath(folder.write("level.json", EmptyScene)));
        expect(!isProjectPath("no/such/level.json"));
        expect(!isProjectPath("project.json.bak"));
    };

    // ---- parseProject: a valid project

    "a valid project gives its name, game, start scene, scenes and assets"_test = [] {
        GameFolder folder;
        folder.write("scenes/level.json", EmptyScene);
        folder.write("scenes/menu.json", EmptyScene);
        folder.folder("art");
        serial::Report report;

        const auto project = parsed(folder, projectText(R"("name":"My Game","game":"mygame","startScene":"menu",)"
                                                        R"("scenes":{"menu":"scenes/menu.json","level":"scenes/level.json"},)"
                                                        R"("assets":"art")"),
                                    report);

        expect((project.has_value()) >> fatal);
        expect(report.ok());
        expect(report.warnings.empty());
        expect(project->name == "My Game");
        expect(project->game == "mygame");
        expect(project->startScene == "menu");
        expect(project->root == folder.root());
        expect((project->scenes.size() == 2_ul) >> fatal);
        expect(project->scenes[0].id == "menu");   // the order of the file
        expect(project->scenes[1].id == "level");
        expect(project->scenes[0].file == (folder.root() / "scenes/menu.json").lexically_normal());
        expect(project->assets == (folder.root() / "art").lexically_normal());
    };

    "without 'game' the project installs no code; without 'assets' they are in its assets folder"_test = [] {
        GameFolder folder;
        folder.write("scenes/level.json", EmptyScene);
        serial::Report report;
        const auto project = parsed(folder, projectText(Valid), report);
        expect((project.has_value()) >> fatal);
        expect(project->game.empty());
        expect(project->assets == (folder.root() / "assets").lexically_normal());   // need not exist
    };

    "paths are resolved from the project's folder, '..' included; an absolute path is kept"_test = [] {
        GameFolder folder;
        folder.write("shared/common.json", EmptyScene);
        const fs::path absolute = folder.write("elsewhere/far.json", EmptyScene);
        const fs::path gameRoot = folder.folder("game");
        serial::Report report;
        const auto project = parseProject(projectText(R"("name":"G","startScene":"common","scenes":{"common":"../shared/common.json",)"
                                                      R"("far":")" + absolute.generic_string() + R"("})"),
                                          gameRoot, report);
        expect((project.has_value()) >> fatal);
        expect(project->scene("common")->file == (folder.root() / "shared/common.json").lexically_normal());
        expect(project->scene("far")->file == absolute.lexically_normal());
    };

    "an unknown key is a warning, and the project is still read"_test = [] {
        GameFolder folder;
        folder.write("scenes/level.json", EmptyScene);
        serial::Report report;
        const auto project = parsed(folder, projectText(Valid + R"(,"author":"me")"), report);
        expect(project.has_value());
        expect(report.ok());
        expect(has(report.warnings, "unknown key 'author'"));
    };

    // ---- parseProject: errors

    "text that is not JSON, or not a project, gives no project"_test = [] {
        GameFolder folder;
        serial::Report notJson;
        expect(!parsed(folder, "{not json", notJson).has_value());
        expect(has(notJson.errors, "invalid text"));

        serial::Report scene;
        expect(!parsed(folder, EmptyScene, scene).has_value());
        expect(has(scene.errors, "not a 'metrov.project' file"));

        serial::Report array;
        expect(!parsed(folder, "[]", array).has_value());
        expect(has(array.errors, "not a 'metrov.project' file"));

        serial::Report number;
        expect(!parsed(folder, R"({"format":1,"version":1})", number).has_value());
        expect(has(number.errors, "not a 'metrov.project' file"));
    };

    "a missing, wrong or newer version gives no project"_test = [] {
        GameFolder folder;
        serial::Report missing;
        expect(!parsed(folder, R"({"format":"metrov.project"})", missing).has_value());
        expect(has(missing.errors, "the format version is missing"));

        serial::Report text;
        expect(!parsed(folder, R"({"format":"metrov.project","version":"1"})", text).has_value());
        expect(has(text.errors, "the format version is missing"));

        serial::Report newer;
        expect(!parsed(folder, R"({"format":"metrov.project","version":2})", newer).has_value());
        expect(has(newer.errors, "unsupported format version 2"));

        serial::Report zero;
        expect(!parsed(folder, R"({"format":"metrov.project","version":0})", zero).has_value());
        expect(has(zero.errors, "unsupported format version 0"));
    };

    "every missing part is an error, all reported at once"_test = [] {
        GameFolder folder;
        serial::Report report;
        expect(!parsed(folder, projectText(""), report).has_value());
        expect(has(report.errors, "'name' must be a non-empty string"));
        expect(has(report.errors, "'scenes' must be an object"));
        expect(has(report.errors, "'startScene' must be a non-empty string"));
        expect(report.errors.size() == 3_ul);
    };

    "an empty name or game, or one that is not a string, is an error"_test = [] {
        GameFolder folder;
        folder.write("scenes/level.json", EmptyScene);
        serial::Report emptyName;
        expect(!parsed(folder, projectText(R"("name":"","startScene":"level","scenes":{"level":"scenes/level.json"})"),
                       emptyName).has_value());
        expect(has(emptyName.errors, "'name' must be a non-empty string"));

        serial::Report emptyGame;
        expect(!parsed(folder, projectText(Valid + R"(,"game":"")"), emptyGame).has_value());
        expect(has(emptyGame.errors, "'game' must be a non-empty string"));

        serial::Report numberGame;
        expect(!parsed(folder, projectText(Valid + R"(,"game":3)"), numberGame).has_value());
        expect(has(numberGame.errors, "'game' must be a non-empty string"));
    };

    "scenes that are empty or not an object are an error"_test = [] {
        GameFolder folder;
        serial::Report empty;
        expect(!parsed(folder, projectText(R"("name":"G","startScene":"a","scenes":{})"), empty).has_value());
        expect(has(empty.errors, "with at least one"));

        serial::Report array;
        expect(!parsed(folder, projectText(R"("name":"G","startScene":"a","scenes":["a.json"])"), array).has_value());
        expect(has(array.errors, "'scenes' must be an object"));
    };

    "a scene file that does not exist, or is not a non-empty string, is an error"_test = [] {
        GameFolder folder;
        folder.write("scenes/level.json", EmptyScene);
        folder.folder("scenes/folder.json");
        serial::Report report;
        const std::string text = projectText(R"("name":"G","startScene":"level","scenes":{"level":"scenes/level.json",)"
                                             R"("gone":"scenes/gone.json","dir":"scenes/folder.json","num":1,"blank":""})");
        expect(!parsed(folder, text, report).has_value());
        expect(has(report.errors, "scene 'gone': file 'scenes/gone.json' not found"));
        expect(has(report.errors, "scene 'dir': file 'scenes/folder.json' not found"));   // a folder is no file
        expect(has(report.errors, "scene 'num': its file must be a non-empty string"));
        expect(has(report.errors, "scene 'blank': its file must be a non-empty string"));
        expect(report.errors.size() == 4_ul);
    };

    "an empty scene id is an error"_test = [] {
        GameFolder folder;
        folder.write("scenes/level.json", EmptyScene);
        serial::Report report;
        expect(!parsed(folder, projectText(R"("name":"G","startScene":"level","scenes":{"level":"scenes/level.json",)"
                                           R"("":"scenes/level.json"})"),
                       report).has_value());
        expect(has(report.errors, "a scene id must not be empty"));
    };

    "a scene id that appears twice is an error, even with the same file"_test = [] {
        GameFolder folder;
        folder.write("scenes/level.json", EmptyScene);
        serial::Report report;
        expect(!parsed(folder, projectText(R"("name":"G","startScene":"level","scenes":{"level":"scenes/level.json",)"
                                           R"("level":"scenes/level.json"})"),
                       report).has_value());
        expect(has(report.errors, "the scene id 'level' appears twice in 'scenes'"));
    };

    "a top-level key that appears twice is an error"_test = [] {
        GameFolder folder;
        folder.write("scenes/level.json", EmptyScene);
        serial::Report report;
        expect(!parsed(folder, projectText(Valid + R"(,"name":"Other")"), report).has_value());
        expect(has(report.errors, "the key 'name' appears twice"));
    };

    "the same id in another object is not a repeated scene id"_test = [] {
        GameFolder folder;
        folder.write("scenes/level.json", EmptyScene);
        serial::Report report;
        const auto project = parsed(folder, projectText(Valid + R"(,"extra":{"level":1,"x":{"level":2}})"), report);
        expect(project.has_value());
        expect(report.ok());
    };

    "a start scene that is not one of the scenes is an error"_test = [] {
        GameFolder folder;
        folder.write("scenes/level.json", EmptyScene);
        serial::Report report;
        expect(!parsed(folder, projectText(R"("name":"G","startScene":"menu","scenes":{"level":"scenes/level.json"})"),
                       report).has_value());
        expect(has(report.errors, "the start scene 'menu' is not one of 'scenes'"));
    };

    "a start scene whose file is missing gives the file's error"_test = [] {
        GameFolder folder;
        serial::Report report;
        expect(!parsed(folder, projectText(Valid), report).has_value());
        expect(has(report.errors, "scene 'level': file 'scenes/level.json' not found"));
        expect(!has(report.errors, "start scene"));   // listed, only its file is missing
    };

    "an assets folder given but not found, or that is a file, is an error"_test = [] {
        GameFolder folder;
        folder.write("scenes/level.json", EmptyScene);
        folder.write("notes.txt", "x");
        serial::Report missing;
        expect(!parsed(folder, projectText(Valid + R"(,"assets":"art")"), missing).has_value());
        expect(has(missing.errors, "the assets folder 'art' was not found"));

        serial::Report file;
        expect(!parsed(folder, projectText(Valid + R"(,"assets":"notes.txt")"), file).has_value());
        expect(has(file.errors, "the assets folder 'notes.txt' was not found"));

        serial::Report empty;
        expect(!parsed(folder, projectText(Valid + R"(,"assets":"")"), empty).has_value());
        expect(has(empty.errors, "'assets' must be a non-empty string"));
    };

    "parseProject appends to the report and judges only its own errors"_test = [] {
        GameFolder folder;
        folder.write("scenes/level.json", EmptyScene);
        serial::Report report;
        report.errors.push_back("an earlier error");
        expect(parsed(folder, projectText(Valid), report).has_value());
        expect(report.errors.size() == 1_ul);
    };

    "parseProject prints nothing"_test = [] {
        GameFolder folder;
        serial::Report report;
        CaptureCerr cerr;
        (void)parsed(folder, "{not json", report);
        expect(cerr.text().empty());
    };

    // ---- Project::scene

    "scene finds a scene by id, and gives nullptr for an unknown one"_test = [] {
        Project project;
        project.scenes = {{"a", "a.json"}, {"b", "b.json"}};
        expect(project.scene("b") == &project.scenes[1]);
        expect(project.scene("c") == nullptr);
        expect(project.scene("") == nullptr);
        expect(Project{}.scene("a") == nullptr);
    };

    // ---- loadProject

    "loadProject reads the project.json of a folder"_test = [] {
        GameFolder folder;
        folder.write("scenes/level.json", EmptyScene);
        const fs::path file = folder.write("project.json", projectText(Valid));
        serial::Report report;

        const auto project = loadProject(folder.root(), &report);

        expect((project.has_value()) >> fatal);
        expect(report.ok());
        expect(project->file == file);
        expect(project->root == folder.root());
        expect(project->name == "Game");
    };

    "loadProject reads a project file given by its path, whatever its name"_test = [] {
        GameFolder folder;
        folder.write("scenes/level.json", EmptyScene);
        const fs::path file = folder.write("game.json", projectText(Valid));
        const auto project = loadProject(file);
        expect((project.has_value()) >> fatal);
        expect(project->file == file);
    };

    "loadProject of a folder without project.json, or of a missing file, is an error"_test = [] {
        GameFolder folder;
        CaptureCerr cerr;
        serial::Report empty;
        expect(!loadProject(folder.root(), &empty).has_value());
        expect(has(empty.errors, "cannot read the project file"));

        serial::Report missing;
        expect(!loadProject(folder.root() / "nope" / "project.json", &missing).has_value());
        expect(has(missing.errors, "cannot read the project file"));
    };

    "loadProject prints its errors and warnings with the project file"_test = [] {
        GameFolder folder;
        folder.write("scenes/level.json", EmptyScene);
        const fs::path file = folder.write("project.json", projectText(Valid + R"(,"author":"me","assets":"art")"));
        CaptureCerr cerr;

        expect(!loadProject(folder.root()).has_value());   // no report given: still printed

        expect(cerr.count("[project " + file.string() + "] error: the assets folder 'art' was not found") == 1_ul);
        expect(cerr.count("[project " + file.string() + "] warning: unknown key 'author'") == 1_ul);
    };

    "loadProject prints only what this call added to the report"_test = [] {
        GameFolder folder;
        folder.write("scenes/level.json", EmptyScene);
        folder.write("project.json", projectText(Valid));
        serial::Report report;
        report.errors.push_back("an earlier error");
        CaptureCerr cerr;
        expect(loadProject(folder.root(), &report).has_value());
        expect(cerr.text().empty());
    };

    // ---- registerScenes

    "registerScenes registers every scene under its id, read from its file on push"_test = [] {
        GameFolder folder;
        folder.write("scenes/level.json", EmptyScene);
        folder.write("scenes/menu.json", EmptyScene);
        serial::Report report;
        const auto project = parsed(folder, projectText(R"("name":"G","startScene":"menu",)"
                                                        R"("scenes":{"menu":"scenes/menu.json","level":"scenes/level.json"})"),
                                    report);
        SceneRegistry registry;

        expect(registerScenes(*project, registry, &report));

        expect(registry.size() == 2_ul);
        const std::unique_ptr<Scene> level = registry.create("level");
        expect((level != nullptr) >> fatal);
        expect(level->name() == "level");
        expect(registry.create("menu") != nullptr);
        expect(report.ok());
    };

    "registerScenes skips an id already taken, reports it, and registers the others"_test = [] {
        GameFolder folder;
        folder.write("scenes/level.json", EmptyScene);
        folder.write("scenes/menu.json", EmptyScene);
        serial::Report report;
        const auto project = parsed(folder, projectText(R"("name":"G","startScene":"menu",)"
                                                        R"("scenes":{"menu":"scenes/menu.json","level":"scenes/level.json"})"),
                                    report);
        SceneRegistry registry;
        registry.add("menu", [] { return std::make_unique<Scene>("other menu"); });
        CaptureCerr cerr;

        expect(!registerScenes(*project, registry, &report));

        expect(registry.create("menu")->name() == "other menu");   // kept
        expect(registry.has("level"));
        expect(has(report.errors, "scene 'menu': the id is already taken"));
        expect(cerr.count("the id is already taken") == 1_ul);
    };

    "registerScenes works without a report, and with a project without scenes"_test = [] {
        SceneRegistry registry;
        Project empty;
        expect(registerScenes(empty, registry));
        expect(registry.size() == 0_ul);

        Project clash;
        clash.scenes = {{"a", "a.json"}};
        registry.add("a", [] { return std::make_unique<Scene>(); });
        CaptureCerr cerr;
        expect(!registerScenes(clash, registry));
    };
}
