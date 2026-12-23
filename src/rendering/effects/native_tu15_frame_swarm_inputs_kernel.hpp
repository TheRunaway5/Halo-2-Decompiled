#pragma once
#include "rendering/effects/native_tu15_frame_swarm_inputs.hpp"
#include "rendering/effects/native_tu15_particle_swarm_step_flocking_systems.hpp"
#include "rendering/effects/native_tu15_frame_particle_direction_kernel.hpp"
#include "rendering/effects/native_tu15_effect_owners.hpp"

namespace halo2::native_frame_swarm_inputs {
namespace effect = native_effect_owner_detail;
namespace properties = native_effects::particle_inputs;
namespace flock = native_particle_swarm_step_flocking;
namespace vector = native_frame_particle_direction;
using Window = SourceRuntimeNativeWriteWindow;
using Owner = native_frame_tick::Owner;
using Services = SourcePhysicsWorldRuntimeServices;
using Bytes = std::span<const std::byte>;
using namespace native_object_tick_detail::boundary;

inline bool reference() {
    static const bool disabled = [] {
        for (const auto *key : {"HALO2_REFERENCE_FRAME_SWARM_INPUTS", "HALO2_REFERENCE_PARTICLE_SWARM_STEP_FLOCKING",
                "HALO2_VERIFY_PARTICLE_SWARM_STEP_FLOCKING", "HALO2_REFERENCE_DIRECT_WRITE_FUSION",
                "HALO2_REFERENCE_SOURCE_CALL_WORD_STORES", "HALO2_REFERENCE_WRITE_DISPATCH",
                "HALO2_REFERENCE_SMALL_MEMORY_TRANSFERS", "HALO2_REFERENCE_SCALAR_VECTOR_READS"})
            if (const auto *p = std::getenv(key); p && *p) return true;
        return vector::reference();
    }();
    return disabled;
}
struct Counts {
    unsigned long long calls{}, swarm{}, particle{}, empty{}, properties{}, scratch{}, stores{}, policy{},
                       inputs{}, writes{}, faults{};
    ~Counts() {
        if (calls) std::fprintf(stderr, "Native swarm inputs: calls=%llu swarm=%llu particle=%llu empty=%llu "
            "properties=%llu scratch=%llu stores=%llu policy=%llu inputs=%llu writes=%llu faults=%llu\n",
            calls, swarm, particle, empty, properties, scratch, stores, policy, inputs, writes, faults);
    }
};
inline Counts *metrics() {
    static const bool enabled = std::getenv("HALO2_NATIVE_FRAME_TICK_STATS") != nullptr;
    if (!enabled) return nullptr;
    thread_local Counts counts;
    return &counts;
}

#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
// 2C3840 owns the property vector at [top+70,top+B4). It cannot
// overwrite a saved register, argument, or 252100's vector below top.
// At maximum depth the caller pushed 24 bytes, 176A40 saved 16,
// 252100 uses 32 and 4EFA0 uses another eight.
struct Layout {
    static constexpr Word depth = 80;
    static constexpr Word extent = depth + 0xbcu;
    static_assert(0x70u + properties::input_count * 4u == 0xb4u);
};

template<class Writer> struct InputStack {
    static constexpr Word depth = Layout::depth;
    Word top;
    Bytes data;
    Word &pc;
    Writer &writes;
    std::array<Word,2> constants;
    Word input_mask{}, emitter{}, location{}, particle{}, outputs{}, scratch{};

    Word cached(Word site, Word address) {
        pc = site;
        Word value;
        std::memcpy(&value, data.data() + (address - (top - depth)), sizeof value);
        return value;
    }
    void put(Word site, Word address, Word value) {
        pc = site;
        writes(address,value);
    }

    void publish(Source kind, Registers &g, Flags &flags) {
        outputs = top + 0x70u;
        if (kind == Source::swarm) {
            g[edx] = outputs;
            emitter = g[eax];
            location = particle = g[ecx];
            put(0x2c389cu, top-4u, outputs);
            put(0x2c389du, top-8u, particle);
            put(0x2c389eu, top-12u, location);
            put(0x2c389fu, top-16u, emitter);
            input_mask = g[esi] = flags.logic(g[esi] & flock::kEvalGlobalMask, 4);
            put(0x2c38a6u, top-20u, input_mask);
            put(0x2c38a7u, top-24u, 0x2c38acu);
        } else {
            particle = g[eax];
            location = g[edx];
            put(0x2c3929u, top-4u, outputs);
            const auto evaluated = cached(0x2c392au, top+0xb4u);
            put(0x2c3931u, top-8u, particle);
            emitter = g[eax] = cached(0x2c3932u, top+0xb8u);
            put(0x2c3939u, top-12u, location);
            g[esi] = flags.logic(g[esi] & flock::kEvalPerParticleMask, 4);
            put(0x2c3942u, top-16u, emitter);
            input_mask = g[ecx] = flags.logic(~evaluated & g[esi], 4);
            put(0x2c3945u, top-20u, input_mask);
            put(0x2c3946u, top-24u, 0x2c394bu);
        }
        g[esp] = top-24u;
    }

    // 4EFA0 receives a vector in this same stack. Keep its exact
    // rounding, changes to status, and separately ordered stores.
    template<class Parent>
    void direction(Parent &p, Word site) {
        const auto sp = p.gp[esp];
        const vector::Direction product(p.s, data.subspan(sp+4u-(top-depth),12u), constants);
        product.write(site, sp, [&](Word at, Word address, Word value) { put(at, address, value); });
        scratch += product.scaled ? 6u : 3u;
        p.gp[eax] = p.gp[ecx];
        p.gp[ecx] = product.length;
        p.flags = product.flags;
        p.s.fp.status = p.s.fp.word();
        pc = 0x4effdu;
        if (auto *stats = vector::metrics()) {
            // This path completes 4EFA0 without entering the ordinary normalizer.
            ++stats->calls;
            ++(site == 0x252289u ? stats->animation : stats->rotation);
            stats->scaled += product.scaled;
            stats->stores += product.scaled ? 6 : 3;
        }
    }
};

// Only the six stack roles and the return records are forwarded. The
// shared property implementation still reads each particle, effect and
// camera field at its original point, including aliases of earlier outputs.
template<class Stack>
struct Prepared final : effect::ParticleInputs<State, Stack> {
    using Base = effect::ParticleInputs<State, Stack>;
    using Base::child;
    using Base::gp;
    using Base::s;
    using Base::looping;
    using Base::load;
    using Base::test32;
    using Base::reached;
    using Base::finish_value;
    using Base::publish;
    Word remaining{}, selected{};
    Prepared(State &state, Stack &stack) : Base(state, &stack.pc, nullptr, stack) {}

    Word read(Word at, Word address, unsigned width) {
        if (width == 4 && address >= child.top-Stack::depth && address <= child.top+0xb8u)
            return child.cached(at,address);
        return Base::read(at,address,width);
    }
    void store(Word at, Word address, unsigned width, Word value) {
        if (width != 4) throw std::logic_error("Unexpected swarm store width");
        if (address < child.top) ++child.scratch;
        child.put(at,address,value);
    }
    void save(Word site, Word value) {
        gp[esp] -= 4;
        child.put(site,gp[esp],value);
    }
    Word mask() {
        save(0x176a40u,gp[ebx]);
        gp[ebx] = remaining = child.input_mask;
        if (!remaining) reached(effect::sa_empty);
        return remaining;
    }
    Word outputs() { save(0x176a47u,gp[ebp]); return child.outputs; }
    void clear_input() { child.put(0x176a4cu,child.top-4u,0); }
    Word pending() {
        if (!looping) {
            save(0x176a56u,gp[esi]);
            save(0x176a57u,gp[edi]);
            looping = true;
        }
        reached(effect::sa_value);
        return remaining;
    }
    void keep_input(Word i) { child.put(0x176a65u,child.top-4u,selected=i); }
    Word input() const { return selected; }
    Word particle() const { return child.particle; }
    Word location() { return gp[edx] = child.location; }
    Word emitter() { return gp[ecx] = child.emitter; }
    void keep_pending(const properties::Kept &kept) {
        remaining = gp[ebx] = kept.remaining;
        gp[eax] = kept.input;
        child.put(0x176a88u,child.top-20u,remaining);
    }
    void enter_value() {
        save(0x176a8cu,0x176a91u);
        gp[esp] -= 0x1cu;
        s.xmm[0] = s.xmm[1] = _mm_setzero_ps();
    }
    void return_from_value(const properties::InputResult &result) {
        child.pc = finish_value(result);
        gp[esp] += 4;
    }
    void evaluate() {
        load();
        const auto saved = gp;
        effect::Memory<Prepared> memory{{*this}};
        properties::run(memory,*this);
        test32(gp[ebx]);
        for (const auto i : {ebx,ebp,esi,edi}) gp[i] = saved[i];
        gp[esp] = child.top;
        publish(0x176a9fu);
        effect::coverage().fetch_or(this->hit, std::memory_order_relaxed);
    }
};
#endif

template<class World> class Scope {
    const Owner owner;
    const Services &services;
    const World &world;
    const Provider *previous = Provider::current;
    const Provider provider{this, [](const void *self, State &s, Word *pc, Registers &g, Flags &f, Source source) {
        return static_cast<const Scope *>(self)->invoke(s,pc,g,f,source);
    }};

    bool invoke(State &s, Word *pc, Registers &g, Flags &f, Source kind) const {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
        auto *stats = metrics();
        if (stats) ++stats->calls;
        const auto decline = [&](auto field) {
            if (stats) ++(stats->*field);
            return false;
        };
        if (!effect::backend || std::endian::native != std::endian::little ||
            !native_motion_transfer::admit(world,owner,services,s,pc))
            return decline(&Counts::policy);
        const auto top = g[esp];
        if ((top & 3u) || top < Layout::depth || top-Layout::depth < owner.low ||
            std::uint64_t(top)+0xbcu > owner.high) return decline(&Counts::inputs);
        const auto start = top-Layout::depth;
        auto &bank = owner.bank;
        const auto bytes = bank.try_write_extent(start,Layout::extent);
        if (!bytes || !owner.unwatched(owner.receipts,start,Layout::extent))
            return decline(&Counts::writes);
        const auto constants = native_motion_transfer::constants<vector::logic::one_constant,
            vector::logic::zero_constant>(bank,*bytes,pc);
        if (!constants) return decline(&Counts::inputs);
        Window window(bank,{start,Layout::extent},owner.serial,std::array{owner.receipts},Window::SwarmStack{});
        if (!window) return decline(&Counts::writes);
        auto write = [&](Word address, Word value) { window.marked_store<0>(address,value); };
        InputStack<decltype(write)> stack{top,*bytes,*pc,write,*constants};
        stack.publish(kind,g,f);
        s.gp = g;
        s.flags = f;
        try {
            Prepared frame(s,stack);
            frame.evaluate();
        } catch (...) {
            if (stats) ++stats->faults;
            throw;
        }
        g = s.gp;
        f = s.flags;
        if (stats) {
            ++(kind == Source::swarm ? stats->swarm : stats->particle);
            const auto count = std::popcount(stack.input_mask);
            stats->empty += !count;
            stats->properties += count;
            stats->stores += window.writes();
            stats->scratch += stack.scratch;
        }
        return true;
#else
        return false;
#endif
    }
public:
    Scope(Owner authority, const Services &active, const World &context)
        : owner(authority), services(active), world(context) {
        Provider::current = previous || reference() ? nullptr : &provider;
    }
    Scope(const Scope &) = delete;
    Scope &operator=(const Scope &) = delete;
    ~Scope() { Provider::current = previous; }
};
} // namespace halo2::native_frame_swarm_inputs
