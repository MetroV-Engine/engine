#include "Engine/Scenes/SceneManager.hpp"

namespace metrov {
    void SceneManager::push(std::unique_ptr<Scene> scene)
    {
        if (!scene)
            return;
        if (_initializer)
            _initializer(*scene);
        if (!_scenes.empty())
            _scenes.back()->onPause();
        _scenes.push_back(std::move(scene));
        _scenes.back()->onEnter();
    }

    bool SceneManager::push(const std::string& id)
    {
        std::unique_ptr<Scene> scene = _registry.create(id);
        if (!scene)
            return false;
        push(std::move(scene));
        return true;
    }

    void SceneManager::pop()
    {
        if (_scenes.empty())
            return;
        _scenes.back()->onExit();
        _scenes.pop_back();
        if (!_scenes.empty())
            _scenes.back()->onResume();
    }

    void SceneManager::clear()
    {
        while (!_scenes.empty()) {
            _scenes.back()->onExit();
            _scenes.pop_back();
        }
    }

    void SceneManager::replace(std::unique_ptr<Scene> scene)
    {
        if (!scene)
            return;
        if (!_scenes.empty()) {
            _scenes.back()->onExit();
            _scenes.pop_back();
        }
        if (_initializer)
            _initializer(*scene);
        _scenes.push_back(std::move(scene));
        _scenes.back()->onEnter();
    }

    bool SceneManager::replace(const std::string& id)
    {
        std::unique_ptr<Scene> scene = _registry.create(id);
        if (!scene)
            return false;
        replace(std::move(scene));
        return true;
    }

    std::size_t SceneManager::lowestReached(bool Scene::*letsThrough) const
    {
        std::size_t lowest = _scenes.size() - 1;
        while (lowest > 0 && (*_scenes[lowest]).*letsThrough)
            --lowest;
        return lowest;
    }

    void SceneManager::update(double dt)
    {
        if (_scenes.empty())
            return;
        // By index, from the top: a scene's update must not change the stack
        // (SceneRequests are applied after), but the count is read once anyway.
        const std::size_t lowest = lowestReached(&Scene::letsUpdateThrough);
        for (std::size_t i = _scenes.size(); i-- > lowest;)
            _scenes[i]->update(dt);
    }

    void SceneManager::draw(RenderService& render)
    {
        if (_scenes.empty())
            return;
        for (std::size_t i = lowestReached(&Scene::letsDrawThrough); i < _scenes.size(); ++i)
            _scenes[i]->draw(render);
    }

    void SceneManager::forEach(const std::function<void(Scene&)>& fn) const
    {
        for (const auto& scene : _scenes)
            fn(*scene);
    }
}
