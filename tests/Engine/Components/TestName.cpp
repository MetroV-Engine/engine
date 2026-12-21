#include <boost/ut.hpp>

#include <algorithm>
#include <stdexcept>
#include <string>
#include <vector>

#include "ECS/Reflection/Reflection.hpp"
#include "Engine/Components/Name.hpp"

using namespace boost::ut;
using namespace metrov;

void run_name_tests() {
    // ---- spawnEntity(registry, name)

    "spawnEntity with a name adds a Name"_test = [] {
        ECS::Registry world;
        const ECS::Entity player = spawnEntity(world, "Player");
        expect(world.isAlive(player));
        expect(world.getComponent<Name>(player).value == "Player");
    };

    "spawnEntity with an empty name adds no Name"_test = [] {
        ECS::Registry world;
        const ECS::Entity entity = spawnEntity(world, "");
        expect(world.isAlive(entity));
        expect(!world.hasComponents<Name>(entity));
    };

    "spawnEntity gives two entities the same name"_test = [] {
        ECS::Registry world;
        const ECS::Entity a = spawnEntity(world, "Tile");
        const ECS::Entity b = spawnEntity(world, "Tile");
        expect(a != b);
        expect(world.getComponent<Name>(b).value == "Tile");
    };

    "spawnEntity under runDeferred names the entity at the flush"_test = [] {
        ECS::Registry world;
        ECS::Entity spawned{};
        ECS::Entity killedInBatch{};
        bool namedDuring = true;

        world.runDeferred([&] {
            spawned = spawnEntity(world, "Late");
            killedInBatch = spawnEntity(world, "Gone");
            world.killEntity(killedInBatch);
            namedDuring = world.hasComponents<Name>(spawned);
        });

        expect(!namedDuring);
        expect(world.getComponent<Name>(spawned).value == "Late");
        expect(!world.isAlive(killedInBatch));
        expect(world.getComponents<Name>().size() == 1_ul);
    };

    // ---- Name as a component

    "a Name can be added, replaced and removed like any component"_test = [] {
        ECS::Registry world;
        const ECS::Entity entity = world.spawnEntity();
        world.addComponent(entity, Name{"First"});
        world.addComponent(entity, Name{"Second"});
        expect(world.getComponent<Name>(entity).value == "Second");

        world.removeComponent<Name>(entity);
        expect(!world.hasComponents<Name>(entity));
    };

    "naming a dead entity throws"_test = [] {
        ECS::Registry world;
        const ECS::Entity entity = world.spawnEntity();
        world.killEntity(entity);
        expect(throws<std::invalid_argument>([&] { world.addComponent(entity, Name{"Dead"}); }));
    };

    "killing a named entity removes its Name"_test = [] {
        ECS::Registry world;
        const ECS::Entity entity = spawnEntity(world, "Player");
        world.killEntity(entity);
        expect(world.getComponents<Name>().size() == 0_ul);
    };

    "a recycled entity does not inherit the Name"_test = [] {
        ECS::Registry world;
        const ECS::Entity first = spawnEntity(world, "Old");
        world.killEntity(first);
        const ECS::Entity second = world.spawnEntity();
        expect(second.index() == first.index());
        expect(!world.hasComponents<Name>(second));
    };

    "metrov::Name is a reflected component listed with the entity's components"_test = [] {
        const ECS::reflect::TypeInfo* name = ECS::reflect::RegistryInspector::findType("metrov::Name");
        expect((name != nullptr) >> fatal);
        const std::vector<const ECS::reflect::TypeInfo*> types = ECS::reflect::RegistryInspector::types();
        expect(std::ranges::find(types, name) != types.end());
        expect(ECS::reflect::RegistryInspector::findType("ECS::Name") == nullptr);

        ECS::Registry world;
        const ECS::Entity player = spawnEntity(world, "Player");
        const std::vector<ECS::reflect::Ref> components = world.inspect().list(player);
        expect((components.size() == 1_ul) >> fatal);
        expect(&components[0].type() == name);
        expect(components[0].path("value").as<std::string>() == "Player");
    };

    // ---- displayName

    "displayName returns the entity's Name"_test = [] {
        ECS::Registry world;
        const ECS::Entity player = spawnEntity(world, "Player");
        expect(displayName(world, player) == "Player");
    };

    "displayName falls back on \"Entity <index>\" without a Name"_test = [] {
        ECS::Registry world;
        world.spawnEntity();
        const ECS::Entity tile = world.spawnEntity();
        expect(displayName(world, tile) == "Entity 1");
    };

    "displayName treats an empty Name as no name"_test = [] {
        ECS::Registry world;
        const ECS::Entity entity = world.spawnEntity();
        world.addComponent(entity, Name{""});
        expect(displayName(world, entity) == "Entity 0");
    };

    "displayName follows a Name that is replaced, removed and added again"_test = [] {
        ECS::Registry world;
        const ECS::Entity entity = spawnEntity(world, "First");

        world.getComponent<Name>(entity).value = "Renamed";
        expect(displayName(world, entity) == "Renamed");

        world.removeComponent<Name>(entity);
        expect(displayName(world, entity) == "Entity 0");

        world.addComponent(entity, Name{"Back"});
        expect(displayName(world, entity) == "Back");
    };

    "displayName throws for a dead, foreign or default handle"_test = [] {
        ECS::Registry world;
        ECS::Registry other;
        const ECS::Entity dead = spawnEntity(world, "Dead");
        world.killEntity(dead);
        const ECS::Entity foreign = spawnEntity(other, "Foreign");

        expect(throws<std::invalid_argument>([&] { (void)displayName(world, dead); }));
        expect(throws<std::invalid_argument>([&] { (void)displayName(world, foreign); }));
        expect(throws<std::invalid_argument>([&] { (void)displayName(world, ECS::Entity{}); }));
    };

    "displayName of an entity spawned under runDeferred throws until the flush"_test = [] {
        ECS::Registry world;
        bool threwDuring = false;
        ECS::Entity spawned{};

        world.runDeferred([&] {
            spawned = spawnEntity(world, "Late");
            try {
                (void)displayName(world, spawned);
            } catch (const std::invalid_argument&) {
                threwDuring = true;
            }
        });

        expect(threwDuring);   // not alive yet: only reserved
        expect(displayName(world, spawned) == "Late");
    };
}
