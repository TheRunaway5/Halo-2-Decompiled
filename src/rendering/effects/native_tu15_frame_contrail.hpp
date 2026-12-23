#pragma once
#include "rendering/effects/native_tu15_contrail_draw_memory.hpp"
#include "rendering/effects/native_tu15_contrail_effect_launch.hpp"
#include "rendering/effects/native_tu15_contrail_object_color.hpp"
#include "rendering/effects/native_tu15_contrail_view_fade.hpp"
#include "physics/runtime/native_tu15_frame_stores.hpp"

namespace halo2::native_frame_contrail {
using Word = std::uint32_t;
using native_frame_stores::Provider;
using native_frame_stores::Field;
namespace launch = native_contrail_effect_launch_detail;

inline bool flag(const char *name) {
    const auto *v = std::getenv(name);
    return v && *v;
}
inline bool reference() {
    static const bool original = flag("HALO2_REFERENCE_FRAME_CONTRAIL");
    return original;
}
struct Vector { Word x, y, z; };
static_assert(sizeof(Vector) == 12);

// Consume each view before any write. Physical disjointness matters even
// when the stack, tag rows and constants have different source addresses.
struct Inputs {
    const SourcePhysicsContactMemory &memory;
    std::span<const std::byte> output;

    template<class T> bool get(Word p, T &v) const {
        static_assert(std::is_trivially_copyable_v<T>);
        if (std::uint64_t(p) + sizeof(T) > (std::uint64_t{1} << 32)) return false;
        const auto x = memory.try_read_view(p, sizeof(T));
        if (!x || x->size() != sizeof(T)) return false;
        if (!output.empty()) {
            const auto a = reinterpret_cast<std::uintptr_t>(output.data());
            const auto b = reinterpret_cast<std::uintptr_t>(x->data());
            if (a < b ? b - a < output.size() : a - b < sizeof(T)) return false;
        }
        std::memcpy(&v, x->data(), sizeof(T));
        return true;
    }
};

enum class Facing { retained, horizontal, vertical, camera, close };
template<class State>
struct Strip {
    State &s;

    DrawMemory *bank() const {
        if (reference() || s.services.instruction || s.observe ||
            s.image != SourcePhysicsContactImage::TitleUpdate15 || s.active_mmx ||
            !native_contrail_vertex_emission_detail::ScopedDrawServices::identifies(s) ||
            std::endian::native != std::endian::little) return nullptr;
        return dynamic_cast<DrawMemory *>(&s.memory);
    }

    Facing facing() const {
        static const bool original = flag("HALO2_REFERENCE_CONTRAIL_ORIENTATION_SETUP");
        if (original || s.gp[0] > 4) return Facing::retained;
        auto *m = bank();
        if (!m) return Facing::retained;
        // The material indexes the actual TU1.5 jump table. Reordered
        // targets in the image must select the same facing routine.
        Word target;
        const Word row = 0x436f0 + s.gp[0] * 4;
        if (!Inputs{*m, {}}.get(row, target)) target = physics_world_runtime_detail::r(*m, row, 4);
        switch (target) {
        case 0x430ce: return Facing::vertical;
        case 0x431c8: return Facing::horizontal;
        case 0x432bd: return Facing::camera;
        case 0x436df: return Facing::close;
        default: throw std::runtime_error("Unbound TU1.5 contact dispatch target");
        }
    }

    // BCD80 reads the second half of the object's authored lighting rows.
    // Keep negative extent words, the upper result bits, arithmetic flags
    // and both discarded stack words. An overlapping row uses the original
    // interleaved component stores instead.
    bool color() const {
        static const bool original = flag("HALO2_REFERENCE_CONTRAIL_OBJECT_COLOR");
        auto *m = bank();
        if (original || !m) return false;
        auto &g = s.gp;
        constexpr Word span = 8 + 0x78 + sizeof(Vector);
        auto *frame = m->private_bytes(g[4] - 8, span);
        if (!frame || g[6] != g[4] + 0x78) return false;
        struct Channels { std::int16_t extent, displacement; } channels;
        Word pool, rows, object;
        Vector color{};
        const Inputs input{*m, {frame, span}};
        if (!input.get(0x4ecbd0, pool) || !input.get(pool + 0x44, rows) ||
            !input.get(rows + (g[0] & 65535) * 12 + 8, object) ||
            !input.get(object + 0x124, channels)) return false;
        const Word count = model_light_source_detail::color_channel_half_count(Word(channels.extent)) >> 1;
        const Word rgb = object + Word(channels.displacement);
        const Word index = g[7];
        const bool found = index < count;
        if (found && !input.get(rgb + (count + index) * 12, color)) return false;

        const Word next = 0x43042;
        std::memcpy(frame + 4, &next, 4);
        std::memcpy(frame, &g[3], 4);
        if (found) {
            s.flags.plus(count, index, 4);
            std::memcpy(frame + 0x80, &color, sizeof(color));
            g[2] = color.x;
            g[0] = (color.y & ~255u) | 1;
            g[1] = color.z;
        } else {
            if (index & 0x80000000u) s.flags.logic(index, 4);
            else s.flags.minus(index, count, 4);
            g[2] = 0;
            g[0] = count & ~255u;
            g[1] = rgb;
        }
        return true;
    }

    // A point with no view attenuation uses the authored unity constant.
    // The other modes retain x87 projection and the transition curve call.
    template<class Child>
    bool fade(Child child) const {
        auto *m = bank();
        if (!m || !native_contrail_view_fade_detail::admitted(s)) return false;
        auto &g = s.gp;
        auto *frame = m->private_bytes(g[4] - 8, 12);
        if (!frame) return false;
        const Word next = 0x43578;
        Word unity;
        if (!(g[6] & 65535) && Inputs{*m, {frame, 12}}.get(0x46a0d0, unity)) {
            std::memcpy(frame + 4, &next, 4);
            std::memcpy(frame, &g[1], 4);
            s.flags.logic(0, 2);
            s.xmm[0] = s.xmm[1] = _mm_set_ss(std::bit_cast<float>(unity));
            g[4] += 4;
        } else {
            std::memcpy(frame + 4, &next, 4);
            g[4] -= 4;
            child(s);
        }
        return true;
    }
};

enum class Lookup { direct, tagged, standalone };
enum class Resume { retained, launch, after_direct, after_tagged };

template<class State>
struct Effect {
    State &s;

    // The lookup frame is private to the unobserved effect executor. Its two
    // arguments reside immediately above the nested call. This shape and the
    // contiguous write/read proof exclude overlapping arguments, results and
    // saved registers even when the guest addresses have alternate mappings.
    struct Arguments { Word source, flags; };
    struct Request {
        Arguments args;
        Vector result;
        bool disabled{};
    };

    bool read_default(Word base, bool tagged, Request &q) const {
        const auto frame = s.memory.try_write_extent(base, 0x54);
        if (!frame || frame->size() != 0x54) return false;
        const auto read = s.memory.try_read_view(base, 0x54);
        if (!read || read->size() != frame->size() || read->data() != frame->data()) return false;
        std::memcpy(&q.args, read->data() + 0x24, sizeof(q.args));

        const Inputs input{s.memory, *frame};
        std::int16_t index = std::bit_cast<std::int16_t>(std::uint16_t(s.gp[0]));
        if (tagged) {
            std::int16_t tag;
            if (!input.get(s.gp[1] + 4, tag)) return false;
            index = -1;
            if (tag != -1) {
                Word globals, rows;
                if (!input.get(0x4ecc18, globals) || !input.get(globals + 0xa0, rows) ||
                    !input.get(rows + Word(tag) * 0xb0 + 0x76, index)) return false;
            }
        }
        if (index >= 0) {
            std::int16_t count;
            if (!input.get(0x506794, count)) return false;
            if (index < count) {
                std::uint8_t enabled;
                if (!input.get(0x506798 + Word(index) * 32, enabled) || enabled) return false;
                q.disabled = true;
            }
        }
        Word vector;
        return input.get(0x474d04, vector) && input.get(vector, q.result);
    }

    bool default_vector(Lookup which, Word &position) const {
        static const bool original = flag("HALO2_REFERENCE_CONTRAIL_EFFECT_DEFAULT_VECTOR");
        auto &g = s.gp;
        const bool tagged = which != Lookup::direct;
        const bool standalone = which == Lookup::standalone;
        const auto *provider = Provider::current;
        const Word args = g[4] + (standalone ? 4u : 0u);
        if (original || s.observe || s.active_mmx || !provider || !provider->publish ||
            (tagged && !launch::tagged_lookup_cursor(s)) ||
            std::endian::native != std::endian::little || args < 0x24 || args > 0xffffffcf ||
            g[7] != args + 0x24) return false;
        const Word base = args - 0x24;
        Request q;
        if (!read_default(base, tagged, q)) return false;

        // Preserve the exact tagged and direct stack residues. On a refused
        // group no store has happened and the original child handles faults.
        std::array<Field, 9> fields;
        unsigned size = 0;
        const auto emit = [&](Word site, Word offset, Word value) {
            fields[size++] = Field{site, std::uint16_t(offset), 4, value};
        };
        if (tagged) {
            if (!standalone) emit(0x2193d6, 0x20, 0x2193db);
            emit(0x219e30, 0x1c, q.args.flags);
            emit(0x219e31, 0x18, q.args.source);
            emit(0x219e32, 0x14, 0x219e37);
        } else {
            emit(0x2193c0, 0x20, 0x2193c5);
        }
        emit(0x219e46, tagged ? 4 : 0x10, g[3]);
        if (q.disabled) emit(0x219e61, tagged ? 0 : 0xc, g[6]);
        const auto &[x, y, z] = q.result;
        emit(q.disabled ? 0x219f56 : 0x219f74, 0x48, x);
        emit(q.disabled ? 0x219f5b : 0x219f79, 0x4c, y);
        emit(q.disabled ? 0x219f62 : 0x219f7f, 0x50, z);
        if (!provider->publish(provider->context, s, base, std::span(fields).first(size))) return false;

        g[0] = q.disabled ? z : y;
        g[1] = q.disabled ? x : z;
        g[2] = q.disabled ? y : x;
        g[4] = args + 8;
        if (tagged) {
            g[0] &= ~255u;
            s.flags.logic(0, 1);
            if (!standalone) g[3] &= ~255u;
            position = standalone ? 0x219e39 : 0x2193db;
        } else {
            s.flags.plus(args - 0x10, 12, 4);
            position = 0x2193c5;
        }
        return true;
    }

    bool standalone() const {
        auto *pc = launch::tagged_lookup_cursor(s);
        return !reference() && pc && default_vector(Lookup::standalone, *pc);
    }

    template<Lookup which, class Child>
    Resume lookup(Child child) const {
        constexpr bool tagged = which == Lookup::tagged;
        auto *pc = launch::admitted(s);
        if (reference() || !pc || s.active_mmx) return Resume::retained;
        if (default_vector(which, *pc)) return Resume::launch;

        // Authored vectors may evaluate an additional weighting curve.
        // Preserve the real call and recheck tracing before consuming AL.
        *pc = tagged ? 0x2193d6 : 0x2193c0;
        s.push(*pc, tagged ? 0x2193db : 0x2193c5);
        child(s);
        pc = launch::admitted(s);
        if (!pc) return tagged ? Resume::after_tagged : Resume::after_direct;
        *pc = tagged ? 0x2193db : 0x2193c5;
        if (tagged) s.set(3, s.gp[0], 1);
        return Resume::launch;
    }

    template<class Child>
    bool tagged_child(Child child) const {
        auto *pc = launch::tagged_lookup_cursor(s);
        if (reference() || !pc || s.active_mmx) return false;
        *pc = 0x219e32;
        s.push(*pc, 0x219e37);
        child(s);
        return true;
    }

    bool locate() const {
        auto *pc = launch::projection_cursor(s);
        if (reference() || !pc || s.active_mmx) return false;
        // 11E600 owns BSP collision and structure lookup. Its callback can
        // change tracing or throw, and is required even on an outside point.
        *pc = 0x219884;
        s.push(*pc, 0x219889);
        s.required(0x219884, 0x11e600, false);
        return true;
    }
};
} // namespace halo2::native_frame_contrail
