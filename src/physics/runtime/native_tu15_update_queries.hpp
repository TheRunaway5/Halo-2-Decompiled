#pragma once

// LiveSupport TU1.5 update queries. Borrowed rows cover only adjacent
// reads. In particular resource ownership and completion can change in
// each child call, including the yield in the synchronous wait loop.
#include "physics/runtime/native_tu15_move_queries.hpp"
#include "physics/runtime/native_tu15_frame_curve_remainder.hpp"
#include "rendering/effects/native_tu15_curve_table_sample_systems.hpp"
#include "rendering/models/native_tu15_frame_bitmap.hpp"

namespace halo2::native_live_update_queries {
using Word = std::uint32_t;
using enum native_object_tick_detail::boundary::Register;
using native_move_queries::Fields;
using native_move_queries::mul_ss;
using native_move_queries::add_ss;
namespace tick = native_object_tick_detail;
namespace fp = physics_step_detail;
namespace curve = native_curve_table_sample;
constexpr Word none = 0xffffffff;

struct Resource {
    std::byte prefix[0x1c];
    Word source[3], handle[3], bytes[3];
};
struct Page {
    std::byte header[3];
    std::uint8_t available;
    Word owner, priority, request, reserved;
    std::byte payload[20];
};
struct Piece {
    std::byte prefix[0x50];
    Word resource;
    std::byte reserved[0x1c];
    Word deadline;
};
static_assert(offsetof(Resource, handle) == 0x28 && offsetof(Resource, bytes) == 0x34);
static_assert(sizeof(Page) == 40 && offsetof(Page, payload) == 20 && sizeof(Piece) == 0x74);

enum Outcome : unsigned {
    empty, skipped, current, found, requested, passive, active, allocate, wait, promote, published,
    rejected, clipped, intersection, identity, wrapped, linear, seam, no_actor, fade, marked
};

template<Word Entry, class State> bool admitted(const State &s, Word *&cursor) {
    static_assert(Entry == 0x171980 || Entry == 0x12f4a0 || Entry == 0x306890 ||
                  Entry == 0x17f790 || Entry == 0xe1fb0);
    constexpr Word last = Entry == 0x171980 ? 0x171a45 : Entry == 0x12f4a0 ? 0x12f614 :
                          Entry == 0x306890 ? 0x306a0a : Entry == 0x17f790 ? 0x17f893 : 0xe20e6;
    cursor = nullptr;
    if (s.active_mmx || s.image != SourcePhysicsContactImage::TitleUpdate15 ||
        std::endian::native != std::endian::little) return false;
    if (!s.services.instruction) return !s.observe;
    if (!s.instruction_cursor) return native_census_detail::uncursored(s, Entry, last);
    const auto *policy = s.live_instruction_cursor();
    return policy && State::has_literal_service_sites(*policy) && tick::admitted(s, Entry, last, cursor, false);
}

template<class State>
struct Frame : native_move_queries::Frame<State> {
    using Base = native_move_queries::Frame<State>;
    using Base::Base;
    using Base::s;
    using Base::gp;
    using Base::flags;
    using Base::cursor;
    using Base::trace;
    using Base::read;
    using Base::field;
    using Base::store;
    using Base::scalar;
    using Base::write_scalar;
    using Base::push;
    using Base::pop;
    using Base::reached;

    template<Word Entry, class Child> bool call(Word pc, Word target, Child child) {
        push(pc, pc + 5);
        this->enter(target, child);
        return admitted<Entry>(s, cursor);
    }
    bool greater() const { return !flags.zf && flags.sf == flags.of; }
    Word take(Word pc) {
        const auto value = read(pc, gp[esp]);
        gp[esp] += 4;
        return value;
    }
    Word leave(Word pc, Word args) {
        take(pc);
        gp[esp] += args;
        return 0;
    }
    long double extended(Word pc, Word address) { return fp::ext(fp::f(read(pc, address))); }
    void integer(Word pc, Word address) {
        const auto result = physics_contact_runtime_detail::integer_spill(s.fp.st(0), s.fp.status);
        store(pc, address, result);
        s.fp.pop();
    }

    // 171980. Check the current deadline even when this piece has no
    // resource. A missing resource after the deadline test is read twice.
    bool needs_resource() {
        gp[esi] = read(0x1719d0, gp[edi] + 0x48);
        gp[ecx] = read(0x1719d3, gp[esi] + gp[ebx] + offsetof(Piece, deadline));
        gp[eax] = read(0x1719d7, 0x4f2d58);
        gp[esi] = flags.plus(gp[esi], gp[ebx], 4);
        flags.minus(gp[ecx], gp[eax], 4);
        const Fields resource(s.memory, gp[esi] + offsetof(Piece, resource), 4);
        if (greater()) {
            gp[eax] = field(0x1719e2, resource, 0);
            flags.logic(gp[eax], 4);
            if (!flags.zf) { reached(current); return false; }
        }
        gp[eax] = field(0x1719e9, resource, 0);
        s.xmm[2] = _mm_setzero_ps();
        gp[edx] = 2;
        s.xmm[1] = s.xmm[2];
        return true;
    }
    bool pieces() {
        gp[eax] = read(0x1719a0, gp[edx] + 4) + gp[ecx] * 8;
        gp[eax] = read(0x1719a6, gp[eax] + 4);
        flags.minus(gp[eax], none, 4);
        if (flags.zf) return false;
        gp[esi] = read(0x1719b2, 0x4f0414);
        gp[eax] = flags.shift(flags.logic(gp[eax] & 0xffff, 4), 4, 4);
        gp[edi] = read(0x1719c0, gp[esi] + gp[eax] + 8);
        gp[eax] = read(0x1719c4, gp[edi] + 0x44);
        gp[ebp] = flags.logic(0, 4);
        flags.logic(gp[eax], 4);
        return greater();
    }
    template<class Check, class Request> Word refresh(Check check, Request request) {
        push(0x171980, gp[ecx]);
        gp[edx] = read(0x171981, gp[esp] + 8);
        gp[eax] = read(0x171985, gp[edx]);
        gp[ecx] = flags.logic(0, 4);
        flags.logic(gp[eax], 4);
        store(0x17198b, gp[esp], 0);
        if (greater()) {
            push(0x171994, gp[ebx]);
            push(0x171995, gp[ebp]);
            push(0x171996, gp[esi]);
            push(0x171997, gp[edi]);
            do {
                if (pieces()) {
                    gp[ebx] = flags.logic(0, 4);
                    do {
                        if (needs_resource()) {
                            if ((trace || !native_frame_bitmap::Provider::peek(s)) &&
                                !call<0x171980>(0x171a0a, 0x12f800, check)) return 0x171a0f;
                            flags.logic(gp[eax], 4);
                            if (flags.zf) {
                                reached(requested);
                                push(0x171a13, 2);
                                push(0x171a15, gp[esi]);
                                s.xmm[1] = s.xmm[2];
                                if (!call<0x171980>(0x171a19, 0x12f910, request)) return 0x171a1e;
                            } else reached(found);
                        }
                        gp[eax] = read(0x171a1e, gp[edi] + 0x44);
                        gp[ebp] = flags.increment(gp[ebp], 4, false);
                        gp[ebx] = flags.plus(gp[ebx], sizeof(Piece), 4);
                        flags.minus(gp[ebp], gp[eax], 4);
                    } while (flags.sf != flags.of);
                    const Fields saved(s.memory, gp[esp] + 16, 12);
                    gp[edx] = field(0x171a29, saved, 8);
                    gp[ecx] = field(0x171a2d, saved, 0);
                } else reached(skipped);
                gp[eax] = read(0x171a31, gp[edx]);
                gp[ecx] = flags.increment(gp[ecx], 4, false);
                flags.minus(gp[ecx], gp[eax], 4);
                store(0x171a36, gp[esp] + 16, gp[ecx]);
            } while (flags.sf != flags.of);
            const Fields saved(s.memory, gp[esp], 16);
            gp[edi] = pop(0x171a40, saved);
            gp[esi] = pop(0x171a41, saved);
            gp[ebp] = pop(0x171a42, saved);
            gp[ebx] = pop(0x171a43, saved);
        } else reached(empty);
        gp[ecx] = take(0x171a44);
        return leave(0x171a45, 4);
    }

    // 12F4A0. The passive path touches an existing page without requesting
    // or waiting for one. Both paths stamp the access before testing ready.
    bool may_request() {
        push(0x12f4a0, gp[esi]);
        gp[esi] = gp[eax];
        flags.minus(read(0x12f4a3, 0x4ef1c0), 25, 4);
        push(0x12f4aa, gp[edi]);
        gp[edi] = read(0x12f4ab, gp[esp] + 12);
        store(0x12f4af, gp[esp] + 12, 0);
        bool limited = greater();
        if (!limited) {
            flags.minus(read(0x12f4b9, 0x4f2d54), 10, 4);
            limited = flags.sf == flags.of;
        }
        s.set(eax, limited ? 1 : flags.logic(0, 1), 1);
        this->test8(gp[ecx]);
        if (flags.zf) return false;
        s.set(ecx, read(0x12f4d0, gp[esp] + 16, 1), 1);
        this->test8(gp[ecx]);
        if (!flags.zf) return true;
        flags.minus(gp[ebx], 2, 4);
        if (greater()) return true;
        this->test8(gp[eax]);
        return flags.zf;
    }
    Word slot() const { return gp[edi] + gp[esi] * 4; }
    bool has_source() {
        const Fields entry(s.memory, slot(), sizeof(Resource));
        flags.minus(field(0x12f4e5, entry, offsetof(Resource, source)), none, 4);
        if (flags.zf) return false;
        gp[eax] = field(0x12f4f0, entry, offsetof(Resource, bytes));
        flags.logic(gp[eax], 4);
        if (flags.zf) return false;
        flags.logic(gp[esi], 4);
        if (flags.zf) return true;
        flags.minus(gp[eax], 1024, 4);
        return greater();
    }
    template<bool Passive> void touch() {
        constexpr auto pool = Passive ? edx : ecx, page = Passive ? ecx : edi, rows = Passive ? esi : edx;
        constexpr Word start = Passive ? 0x12f5d6 : 0x12f53c;
        gp[pool] = read(start, 0x4f2d24);
        gp[pool] = read(start + 6, gp[pool] + 0x44);
        gp[eax] = flags.logic(gp[eax] & 0xffff, 4);
        gp[Passive ? ecx : edx] = gp[eax] * 5;
        gp[page] = gp[pool] + gp[eax] * Word(sizeof(Page));
        gp[pool] = read(start + 20, 0x4f2d34);
        gp[rows] = read(start + 26, gp[pool] + 0x64);
        gp[rows] = read(start + 29, gp[rows] + 0x44);
        gp[pool] = read(start + 32, gp[pool] + 0x38);
        gp[eax] *= 3;
        store(start + 38, gp[rows] + gp[eax] * 8 + 0x14, gp[pool]);
    }
    bool ready(Word pc, Word page) {
        s.set(eax, read(pc, page + offsetof(Page, available), 1), 1);
        this->test8(gp[eax]);
        return !flags.zf;
    }
    Word finish_page(bool direct = false) {
        if (!direct) gp[eax] = read(0x12f60e, gp[esp] + 12);
        const Fields saved(s.memory, gp[esp], 12);
        const Word pc = direct ? 0x12f5c8 : 0x12f612;
        gp[edi] = pop(pc, saved);
        gp[esi] = pop(pc + 1, saved);
        pop(pc + 2, saved);
        gp[esp] += 20;
        return 0;
    }
    Word lookup() {
        reached(passive);
        gp[eax] = read(0x12f5cd, slot() + offsetof(Resource, handle));
        flags.minus(gp[eax], none, 4);
        if (!flags.zf) {
            touch<true>();
            if (ready(0x12f600, gp[ecx])) {
                gp[ecx] = flags.plus(gp[ecx], offsetof(Page, payload), 4);
                store(0x12f60a, gp[esp] + 12, gp[ecx]);
            }
        }
        return finish_page();
    }
    template<class Raise, class Yield, class Pump> Word wait_page(Raise raise, Yield yield, Pump pump) {
        reached(wait);
        gp[edx] = read(0x12f575, gp[esp] + 24);
        store(0x12f579, gp[edx], 1, 1);
        gp[esi] = read(0x12f57c, gp[edi] + offsetof(Page, request));
        push(0x12f57f, 7);
        if (!call<0x12f4a0>(0x12f581, 0x1236a0, raise)) return 0x12f586;
        if (ready(0x12f586, gp[edi]) || ready(0x12f58d, gp[edi])) return publish_page();
        do {
            if (!call<0x12f4a0>(0x12f594, 0x2dbf74, yield)) return 0x12f599;
            if (!call<0x12f4a0>(0x12f599, 0x128870, pump)) return 0x12f59e;
        } while (!ready(0x12f59e, gp[edi]));
        return ready(0x12f5b8, gp[edi]) ? publish_page() : finish_page();
    }
    template<class Allocate, class Raise, class Yield, class Pump>
    Word acquire(Allocate assign, Raise raise, Yield yield, Pump pump) {
        if (!may_request()) return lookup();
        reached(active);
        if (!has_source()) return finish_page();
        flags.minus(read(0x12f50b, slot() + offsetof(Resource, handle)), none, 4);
        if (flags.zf) {
            reached(allocate);
            gp[eax] = read(0x12f512, gp[esp] + 20);
            push(0x12f516, gp[ebx]);
            push(0x12f517, gp[eax]);
            s.set(eax, gp[ecx], 1);
            push(0x12f51a, gp[esi]);
            gp[ecx] = gp[edi];
            if (!call<0x12f4a0>(0x12f51d, 0x1300b0, assign)) return 0x12f522;
            this->test8(gp[eax]);
            if (flags.zf) {
                gp[ecx] = read(0x12f526, gp[esp] + 28);
                store(0x12f52a, gp[ecx], 1, 1);
            }
            flags.minus(read(0x12f52d, slot() + offsetof(Resource, handle)), none, 4);
            if (flags.zf) return finish_page();
        }
        gp[eax] = read(0x12f538, slot() + offsetof(Resource, handle));
        touch<false>();
        if (!ready(0x12f566, gp[edi])) {
            s.set(eax, read(0x12f56d, gp[esp] + 16, 1), 1);
            this->test8(gp[eax]);
            if (!flags.zf) return wait_page(raise, yield, pump);
            flags.minus(gp[ebx], read(0x12f5a7, gp[edi] + offsetof(Page, priority)), 4);
            if (greater()) {
                reached(promote);
                gp[esi] = read(0x12f5ac, gp[edi] + offsetof(Page, request));
                push(0x12f5af, gp[ebx]);
                store(0x12f5b0, gp[edi] + offsetof(Page, priority), gp[ebx]);
                if (!call<0x12f4a0>(0x12f5b3, 0x1236a0, raise)) return 0x12f5b8;
            }
            if (!ready(0x12f5b8, gp[edi])) return finish_page();
        }
        return publish_page();
    }
    Word publish_page() {
        reached(published);
        gp[edi] = flags.plus(gp[edi], offsetof(Page, payload), 4);
        store(0x12f5c2, gp[esp] + 12, gp[edi]);
        gp[eax] = gp[edi];
        return finish_page(true);
    }

    // 306890. Test both segment endpoints against the six box planes, then
    // clip the surviving axis pairs in Z,Y,X order. TU1.5 keeps the plane
    // and fraction in the x87 stack between the two clipping passes.
    struct Segment { Word from[4], to[4]; };
    struct Slabs {
        std::byte saves[20];
        Word enter, exit, pass, negative, axis[3], normal[4], minimum[4];
    };
    static_assert(offsetof(Slabs, normal) == 0x30 && sizeof(Slabs) == 0x50);
    __m128 vector(Word pc, Word address, const std::byte *direct = nullptr) {
        if (cursor) *cursor = pc;
        __m128 value;
        if (direct) std::memcpy(&value, direct, 16);
        else value = fp::v(s.memory, address);
        if (trace) {
            const auto lanes = std::bit_cast<std::array<Word, 4>>(value);
            for (Word i = 0; i < 4; ++i)
                trace->events.push_back({0, pc, address + i * 4, 4, lanes[i]});
        }
        return value;
    }
    void save_vector(Word pc, Word address, __m128 value) {
        if (cursor) *cursor = pc;
        const auto parts = std::bit_cast<std::array<std::uint64_t, 2>>(value);
        for (Word i = 0; i < 2; ++i) {
            fp::w(s.memory, s.observe, pc, address + i * 8, 8, parts[i]);
            if (trace) trace->events.push_back(tick::wide_event(1, pc, address + i * 8, 8, &parts[i]));
        }
    }
    bool box_masks() {
        auto &x = s.xmm;
        push(0x306890, gp[ebp]);
        gp[ebp] = gp[esp];
        gp[esp] = flags.minus(flags.logic(gp[esp] & 0xfffffff0, 4), 0x44, 4);
        x[0] = vector(0x306899, gp[ecx] + 16);
        x[2] = vector(0x30689d, 0x461960);
        push(0x3068a4, gp[ebx]);
        push(0x3068a5, gp[esi]);
        gp[esi] = read(0x3068a6, gp[ebp] + 12);
        x[1] = _mm_xor_ps(x[0], x[2]);
        {
            const Fields segment(s.memory, gp[esi], sizeof(Segment));
            const auto *data = segment.bytes.size() == sizeof(Segment) ? segment.bytes.data() : nullptr;
            x[2] = vector(0x3068af, gp[esi], data);
            x[3] = _mm_cmple_ps(x[0], x[2]);
            x[2] = _mm_cmple_ps(x[2], x[1]);
            gp[ebx] = _mm_movemask_ps(x[2]);
            x[2] = vector(0x3068c0, gp[esi] + 16, data ? data + 16 : nullptr);
        }
        x[0] = _mm_cmple_ps(x[0], x[2]);
        gp[ecx] = _mm_movemask_ps(x[3]) & 7;
        gp[eax] = _mm_movemask_ps(x[0]) & 7;
        x[2] = _mm_cmple_ps(x[2], x[1]);
        gp[edx] = _mm_movemask_ps(x[2]) & 7;
        gp[ebx] &= 7;
        flags.logic(gp[ecx] & gp[eax], 4);
        push(0x3068e3, gp[edi]);
        save_vector(0x3068e4, gp[esp] + offsetof(Slabs, minimum), x[1]);
        store(0x3068e9, gp[esp] + offsetof(Slabs, negative), gp[edx]);
        if (!flags.zf || flags.logic(gp[ebx] & gp[edx], 4)) return false;
        gp[edx] = flags.logic(gp[ebx] | gp[ecx], 4);
        return !flags.zf;
    }
    void plane_fraction(Word axis) {
        auto &f = s.fp;
        f.push(extended(0x306952, gp[esp] + offsetof(Slabs, minimum) + axis));
        f.push(f.st(1));
        const Fields endpoints(s.memory, gp[esi] + axis, 20);
        f.st(0) = fp::mul(f.st(0), fp::ext(fp::f(field(0x306958, endpoints, 0))));
        f.st(0) = fp::add(f.st(0), f.st(1));
        f.push(f.st(2));
        f.st(0) = fp::mul(f.st(0), fp::ext(fp::f(field(0x30695f, endpoints, 16))));
        f.st(2) = fp::add(f.st(2), f.st(0));
        f.pop();
        std::swap(f.st(0), f.st(1));
        f.st(0) = fp::sub(f.st(1), f.st(0));
        f.st(1) = physics_solver_detail::divide(f.st(1), f.st(0));
        f.pop();
    }
    bool status(Word mask) {
        s.set(eax, s.fp.word(), 2);
        flags.logic((gp[eax] >> 8) & mask, 1);
        return mask == 1 ? flags.zf : flags.pf;
    }
    bool clip_axis() {
        auto &f = s.fp;
        const Word base = gp[esp], start = base + offsetof(Slabs, enter), end = base + offsetof(Slabs, exit);
        gp[eax] = read(0x306948, base + offsetof(Slabs, axis) + gp[ecx]);
        if (!flags.logic(gp[edx] & gp[eax], 4)) return true;
        const bool entering = flags.logic(gp[edi] & gp[eax], 4);
        plane_fraction(gp[ecx]);
        if (entering) {
            f.comparison(extended(0x30696d, start), 0);
            if (status(1)) {
                store(0x306978, start, fp::u(fp::spill(f.st(0))));
                f.pop();
                s.xmm[0] = _mm_setzero_ps();
                const Word normal = base + offsetof(Slabs, normal);
                save_vector(0x30697f, normal, s.xmm[0]);
                store(0x306984, normal + gp[ecx], fp::u(fp::spill(f.st(0))));
            } else f.pop();
        } else {
            f.push(extended(0x30698a, end));
            f.comparison(f.st(1), 1);
            if (status(5)) store(0x306997, end, fp::u(fp::spill(f.st(0))));
            f.pop();
        }
        f.push(extended(0x30699f, end));
        f.comparison(extended(0x3069a3, start), 1);
        return status(5);
    }
    bool clip_segment() {
        const Word base = gp[esp];
        s.fp.push(extended(0x306905, curve::one_const_addr));
        gp[eax] = flags.logic(gp[eax] | gp[ecx], 4);
        gp[edx] = gp[eax];
        gp[eax] = read(0x30690f, gp[ebp] + 16);
        gp[edi] = gp[ecx];
        gp[ecx] = read(0x306914, gp[eax] + 20);
        for (Word i = 0; i < 3; ++i) store(0x306917 + 8*i, base + offsetof(Slabs, axis) + 4*i, 1u << i);
        store(0x30692f, base + offsetof(Slabs, enter), 0);
        store(0x306937, base + offsetof(Slabs, exit), gp[ecx]);
        store(0x30693b, base + offsetof(Slabs, pass), 1);
        do {
            gp[ecx] = 8;
            do {
                if (!clip_axis()) { s.fp.pop(); return false; }
                gp[ecx] = flags.minus(gp[ecx], 4, 4);
            } while (!flags.sf);
            const Fields saved(s.memory, base + offsetof(Slabs, pass), 8);
            gp[edx] = field(0x3069b3, saved, 4);
            s.fp.pop();
            gp[eax] = field(0x3069b9, saved, 0);
            s.fp.push(extended(0x3069bd, 0x46a0dc));
            gp[edx] = flags.logic(gp[edx] | gp[ebx], 4);
            gp[eax] = flags.increment(gp[eax], 4, true);
            gp[edi] = gp[ebx];
            store(0x3069c8, base + offsetof(Slabs, pass), gp[eax]);
        } while (!flags.sf);
        gp[eax] = read(0x3069d2, gp[ebp] + 16);
        s.fp.pop();
        gp[edx] = read(0x3069d7, base + offsetof(Slabs, enter));
        s.xmm[0] = vector(0x3069db, base + offsetof(Slabs, normal));
        save_vector(0x3069e0, gp[eax], s.xmm[0]);
        store(0x3069e3, gp[eax] + 20, gp[edx]);
        store(0x3069e6, gp[eax] + 16, none);
        return true;
    }
    Word segment_box() {
        const bool potential = box_masks();
        const bool hit = potential && clip_segment();
        reached(hit ? intersection : potential ? clipped : rejected);
        gp[eax] = read(hit ? 0x3069ed : 0x3069fe, gp[ebp] + 8);
        if (hit) store(0x3069f0, gp[eax], 1, 1);
        {
            const Fields regs(s.memory, gp[esp], 8);
            gp[edi] = pop(hit ? 0x3069f3 : 0x306a01, regs);
            gp[esi] = pop(hit ? 0x3069f4 : 0x306a02, regs);
        }
        if (!hit) store(0x306a03, gp[eax], 0, 1);
        gp[ebx] = take(hit ? 0x3069f5 : 0x306a06);
        gp[esp] = gp[ebp];
        gp[ebp] = take(hit ? 0x3069f8 : 0x306a09);
        return leave(hit ? 0x3069f9 : 0x306a0a, 12);
    }

    // 17F790. Unlike the clamped sampler, the next byte wraps at 1024.
    // Curve IDs selected by the 0xc0 mask also wrap the sampled value.
    Word finish_sample(Word pc) {
        const Fields stack(s.memory, gp[esp], 12);
        gp[esi] = pop(pc, stack);
        gp[ecx] = pop(pc + 1, stack);
        pop(pc + 2, stack);
        gp[esp] += 4;
        return 0;
    }
    void sample_pair() {
        auto &x = s.xmm;
        x[0] = scalar(0x17f7f0, curve::inv_255_const_addr);
        gp[ecx] = native_object_update::widen16(gp[esi] & 0xffff);
        gp[edx] = flags.logic(gp[edx] & curve::lut_last_index, 4);
        gp[eax] = flags.shift(gp[ecx], curve::lut_shift, 4);
        gp[eax] = flags.plus(gp[eax], 0x4752a8, 4);
        const Fields table(s.memory, gp[eax], 1024);
        gp[esi] = this->template field<1>(0x17f80b, table, gp[edx]);
        gp[edx] = flags.logic(flags.increment(gp[edx], 4, false) & curve::lut_last_index, 4);
        gp[eax] = this->template field<1>(0x17f816, table, gp[edx]);
        gp[edx] = flags.shift(1, gp[ecx] & 255, 4);
        x[2] = _mm_cvtsi32_ss(x[2], fp::si(gp[esi]));
        x[1] = _mm_cvtsi32_ss(x[1], fp::si(gp[eax]));
        x[2] = mul_ss(x[2], x[0]);
        x[1] = mul_ss(x[1], x[0]);
    }
    bool above(__m128 a, __m128 b) {
        flags.scalar_compare(a, b, false);
        return !flags.cf && !flags.zf;
    }
    Word blend_samples() {
        auto &x = s.xmm;
        const bool circular = flags.logic(gp[edx] & 0xc0, 1);
        if (circular) {
            reached(wrapped);
            const bool high = above(x[2], scalar(0x17f836, 0x46a13c));
            x[4] = scalar(0x17f83d, curve::one_const_addr);
            if (high) {
                x[0] = scalar(0x17f847, 0x46a130);
                if (above(x[0], x[1])) {
                    reached(seam);
                    x[1] = add_ss(x[1], x[4]);
                }
            }
            x[0] = x[4];
        } else {
            reached(linear);
            x[0] = scalar(0x17f879, curve::one_const_addr);
        }
        x[0] = mul_ss(_mm_sub_ss(x[0], x[3]), x[2]);
        x[1] = mul_ss(x[1], x[3]);
        x[0] = add_ss(x[0], x[1]);
        if (circular && above(x[0], x[4])) {
            x[0] = _mm_sub_ss(x[0], x[4]);
            return finish_sample(0x17f874);
        }
        return finish_sample(0x17f891);
    }
    template<class Modulo> Word periodic_sample(Modulo modulo) {
        auto &x = s.xmm;
        push(0x17f790, gp[ecx]);
        push(0x17f791, gp[esi]);
        s.set(esi, gp[eax], 2);
        if (!flags.logic(gp[esi], 2)) {
            reached(identity);
            x[0] = scalar(0x17f79a, curve::one_const_addr);
            return finish_sample(0x17f7a2);
        }
        x[0] = scalar(0x17f7a7, gp[esp] + 12);
        x[0] = mul_ss(x[0], scalar(0x17f7ad, 0x46a590));
        write_scalar(0x17f7b5, gp[esp] + 12, x[0]);
        s.fp.push(extended(0x17f7bb, gp[esp] + 12));
        if (cursor) *cursor = 0x17f7bf;
        std::array<std::byte, 8> divisor;
        s.memory.read(curve::fmod_divisor_f64_addr, divisor);
        if (trace) trace->events.push_back(tick::wide_event(0, 0x17f7bf, curve::fmod_divisor_f64_addr, 8, divisor.data()));
        s.fp.push(static_cast<long double>(std::bit_cast<double>(divisor)));
        const auto reduce = [&](State &active) {
            using native_frame_curve_remainder::Sample;
            if (trace || !native_frame_curve_remainder::reduce(active, Sample::periodic, cursor))
                modulo(active);
        };
        if (!call<0x17f790>(0x17f7c5, 0x37dc0a, reduce)) return 0x17f7ca;
        x[0] = scalar(0x17f7ca, gp[esp] + 12);
        store(0x17f7d0, gp[esp] + 4, fp::u(fp::spill(s.fp.st(0))));
        s.fp.pop();
        x[3] = scalar(0x17f7d4, gp[esp] + 4);
        x[0] = _mm_sub_ss(x[0], x[3]);
        write_scalar(0x17f7de, gp[esp] + 12, x[0]);
        s.fp.push(extended(0x17f7e4, gp[esp] + 12));
        integer(0x17f7e8, gp[esp] + 4);
        gp[edx] = read(0x17f7ec, gp[esp] + 4);
        sample_pair();
        return blend_samples();
    }

    // E1FB0. Convert each duration independently with the owner's x87
    // rounding mode. The first two read the live tick rate separately.
    void duration(Word pc, Word input, Word rate_offset, Word output) {
        auto &value = s.xmm[0];
        value = _mm_cvtsi32_ss(value, fp::si(input));
        value = mul_ss(value, scalar(pc, gp[esi] + rate_offset));
        write_scalar(pc + 5, gp[esp] + 8, value);
        s.fp.push(extended(pc + 11, gp[esp] + 8));
        integer(pc + 15, gp[esp] + output);
    }
    bool fade_active() {
        auto &x = s.xmm;
        gp[ecx] = read(0xe1fe3, 0x4ecc1c);
        gp[edx] = read(0xe1fe9, 0x4f54f4);
        x[1] = _mm_setzero_ps();
        gp[eax] = flags.product(flags.logic(gp[eax] & 0xffff, 4), 0x21c);
        push(0xe1ffd, gp[esi]);
        gp[esi] = read(0xe1ffe, gp[ecx] + 0xf4);
        gp[eax] = flags.plus(gp[eax], read(0xe2004, gp[edx] + 0x44), 4);
        gp[ecx] = read(0xe2007, 0x51df54);
        gp[edx] = native_object_update::widen16(read(0xe200d, gp[ecx] + 2, 2));
        duration(0xe2015, gp[edx], 0x20, 16);
        gp[ecx] = native_object_update::widen16(read(0xe2028, gp[ecx] + 2, 2));
        duration(0xe2030, gp[ecx], 0x24, 20);
        gp[edx] = native_object_update::widen16(read(0xe2043, gp[eax] + 0x17e, 2));
        duration(0xe204e, gp[edx], 0x28, 12);
        gp[ecx] = native_object_update::widen16(read(0xe2061, gp[eax] + 0x17c, 2));
        gp[edx] = read(0xe2068, gp[esp] + 12);
        x[0] = scalar(0xe206c, gp[eax] + 0x19c);
        gp[eax] = read(0xe2074, gp[esp] + 16);
        gp[ecx] = flags.minus(gp[ecx], gp[edx], 4);
        flags.minus(gp[ecx], gp[eax], 4);
        write_scalar(0xe207c, gp[esp] + 12, x[0]);
        return greater();
    }
    void fade_fraction() {
        auto &x = s.xmm;
        gp[ecx] = flags.minus(gp[ecx], gp[eax], 4);
        gp[eax] = read(0xe2086, gp[esp] + 20);
        gp[eax] = flags.increment(gp[eax], 4, true);
        x[0] = _mm_cvtsi32_ss(x[0], fp::si(gp[ecx]));
        x[3] = _mm_cvtsi32_ss(x[3], fp::si(gp[eax]));
        x[0] = _mm_div_ss(x[0], x[3]);
        if (above(x[1], x[0])) x[0] = x[1];
        else if (above(x[0], x[2])) x[0] = x[2];
        gp[eax] = 1;
    }
    template<class Sample> Word actor_fade(Sample sample) {
        auto &x = s.xmm;
        this->object_table(0xe1fb0);
        x[2] = scalar(0xe1fb9, curve::one_const_addr);
        gp[eax] = flags.logic(gp[eax] & 0xffff, 4);
        gp[esp] = flags.minus(gp[esp], 16, 4);
        gp[eax] *= 3;
        push(0xe1fcc, gp[edi]);
        gp[edi] = this->body(0xe1fcd, gp[edx], gp[eax]);
        gp[eax] = read(0xe1fd1, gp[edi] + 0x13c);
        flags.minus(gp[eax], none, 4);
        x[0] = x[2];
        if (!flags.zf) {
            if (fade_active()) {
                reached(fade);
                fade_fraction();
                if (!call<0xe1fb0>(0xe20ae, 0x17f8a0, sample)) return 0xe20b3;
                x[2] = scalar(0xe20b3, curve::one_const_addr);
                x[1] = x[0];
                if (above(x[1], scalar(0xe20be, 0x46a0e8))) {
                    reached(marked);
                    const Word address = gp[edi] + 0x348;
                    store(0xe20c7, address, flags.logic(read(0xe20c7, address, 1) | 0x10, 1), 1);
                }
            }
            x[0] = scalar(0xe20ce, gp[esi] + 0x2c);
            x[0] = mul_ss(_mm_sub_ss(x[0], x[2]), x[1]);
            x[0] = add_ss(x[0], scalar(0xe20db, gp[esp] + 12));
            gp[esi] = take(0xe20e1);
        } else reached(no_actor);
        gp[edi] = take(0xe20e2);
        gp[esp] = flags.plus(gp[esp], 16, 4);
        return leave(0xe20e6, 0);
    }
};

template<class State, class Operation>
struct Recording : Frame<State> {
    Operation execute;
    void run() { if (const auto pc = execute(*this)) throw native_move_queries::Resume{pc}; }
};

template<Word Entry, class State, class Reference, class... Children>
Word bridge(State &s, Reference reference, Children... children) {
    static const bool disabled = native_small_queries_detail::flag("HALO2_REFERENCE_UPDATE_QUERIES");
    static const bool verify = native_small_queries_detail::flag("HALO2_VERIFY_UPDATE_QUERIES");
    Word *cursor;
    if (disabled || !admitted<Entry>(s, cursor)) return none;
    const auto operation = [&](Frame<State> &frame) {
        if constexpr (Entry == 0x171980) return frame.refresh(children...);
        if constexpr (Entry == 0x12f4a0) return frame.acquire(children...);
        if constexpr (Entry == 0x306890) return frame.segment_box();
        if constexpr (Entry == 0x17f790) return frame.periodic_sample(children...);
        if constexpr (Entry == 0xe1fb0) return frame.actor_fade(children...);
    };
    if (!verify) {
        Frame<State> frame(s, cursor, nullptr);
        return operation(frame);
    }
    static native_small_queries_detail::VerifySummary total(
        Entry == 0x171980 ? "Piece resources" : Entry == 0x12f4a0 ? "Page acquisition" :
        Entry == 0x306890 ? "Segment box" : Entry == 0x17f790 ? "Periodic sample" : "Actor fade");
    try {
        tick::execute(s, cursor, true, total.hit, total.calls, total, reference,
            [&](State &state, Word *pc, tick::Trace<State> *record) {
                return Recording<State, decltype(operation)>{{state, pc, record}, operation};
            });
    } catch (native_move_queries::Resume continuation) {
        return continuation.pc;
    }
    return 0;
}
} // namespace halo2::native_live_update_queries
