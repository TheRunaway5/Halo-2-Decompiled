#pragma once

#include "halo2/water.hpp"
#include "../objects/source_scene_vertex_stream.hpp"
#include "../../rendering/models/model_placement.hpp"
#include <array>
#include <bit>
#include <cstring>
#include <map>

namespace halo2 {
// One immutable map definition per view, owned by run_multiplayer_impl.
// Keep the original triangle list. Only the XYZ calculation is shared by
// equal input positions, including the exact sign bits of zero.
class LocalWaterGrid {
    std::span<const Vertex> vertices_;
    const unsigned material_;
    const std::uint64_t revision_ = source_vertex_revision();
    std::vector<Vec3> local_, placed_;
    std::vector<std::uint32_t> index_;
    decltype(WaterFrame::local_to_world) matrix_{};
    bool positioned_{};
public:
    std::uint64_t samples{}, updates{}, installs{};

    LocalWaterGrid(std::span<const Vertex> vertices, unsigned material)
        : vertices_(vertices), material_(material) {
        if (vertices.size() > std::numeric_limits<std::uint32_t>::max())
            throw FormatError("Water placement exceeds the source vertex index range");
        using Bits = std::array<std::uint32_t, 3>;
        std::map<Bits, std::uint32_t> ordinals;
        index_.reserve(vertices.size());
        for (const auto &v : vertices) {
            const auto [it, fresh] = ordinals.emplace(std::bit_cast<Bits>(v.position), std::uint32_t(local_.size()));
            if (fresh) local_.push_back(v.position);
            index_.push_back(it->second);
        }
        placed_.resize(local_.size());
    }
    LocalWaterGrid(const LocalWaterGrid &) = delete;
    LocalWaterGrid(LocalWaterGrid &&) = default;
    std::size_t unique() const noexcept { return local_.size(); }

    void append(SourceSceneVertexStream &stream, std::vector<Vertex> &out, const WaterFrame &frame) {
        ++samples;
        stream.append_placed(out, vertices_, revision_, [&](auto target, bool retained) {
            const bool moved = !positioned_ ||
                std::memcmp(&matrix_, &frame.local_to_world, sizeof(matrix_)) != 0;
            if (moved) {
                for (std::size_t i = 0; i < local_.size(); ++i)
                    placed_[i] = place_model_position(water_world_position(frame, local_[i]), {});
                matrix_ = frame.local_to_world;
                positioned_ = true;
                ++updates;
            }
            if (!retained) {
                // Set the static normal/tangent basis and material once at
                // this offset. Positions below receive the same identity
                // placement as the full producer, after water projection.
                place_vertices(target, material_, {});
                ++installs;
            }
            if (moved || !retained)
                for (std::size_t i = 0; i < target.size(); ++i) target[i].position = placed_[index_[i]];
        }, [&](auto expected) {
            for (auto &v : expected) v.position = water_world_position(frame, v.position);
            place_vertices(expected, material_, {});
        });
    }
};
} // namespace halo2
