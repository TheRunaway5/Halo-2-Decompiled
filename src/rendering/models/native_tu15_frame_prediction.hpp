#pragma once
#ifdef HALO2_ACCOUNT_NATIVE_SCALARS
#include "halo2/detail/native_frame_accounting.hpp"
#endif

#include "physics/runtime/physics_contact_runtime_internal.hpp"
#include "physics/runtime/native_tu15_frame_player_boundary.hpp"

namespace halo2::native_frame_prediction {
namespace player = native_frame_player;
namespace tick = native_object_tick_detail;
using enum tick::boundary::Register;
using player::Word;
using player::widen16;
using Half = std::uint16_t;
using Byte = std::uint8_t;

struct Block { std::int32_t count; Word data; };
struct Prediction { std::int16_t kind, index; Word datum; };
struct Model {
    std::byte unused[0x1c];
    Block groups, sections;
};
struct Group { Word unused[2]; Block entries; };
struct Reference { Word name; std::int16_t section; std::byte unused[10]; };
struct Section { std::byte unused[0x38]; std::byte resource[0x24]; };
static_assert(sizeof(Prediction) == 8 && offsetof(Prediction, datum) == 4);
static_assert(sizeof(Block) == 8 && offsetof(Model, groups) == 0x1c && offsetof(Model, sections) == 0x24);
static_assert(sizeof(Group) == 16 && offsetof(Group, entries) == 8);
static_assert(sizeof(Reference) == 16 && offsetof(Reference, section) == 4);
static_assert(sizeof(Section) == 0x5c && offsetof(Section, resource) == 0x38);

constexpr Word last(Word entry) {
    return entry == 0x171440 ? 0x1715a4 : 0x1718bb;
}

template<Word entry, class State, class Route, class Branch>
struct Resources : player::Frame<State, Route, entry, last(entry)> {
    using Base = player::Frame<State, Route, entry, last(entry)>;
    using Base::s;
    using Base::gp;
    using Base::flags;
    using Base::cursor;
    using Base::byte;
    using Base::push;
    using Base::slot;
    using Base::write;
    using Base::equal;
    using Base::greater;
    using Base::call;
    Branch branch;
    Resources(State &state, Word *pc, tick::Trace<State> *trace, Route route, Branch resolver)
        : Base(state, pc, trace, route), branch(resolver) {}

    template<class T = Word> Word read(Word pc, Word address) {
        if (cursor) *cursor = pc;
        if (const auto data = this->template ordinary<T>(address)) {
#ifdef HALO2_ACCOUNT_NATIVE_SCALARS
            execution_accounting::RequiredCall::copied(s.memory, address, sizeof(T));
#endif
            return *data;
        }
        return Base::read(pc, address, sizeof(T));
    }
    Word pop(Word pc) {
        const auto value = read(pc, gp[esp]);
        gp[esp] += 4;
        return value;
    }
    Word index(Word pc, Word address) { return widen16(read<Half>(pc, address)); }
    void tag_data(Word pc, Word &datum, Word table) {
        // Keep the masked and shifted register on a failed tag read.
        datum = flags.shift(flags.logic(datum & 0xffffu, 4), 4, 4);
        datum = read(pc, table + datum + 8);
    }

    // 171440. Bitmap mode two uses a required service even though this
    // unit also contains a local 3BCA0. Both bitmap requests ignore AL.
    void bitmap() {
        if (equal(Half(gp[edi]), 1, 2)) return;
        const bool external = equal(Half(gp[edi]), 2, 2);
        const Word site = external ? 0x17148c : 0x1714b6;
        const auto datum = external ? ecx : edx;
        const auto table = external ? edx : ecx;
        gp[datum] = read(site, gp[eax] + offsetof(Prediction, datum));
        gp[eax] = index(site + 3, gp[eax] + offsetof(Prediction, index));
        gp[table] = read(site + 7, 0x4f0414);
        gp[eax] = flags.product(gp[eax], 0x74);
        tag_data(site + 0x19, gp[datum], gp[table]);
        gp[eax] = flags.plus(gp[eax], read(site + 0x1d, gp[datum] + 0x48), 4);
        call(site + 0x20, external ? 0x3bca0 : 0x12f720);
    }
    void piece() {
        gp[ecx] = read(0x1714ee, gp[eax] + offsetof(Prediction, datum));
        gp[eax] = index(0x1714f1, gp[eax] + offsetof(Prediction, index));
        gp[edx] = read(0x1714f5, 0x4f0414);
        gp[eax] = flags.product(gp[eax], 0xb0);
        tag_data(0x17150a, gp[ecx], gp[edx]);
        gp[eax] = flags.plus(gp[eax], read(0x17150e, gp[ecx] + 0xa0), 4);
        gp[esi] = gp[eax] + 0x28;
        call(0x171517, 0x1307c0);
        gp[esi] = read(0x17151c, slot(20));
    }
    void request() {
        gp[eax] = read(0x171460, gp[esi] + offsetof(Block, data));
        const Word item = gp[eax] + gp[ebp] * Word(sizeof(Prediction));
        gp[ecx] = index(0x171463, item);
        flags.minus(gp[ecx], 8, 4);
        gp[eax] = item;
        byte(ebx, 1);
        if (!flags.cf && !flags.zf) return;
        // The table is data. Honor valid reordered selectors and preserve
        // both the branch resolver and switch errors for unknown targets.
        const Word target = branch(read(0x171475, 0x1715a8 + gp[ecx] * 4), s.image);
        switch (target) {
        case 0x17147c: return bitmap();
        case 0x1714e0:
            gp[eax] = read(0x1714e0, item + offsetof(Prediction, datum));
            push(0x1714e3, gp[eax]);
            call(0x1714e4, 0x1718c0);
            break;
        case 0x1714ee: piece(); break;
        case 0x171522:
            if (equal(Half(gp[edi]), 3, 2)) return;
            gp[ecx] = index(0x171528, item + offsetof(Prediction, index));
            gp[eax] = read(0x17152c, item + offsetof(Prediction, datum));
            call(0x17152f, 0x1715d0);
            break;
        case 0x171536:
        case 0x171548: {
            if (equal(Half(gp[edi]), 1, 2)) return;
            const auto reg = target == 0x171536 ? edx : eax;
            gp[reg] = index(target + 6, item + offsetof(Prediction, index));
            push(target + 10, gp[reg]);
            call(target + 11, target == 0x171536 ? 0x171610 : 0x171680);
            break;
        }
        case 0x17155a:
        case 0x171565:
            gp[edx] = index(target, item + offsetof(Prediction, index));
            call(target + 4, target == 0x17155a ? 0x1716f0 : 0x171750);
            break;
        case 0x171570:
            gp[eax] = read(0x171570, item + offsetof(Prediction, datum));
            push(0x171573, gp[edi]);
            call(0x171574, 0x1717b0);
            break;
        default: throw std::runtime_error("Required original solver dispatch target unavailable");
        }
        byte(ebx, gp[eax]);
    }
    void predict() {
        push(0x171440, gp[ecx]);
        push(0x171441, gp[ebp]);
        push(0x171442, gp[esi]);
        gp[esi] = read(0x171443, slot(16));
        gp[ecx] = read(0x171447, gp[esi]);
        byte(eax, 1);
        gp[ebp] = flags.logic(0, 4);
        flags.logic(gp[ecx], 4);
        write(0x17144f, slot(11), 1, 1);
        if (greater()) {
            push(0x171459, gp[ebx]);
            do {
                request();
                // The sticky success byte occupies the high byte of the
                // saved ECX. The first failing child causes two stores.
                byte(eax, read<Byte>(0x17157b, slot(15)));
                if (flags.logic(Byte(gp[eax]), 1)) {
                    flags.logic(Byte(gp[ebx]), 1);
                    write(0x171585, slot(15), 1, 1);
                }
                if (flags.zf) write(0x17158c, slot(15), 0, 1);
                gp[eax] = read(0x171591, gp[esi]);
                gp[ebp] = flags.increment(gp[ebp], 4, false);
                flags.minus(gp[ebp], gp[eax], 4);
            } while (flags.sf != flags.of);
            byte(eax, read<Byte>(0x17159c, slot(15)));
            gp[ebx] = pop(0x1715a0);
        }
        gp[esi] = pop(0x1715a1);
        gp[ebp] = pop(0x1715a2);
        gp[ecx] = pop(0x1715a3);
        pop(0x1715a4);
        gp[esp] += 4;
    }

    // 1717B0. Mode one walks signed section references inside groups.
    // Other modes submit every section. The child can change the block
    // counts or data pointers, so a view ends before each call.
    void submit(Word site) {
        gp[esi] = gp[eax] + offsetof(Section, resource);
        call(site, 0x1307c0);
        if (flags.logic(Byte(gp[ebx]), 1)) flags.logic(Byte(gp[eax]), 1);
        if (flags.zf) byte(ebx, flags.logic(0, 1));
        else byte(ebx, 1);
    }
    void finish(Word site) {
        gp[edi] = pop(site);
        gp[esi] = pop(site + 1);
        gp[ebp] = pop(site + 2);
        byte(eax, gp[ebx]);
        gp[ebx] = pop(site + 5);
        gp[esp] = flags.plus(gp[esp], 12, 4);
        pop(site + 9);
        gp[esp] += 4;
    }
    void sections() {
        constexpr Word count = offsetof(Model, sections), data = count + offsetof(Block, data);
        gp[eax] = read(0x1717d3, gp[ebp] + count);
        gp[edi] = flags.logic(0, 4);
        flags.minus(gp[eax], 0, 4);
        write(0x1717da, slot(32), 0);
        if (!greater()) return finish(0x1718b2);
        do {
            gp[eax] = read(0x1717e4, gp[ebp] + data);
            gp[eax] = flags.plus(gp[eax], gp[edi], 4);
            submit(0x1717ec);
            gp[eax] = read(0x1717ff, slot(32));
            gp[ecx] = read(0x171803, gp[ebp] + count);
            gp[eax] = flags.increment(gp[eax], 4, false);
            gp[edi] = flags.plus(gp[edi], sizeof(Section), 4);
            flags.minus(gp[eax], gp[ecx], 4);
            write(0x17180c, slot(32), gp[eax]);
        } while (flags.sf != flags.of);
        finish(0x171812);
    }
    void entries() {
        constexpr Word count = offsetof(Group, entries), data = count + offsetof(Block, data);
        write(0x171848, slot(32), gp[ecx]);
        do {
            gp[edx] = read(0x171850, gp[edi] + data);
            gp[eax] = read(0x171853, slot(32));
            gp[eax] = index(0x171857, gp[edx] + gp[eax] + offsetof(Reference, section));
            gp[edx] = read(0x17185c, gp[ebp] + offsetof(Model, sections) + offsetof(Block, data));
            gp[eax] = flags.product(gp[eax], sizeof(Section));
            gp[eax] = flags.plus(gp[eax], gp[edx], 4);
            submit(0x171867);
            gp[eax] = read(0x17187a, slot(20));
            gp[edx] = read(0x17187e, slot(32));
            gp[ecx] = read(0x171882, gp[edi] + count);
            gp[eax] = flags.increment(gp[eax], 4, false);
            gp[edx] = flags.plus(gp[edx], sizeof(Reference), 4);
            flags.minus(gp[eax], gp[ecx], 4);
            write(0x17188b, slot(20), gp[eax]);
            write(0x17188f, slot(32), gp[edx]);
        } while (flags.sf != flags.of);
        gp[ecx] = flags.logic(0, 4);
    }
    void groups() {
        constexpr Word count = offsetof(Model, groups), data = count + offsetof(Block, data);
        gp[eax] = read(0x17181e, gp[ebp] + count);
        gp[ecx] = flags.logic(0, 4);
        flags.minus(gp[eax], 0, 4);
        write(0x171825, slot(24), 0);
        if (!greater()) return finish(0x1718b2);
        write(0x17182f, slot(16), 0);
        do {
            gp[edi] = read(0x171833, gp[ebp] + data);
            gp[edx] = read(0x171836, slot(16));
            gp[eax] = read(0x17183a, gp[edi] + gp[edx] + offsetof(Group, entries));
            gp[edi] = flags.plus(gp[edi], gp[edx], 4);
            flags.minus(gp[eax], gp[ecx], 4);
            write(0x171842, slot(20), gp[ecx]);
            if (greater()) entries();
            gp[eax] = read(0x171897, slot(24));
            gp[esi] = read(0x17189b, slot(16));
            gp[edx] = read(0x17189f, gp[ebp] + count);
            gp[eax] = flags.increment(gp[eax], 4, false);
            gp[esi] = flags.plus(gp[esi], sizeof(Group), 4);
            flags.minus(gp[eax], gp[edx], 4);
            write(0x1718a8, slot(24), gp[eax]);
            write(0x1718ac, slot(16), gp[esi]);
        } while (flags.sf != flags.of);
        finish(0x1718b2);
    }
    void model() {
        gp[ecx] = read(0x1717b0, 0x4f0414);
        gp[esp] = flags.minus(gp[esp], 12, 4);
        push(0x1717b9, gp[ebx]);
        push(0x1717ba, gp[ebp]);
        gp[eax] = flags.shift(flags.logic(gp[eax] & 0xffffu, 4), 4, 4);
        flags.minus(read<Half>(0x1717c3, slot(24)), 1, 2);
        gp[ebp] = read(0x1717c9, gp[eax] + gp[ecx] + 8);
        push(0x1717cd, gp[esi]);
        push(0x1717ce, gp[edi]);
        byte(ebx, 1);
        if (flags.zf) groups();
        else sections();
    }
    void run() {
        static_assert(entry == 0x171440 || entry == 0x1717b0);
        if constexpr (entry == 0x171440) predict();
        else model();
    }
};

inline bool reference() {
    static const bool original = [] {
        const auto *p = std::getenv("HALO2_REFERENCE_FRAME_PREDICTION");
        return p && *p;
    }();
    return original;
}
inline bool verifying() {
    static const bool verify = [] {
        const auto *p = std::getenv("HALO2_VERIFY_FRAME_PREDICTION");
        return p && *p;
    }();
    return verify;
}
struct Summary : tick::Tally {
    std::atomic<std::uint64_t> hits{}, calls{}, resumed{};
    ~Summary() {
        std::fprintf(stderr, "TU1.5 resource prediction verified %llu calls, %llu accesses, "
            "%llu stores, %llu children, %llu continuations\n", (unsigned long long)calls.load(),
            (unsigned long long)accesses.load(), (unsigned long long)stores.load(),
            (unsigned long long)children.load(), (unsigned long long)resumed.load());
    }
};
inline Summary &summary() { static Summary value; return value; }

template<Word entry, class State, class Replay, class Services, class Branch>
Word run(State &s, Replay replay, Services routes, Branch branch) {
    Word *cursor;
    if (reference() || !player::admissible(s, cursor, entry, last(entry))) return player::none;
    using Owner = Resources<entry, State, Services, Branch>;
    try {
        if (!verifying()) Owner{s, cursor, nullptr, routes, branch}.run();
        else {
            auto &stats = summary();
            tick::execute(s, cursor, true, stats.hits, stats.calls, stats, replay,
                [&](State &v, Word *pc, tick::Trace<State> *trace) {
                    return Owner{v, pc, trace, routes, branch};
                });
        }
        return 0;
    } catch (player::Resume resume) {
        if (verifying()) ++summary().resumed;
        return resume.pc;
    }
}
} // namespace halo2::native_frame_prediction
