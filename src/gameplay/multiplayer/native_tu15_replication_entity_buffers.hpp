#pragma once

#include "gameplay/multiplayer/native_tu15_replication_store.hpp"
#include "physics/runtime/native_tu15_two_bone_solve.hpp"

namespace halo2::native_replication_entity_detail {

using namespace native_object_tick_detail::boundary;

enum class Preparation { ready, creation_failed, state_failed };

template<class State>
class Buffers {
    State &state_;
    decltype(State::gp) &gp_ = state_.gp;
    decltype(State::flags) &flags_ = state_.flags;
    static constexpr std::uint32_t allocator_global = 0x4e5458u;

    void at(std::uint32_t site) { state_.instruction_literal(site); }

    std::uint32_t load(std::uint32_t site, std::uint32_t address) {
        at(site);
        return physics_step_detail::r(state_.memory, address);
    }

    std::uint32_t local(std::uint32_t site, unsigned offset) {
        return load(site, gp_[esp] + offset);
    }

    void store(std::uint32_t site, std::uint32_t address, std::uint32_t value) {
        at(site);
        physics_step_detail::w(state_.memory, state_.observe, site, address, 4, value);
    }

    void push(std::uint32_t site, std::uint32_t value) {
        at(site);
        native_two_bone_solve::push_word(state_, site, value);
    }

    void pop(std::uint32_t site, unsigned reg) {
        at(site);
        gp_[reg] = state_.pop();
    }

    void result_byte(std::uint32_t site) {
        at(site);
        state_.set(eax, gp_[ebx], 1, 0);
    }

    void ret(std::uint32_t site) {
        at(site);
        state_.pop();
        gp_[esp] += 8;
    }

    bool descriptor_size(std::uint32_t target) {
        // Original entity definition vtables registered by 85E70 use these
        // MOV EAX, immediate / RET leaves and A3850's XOR EAX, EAX / RET.
        std::uint32_t size;
        switch (target) {
        case 0xa3850u:
            at(target);
            gp_[eax] = flags_.logic(0, 4);
            at(target + 2u);
            state_.pop();
            return true;
        case 0xa3930u: size = 0x84; break;
        case 0xa42d0u: size = 0x28; break;
        case 0xa4600u: size = 0x64; break;
        case 0xa4a00u: size = 0x26; break;
        case 0xa5910u: size = 0x1b0; break;
        case 0xa5e70u: size = 0x38; break;
        case 0xa71f0u: size = 0xf8; break;
        case 0xaab90u: size = 0x94; break;
        case 0xaaba0u: size = 0x20; break;
        case 0xabfa0u: size = 0xa0; break;
        case 0xad730u: size = 0x10; break;
        case 0xadb40u: size = 0x90; break;
        case 0xadb50u: size = 0x14; break;
        case 0xadf00u: size = 0x98; break;
        case 0xaf2e0u: size = 0x24; break;
        case 0x2e8cf0u: size = 4; break;
        case 0x31d520u: size = 2; break;
        default: return false;
        }
        at(target);
        gp_[eax] = size;
        at(target + 5u);
        state_.pop();
        return true;
    }

    template<class Dispatch>
    void size_virtual(Dispatch &dispatch, std::uint32_t site, unsigned slot) {
        const auto target = load(site, gp_[eax] + slot);
        native_two_bone_solve::push_word(state_, site, site + 3u);
        if (!descriptor_size(target))
            dispatch(state_, target, site);
    }

    template<class Dispatch>
    void allocator_virtual(Dispatch &dispatch, std::uint32_t site, unsigned table,
                           unsigned slot, unsigned call_width = 3) {
        const auto target = load(site, gp_[table] + slot);
        native_two_bone_solve::push_word(state_, site, site + call_width);
        dispatch(state_, target, site);
    }

    void zero_units(std::uint32_t site, unsigned width) {
        at(site);
        const auto delta = (state_.other_flags & 0x400u) ? 0u - width : width;
        while (gp_[ecx]) {
            native_replication_store_detail::store_and_commit(state_, site, gp_[edi], width, 0, [&] {
                gp_[edi] += delta;
                --gp_[ecx];
            });
        }
    }

    void update_live_blocks(std::uint32_t site, std::uint32_t wrapper, bool releasing) {
        const auto address = wrapper + 4u;
        const auto count = load(site, address);
        auto committed = flags_;
        const auto next = committed.increment(count, 4, releasing);
        native_replication_store_detail::store_and_commit(state_, site, address, 4, next,
                                                          [&] { flags_ = committed; });
    }

    template<class Dispatch>
    void rollback_buffer(Dispatch &dispatch, std::uint32_t first, unsigned buffer) {
        // The creation and state paths have the same layout and use
        // distinct saved pointer registers. The query fills the actual local.
        at(first);
        flags_.logic(gp_[buffer], 4);
        at(first + 2u);
        if (flags_.zf)
            return;

        gp_[eax] = load(first + 4u, allocator_global);
        gp_[ecx] = load(first + 9u, gp_[eax]);
        gp_[edx] = load(first + 11u, gp_[ecx]);
        at(first + 13u);
        gp_[eax] = gp_[esp] + 0x24u;
        push(first + 17u, gp_[eax]);
        push(first + 18u, gp_[buffer]);
        allocator_virtual(dispatch, first + 19u, edx, 4);

        gp_[esi] = load(first + 22u, allocator_global);
        gp_[ecx] = load(first + 28u, gp_[esi]);
        gp_[edx] = load(first + 30u, gp_[ecx]);
        push(first + 32u, 0xffffffffu);
        push(first + 34u, gp_[buffer]);
        allocator_virtual(dispatch, first + 35u, edx, 0, 2);
        update_live_blocks(first + 37u, gp_[esi], true);
    }

public:
    explicit Buffers(State &state) : state_(state) {}

    // The 8DF30 caller prepares two output pairs before reservation. Its
    // failure continuations own different initialized locals for cleanup.
    template<class Creation, class StateBuffer>
    Preparation prepare_inputs(Creation creation, StateBuffer state_buffer) {
        at(0x8df30u);
        gp_[esp] = flags_.minus(gp_[esp], 0xcu, 4);
        push(0x8df33u, gp_[ebx]);
        push(0x8df34u, gp_[ebp]);
        gp_[ebp] = local(0x8df35u, 0x18u);
        push(0x8df39u, gp_[esi]);
        gp_[esi] = local(0x8df3au, 0x20u);
        push(0x8df3eu, gp_[edi]);
        at(0x8df3fu);
        gp_[eax] = gp_[esp] + 0x10u;
        push(0x8df43u, gp_[eax]);
        at(0x8df44u);
        gp_[ecx] = gp_[esp] + 0x1cu;
        at(0x8df48u);
        gp_[edi] = flags_.logic(0, 4);
        push(0x8df4au, gp_[ecx]);
        at(0x8df4bu);
        gp_[edx] = gp_[esi];
        at(0x8df4du);
        gp_[eax] = gp_[ebp];
        at(0x8df4fu);
        gp_[ebx] = flags_.logic(0xffffffffu, 4);
        store(0x8df52u, gp_[esp] + 0x18u, gp_[edi]);
        store(0x8df56u, gp_[esp] + 0x28u, gp_[edi]);
        push(0x8df5au, 0x8df5fu);
        creation(state_);
        at(0x8df5fu);
        flags_.logic(gp_[eax], 1);
        at(0x8df61u);
        if (flags_.zf)
            return Preparation::creation_failed;

        at(0x8df63u);
        gp_[edx] = gp_[esp] + 0x20u;
        push(0x8df67u, gp_[edx]);
        at(0x8df68u);
        gp_[eax] = gp_[esp] + 0x18u;
        push(0x8df6cu, gp_[eax]);
        at(0x8df6du);
        gp_[edx] = gp_[esi];
        at(0x8df6fu);
        gp_[eax] = gp_[ebp];
        push(0x8df71u, 0x8df76u);
        state_buffer(state_);
        at(0x8df76u);
        flags_.logic(gp_[eax], 1);
        at(0x8df78u);
        return flags_.zf ? Preparation::state_failed : Preparation::ready;
    }

    // A first-buffer failure skips the state-pointer load and retains EDI's
    // value from the prologue. Later failures release whichever buffers exist.
    template<class Dispatch>
    void rollback_creation(Preparation prepared, Dispatch dispatch) {
        if (prepared != Preparation::creation_failed)
            gp_[edi] = local(0x8dfcau, 0x20u);
        gp_[ebp] = local(0x8dfceu, 0x10u);
        rollback_buffer(dispatch, 0x8dfd2u, ebp);
        rollback_buffer(dispatch, 0x8dffau, edi);
        pop(0x8e022u, edi);
        pop(0x8e023u, esi);
        pop(0x8e024u, ebp);
        at(0x8e025u);
        gp_[eax] = gp_[ebx];
        pop(0x8e027u, ebx);
        at(0x8e028u);
        gp_[esp] = flags_.plus(gp_[esp], 0xcu, 4);
        ret(0x8e02bu);
    }

    // 8EDC0 allows a descriptor with no creation bytes to succeed without
    // an allocation. For a positive size, a miss compacts and retries once.
    template<class Dispatch>
    void prepare_creation(Dispatch dispatch) {
        gp_[ecx] = load(0x8edc0u, gp_[eax] + 0x10u);
        gp_[ecx] = load(0x8edc3u, gp_[ecx] + gp_[edx] * 4u + 4u);
        gp_[eax] = load(0x8edc7u, gp_[ecx]);
        push(0x8edc9u, gp_[ebx]);
        push(0x8edcau, gp_[ebp]);
        push(0x8edcbu, gp_[esi]);
        at(0x8edccu);
        gp_[ebp] = flags_.logic(0, 4);
        at(0x8edceu);
        state_.set(ebx, 1, 1, 0);
        size_virtual(dispatch, 0x8edd0u, 0xcu);
        at(0x8edd3u);
        gp_[esi] = gp_[eax];
        at(0x8edd5u);
        flags_.logic(gp_[esi], 4);
        at(0x8edd7u);
        if (!flags_.zf && flags_.sf == flags_.of) {
            gp_[ebp] = load(0x8edd9u, allocator_global);
            gp_[ecx] = load(0x8eddfu, gp_[ebp]);
            gp_[edx] = load(0x8ede2u, gp_[ecx]);
            push(0x8ede4u, gp_[edi]);
            push(0x8ede5u, 0);
            push(0x8ede7u, 0);
            push(0x8ede9u, gp_[esi]);
            allocator_virtual(dispatch, 0x8edeau, edx, 0x14u);
            at(0x8ededu);
            gp_[edi] = gp_[eax];
            at(0x8edefu);
            flags_.logic(gp_[edi], 4);
            at(0x8edf1u);
            if (flags_.zf) {
                gp_[ecx] = load(0x8edf3u, gp_[ebp]);
                gp_[eax] = load(0x8edf6u, gp_[ecx]);
                push(0x8edf8u, gp_[edi]);
                allocator_virtual(dispatch, 0x8edf9u, eax, 0x28u);
                gp_[ecx] = load(0x8edfcu, gp_[ebp]);
                gp_[edx] = load(0x8edffu, gp_[ecx]);
                push(0x8ee01u, gp_[edi]);
                push(0x8ee02u, gp_[edi]);
                push(0x8ee03u, gp_[esi]);
                allocator_virtual(dispatch, 0x8ee04u, edx, 0x14u);
                at(0x8ee07u);
                gp_[edi] = gp_[eax];
                at(0x8ee09u);
                flags_.logic(gp_[edi], 4);
                at(0x8ee0bu);
            }
            if (!flags_.zf)
                update_live_blocks(0x8ee0du, gp_[ebp], false);
            at(0x8ee10u);
            flags_.logic(gp_[edi], 4);
            at(0x8ee12u);
            gp_[ebp] = gp_[edi];
            at(0x8ee14u);
            if (!flags_.zf) {
                at(0x8ee16u);
                gp_[ecx] = gp_[esi];
                at(0x8ee18u);
                gp_[edx] = gp_[ecx];
                at(0x8ee1au);
                gp_[ecx] = flags_.right(gp_[ecx], 2, 4, false);
                at(0x8ee1du);
                gp_[eax] = flags_.logic(0, 4);
                zero_units(0x8ee1fu, 4);
                at(0x8ee21u);
                gp_[ecx] = gp_[edx];
                at(0x8ee23u);
                gp_[ecx] = flags_.logic(gp_[ecx] & 3u, 4);
                zero_units(0x8ee26u, 1);
                gp_[eax] = local(0x8ee28u, 0x14u);
                gp_[ecx] = local(0x8ee2cu, 0x18u);
                pop(0x8ee30u, edi);
                store(0x8ee31u, gp_[eax], gp_[esi]);
                pop(0x8ee33u, esi);
                store(0x8ee34u, gp_[ecx], gp_[ebp]);
                pop(0x8ee36u, ebp);
                result_byte(0x8ee37u);
                pop(0x8ee39u, ebx);
                ret(0x8ee3au);
                return;
            }
            at(0x8ee3du);
            state_.set(ebx, flags_.logic(0, 1), 1, 0);
            pop(0x8ee3fu, edi);
        }
        gp_[eax] = local(0x8ee40u, 0x10u);
        gp_[ecx] = local(0x8ee44u, 0x14u);
        store(0x8ee48u, gp_[eax], gp_[esi]);
        pop(0x8ee4au, esi);
        store(0x8ee4bu, gp_[ecx], gp_[ebp]);
        pop(0x8ee4du, ebp);
        result_byte(0x8ee4eu);
        pop(0x8ee50u, ebx);
        ret(0x8ee51u);
    }

    // 8EE60 always asks the allocator for the state bytes. Output sizes
    // survive exhaustion, while the pointer and AL report the actual failure.
    template<class Dispatch>
    void prepare_state(Dispatch dispatch) {
        gp_[ecx] = load(0x8ee60u, gp_[eax] + 0x10u);
        gp_[ecx] = load(0x8ee63u, gp_[ecx] + gp_[edx] * 4u + 4u);
        gp_[eax] = load(0x8ee67u, gp_[ecx]);
        push(0x8ee69u, gp_[ebx]);
        push(0x8ee6au, gp_[esi]);
        push(0x8ee6bu, gp_[edi]);
        at(0x8ee6cu);
        state_.set(ebx, 1, 1, 0);
        size_virtual(dispatch, 0x8ee6eu, 8);
        gp_[edi] = load(0x8ee71u, allocator_global);
        gp_[ecx] = load(0x8ee77u, gp_[edi]);
        gp_[edx] = load(0x8ee79u, gp_[ecx]);
        push(0x8ee7bu, 0);
        at(0x8ee7du);
        gp_[esi] = gp_[eax];
        push(0x8ee7fu, 0);
        push(0x8ee81u, gp_[esi]);
        allocator_virtual(dispatch, 0x8ee82u, edx, 0x14u);
        at(0x8ee85u);
        gp_[edx] = gp_[eax];
        at(0x8ee87u);
        flags_.logic(gp_[edx], 4);
        at(0x8ee89u);
        if (flags_.zf) {
            gp_[ecx] = load(0x8ee8bu, gp_[edi]);
            gp_[eax] = load(0x8ee8du, gp_[ecx]);
            push(0x8ee8fu, gp_[edx]);
            allocator_virtual(dispatch, 0x8ee90u, eax, 0x28u);
            gp_[ecx] = load(0x8ee93u, gp_[edi]);
            gp_[edx] = load(0x8ee95u, gp_[ecx]);
            push(0x8ee97u, 0);
            push(0x8ee99u, 0);
            push(0x8ee9bu, gp_[esi]);
            allocator_virtual(dispatch, 0x8ee9cu, edx, 0x14u);
            at(0x8ee9fu);
            gp_[edx] = gp_[eax];
            at(0x8eea1u);
            flags_.logic(gp_[edx], 4);
            at(0x8eea3u);
        }
        if (!flags_.zf) {
            gp_[ecx] = load(0x8eea5u, gp_[edi] + 4u);
            at(0x8eea8u);
            gp_[ecx] = flags_.increment(gp_[ecx], 4, false);
            at(0x8eea9u);
            flags_.logic(gp_[edx], 4);
            store(0x8eeabu, gp_[edi] + 4u, gp_[ecx]);
            at(0x8eeaeu);
            if (!flags_.zf) {
                push(0x8eeb0u, gp_[ebp]);
                at(0x8eeb1u);
                gp_[ecx] = gp_[esi];
                at(0x8eeb3u);
                gp_[ebp] = gp_[ecx];
                at(0x8eeb5u);
                gp_[ecx] = flags_.right(gp_[ecx], 2, 4, false);
                at(0x8eeb8u);
                gp_[eax] = flags_.logic(0, 4);
                at(0x8eebau);
                gp_[edi] = gp_[edx];
                zero_units(0x8eebcu, 4);
                at(0x8eebeu);
                gp_[ecx] = gp_[ebp];
                at(0x8eec0u);
                gp_[ecx] = flags_.logic(gp_[ecx] & 3u, 4);
                zero_units(0x8eec3u, 1);
                gp_[eax] = local(0x8eec5u, 0x14u);
                gp_[ecx] = local(0x8eec9u, 0x18u);
                pop(0x8eecdu, ebp);
                store(0x8eeceu, gp_[eax], gp_[esi]);
                pop(0x8eed0u, edi);
                pop(0x8eed1u, esi);
                result_byte(0x8eed2u);
                store(0x8eed4u, gp_[ecx], gp_[edx]);
                pop(0x8eed6u, ebx);
                ret(0x8eed7u);
                return;
            }
        }
        gp_[eax] = local(0x8eedau, 0x10u);
        gp_[ecx] = local(0x8eedeu, 0x14u);
        store(0x8eee2u, gp_[eax], gp_[esi]);
        pop(0x8eee4u, edi);
        at(0x8eee5u);
        state_.set(ebx, flags_.logic(0, 1), 1, 0);
        pop(0x8eee7u, esi);
        result_byte(0x8eee8u);
        store(0x8eeeau, gp_[ecx], gp_[edx]);
        pop(0x8eeecu, ebx);
        ret(0x8eeedu);
    }
};

} // namespace halo2::native_replication_entity_detail
