/*
    Created on: 12/21/26
    Filename: PauseSystems.cpp
    Description: Escape opens the pause scene over the level; in it, Escape closes it and R restarts the level.

    ███╗   ███╗███████╗████████╗██████╗  ██████╗ ██╗   ██╗
    ████╗ ████║██╔════╝╚══██╔══╝██╔══██╗██╔═══██╗██║   ██║
    ██╔████╔██║█████╗     ██║   ██████╔╝██║   ██║██║   ██║
    ██║╚██╔╝██║██╔══╝     ██║   ██╔══██╗██║   ██║╚██╗ ██╔╝
    ██║ ╚═╝ ██║███████╗   ██║   ██║  ██║╚██████╔╝ ╚████╔╝
    ╚═╝     ╚═╝╚══════╝   ╚═╝   ╚═╝  ╚═╝ ╚═════╝   ╚═══╝
*/
#include "PauseSystems.hpp"

#include "Engine/Input/Input.hpp"
#include "Engine/Scenes/SceneRequests.hpp"
#include "Engine/Services/Services.hpp"

namespace playground {

namespace {

bool hasServices(const ECS::Registry &world)
{
    return metrov::hasService<metrov::Input>(world) && metrov::hasService<metrov::SceneRequests>(world);
}

} // namespace

void OpenPauseSystem::update(ECS::Registry &world, double)
{
    if (!hasServices(world))
        return;
    metrov::Input &input = metrov::getService<metrov::Input>(world);
    if (!input.wasPressed(metrov::Key::Escape))
        return;
    input.consume(metrov::Key::Escape);
    metrov::getService<metrov::SceneRequests>(world).push("pause");
}

void PauseMenuSystem::update(ECS::Registry &world, double)
{
    if (!hasServices(world))
        return;
    metrov::Input &input = metrov::getService<metrov::Input>(world);
    metrov::SceneRequests &requests = metrov::getService<metrov::SceneRequests>(world);
    if (input.wasPressed(metrov::Key::Escape)) {
        input.consume(metrov::Key::Escape);
        requests.pop();
    } else if (input.wasPressed(metrov::Key::R)) {
        input.consume(metrov::Key::R);
        // Applied in this order after the update: the stack is emptied, then holds a new level.
        requests.popAll();
        requests.push("level");
    }
}

}
