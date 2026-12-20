#pragma once

#include <stdexcept>
#include <string>

#include "ECS/Core/Registry.hpp"
#include "ECS/Reflection/Descriptor.hpp"
#include "ECS/Reflection/TypeRegistry.hpp"   // defines the registration E_REFLECT calls

namespace metrov {
    /**
     * @brief Optional display name of an entity, stored as a regular component.
     *
     * A display name is for people (the editor's hierarchy, logs), not for
     * the ECS: the ECS knows nothing about it. Added by spawnEntity(registry,
     * name) when the name is not empty; it can then be read, replaced or
     * removed like any component. Entities without one (most of them: tiles,
     * bullets...) cost nothing; tools show them with displayName().
     *
     * Not an identity: two entities may share a name. Scene files identify
     * entities by their Uuid.
     */
    struct Name {
        std::string value;
    };

    /**
     * @brief Creates an entity, with a Name when `name` is not empty.
     * @return The new entity. Under runDeferred, the entity and its Name
     *         only exist after the flush (see ECS::Registry::spawnEntity).
     */
    inline ECS::Entity spawnEntity(ECS::Registry& registry, const std::string& name) {
        const ECS::Entity entity = registry.spawnEntity();
        if (!name.empty())
            registry.addComponent(entity, Name{name});
        return entity;
    }

    /**
     * @brief Label to show for an entity: its Name, or "Entity <index>".
     *
     * Most entities have no Name (or an empty one); tools still need to show
     * them, so this falls back on the index. The fallback is not a stable
     * identity: indices are reused after a kill and may differ after a scene
     * is reloaded.
     * @throws std::invalid_argument if the entity is not alive.
     */
    [[nodiscard]] inline std::string displayName(const ECS::Registry& registry, ECS::Entity entity) {
        if (!registry.isAlive(entity))
            throw std::invalid_argument("displayName: the entity is not alive");
        const ECS::ComponentStorage<Name>* names = registry.getIf<Name>();
        if (names && names->has(entity.index()) && !names->get(entity.index()).value.empty())
            return names->get(entity.index()).value;
        return "Entity " + std::to_string(entity.index());
    }
}

// Reflected in the header, like Uuid: every program that includes it
// registers the type (a .cpp of the static engine_core could be dropped by
// the linker). Its scene file key is "metrov::Name".
E_REFLECT(metrov::Name)
    E_FIELD(value, std::string)
E_END
