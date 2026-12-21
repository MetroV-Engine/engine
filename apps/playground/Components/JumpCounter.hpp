/*
    Created on: 12/21/26
    Filename: JumpCounter.hpp
    Description: A Text that counts the player's jumps.

    ███╗   ███╗███████╗████████╗██████╗  ██████╗ ██╗   ██╗
    ████╗ ████║██╔════╝╚══██╔══╝██╔══██╗██╔═══██╗██║   ██║
    ██╔████╔██║█████╗     ██║   ██████╔╝██║   ██║██║   ██║
    ██║╚██╔╝██║██╔══╝     ██║   ██╔══██╗██║   ██║╚██╗ ██╔╝
    ██║ ╚═╝ ██║███████╗   ██║   ██║  ██║╚██████╔╝ ╚████╔╝
    ╚═╝     ╚═╝╚══════╝   ╚═╝   ╚═╝  ╚═╝ ╚═════╝   ╚═══╝
*/

#pragma once

#include "ECS/Reflection/Reflection.hpp"

namespace playground {

// On an entity with a metrov::Text: JumpCounterSystem adds the Jumped events of the frame and writes "Jumps: N".
struct JumpCounter
{
    int jumps = 0;
};

}

E_REFLECT(playground::JumpCounter)
    E_FIELD(jumps, int)
E_END
