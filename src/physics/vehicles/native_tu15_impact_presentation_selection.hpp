#pragma once

#include "physics/runtime/native_tu15_two_bone_solve.hpp"
#include "halo2/multiplayer_sound_listeners_tu15.hpp"
#include <bit>

namespace halo2::native_tu15_impact_presentation_selection {
namespace detail {

enum Register { eax, ecx, edx, ebx, esp, ebp, esi, edi };

template<class State>
class Selection {
    State &state_;
    decltype(State::gp) &gp_ = state_.gp;
    decltype(State::flags) &flags_ = state_.flags;
    static constexpr std::uint32_t none = 0xffffffffu;

    void mark(std::uint32_t pc) {
        if (state_.services.instruction) state_.services.instruction(pc);
    }
    std::uint32_t slot(std::uint32_t offset) const { return gp_[esp] + offset; }
    std::uint32_t load(std::uint32_t pc, std::uint32_t address, unsigned bytes = 4) {
        mark(pc);
        return physics_step_detail::r(state_.memory, address, bytes);
    }
    void store(std::uint32_t pc, std::uint32_t address, std::uint32_t value) {
        mark(pc);
        physics_step_detail::w(state_.memory, state_.observe, pc, address, 4, value);
    }
    void push(std::uint32_t pc, std::uint32_t value) {
        mark(pc);
        native_two_bone_solve::push_word(state_, pc, value);
    }

    void select_material() {
        mark(0x18b1e6u);
        if (flags_.zf) return;
        mark(0x18b1e8u); flags_.minus(state_.reg(esi, 2, 0), state_.reg(ebp, 2, 0), 2);
        mark(0x18b1ebu);
        if (flags_.sf != flags_.of) return;
        gp_[ecx] = load(0x18b1edu, 0x4ecc1cu);
        gp_[edi] = load(0x18b1f3u, gp_[ecx] + 0x150u);
        mark(0x18b1f9u);
        gp_[eax] = std::uint32_t(std::int32_t(std::bit_cast<std::int16_t>(std::uint16_t(gp_[esi]))));
        mark(0x18b1fcu); flags_.minus(gp_[eax], gp_[edi], 4);
        mark(0x18b1feu);
        if (flags_.sf == flags_.of) return;
        gp_[edi] = load(0x18b200u, gp_[ecx] + 0x154u);
        mark(0x18b206u); gp_[eax] = flags_.product(gp_[eax], 0xb4u);
        mark(0x18b20cu); gp_[eax] = flags_.plus(gp_[eax], gp_[edi], 4);
        store(0x18b20eu, slot(0xcu), gp_[eax]);
    }

    void initialize() {
        mark(0x18b1d0u); gp_[esp] = flags_.minus(gp_[esp], 0x1cu, 4);
        push(0x18b1d3u, gp_[ebp]);
        push(0x18b1d4u, gp_[esi]);
        gp_[esi] = load(0x18b1d5u, slot(0x34u));
        mark(0x18b1d9u); gp_[ebp] = flags_.logic(0, 4);
        mark(0x18b1dbu); gp_[edx] = flags_.logic(none, 4);
        mark(0x18b1deu); flags_.minus(state_.reg(esi, 2, 0), state_.reg(edx, 2, 0), 2);
        push(0x18b1e1u, gp_[edi]);
        store(0x18b1e2u, slot(0xcu), gp_[ebp]);
        select_material();

        gp_[eax] = load(0x18b212u, slot(0x3cu));
        mark(0x18b216u); flags_.minus(gp_[eax], 13, 4);
        store(0x18b219u, slot(0x10u), 14);
        mark(0x18b221u);
        if (!flags_.zf) store(0x18b223u, slot(0x10u), gp_[eax]);
        state_.set(ecx, load(0x18b227u, slot(0x2cu), 1), 1, 0);
        mark(0x18b22bu); flags_.logic(state_.reg(ecx, 1, 0), 1);
        store(0x18b22du, slot(0x18u), gp_[edx]);
        store(0x18b231u, slot(0x1cu), gp_[edx]);
        store(0x18b235u, slot(0x14u), gp_[edx]);
        store(0x18b239u, slot(0x38u), gp_[edx]);
        store(0x18b23du, slot(0x20u), gp_[edx]);
        store(0x18b241u, slot(0x24u), gp_[edx]);
    }

    template<class Radius, class Proximity>
    bool in_range(Radius &radius, Proximity &proximity) {
        mark(0x18b245u);
        if (!flags_.zf) return true;
        push(0x18b247u, 0x18b24cu);
        radius(state_);
        gp_[edi] = load(0x18b24cu, slot(0x30u));
        mark(0x18b250u); gp_[eax] = flags_.logic(0, 4);
        push(0x18b252u, 0x18b257u);
        proximity(state_);
        const auto ears=MultiplayerSoundListenersTu15::remote(state_.memory);
        if(!state_.reg(eax,1,0) && !ears.empty()) {
            const auto coord=[&](unsigned offset) {
                return physics_step_detail::f(physics_step_detail::r(state_.memory,gp_[edi]+offset,4));
            };
            // 1755B0 leaves its original squared radius in XMM3.
            if(MultiplayerSoundListenersTu15::impact_in_range(ears,{coord(0),coord(4),coord(8)},
                    _mm_cvtss_f32(state_.xmm[3])))state_.set(eax,1,1,0);
        }
        mark(0x18b257u); flags_.logic(state_.reg(eax, 1, 0), 1);
        mark(0x18b259u);
        return !flags_.zf;
    }

    template<class DefinitionEffect>
    bool lookup_definition(DefinitionEffect &effect) {
        mark(0x18b25fu); flags_.minus(gp_[ebx], none, 4);
        mark(0x18b262u);
        if (flags_.zf) return false;
        gp_[edx] = load(0x18b264u, slot(0x10u));
        push(0x18b268u, gp_[esi]);
        mark(0x18b269u); gp_[eax] = flags_.logic(0, 4);
        mark(0x18b26bu); gp_[ecx] = gp_[ebx];
        push(0x18b26du, 0x18b272u);
        effect(state_);
        gp_[edx] = load(0x18b272u, slot(0x3cu));
        mark(0x18b276u); gp_[edi] = gp_[eax];
        push(0x18b278u, gp_[esi]);
        mark(0x18b279u); gp_[eax] = 1;
        mark(0x18b27eu); gp_[ecx] = gp_[ebx];
        push(0x18b280u, 0x18b285u);
        effect(state_);
        mark(0x18b285u); flags_.logic(gp_[edi], 4);
        mark(0x18b287u); gp_[ebp] = gp_[eax];
        mark(0x18b289u);
        return !flags_.zf;
    }

    template<class MaterialEffect>
    void lookup_primary_material(MaterialEffect &effect) {
        gp_[eax] = load(0x18b28bu, slot(0x10u));
        gp_[ecx] = load(0x18b28fu, slot(0x34u));
        push(0x18b293u, gp_[esi]);
        push(0x18b294u, gp_[eax]);
        push(0x18b295u, gp_[ecx]);
        mark(0x18b296u); gp_[eax] = flags_.logic(0, 4);
        push(0x18b298u, 0x18b29du);
        effect(state_);
        mark(0x18b29du); gp_[edi] = gp_[eax];
    }

    template<class MaterialEffect>
    void lookup_secondary_material(MaterialEffect &effect) {
        mark(0x18b29fu); flags_.logic(gp_[ebp], 4);
        mark(0x18b2a1u);
        if (!flags_.zf) {
            gp_[esi] = load(0x18b2bcu, slot(0x3cu));
            return;
        }
        gp_[edx] = load(0x18b2a3u, slot(0x34u));
        push(0x18b2a7u, gp_[esi]);
        gp_[esi] = load(0x18b2a8u, slot(0x40u));
        push(0x18b2acu, gp_[esi]);
        push(0x18b2adu, gp_[edx]);
        mark(0x18b2aeu); gp_[eax] = 1;
        push(0x18b2b3u, 0x18b2b8u);
        effect(state_);
        mark(0x18b2b8u); gp_[ebp] = gp_[eax];
        mark(0x18b2bau);
    }

    bool primary_override() {
        const auto enabled = load(0x18b2c4u, gp_[edi] + 0x16u, 1);
        flags_.minus(enabled, 1, 1);
        gp_[eax] = load(0x18b2c8u, slot(0x40u));
        mark(0x18b2ccu);
        if (!flags_.zf) return false;
        mark(0x18b2ceu); flags_.minus(gp_[eax], none, 4);
        mark(0x18b2d1u);
        if (flags_.zf) return false;
        mark(0x18b2d3u); flags_.minus(gp_[esi], 13, 4);
        mark(0x18b2d6u);
        if (flags_.sf == flags_.of) {
            mark(0x18b2d8u); flags_.minus(gp_[esi], 14, 4);
            mark(0x18b2dbu);
            if (flags_.zf || flags_.sf != flags_.of) {
                gp_[ecx] = load(0x18b2ddu, slot(0xcu));
                gp_[edx] = load(0x18b2e1u, gp_[ecx] + 0x54u);
                gp_[ecx] = load(0x18b2e4u, gp_[edi] + 4u);
                store(0x18b2e7u, slot(0x14u), gp_[edx]);
                gp_[edx] = load(0x18b2ebu, gp_[edi] + 0xcu);
                store(0x18b2eeu, slot(0x18u), gp_[ecx]);
                store(0x18b2f2u, slot(0x20u), gp_[edx]);
                mark(0x18b2f6u);
                return true;
            }
        }
        gp_[ecx] = load(0x18b2f8u, slot(0xcu));
        gp_[edx] = load(0x18b2fcu, gp_[ecx] + gp_[eax] * 8u + 0x3cu);
        store(0x18b300u, slot(0x14u), gp_[edx]);
        return false;
    }

    void resolve_primary() {
        mark(0x18b2c0u); flags_.logic(gp_[edi], 4);
        mark(0x18b2c2u);
        if (flags_.zf) {
            gp_[eax] = load(0x18b314u, slot(0x40u));
            return;
        }
        if (primary_override()) return;
        gp_[ecx] = load(0x18b304u, gp_[edi] + 4u);
        gp_[edx] = load(0x18b307u, gp_[edi] + 0xcu);
        store(0x18b30au, slot(0x18u), gp_[ecx]);
        store(0x18b30eu, slot(0x20u), gp_[edx]);
        mark(0x18b312u);
    }

    void select_secondary_override() {
        mark(0x18b327u); flags_.minus(gp_[esi], 13, 4);
        mark(0x18b32au);
        if (flags_.sf == flags_.of) {
            mark(0x18b32cu); flags_.minus(gp_[esi], 14, 4);
            mark(0x18b32fu);
            if (flags_.zf || flags_.sf != flags_.of) {
                mark(0x18b331u); gp_[eax] = gp_[esi];
                mark(0x18b333u); gp_[eax] = flags_.minus(gp_[eax], 13, 4);
                mark(0x18b336u);
                if (flags_.zf) {
                    gp_[edx] = load(0x18b34bu, slot(0xcu));
                    gp_[eax] = load(0x18b34fu, gp_[edx] + 0x94u);
                    store(0x18b355u, slot(0x38u), gp_[eax]);
                    mark(0x18b359u);
                    return;
                }
                mark(0x18b338u); gp_[eax] = flags_.increment(gp_[eax], 4, true);
                mark(0x18b339u);
                if (!flags_.zf) return;
                gp_[eax] = load(0x18b33bu, slot(0xcu));
                gp_[ecx] = load(0x18b33fu, gp_[eax] + 0x8cu);
                store(0x18b345u, slot(0x38u), gp_[ecx]);
                mark(0x18b349u);
                return;
            }
        }
        gp_[ecx] = load(0x18b35bu, slot(0xcu));
        gp_[edx] = load(0x18b35fu, gp_[ecx] + gp_[eax] * 8u + 0x74u);
        store(0x18b363u, slot(0x38u), gp_[edx]);
    }

    void resolve_secondary() {
        mark(0x18b318u); flags_.logic(gp_[ebp], 4);
        mark(0x18b31au);
        if (flags_.zf) return;
        const auto enabled = load(0x18b31cu, gp_[ebp] + 0x16u, 1);
        flags_.minus(enabled, 1, 1);
        mark(0x18b320u);
        if (flags_.zf) {
            mark(0x18b322u); flags_.minus(gp_[eax], none, 4);
            mark(0x18b325u);
            if (!flags_.zf) select_secondary_override();
        }
        gp_[eax] = load(0x18b367u, gp_[ebp] + 4u);
        gp_[ecx] = load(0x18b36au, gp_[ebp] + 0xcu);
        store(0x18b36du, slot(0x1cu), gp_[eax]);
        store(0x18b371u, slot(0x24u), gp_[ecx]);
    }

    void publish_value(std::uint32_t branch_pc, std::uint32_t load_pc,
                       std::uint32_t offset, unsigned reg, std::uint32_t store_pc) {
        mark(branch_pc);
        if (flags_.zf) return;
        gp_[reg] = load(load_pc, slot(offset));
        store(store_pc, gp_[eax], gp_[reg]);
    }

    void publish() {
        gp_[eax] = load(0x18b375u, slot(0x44u));
        mark(0x18b379u); flags_.logic(gp_[eax], 4);
        mark(0x18b37bu); gp_[edi] = state_.pop();
        mark(0x18b37cu); gp_[esi] = state_.pop();
        mark(0x18b37du); gp_[ebp] = state_.pop();
        publish_value(0x18b37eu, 0x18b380u, 0xcu, edx, 0x18b384u);
        gp_[eax] = load(0x18b386u, slot(0x3cu));
        mark(0x18b38au); flags_.logic(gp_[eax], 4);
        publish_value(0x18b38cu, 0x18b38eu, 0x10u, ecx, 0x18b392u);
        gp_[eax] = load(0x18b394u, slot(0x40u));
        mark(0x18b398u); flags_.logic(gp_[eax], 4);
        publish_value(0x18b39au, 0x18b39cu, 8u, edx, 0x18b3a0u);
        gp_[eax] = load(0x18b3a2u, slot(0x44u));
        mark(0x18b3a6u); flags_.logic(gp_[eax], 4);
        publish_value(0x18b3a8u, 0x18b3aau, 0x2cu, ecx, 0x18b3aeu);
        gp_[eax] = load(0x18b3b0u, slot(0x48u));
        mark(0x18b3b4u); flags_.logic(gp_[eax], 4);
        publish_value(0x18b3b6u, 0x18b3b8u, 0x14u, edx, 0x18b3bcu);
        gp_[eax] = load(0x18b3beu, slot(0x4cu));
        mark(0x18b3c2u); flags_.logic(gp_[eax], 4);
        publish_value(0x18b3c4u, 0x18b3c6u, 0x18u, ecx, 0x18b3cau);
        mark(0x18b3ccu); gp_[esp] = flags_.plus(gp_[esp], 0x1cu, 4);
        mark(0x18b3cfu); state_.pop(); gp_[esp] += 48u;
    }

public:
    explicit Selection(State &state) : state_(state) {}

    template<class Radius, class Proximity, class DefinitionEffect, class MaterialEffect>
    void select(Radius radius, Proximity proximity, DefinitionEffect definition, MaterialEffect material) {
        initialize();
        if (in_range(radius, proximity)) {
            if (!lookup_definition(definition)) lookup_primary_material(material);
            lookup_secondary_material(material);
            resolve_primary();
            resolve_secondary();
        }
        publish();
    }
};

} // namespace detail

template<class State, class Radius, class Proximity, class DefinitionEffect, class MaterialEffect>
void select(State &state, Radius radius, Proximity proximity, DefinitionEffect definition, MaterialEffect material) {
    detail::Selection<State>{state}.select(radius, proximity, definition, material);
}

} // namespace halo2::native_tu15_impact_presentation_selection
