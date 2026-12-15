#pragma once

/**
 * @file
 * @brief Continuous collision against the scenery: a fast body stops where
 *        its motion first meets a wall, instead of crossing it in one step.
 */

#include <algorithm>
#include <cstddef>
#include <limits>
#include <optional>
#include <string>
#include <type_traits>
#include <utility>
#include <variant>
#include <vector>

#include "ECS/ECS.hpp"
#include "Engine/Common/Math/Scalar.hpp"
#include "Engine/Common/Physic/Collision/Collision.hpp"
#include "Engine/Component/Physics/Collider.hpp"
#include "Engine/Component/Physics/RigidBody.hpp"
#include "Engine/Component/Physics/TileMap.hpp"
#include "Engine/Component/Transform.hpp"
#include "Engine/Resource/Physics/CollisionSettings.hpp"

namespace Engine::System {
    /**
     * @brief Stops each fast dynamic body where its motion of the step first
     *        meets the scenery: static colliders (no RigidBody), the tiles of
     *        every TileMap, and kinematic bodies (mass 0: moving platforms).
     *
     * Collisions are only tested where a step ends. A body that moves more
     * than about its size in one step can cross a thin platform without ever
     * being seen in it, or sink past its middle and be pushed out on the far
     * side (tunneling, criterion C3 of the hard point).
     *
     * A body is fast when it moves at least
     * CollisionSettings::continuousFraction of its Collider::innerRadius() in
     * the step, on its own or relative to a moving platform its bounding box
     * meets during the step. Its motion is then swept (Collision::sweep)
     * against every target its bounding box meets during the step:
     * - touching none of them at the start: its whole shape is swept, and it
     *   stops where it first touches one;
     * - touching one: only its core is swept, against all of them: the
     *   circle of CoreFraction of its inner radius around its middle
     *   (Collider::coreCenter()), as Box2D falls back to. A body sliding
     *   along the scenery may then sink into what it meets a little, which
     *   the response undoes, but its middle never goes through. It is not
     *   stopped by its own floor, nor by the corner where two colliders set
     *   side by side meet (a face the next one hides: sweeping its whole
     *   shape, a crate sliding at 20 m/s over boxes side by side stopped at
     *   every joint).
     *
     * Touching a target is overlapping it, being within Slop of it along the
     * normal, or being in contact so exactly that the sweep of the whole
     * shape misses it while the core's hits it: the core is inside the shape,
     * so apart from the target the shape would have touched it first (in
     * exact contact, float rounding can leave no hit and no overlap).
     * Whatever is decided, the core never goes through a target: either it
     * is swept against it; or the whole shape is, and touches it no later; or
     * the whole shape misses it, and then so does the core.
     *
     * The first hit wins: the body is put there, Slop into the surface, so
     * that CollisionSystem sees the contact whatever the float rounding.
     * CollisionResponseSystem then makes it bounce, and pushes it back out to
     * the exact contact. Against a moving platform, the sweep follows the
     * motion relative to the platform, and the body moves on with it for the
     * rest of the step. The velocity is left to the response. The rest of the
     * motion is lost: at most one step of travel, once per impact.
     *
     * Tiles: a hit through an edge that a neighbor covers (a joint) does not
     * count, as in TileMap::collide(): a body moving along tiles does not
     * catch on their joints.
     *
     * Cost: nothing is gathered in a step without a fast body. Otherwise the
     * static colliders and platforms are listed once for the step, sorted by
     * left edge, so that a fast body only tests those near its sweep; and it
     * sweeps the tiles under its swept bounding box, except the buried ones
     * (no exposed edge: nothing can hit them). About 0.1 ms a step in the
     * reference room of the benchmark (6 000 tiles, 500 bodies, 100 of them
     * fast); a level of 6 000 static entities instead of a TileMap adds
     * about 0.6 ms a step just to list them.
     *
     * Limits. Translation only: the shape is swept with its rotation at the
     * end of the step, and a platform's turn is ignored; a long thin body
     * spinning fast can still pass an end through a thin wall. Fast bodies
     * are not swept against other dynamic bodies.
     *
     * Order: right after IntegrationSystem, which moved every body by its
     * velocity times dt (so a body comes from position - velocity * dt),
     * and before CollisionSystem. Each fast body only reads the scenery and
     * moves itself: the result does not depend on the order of the bodies.
     */
    class ContinuousCollisionSystem : public ECS::ISystem {
        public:
            /** @brief Radius of a body's core, as a share of its inner radius: 0.25, as Box2D. */
            static constexpr float CoreFraction = 0.25f;

            /**
             * @brief 1 mm. Within it at the start of the step, a body touches
             *        a target (its core is swept); a body stopped by a target
             *        is put this far into it.
             */
            static constexpr float Slop = 1e-3f;

            /** @brief Sets default CollisionSettings when none were set. */
            void init(ECS::Registry& world) override {
                if (!world.hasResource<Resource::CollisionSettings>()) {
                    world.setResource<Resource::CollisionSettings>();
                }
            }

            void update(ECS::Registry& world, double dt) override {
                const float step = static_cast<float>(dt);
                const float fraction = world.getResource<Resource::CollisionSettings>().continuousFraction;
                _bodies.clear();
                _platforms.clear();
                for (auto [entity, transform, body, collider] :
                     world.view<Component::Transform, Component::RigidBody, Component::Collider>()) {
                    const Math::Vector2f motion = body.velocity * step;
                    if (body.mass > Math::Epsilon<float>) {
                        _bodies.push_back({entity, motion, fraction * collider.innerRadius()});
                    } else if (motion != Math::Vector2f{}) {
                        // A moving platform: nothing stops it, but it can run into a slow body.
                        const Component::Transform start{transform.position - motion, transform.rotation};
                        _platforms.push_back({motion, collider.boundingBox(start).merged(collider.boundingBox(transform))});
                    }
                }
                _fast.clear();
                for (const Body& body : _bodies) {
                    if (isFast(world, body)) {
                        _fast.push_back({body.entity, body.motion});
                    }
                }
                if (_fast.empty()) {
                    return;  // the usual case: nothing to gather
                }
                gather(world, step);
                for (const Fast& fast : _fast) {
                    stop(world.getComponent<Component::Transform>(fast.entity),
                         world.getComponent<Component::Collider>(fast.entity), fast.motion);
                }
            }

            const std::string name() const override { return "ContinuousCollisionSystem"; }

        private:
            /** @brief A dynamic body, its motion during the step, and how far it may move unswept. */
            struct Body {
                ECS::Entity entity;
                Math::Vector2f motion;
                float threshold = 0.f;  // continuousFraction * its inner radius
            };

            /** @brief A moving platform: its motion during the step, and its bounding box over it. */
            struct Platform {
                Math::Vector2f motion;
                Collision::Rectangle bounds;
            };

            /** @brief A fast body, and its motion during the step. */
            struct Fast {
                ECS::Entity entity;
                Math::Vector2f motion;
            };

            /**
             * @brief Whether a body moves its threshold or more in the step,
             *        on its own or relative to a moving platform it may meet
             *        (a fast elevator rising into a crate at rest).
             */
            bool isFast(const ECS::Registry& world, const Body& body) const {
                // Written so that NaN (infinity * an inner radius of 0) means slow.
                const auto beyond = [&body](const Math::Vector2f& motion) {
                    const float travelled = motion.length();
                    return travelled > 0.f && travelled >= body.threshold;
                };
                if (beyond(body.motion)) {
                    return true;
                }
                if (_platforms.empty()) {
                    return false;
                }
                const Component::Transform& transform = world.getComponent<Component::Transform>(body.entity);
                const Component::Collider& collider = world.getComponent<Component::Collider>(body.entity);
                const Component::Transform start{transform.position - body.motion, transform.rotation};
                const Collision::Rectangle swept = collider.boundingBox(start).merged(collider.boundingBox(transform));
                for (const Platform& platform : _platforms) {
                    if (Collision::overlaps(swept, platform.bounds) && beyond(body.motion - platform.motion)) {
                        return true;
                    }
                }
                return false;
            }

            /** @brief A collider that can stop fast bodies: static, or kinematic. */
            struct Target {
                const Component::Collider* collider = nullptr;
                Component::Transform start;   // where it was when the step began
                Math::Vector2f motion;        // its motion during the step: none for static scenery
                Collision::Rectangle bounds;  // its bounding box over the whole step
                std::size_t order = 0;        // in the ECS's order: breaks ties between hits
            };

            /** @brief The first thing a fast body meets. */
            struct First {
                float fraction = 2.f;     // of the body's motion; above 1: nothing met
                Math::Vector2f normal;    // of the surface met, towards the body
                Math::Vector2f carried;   // the motion of what it met, during the step
                std::size_t order = std::numeric_limits<std::size_t>::max();  // of what it met: the lower wins a tie
            };

            /** @brief The bounding box of a shape placed in the world. */
            static Collision::Rectangle boundsOf(const Component::Collider::WorldShape& shape) noexcept {
                return std::visit(
                    [](const auto& placed) -> Collision::Rectangle {
                        if constexpr (std::is_same_v<std::decay_t<decltype(placed)>, Collision::Rectangle>) {
                            return placed;
                        } else {
                            return placed.boundingBox();
                        }
                    },
                    shape);
            }

            /**
             * @brief The targets, once per step with fast bodies. The pointers
             *        stay valid during the step: update() runs under the
             *        SystemManager's deferred scope, and moves no target.
             */
            void gather(ECS::Registry& world, float step) {
                _targets.clear();
                _maps.clear();
                for (auto [entity, transform, collider] : world.view<Component::Transform, Component::Collider>()) {
                    Math::Vector2f motion;
                    if (world.hasComponents<Component::RigidBody>(entity)) {
                        const Component::RigidBody& body = world.getComponent<Component::RigidBody>(entity);
                        if (body.mass > Math::Epsilon<float>) {
                            continue;  // dynamic: not scenery
                        }
                        motion = body.velocity * step;  // a platform, moved by IntegrationSystem too
                    }
                    const Component::Transform start{transform.position - motion, transform.rotation};
                    const Collision::Rectangle from = collider.boundingBox(start);
                    _targets.push_back({&collider, start, motion, from.merged(from.translated(motion)), _targets.size()});
                }
                // By left edge: a fast body only looks at those starting less than the widest one to its left.
                // Sorted as (edge, index) pairs: much less to move than the targets themselves.
                _byLeft.clear();
                _widest = 0.f;
                for (const Target& target : _targets) {
                    _byLeft.emplace_back(target.bounds.min.x, target.order);
                    _widest = std::max(_widest, target.bounds.max.x - target.bounds.min.x);
                }
                std::sort(_byLeft.begin(), _byLeft.end());
                for (auto [entity, map] : world.view<Component::TileMap>()) {
                    if (!map.cells.empty()) {
                        _maps.push_back(&map);
                    }
                }
            }

            /** @brief A target near a fast body's sweep, as the body sees it. */
            struct Candidate {
                std::size_t order = 0;                   // breaks ties between hits: the lower wins
                Component::Collider::WorldShape still;   // where it was when the step began
                Math::Vector2f motion;                   // the body's motion relative to it
                Math::Vector2f carried;                  // its own motion during the step
                const Component::TileMap* map = nullptr; // a tile: which, and where (else a collider)
                int x = 0;
                int y = 0;
                std::optional<Collision::Hit> hit;       // the whole shape's sweep
                std::optional<Collision::Hit> core;      // the core's sweep, once coreSwept
                bool coreSwept = false;

                /** @brief Whether a surface of this normal can be hit: not a joint between tiles. */
                [[nodiscard]] bool exposed(const Math::Vector2f& normal) const noexcept {
                    return map == nullptr || map->exposedTowards(x, y, normal);
                }
            };

            /** @brief Puts a fast body, now at `transform`, where its motion first met a target, if it met one. */
            void stop(Component::Transform& transform, const Component::Collider& collider, const Math::Vector2f& motion) {
                const Component::Transform start{transform.position - motion, transform.rotation};
                const Component::Collider::WorldShape shape = collider.worldShape(start);
                const Collision::Rectangle from = boundsOf(shape);
                const Collision::Rectangle swept = from.merged(from.translated(motion));

                _candidates.clear();
                const auto begin = std::lower_bound(_byLeft.begin(), _byLeft.end(), swept.min.x - _widest,
                                                    [](const std::pair<float, std::size_t>& entry, float x) { return entry.first < x; });
                for (auto entry = begin; entry != _byLeft.end() && entry->first <= swept.max.x; ++entry) {
                    const Target& target = _targets[entry->second];
                    if (Collision::overlaps(swept, target.bounds) && Component::canCollide(collider, *target.collider)) {
                        _candidates.push_back({target.order, target.collider->worldShape(target.start), motion - target.motion, target.motion});
                    }
                }
                std::size_t order = _targets.size();  // tiles after the colliders, in the order they are met
                for (const Component::TileMap* map : _maps) {
                    if (!Component::canCollide(collider, map->tileCollider())) {
                        continue;
                    }
                    const Component::TileMap::CellRange cells = map->cellsUnder(swept);
                    for (int y = cells.y0; y <= cells.y1; ++y) {
                        for (int x = cells.x0; x <= cells.x1; ++x) {
                            if (map->at(x, y) != Component::TileMap::Tile::Empty && !buried(*map, x, y)) {
                                _candidates.push_back({order++, map->tileCollider(x, y).worldShape(map->tileTransform(x, y)),
                                                       motion, Math::Vector2f{}, map, x, y});
                            }
                        }
                    }
                }
                if (_candidates.empty()) {
                    return;
                }

                const Collision::Circle core{collider.coreCenter(start), CoreFraction * collider.innerRadius()};
                const auto sweepCore = [&core](Candidate& candidate) -> const std::optional<Collision::Hit>& {
                    if (!candidate.coreSwept) {
                        candidate.core = std::visit([&](const auto& still) { return Collision::sweep(core, candidate.motion, still); },
                                                    candidate.still);
                        candidate.coreSwept = true;
                    }
                    return candidate.core;
                };

                // Touching anything at the start? As soon as it is, only cores count: no more whole shapes to sweep.
                bool touching = false;
                for (auto candidate = _candidates.begin(); candidate != _candidates.end() && !touching; ++candidate) {
                    candidate->hit = std::visit([&candidate](const auto& moving, const auto& still) {
                        return Collision::sweep(moving, candidate->motion, still);
                    }, shape, candidate->still);
                    if (candidate->hit) {
                        // Within Slop of the surface: the distance it moves towards it, along its normal, before touching.
                        touching = candidate->hit->fraction * -candidate->motion.dot(candidate->hit->normal) <= Slop;
                    } else {
                        // Overlapping it; or in contact so exactly that the sweep of its whole shape misses it
                        // while its core's hits it (the core is inside the shape: apart, the shape would touch first).
                        touching = sweepCore(*candidate).has_value() || std::visit([](const auto& moving, const auto& still) {
                            return Collision::collide(moving, still).has_value();
                        }, shape, candidate->still);
                    }
                }

                First first;
                for (Candidate& candidate : _candidates) {
                    std::optional<Collision::Hit> hit;
                    if (touching || (candidate.hit && !candidate.exposed(candidate.hit->normal))) {
                        hit = sweepCore(candidate);  // touching anything, or a joint between tiles: what counts is its core
                        if (hit && !candidate.exposed(hit->normal)) {
                            hit.reset();
                        }
                    } else {
                        hit = candidate.hit;  // apart from everything: its whole shape (when it misses, so does its core)
                    }
                    if (hit && (hit->fraction < first.fraction || (hit->fraction == first.fraction && candidate.order < first.order))) {
                        first = {hit->fraction, hit->normal, candidate.carried, candidate.order};
                    }
                }

                if (first.fraction <= 1.f) {
                    // Where it touches, carried on by a platform for the rest of the step, Slop in.
                    transform.position = start.position + motion * first.fraction + first.carried * (1.f - first.fraction)
                        - first.normal * Slop;
                }
            }

            /**
             * @brief Whether no edge of tile (x, y) is a surface: buried in a
             *        mass of tiles, it can never be hit (no normal is
             *        TileMap::exposedTowards() it), so it is not swept. A body
             *        sunk into the mass sweeps none of the tiles around it.
             */
            static bool buried(const Component::TileMap& map, int x, int y) {
                const std::size_t edges = Component::TileMap::outline(map.at(x, y)).count;
                for (std::size_t edge = 0; edge < edges; ++edge) {
                    if (map.exposedEdge(x, y, edge)) {
                        return false;
                    }
                }
                return true;
            }

            std::vector<Body> _bodies;
            std::vector<Platform> _platforms;
            std::vector<Fast> _fast;
            std::vector<Target> _targets;
            std::vector<std::pair<float, std::size_t>> _byLeft;  // (left edge, index in _targets), sorted
            float _widest = 0.f;  // the widest bounding box of _targets, in m
            std::vector<const Component::TileMap*> _maps;
            std::vector<Candidate> _candidates;
    };
}
