#pragma once

#include <optional>
#include <string>

#include "ECS/ECS.hpp"
#include "Engine/Components/Camera.hpp"
#include "Engine/Components/Transform.hpp"
#include "Engine/Rendering/DrawSystemCatalog.hpp"
#include "Engine/Rendering/IDrawSystem.hpp"

namespace metrov {
    /**
     * @brief The view of the first entity with a Camera and a Transform: its
     *        position is the centre of the screen, its zoom the Camera's.
     * @return Nothing when no entity has both.
     */
    std::optional<gfx::Camera2D> findCamera(ECS::Registry& registry);

    /**
     * @brief Sets the renderer's camera to findCamera(); leaves it as it is
     *        without a Camera entity. List it before WorldDraw in a scene file.
     */
    class CameraDraw final : public IDrawSystem {
        public:
            void draw(ECS::Registry& registry, RenderService& render) override;
            std::string name() const override { return "metrov::CameraDraw"; }
    };
}

E_DRAW_SYSTEM(metrov::CameraDraw)
