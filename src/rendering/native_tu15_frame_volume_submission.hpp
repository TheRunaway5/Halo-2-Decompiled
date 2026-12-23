#pragma once
#include "rendering/renderer/native_tu15_render_table_access.hpp"
#include "physics/runtime/native_tu15_frame_stores.hpp"
#include "physics/runtime/native_tu15_matrix_leaves.hpp"

namespace halo2::native_frame_volume {
using native_render_table::Word;
using enum native_object_tick_detail::boundary::Register;
using native_frame_stores::Field;
using native_frame_stores::Provider;
using native_tu15_leaves::ordered_difference_ss;
using native_tu15_leaves::ordered_mul_ss;
using native_tu15_leaves::ordered_sum_ss;
namespace fp = physics_step_detail;

struct Vector { Word x, y, z; };
struct Camera { Vector position, forward; };
struct LightVolume {
    Word kind, depth, flags;
    std::byte reserved[0x14];
    Word callback, object, definition;
    Vector position, forward, up;
    Word scale, primary_scale;
    Vector color, center;
};
struct Attachment {
    Word saved_frame, saved_base, saved_dest, saved_source, continuation;
    Word object, definition, forward, scale;
};
struct PortalKeys {
    Word continuation, first, second, portals;
};
struct Portal { std::int16_t key; std::byte data[24]; };
static_assert(sizeof(Portal) == 26 && sizeof(Attachment) == 36 && sizeof(PortalKeys) == 16);
static_assert(sizeof(LightVolume) == 0x70 && offsetof(LightVolume, callback) == 0x20 &&
              offsetof(LightVolume, scale) == 0x50 && offsetof(LightVolume, center) == 0x64);

inline constexpr Word capacity = 1024, count = 0x4c2aa0, volumes = 0x4c2aa8, overflow = 0x4c2ab1;
inline constexpr Word camera = 0x4c65c0, draw_light_volume = 0x4f000, portal_keys = 0xa6e;
inline bool reference() {
    static const bool original = [] {
        const auto *v = std::getenv("HALO2_REFERENCE_FRAME_VOLUMES");
        return v && *v;
    }();
    return original;
}
inline Word bits(__m128 lane) { return fp::u(_mm_cvtss_f32(lane)); }
inline __m128 scalar(Word value) { return _mm_set_ss(fp::f(value)); }

// A complete write extent identifies aliases through different source
// mappings. Keep the access sequence scalar if even one field is shared.
struct Destination {
    const SourcePhysicsContactMemory &memory;
    Word address;
    std::span<const std::byte> target;
    Destination(const SourcePhysicsContactMemory &m, Word at, Word bytes) : memory(m), address(at) {
        if (std::uint64_t(at) + bytes <= (std::uint64_t{1} << 32)) {
            const auto v = memory.try_write_extent(at, bytes);
            if (v && v->size() == bytes) target = *v;
        }
    }
    template<class T> bool copy(Word at, T &value) const {
        static_assert(std::is_trivially_copyable_v<T>);
        if (target.empty() || std::uint64_t(at) + sizeof(T) > (std::uint64_t{1} << 32)) return false;
        if (at < std::uint64_t(address) + target.size() && std::uint64_t(at) + sizeof(T) > address) return false;
        const auto view = memory.try_read_view(at, sizeof(T));
        if (!view || view->size() != sizeof(T)) return false;
        const auto a = reinterpret_cast<std::uintptr_t>(target.data());
        const auto b = reinterpret_cast<std::uintptr_t>(view->data());
        if (a < b ? b - a < target.size() : a - b < sizeof(T)) return false;
        std::memcpy(&value, view->data(), sizeof(T));
        return true;
    }
};

template<class State>
struct Frame : native_render_table::Access<State> {
    using Base = native_render_table::Access<State>;
    using Base::Base;
    using Base::s; using Base::gp; using Base::flags;
    using Base::at; using Base::read; using Base::store;
    using Base::push; using Base::pop; using Base::finish;

    bool allowed(Word first, Word last) {
        return !reference() && !s.observe && (!s.services.instruction || s.instruction_cursor) &&
               this->admitted(first, last);
    }
    bool object_type() {
        if (!allowed(0xa9be0, 0xa9be5)) return false;
        gp[eax] = 19;
        finish(0xa9be5);
        return true;
    }

    // Callback used by the existing quicksort and short sort. The order
    // is signed, strictly greater. The high half of ECX belongs to the
    // first row's byte offset, while EAX retains its high three bytes.
    bool compare_portals() {
        if (!allowed(0x176240, 0x17626b)) return false;
        const auto *p = Provider::current;
        const Word sp = gp[esp];
        if (p && p->publish && sp >= 4 && std::endian::native == std::endian::little) {
            PortalKeys args;
            std::uint16_t left, right;
            const bool ordinary = [&] {
                Destination save(s.memory, sp - 4, 4);
                return save.copy(sp, args) &&
                       save.copy(args.portals + portal_keys + args.first * Word(sizeof(Portal)), left) &&
                       save.copy(args.portals + portal_keys + args.second * Word(sizeof(Portal)), right);
            }();
            const std::array write{Field{0x17625a, 0, 4, gp[ebx]}};
            if (ordinary && p->publish(p->context, s, sp - 4, write)) {
                gp[ecx] = (args.first * Word(sizeof(Portal)) & ~0xffffu) | left;
                gp[edx] = args.second * Word(sizeof(Portal));
                flags.minus(left, right, 2);
                gp[eax] = (args.portals & ~255u) | Word(!flags.zf && flags.sf == flags.of);
                gp[esp] += sizeof(PortalKeys);
                at(0x17626b);
                return true;
            }
        }
        gp[ecx] = read(0x176240, sp + 4);
        gp[edx] = read(0x176244, sp + 8);
        gp[ecx] = flags.product(gp[ecx], sizeof(Portal));
        gp[eax] = read(0x17624b, sp + 12);
        gp[edx] = flags.product(gp[edx], sizeof(Portal));
        s.set(ecx, read(0x176252, gp[eax] + portal_keys + gp[ecx], 2), 2);
        push(0x17625a, gp[ebx]);
        gp[ebx] = flags.logic(0, 4);
        flags.minus(gp[ecx] & 0xffff, read(0x17625d, gp[eax] + portal_keys + gp[edx], 2), 2);
        gp[ebx] = !flags.zf && flags.sf == flags.of;
        s.set(eax, gp[ebx], 1);
        gp[ebx] = pop(0x17626a);
        finish(0x17626b, 12);
        return true;
    }

    // The three vector products accumulate from Z to X. Subtracting
    // from +0 preserves the source's signed-zero and NaN behavior.
    static void depth(__m128 *x, Vector pos, Camera view) {
        x[0] = ordered_difference_ss(scalar(pos.x), scalar(view.position.x));
        x[1] = ordered_difference_ss(scalar(pos.y), scalar(view.position.y));
        x[2] = ordered_difference_ss(scalar(pos.z), scalar(view.position.z));
        x[3] = ordered_mul_ss(scalar(view.forward.z), x[2]);
        x[2] = ordered_mul_ss(scalar(view.forward.y), x[1]);
        x[1] = ordered_mul_ss(scalar(view.forward.x), x[0]);
        x[3] = ordered_sum_ss(ordered_sum_ss(x[3], x[2]), x[1]);
        x[0] = ordered_difference_ss(_mm_setzero_ps(), x[3]);
    }

    bool submit_checked() {
        const auto *p = Provider::current;
        if (!p || !p->publish || std::endian::native != std::endian::little ||
            (_mm_getcsr() & 0x1f80u) != 0x1f80u) return false;
        const Word base = gp[eax];
        Attachment args;
        Vector position, forward, up, color;
        Camera view;
        const bool ordinary = [&] {
            Destination row(s.memory, base, sizeof(LightVolume));
            return row.copy(gp[esp], args) && row.copy(gp[ecx], position) && row.copy(args.forward, forward) &&
                   row.copy(gp[esi], up) && row.copy(gp[edx], color) && row.copy(camera, view);
        }();
        if (!ordinary) return false;
        const unsigned mxcsr = _mm_getcsr();
        __m128 x[4];
        depth(x, position, view);
        // Keep every store, including the model's scale preceding up.z.
        // Fields +0xc..+0x1f retain all bytes after the initial clear.
        const std::array stores{
            Field{0x4287c, 0x24, 4, args.object}, Field{0x42883, 0x28, 4, args.definition},
            Field{0x4288d, 0x2c, 4, position.x}, Field{0x42892, 0x30, 4, position.y},
            Field{0x42898, 0x34, 4, position.z}, Field{0x428a6, 0x38, 4, forward.x},
            Field{0x428ab, 0x3c, 4, forward.y}, Field{0x428b1, 0x40, 4, forward.z},
            Field{0x428b9, 0x44, 4, up.x}, Field{0x428be, 0x48, 4, up.y},
            Field{0x428c4, 0x50, 4, bits(s.xmm[0])}, Field{0x428cf, 0x4c, 4, up.z},
            Field{0x428d2, 0x54, 4, args.scale}, Field{0x428dc, 0x58, 4, color.x},
            Field{0x428e1, 0x5c, 4, color.y}, Field{0x428e7, 0x60, 4, color.z},
            Field{0x42910, 0, 4, 3}, Field{0x42916, 8, 4, 0},
            Field{0x4291d, 0x20, 4, draw_light_volume}, Field{0x42957, 4, 4, bits(x[0])},
            Field{0x42961, 0x64, 4, position.x}, Field{0x42966, 0x68, 4, position.y},
            Field{0x4296d, 0x6c, 4, position.z}};
        if (!p->publish(p->context, s, base, stores)) {
            _mm_setcsr(mxcsr);
            return false;
        }
        std::memcpy(s.xmm, x, sizeof x);
        gp[eax] = flags.plus(base, offsetof(LightVolume, center), 4);
        gp[ecx] = position.z;
        gp[edx] = position.y;
        gp[edi] = args.saved_dest;
        gp[esi] = args.saved_source;
        gp[ebx] = args.saved_base;
        gp[ebp] = args.saved_frame;
        gp[esp] += sizeof(Attachment);
        at(0x42973);
        return true;
    }

    // A device adapter, protected destination or alias requires the
    // ordered component copies. Even the late center reads see earlier
    // writes into the same backing. Keep each fault's live registers.
    void submit_ordered() {
        const Word base = gp[eax];
        auto &x = s.xmm;
        gp[edi] = read(0x42878, gp[esp] + 0x14);
        store(0x4287c, base + 0x24, gp[edi]);
        gp[edi] = read(0x4287f, gp[esp] + 0x18);
        store(0x42883, base + 0x28, gp[edi]);
        gp[edi] = base + 0x2c;
        gp[ebx] = gp[ecx];
        gp[ebp] = read(0x4288b, gp[ebx]);
        store(0x4288d, gp[edi], gp[ebp]);
        gp[ebp] = read(0x4288f, gp[ebx] + 4);
        store(0x42892, gp[edi] + 4, gp[ebp]);
        gp[ebx] = read(0x42895, gp[ebx] + 8);
        store(0x42898, gp[edi] + 8, gp[ebx]);
        gp[edi] = base + 0x38;
        gp[ebx] = gp[edi];
        gp[edi] = read(0x428a0, gp[esp] + 0x1c);
        gp[ebp] = read(0x428a4, gp[edi]);
        store(0x428a6, gp[ebx], gp[ebp]);
        gp[ebp] = read(0x428a8, gp[edi] + 4);
        store(0x428ab, gp[ebx] + 4, gp[ebp]);
        gp[edi] = read(0x428ae, gp[edi] + 8);
        store(0x428b1, gp[ebx] + 8, gp[edi]);
        gp[ebx] = read(0x428b4, gp[esi]);
        gp[edi] = base + 0x44;
        store(0x428b9, gp[edi], gp[ebx]);
        gp[ebx] = read(0x428bb, gp[esi] + 4);
        store(0x428be, gp[edi] + 4, gp[ebx]);
        gp[esi] = read(0x428c1, gp[esi] + 8);
        store(0x428c4, base + 0x50, bits(x[0]));
        x[0] = scalar(read(0x428c9, gp[esp] + 0x20));
        store(0x428cf, gp[edi] + 8, gp[esi]);
        store(0x428d2, base + 0x54, bits(x[0]));
        gp[edi] = read(0x428d7, gp[edx]);
        gp[esi] = base + 0x58;
        store(0x428dc, gp[esi], gp[edi]);
        gp[edi] = read(0x428de, gp[edx] + 4);
        store(0x428e1, gp[esi] + 4, gp[edi]);
        gp[edx] = read(0x428e4, gp[edx] + 8);
        store(0x428e7, gp[esi] + 8, gp[edx]);
        constexpr Word pos[]{0x428ea, 0x428f6, 0x42903}, origin[]{0x428ee, 0x428fb, 0x42908};
        for (Word i = 0; i < 3; ++i) {
            x[i] = scalar(read(pos[i], gp[ecx] + 4 * i));
            x[i] = ordered_difference_ss(x[i], scalar(read(origin[i], camera + 4 * i)));
        }
        store(0x42910, base, 3);
        store(0x42916, base + 8, 0);
        store(0x4291d, base + 0x20, draw_light_volume);
        x[3] = ordered_mul_ss(scalar(read(0x42924, camera + 20)), x[2]);
        x[2] = ordered_mul_ss(scalar(read(0x42930, camera + 16)), x[1]);
        x[1] = ordered_mul_ss(scalar(read(0x4293c, camera + 12)), x[0]);
        x[3] = ordered_sum_ss(ordered_sum_ss(x[3], x[2]), x[1]);
        x[0] = ordered_difference_ss(_mm_setzero_ps(), x[3]);
        store(0x42957, base + 4, bits(x[0]));
        gp[edx] = read(0x4295c, gp[ecx]);
        gp[eax] = flags.plus(base, offsetof(LightVolume, center), 4);
        store(0x42961, gp[eax], gp[edx]);
        gp[edx] = read(0x42963, gp[ecx] + 4);
        store(0x42966, gp[eax] + 4, gp[edx]);
        gp[ecx] = read(0x42969, gp[ecx] + 8);
        gp[ebp] = pop(0x4296c);
        store(0x4296d, gp[eax] + 8, gp[ecx]);
        gp[ebx] = pop(0x42970);
    }

    bool submit() {
        if (!allowed(0x42840, 0x42988)) return false;
        push(0x42840, gp[esi]);
        push(0x42841, gp[edi]);
        gp[edi] = read(0x42842, count);
        flags.minus(gp[edi], capacity, 4);
        gp[esi] = gp[eax];
        if (flags.sf == flags.of) {
            s.set(eax, read(0x42976, overflow, 1), 1);
            flags.logic(gp[eax] & 255, 1);
            if (!flags.zf) {
                gp[edi] = pop(0x4297f);
                store(0x42980, overflow, 0, 1);
                gp[esi] = pop(0x42987);
                finish(0x42988, 16);
                return true;
            }
        } else {
            gp[eax] = gp[edi];
            push(0x42858, gp[ebx]);
            gp[eax] = flags.product(gp[eax], sizeof(LightVolume));
            push(0x4285c, gp[ebp]);
            gp[ebp] = read(0x4285d, volumes);
            store(0x42863, gp[eax] + gp[ebp], 0);
            store(0x4286a, gp[eax] + gp[ebp] + 12, 0, 1);
            gp[eax] = flags.plus(gp[eax], gp[ebp], 4);
            gp[edi] = flags.increment(gp[edi], 4, false);
            store(0x42872, count, gp[edi]);
            if (submit_checked()) return true;
            submit_ordered();
        }
        gp[edi] = pop(0x42971);
        gp[esi] = pop(0x42972);
        finish(0x42973, 16);
        return true;
    }
};
} // namespace halo2::native_frame_volume
