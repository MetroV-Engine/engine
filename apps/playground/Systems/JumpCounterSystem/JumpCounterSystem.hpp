/*
    Created on: 12/21/26
    Filename: JumpCounterSystem.hpp
    Description: Counts the Jumped events into the JumpCounter texts.

    ███╗   ███╗███████╗████████╗██████╗  ██████╗ ██╗   ██╗
    ████╗ ████║██╔════╝╚══██╔══╝██╔══██╗██╔═══██╗██║   ██║
    ██╔████╔██║█████╗     ██║   ██████╔╝██║   ██║██║   ██║
    ██║╚██╔╝██║██╔══╝     ██║   ██╔══██╗██║   ██║╚██╗ ██╔╝
    ██║ ╚═╝ ██║███████╗   ██║   ██║  ██║╚██████╔╝ ╚████╔╝
    ╚═╝     ╚═╝╚══════╝   ╚═╝   ╚═╝  ╚═╝ ╚═════╝   ╚═══╝
*/

#pragma once

#include "ECS/Core/System/SystemCatalog.hpp"
#include "ECS/ECS.hpp"
#include "Engine/Events/Events.hpp"
#include "Events/Jumped.hpp"

#include <string>

namespace playground {

class JumpCounterSystem : public ECS::ISystem
{
public:
    // Reads each Jumped event once (its own EventReader) and rewrites the text of every JumpCounter.
    // Without the Events<Jumped> queue (no Engine), the texts are only written.
    void update(ECS::Registry &world, double dt) override;
    const std::string name() const override { return "playground::JumpCounterSystem"; }

private:
    metrov::EventReader<Jumped> _jumps;
};

}

// Found by name: the scene file lists it in "systems".
E_SYSTEM(playground::JumpCounterSystem)
