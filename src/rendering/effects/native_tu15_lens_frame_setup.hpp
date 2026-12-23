#pragma once

// TU1.5 Lens Draw. These setup calls can run with a live device, a cursor,
// or full instruction and store observers. Never keep a view across a call
// or a store. The 13756 world-pass owner and active 1FD1D curve keep their
// exact original entry state.
#include "physics/runtime/native_tu15_census_admission.hpp"
#include "rendering/effects/native_tu15_lens_pass_plan.hpp"
#include "rendering/effects/native_tu15_lens_draw_packet_publication.hpp"
#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>

namespace halo2::native_lens_frame_setup {
using namespace native_object_tick_detail::boundary;
using physics_world_runtime_detail::WorldState;
using physics_step_detail::r;
using physics_step_detail::w;
using Word = std::uint32_t;

struct Viewport {
    std::int16_t top, left, bottom, right;
};
struct DeviceState {
    Word type, reserved, value;
};
struct Curve {
    std::uint8_t enabled;
    std::byte padding[3];
    float weight, second, third;
};
static_assert(sizeof(Viewport) == 8 && offsetof(Viewport, right) == 6);
static_assert(sizeof(DeviceState) == 12 && offsetof(DeviceState, value) == 8);
static_assert(sizeof(Curve) == 16 && offsetof(Curve, weight) == 4);

constexpr Word device = 0x411568, mode = 0x4920b8, viewport = 0x491e68;
constexpr Word mask_base = 0x492398, effect = 0x515ec0;
constexpr Word world_pass = 0x2bcb0, handoff = 0x13756;
constexpr Word reference = 0, complete = 1;

inline bool enabled(const WorldState &s) {
    static const bool disabled = [] {
        const auto *value = std::getenv("HALO2_REFERENCE_LENS_FRAME_SETUP");
        return value && *value;
    }();
    return !disabled && s.image == SourcePhysicsContactImage::TitleUpdate15;
}

// Only the diagnostic census can suppress full callback delivery. The
// instruction helper rechecks the current callable and both trace flags,
// including after returning from a child or committing an observed store.
struct Frame {
    WorldState &s;
    const bool report;

    Frame(WorldState &state, Word first, Word last)
        : s(state), report(!native_census_detail::uncursored(state, first, last) ||
                          native_census_detail::count_native_reports()) {}
    template<Word Pc> void before() const {
        if (report) native_lens_draw_packet_publication::instruction<Pc>(s);
    }
    template<Word Pc> Word global(Word address, unsigned width = 4) const {
        before<Pc>();
        return r(s.memory, address, width);
    }
    template<Word Pc> void push(Word literal) const {
        before<Pc>();
        s.push(Pc, literal);
    }
    template<Word Pc, unsigned Register> void push_register() const {
        before<Pc>();
        s.push(Pc, s.gp[Register]);
    }
    template<Word Pc, class Child> void invoke(Child &child) const {
        push<Pc>(Pc + 5);
        child();
    }
    template<Word Pc, class Dispatch> void external(Dispatch &dispatch, Word target) const {
        push<Pc>(Pc + 5);
        dispatch(target, Pc);
    }
    template<Word Pc> void finish() const {
        before<Pc>();
        s.pop();
    }

    // Borrow only for an uninterrupted sequence of ordinary source reads.
    // Active traces and arbitrary services keep individual ordered accesses.
    const std::byte *view(Word address, std::size_t size) const {
        if (report && s.services.instruction) {
            const auto *p = s.live_instruction_cursor();
            if (!p || !WorldState::has_literal_service_sites(*p) ||
                (p->first_trace && *p->first_trace) || (p->second_trace && *p->second_trace))
                return nullptr;
        }
        if (const auto *page = s.memory.direct_page(address, size))
            return page->bytes + (address & 4095u);
        const auto region = s.memory.try_read_view(address, size);
        return region && region->size() == size ? region->data() : nullptr;
    }
};

template<Word Base, unsigned Size> struct Fields {
    const Frame &frame;
    const std::byte *bytes;
    explicit Fields(const Frame &f) : frame(f), bytes(f.view(Base, Size)) {}
    template<Word Pc, unsigned Offset, unsigned Width = 4> Word read() const {
        static_assert(Offset + Width <= Size && Width <= sizeof(Word));
        frame.before<Pc>();
        if (!bytes) return r(frame.s.memory, Base + Offset, Width);
        Word value{};
        std::memcpy(&value, bytes + Offset, Width);
        return value;
    }
};

// 16AA0. Modes five through seven use the special path. A positive
// result still exposes the flags of the comparison against seven.
inline bool special_mode(WorldState &s) {
    if (!enabled(s)) return false;
    const Frame frame(s, 0x16aa0, 0x16ab7);
    auto &value = s.gp[eax];
    value = frame.global<0x16aa0>(mode);
    frame.before<0x16aa5>();
    s.flags.minus(value, 5, 4);
    frame.before<0x16aa8>();
    if (s.flags.sf == s.flags.of) {
        frame.before<0x16aaa>();
        s.flags.minus(value, 7, 4);
        frame.before<0x16aad>();
        if (s.flags.zf || s.flags.sf != s.flags.of) {
            frame.before<0x16aaf>();
            value = 1;
            frame.finish<0x16ab4>();
            return true;
        }
    }
    frame.before<0x16ab5>();
    value = s.flags.logic(0, 4);
    frame.finish<0x16ab7>();
    return true;
}

// 226F0. A full 640x480 viewport with at most one view. Stop before
// accessing later fields on the first mismatch, including split rows.
inline bool full_viewport(WorldState &s) {
    if (!enabled(s)) return false;
    const Frame frame(s, 0x226f0, 0x22727);
    frame.before<0x226f0>();
    set_low_byte(s.gp[eax], s.flags.logic(0, 1));
    const bool full = [&] {
        const Fields<viewport, sizeof(Viewport)> bounds(frame);
        s.flags.minus(bounds.read<0x226f2, offsetof(Viewport, left), 2>(), 0, 2);
        frame.before<0x226fa>();
        if (!s.flags.zf) return false;
        s.flags.minus(bounds.read<0x226fc, offsetof(Viewport, top), 2>(), 0, 2);
        frame.before<0x22704>();
        if (!s.flags.zf) return false;
        s.flags.minus(bounds.read<0x22706, offsetof(Viewport, right), 2>(), 640, 2);
        frame.before<0x2270f>();
        if (!s.flags.zf) return false;
        s.flags.minus(bounds.read<0x22711, offsetof(Viewport, bottom), 2>(), 480, 2);
        frame.before<0x2271a>();
        return s.flags.zf;
    }();
    if (full) {
        s.flags.minus(frame.global<0x2271c>(0x4c686c), 1, 4);
        frame.before<0x22723>();
        if (s.flags.zf || s.flags.sf != s.flags.of) {
            frame.before<0x22725>();
            set_low_byte(s.gp[eax], 1);
        }
    }
    frame.finish<0x22727>();
    return true;
}

// 1BDD0. The first three destination masks are read before the first
// publication. Other masks and their sources may change at each write.
inline bool merge_masks(WorldState &s) {
    if (!enabled(s)) return false;
    const Frame frame(s, 0x1bdd0, 0x1be2e);
    auto &a = s.gp[eax], &b = s.gp[ecx], &c = s.gp[edx];
    a = frame.global<0x1bdd0>(0x491894);
    {
        const Fields<mask_base, 12> masks(frame);
        b = masks.read<0x1bdd5, 0>();
        c = masks.read<0x1bddb, 4>();
        frame.before<0x1bde1>();
        b = s.flags.logic(b | a, 4);
        a = masks.read<0x1bde3, 8>();
    }
    frame.before<0x1bde8>();
    w(s.memory, s.observe, 0x1bde8, mask_base, 4, b);
    b = frame.global<0x1bdee>(0x491898);
    frame.before<0x1bdf4>();
    c = s.flags.logic(c | b, 4);
    b = frame.global<0x1bdf6>(mask_base + 12);
    frame.before<0x1bdfc>();
    w(s.memory, s.observe, 0x1bdfc, mask_base + 4, 4, c);
    c = frame.global<0x1be02>(0x4918c4);
    frame.before<0x1be08>();
    a = s.flags.logic(a | c, 4);
    frame.before<0x1be0a>();
    w(s.memory, s.observe, 0x1be0a, mask_base + 8, 4, a);
    a = frame.global<0x1be0f>(0x4918c8);
    frame.before<0x1be14>();
    b = s.flags.logic(b | a, 4);
    a = frame.global<0x1be16>(mask_base + 16);
    frame.before<0x1be1b>();
    w(s.memory, s.observe, 0x1be1b, mask_base + 12, 4, b);
    b = frame.global<0x1be21>(0x491878);
    frame.before<0x1be27>();
    a = s.flags.logic(a | b, 4);
    frame.before<0x1be29>();
    w(s.memory, s.observe, 0x1be29, mask_base + 16, 4, a);
    frame.finish<0x1be2e>();
    return true;
}

// 1CCD0. Nonzero input builds a device descriptor in place. Both inputs
// call the existing state owner, retaining its high EAX bytes on return.
template<class Bind>
bool bind_state(WorldState &s, Bind bind) {
    if (!enabled(s)) return false;
    const Frame frame(s, 0x1ccd0, 0x1cd07);
    auto &g = s.gp;
    frame.before<0x1ccd0>();
    s.flags.logic(g[edx], 4);
    g[ecx] = frame.global<0x1ccd2>(device);
    frame.before<0x1ccd8>();
    if (s.flags.zf) {
        frame.before<0x1ccfe>();
        g[eax] = s.flags.logic(0, 4);
        frame.invoke<0x1cd00>(bind);
        frame.before<0x1cd05>();
        set_low_byte(g[eax], 1);
        frame.finish<0x1cd07>();
    } else {
        frame.before<0x1ccda>();
        g[eax] = g[ecx] + 0x924;
        frame.before<0x1cce0>();
        w(s.memory, s.observe, 0x1cce0, g[eax], 4, 1);
        frame.before<0x1cce6>();
        w(s.memory, s.observe, 0x1cce6, g[ecx] + 0x924 + offsetof(DeviceState, reserved), 4, 0);
        frame.before<0x1ccf0>();
        w(s.memory, s.observe, 0x1ccf0, g[ecx] + 0x924 + offsetof(DeviceState, value), 4, g[edx]);
        frame.invoke<0x1ccf6>(bind);
        frame.before<0x1ccfb>();
        set_low_byte(g[eax], 1);
        frame.finish<0x1ccfd>();
    }
    return true;
}

// 1FD00. The saved ECX slot doubles as the active curve's scratch float.
// Leave it in place for that continuation and never replay the prefix.
inline Word begin_curve(WorldState &s) {
    if (!enabled(s)) return reference;
    const Frame frame(s, 0x1fd00, 0x2048e);
    auto &g = s.gp;
    frame.push_register<0x1fd00, ecx>();
    g[edx] = frame.global<0x1fd01>(effect);
    frame.before<0x1fd07>();
    s.flags.logic(g[edx], 4);
    frame.before<0x1fd09>();
    if (!s.flags.zf) {
        frame.before<0x1fd0f>();
        set_low_byte(g[ecx], r(s.memory, g[edx] + 0xac, 1));
        frame.before<0x1fd15>();
        s.flags.logic(low_byte(g[ecx]), 1);
        frame.before<0x1fd17>();
        if (!s.flags.zf) return 0x1fd1d;
    }
    frame.before<0x2048d>();
    g[ecx] = s.pop();
    frame.finish<0x2048e>();
    return complete;
}

template<class CheckViewport>
void setup_options(const Frame &frame, CheckViewport &check_viewport) {
    auto &s = frame.s;
    auto &g = s.gp;
    frame.before<0x13697>();
    s.flags.logic(low_byte(g[ebx]), 1);
    g[eax] = frame.global<0x13699>(mode);
    frame.before<0x1369e>();
    bool clear = !s.flags.zf;
    if (!clear) {
        frame.before<0x136a0>();
        s.flags.minus(g[eax], 6, 4);
        frame.before<0x136a3>();
        clear = s.flags.zf;
    }
    bool allow_viewport = true;
    if (clear) {
        frame.before<0x136ac>();
        s.flags.logic(low_byte(g[ebx]), 1);
        frame.before<0x136ae>();
        w(s.memory, s.observe, 0x136ae, g[esp] + 16, 1, 0);
        frame.before<0x136b3>();
        allow_viewport = s.flags.zf;
    } else {
        frame.before<0x136a5>();
        w(s.memory, s.observe, 0x136a5, g[esp] + 16, 1, 1);
        frame.before<0x136aa>();
    }
    if (allow_viewport) {
        frame.before<0x136b5>();
        s.flags.minus(g[eax], 7, 4);
        frame.before<0x136b8>();
        if (!s.flags.zf) {
            frame.invoke<0x136ba>(check_viewport);
            frame.before<0x136bf>();
            s.flags.logic(low_byte(g[eax]), 1);
            // This provisional one is observable even when the test failed.
            frame.before<0x136c1>();
            w(s.memory, s.observe, 0x136c1, g[esp] + 12, 1, 1);
            frame.before<0x136c6>();
            if (!s.flags.zf) return;
        }
    }
    frame.before<0x136c8>();
    w(s.memory, s.observe, 0x136c8, g[esp] + 12, 1, 0);
}

template<class CheckViewport, class Special, class CheckPass>
bool additional_pass(const Frame &frame, CheckViewport &check_viewport, Special &special, CheckPass &check_pass) {
    auto &s = frame.s;
    auto &g = s.gp;
    frame.invoke<0x136cd>(special);
    frame.before<0x136d2>();
    s.flags.logic(low_byte(g[eax]), 1);
    frame.before<0x136d4>();
    s.xmm[0] = _mm_setzero_ps();
    frame.before<0x136d7>();
    if (!s.flags.zf) return false;
    frame.before<0x136d9>();
    s.flags.logic(low_byte(g[ebx]), 1);
    frame.before<0x136db>();
    if (!s.flags.zf) return false;
    frame.before<0x136dd>();
    s.flags.logic(g[esi], 4);
    frame.before<0x136df>();
    if (s.flags.zf) return false;
    frame.before<0x136e1>();
    set_low_byte(g[eax], r(s.memory, g[esi] + 0x3c + offsetof(Curve, enabled), 1));
    frame.before<0x136e4>();
    s.flags.logic(low_byte(g[eax]), 1);
    frame.before<0x136e6>();
    if (s.flags.zf) return false;
    frame.before<0x136e8>();
    s.xmm[1] = _mm_set_ss(std::bit_cast<float>(r(s.memory, g[esi] + 0x3c + offsetof(Curve, weight))));
    frame.before<0x136ed>();
    s.flags.scalar_compare(s.xmm[1], s.xmm[0], false);
    frame.before<0x136f0>();
    if (s.flags.cf || s.flags.zf) return false;
    frame.invoke<0x136f2>(check_viewport);
    frame.before<0x136f7>();
    s.flags.logic(low_byte(g[eax]), 1);
    frame.before<0x136f9>();
    if (s.flags.zf) return false;
    frame.before<0x136fb>();
    g[eax] = 0x12;
    frame.invoke<0x13700>(check_pass);
    frame.before<0x13705>();
    s.flags.logic(low_byte(g[eax]), 1);
    frame.before<0x13707>();
    return !s.flags.zf;
}

template<Word Restore, Word Finish>
void restore(const Frame &frame) {
    auto &s = frame.s;
    frame.before<Restore>();
    s.gp[edi] = s.pop();
    frame.before<Restore + 1>();
    s.gp[esi] = s.pop();
    frame.before<Restore + 2>();
    s.gp[esp] = s.flags.plus(s.gp[esp], 12, 4);
    frame.finish<Finish>();
}

template<class Dispatch>
bool draw_pair(const Frame &frame, Dispatch &dispatch) {
    auto &s = frame.s;
    auto &g = s.gp;
    frame.before<0x13709>();
    g[edi] = r(s.memory, g[esp] + 12);
    frame.push<0x1370d>(1);
    frame.push<0x1370f>(1);
    frame.push_register<0x13711, edi>();
    frame.push<0x13712>(0);
    frame.push<0x13714>(1);
    frame.push<0x13716>(1);
    frame.before<0x13718>();
    s.xmm[0] = s.xmm[1];
    frame.push<0x1371b>(0x13720);
    if (native_lens_frame_draw::Plan::stop<0x1371b>(s, {1, 1, 0, g[edi], 1, 1})) return false;
    dispatch(world_pass, 0x1371b);

    frame.push<0x13720>(2);
    frame.push<0x13722>(2);
    frame.push_register<0x13724, edi>();
    frame.push<0x13725>(0);
    frame.push<0x13727>(1);
    frame.before<0x13729>();
    w(s.memory, s.observe, 0x13729, 0x4cd3a0, 4, 0x556e18);
    frame.before<0x13733>();
    s.xmm[0] = _mm_set_ss(std::bit_cast<float>(r(s.memory, g[esi] + 0x3c + offsetof(Curve, weight))));
    frame.push<0x13738>(1);
    frame.external<0x1373a>(dispatch, world_pass);

    // Each pass may have changed the curve. Preserve the x, z, y load order.
    frame.before<0x1373f>();
    g[eax] = r(s.memory, g[esi] + 0x3c + offsetof(Curve, weight));
    frame.before<0x13742>();
    g[ecx] = r(s.memory, g[esi] + 0x3c + offsetof(Curve, third));
    frame.before<0x13745>();
    g[edx] = r(s.memory, g[esi] + 0x3c + offsetof(Curve, second));
    frame.push_register<0x13748, eax>();
    frame.push_register<0x13749, ecx>();
    frame.push_register<0x1374a, edx>();
    frame.external<0x1374b>(dispatch, 0x21a60);
    return true;
}

// 13660. The normal single pass rejoins its existing native owner at 13756.
// Pass type two has fixed zero-weight arguments. The remaining branch draws
// two weighted passes and publishes the resulting three curve components.
template<class Merge, class Begin, class CheckViewport, class Special, class CheckPass, class Dispatch>
Word prepare(WorldState &s, Merge merge, Begin begin, CheckViewport check_viewport,
             Special special, CheckPass check_pass, Dispatch dispatch) {
    if (!enabled(s)) return reference;
    const Frame frame(s, 0x13660, 0x13755);
    auto &g = s.gp;
    frame.before<0x13660>();
    g[esp] = s.flags.minus(g[esp], 12, 4);
    frame.push_register<0x13663, esi>();
    frame.push_register<0x13664, edi>();
    frame.invoke<0x13665>(merge);
    frame.before<0x1366a>();
    g[eax] = s.flags.logic(0, 4);
    frame.invoke<0x1366c>(begin);
    s.flags.minus(frame.global<0x13671>(0x491e22, 2), 2, 2);
    frame.before<0x13679>();
    g[esi] = g[eax];
    frame.before<0x1367b>();
    if (s.flags.zf) {
        frame.before<0x1367d>();
        s.xmm[0] = _mm_setzero_ps();
        frame.push<0x13680>(0);
        frame.push<0x13682>(0);
        frame.push<0x13684>(0);
        frame.push<0x13686>(0);
        frame.push<0x13688>(1);
        frame.push<0x1368a>(1);
        frame.push<0x1368c>(0x13691);
        if (native_lens_frame_draw::Plan::stop<0x1368c>(s, {1, 1, 0, 0, 0, 0})) return complete;
        dispatch(world_pass, 0x1368c);
        restore<0x13691, 0x13696>(frame);
        return complete;
    }
    setup_options(frame, check_viewport);
    if (!additional_pass(frame, check_viewport, special, check_pass)) return handoff;
    if (!draw_pair(frame, dispatch)) return complete;
    restore<0x13750, 0x13755>(frame);
    return complete;
}
} // namespace halo2::native_lens_frame_setup
