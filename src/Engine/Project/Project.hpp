#pragma once

#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "Engine/Serialization/Serialization.hpp"

namespace metrov {
    class SceneRegistry;

    /** @brief One scene of a project: its id and its scene file. */
    struct ProjectScene {
        std::string id;                  ///< what SceneRequests and SceneManager::push(id) name
        std::filesystem::path file;      ///< the scene file, resolved from the project's folder
    };

    /**
     * @brief A game folder: what to load and where its files are. Read from
     *        its project file (project.json) by loadProject().
     *
     * @code
     * {
     *   "format": "metrov.project",
     *   "version": 1,
     *   "name": "Playground",
     *   "game": "playground",
     *   "startScene": "level",
     *   "scenes": { "level": "scenes/level.json" },
     *   "assets": "assets"
     * }
     * @endcode
     *
     * Paths are relative to the folder of the project file (an absolute path
     * is kept as it is).
     */
    struct Project {
        std::filesystem::path file;      ///< the project file that was read
        std::filesystem::path root;      ///< its folder: relative paths start there
        std::string name;                ///< "name": shown to the player (the window's title)
        std::string game;                ///< "game": the code to install (GameCatalog name); empty: data only
        std::string startScene;          ///< "startScene": the id of the scene pushed first
        std::vector<ProjectScene> scenes;   ///< "scenes", in the order of the file
        std::filesystem::path assets;    ///< "assets": textures and fonts (default: the "assets" folder)

        /** @brief The scene of that id, or nullptr. */
        [[nodiscard]] const ProjectScene* scene(std::string_view id) const;
    };

    /** @brief Name of the project file in a game folder. */
    inline constexpr std::string_view ProjectFileName = "project.json";
    /** @brief The "format" a project file declares. */
    inline constexpr std::string_view ProjectFormatName = "metrov.project";
    /** @brief The newest project format version this build reads. */
    inline constexpr int ProjectFormatVersion = 1;

    /**
     * @brief Whether `target` names a project rather than a scene file: a
     *        folder, or a file named project.json. Does not read it.
     */
    [[nodiscard]] bool isProjectPath(const std::filesystem::path& target);

    /**
     * @brief Reads and checks a project: `target` is its folder (the project
     *        file is then <folder>/project.json) or its project file.
     *
     * Errors (nullopt is returned): a file that cannot be read, text that is
     * not JSON, a wrong "format" or "version", a missing or empty "name", a
     * "game" that is not a non-empty string, a "scenes" block that is not a
     * non-empty object, a scene whose id is empty or repeated or whose file
     * is not a non-empty string or does not exist, a "startScene" that is not
     * one of the scenes, an "assets" folder given but not found. Every error
     * is reported, not only the first.
     *
     * Warnings: a key the format does not know (ignored).
     *
     * Every error and warning is printed on std::cerr, as
     * "[project <file>] error|warning: ...", and added to `report`.
     */
    [[nodiscard]] std::optional<Project> loadProject(const std::filesystem::path& target,
                                                     serial::Report* report = nullptr);

    /**
     * @brief Checks a project's text, read from a file in `root` (the paths
     *        it holds are resolved from there). loadProject() reads the file
     *        and calls it. Prints nothing.
     */
    [[nodiscard]] std::optional<Project> parseProject(std::string_view text, const std::filesystem::path& root,
                                                      serial::Report& report);

    /**
     * @brief Registers every scene of the project under its id, as a
     *        DataScene read from its file on each push (addDataScene()).
     * @return false when an id was already taken in `registry` (that scene
     *         is skipped, with an error in `report`); the others are registered.
     */
    bool registerScenes(const Project& project, SceneRegistry& registry, serial::Report* report = nullptr);
}
