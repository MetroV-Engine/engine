#pragma once

/**
 * @file
 * @brief The contacts found by CollisionSystem in the last step.
 */

#include <optional>
#include <vector>

#include "ECS/ECS.hpp"
#include "Engine/Common/Physic/Collision/Contact.hpp"

namespace Engine::Resource {
    /** @brief Two colliders that overlap, and how they touch. */
    struct CollisionPair {
        /**
         * @brief Tiles of a Component::TileMap: one tile, (x0, y0) = (x1, y1),
         *        or the two ends of a straight run of them, the leftmost first
         *        (the lower one in a column).
         */
        struct Tiles {
            int x0 = 0;
            int y0 = 0;
            int x1 = 0;
            int y1 = 0;

            [[nodiscard]] constexpr bool single() const noexcept { return x0 == x1 && y0 == y1; }
            [[nodiscard]] constexpr bool operator==(const Tiles& other) const noexcept = default;
        };

        /** @brief The first entity: contact.normal points away from it. */
        ECS::Entity first;

        /** @brief The second entity: moving it by contact.normal * contact.depth separates the two. */
        ECS::Entity second;

        /** @brief Normal from first towards second, depth and point, as Collision::collide() gives them. */
        Collision::Contact contact;

        /**
         * @brief Set when first is a TileMap: the tiles of it that second
         *        touches (first then has no Transform and no Collider). One
         *        tile, or a straight run of tiles (a floor, a wall, a ramp of
         *        slopes) second touches through faces on one line, merged into
         *        one contact along their normal. Empty for two colliders.
         */
        std::optional<Tiles> tiles;
    };

    /**
     * @brief Resource: every pair of overlapping colliders, rebuilt by
     *        CollisionSystem at each step.
     *
     * What the collision response reads, and what gameplay code can read
     * too (a hitbox touching an enemy, a player entering a zone). Each pair
     * of colliders is listed once, with the entity of smaller bounding box
     * min.x first; pairs of two static colliders are never listed. Then each
     * dynamic body's tiles, the TileMap first: one pair per straight run of
     * faces it touches (TileMap::Face), one per other tile, leftmost tile
     * first (then lowest), as tiles listed by the sort and sweep would be.
     */
    struct Contacts {
        std::vector<CollisionPair> pairs;
    };
}
