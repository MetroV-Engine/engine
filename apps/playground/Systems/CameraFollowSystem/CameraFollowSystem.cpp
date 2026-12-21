/*
    Created on: 11/17/26
    Filename: CameraFollowSystem.cpp
    Description: Keeps each Camera on the x of the entity it follows.

    ███╗   ███╗███████╗████████╗██████╗  ██████╗ ██╗   ██╗
    ████╗ ████║██╔════╝╚══██╔══╝██╔══██╗██╔═══██╗██║   ██║
    ██╔████╔██║█████╗     ██║   ██████╔╝██║   ██║██║   ██║
    ██║╚██╔╝██║██╔══╝     ██║   ██╔══██╗██║   ██║╚██╗ ██╔╝
    ██║ ╚═╝ ██║███████╗   ██║   ██║  ██║╚██████╔╝ ╚████╔╝
    ╚═╝     ╚═╝╚══════╝   ╚═╝   ╚═╝  ╚═╝ ╚═════╝   ╚═══╝
*/

#include "CameraFollowSystem.hpp"

#include "Components/CameraFollow.hpp"

#include "Engine/Components/Transform.hpp"
#include "Engine/Components/Name.hpp"

namespace playground {

void CameraFollowSystem::update(ECS::Registry &world, double)
{
    for (auto [camera, cameraTransform, settings] : world.view<metrov::Transform, CameraFollow>()) {
        if (settings.target.empty())
            continue;
        for (auto [target, name, targetTransform] : world.view<metrov::Name, metrov::Transform>()) {
            // Only x: following the hops would bob the whole view.
            if (name.value == settings.target && target != camera) {
                cameraTransform.position.x = targetTransform.position.x;
                break;
            }
        }
    }
}

}
