#pragma once

// TU1.5 LiveSupport body callbacks and animation lookups. All row views
// end before a write or call. Child code can replace data, switch tracing
// on or rebind an instruction service at any return.
#include "physics/runtime/native_tu15_move_queries.hpp"
#include "physics/runtime/native_tu15_frame_fixed_queries.hpp"
#include "physics/runtime/native_tu15_frame_pair_cache.hpp"
#include "physics/runtime/native_tu15_update_vehicle_ground.hpp"

namespace halo2::native_update_motion {
using Word = std::uint32_t;
using enum native_object_tick_detail::boundary::Register;
using native_move_queries::Fields;
using native_move_queries::mul_ss;
using native_move_queries::add_ss;
namespace tick = native_object_tick_detail;
namespace fp = physics_step_detail;
constexpr Word none = 0xffffffff, inherited = 0x7000101;

struct Animation {
    std::byte channels[0x68];
    Word graph;
    std::uint16_t reserved, flags;
    Word mode, first, second;
    Word padding;
    Word weight;
};
struct BodyEntry {
    std::byte prefix[0x40];
    Word body;
    std::byte padding[0x1c];
};
struct ListenerList {
    std::byte prefix[0x08];
    Word owner;
    std::byte context[0x48];
    Word type;
    std::byte reserved[0x68];
    Word listeners, count;
};
static_assert(offsetof(Animation, weight) == 0x80 && sizeof(BodyEntry) == 0x60 &&
              offsetof(ListenerList, listeners) == 0xc0 && offsetof(ListenerList, type) == 0x54);

struct Owner { Word last; const char *label; };
constexpr Owner owner(Word entry) {
    switch (entry) {
    case 0x315990: return {0x3159ee, "Body listeners"};
    case 0x1d8eb0: return {0x1d8ecd, "Motion kind"};
    case 0x1d5b50: return {0x1d5dab, "Animation weights"};
    case 0x1d3c20: return {0x1d3c77, "Alternate animation key"};
    case 0x1d3c80: return {0x1d3d2a, "Primary animation key"};
    case 0x1d3d80: return {0x1d3df2, "Animation key pair"};
    case 0x1d4450: return {0x1d4507, "Movement variants"};
    case 0xd3150: return {0xd3254, "Attachment transitions"};
    case 0x116720: return {0x116781, "Active animation"};
    case 0xea8d0: return {0xea96d, "Timed animation"};
    case 0xf8850: return {0xf8bc6, "Vehicle surface effects"};
    default: return {};
    }
}
template<Word Entry, class State>
bool admitted(const State &s, Word *&cursor) {
    constexpr auto last = owner(Entry).last;
    static_assert(last);
    cursor = nullptr;
    if (s.active_mmx || s.image != SourcePhysicsContactImage::TitleUpdate15 ||
        std::endian::native != std::endian::little) return false;
    if (!s.services.instruction) return !s.observe;
    if (!s.instruction_cursor) return native_census_detail::uncursored(s, Entry, last);
    const auto *policy = s.live_instruction_cursor();
    return policy && State::has_literal_service_sites(*policy) && tick::admitted(s, Entry, last, cursor, false);
}

enum Outcome : unsigned {
    empty, visited, kind_six, other_kind, skipped, clear, blended, nonpositive,
    missing, selected, failed, alternate, primary, default_key, movement,
    idle, changed, detached, immediate, delayed, cancelled
};
template<Word Entry, class State>
struct Frame : native_move_queries::Frame<State> {
    using Base = native_move_queries::Frame<State>;
    using Base::Base;
    using Base::s;
    using Base::gp;
    using Base::flags;
    using Base::cursor;
    using Base::read;
    using Base::field;
    using Base::store;
    using Base::scalar;
    using Base::write_scalar;
    using Base::push;
    using Base::pop;
    using Base::reached;
    template<class Child>
    void call(Word pc, Word target, Child child, Word length = 5) {
        push(pc, pc + length);
        this->enter(target, child);
        if (!admitted<Entry>(s, cursor)) throw native_move_queries::Resume{pc + length};
    }
    template<class Route>
    void routed(Word pc, Word target, Route route, Word length = 5) {
        call(pc, target, [&](State &v) { route(v, target, pc); }, length);
    }
    Word take(Word pc) {
        const auto value = read(pc, gp[esp]);
        gp[esp] += 4;
        return value;
    }
    void leave(Word pc, Word arguments) {
        take(pc);
        gp[esp] += arguments;
    }
    void test(Word value) { flags.logic(value, 4); }
    bool greater() const { return !flags.cf && !flags.zf; }
    // 315990 walks backwards. The first callback can replace the listener
    // in its slot, the second can replace the entire list on the owner.
    template<class Route> void listeners(Route route) {
        push(0x315990, gp[ecx]);
        push(0x315991, gp[ebx]);
        push(0x315992, gp[ebp]);
        push(0x315993, gp[edi]);
        gp[edi] = gp[ecx];
        gp[eax] = read(0x315996, gp[edi] + offsetof(ListenerList, owner));
        gp[ebp] = read(0x315999, gp[eax] + 0xcc);
        gp[ebx] = read(0x31599f, gp[edi] + offsetof(ListenerList, count));
        gp[ebx] = flags.increment(gp[ebx], 4, true);
        gp[ecx] = read(0x3159a6, gp[ebp]);
        store(0x3159a9, gp[esp] + 12, gp[ecx]);
        if (!flags.sf) {
            reached(visited);
            push(0x3159af, gp[esi]);
            do {
                gp[edx] = read(0x3159b0, gp[edi] + offsetof(ListenerList, listeners));
                gp[eax] = read(0x3159b6, gp[edx] + gp[ebx] * 4);
                gp[ecx] = read(0x3159b9, gp[eax]);
                gp[esi] = gp[edx] + gp[ebx] * 4;
                gp[edx] = read(0x3159be, gp[ecx]);
                const Word type = read(0x3159c0, gp[edx] + 0x14);
                static const bool original_activation = native_small_queries_detail::flag("HALO2_REFERENCE_UPDATE_COMMON") ||
                                                        native_small_queries_detail::flag("HALO2_VERIFY_UPDATE_COMMON");
                if ((type == 0xad710 && original_activation) ||
                    !native_frame_pair_cache::shape_type<0x3159c0u>(*this, type))
                    routed(0x3159c0, type, route, 3);
                // Either callback can replace the collector argument or the
                // dispatcher saved at 3159A9. Always reload both in order.
                gp[ecx] = read(0x3159c3, gp[edi] + offsetof(ListenerList, type));
                gp[edx] = read(0x3159c6, gp[esp] + 0x18);
                push(0x3159ca, gp[edx]);
                gp[edx] = read(0x3159cb, gp[esp] + 0x14);
                gp[ecx] = flags.plus(flags.shift(gp[ecx], 5, 4), gp[eax], 4);
                gp[eax] = read(0x3159d4, gp[esi]);
                push(0x3159d6, gp[ebp]);
                push(0x3159d7, gp[eax]);
                gp[eax] = gp[edi] + offsetof(ListenerList, context);
                push(0x3159db, gp[eax]);
                routed(0x3159dc, read(0x3159dc, gp[edx] + 0x218c + gp[ecx] * 4), route, 7);
                gp[esp] = flags.plus(gp[esp], 16, 4);
                gp[ebx] = flags.increment(gp[ebx], 4, true);
            } while (!flags.sf);
            gp[esi] = take(0x3159e9);
        } else reached(empty);
        const Fields saved(s.memory, gp[esp], 20);
        gp[edi] = pop(0x3159ea, saved);
        gp[ebp] = pop(0x3159eb, saved);
        gp[ebx] = pop(0x3159ec, saved);
        gp[ecx] = pop(0x3159ed, saved);
        pop(0x3159ee, saved);
        gp[esp] += 4;
    }

    // 1D8EB0 asks the motion vtable for its kind. Preserve the final
    // carry bit of the Xbox boolean conversion as well as its value.
    template<class Route> void motion_kind(Route route) {
        gp[edx] = read(0x1d8eb0, gp[ecx] + 0x70);
        gp[eax] = flags.shift(3 * gp[eax], 5, 4);
        gp[eax] = read(0x1d8eb9, gp[edx] + gp[eax] + offsetof(BodyEntry, body));
        gp[ecx] = read(0x1d8ebd, gp[eax] + 0x3c);
        gp[edx] = read(0x1d8ec0, gp[ecx]);
        const auto target = read(0x1d8ec2, gp[edx] + 0x18);
        call(0x1d8ec2, target, [&](State &v) {
            if (this->trace || !native_frame_fixed_queries::complete(v, cursor, 0x1d8ec2, target))
                route(v, target, 0x1d8ec2);
        }, 3);
        gp[eax] = flags.minus(gp[eax], 6, 4);
        gp[eax] = flags.minus(0, gp[eax], 4);
        gp[eax] = flags.borrow(gp[eax], gp[eax], 4);
        gp[eax] = flags.increment(gp[eax], 4, false);
        reached(gp[eax] ? kind_six : other_kind);
        leave(0x1d8ecd, 0);
    }

    bool use_default(Word symbol) {
        flags.minus(symbol, inherited, 4);
        if (!flags.zf) flags.minus(symbol, none, 4);
        return flags.zf;
    }
    template<class Lookup> void alternate_key(Lookup lookup) {
        gp[esp] = flags.minus(gp[esp], 40, 4);
        gp[ecx] = flags.logic(none, 4);
        store(0x1d3c26, gp[esp] + 4, none, 2);
        store(0x1d3c2b, gp[esp] + 6, none, 2);
        store(0x1d3c30, gp[esp], none, 2);
        store(0x1d3c34, gp[esp] + 2, none, 2);
        gp[ecx] = gp[esp];
        push(0x1d3c3c, gp[ecx]);
        gp[ecx] = read(0x1d3c3d, gp[esp] + 0x34);
        push(0x1d3c41, 0);
        push(0x1d3c43, gp[edx]);
        gp[edx] = read(0x1d3c44, gp[esp] + 0x38);
        push(0x1d3c48, gp[ecx]);
        gp[ecx] = read(0x1d3c49, gp[eax] + offsetof(Animation, mode));
        push(0x1d3c4c, gp[edx]);
        push(0x1d3c4d, gp[ecx]);
        gp[ecx] = gp[esp] + 0x20;
        gp[edx] = gp[esp] + 0x30;
        call(0x1d3c56, 0x1d46a0, lookup);
        this->test8(gp[eax]);
        const bool ok = !flags.zf;
        reached(ok ? selected : failed);
        auto &result = gp[ok ? eax : edx];
        result = read(ok ? 0x1d3c5f : 0x1d3c6c, gp[esp] + (ok ? 0 : 4));
        store(ok ? 0x1d3c62 : 0x1d3c70, gp[esi], result);
        gp[eax] = gp[esi];
        gp[esp] = flags.plus(gp[esp], 40, 4);
        leave(ok ? 0x1d3c69 : 0x1d3c77, 8);
    }

    // Initialize the request on the source stack. Padding is live and
    // each halfword and byte has its own observable store and preimage.
    void initialize_request() {
        s.xmm[0] = _mm_setzero_ps();
        gp[ecx] = flags.logic(0, 4);
        store(0x1d3ca3, gp[esp] + 8, none);
        store(0x1d3ca7, gp[esp] + 12, none, 2);
        store(0x1d3cac, gp[esp] + 14, none, 2);
        store(0x1d3cb1, gp[esp] + 16, none);
        store(0x1d3cb5, gp[esp] + 22, none, 2);
        store(0x1d3cba, gp[esp] + 20, none, 1);
        store(0x1d3cbe, gp[esp] + 21, none, 1);
        push(0x1d3cc2, 0);
        gp[eax] = gp[esp] + 12;
        store(0x1d3cc7, gp[esp] + 40, 0);
        s.xmm[0] = scalar(0x1d3ccd, 0x46a0d0);
        store(0x1d3cd5, gp[esp] + 28, 0, 1);
        store(0x1d3cd9, gp[esp] + 29, 0, 1);
        store(0x1d3cdd, gp[esp] + 30, 0, 2);
        store(0x1d3ce2, gp[esp] + 32, 0, 2);
        store(0x1d3ce7, gp[esp] + 34, 0, 2);
        gp[ecx] = read(0x1d3cec, gp[esp] + 48);
        push(0x1d3cf0, gp[eax]);
        write_scalar(0x1d3cf1, gp[esp] + 40, s.xmm[0]);
    }
    template<class Request> void primary_key(Request request) {
        gp[esp] = flags.minus(gp[esp], 36, 4);
        push(0x1d3c83, gp[esi]);
        gp[esi] = gp[eax];
        gp[ecx] = read(0x1d3c86, gp[esi] + offsetof(Animation, graph));
        gp[eax] = flags.logic(none, 4);
        flags.minus(gp[ecx], none, 4);
        store(0x1d3c8e, gp[esp] + 4, none, 2);
        store(0x1d3c93, gp[esp] + 6, none, 2);
        if (flags.zf) {
            reached(missing);
            gp[edx] = read(0x1d3d1e, gp[esp] + 4);
            store(0x1d3d22, gp[ebx], gp[edx]);
            gp[eax] = gp[ebx];
            gp[esi] = take(0x1d3d26);
            gp[esp] = flags.plus(gp[esp], 36, 4);
            leave(0x1d3d2a, 4);
            return;
        }
        initialize_request();
        call(0x1d3cf7, 0x1d37d0, request);
        this->test8(gp[eax]);
        const bool ok = !flags.zf;
        reached(ok ? selected : failed);
        auto &result = gp[ok ? eax : ecx];
        result = read(ok ? 0x1d3d00 : 0x1d3d0f, gp[esp] + (ok ? 12 : 4));
        store(ok ? 0x1d3d04 : 0x1d3d13, gp[ebx], result);
        gp[eax] = gp[ebx];
        gp[esi] = take(ok ? 0x1d3d08 : 0x1d3d17);
        gp[esp] = flags.plus(gp[esp], 36, 4);
        leave(ok ? 0x1d3d0c : 0x1d3d1b, 4);
    }

    template<class First, class Second> void key_pair(First first, Second second) {
        push(0x1d3d80, gp[ebp]);
        gp[ebp] = read(0x1d3d81, gp[esp] + 16);
        push(0x1d3d85, gp[esi]);
        gp[esi] = gp[ecx];
        flags.minus(gp[esi], inherited, 4);
        push(0x1d3d8e, gp[edi]);
        gp[edi] = gp[eax];
        if (!flags.zf) flags.minus(gp[esi], none, 4);
        if (flags.zf) {
            gp[eax] = read(0x1d3d98, gp[esp] + 16);
            gp[esi] = read(0x1d3d9c, gp[eax] + offsetof(Animation, first));
        } else gp[eax] = read(0x1d3da1, gp[esp] + 16);
        if (use_default(gp[ebp])) gp[ebp] = read(0x1d3db2, gp[eax] + offsetof(Animation, second));
        push(0x1d3db5, gp[ebx]);
        push(0x1d3db6, gp[esi]);
        gp[edx] = gp[ebp];
        gp[ebx] = gp[esp] + 32;
        call(0x1d3dbd, 0x1d3c80, first);
        gp[eax] = read(0x1d3dc2, gp[eax]);
        gp[ecx] = flags.right(gp[eax], 16, 4, false);
        flags.minus(gp[ecx], none, 2);
        store(0x1d3dcd, gp[esp] + 28, gp[eax]);
        gp[ebx] = take(0x1d3dd1);
        if (flags.zf) {
            reached(alternate);
            gp[eax] = read(0x1d3dd4, gp[esp] + 16);
            push(0x1d3dd8, gp[ebp]);
            push(0x1d3dd9, gp[esi]);
            gp[edx] = gp[edi];
            gp[esi] = gp[esp] + 24;
            call(0x1d3de0, 0x1d3c20, second);
            gp[eax] = read(0x1d3de5, gp[eax]);
        } else reached(primary);
        {
            const Fields results(s.memory, gp[esp], 24);
            gp[ecx] = field(0x1d3de7, results, 20);
            gp[edi] = pop(0x1d3deb, results);
            gp[esi] = pop(0x1d3dec, results);
        }
        store(0x1d3ded, gp[ecx], gp[eax]);
        gp[eax] = gp[ecx];
        const Fields saved(s.memory, gp[esp], 8);
        gp[ebp] = pop(0x1d3df1, saved);
        pop(0x1d3df2, saved);
        gp[esp] += 12;
    }

    template<class Variant> void movement_variant(Variant variant) {
        push(0x1d4450, gp[ecx]);
        gp[ecx] = read(0x1d4451, gp[eax] + offsetof(Animation, graph));
        gp[ecx] = flags.logic(gp[ecx] & 0xffff, 4);
        push(0x1d445a, gp[edi]);
        gp[edi] = read(0x1d445b, 0x4f0414);
        gp[ecx] = flags.shift(gp[ecx], 4, 4);
        gp[ecx] = read(0x1d4464, gp[ecx] + gp[edi] + 8);
        gp[edi] = flags.logic(none, 4);
        const auto index = gp[edx];
        flags.minus(index, 1, 4);
        store(0x1d446e, gp[esp] + 4, none, 2);
        store(0x1d4473, gp[esp] + 6, none, 2);
        gp[edi] = take(0x1d4478);
        if (!flags.zf) {
            test(index);
            if (!flags.zf) flags.minus(index, 2, 4);
        }
        if (index > 2) {
            reached(default_key);
            gp[eax] = read(0x1d44ff, gp[esp]);
            store(0x1d4502, gp[esi], gp[eax]);
            gp[eax] = gp[esi];
            gp[ecx] = take(0x1d4506);
            leave(0x1d4507, 0);
            return;
        }
        reached(movement);
        struct Selection { Word symbol, second, zeros, arguments; };
        constexpr Selection keys[]{
            {0xe000044, 0x1d44ac, 0x1d44a9, 0x1d44af},
            {0xe000045, 0x1d447b, 0x1d447e, 0x1d4484},
            {0xb000046, 0x1d44d5, 0x1d44d8, 0x1d44de},
        };
        const auto key = keys[index];
        if (index) gp[edx] = read(key.second, gp[eax] + offsetof(Animation, second));
        for (Word i = 0; i < 3; ++i) push(key.zeros + i * (index ? 2 : 1), 0);
        if (!index) gp[edx] = read(key.second, gp[eax] + offsetof(Animation, second));
        const Word pc = key.arguments;
        push(pc, gp[edx]);
        {
            const Fields symbols(s.memory, gp[eax] + offsetof(Animation, mode), 8);
            gp[edx] = field(pc + 1, symbols, 4);
            gp[eax] = field(pc + 4, symbols, 0);
        }
        push(pc + 7, gp[edx]);
        push(pc + 8, gp[eax]);
        gp[edx] = gp[esp] + 24;
        push(pc + 13, gp[edx]);
        push(pc + 14, gp[ecx]);
        gp[eax] = key.symbol;
        call(pc + 20, 0x1e3f30, variant);
        gp[eax] = read(pc + 25, gp[eax]);
        store(pc + 27, gp[esi], gp[eax]);
        gp[eax] = gp[esi];
        gp[ecx] = take(pc + 31);
        leave(pc + 32, 0);
    }

    // 1D5B50 distinguishes an inactive object, which leaves the old
    // weight alone, from unavailable animation data, which clears it.
    bool inactive_object() {
        flags.minus(gp[eax], none, 4);
        if (!flags.zf) {
            this->object_table(0x1d5b5b);
            gp[eax] = flags.logic(gp[eax] & 0xffff, 4);
            gp[eax] *= 3;
            gp[eax] = this->body(0x1d5b6c, gp[edx], gp[eax]);
            flags.minus(read(0x1d5b70, gp[eax] + 0xb3, 1), gp[ebx], 1);
            if (greater()) return true;
        }
        flags.logic(read(0x1d5b7c, gp[esi] + offsetof(Animation, flags), 1) & 1, 1);
        return !flags.zf;
    }
    template<class Lookup, class Valid> bool channels(Lookup lookup, Valid valid) {
        flags.minus(read(0x1d5b86, 0x47c1b4, 1), gp[ebx], 1);
        push(0x1d5b8c, gp[ebp]);
        if (flags.zf) return false;
        {
            const Fields channel(s.memory, gp[esi], 8);
            flags.minus(field(0x1d5b93, channel, 0), none, 4);
            if (flags.zf) return false;
            flags.minus(this->template field<2>(0x1d5b9c, channel, 6), none, 2);
            if (flags.zf) return false;
        }
        gp[ecx] = gp[esi];
        call(0x1d5ba9, 0xb8780, lookup);
        flags.minus(gp[eax], gp[ebx], 4);
        if (flags.zf) return false;
        flags.minus(read(0x1d5bb6, gp[eax] + 0x11, 1), gp[ebx], 1);
        if (flags.zf) return false;
        gp[ebp] = gp[esi] + 0x20;
        gp[eax] = gp[ebp];
        call(0x1d5bc4, 0xb8760, valid);
        this->test8(gp[eax]);
        if (flags.zf) return false;
        gp[ecx] = gp[ebp];
        call(0x1d5bd3, 0xb8780, lookup);
        test(gp[eax]);
        if (flags.zf) return false;
        gp[ecx] = gp[ebp];
        call(0x1d5be2, 0xb8780, lookup);
        flags.minus(read(0x1d5be7, gp[eax] + 0x14, 2), gp[ebx], 2);
        return !flags.zf && flags.sf == flags.of;
    }
    void spill(Word pc, Word address) {
        if (cursor) *cursor = pc;
        store(pc, address, fp::u(fp::spill(s.fp.st(0))));
        s.fp.pop();
    }
    template<class Transform, class Route>
    void channel_length(Word pc, Transform transform, Route route) {
        gp[edi] = gp[esp] + 12;
        gp[eax] = gp[esp] + 36;
        gp[edx] = gp[esp] + 24;
        call(pc, 0x212e30, transform);
        routed(pc + 5, 0x24570, route);
        const auto scale = fp::ext(fp::f(read(pc + 10, 0x46a20c)));
        s.fp.st(0) = fp::mul(s.fp.st(0), scale);
    }
    template<class Sample, class Transform, class Route>
    void sample_lengths(Sample sample, Transform transform, Route route) {
        auto &x = s.xmm;
        push(0x1d5bf1, gp[edi]);
        gp[edi] = gp[esp] + 24;
        gp[eax] = gp[esi];
        store(0x1d5bf8, gp[esp] + 24, gp[ebx]);
        store(0x1d5bfc, gp[esp] + 28, gp[ebx]);
        store(0x1d5c00, gp[esp] + 32, gp[ebx], 1);
        store(0x1d5c04, gp[esp] + 33, gp[ebx], 1);
        call(0x1d5c08, 0x1cf630, sample);
        gp[eax] = read(0x1d5c0d, gp[esp] + 52);
        routed(0x1d5c11, 0x24570, route);
        spill(0x1d5c16, gp[esp] + 20);
        channel_length(0x1d5c26, transform, route);
        x[0] = scalar(0x1d5c36, 0x46a0d0);
        gp[edi] = gp[esp] + 24;
        gp[eax] = gp[ebp];
        spill(0x1d5c44, gp[esp] + 16);
        write_scalar(0x1d5c48, gp[esp] + 52, x[0]);
        call(0x1d5c4e, 0x1cf630, sample);
        channel_length(0x1d5c5f, transform, route);
        x[1] = scalar(0x1d5c6f, gp[esp] + 16);
        x[0] = _mm_setzero_ps();
        spill(0x1d5c78, gp[esp] + 12);
        x[3] = scalar(0x1d5c7c, gp[esp] + 12);
        x[1] = _mm_sub_ss(x[1], x[3]);
        flags.scalar_compare(x[1], x[0], false);
        gp[edi] = take(0x1d5c89);
    }
    bool above(__m128 left, __m128 right) {
        flags.scalar_compare(left, right, false);
        return greater();
    }
    void blend_fraction() {
        auto &x = s.xmm;
        x[2] = scalar(0x1d5c90, gp[esp] + 16);
        x[2] = _mm_div_ss(_mm_sub_ss(x[2], x[3]), x[1]);
        const bool below = above(x[0], x[2]);
        write_scalar(0x1d5ca1, gp[esp] + 8, x[2]);
        if (!below) {
            x[0] = scalar(0x1d5ca9, 0x46a0d0);
            if (!above(x[2], x[0])) return;
        }
        write_scalar(0x1d5cb6, gp[esp] + 8, x[0]);
    }
    template<class Lookup> void blend(Lookup lookup) {
        auto &x = s.xmm;
        blend_fraction();
        gp[ecx] = gp[esi];
        call(0x1d5cbe, 0xb8780, lookup);
        gp[ecx] = native_object_update::widen16(read(0x1d5cc3, gp[eax] + 0x14, 2));
        x[0] = _mm_cvtsi32_ss(x[0], fp::si(gp[ecx]));
        gp[ecx] = gp[ebp];
        write_scalar(0x1d5ccd, gp[esp] + 16, x[0]);
        call(0x1d5cd3, 0xb8780, lookup);
        gp[edx] = native_object_update::widen16(read(0x1d5cd8, gp[eax] + 0x14, 2));
        x[0] = scalar(0x1d5cdc, gp[esp] + 16);
        x[2] = scalar(0x1d5ce2, 0x46a0d0);
        x[3] = scalar(0x1d5cea, gp[esp] + 8);
        x[1] = _mm_cvtsi32_ss(x[1], fp::si(gp[edx]));
        x[0] = _mm_div_ss(x[0], x[1]);
        x[1] = add_ss(mul_ss(_mm_sub_ss(x[2], x[0]), x[3]), x[0]);
        x[0] = _mm_sub_ss(x[2], x[3]);
        x[3] = _mm_setzero_ps();
        if (above(x[3], x[0])) x[0] = x[3];
        else if (above(x[0], x[2])) x[0] = x[2];
        if (above(x[3], x[1])) write_scalar(0x1d5d28, gp[esp] + 48, x[3]);
        else if (above(x[1], x[2])) write_scalar(0x1d5d35, gp[esp] + 48, x[2]);
        else return;
        x[1] = scalar(0x1d5d45, gp[esp] + 48);
    }
    void publish_weight() {
        auto &x = s.xmm;
        x[4] = scalar(0x1d5d4b, gp[esi] + offsetof(Animation, weight));
        x[3] = scalar(0x1d5d53, 0x46a194);
        const bool limit = above(x[1], x[3]);
        x[0] = mul_ss(x[0], scalar(0x1d5d5e, 0x46a178));
        x[4] = add_ss(mul_ss(x[4], x[3]), x[0]);
        write_scalar(0x1d5d6e, gp[esi] + offsetof(Animation, weight), x[4]);
        if (limit) {
            write_scalar(0x1d5d78, gp[esp] + 48, x[2]);
            x[1] = x[2];
        }
        gp[ebp] = take(0x1d5d81);
        write_scalar(0x1d5d82, gp[esi] + 24, x[1]);
        s.set(eax, 1, 1);
    }
    template<class Lookup, class Valid, class Sample, class Transform, class Route>
    void weights(Lookup lookup, Valid valid, Sample sample, Transform transform, Route route) {
        gp[esp] = flags.minus(gp[esp], 36, 4);
        push(0x1d5b53, gp[ebx]);
        gp[ebx] = flags.logic(0, 4);
        Word restore;
        if (inactive_object()) {
            reached(skipped);
            s.set(eax, gp[ebx], 1);
            restore = 0x1d5da7;
        } else if (!channels(lookup, valid)) {
            reached(clear);
            s.xmm[0] = _mm_setzero_ps();
            gp[ebp] = take(0x1d5d93);
            s.set(eax, gp[ebx], 1);
            store(0x1d5d96, gp[esi] + offsetof(Animation, weight), 0);
            restore = 0x1d5d9e;
        } else {
            sample_lengths(sample, transform, route);
            if (greater()) {
                reached(blended);
                blend(lookup);
            } else {
                reached(nonpositive);
                s.xmm[2] = scalar(0x1d5d3d, 0x46a0d0);
                s.xmm[1] = scalar(0x1d5d45, gp[esp] + 48);
            }
            publish_weight();
            restore = 0x1d5d89;
        }
        gp[ebx] = take(restore);
        gp[esp] = flags.plus(gp[esp], 36, 4);
        leave(restore + 4, 4);
    }

    // D3150 checks the current attachment against the previous pair and
    // samples it again after the callbacks. A child can detach the object.
    bool changed_attachment() {
        gp[eax] = read(0xd317c, gp[esi] + 0x14);
        flags.minus(gp[eax], none, 4);
        push(0xd3182, gp[edi]);
        if (flags.zf) return false;
        const Fields prior(s.memory, gp[esi] + 0x1fc, 0xaa);
        s.set(ecx, this->template field<2>(0xd3185, prior, 0), 2);
        flags.minus(gp[ecx], none, 2);
        if (flags.zf) return false;
        gp[edi] = field(0xd3192, prior, 0xa4);
        flags.minus(gp[eax], gp[edi], 4);
        if (!flags.zf) return true;
        flags.minus(gp[ecx], this->template field<2>(0xd319c, prior, 0xa8), 2);
        return !flags.zf;
    }
    template<class Query> bool active(Word pc, Word channel, Query query) {
        gp[ecx] = channel;
        gp[eax] = gp[ebx];
        call(pc, 0xe9530, query);
        this->test8(gp[eax]);
        return !flags.zf;
    }
    template<class Query, class Stop, class Start>
    void update_attachment(Query query, Stop stop, Start start) {
        reached(changed);
        if (active(0xd31ac, 31, query)) {
            flags.minus(gp[edi], none, 4);
            if (flags.zf) {
                gp[edi] = 31;
                gp[ecx] = gp[ebx];
                call(0xd31c1, 0xe8f10, stop);
            }
        }
        if (active(0xd31cd, 29, query) || active(0xd31dd, 30, query) || active(0xd31ed, 32, query)) return;
        push(0xd31f6, gp[ebx]);
        gp[ecx] = 30;
        call(0xd31fc, 0xe8e10, start);
    }
    template<class Query, class Notify> void detach(Query query, Notify notify) {
        flags.minus(read(0xd3201, gp[esi] + 0x14), none, 4);
        if (!flags.zf) return;
        {
            const Fields prior(s.memory, gp[esi] + 0x2a0, 6);
            gp[eax] = field(0xd3207, prior, 0);
            flags.minus(gp[eax], none, 4);
            if (flags.zf) return;
            s.set(ecx, this->template field<2>(0xd3212, prior, 4), 2);
        }
        reached(detached);
        store(0xd3219, gp[esp] + 12, gp[eax]);
        store(0xd321d, gp[esp] + 16, gp[ecx], 2);
        gp[ecx] = 31;
        gp[eax] = gp[ebx];
        store(0xd3229, gp[esp] + 8, 28);
        call(0xd3231, 0xe9530, query);
        this->test8(gp[eax]);
        s.set(edx, !flags.zf, 1);
        gp[edi] = gp[esp] + 8;
        gp[eax] = gp[ebx];
        store(0xd3241, gp[esp] + 18, gp[edx], 1);
        store(0xd3245, gp[esp] + 19, 1, 1);
        call(0xd324a, 0xe8e50, notify);
    }
    template<class Query, class Stop, class Start, class Notify>
    void attachments(Query query, Stop stop, Start start, Notify notify) {
        gp[eax] = read(0xd3150, 0x4f3218);
        s.set(ecx, read(0xd3155, gp[eax] + 12, 1), 1);
        gp[esp] = flags.minus(gp[esp], 32, 4);
        flags.minus(gp[ecx], 4, 1);
        if (flags.zf) {
            gp[edx] = read(0xd3164, 0x4ecbd0);
            gp[eax] = flags.logic(gp[ebx] & 0xffff, 4);
            gp[ecx] = gp[eax] * 3;
            gp[eax] = read(0xd3174, gp[edx] + 0x44);
            push(0xd3177, gp[esi]);
            gp[esi] = this->body(0xd3178, gp[eax], gp[ecx]);
            if (changed_attachment()) update_attachment(query, stop, start);
            detach(query, notify);
            const Fields saved(s.memory, gp[esp], 8);
            gp[edi] = pop(0xd324f, saved);
            gp[esi] = pop(0xd3250, saved);
        } else reached(idle);
        gp[esp] = flags.plus(gp[esp], 32, 4);
        leave(0xd3254, 0);
    }

    // 116720 checks the two names first, then a live fallback query.
    template<class Lookup> void animation_active(Lookup lookup) {
        gp[edx] = read(0x116720, 0x4ecbd0);
        gp[edx] = read(0x116726, gp[edx] + 0x44);
        gp[ecx] = flags.logic(gp[eax] & 0xffff, 4);
        gp[ecx] *= 3;
        gp[edx] = this->body(0x116734, gp[edx], gp[ecx]);
        gp[ecx] = native_object_update::widen16(read(0x116738, gp[edx] + 0x33e, 2));
        gp[esp] = flags.minus(gp[esp], 8, 4);
        gp[ecx] = flags.plus(gp[ecx], gp[edx], 4);
        gp[edx] = read(0x116744, gp[ecx] + 0xa4);
        push(0x11674a, gp[ebx]);
        s.set(ebx, flags.logic(0, 1), 1);
        flags.minus(gp[edx], gp[edi], 4);
        if (!flags.zf) flags.minus(read(0x116758, gp[ecx] + 0xc4), gp[edi], 4);
        if (flags.zf) {
            reached(immediate);
            s.set(eax, 1, 1);
            gp[ebx] = take(0x116753);
            gp[esp] = flags.plus(gp[esp], 8, 4);
            leave(0x116757, 0);
            return;
        }
        reached(alternate);
        push(0x116760, gp[esi]);
        gp[edx] = gp[esp] + 8;
        gp[esi] = gp[esp] + 12;
        call(0x116769, 0x111d10, lookup);
        this->test8(gp[eax]);
        gp[esi] = take(0x116770);
        bool found = false;
        if (!flags.zf) {
            flags.minus(read(0x116773, gp[esp] + 4), gp[edi], 4);
            found = flags.zf;
        }
        s.set(eax, found ? 1 : gp[ebx], 1);
        gp[ebx] = take(0x11677d);
        gp[esp] = flags.plus(gp[esp], 8, 4);
        leave(0x116781, 0);
    }

    void end_timer(Word pc) {
        const Fields saved(s.memory, gp[esp], 16);
        gp[esi] = pop(pc, saved);
        gp[ebp] = pop(pc + 1, saved);
        s.set(eax, gp[ebx], 1);
        gp[ebx] = pop(pc + 4, saved);
        pop(pc + 5, saved);
        gp[esp] += 8;
    }
    template<class Active, class Expire, class Advance>
    void timer(Active check, Expire expire, Advance advance) {
        this->object_table(0xea8d0);
        push(0xea8d9, gp[ebx]);
        push(0xea8da, gp[ebp]);
        gp[ebp] = read(0xea8db, gp[esp] + 12);
        gp[eax] = flags.logic(gp[ebp] & 0xffff, 4);
        gp[eax] *= 3;
        gp[eax] = this->body(0xea8e9, gp[edx], gp[eax]);
        push(0xea8ed, gp[esi]);
        gp[esi] = native_object_update::widen16(read(0xea8ee, gp[eax] + 0x346, 2));
        gp[esi] = flags.plus(gp[esi], gp[eax], 4);
        s.set(eax, read(0xea8f7, gp[esi] + 14, 1), 1);
        s.set(eax, flags.increment(gp[eax], 1, false), 1);
        store(0xea8fc, gp[esi] + 14, gp[eax], 1);
        s.set(ecx, gp[eax], 1);
        gp[eax] = native_object_update::widen8(read(0xea901, gp[esi] + 12, 1));
        gp[eax] = flags.increment(gp[eax], 4, true);
        s.set(ebx, 1, 1);
        if (flags.zf) {
            flags.minus(gp[ecx], 2, 1);
            if (flags.sf == flags.of) {
                reached(immediate);
                push(0xea959, gp[ebp]);
                call(0xea95a, 0xe9c80, advance);
            }
        } else if (!(gp[eax] = flags.increment(gp[eax], 4, true))) {
            flags.minus(gp[ecx], read(0xea93b, gp[esi] + 15, 1), 1);
            if (flags.sf == flags.of) {
                reached(delayed);
                push(0xea940, 0);
                push(0xea942, 0);
                push(0xea944, 0);
                push(0xea946, gp[ebp]);
                call(0xea947, 0xe9e50, expire);
                end_timer(0xea94c);
                return;
            }
        } else if (!(gp[eax] = flags.increment(gp[eax], 4, true))) {
            push(0xea910, gp[edi]);
            gp[edi] = 0xd000021;
            gp[eax] = gp[ebp];
            call(0xea918, 0x116720, check);
            this->test8(gp[eax]);
            if (flags.zf) {
                gp[edi] = 0x1000006c;
                gp[eax] = gp[ebp];
                call(0xea928, 0x116720, check);
                this->test8(gp[eax]);
            }
            if (!flags.zf) {
                reached(selected);
                gp[edi] = take(0xea967);
                end_timer(0xea968);
            } else {
                reached(cancelled);
                gp[edi] = take(0xea931);
                store(0xea932, gp[esi] + 12, gp[eax], 1);
                const Fields saved(s.memory, gp[esp], 16);
                gp[esi] = pop(0xea935, saved);
                gp[ebp] = pop(0xea936, saved);
                gp[ebx] = pop(0xea937, saved);
                pop(0xea938, saved);
                gp[esp] += 8;
            }
            return;
        }
        reached(idle);
        end_timer(0xea95f);
    }

    template<class... Children> void run(Children... children) {
        if constexpr (Entry == 0x315990) listeners(children...);
        if constexpr (Entry == 0x1d8eb0) motion_kind(children...);
        if constexpr (Entry == 0x1d5b50) weights(children...);
        if constexpr (Entry == 0x1d3c20) alternate_key(children...);
        if constexpr (Entry == 0x1d3c80) primary_key(children...);
        if constexpr (Entry == 0x1d3d80) key_pair(children...);
        if constexpr (Entry == 0x1d4450) movement_variant(children...);
        if constexpr (Entry == 0xd3150) attachments(children...);
        if constexpr (Entry == 0x116720) animation_active(children...);
        if constexpr (Entry == 0xea8d0) timer(children...);
    }
};

template<Word Entry, class State, class Reference, class... Children>
Word bridge(State &s, Reference reference, Children... children) {
    static const bool disabled = native_small_queries_detail::flag("HALO2_REFERENCE_UPDATE_MOTION");
    static const bool verify = native_small_queries_detail::flag("HALO2_VERIFY_UPDATE_MOTION");
    Word *cursor;
    if (disabled || !admitted<Entry>(s, cursor)) return none;
    using Operation = std::conditional_t<Entry == 0xf8850, native_update_vehicle_ground::Emitter<Frame<Entry, State>>,
                                         Frame<Entry, State>>;
    try {
        if (!verify) {
            Operation(s, cursor, nullptr).run(children...);
            return 0;
        }
        static native_small_queries_detail::VerifySummary total(owner(Entry).label);
        const auto execute = [&](Operation &frame) { frame.run(children...); };
        struct Recorded : Operation {
            decltype(execute) &invoke;
            void run() { invoke(*this); }
        };
        tick::execute(s, cursor, true, total.hit, total.calls, total, reference,
            [&](State &state, Word *pc, tick::Trace<State> *record) {
                return Recorded{{state, pc, record}, execute};
            });
    } catch (native_move_queries::Resume continuation) {
        return continuation.pc;
    }
    return 0;
}
} // namespace halo2::native_update_motion
