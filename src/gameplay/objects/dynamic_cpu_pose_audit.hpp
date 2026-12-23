#pragma once

#include "rendering/models/model_world_pose_cache.hpp"
#include <openssl/evp.h>
#include <array>
#include <vector>
#include <cerrno>
#include <cfenv>
#include <cstdio>
#include <cstring>
#include <map>
#include <memory>
#include <span>

namespace halo2::detail {
// Verification only. A different thread can have different sticky flags,
// x87 status or errno. Replay the original factory on the same thread, at
// the same input state, without sharing its cache or its output storage.
class DynamicCpuPoseAudit {
    struct Environment {
        int error = errno;
        std::fenv_t value{};
        Environment() {
            if (std::fegetenv(&value)) throw FormatError("Cannot capture dynamic pose environment");
            errno = error;
        }
        void restore() const {
            if (std::fesetenv(&value)) throw FormatError("Cannot restore dynamic pose environment");
            errno = error;
        }
    };
    using Cache = ModelWorldPoseCache;
    struct Control {
        std::weak_ptr<Cache> owner;
        Cache factory;
        std::vector<Transform> nodes;
        const RenderModel *model{};
        ModelPoseEffects::Effects recorded{};
    };
    std::map<std::uint32_t, Control> controls_;
    using Digest = std::unique_ptr<EVP_MD_CTX, decltype(&EVP_MD_CTX_free)>;
    Digest trace_{EVP_MD_CTX_new(), EVP_MD_CTX_free};
    template<class T, std::size_t Extent> void append(std::span<T, Extent> bytes) {
        if (!bytes.empty() && EVP_DigestUpdate(trace_.get(), bytes.data(), bytes.size_bytes()) != 1)
            throw FormatError("Cannot record dynamic pose bytes");
    }
    static bool equal(ModelPoseEffects::Effects a, ModelPoseEffects::Effects b) {
        return a.error == b.error && a.available == b.available && a.normal == b.normal &&
            a.mxcsr == b.mxcsr && a.control == b.control && a.status == b.status;
    }
    static bool identical(auto a, auto b) {
        return a.size_bytes() == b.size_bytes() &&
            (a.empty() || !std::memcmp(a.data(), b.data(), a.size_bytes()));
    }
public:
    struct Counts {
        unsigned long long calls{}, vertices{}, reuses{}, reused_vertices{};
        unsigned long long repeated{}, repeated_vertices{}, sticky{}, status{}, error{};
    };
    Counts counts{};
    DynamicCpuPoseAudit() {
        if (!trace_ || EVP_DigestInit_ex(trace_.get(), EVP_sha256(), nullptr) != 1)
            throw FormatError("Cannot initialize dynamic pose trace");
    }
    Cache::DeferredResult update(const std::shared_ptr<Cache>& cache, std::uint32_t id,
            std::uint32_t definition, unsigned lod, const RenderModel& model,
            std::span<const Transform> nodes, bool& streamed) {
        const Environment entry;
        const auto before = ModelPoseEffects::capture();
        const auto result = cache->update_dynamic_cpu(model, nodes, streamed);
        const auto after = ModelPoseEffects::capture();
        const Environment resume;
        try {
            auto &control = controls_[id];
            if (control.owner.lock() != cache) {
                control = {};
                control.owner = cache;
            }
            entry.restore();
            const auto expected = control.factory.update_factory(model, nodes, false);
            const auto effects = ModelPoseEffects::capture();
            if (!equal(after, effects))
                throw FormatError("Dynamic CPU pose changed floating-point state or errno");
            const auto &pose = result.pose;
            if (result.reused != expected.reused || cache->publication() != control.factory.publication() ||
                (streamed && result.reused) || pose.gpu || expected.pose.gpu ||
                !identical(pose.palette, expected.pose.palette) || !identical(pose.vertices, expected.pose.vertices))
                throw FormatError("Dynamic CPU pose differs from the independent factory");
            const bool repeated = control.model == &model && identical(nodes, std::span(control.nodes));
            if (result.reused && !repeated) throw FormatError("Dynamic CPU pose reused different WORLD nodes");
            ++counts.calls;
            counts.vertices += pose.vertices.size();
            if (expected.reused) {
                ++counts.reuses;
                counts.reused_vertices += pose.vertices.size();
            }
            if (repeated) {
                ++counts.repeated;
                counts.repeated_vertices += pose.vertices.size();
                if (!expected.reused) {
                    const auto &old = control.recorded;
                    counts.sticky += (old.mxcsr & ~before.mxcsr & 63u) != 0;
                    counts.status += old.status != before.status;
                    counts.error += old.error != before.error;
                }
            }
            if (!expected.reused) control.recorded = effects;
            control.model = &model;
            control.nodes.assign(nodes.begin(), nodes.end());
            // Cross-run comparison includes every ordered request and all
            // output bytes. No addresses or ambient per-thread state enter it.
            const std::array<std::uint64_t, 6> header{
                id, definition, lod, nodes.size(), pose.palette.size(), pose.vertices.size()};
            append(std::span(header));
            append(nodes);
            append(pose.palette);
            append(pose.vertices);
        } catch (...) {
            resume.restore();
            throw;
        }
        resume.restore();
        return result;
    }
    void report() noexcept {
        std::array<unsigned char, 32> digest{};
        unsigned length{};
        if (EVP_DigestFinal_ex(trace_.get(), digest.data(), &length) != 1 || length != digest.size()) return;
        char hex[65]{};
        for (unsigned i = 0; i < length; ++i) std::snprintf(hex + i*2, 3, "%02x", unsigned(digest[i]));
        const auto &n = counts;
        std::fprintf(stderr, "Dynamic CPU comparison: calls=%llu vertices=%llu reuses=%llu reused_vertices=%llu "
            "repeated=%llu repeated_vertices=%llu sticky=%llu status=%llu error=%llu sha256=%s\n",
            n.calls, n.vertices, n.reuses, n.reused_vertices, n.repeated, n.repeated_vertices,
            n.sticky, n.status, n.error, hex);
    }
};
} // namespace halo2::detail
