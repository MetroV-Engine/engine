#include "Engine/Rendering/DrawSystems/CameraDraw.hpp"

#include "Engine/Rendering/RenderService.hpp"

namespace metrov {
    std::optional<gfx::Camera2D> findCamera(ECS::Registry& registry) {
        for (auto [entity, transform, camera] : registry.view<Transform, Camera>()) {
            (void)entity;
            return gfx::Camera2D{transform.position, camera.zoom};
        }
        return std::nullopt;
    }

    void CameraDraw::draw(ECS::Registry& registry, RenderService& render) {
        if (const std::optional<gfx::Camera2D> camera = findCamera(registry))
            render.renderer().setCamera(*camera);
    }
}
