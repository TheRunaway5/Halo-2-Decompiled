#pragma once
#include "physics/runtime/native_tu15_collection_exchange.hpp"
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <stdexcept>

namespace halo2::native_collection_polygon {
namespace logic = native_world_leaves;
namespace polygon = logic::surface_polygon;
using Word = std::uint32_t;
using Header = polygon::PolygonShapeHeader;
using Vertex = polygon::PolygonVertex;
using Point = std::array<float, 3>;
using Scope = native_collection_exchange::Scope;

// Count an actual frame copy separately from a successful polygon. A
// rejected ring can consume the entire 24-byte frame before falling back.
struct TransferCounts {
    unsigned long long structures{}, instances{}, raw{}, policy{}, inputs{}, guarded{}, stores{};
    ~TransferCounts() {
        if (structures || instances || raw || policy || inputs || guarded)
            std::fprintf(stderr, "Native frame surface polygons: structures=%llu instances=%llu raw=%llu "
                "policy=%llu inputs=%llu guarded=%llu stores=%llu\n",
                structures, instances, raw, policy, inputs, guarded, stores);
    }
};
inline TransferCounts *transfers() {
    static const bool enabled = std::getenv("HALO2_NATIVE_FRAME_TICK_STATS") != nullptr;
    if (!enabled) return nullptr;
    thread_local TransferCounts totals;
    return &totals;
}

struct Counts {
    std::uint64_t direct{}, transformed{}, corners{}, stores{}, invalid{}, guarded{};
    ~Counts() {
        if (direct || invalid || guarded)
            std::fprintf(stderr, "native collection 1F5FE0 calls=%llu transformed=%llu corners=%llu "
                "stores=%llu invalid=%llu guarded=%llu\n",
                (unsigned long long)direct, (unsigned long long)transformed,
                (unsigned long long)corners, (unsigned long long)stores,
                (unsigned long long)invalid, (unsigned long long)guarded);
    }
};
inline Counts *counts() {
    static const bool enabled = [] {
        const auto *flag = std::getenv("HALO2_NATIVE_COLLECTION_STATS");
        return flag && *flag;
    }();
    if (!enabled) return nullptr;
    static thread_local Counts counters;
    return &counters;
}

// The local and source point are independent of the matrix. Reuse the
// original SSE expression order and the residue from the last vertex.
struct Corner {
    const logic::RealMatrix4x3 &matrix;
    const Point &source;
    Point result;
    bool scaled{};
    static constexpr Word point = sizeof(matrix);
    float load_float(polygon::Access field, Word offset) {
        if (field == polygon::Access::scale_y) scaled = true;
        if (offset >= point) return source[(offset - point) / 4];
        float value;
        std::memcpy(&value, reinterpret_cast<const std::byte *>(&matrix) + offset, 4);
        return value;
    }
    void store_float(polygon::Access, Word offset, float value) { result[offset / 4] = value; }
};

struct Plan {
    // Only small, closed edge rings are admitted. Any uncertain access
    // declines before the shape, the stack or the floating-point state changes.
    static constexpr Word capacity = 16;
    static constexpr Word max_extent = sizeof(Header) + capacity * sizeof(Vertex);
    Word entry, shape, matrix;
    struct Frame { Word address, bsp, type, owner, index, key; } frame;
    static_assert(sizeof(Frame) == 24 && sizeof(Point) == 12);
    logic::RealMatrix4x3 transform;
    logic::BspSurface surface;
    std::array<Point, capacity> vertices;
    Word surface_at{}, length{}, radius{};
    float unit{};
    bool left{}, right{}, scaled{};

    Plan(Word sp, Word buffer, Word instance) : entry(sp), shape(buffer), matrix(instance) {}

    static bool overlaps(Word start, Word bytes, Word target, Word extent) {
        return start < target + extent && target < start + bytes;
    }
    static bool read(const SourcePhysicsContactMemory &bank, Word at, auto &out) {
        constexpr auto width = sizeof(out);
        if (at > ~0u - width) return false;
        if (const auto *page = bank.direct_page(at, width))
            std::memcpy(&out, page->bytes + (at & 4095u), width);
        else {
            auto bytes = bank.try_read_view(at, width);
            if (!bytes || bytes->size() != width) return false;
            std::memcpy(&out, bytes->data(), width);
        }
        return true;
    }
    bool prepare(const SourcePhysicsContactMemory &bank) {
        if (std::endian::native != std::endian::little || entry < 24 || entry > ~0u - 24 ||
            shape > ~0u - max_extent || overlaps(shape, max_extent, entry - 24, 48) ||
            !read(bank, entry, frame)) return false;
        if (auto *stats = transfers()) ++stats->raw;
        // The runtime owner rejects overlapping native backing allocations.
        // No input can alias a future output in either address space.
        return prepare_fields([&](Word at, auto &out) {
            return at <= ~0u - sizeof(out) && !overlaps(at, sizeof(out), entry - 24, 48) &&
                   !overlaps(at, sizeof(out), shape, max_extent) && read(bank, at, out);
        });
    }
    template<class Field> bool prepare_fields(Field field) {
        logic::CollisionBsp bsp;
        if (!field(frame.bsp, bsp) || (matrix && !field(matrix, transform)) ||
            !field(polygon::globals::convex_radius, radius) ||
            !field(polygon::globals::unit_scale, unit)) return false;
        const auto element = [](logic::TagBlock block, Word index, Word stride, Word &at) {
            if (block.count <= 0 || index >= Word(block.count) ||
                index > (~0u - block.elements) / stride) return false;
            at = block.elements + index * stride;
            return true;
        };
        if (frame.index > 0x7fffu ||
            !element(bsp.surfaces, frame.index, sizeof(surface), surface_at) || !field(surface_at, surface))
            return false;
        Word next = surface.first_edge;
        do {
            logic::BspEdge edge;
            Word at;
            if (length == capacity || !element(bsp.edges, next, sizeof(edge), at) || !field(at, edge)) return false;
            const auto side = unsigned(edge.surface[1] == frame.index);
            if (edge.surface[side] != frame.index ||
                !element(bsp.vertices, edge.vertex[side], sizeof(logic::BspVertex), at) ||
                !field(at, vertices[length])) return false;
            left |= side == 0;
            right |= side != 0;
            next = edge.next_edge[side];
            ++length;
        } while (next != surface.first_edge);
        return true;
    }

    template<class Access, class Registers>
    bool build(const Access &scope, const Registers &gp, polygon::Residue &residue) {
        auto *const stats = counts();
        // SUB ESP,0C reserves the transformed point above the three saves.
        // The first two argument slots hold the surface and its first edge.
        const std::array<SourceRuntimeNativeWriteRange, 3> ranges{{
            {shape, sizeof(Header) + length * sizeof(Vertex)}, {entry - 24, matrix ? 24u : 12u}, {entry + 4, 8}}};
        const bool ok = scope.run(ranges, [&](auto &window) {
            const auto before = stats ? window.writes() : 0;
            const auto put = [&](Word at, const auto &value) {
                if (!window.store(at, std::as_bytes(std::span(&value, 1))))
                    throw std::logic_error("1F5FE0 field escaped its write range");
            };
            const auto group = [&](Word at, const auto &words) {
                if (!window.store_words(at, words))
                    throw std::logic_error("1F5FE0 words escaped their write range");
            };
            put(shape + offsetof(Header, user_data), 0u);
            put(shape + offsetof(Header, vertex_count), 0u);
            put(shape + offsetof(Header, key_type), std::uint8_t(frame.type));
            put(entry - 16, gp[3]);
            put(entry - 20, gp[5]);
            put(shape + offsetof(Header, owner), frame.owner);
            put(shape + offsetof(Header, reference_count), std::uint16_t(1));
            put(shape + offsetof(Header, convex_radius), radius);
            put(shape + offsetof(Header, vtable), polygon::globals::shape_vtable);
            put(shape + offsetof(Header, surface_index), frame.index);
            put(entry + 4, surface_at);
            put(entry - 24, gp[6]);
            put(entry + 8, Word(surface.first_edge));
            residue.unit_scale = unit;
            for (Word i = 0; i < length; ++i) {
                Point point = vertices[i];
                if (matrix) {
                    Corner corner{transform, vertices[i], {}};
                    residue.transformed = polygon::transform_corner(corner, 0, Corner::point, unit, 0);
                    scaled = corner.scaled;
                    point = corner.result;
                    group(entry - 12, std::bit_cast<std::array<Word, 3>>(point));
                }
                residue.last_z = point[2];
                residue.last_y = point[1];
                const Word slot = shape + sizeof(Header) + i * sizeof(Vertex);
                group(slot, std::array<Word, 4>{std::bit_cast<Word>(point[0]), std::bit_cast<Word>(point[1]),
                                                std::bit_cast<Word>(point[2]), 0u});
                put(slot + offsetof(Vertex, id), i | polygon::vertex_id_tag);
                put(shape + offsetof(Header, vertex_count), i + 1);
            }
            put(shape + offsetof(Header, material), surface.material);
            put(shape + offsetof(Header, surface_flags), surface.flags);
            put(shape + offsetof(Header, user_data), frame.key);
            if (stats) stats->stores += window.writes() - before;
        });
        if (stats && ok) {
            ++stats->direct;
            stats->transformed += matrix != 0;
            stats->corners += length;
        } else if (stats) ++stats->guarded;
        return ok;
    }
};
} // namespace halo2::native_collection_polygon
