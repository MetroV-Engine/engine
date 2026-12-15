#pragma once

/**
 * @file
 * @brief Finds the colliders that overlap: the detection half of collisions.
 */

#include <algorithm>
#include <cstddef>
#include <optional>
#include <string>
#include <vector>

#include "Engine/Resource/Physics/Contacts.hpp"
#include "ECS/ECS.hpp"
#include "Engine/Common/Physic/Collision/Overlap.hpp"
#include "Engine/Component/Physics/Collider.hpp"
#include "Engine/Component/Physics/RigidBody.hpp"
#include "Engine/Component/Physics/TileMap.hpp"
#include "Engine/Component/Transform.hpp"

namespace Engine::System {
    /**
     * @brief Lists every pair of overlapping colliders in the Contacts
     *        resource, with its normal and depth.
     *
     * Detection only: nothing moves here. A response system reads Contacts
     * to separate the bodies and make them bounce, and gameplay code can
     * read it too. Register it after IntegrationSystem and
     * ContinuousCollisionSystem, so it sees where the bodies ended up.
     *
     * Every entity with a Transform and a Collider takes part. Two static
     * colliders (no RigidBody) never move, so their pair is skipped: a level
     * made of many touching tiles costs nothing. Neither are two colliders
     * whose layers refuse each other (Component::canCollide): they pass
     * through each other, and only cost the test of two bit masks.
     *
     * Broad phase, "sort and sweep": the bounding boxes are sorted by their
     * left edge, then each box is only tested against the boxes that start
     * before its right edge ends. For n colliders spread along X, that is
     * O(n log n) instead of the n² / 2 tests of every pair. Only the pairs
     * whose boxes overlap go to the exact test, Component::collide().
     *
     * Tile maps (Component::TileMap) stay out of the sort: each dynamic
     * body is tested only against the cells under its bounding box, so a
     * level's tiles cost nothing where no body stands. Their pairs come after
     * the colliders' ones, the TileMap first, with the tiles: a body's
     * contacts through one straight run of faces (a floor, a wall, a ramp)
     * merge into one, so that it is pushed as by one flat surface.
     *
     * Edges count: colliders that only touch are listed, with depth 0.
     */
    class CollisionSystem : public ECS::ISystem {
        public:
            /** @brief Sets an empty Contacts resource when none was set. */
            void init(ECS::Registry& world) override {
                if (!world.hasResource<Resource::Contacts>()) {
                    world.setResource<Resource::Contacts>();
                }
            }

            void update(ECS::Registry& world, double) override {
                std::vector<Resource::CollisionPair>& pairs = world.getResource<Resource::Contacts>().pairs;
                pairs.clear();
                gather(world);
                sweep(pairs);
                collideTiles(world, pairs);
            }

            const std::string name() const override { return "CollisionSystem"; }

        private:
            /** @brief A collider as the broad phase sees it. */
            struct Entry {
                ECS::Entity entity;
                const Component::Transform* transform = nullptr;
                const Component::Collider* collider = nullptr;
                Collision::Rectangle bounds;
                bool isStatic = false;
                bool isDynamic = false;  // mass > 0: what tiles collide with
            };

            void gather(ECS::Registry& world) {
                // Kept between steps: no allocation once it has grown. The
                // pointers stay valid during the step: update() runs under
                // the SystemManager's deferred scope, so nothing is added or
                // removed meanwhile.
                _entries.clear();
                for (auto [entity, transform, collider] : world.view<Component::Transform, Component::Collider>()) {
                    const bool hasBody = world.hasComponents<Component::RigidBody>(entity);
                    _entries.push_back({entity, &transform, &collider, collider.boundingBox(transform), !hasBody,
                                        hasBody && world.getComponent<Component::RigidBody>(entity).mass > Math::Epsilon<float>});
                }
                // Ties broken by entity, so the order of the pairs does not
                // depend on the sort implementation.
                std::sort(_entries.begin(), _entries.end(), [](const Entry& a, const Entry& b) {
                    if (a.bounds.min.x != b.bounds.min.x) {
                        return a.bounds.min.x < b.bounds.min.x;
                    }
                    return a.entity < b.entity;
                });
            }

            void sweep(std::vector<Resource::CollisionPair>& pairs) const {
                for (std::size_t i = 0; i < _entries.size(); ++i) {
                    const Entry& a = _entries[i];
                    // Sorted by min.x: once a box starts after a ends, so do all the next ones.
                    for (std::size_t j = i + 1; j < _entries.size() && _entries[j].bounds.min.x <= a.bounds.max.x; ++j) {
                        const Entry& b = _entries[j];
                        if ((a.isStatic && b.isStatic) || !Component::canCollide(*a.collider, *b.collider)
                            || !Collision::overlaps(a.bounds, b.bounds)) {
                            continue;
                        }
                        if (const std::optional<Collision::Contact> contact =
                                Component::collide(*a.collider, *a.transform, *b.collider, *b.transform)) {
                            pairs.push_back({a.entity, b.entity, *contact});
                        }
                    }
                }
            }

            /** @brief A tile contact of one body, before merging. */
            struct Found {
                int x = 0;
                int y = 0;
                Collision::Contact contact;
                std::optional<Component::TileMap::Face> face;  // the tile's edge the contact goes through, if along one
            };

            /**
             * @brief Each dynamic body against the tiles under its bounding box,
             *        map by map. A body's contacts through faces that make one
             *        straight surface (a floor, a wall, a ramp of slopes)
             *        become one pair: Component::TileMap::collide(Run).
             */
            void collideTiles(ECS::Registry& world, std::vector<Resource::CollisionPair>& pairs) {
                for (auto [mapEntity, map] : world.view<Component::TileMap>()) {
                    if (map.cells.empty()) {
                        continue;
                    }
                    const Component::Collider material = map.tileCollider();
                    for (const Entry& body : _entries) {
                        if (!body.isDynamic || !Component::canCollide(material, *body.collider)) {
                            continue;
                        }
                        _found.clear();
                        const Component::TileMap::CellRange cells = map.cellsUnder(body.bounds);
                        for (int y = cells.y0; y <= cells.y1; ++y) {
                            for (int x = cells.x0; x <= cells.x1; ++x) {
                                if (map.at(x, y) == Component::TileMap::Tile::Empty) {
                                    continue;
                                }
                                if (const std::optional<Collision::Contact> contact =
                                        map.collide(x, y, map.tileCollider(x, y), *body.collider, *body.transform)) {
                                    _found.push_back({x, y, *contact, map.faceAlong(x, y, contact->normal)});
                                }
                            }
                        }
                        merge(mapEntity, body.entity, pairs);
                    }
                }
            }

            /**
             * @brief Turns one body's _found into pairs: faces of the same
             *        normal on the same line, each starting where the last
             *        ended, merge into one (TileMap::Face). The pairs come
             *        leftmost tile first, then lowest, as the sort and sweep
             *        would list tiles that were entities: the response
             *        resolves them one after the other, so the order changes
             *        the result (a body running into the foot of a ramp: the
             *        floor first, then the slope, as with colliders).
             */
            void merge(ECS::Entity map, ECS::Entity body, std::vector<Resource::CollisionPair>& pairs) {
                const std::size_t begin = pairs.size();
                // Along a face first, by normal, line and place on it; then the others, by cell.
                // Every key is distinct (one contact per tile, the cell last): the order does not depend on the sort.
                std::sort(_found.begin(), _found.end(), [](const Found& a, const Found& b) {
                    if (a.face.has_value() != b.face.has_value()) return a.face.has_value();
                    if (!a.face) return a.y != b.y ? a.y < b.y : a.x < b.x;
                    if (a.face->normal.x != b.face->normal.x) return a.face->normal.x < b.face->normal.x;
                    if (a.face->normal.y != b.face->normal.y) return a.face->normal.y < b.face->normal.y;
                    if (a.face->line != b.face->line) return a.face->line < b.face->line;
                    if (a.face->from != b.face->from) return a.face->from < b.face->from;
                    if (a.face->to != b.face->to) return a.face->to < b.face->to;  // a corner (no length) before the face it starts
                    return a.y != b.y ? a.y < b.y : a.x < b.x;
                });
                for (std::size_t first = 0; first < _found.size();) {
                    std::size_t last = first;
                    if (_found[first].face) {
                        const Component::TileMap::Face& face = *_found[first].face;
                        while (last + 1 < _found.size() && _found[last + 1].face && _found[last + 1].face->normal == face.normal
                               && _found[last + 1].face->line == face.line && _found[last + 1].face->from == _found[last].face->to) {
                            ++last;
                        }
                    }
                    Collision::Contact contact = _found[first].contact;
                    if (last > first) {
                        // One surface: its exact normal, the deepest of the tiles, the middle of their points.
                        contact.normal = _found[first].face->normal;
                        Math::Vector2f point;
                        for (std::size_t i = first; i <= last; ++i) {
                            contact.depth = std::max(contact.depth, _found[i].contact.depth);
                            point += _found[i].contact.point;
                        }
                        contact.point = point / static_cast<float>(last - first + 1);
                    }
                    // The two ends, the leftmost first (the lower one in a column).
                    const Found& a = _found[first];
                    const Found& b = _found[last];
                    const bool ordered = a.x != b.x ? a.x < b.x : a.y <= b.y;
                    pairs.push_back({map, body, contact,
                                     ordered ? Resource::CollisionPair::Tiles{a.x, a.y, b.x, b.y}
                                             : Resource::CollisionPair::Tiles{b.x, b.y, a.x, a.y}});
                    first = last + 1;
                }
                // Each tile is in one pair, so no two pairs start on the same tile: the order is total.
                std::sort(pairs.begin() + static_cast<std::ptrdiff_t>(begin), pairs.end(),
                          [](const Resource::CollisionPair& a, const Resource::CollisionPair& b) {
                              return a.tiles->x0 != b.tiles->x0 ? a.tiles->x0 < b.tiles->x0 : a.tiles->y0 < b.tiles->y0;
                          });
            }

            std::vector<Entry> _entries;
            std::vector<Found> _found;
    };
}
