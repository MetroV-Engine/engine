/*
    Created on: 12/21/26
    Filename: JumpCounterSystem.cpp
    Description: Counts the Jumped events into the JumpCounter texts.

    ███╗   ███╗███████╗████████╗██████╗  ██████╗ ██╗   ██╗
    ████╗ ████║██╔════╝╚══██╔══╝██╔══██╗██╔═══██╗██║   ██║
    ██╔████╔██║█████╗     ██║   ██████╔╝██║   ██║██║   ██║
    ██║╚██╔╝██║██╔══╝     ██║   ██╔══██╗██║   ██║╚██╗ ██╔╝
    ██║ ╚═╝ ██║███████╗   ██║   ██║  ██║╚██████╔╝ ╚████╔╝
    ╚═╝     ╚═╝╚══════╝   ╚═╝   ╚═╝  ╚═╝ ╚═════╝   ╚═══╝
*/
#include "JumpCounterSystem.hpp"

#include "Components/JumpCounter.hpp"
#include "Engine/Components/Text.hpp"
#include "Engine/Services/Services.hpp"

namespace playground {

void JumpCounterSystem::update(ECS::Registry &world, double)
{
    int jumped = 0;
    if (metrov::hasService<metrov::Events<Jumped>>(world))
        for ([[maybe_unused]] const Jumped &event : _jumps.read(metrov::getService<metrov::Events<Jumped>>(world)))
            ++jumped;

    for (auto [entity, counter, text] : world.view<JumpCounter, metrov::Text>()) {
        counter.jumps += jumped;
        text.text = "Jumps: " + std::to_string(counter.jumps);
    }
}

}
