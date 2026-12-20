#include "Engine/Rendering/DrawPass.hpp"

#include <exception>
#include <iostream>
#include <utility>

#include "Engine/Rendering/DrawSystemCatalog.hpp"

namespace metrov {
    DrawPass::DrawPass(const std::vector<std::string>& names, WarningHandler onWarning)
        : _onWarning(std::move(onWarning))
    {
        _systems.reserve(names.size());
        for (const std::string& name : names)
            add(name);
    }

    bool DrawPass::add(std::string_view name)
    {
        const std::string quoted = "'" + std::string(name) + "'";
        if (name.empty()) {
            warn("a draw system name must be a non-empty string, skipped");
            return false;
        }
        const DrawSystemCatalog& catalog = DrawSystemCatalog::instance();
        if (!catalog.has(name)) {
            warn("unknown draw system " + quoted + ", skipped");
            return false;
        }
        std::unique_ptr<IDrawSystem> system;
        try {
            system = catalog.create(name);
        } catch (const std::exception& thrown) {
            warn("draw system " + quoted + " failed to start: " + thrown.what() + ", skipped");
            return false;
        } catch (...) {
            warn("draw system " + quoted + " failed to start: unknown error, skipped");
            return false;
        }
        if (!system) {
            warn("draw system " + quoted + " cannot be created (see the draw system catalog's errors), skipped");
            return false;
        }
        _systems.push_back(std::move(system));
        return true;
    }

    bool DrawPass::add(std::unique_ptr<IDrawSystem> system)
    {
        if (!system)
            return false;
        _systems.push_back(std::move(system));
        return true;
    }

    void DrawPass::draw(ECS::Registry& world, RenderService& render)
    {
        for (const std::unique_ptr<IDrawSystem>& system : _systems)
            system->draw(world, render);
    }

    std::vector<std::string> DrawPass::names() const
    {
        std::vector<std::string> result;
        result.reserve(_systems.size());
        for (const std::unique_ptr<IDrawSystem>& system : _systems)
            result.push_back(system->name());
        return result;
    }

    void DrawPass::warn(const std::string& message) const
    {
        if (_onWarning) {
            _onWarning(message);
            return;
        }
        // Through std::cerr until the engine has its logger.
        std::cerr << "[draw] warning: " << message << '\n';
    }
}
