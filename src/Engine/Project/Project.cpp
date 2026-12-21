#include "Engine/Project/Project.hpp"

#include <fstream>
#include <iostream>
#include <set>
#include <sstream>
#include <system_error>

#include <nlohmann/json.hpp>

#include "Engine/Scenes/DataScene.hpp"
#include "Engine/Scenes/SceneRegistry.hpp"

namespace metrov {
    namespace {
        // Ordered: the scenes keep the order of the file.
        using Json = nlohmann::ordered_json;

        const std::set<std::string, std::less<>> KnownKeys = {"format", "version", "name", "game",
                                                              "startScene", "scenes", "assets"};

        std::filesystem::path resolve(const std::filesystem::path& root, const std::string& path)
        {
            const std::filesystem::path given(path);
            return (given.is_absolute() ? given : root / given).lexically_normal();
        }

        bool isFile(const std::filesystem::path& path)
        {
            std::error_code error;
            return std::filesystem::is_regular_file(path, error);
        }

        bool isFolder(const std::filesystem::path& path)
        {
            std::error_code error;
            return std::filesystem::is_directory(path, error);
        }

        // A string value that must be there and not be empty.
        std::optional<std::string> requiredString(const Json& doc, const char* key, serial::Report& report)
        {
            if (!doc.contains(key) || !doc[key].is_string() || doc[key].get<std::string>().empty()) {
                report.errors.push_back(std::string("'") + key + "' must be a non-empty string");
                return std::nullopt;
            }
            return doc[key].get<std::string>();
        }

        // Parses the text and lists the keys repeated in the top object and in
        // its "scenes" object: a JSON object keeps only one of them silently.
        bool parse(std::string_view text, Json& doc, std::vector<std::string>& repeated, serial::Report& report)
        {
            std::string topKey;
            std::set<std::string> topKeys;
            std::set<std::string> sceneIds;
            const Json::parser_callback_t watch = [&](int depth, Json::parse_event_t event, Json& parsed) {
                if (event != Json::parse_event_t::key)
                    return true;
                const std::string key = parsed.get<std::string>();
                if (depth == 1) {
                    topKey = key;
                    if (!topKeys.insert(key).second)
                        repeated.push_back("the key '" + key + "' appears twice");
                } else if (depth == 2 && topKey == "scenes" && !sceneIds.insert(key).second) {
                    repeated.push_back("the scene id '" + key + "' appears twice in 'scenes'");
                }
                return true;
            };
            try {
                doc = Json::parse(text.begin(), text.end(), watch);
            } catch (const Json::exception& error) {
                report.errors.push_back(std::string("invalid text: ") + error.what());
                return false;
            }
            return true;
        }

        void readScenes(const Json& doc, Project& project, serial::Report& report)
        {
            if (!doc.contains("scenes") || !doc["scenes"].is_object() || doc["scenes"].empty()) {
                report.errors.push_back("'scenes' must be an object of scene ids to scene files, with at least one");
                return;
            }
            for (const auto& [id, file] : doc["scenes"].items()) {
                if (id.empty()) {
                    report.errors.push_back("'scenes': a scene id must not be empty");
                    continue;
                }
                if (!file.is_string() || file.get<std::string>().empty()) {
                    report.errors.push_back("scene '" + id + "': its file must be a non-empty string");
                    continue;
                }
                const std::filesystem::path path = resolve(project.root, file.get<std::string>());
                if (!isFile(path)) {
                    report.errors.push_back("scene '" + id + "': file '" + file.get<std::string>() + "' not found");
                    continue;
                }
                project.scenes.push_back({id, path});
            }
        }

        void print(const std::filesystem::path& file, const serial::Report& report)
        {
            // Through std::cerr until the engine has a logger.
            for (const std::string& error : report.errors)
                std::cerr << "[project " << file.string() << "] error: " << error << '\n';
            for (const std::string& warning : report.warnings)
                std::cerr << "[project " << file.string() << "] warning: " << warning << '\n';
        }
    }

    const ProjectScene* Project::scene(std::string_view id) const
    {
        for (const ProjectScene& candidate : scenes)
            if (candidate.id == id)
                return &candidate;
        return nullptr;
    }

    bool isProjectPath(const std::filesystem::path& target)
    {
        return isFolder(target) || target.filename() == ProjectFileName;
    }

    std::optional<Project> parseProject(std::string_view text, const std::filesystem::path& root,
                                        serial::Report& report)
    {
        const std::size_t errorsBefore = report.errors.size();   // the Report may hold earlier errors
        Json doc;
        std::vector<std::string> repeated;
        if (!parse(text, doc, repeated, report))
            return std::nullopt;
        // Compared as a std::string: json != std::string_view is ambiguous for MSVC
        // in C++20 (json converts to string_view, so the reversed == also matches).
        if (!doc.is_object() || !doc.contains("format") || !doc["format"].is_string()
            || doc["format"].get<std::string>() != ProjectFormatName) {
            report.errors.push_back("not a '" + std::string(ProjectFormatName) + "' file");
            return std::nullopt;
        }
        if (!doc.contains("version") || !doc["version"].is_number_integer()) {
            report.errors.push_back("the format version is missing");
            return std::nullopt;
        }
        const auto version = doc["version"].get<long long>();
        if (version < 1 || version > ProjectFormatVersion) {
            report.errors.push_back("unsupported format version " + std::to_string(version) + " (this build reads up to " +
                                    std::to_string(ProjectFormatVersion) + ")");
            return std::nullopt;
        }

        Project project;
        project.root = root;
        report.errors.insert(report.errors.end(), repeated.begin(), repeated.end());
        for (const auto& [key, value] : doc.items()) {
            (void)value;
            if (!KnownKeys.contains(key))
                report.warnings.push_back("unknown key '" + key + "', ignored");
        }
        if (auto name = requiredString(doc, "name", report))
            project.name = *name;
        if (doc.contains("game")) {
            if (auto game = requiredString(doc, "game", report))
                project.game = *game;
        }
        readScenes(doc, project, report);
        if (auto start = requiredString(doc, "startScene", report)) {
            project.startScene = *start;
            const bool listed = doc.contains("scenes") && doc["scenes"].is_object() && doc["scenes"].contains(*start);
            if (!listed)
                report.errors.push_back("the start scene '" + *start + "' is not one of 'scenes'");
        }
        if (doc.contains("assets")) {
            if (auto assets = requiredString(doc, "assets", report)) {
                project.assets = resolve(root, *assets);
                if (!isFolder(project.assets))
                    report.errors.push_back("the assets folder '" + *assets + "' was not found");
            }
        } else {
            project.assets = resolve(root, "assets");   // may not exist: a game without assets
        }

        if (report.errors.size() != errorsBefore)
            return std::nullopt;
        return project;
    }

    std::optional<Project> loadProject(const std::filesystem::path& target, serial::Report* report)
    {
        serial::Report local;
        serial::Report& rep = report ? *report : local;
        const std::size_t errorsBefore = rep.errors.size();
        const std::size_t warningsBefore = rep.warnings.size();

        const std::filesystem::path file = isFolder(target) ? target / ProjectFileName : target;
        std::optional<Project> project;
        std::ifstream in(file, std::ios::binary);
        if (!in) {
            rep.errors.push_back("cannot read the project file");
        } else {
            std::ostringstream text;
            text << in.rdbuf();
            project = parseProject(text.str(), file.parent_path(), rep);
            if (project)
                project->file = file;
        }

        serial::Report added;
        added.errors.assign(rep.errors.begin() + static_cast<std::ptrdiff_t>(errorsBefore), rep.errors.end());
        added.warnings.assign(rep.warnings.begin() + static_cast<std::ptrdiff_t>(warningsBefore), rep.warnings.end());
        print(file, added);
        return project;
    }

    bool registerScenes(const Project& project, SceneRegistry& registry, serial::Report* report)
    {
        bool all = true;
        for (const ProjectScene& scene : project.scenes) {
            if (addDataScene(registry, scene.id, scene.file))
                continue;
            all = false;
            const std::string error = "scene '" + scene.id + "': the id is already taken, not registered";
            std::cerr << "[project " << project.file.string() << "] error: " << error << '\n';
            if (report)
                report->errors.push_back(error);
        }
        return all;
    }
}
