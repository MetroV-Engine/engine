#pragma once

#include "Engine/Components/Graphics2D.hpp"

namespace metrov {
    /**
     * @brief The view of the world: an entity with a Camera and a Transform.
     *        Its Transform's position is the centre of the screen; zoom > 1
     *        magnifies. CameraDraw uses the first one it finds.
     */
    struct Camera {
        float zoom = 1.0f;
    };
}

E_REFLECT(metrov::Camera)
    E_FIELD(zoom, float)
E_END
