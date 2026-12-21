/*
    Created on: 11/17/26
    Filename: PlayerSystem.cpp
    Description: Walks and hops every entity with a PlayerController, from the engine's Input service.

    ███╗   ███╗███████╗████████╗██████╗  ██████╗ ██╗   ██╗
    ████╗ ████║██╔════╝╚══██╔══╝██╔══██╗██╔═══██╗██║   ██║
    ██╔████╔██║█████╗     ██║   ██████╔╝██║   ██║██║   ██║
    ██║╚██╔╝██║██╔══╝     ██║   ██╔══██╗██║   ██║╚██╗ ██╔╝
    ██║ ╚═╝ ██║███████╗   ██║   ██║  ██║╚██████╔╝ ╚████╔╝
    ╚═╝     ╚═╝╚══════╝   ╚═╝   ╚═╝  ╚═╝ ╚═════╝   ╚═══╝
*/

#include "PlayerSystem.hpp"

#include "Components/PlayerController.hpp"
#include "Engine/Events/Events.hpp"
#include "Events/Jumped.hpp"

#include "Engine/Components/Transform.hpp"
#include "Engine/Input/Input.hpp"
#include "Engine/Services/Services.hpp"

namespace playground {

void PlayerSystem::update(ECS::Registry &world, const double dt)
{
    bool left = false;
    bool right = false;
    bool jump = false;
    if (metrov::hasService<metrov::Input>(world)) {
        const metrov::Input &input = metrov::getService<metrov::Input>(world);
        left = input.isDown(metrov::Key::A) || input.isDown(metrov::Key::Left);
        right = input.isDown(metrov::Key::D) || input.isDown(metrov::Key::Right);
        jump = input.wasPressed(metrov::Key::Space);
    }
    const float step = static_cast<float>(dt);
    const int direction = (right ? 1 : 0) - (left ? 1 : 0);

    for (auto [entity, transform, controller] : world.view<metrov::Transform, PlayerController>()) {
        gfx::Vec2 &feet = transform.position;

        if (jump && !controller.airborne) {
            controller.airborne = true;
            controller.velocityY = -controller.jumpSpeed;
            controller.landingLeft = 0.0f;
            if (metrov::hasService<metrov::Events<Jumped>>(world))
                metrov::getService<metrov::Events<Jumped>>(world).send({});
        }

        if (direction != 0) {
            controller.facingLeft = direction < 0;
            feet.x += static_cast<float>(direction) * controller.walkSpeed * step;
        }

        if (controller.airborne) {
            controller.velocityY += controller.gravity * step;
            feet.y += controller.velocityY * step;
            // Only while falling: on the frame of the jump the feet are still on the ground.
            if (controller.velocityY > 0.0f && feet.y >= controller.groundY) {
                feet.y = controller.groundY;
                controller.velocityY = 0.0f;
                controller.airborne = false;
                controller.landingLeft = controller.landingSeconds;
            }
            continue;
        }

        if (controller.landingLeft > 0.0f)
            controller.landingLeft -= step;
        controller.walking = direction != 0;
    }
}

}
