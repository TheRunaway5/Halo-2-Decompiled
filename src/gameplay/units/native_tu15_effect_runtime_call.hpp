#pragma once

// TU1.5 effect runtime in the death-cycle translation unit. Use the same
// guarded memory and child ABI as the other WorldState owners. A service can
// enable tracing on return, so each original return address is resumable.
#include "physics/runtime/native_tu15_frame_effect_datum.hpp"
#include "physics/runtime/native_tu15_move_contacts.hpp"
#include "physics/runtime/native_tu15_frame_effect_iterator.hpp"

namespace halo2::native_effect_runtime {
using namespace native_object_tick_detail::boundary;
using native_move_contacts::admitted;
using native_move_contacts::none;
using native_move_unit::Field;
using native_move_unit::product;
using native_move_unit::sum;
using Word = std::uint32_t;
using Spill = Word (*)(long double, std::uint16_t&);
using Resolve = Word (*)(Word, SourcePhysicsContactImage);
namespace fp = physics_world_runtime_detail;

constexpr Word definition_table = 0x4f0414, effect_pool = 0x4f720c, location_pool = 0x4f7208;
constexpr Word element_pool = 0x51df74, part_pool = 0x52d71c, random_state = 0x4f3cd8;
constexpr Word effect_size = 0x190, location_size = 0x3c, element_size = 0x54, part_size = 0x34;
constexpr Word effect_group = 0x65666665, sound_group = 0x736e6421, foot_group = 0x666f6f74;
constexpr Word one = 0x46a0d0;

template<Word Entry, Word End, class State, class Route>
struct Call : native_move_contacts::Contacts<Entry, End, State, Route> {
    using Base = native_move_contacts::Contacts<Entry, End, State, Route>;
    using Base::s;
    using Base::gp;
    using Base::flags;
    using Base::at;
    using Base::read;
    using Base::load;
    using Base::store;
    using Base::scalar;
    using Base::save;
    using Base::slot;
    using Base::finish;
    Spill spill_single;
    Resolve resolve;
    Call(State& v, Spill spill, Resolve branch, Route route)
        : Base(v, nullptr, nullptr, route), spill_single(spill), resolve(branch) {}
    void word(Word reg, Word bits) { gp[reg] = (gp[reg] & 0xffff0000) | (bits & 0xffff); }
    void byte(Word reg, Word pc, Word at) { set_low_byte(gp[reg], read(pc, at, 1)); }
    bool low(Word reg = eax) { return flags.logic(low_byte(gp[reg]), 1) != 0; }
    bool positive(Word value) {
        flags.logic(value, 4);
        return !flags.zf && !this->less();
    }
    Word index(Word value) { return flags.logic(value & 0xffff, 4); }
    Word offset(Word handle, Word stride) { return flags.product(index(handle), stride); }
    // Match Contacts::child through PUSH and the post-child policy check.
    Word allocate_handle(Word site) {
        const native_frame_effect_datum::Request request{site, gp[edx]};
        Word handle{};
        this->push(site, site + 5u);
        this->enter(0x16e6a0u, [&](State &state) {
            this->in_child = true;
            handle = native_frame_effect_datum::allocate(state, request, this->route, this->trace != nullptr);
            this->in_child = false;
        });
        if (!admitted<Entry, End>(s, this->cursor)) throw typename Base::Resume{site + 5u};
        return handle;
    }
    bool location_iterator(Word site) {
        if (this->trace || !native_frame_effect_transfer::Iterator::select(s, gp, flags, site)) return false;
        // The cursor publication can enable tracing. Resume the caller
        // exactly where the routed child would have returned to it.
        if (!admitted<Entry, End>(s, this->cursor)) {
            s.gp = gp;
            s.flags = flags;
            throw typename Base::Resume{site + 5u};
        }
        return true;
    }
    __m128 local(Word pc, Word offset) { return scalar(pc, gp[esp] + offset); }
    long double extended(Word pc, Word address) {
        return fp::ext(std::bit_cast<float>(load(pc, address)));
    }
    void single(Word pc, Word address, bool pop_value = true) {
        at(pc);
        store(pc, address, 4, spill_single(s.fp.st(0), s.fp.status));
        if (pop_value) s.fp.pop();
    }
    void compare_pop(Word pc) {
        at(pc);
        s.flags = flags;
        s.compare_and_pop(s.fp.st(1));
        flags = s.flags;
    }
    void discard(Word pc) {
        at(pc);
        (void)s.fp.st(0);
        s.fp.pop();
    }
    // Origin and transform buffers may overlap. REP instructions commit
    // each word before advancing the two addresses or decrementing ECX.
    template<bool Copy> void transfer(Word pc) {
        while (gp[ecx]) {
            const Word value = Copy ? load(pc, gp[esi]) : gp[eax];
            store(pc, gp[edi], 4, value);
            const Word delta = s.other_flags & 0x400 ? 0u - 4 : 4;
            if constexpr (Copy) gp[esi] += delta;
            gp[edi] += delta;
            --gp[ecx];
        }
    }
    Word random_word(Word state, Word pc, Word reg) {
        gp[reg] = load(pc, state + 4);
        gp[reg] = flags.product(gp[reg], 0x19660d);
        gp[reg] = flags.plus(gp[reg], 0x3c6ef35f, 4);
        store(pc + 15, state + 4, 4, gp[reg]);
        return flags.right(gp[reg], 16, 4, false);
    }
    template<class Body> Word run(Body body) {
        if (!admitted<Entry, End>(s, this->cursor)) return none;
        load();
        try {
            body();
        } catch (typename Base::Resume resume) {
            return resume.next;
        } catch (...) {
            if (!this->in_child) { s.gp = gp; s.flags = flags; }
            throw;
        }
        return 0;
    }
};
} // namespace halo2::native_effect_runtime
