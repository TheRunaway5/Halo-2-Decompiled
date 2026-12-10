#pragma once

#include "physics/runtime/native_tu15_two_bone_solve.hpp"
#include <bit>

namespace halo2::native_tu15_impact_effect_material {
namespace detail {

enum Register { eax, ecx, edx, ebx, esp, ebp, esi, edi };

template<class State>
class Lookup {
    State &state_;
    decltype(State::gp) &gp_ = state_.gp;
    decltype(State::flags) &flags_ = state_.flags;
    static constexpr std::uint32_t none = 0xffffffffu;

    void at(std::uint32_t pc) {
        if (state_.services.instruction) state_.services.instruction(pc);
    }
    std::uint32_t stack(std::uint32_t offset) const { return gp_[esp] + offset; }
    std::uint32_t read(std::uint32_t pc, std::uint32_t address, unsigned width = 4) {
        at(pc);
        return physics_step_detail::r(state_.memory, address, width);
    }
    void write(std::uint32_t pc, std::uint32_t address, std::uint32_t value, unsigned width = 4) {
        at(pc);
        physics_step_detail::w(state_.memory, state_.observe, pc, address, width, value);
    }
    void push(std::uint32_t pc, std::uint32_t value) {
        at(pc);
        native_two_bone_solve::push_word(state_, pc, value);
    }
    void pop(std::uint32_t pc, unsigned reg) {
        at(pc);
        gp_[reg] = state_.pop();
    }
    void finish(std::uint32_t pc, unsigned arguments) {
        at(pc);
        state_.pop();
        gp_[esp] += arguments;
    }
    static std::uint32_t signed_word(std::uint32_t value) {
        return std::uint32_t(std::int32_t(std::bit_cast<std::int16_t>(std::uint16_t(value))));
    }

    bool category_has_rows() {
        at(0x18aea0u); flags_.minus(gp_[edx], gp_[ebx], 4);
        at(0x18aea2u);
        if (flags_.sf == flags_.of) return false;
        at(0x18aea4u); flags_.logic(gp_[edi], 4);
        gp_[ebp] = read(0x18aea6u, gp_[esi] + 4u);
        at(0x18aea9u); gp_[ecx] = gp_[edx] * 3u;
        at(0x18aeacu); gp_[ecx] = gp_[ebp] + gp_[ecx] * 8u;
        at(0x18aeb0u);
        if (flags_.zf) {
            gp_[ebp] = read(0x18aeb2u, gp_[ecx] + 8u);
            at(0x18aeb5u);
        } else {
            gp_[ebp] = read(0x18aeb7u, gp_[ecx] + 0x10u);
        }
        at(0x18aebau); flags_.logic(gp_[ebp], 4);
        at(0x18aebcu);
        return !flags_.zf && flags_.sf == flags_.of;
    }

    bool next_category() {
        at(0x18aebeu); gp_[edx] = flags_.plus(gp_[edx], 0xfffffff3u, 4);
        at(0x18aec1u); gp_[ecx] = flags_.logic(none, 4);
        at(0x18aec4u); flags_.minus(gp_[edx], 7, 4);
        at(0x18aec7u);
        if (flags_.cf || flags_.zf) {
            switch (const auto site = read(0x18aec9u, 0x18aefcu + gp_[edx] * 4u)) {
            case 0x18aed0u: at(site); gp_[ecx] = 15; at(0x18aed5u); break;
            case 0x18aed7u: at(site); gp_[ecx] = 16; at(0x18aedcu); break;
            case 0x18aedeu: at(site); gp_[ecx] = 19; at(0x18aee3u); break;
            case 0x18aee5u: at(site); gp_[ecx] = 14; break;
            case 0x18aeeau: break;
            default: throw std::runtime_error("Required TU1.5 environment dispatch target unavailable");
            }
        }
        at(0x18aeeau); flags_.minus(gp_[ecx], none, 4);
        at(0x18aeedu); gp_[edx] = gp_[ecx];
        at(0x18aeefu);
        return !flags_.zf;
    }

    void initialize_material_rows() {
        push(0x18add0u, gp_[ecx]);
        push(0x18add1u, gp_[ebx]);
        at(0x18add2u); flags_.logic(gp_[edx], 4);
        push(0x18add4u, gp_[ebp]);
        gp_[ebp] = read(0x18add5u, stack(0x10u));
        at(0x18add9u); state_.set(eax, flags_.zf, 1, 0);
        at(0x18addcu); gp_[edx] = flags_.logic(0, 4);
        at(0x18addeu); flags_.logic(state_.reg(eax, 1, 0), 1);
        push(0x18ade0u, gp_[esi]);
        push(0x18ade1u, gp_[edi]);
        write(0x18ade2u, stack(0x18u), state_.reg(eax, 1, 0), 1);
        write(0x18ade6u, stack(0x10u), gp_[edx]);
        at(0x18adeau);
        if (flags_.zf) {
            gp_[eax] = read(0x18adf1u, gp_[ebp] + 0x10u);
        } else {
            gp_[eax] = read(0x18adecu, gp_[ebp] + 8u);
            at(0x18adefu);
        }
        state_.set(edi, read(0x18adf4u, stack(0x1cu), 2), 2, 0);
        at(0x18adf9u);
    }

    bool material_row() {
        at(0x18ae00u); flags_.minus(state_.reg(edi, 2, 0), 0xffffu, 2);
        at(0x18ae04u);
        if (flags_.zf) return false;
        at(0x18ae06u); flags_.logic(state_.reg(edi, 2, 0), 2);
        at(0x18ae09u);
        if (flags_.sf != flags_.of) return false;
        gp_[esi] = read(0x18ae0bu, 0x4ecc1cu);
        gp_[ebx] = read(0x18ae11u, gp_[esi] + 0x150u);
        at(0x18ae17u); gp_[ecx] = signed_word(gp_[edi]);
        at(0x18ae1au); flags_.minus(gp_[ecx], gp_[ebx], 4);
        at(0x18ae1cu);
        if (flags_.sf == flags_.of) return false;
        gp_[esi] = read(0x18ae1eu, gp_[esi] + 0x154u);
        at(0x18ae24u); gp_[ecx] = flags_.product(gp_[ecx], 0xb4u);
        at(0x18ae2au); gp_[ebx] = gp_[ecx] + gp_[esi];
        at(0x18ae2du); flags_.logic(gp_[ebx], 4);
        at(0x18ae2fu);
        return !flags_.zf;
    }

    void scan_material_candidates() {
        at(0x18ae31u); gp_[esi] = flags_.logic(0, 4);
        at(0x18ae33u); flags_.logic(gp_[eax], 4);
        at(0x18ae35u);
        if (flags_.zf || flags_.sf != flags_.of) return;
        at(0x18ae37u); gp_[edx] = flags_.logic(0, 4);
        at(0x18ae39u);
        do {
            state_.set(ecx, read(0x18ae40u, stack(0x18u), 1), 1, 0);
            at(0x18ae44u); flags_.logic(state_.reg(ecx, 1, 0), 1);
            at(0x18ae46u);
            if (flags_.zf) {
                gp_[ecx] = read(0x18ae4du, gp_[ebp] + 0x14u);
            } else {
                gp_[ecx] = read(0x18ae48u, gp_[ebp] + 0xcu);
                at(0x18ae4bu);
            }
            at(0x18ae50u); gp_[ecx] = flags_.plus(gp_[ecx], gp_[edx], 4);
            flags_.minus(read(0x18ae52u, gp_[ecx] + 0x14u, 2), state_.reg(edi, 2, 0), 2);
            at(0x18ae56u);
            if (flags_.zf) {
                write(0x18ae62u, stack(0x10u), gp_[ecx]);
                gp_[edx] = read(0x18ae66u, stack(0x10u));
                return;
            }
            at(0x18ae58u); gp_[esi] = flags_.increment(gp_[esi], 4, false);
            at(0x18ae59u); gp_[edx] = flags_.plus(gp_[edx], 0x18u, 4);
            at(0x18ae5cu); flags_.minus(gp_[esi], gp_[eax], 4);
            at(0x18ae5eu);
        } while (flags_.sf != flags_.of);
        at(0x18ae60u);
        gp_[edx] = read(0x18ae66u, stack(0x10u));
    }

    bool inherited_row() {
        at(0x18b0d1u); flags_.minus(state_.reg(ecx, 2, 0), 0xffffu, 2);
        at(0x18b0d5u);
        if (flags_.zf) return false;
        at(0x18b0d7u); flags_.logic(state_.reg(ecx, 2, 0), 2);
        at(0x18b0dau);
        if (flags_.sf != flags_.of) return false;
        gp_[edx] = read(0x18b0dcu, 0x4ecc1cu);
        gp_[esi] = read(0x18b0e2u, gp_[edx] + 0x150u);
        at(0x18b0e8u); gp_[ecx] = signed_word(gp_[ecx]);
        at(0x18b0ebu); flags_.minus(gp_[ecx], gp_[esi], 4);
        at(0x18b0edu);
        if (flags_.sf == flags_.of) return false;
        gp_[edx] = read(0x18b0efu, gp_[edx] + 0x154u);
        at(0x18b0f5u); gp_[ecx] = flags_.product(gp_[ecx], 0xb4u);
        at(0x18b0fbu); gp_[ebx] = gp_[ecx] + gp_[edx];
        at(0x18b0feu); flags_.logic(gp_[ebx], 4);
        at(0x18b100u);
        return !flags_.zf;
    }

    template<class Category, class Material>
    void inherited_definition(Category &category, Material &material) {
        gp_[esi] = read(0x18b102u, gp_[ebx] + 0xb0u);
        at(0x18b108u); flags_.minus(gp_[esi], none, 4);
        at(0x18b10bu);
        if (flags_.zf) return;

        gp_[edx] = read(0x18b10du, stack(0x18u));
        at(0x18b111u); gp_[ecx] = gp_[esi];
        push(0x18b113u, 0x18b118u);
        category(state_);
        at(0x18b118u); gp_[ecx] = flags_.logic(0, 4);
        at(0x18b11au); flags_.minus(gp_[eax], none, 4);
        at(0x18b11du);
        if (!flags_.zf) {
            gp_[ecx] = read(0x18b11fu, 0x4f0414u);
            at(0x18b125u); gp_[esi] = flags_.logic(gp_[esi] & 0xffffu, 4);
            at(0x18b12bu); gp_[esi] = flags_.shift(gp_[esi], 4, 4);
            gp_[edx] = read(0x18b12eu, gp_[esi] + gp_[ecx] + 8u);
            gp_[ecx] = read(0x18b132u, gp_[edx] + 4u);
            at(0x18b135u); gp_[eax] *= 3u;
            at(0x18b138u); gp_[edx] = gp_[ecx] + gp_[eax] * 8u;
            push(0x18b13bu, gp_[ebp]);
            push(0x18b13cu, gp_[edx]);
            at(0x18b13du); gp_[edx] = gp_[edi];
            push(0x18b13fu, 0x18b144u);
            material(state_);
            at(0x18b144u); gp_[ecx] = gp_[eax];
        }
        at(0x18b146u); gp_[eax] = gp_[ecx];
    }

public:
    explicit Lookup(State &state) : state_(state) {}

    void category() {
        at(0x18ae80u); gp_[eax] = flags_.logic(none, 4);
        at(0x18ae83u); flags_.minus(gp_[edx], none, 4);
        at(0x18ae86u);
        if (flags_.zf) {
            finish(0x18aefau, 0);
            return;
        }
        push(0x18ae88u, gp_[ebx]);
        push(0x18ae89u, gp_[esi]);
        gp_[esi] = read(0x18ae8au, 0x4f0414u);
        at(0x18ae90u); gp_[ecx] = flags_.logic(gp_[ecx] & 0xffffu, 4);
        at(0x18ae96u); gp_[ecx] = flags_.shift(gp_[ecx], 4, 4);
        gp_[esi] = read(0x18ae99u, gp_[ecx] + gp_[esi] + 8u);
        gp_[ebx] = read(0x18ae9du, gp_[esi]);
        push(0x18ae9fu, gp_[ebp]);
        do {
            if (category_has_rows()) {
                pop(0x18aef5u, ebp);
                pop(0x18aef6u, esi);
                at(0x18aef7u); gp_[eax] = gp_[edx];
                pop(0x18aef9u, ebx);
                finish(0x18aefau, 0);
                return;
            }
        } while (next_category());
        pop(0x18aef1u, ebp);
        pop(0x18aef2u, esi);
        pop(0x18aef3u, ebx);
        finish(0x18aef4u, 0);
    }

    void material() {
        initialize_material_rows();
        while (material_row()) {
            scan_material_candidates();
            at(0x18ae6au); flags_.logic(gp_[edx], 4);
            state_.set(edi, read(0x18ae6cu, gp_[ebx] + 8u, 2), 2, 0);
            at(0x18ae70u);
            if (!flags_.zf) break;
        }
        pop(0x18ae72u, edi);
        pop(0x18ae73u, esi);
        pop(0x18ae74u, ebp);
        at(0x18ae75u); gp_[eax] = gp_[edx];
        pop(0x18ae77u, ebx);
        pop(0x18ae78u, ecx);
        finish(0x18ae79u, 8);
    }

    template<class Category, class Material>
    void definition(Category category, Material material) {
        push(0x18af20u, gp_[esi]);
        push(0x18af21u, gp_[edi]);
        at(0x18af22u); gp_[edi] = gp_[eax];
        at(0x18af24u); gp_[esi] = gp_[ecx];
        push(0x18af26u, 0x18af2bu);
        category(state_);
        at(0x18af2bu); gp_[ecx] = flags_.logic(0, 4);
        at(0x18af2du); flags_.minus(gp_[eax], none, 4);
        at(0x18af30u);
        if (flags_.zf) {
            pop(0x18af60u, edi);
            at(0x18af61u); gp_[eax] = gp_[ecx];
            pop(0x18af63u, esi);
            finish(0x18af64u, 4);
            return;
        }
        gp_[ecx] = read(0x18af32u, stack(0xcu));
        gp_[edx] = read(0x18af36u, 0x4f0414u);
        at(0x18af3cu); gp_[esi] = flags_.logic(gp_[esi] & 0xffffu, 4);
        push(0x18af42u, gp_[ecx]);
        at(0x18af43u); gp_[esi] = flags_.shift(gp_[esi], 4, 4);
        gp_[ecx] = read(0x18af46u, gp_[esi] + gp_[edx] + 8u);
        at(0x18af4au); gp_[edx] = gp_[eax] * 3u;
        gp_[eax] = read(0x18af4du, gp_[ecx] + 4u);
        at(0x18af50u); gp_[ecx] = gp_[eax] + gp_[edx] * 8u;
        push(0x18af53u, gp_[ecx]);
        at(0x18af54u); gp_[edx] = gp_[edi];
        push(0x18af56u, 0x18af5bu);
        material(state_);
        pop(0x18af5bu, edi);
        pop(0x18af5cu, esi);
        finish(0x18af5du, 4);
    }

    template<class Category, class Material>
    void inherited(Category category, Material material) {
        state_.set(ecx, read(0x18b0c0u, stack(4u), 2), 2, 0);
        push(0x18b0c5u, gp_[ebx]);
        push(0x18b0c6u, gp_[ebp]);
        gp_[ebp] = read(0x18b0c7u, stack(0x14u));
        push(0x18b0cbu, gp_[esi]);
        push(0x18b0ccu, gp_[edi]);
        at(0x18b0cdu); gp_[edi] = gp_[eax];
        at(0x18b0cfu); gp_[eax] = flags_.logic(0, 4);
        while (inherited_row()) {
            inherited_definition(category, material);
            at(0x18b148u); flags_.logic(gp_[eax], 4);
            state_.set(ecx, read(0x18b14au, gp_[ebx] + 8u, 2), 2, 0);
            at(0x18b14eu);
            if (!flags_.zf) break;
        }
        pop(0x18b150u, edi);
        pop(0x18b151u, esi);
        pop(0x18b152u, ebp);
        pop(0x18b153u, ebx);
        finish(0x18b154u, 12);
    }
};

} // namespace detail

template<class State>
void category(State &state) { detail::Lookup<State>{state}.category(); }

template<class State>
void material(State &state) { detail::Lookup<State>{state}.material(); }

template<class State, class Category, class Material>
void definition(State &state, Category category, Material material) {
    detail::Lookup<State>{state}.definition(category, material);
}

template<class State, class Category, class Material>
void inherited(State &state, Category category, Material material) {
    detail::Lookup<State>{state}.inherited(category, material);
}

} // namespace halo2::native_tu15_impact_effect_material
