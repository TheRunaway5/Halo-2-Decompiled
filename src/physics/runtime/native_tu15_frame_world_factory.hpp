#pragma once

#include "physics/runtime/native_tu15_frame_world_queries_boundary.hpp"
#include <cstdlib>

namespace halo2::native_frame_world_factory {
using namespace native_frame_world_queries;

inline bool reference_mode() {
    static const bool enabled = [] {
        const auto *p = std::getenv("HALO2_REFERENCE_FRAME_WORLD_FACTORY");
        return p && *p;
    }();
    return enabled;
}

template<class State> struct Factory : Queries<State> {
    using Base = Queries<State>;
    using Base::s;
    using Base::gp;
    using Base::flags;
    using Base::read;
    using Base::store;
    using Base::push;
    using Base::pop;
    using Base::finish;
    using Base::call;
    using Base::equal;
    using Base::test;

    Word byte(Word site, Word address) { return this->template read<Byte>(site, address); }
    Word half(Word site, Word address) { return this->template read<Half>(site, address); }
    Word signed_half(Word site, Word address) {
        return Word(std::int32_t(std::bit_cast<std::int16_t>(Half(half(site, address)))));
    }
    void low(unsigned reg, Word value) { s.set(reg, value, 1, 0); }
    bool less() const { return flags.sf != flags.of; }
    bool greater() const { return !flags.zf && !less(); }
    void shape_header(Word site, Word address, Word user, Word methods) {
        store(site, address + 8, user);
        store(site + 3, address, methods);
        store(site + 9, address + 6, 0x80, 2);
    }
    void shapes();
    void primitives();
    void polyhedra();
    void lists();
    void mopps();
    void phantoms();
    Word signed_byte(Word site, Word address) {
        return Word(std::int32_t(std::bit_cast<std::int8_t>(Byte(byte(site, address)))));
    }
    __m128 scalar(Word site, Word address) { return sse::scalar(read(site, address)); }
    bool different(__m128 left, __m128 right) {
        flags.scalar_compare(left, right, true);
        s.set(0, flags.bits() | 2u, 1, 8);
        flags.logic((gp[0] >> 8) & 0x44, 1);
        return flags.pf;
    }
    template<Word entry> void listener();
    template<bool angular> void velocity();
    void policy();
    void register_entity();
    void add_entity();
    void activate();
    void bind_body();
    void scale_policy();
    void exchange_policy();
    void initialize_island();
    void attach_entity();
    void assign_island();
    template<Word entry> void added();
    void broadphase_entity();
    void broadphase_phantom();
    void fixed_pairs();
    using Spill = Word (*)(long double, Half &);
    void rotation(Spill spill);
    __m128 vector(Word site, Word address) {
        this->at(site);
        return physics_step_detail::v(s.memory, address);
    }
    void store_vector(Word site, Word address, __m128 value) {
        physics_step_detail::vw(s.memory, s.observe, this->at(site), address, value);
    }
    void motion();
    template<Word entry> void static_motion();
    template<Word entry> void motion_derived();
    void dynamic_motion();
    void set_property() {
        gp[0] = read(0x3238a0, gp[4] + 4);
        store(0x3238a4, gp[1] + 44, gp[0]);
        finish(0x3238a7, 4);
    }
    void initialize_info();
    template<bool entity> void default_info();
    void default_body();
    void remove_property();
    void copy_properties();
    void set_owner();
    void collidable();
    void construct_entity();
    using Branch = Word (*)(Word, SourcePhysicsContactImage);
    void rigid_body();
    void dynamic_body();
    void choose_motion(Branch canonical_branch);
    bool use_box();
    void select_policy();
    void bounds();
    void increase_size() {
        gp[2] = read(0x320130, gp[1] + 20);
        gp[0] = read(0x320133, gp[4] + 4);
        gp[2] = flags.plus(gp[2], gp[0], 4);
        store(0x320139, gp[1] + 20, gp[2]);
        finish(0x32013c, 4);
    }
};

template<Word canonical, Word first, Word last, class State, class Method>
Word run(State &s, typename Queries<State>::Child child, Method method,
         std::span<const Word> remap_sites = {}) {
    Factory<State> frame{{s, child, first, last, first - canonical}};
    frame.remap_sites = remap_sites;
    if (reference_mode() || !frame.admit()) return none;
    try {
        method(frame);
        return 0;
    } catch (Resume resume) {
        return resume.pc;
    }
}
} // namespace halo2::native_frame_world_factory

#include "physics/runtime/native_tu15_frame_world_factory_shapes.hpp"
#include "physics/runtime/native_tu15_frame_world_factory_bodies.hpp"
#include "physics/runtime/native_tu15_frame_world_factory_islands.hpp"
#include "physics/runtime/native_tu15_frame_world_factory_broadphase.hpp"
#include "physics/runtime/native_tu15_frame_world_factory_motion.hpp"
#include "physics/runtime/native_tu15_frame_world_factory_properties.hpp"
#include "physics/runtime/native_tu15_frame_world_factory_rigid.hpp"
