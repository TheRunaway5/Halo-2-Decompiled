#pragma once

#include "object_motion_blur_pass.hpp"
#include "halo2/math.hpp"
#include "halo2/path_tracing/geometry.hpp"
#include "halo2/renderer.hpp"
#include "halo2/transform.hpp"
#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <compare>
#include <cstdint>
#include <limits>
#include <map>
#include <optional>
#include <utility>
#include <vector>

namespace halo2 {

// One history per view and drawing space. Both samples are projected with
// the current lens. Only first-person poses need camera motion removed.
class ObjectMotionBlurHistory {
public:
    std::span<const ObjectMotionBlurVertex> update(std::uint64_t frame, bool discontinuity,
        std::span<const ModelObjectDraw> objects, std::span<const ModelObjectDraw> additional = {},
        std::span<const unsigned> native_kernels = {}) {
        std::map<Owner, Pose> current;
        for (const auto draws : {objects, additional}) {
            for (const auto& draw : draws) {
                auto owner = owner_of(draw);
                if (!owner) continue;
                owner->epoch = draw.object_motion_epoch;
                const auto [entry, inserted] = current.try_emplace(*owner);
                // Repeated submissions under the same source identity are
                // ambiguous even if one happens to have the expected extent.
                if (inserted) entry->second = collect(draw, *owner, native_kernels);
                else entry->second.clear();
            }
        }

        return finish(frame, discontinuity, std::move(current), {});
    }

    std::span<const ObjectMotionBlurVertex> update_foreground(std::uint64_t frame, bool discontinuity,
        const ModelView& view, std::span<const unsigned> native_kernels = {}) {
        std::map<Owner, Pose> current;
        std::vector<ModelSkinSubmission> skins;
        std::size_t end = 0;
        for (const auto& range : view.foreground_motion_ranges) {
            // Ranges follow the actual append order, with gaps for shields.
            // Never infer an owner or consume part of a deferred skin.
            if (range.first < end || range.first > view.foreground.size() || range.count % 3 ||
                range.count > view.foreground.size() - range.first)
                return finish(frame, true, {}, {});
            end = range.first + range.count;
            if (!range.count || range.object == absent || range.definition == absent || range.render_model == absent)
                continue;
            skins.clear();
            for (const auto& skin : view.deferred_foreground_skins) {
                if (!skin.geometry || skin.first > view.foreground.size() ||
                    skin.geometry->vertices.size() > view.foreground.size() - skin.first)
                    return finish(frame, true, {}, {});
                const auto last = skin.first + skin.geometry->vertices.size();
                if (last <= range.first || skin.first >= end) continue;
                if (skin.first < range.first || last > end) return finish(frame, true, {}, {});
                skins.push_back({skin.first - range.first, skin.geometry});
            }
            const Owner owner{range.object, range.definition, range.render_model, absent, absent, range.slot};
            const auto [entry, inserted] = current.try_emplace(owner);
            if (!inserted) {
                entry->second.clear();
                continue;
            }
            ModelObjectDraw draw{};
            draw.vertices = view.foreground.subspan(range.first, range.count);
            draw.deferred_skins = skins;
            entry->second = collect(draw, owner, native_kernels);
        }
        // The registered first-person pose shares a skeleton across the
        // hands. Changing either item also invalidates the previous arm pose.
        discontinuity |= current.size() != previous_.size() ||
            std::ranges::any_of(current, [&](const auto& entry) { return !previous_.contains(entry.first); });
        const auto& camera = view.camera;
        const auto forward = camera.oriented ? camera.forward : direction(camera.yaw, camera.pitch);
        const auto up = camera.oriented ? camera.up : cross(forward, {-std::sin(camera.yaw), std::cos(camera.yaw), 0});
        return finish(frame, discontinuity, std::move(current), camera_transform(camera.position, forward, up));
    }

private:
    static constexpr std::uint32_t absent = 0xffffffffu;
    struct Owner {
        std::uint32_t object{}, definition = absent, model = absent, lod = absent, section = absent, slot = absent;
        std::uint64_t epoch{};
        auto operator<=>(const Owner&) const = default;
    };
    struct SourceVertex {
        std::uint32_t section{}, part{};
        std::uint16_t part_type{}, part_flags{};
        std::array<std::uint32_t, 3> position{};
        std::array<std::uint32_t, 2> uv{};
        std::uint32_t definition = absent, model = absent, lod = absent, ordinal = absent;
        bool operator==(const SourceVertex&) const = default;
    };
    struct Sample {
        SourceVertex source;
        Vec3 world;
        std::uint16_t stipple{};
        bool source_raster{};
    };
    using Pose = std::vector<Sample>;

    std::span<const ObjectMotionBlurVertex> finish(std::uint64_t frame, bool discontinuity,
        std::map<Owner, Pose> current, std::optional<Transform> camera) {
        moving_.clear();
        if (discontinuity || !frame_ || frame == 0 || *frame_ != frame - 1 ||
            camera.has_value() != previous_camera_.has_value()) previous_.clear();

        // Undo the prior first-person placement before applying this frame's
        // placement. Subtract the eye first to retain precision far from origin.
        const bool rebase = camera && previous_camera_ &&
            (!same_position(camera->position, previous_camera_->position) ||
             !std::ranges::equal(camera->basis, previous_camera_->basis, same_position));
        // A stationary pose placed in two different camera frames can differ
        // by a few float rounding units. Avoid a full scene copy just for that.
        const auto magnitude = [](Vec3 v) { return std::max({1.f, std::abs(v.x), std::abs(v.y), std::abs(v.z)}); };
        const float tolerance = rebase ? 2.f * std::numeric_limits<float>::epsilon() *
            std::max(magnitude(camera->position), magnitude(previous_camera_->position)) : 0.f;
        const auto reproject = [&](Vec3 world) {
            if (!rebase) return world;
            const auto offset = world - previous_camera_->position;
            const auto& old = previous_camera_->basis;
            const auto& now = camera->basis;
            return now[0] * dot(offset, old[0]) + now[1] * dot(offset, old[1]) +
                   now[2] * dot(offset, old[2]) + camera->position;
        };
        for (const auto& [owner, pose] : current) {
            const auto prior = previous_.find(owner);
            if (prior == previous_.end() || !same_topology(pose, prior->second)) continue;
            for (std::size_t first = 0; first < pose.size(); first += 3) {
                bool moved = false, fully_covered = true;
                std::array<Vec3, 3> previous;
                for (std::size_t n = first; n < first + 3; ++n) {
                    const auto p = reproject(prior->second[n].world);
                    previous[n - first] = p;
                    const auto delta = pose[n].world - p;
                    moved |= rebase ? dot(delta, delta) > tolerance * tolerance : !same_position(pose[n].world, p);
                    fully_covered &= pose[n].stipple == 16;
                }
                if (!moved || !fully_covered) continue;
                for (std::size_t n = first; n < first + 3; ++n)
                    moving_.push_back({pose[n].world, previous[n - first], pose[n].source_raster});
            }
        }
        previous_ = std::move(current);
        previous_camera_ = camera;
        frame_ = frame;
        return moving_;
    }

    static bool same_position(Vec3 a, Vec3 b) {
        return a.x == b.x && a.y == b.y && a.z == b.z;
    }

    static std::optional<Owner> owner_of(const ModelObjectDraw& draw) {
        if (draw.vertices.empty() || draw.vertices.size() % 3) return {};
        const auto first_section = draw.vertices.front().source_section;
        if (draw.source_model_selection) {
            const auto& selection = *draw.source_model_selection;
            if (selection.object == absent || selection.definition == absent || selection.render_model == absent ||
                (draw.source_object && *draw.source_object != selection.object)) return {};
            return Owner{selection.object, selection.definition, selection.render_model, selection.lod, first_section};
        }
        if (!draw.source_object || *draw.source_object == absent) return {};
        // Some source producers submit one section per draw. A multi-section
        // body uses its single owner key and matches its entire ordered mesh.
        const bool single_section = std::ranges::all_of(draw.vertices, [first_section](const Vertex& v) {
            return v.source_section == first_section;
        });
        return Owner{*draw.source_object, absent, absent, absent, single_section ? first_section : absent};
    }

    static Pose collect(const ModelObjectDraw& draw, const Owner& owner, std::span<const unsigned> native_kernels) {
        if (draw.camouflage.value_or(0.f) > 0.f) return {};
        const auto& selection = draw.source_model_selection;
        if (selection && !selection->source_vertices.empty() &&
            selection->source_vertices.size() != draw.vertices.size()) return {};

        auto vertices = draw.vertices;
        std::vector<Vertex> posed;
        if (!draw.deferred_skins.empty()) {
            try {
                posed = path_tracing::posed_vertices(vertices, draw.deferred_skins);
            } catch (const FormatError&) {
                return {};
            }
            vertices = posed;
        }

        Pose pose;
        pose.reserve(vertices.size());
        const auto bits = [](float value) { return std::bit_cast<std::uint32_t>(value); };
        for (std::size_t n = 0; n < vertices.size(); ++n) {
            const auto& v = vertices[n];
            if (v.source_section == absent || v.source_part == absent ||
                !std::isfinite(v.position.x) || !std::isfinite(v.position.y) || !std::isfinite(v.position.z)) return {};
            const auto local = v.source_local_position;
            SourceVertex source{v.source_section, v.source_part, v.source_part_type, v.source_part_flags,
                {bits(local.x), bits(local.y), bits(local.z)}, {bits(v.uv.x), bits(v.uv.y)}};
            if (selection && !selection->source_vertices.empty()) {
                source.ordinal = selection->source_vertices[n];
                if (source.ordinal == absent) return {};
            }
            if (v.source_stipple_level > 16) return {};
            const bool authored = v.material < native_kernels.size() && native_kernels[v.material] != absent;
            pose.push_back({source, v.position, std::uint16_t(v.source_stipple_level), authored});
        }
        for (const auto& submission : draw.deferred_skins) {
            // posed_vertices has checked the submission ranges. Verify that
            // each deferred bank belongs to this draw's salted source owner.
            const auto& geometry = *submission.geometry;
            if (geometry.owner != owner.object || geometry.definition == absent || geometry.render_model == absent ||
                (owner.definition != absent && (geometry.definition != owner.definition ||
                    geometry.render_model != owner.model)) || (selection && geometry.lod != owner.lod)) return {};
            for (std::size_t n = 0; n < geometry.source_vertices.size(); ++n) {
                auto& source = pose[submission.first + n].source;
                const auto ordinal = geometry.source_vertices[n];
                if (ordinal == absent || (source.ordinal != absent && source.ordinal != ordinal)) return {};
                source.definition = geometry.definition;
                source.model = geometry.render_model;
                source.lod = geometry.lod;
                source.ordinal = ordinal;
            }
        }
        return pose;
    }

    static bool same_topology(const Pose& pose, const Pose& previous) {
        return std::ranges::equal(pose, previous, [](const Sample& a, const Sample& b) {
            return a.source == b.source && a.stipple == b.stipple;
        });
    }

    std::optional<std::uint64_t> frame_;
    std::optional<Transform> previous_camera_;
    std::map<Owner, Pose> previous_;
    std::vector<ObjectMotionBlurVertex> moving_;
};

}
