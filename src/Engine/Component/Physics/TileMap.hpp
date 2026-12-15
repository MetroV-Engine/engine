#pragma once

/**
 * @file
 * @brief A grid of tiles: the floors, walls and slopes of a level, collided
 *        with in their grid.
 */

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <numeric>
#include <optional>
#include <string>
#include <type_traits>
#include <variant>
#include <vector>

#include "Collider.hpp"
#include "Engine/Common/Math/Vector.hpp"
#include "Engine/Common/Physic/Collision/Collision.hpp"
#include "Engine/Common/Shapes/Polygon.hpp"
#include "Engine/Component/Reflection.hpp"
#include "Engine/Component/Transform.hpp"

namespace Engine::Component {
    /**
     * @brief The tiles of a level (squares and slopes), collided with
     *        directly in their grid: a body only meets the few cells under its
     *        bounding box, however large the level.
     *
     * Why not one entity per tile: the broad phase sorts every collider by
     * its left edge, and all the tiles of a column share it. Each tile is
     * then compared with its whole column and the next one, before the pair
     * of two static tiles is skipped: 6 000 tiles cost 2.3 ms per step with
     * no body at all (hard point, criterion C1). Here a tile costs nothing
     * until a body is over it.
     *
     * Cell (x, y) covers [origin + (x, y) * cellSize, origin + (x + 1, y + 1)
     * * cellSize]: row 0 is at the bottom, Y up. Its entity needs no
     * Transform and no Collider: the map has its own origin, and its tiles
     * share one material and one layer (tileCollider()).
     *
     * Each tile is a convex shape in its cell (outline()): a square, or a
     * slope of 45 degrees (one cell) or 26.6 degrees (a rise of 1 in 2, over
     * two cells), rising to the right or to the left, solid under its
     * diagonal.
     *
     * Neighboring tiles join without seams: a tile never pushes a body out
     * through an edge that a neighbor covers (exposedEdge(), collide()), and
     * a body's contacts through one straight run of faces (a floor, a wall,
     * a ramp of slopes) merge into one, pushed as by one flat surface
     * (Face, collide(Face, Face, ...)). A box or a ball moving along tiles
     * does not catch or bump on the joints.
     *
     * Static: the map never moves, and nothing pushes it. Only dynamic bodies
     * (RigidBody mass > 0) collide with it.
     */
    struct TileMap {
        /** @brief What fills a cell. Slopes are named after the way they rise, from left to right. */
        enum class Tile : std::uint8_t {
            Empty,
            Solid,
            SlopeUp,         // 45 degrees, rising to the right: solid under the diagonal
            SlopeDown,       // 45 degrees, rising to the left
            GentleUpLow,     // 26.6 degrees rising to the right, first cell: from the bottom to half height
            GentleUpHigh,    // second cell: from half height to the top
            GentleDownHigh,  // 26.6 degrees rising to the left, first cell: from the top to half height
            GentleDownLow,   // second cell: from half height to the bottom
        };

        /** @brief A block of cells, both ends included; empty when x1 < x0 or y1 < y0. */
        struct CellRange {
            int x0 = 0;
            int y0 = 0;
            int x1 = -1;
            int y1 = -1;

            [[nodiscard]] constexpr bool empty() const noexcept { return x1 < x0 || y1 < y0; }
        };

        /**
         * @brief One edge of a tile's outline, in the world: from start to
         *        end, the tile on its left, normal pointing out of the tile.
         *
         * Also exact, in half cells: the line the edge lies on, and where it
         * starts and ends along that line's direction. Two faces of the same
         * normal on the same line, one ending where the other starts, are one
         * straight surface (CollisionSystem merges their contacts).
         */
        struct Face {
            Math::Vector2f start;
            Math::Vector2f end;
            Math::Vector2f normal;
            long long line = 0;
            long long from = 0;
            long long to = 0;
        };

        /** @brief World position of the bottom-left corner of cell (0, 0), in m. */
        Math::Vector2f origin;

        /** @brief Side of a cell, in m, > 0. */
        float cellSize = 1.f;

        /** @brief Number of columns and of rows. */
        int width = 0;
        int height = 0;

        /** @brief The cells, row by row from the bottom: cells[y * width + x]. resize() keeps it width * height long. */
        std::vector<Tile> cells;

        /** @brief Restitution of every tile, as Collider::restitution. */
        float restitution = 0.3f;

        /** @brief Static friction coefficient of every tile, as Collider::staticFriction. */
        float staticFriction = 0.5f;

        /** @brief Kinetic friction coefficient of every tile, as Collider::kineticFriction. */
        float kineticFriction = 0.3f;

        /** @brief Collision layers of every tile, as Collider::layer. */
        std::uint32_t layer = 1u;

        /** @brief Layers the tiles collide with, as Collider::mask. */
        std::uint32_t mask = ~0u;

        /**
         * @brief Below this, a component of a unit normal is float noise: the
         *        normal is along an edge's (exposedTowards(), faceAlong()).
         */
        static constexpr float AxisTolerance = 1e-4f;

        // ------------------------------------------------------------ the grid

        /** @brief Resizes the map, every cell emptied. */
        void resize(int columns, int rows) {
            width = std::max(0, columns);
            height = std::max(0, rows);
            cells.assign(static_cast<std::size_t>(width) * static_cast<std::size_t>(height), Tile::Empty);
        }

        [[nodiscard]] constexpr bool inside(int x, int y) const noexcept { return x >= 0 && y >= 0 && x < width && y < height; }

        /** @brief The tile at (x, y); Empty outside the map. */
        [[nodiscard]] Tile at(int x, int y) const noexcept {
            if (!inside(x, y)) {
                return Tile::Empty;
            }
            const std::size_t index = static_cast<std::size_t>(y) * static_cast<std::size_t>(width) + static_cast<std::size_t>(x);
            return index < cells.size() ? cells[index] : Tile::Empty;
        }

        /** @brief Whether (x, y) is a full square. */
        [[nodiscard]] bool solid(int x, int y) const noexcept { return at(x, y) == Tile::Solid; }

        /** @brief Sets the tile at (x, y); nothing outside the map. */
        void set(int x, int y, Tile tile) {
            const std::size_t index = static_cast<std::size_t>(y) * static_cast<std::size_t>(width) + static_cast<std::size_t>(x);
            if (inside(x, y) && index < cells.size()) {
                cells[index] = tile;
            }
        }

        /** @brief Fills the block of cells from (x0, y0) to (x1, y1), both included, clipped to the map. */
        void fill(int x0, int y0, int x1, int y1, Tile tile) {
            for (int y = std::max(0, y0); y <= std::min(height - 1, y1); ++y) {
                for (int x = std::max(0, x0); x <= std::min(width - 1, x1); ++x) {
                    set(x, y, tile);
                }
            }
        }

        /**
         * @brief The tile a character stands for in fromRows(): '#' Solid,
         *        '/' SlopeUp, '\\' SlopeDown, 'a' 'b' GentleUpLow then
         *        GentleUpHigh (rising to the right), 'd' 'c' GentleDownHigh
         *        then GentleDownLow (rising to the left, as drawn); anything
         *        else Empty.
         */
        [[nodiscard]] static constexpr Tile legend(char symbol) noexcept {
            switch (symbol) {
                case '#': return Tile::Solid;
                case '/': return Tile::SlopeUp;
                case '\\': return Tile::SlopeDown;
                case 'a': return Tile::GentleUpLow;
                case 'b': return Tile::GentleUpHigh;
                case 'd': return Tile::GentleDownHigh;
                case 'c': return Tile::GentleDownLow;
                default: return Tile::Empty;
            }
        }

        /**
         * @brief A map drawn as text, top row first, one character per cell
         *        (legend()). Rows may differ in length: the map is as wide as
         *        the longest.
         */
        [[nodiscard]] static TileMap fromRows(const std::vector<std::string>& rows, Math::Vector2f origin = {}, float cellSize = 1.f) {
            TileMap map;
            map.origin = origin;
            map.cellSize = cellSize;
            std::size_t longest = 0;
            for (const std::string& row : rows) {
                longest = std::max(longest, row.size());
            }
            map.resize(static_cast<int>(longest), static_cast<int>(rows.size()));
            for (std::size_t r = 0; r < rows.size(); ++r) {
                const int y = map.height - 1 - static_cast<int>(r);
                for (std::size_t x = 0; x < rows[r].size(); ++x) {
                    map.set(static_cast<int>(x), y, legend(rows[r][x]));
                }
            }
            return map;
        }

        /** @brief Center of cell (x, y) in the world, in m. */
        [[nodiscard]] constexpr Math::Vector2f center(int x, int y) const noexcept {
            return origin + Math::Vector2f{(static_cast<float>(x) + 0.5f) * cellSize, (static_cast<float>(y) + 0.5f) * cellSize};
        }

        /**
         * @brief The cells a box touches or overlaps, clipped to the map. A
         *        box that only touches a cell's side (a crate resting on the
         *        floor) includes that cell, as touching colliders give a
         *        contact of depth 0.
         */
        [[nodiscard]] CellRange cellsUnder(const Collision::Rectangle& box) const noexcept {
            if (width <= 0 || height <= 0 || cellSize <= 0.f) {
                return {};
            }
            // The cell whose far side is at or past the box's low edge; the one whose near side is at or before its high edge.
            const auto low = [this](float value, float start) {
                return static_cast<int>(std::ceil((value - start) / cellSize)) - 1;
            };
            const auto high = [this](float value, float start) {
                return static_cast<int>(std::floor((value - start) / cellSize));
            };
            return {std::max(0, low(box.min.x, origin.x)), std::max(0, low(box.min.y, origin.y)),
                    std::min(width - 1, high(box.max.x, origin.x)), std::min(height - 1, high(box.max.y, origin.y))};
        }

        // ------------------------------------------------------------ shapes

        /**
         * @brief The shape of a tile in its cell, the cell being [0, 1] x
         *        [0, 1]: counter-clockwise from the bottom-left corner. Every
         *        tile has the whole bottom edge. Empty: no vertex.
         */
        [[nodiscard]] static constexpr Shapes::Polygon outline(Tile tile) noexcept {
            switch (tile) {
                case Tile::Solid: return {{0.f, 0.f}, {1.f, 0.f}, {1.f, 1.f}, {0.f, 1.f}};
                case Tile::SlopeUp: return {{0.f, 0.f}, {1.f, 0.f}, {1.f, 1.f}};
                case Tile::SlopeDown: return {{0.f, 0.f}, {1.f, 0.f}, {0.f, 1.f}};
                case Tile::GentleUpLow: return {{0.f, 0.f}, {1.f, 0.f}, {1.f, 0.5f}};
                case Tile::GentleUpHigh: return {{0.f, 0.f}, {1.f, 0.f}, {1.f, 1.f}, {0.f, 0.5f}};
                case Tile::GentleDownHigh: return {{0.f, 0.f}, {1.f, 0.f}, {1.f, 0.5f}, {0.f, 1.f}};
                case Tile::GentleDownLow: return {{0.f, 0.f}, {1.f, 0.f}, {0.f, 0.5f}};
                default: return {};
            }
        }

        /** @brief A collider with the map's material and layers, for Component::canCollide(): its shape is one cell. */
        [[nodiscard]] Collider tileCollider() const noexcept {
            Collider collider;
            collider.shape = Collider::Box{{cellSize * 0.5f, cellSize * 0.5f}};
            collider.restitution = restitution;
            collider.staticFriction = staticFriction;
            collider.kineticFriction = kineticFriction;
            collider.layer = layer;
            collider.mask = mask;
            return collider;
        }

        /**
         * @brief Tile (x, y) as a Collider, placed by tileTransform(x, y): a
         *        Box for a square (the exact Rectangle tests), a Polygon for a
         *        slope.
         */
        [[nodiscard]] Collider tileCollider(int x, int y) const noexcept {
            Collider collider = tileCollider();
            const Tile tile = at(x, y);
            if (tile != Tile::Solid && tile != Tile::Empty) {
                const Shapes::Polygon unit = outline(tile);
                Shapes::Polygon points;
                points.count = unit.count;
                for (std::size_t i = 0; i < unit.count; ++i) {
                    points.vertices[i] = (unit.vertices[i] - Math::Vector2f{0.5f, 0.5f}) * cellSize;
                }
                collider.shape = Collider::Polygon{points};
            }
            return collider;
        }

        /** @brief Where tile (x, y) stands, for tileCollider(x, y): at the center of its cell. */
        [[nodiscard]] constexpr Transform tileTransform(int x, int y) const noexcept { return Transform{center(x, y), 0.f}; }

        // ------------------------------------------------------------ seams

        /**
         * @brief Whether edge `edge` of tile (x, y)'s outline is a surface: an
         *        edge inside the cell (a slope's diagonal) always is; an edge
         *        on the cell's side is unless the neighbor there covers it
         *        (its own edge on the facing side spans at least as much).
         */
        [[nodiscard]] bool exposedEdge(int x, int y, std::size_t edge) const noexcept {
            const Shapes::Polygon own = outline(at(x, y));
            if (edge >= own.count) {
                return false;
            }
            const Math::Vector2f a = own.vertex(edge);
            const Math::Vector2f b = own.vertex(edge + 1);
            int dx = 0;
            int dy = 0;
            if (a.x == b.x && (a.x == 0.f || a.x == 1.f)) {
                dx = a.x == 0.f ? -1 : 1;
            } else if (a.y == b.y && (a.y == 0.f || a.y == 1.f)) {
                dy = a.y == 0.f ? -1 : 1;
            } else {
                return true;  // inside the cell
            }
            const float low = dx != 0 ? std::min(a.y, b.y) : std::min(a.x, b.x);
            const float high = dx != 0 ? std::max(a.y, b.y) : std::max(a.x, b.x);
            const Shapes::Polygon neighbor = outline(at(x + dx, y + dy));
            for (std::size_t i = 0; i < neighbor.count; ++i) {
                const Math::Vector2f c = neighbor.vertex(i);
                const Math::Vector2f d = neighbor.vertex(i + 1);
                // The neighbor's edge on the side facing this one: x = 1 for a left neighbor, and so on.
                const bool facing = dx != 0 ? (c.x == d.x && c.x == (dx < 0 ? 1.f : 0.f))
                                            : (c.y == d.y && c.y == (dy < 0 ? 1.f : 0.f));
                if (!facing) {
                    continue;
                }
                const float from = dx != 0 ? std::min(c.y, d.y) : std::min(c.x, d.x);
                const float to = dx != 0 ? std::max(c.y, d.y) : std::max(c.x, d.x);
                if (from <= low && high <= to) {
                    return false;
                }
            }
            return true;
        }

        /**
         * @brief Whether a normal leaving tile (x, y) goes out through its
         *        surface: along an exposed edge's normal, or, between two
         *        edges' normals (out of a corner), when no tile touching that
         *        corner reaches past it that way.
         *
         * A normal that does not is an artifact of cutting a surface into
         * tiles: a box sliding onto the next tile of a floor overlaps that
         * tile's covered side by a sliver (normal -x: it would be pushed
         * back), and a ball on one tile overlaps the corner of the previous
         * one (normal tilted up to 26 degrees for a ball of 1.2 m: a bump at
         * every joint). One continuous floor would push both straight up.
         *
         * Out of a corner, the test is on the surface all the tiles make, not
         * on the tile's own edges: straight up out of the top corner of a
         * slope is a way out when the slope ends on a plateau (the plateau's
         * top goes on from the corner, it does not reach above it), though
         * the plateau covers the slope's side. Pushing along the slope there
         * instead would stop whatever runs over the top.
         */
        [[nodiscard]] bool exposedTowards(int x, int y, const Math::Vector2f& normal) const noexcept {
            const Shapes::Polygon own = outline(at(x, y));
            for (std::size_t i = 0; i < own.count; ++i) {
                if ((normal - own.normal(i)).lengthSquared() <= AxisTolerance * AxisTolerance) {
                    return exposedEdge(x, y, i);
                }
            }
            for (std::size_t i = 0; i < own.count; ++i) {
                const std::size_t previous = (i + own.count - 1) % own.count;
                if (own.normal(previous).cross(normal) >= 0.f && normal.cross(own.normal(i)) >= 0.f) {
                    return outOfCorner(x, y, own.vertices[i], normal);  // the corner the two edges share
                }
            }
            return false;
        }

        /**
         * @brief Contact between tile (x, y) (first, as tileCollider(x, y))
         *        and a collider (second): the normal goes from the tile
         *        towards the collider, as Component::collide() gives it. None
         *        for an empty cell or no overlap.
         *
         * When Component::collide() would push through an edge a neighbor
         * covers (exposedTowards()), the tile pushes as a continuous surface
         * would instead: straight out of the exposed edge that the collider is
         * the least deep past, among those that face it (its center beyond
         * the tile's that way) and that it overlaps along. Only the part of
         * the collider in front of the edge counts (a box across the top of a
         * ramp is not pushed back by the slope for its foot on the flat).
         * None when no edge qualifies: the tile is inside the solid mass, or
         * only touched at a joint, and its neighbors push. The point stays the
         * middle of the overlap.
         */
        [[nodiscard]] std::optional<Collision::Contact> collide(
            int x, int y, const Collider& tile, const Collider& other, const Transform& transform) const noexcept {
            if (at(x, y) == Tile::Empty) {
                return std::nullopt;
            }
            const std::optional<Collision::Contact> contact = Component::collide(tile, tileTransform(x, y), other, transform);
            if (!contact || exposedTowards(x, y, contact->normal)) {
                return contact;
            }
            const Shapes::Polygon unit = outline(at(x, y));
            const Collider::WorldShape shape = other.worldShape(transform);
            const Math::Vector2f bodyCenter = other.boundingBox(transform).center();
            const Math::Vector2f tileCenter = world(x, y, unit.centroid());
            std::optional<Collision::Contact> best;
            for (std::size_t i = 0; i < unit.count; ++i) {
                const Math::Vector2f normal = unit.normal(i);
                if (!exposedEdge(x, y, i) || (bodyCenter - tileCenter).dot(normal) <= 0.f) {
                    continue;
                }
                const Math::Vector2f start = world(x, y, unit.vertex(i));
                const std::optional<float> low = lowestWithin(shape, normal, start, world(x, y, unit.vertex(i + 1)));
                if (!low) {
                    continue;
                }
                const float depth = start.dot(normal) - *low;
                // On equal depths, the flattest: a floor rather than a wall.
                if (!best || depth < best->depth || (depth == best->depth && normal.y > best->normal.y)) {
                    best = Collision::Contact{normal, std::max(0.f, depth), contact->point};
                }
            }
            return best;
        }

        // ------------------------------------------------------------ faces

        /**
         * @brief The edge of tile (x, y) whose outward normal is `normal` (to
         *        AxisTolerance), in the world. Or, for a normal out of one of
         *        its corners, when that corner ends an edge of a neighbor with
         *        that normal: the corner, as a face of no length on that
         *        edge's line (the top left corner of a square under a ramp of
         *        slopes is on the ramp's surface, between two slopes, and
         *        pushes along it: it merges with them). None otherwise.
         */
        [[nodiscard]] std::optional<Face> faceAlong(int x, int y, const Math::Vector2f& normal) const noexcept {
            const Shapes::Polygon unit = outline(at(x, y));
            for (std::size_t i = 0; i < unit.count; ++i) {
                const Math::Vector2f exact = unit.normal(i);
                if ((normal - exact).lengthSquared() <= AxisTolerance * AxisTolerance) {
                    return face(x, y, unit.vertex(i), unit.vertex(i + 1), x, y, unit.vertex(i), unit.vertex(i + 1), exact);
                }
            }
            for (std::size_t i = 0; i < unit.count; ++i) {
                const std::size_t previous = (i + unit.count - 1) % unit.count;
                if (unit.normal(previous).cross(normal) < 0.f || normal.cross(unit.normal(i)) < 0.f) {
                    continue;
                }
                // Out of corner i: an edge of a neighbor along `normal` that starts or ends there.
                const Math::Vector2f corner = unit.vertices[i];
                for (int dy = -1; dy <= 1; ++dy) {
                    for (int dx = -1; dx <= 1; ++dx) {
                        const Shapes::Polygon cell = outline(at(x + dx, y + dy));
                        const Math::Vector2f offset{static_cast<float>(dx), static_cast<float>(dy)};
                        for (std::size_t k = 0; k < cell.count; ++k) {
                            const Math::Vector2f exact = cell.normal(k);
                            if ((dx == 0 && dy == 0) || (normal - exact).lengthSquared() > AxisTolerance * AxisTolerance
                                || (cell.vertex(k) + offset != corner && cell.vertex(k + 1) + offset != corner)) {
                                continue;
                            }
                            return face(x, y, corner, corner, x + dx, y + dy, cell.vertex(k), cell.vertex(k + 1), exact);
                        }
                    }
                }
                return std::nullopt;
            }
            return std::nullopt;
        }

        /** @brief The collider standing for a straight run of faces, its transform, and the run itself. */
        struct Run {
            Collider collider;
            Transform transform;
            Math::Vector2f start;
            Math::Vector2f end;
            Math::Vector2f normal;
        };

        /**
         * @brief The straight surface from face `first` to face `last` (same
         *        normal, same line; first before last along it), as a collider:
         *        the slab of one cell's thickness behind it. A Box when the
         *        surface is along an axis, a Polygon along a slope.
         */
        [[nodiscard]] Run run(const Face& first, const Face& last) const noexcept {
            Run result{tileCollider(), {}, first.start, last.end, first.normal};
            const Math::Vector2f behind = first.normal * cellSize;
            const Math::Vector2f middle = (first.start + last.end) * 0.5f - behind * 0.5f;
            result.transform = Transform{middle, 0.f};
            const Math::Vector2f along = last.end - first.start;
            if (first.normal.x == 0.f || first.normal.y == 0.f) {
                result.collider.shape = Collider::Box{{std::fabs(along.x) * 0.5f + std::fabs(behind.x) * 0.5f,
                                                       std::fabs(along.y) * 0.5f + std::fabs(behind.y) * 0.5f}};
            } else {
                // Counter-clockwise, as the tiles' outlines: the surface runs with the solid on its left.
                result.collider.shape = Collider::Polygon{Shapes::Polygon{
                    first.start - middle, last.end - middle, last.end - behind - middle, first.start - behind - middle}};
            }
            return result;
        }

        /**
         * @brief Contact between a straight run of faces (first) and a
         *        collider (second), as if it were one flat surface: the
         *        collider is pushed straight out of it, by how deep the part
         *        of it in front of the run is past it. None when they do not
         *        overlap.
         *
         * For a floor, a wall or a ramp of tiles that a body touches through
         * faces on one line: CollisionSystem merges their contacts into one
         * pair, and the response computes it again with this. One pair pushes
         * the body as one floor does: tile by tile, a crate landing flat on
         * three tiles would get three impulses in turn, each at one side of
         * it, and spin.
         */
        [[nodiscard]] std::optional<Collision::Contact> collide(const Run& surface, const Collider& other,
                                                                const Transform& transform) const noexcept {
            const std::optional<Collision::Contact> contact = Component::collide(surface.collider, surface.transform, other, transform);
            if (!contact) {
                return std::nullopt;
            }
            const std::optional<float> low = lowestWithin(other.worldShape(transform), surface.normal, surface.start, surface.end);
            if (!low) {
                return std::nullopt;
            }
            return Collision::Contact{surface.normal, std::max(0.f, surface.start.dot(surface.normal) - *low), contact->point};
        }

    private:
        /**
         * @brief The Face from a to b of cell (x, y) (unit coordinates), on
         *        the line of the edge from c to d of cell (cx, cy), of normal
         *        `normal`. In half cells every vertex is a whole number: the
         *        line and the ends compare exactly.
         */
        [[nodiscard]] Face face(int x, int y, const Math::Vector2f& a, const Math::Vector2f& b, int cx, int cy,
                                const Math::Vector2f& c, const Math::Vector2f& d, const Math::Vector2f& normal) const noexcept {
            const auto half = [](int cell, float unit) { return 2LL * cell + std::lround(2.f * unit); };
            const long long cxh = half(cx, c.x);
            const long long cyh = half(cy, c.y);
            long long dx = half(cx, d.x) - cxh;
            long long dy = half(cy, d.y) - cyh;
            const long long divisor = std::gcd(std::llabs(dx), std::llabs(dy));
            dx /= divisor;
            dy /= divisor;
            return Face{world(x, y, a), world(x, y, b), normal, dx * cyh - dy * cxh,
                        dx * half(x, a.x) + dy * half(y, a.y), dx * half(x, b.x) + dy * half(y, b.y)};
        }

        /**
         * @brief Whether no tile touching the corner `corner` of cell (x, y)
         *        (in the cell's unit coordinates) reaches past it along
         *        `normal`: the corner is then a corner of the surface the tiles
         *        make, and `normal` leaves the solid there. Only the 3 x 3
         *        cells around (x, y) can touch it. Exact on the grid: cell
         *        outlines have their vertices on half cells.
         */
        [[nodiscard]] bool outOfCorner(int x, int y, const Math::Vector2f& corner, const Math::Vector2f& normal) const noexcept {
            for (int dy = -1; dy <= 1; ++dy) {
                for (int dx = -1; dx <= 1; ++dx) {
                    const Tile tile = at(x + dx, y + dy);
                    if (tile == Tile::Empty) {
                        continue;
                    }
                    const Shapes::Polygon cell = outline(tile);
                    const Math::Vector2f offset{static_cast<float>(dx), static_cast<float>(dy)};
                    bool touches = true;
                    float reach = -1.f;
                    for (std::size_t k = 0; k < cell.count; ++k) {
                        const Math::Vector2f vertex = cell.vertices[k] + offset;
                        touches = touches && (corner - vertex).dot(cell.normal(k)) <= AxisTolerance;
                        reach = std::max(reach, (vertex - corner).dot(normal));
                    }
                    if (touches && reach > AxisTolerance) {
                        return false;
                    }
                }
            }
            return true;
        }


        /** @brief A point of cell (x, y) given in the cell's [0, 1] x [0, 1], in the world. */
        [[nodiscard]] constexpr Math::Vector2f world(int x, int y, const Math::Vector2f& unit) const noexcept {
            return origin + Math::Vector2f{(static_cast<float>(x) + unit.x) * cellSize, (static_cast<float>(y) + unit.y) * cellSize};
        }

        /**
         * @brief The smallest p . normal over the points p of a shape that lie
         *        in front of the segment [start, end] (between the two lines
         *        through its ends, along the normal); none when the shape
         *        overlaps no length of it.
         */
        [[nodiscard]] static std::optional<float> lowestWithin(const Collider::WorldShape& shape, const Math::Vector2f& normal,
                                                               const Math::Vector2f& start, const Math::Vector2f& end) noexcept {
            const Math::Vector2f run = end - start;
            const float length = run.length();
            const Math::Vector2f along{run.x / length, run.y / length};  // per coordinate: exact along an axis
            const float low = std::min(start.dot(along), end.dot(along));
            const float high = std::max(start.dot(along), end.dot(along));
            if (const auto* circle = std::get_if<Collision::Circle>(&shape)) {
                const float middle = circle->center.dot(along);
                if (std::min(high, middle + circle->radius) - std::max(low, middle - circle->radius) <= 0.f) {
                    return std::nullopt;
                }
                const float off = middle < low ? low - middle : (middle > high ? middle - high : 0.f);
                return circle->center.dot(normal) - std::sqrt(std::max(0.f, circle->radius * circle->radius - off * off));
            }
            const Shapes::Polygon polygon = std::holds_alternative<Collision::Rectangle>(shape)
                ? Shapes::Polygon::fromRectangle(std::get<Collision::Rectangle>(shape))
                : std::get<Collision::Polygon>(shape);
            float from = polygon.vertices[0].dot(along);
            float to = from;
            for (std::size_t i = 1; i < polygon.count; ++i) {
                from = std::min(from, polygon.vertices[i].dot(along));
                to = std::max(to, polygon.vertices[i].dot(along));
            }
            if (std::min(high, to) - std::max(low, from) <= 0.f) {
                return std::nullopt;
            }
            // Clipped to the band low <= p . along <= high (Sutherland-Hodgman, one side at a time).
            std::array<Math::Vector2f, Shapes::Polygon::MaxVertices + 2> points{};
            std::array<Math::Vector2f, Shapes::Polygon::MaxVertices + 2> clipped{};
            std::size_t count = polygon.count;
            std::copy_n(polygon.vertices.begin(), count, points.begin());
            for (const float sign : {1.f, -1.f}) {
                const float limit = sign > 0.f ? low : -high;  // keep sign * (p . along) >= limit
                std::size_t kept = 0;
                for (std::size_t i = 0; i < count; ++i) {
                    const Math::Vector2f& a = points[i];
                    const Math::Vector2f& b = points[(i + 1) % count];
                    const float da = sign * a.dot(along) - limit;
                    const float db = sign * b.dot(along) - limit;
                    if (da >= 0.f) {
                        clipped[kept++] = a;
                    }
                    if ((da >= 0.f) != (db >= 0.f)) {
                        clipped[kept++] = a + (b - a) * (da / (da - db));
                    }
                }
                count = kept;
                points = clipped;
            }
            if (count == 0) {
                return std::nullopt;
            }
            float lowest = points[0].dot(normal);
            for (std::size_t i = 1; i < count; ++i) {
                lowest = std::min(lowest, points[i].dot(normal));
            }
            return lowest;
        }
    };
}

E_REFLECT_AS(Engine::Component::TileMap, "TileMap")
    E_FIELD(origin, Engine::Math::Vector2f)
    E_FIELD(cellSize, float)
    E_FIELD(width, int)
    E_FIELD(height, int)
    E_FIELD(cells, std::vector<Engine::Component::TileMap::Tile>)
    E_FIELD(restitution, float)
    E_FIELD(staticFriction, float)
    E_FIELD(kineticFriction, float)
    E_FIELD(layer, std::uint32_t)
    E_FIELD(mask, std::uint32_t)
E_END
