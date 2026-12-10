#pragma once

#include "physics/runtime/native_tu15_two_bone_solve.hpp"

namespace halo2::native_ammo_pickup_detail {

using namespace native_object_tick_detail::boundary;

enum class Resume { notify, restore };

// The 104D30 pickup resolves the live weapon and item bodies and their tag
// definitions, scans the authored magazine rows, and publishes the amount
// through the bound gameplay callbacks.
template<class State>
class MagazineTransfer {
    State &state_;
    decltype(State::gp) &gp_ = state_.gp;
    decltype(State::flags) &flags_ = state_.flags;

    void at(std::uint32_t site) { state_.instruction_literal(site); }
    std::uint32_t read(std::uint32_t site, std::uint32_t address, unsigned width = 4) {
        at(site);
        return physics_step_detail::r(state_.memory, address, width);
    }
    void store(std::uint32_t site, std::uint32_t address, unsigned width, std::uint32_t value) {
        at(site);
        physics_step_detail::w(state_.memory, state_.observe, site, address, width, value);
    }
    void save(std::uint32_t site, unsigned reg) {
        at(site);
        native_two_bone_solve::push_word(state_, site, gp_[reg]);
    }
    void push(std::uint32_t site, std::uint32_t value) {
        at(site);
        native_two_bone_solve::push_word(state_, site, value);
    }
    template<class Dispatch>
    void call(Dispatch &dispatch, std::uint32_t target, std::uint32_t site, std::uint32_t after) {
        push(site, after);
        dispatch(state_, target, site);
    }
    void restore_register(std::uint32_t site, unsigned reg) {
        at(site);
        gp_[reg] = state_.pop();
    }
    void release_frame(std::uint32_t release, std::uint32_t return_site) {
        at(release);
        gp_[esp] = flags_.plus(gp_[esp], 0x20u, 4);
        at(return_site);
        (void)state_.pop();
        gp_[esp] += 0x14u;
    }
    std::uint32_t local(unsigned offset) const { return gp_[esp] + offset; }
    std::uint32_t low(unsigned reg) const { return gp_[reg] & 0xffffu; }
    bool less() const { return flags_.sf != flags_.of; }
    bool positive() const { return !flags_.zf && !less(); }
    static std::uint32_t extend(std::uint32_t value) {
        return std::int32_t(std::bit_cast<std::int16_t>(std::uint16_t(value)));
    }

    template<class Operation>
    void update_word(std::uint32_t site, std::uint32_t address, std::uint32_t operand, Operation operation) {
        const auto old = read(site, address, 2);
        auto committed_flags = flags_;
        const auto value = operation(committed_flags, old, operand);
        // An RMW commits flags with the successful store. The existing
        // observer is notified after both are committed.
        if (state_.observe) {
            const SourcePhysicsContactRecordObserver observed = [&](const auto &record) {
                flags_ = committed_flags;
                state_.observe(record);
            };
            physics_step_detail::w(state_.memory, observed, site, address, 2, value);
        } else {
            physics_step_detail::w(state_.memory, {}, site, address, 2, value);
            flags_ = committed_flags;
        }
    }

    void load_weapon_amount() {
        gp_[eax] = extend(read(0x104e0au, gp_[ebx] + gp_[edx] + 0x22au, 2));
        at(0x104e12u);
        gp_[ecx] = gp_[ebx] + gp_[edx] + 0x224u;
        gp_[edx] = extend(read(0x104e19u, gp_[ecx] + 8u, 2));
        at(0x104e1du);
        gp_[esi] = extend(gp_[esi]);
        at(0x104e20u);
        gp_[eax] = flags_.plus(gp_[eax], gp_[edx], 4);
        at(0x104e22u);
        flags_.minus(gp_[eax], gp_[esi], 4);
        at(0x104e24u);
        if (!positive())
            gp_[esi] = gp_[eax];
        at(0x104e27u);
        flags_.logic(low(esi), 2);
        store(0x104e2au, local(0x12), 1, positive());
        at(0x104e2fu);
    }

    bool load_equipment_amount() {
        gp_[edx] = read(0x104e31u, gp_[eax] + 0x54u);
        at(0x104e34u);
        gp_[ebp] = flags_.logic(0u, 4);
        at(0x104e36u);
        flags_.logic(gp_[edx], 4);
        store(0x104e38u, local(0x1c), 4, gp_[edx]);
        at(0x104e3cu);
        if (!positive())
            return false;

        gp_[eax] = read(0x104e42u, gp_[eax] + 0x58u);
        at(0x104e45u);
        gp_[edx] = flags_.logic(0u, 4);
        at(0x104e47u);
        for (;;) {
            at(0x104e50u);
            gp_[edx] *= 3u;
            flags_.minus(read(0x104e53u, gp_[eax] + gp_[edx] * 4u + 8u), gp_[edi], 4);
            at(0x104e57u);
            gp_[edx] = gp_[eax] + gp_[edx] * 4u;
            at(0x104e5au);
            if (flags_.zf)
                break;
            at(0x104e5cu);
            gp_[ebp] = flags_.increment(gp_[ebp], 4, false);
            at(0x104e5du);
            gp_[edx] = extend(gp_[ebp]);
            flags_.minus(gp_[edx], read(0x104e60u, local(0x1c)), 4);
            at(0x104e64u);
            if (!less()) {
                at(0x104e66u);
                return false;
            }
        }
        state_.set(edx, read(0x104e68u, gp_[edx], 2), 2, 0);
        at(0x104e6bu);
        flags_.minus(low(edx), low(esi), 2);
        store(0x104e6eu, local(0x12), 1, 1u);
        at(0x104e73u);
        if (!positive())
            gp_[esi] = gp_[edx];
        return true;
    }

    void debit_weapon() {
        state_.set(edx, read(0x104e8au, gp_[ecx] + 6u, 2), 2, 0);
        at(0x104e8eu);
        flags_.minus(low(edx), low(esi), 2);
        at(0x104e91u);
        if (positive())
            gp_[edx] = gp_[esi];
        at(0x104e94u);
        gp_[edi] = extend(gp_[edx]);
        at(0x104e97u);
        gp_[eax] = extend(gp_[esi]);
        at(0x104e9au);
        gp_[eax] = flags_.minus(gp_[eax], gp_[edi], 4);
        gp_[edi] = extend(read(0x104e9cu, gp_[ecx] + 8u, 2));
        at(0x104ea0u);
        flags_.minus(gp_[edi], gp_[eax], 4);
        at(0x104ea2u);
        if (!positive())
            gp_[eax] = gp_[edi];
        const auto debit = [](auto &flags, auto before, auto amount) { return flags.minus(before, amount, 2); };
        update_word(0x104ea5u, gp_[ecx] + 6u, low(edx), debit);
        state_.set(edx, read(0x104ea9u, gp_[ecx] + 6u, 2), 2, 0);
        update_word(0x104eadu, gp_[ecx] + 8u, low(eax), debit);
        at(0x104eb1u);
        flags_.logic(low(edx), 2);
        state_.set(ecx, read(0x104eb4u, gp_[ecx] + 8u, 2), 2, 0);
        at(0x104eb8u);
        if (!positive()) {
            at(0x104ebau);
            flags_.logic(low(ecx), 2);
            at(0x104ebdu);
            if (!positive())
                return;
        }
        store(0x104ebfu, local(0x13), 1, 1u);
    }

    void transfer_magazine() {
        gp_[ecx] = read(0x104dd0u, gp_[esi] + 0x2c4u);
        at(0x104dd6u);
        gp_[edx] = gp_[eax];
        at(0x104dd8u);
        gp_[eax] = flags_.product(gp_[eax], 0x5cu);
        state_.set(esi, read(0x104ddbu, gp_[eax] + gp_[ecx] + 0xcu, 2), 2, 0);
        at(0x104de0u);
        gp_[eax] = flags_.plus(gp_[eax], gp_[ecx], 4);
        at(0x104de2u);
        gp_[edx] = flags_.shift(gp_[edx], 4, 4);
        const auto target_reserve = gp_[ebp] + gp_[edx] + 0x22au;
        state_.set(esi, flags_.minus(low(esi), read(0x104de5u, target_reserve, 2), 2), 2, 0);
        at(0x104dedu);
        gp_[ecx] = target_reserve;
        at(0x104df4u);
        flags_.logic(low(esi), 2);
        store(0x104df7u, local(0x20), 4, gp_[ecx]);
        at(0x104dfbu);
        if (!positive())
            return;

        gp_[edi] = read(0x104e01u, gp_[ebx]);
        at(0x104e03u);
        gp_[ecx] = flags_.logic(0u, 4);
        flags_.minus(read(0x104e05u, gp_[ebp]), gp_[edi], 4);
        at(0x104e08u);
        if (flags_.zf)
            load_weapon_amount();
        else if (!load_equipment_amount())
            return;

        at(0x104e76u);
        flags_.logic(low(esi), 2);
        at(0x104e79u);
        if (!positive())
            return;
        gp_[eax] = read(0x104e7bu, 0x4f3218u);
        flags_.minus(read(0x104e80u, gp_[eax] + 0xcu, 1), 4u, 1);
        at(0x104e84u);
        if (flags_.zf)
            return;

        at(0x104e86u);
        flags_.logic(gp_[ecx], 4);
        at(0x104e88u);
        if (!flags_.zf)
            debit_weapon();
        const auto credit = [](auto &flags, auto before, auto amount) { return flags.plus(before, amount, 2); };
        gp_[eax] = read(0x104ec4u, local(0x20));
        update_word(0x104ec8u, gp_[eax], low(esi), credit);
        gp_[eax] = read(0x104ecbu, local(0x44));
        update_word(0x104ecfu, gp_[eax], low(esi), credit);
    }

public:
    explicit MagazineTransfer(State &state) : state_(state) {}

    bool prepare() {
        at(0x104d30u);
        gp_[esp] = flags_.minus(gp_[esp], 0x20u, 4);
        gp_[eax] = read(0x104d33u, 0x4ecbd0u);
        gp_[ecx] = read(0x104d38u, gp_[eax] + 0x44u);
        gp_[eax] = read(0x104d3bu, local(0x24));
        at(0x104d3fu);
        gp_[eax] = flags_.logic(low(eax), 4);
        at(0x104d44u);
        gp_[edx] = gp_[eax] * 3u;
        save(0x104d47u, ebx);
        save(0x104d48u, ebp);
        gp_[ebp] = read(0x104d49u, gp_[ecx] + gp_[edx] * 4u + 8u);
        gp_[eax] = read(0x104d4du, gp_[ebp]);
        gp_[edx] = read(0x104d50u, 0x4f0414u);
        at(0x104d56u);
        gp_[eax] = flags_.logic(low(eax), 4);
        at(0x104d5bu);
        gp_[eax] = flags_.shift(gp_[eax], 4, 4);
        save(0x104d5eu, esi);
        gp_[esi] = read(0x104d5fu, gp_[edx] + gp_[eax] + 8u);

        gp_[eax] = read(0x104d63u, local(0x34));
        at(0x104d67u);
        gp_[eax] = flags_.logic(low(eax), 4);
        at(0x104d6cu);
        gp_[eax] *= 3u;
        at(0x104d6fu);
        gp_[eax] = flags_.shift(gp_[eax], 2, 4);
        gp_[ebx] = read(0x104d72u, gp_[ecx] + gp_[eax] + 8u);
        gp_[ecx] = read(0x104d76u, gp_[ebx]);
        at(0x104d78u);
        gp_[ecx] = flags_.logic(low(ecx), 4);
        at(0x104d7eu);
        gp_[ecx] = flags_.shift(gp_[ecx], 4, 4);
        gp_[edx] = read(0x104d81u, gp_[edx] + gp_[ecx] + 8u);

        gp_[ecx] = read(0x104d85u, local(0x40));
        store(0x104d89u, gp_[ecx], 2, 0u);
        gp_[ecx] = read(0x104d8eu, gp_[esi] + 0x2c0u);
        store(0x104d94u, local(0x28), 4, gp_[eax]);
        at(0x104d98u);
        state_.set(eax, flags_.logic(0u, 1), 1, 0);
        at(0x104d9au);
        flags_.logic(gp_[ecx], 4);
        store(0x104d9cu, local(0x14), 4, gp_[ebp]);
        store(0x104da0u, local(0x20), 4, gp_[esi]);
        store(0x104da4u, local(0x24), 4, gp_[edx]);
        store(0x104da8u, local(0x0f), 1, 0u);
        store(0x104dadu, local(0x0e), 1, gp_[eax] & 0xffu);
        store(0x104db1u, local(0x10), 4, 0u);
        at(0x104db9u);
        return positive();
    }

    Resume run() {
        save(0x104dbfu, edi);
        at(0x104dc0u);
        gp_[eax] = flags_.logic(0u, 4);
        at(0x104dc2u);
        for (;;) {
            transfer_magazine();
            gp_[eax] = read(0x104ed2u, local(0x14));
            gp_[esi] = read(0x104ed6u, local(0x24));
            gp_[ecx] = read(0x104edau, gp_[esi] + 0x2c0u);
            at(0x104ee0u);
            gp_[eax] = flags_.increment(gp_[eax], 4, false);
            store(0x104ee1u, local(0x14), 4, gp_[eax]);
            at(0x104ee5u);
            gp_[eax] = extend(gp_[eax]);
            at(0x104ee8u);
            flags_.minus(gp_[eax], gp_[ecx], 4);
            at(0x104eeau);
            if (!less())
                break;
            gp_[ebp] = read(0x104dc4u, local(0x18));
            at(0x104dc8u);
        }
        state_.set(eax, read(0x104ef0u, local(0x12), 1), 1, 0);
        at(0x104ef4u);
        flags_.logic(gp_[eax] & 0xffu, 1);
        at(0x104ef6u);
        return flags_.zf ? Resume::restore : Resume::notify;
    }

    void finish(bool saved_edi) {
        if (saved_edi)
            restore_register(0x105001u, edi);
        restore_register(0x105002u, esi);
        restore_register(0x105003u, ebp);
        restore_register(0x105004u, ebx);
        release_frame(0x105005u, 0x105008u);
    }

    void finish_deferred() {
        restore_register(0x104f1cu, edi);
        restore_register(0x104f1du, esi);
        restore_register(0x104f1eu, ebp);
        at(0x104f1fu);
        state_.set(eax, flags_.logic(0u, 1), 1, 0);
        restore_register(0x104f21u, ebx);
        release_frame(0x104f22u, 0x104f25u);
    }

    template<class Dispatch>
    void wake_receiver(Dispatch &dispatch) {
        gp_[eax] = read(0x104efcu, local(0x34));
        call(dispatch, 0xb9390u, 0x104f00u, 0x104f05u);
    }

    template<class Dispatch>
    void wake_source(Dispatch &dispatch) {
        gp_[edi] = read(0x104f05u, local(0x38));
        at(0x104f09u);
        gp_[eax] = gp_[edi];
        call(dispatch, 0xb9390u, 0x104f0bu, 0x104f10u);
    }

    bool should_defer() {
        gp_[ecx] = read(0x104f10u, 0x4f3218u);
        flags_.minus(read(0x104f16u, gp_[ecx] + 0xcu, 1), 4u, 1);
        at(0x104f1au);
        return flags_.zf;
    }

    template<class Dispatch>
    void check_source_weapon(Dispatch &dispatch) {
        gp_[ebp] = read(0x104f28u, local(0x28));
        state_.set(ecx, read(0x104f2cu, gp_[ebp], 1), 1, 0);
        at(0x104f2fu);
        gp_[edx] = 1u;
        at(0x104f34u);
        gp_[edx] = flags_.shift(gp_[edx], gp_[ecx] & 0xffu, 4);
        at(0x104f36u);
        gp_[edx] = flags_.right(gp_[edx], 2u, 4, false);
        at(0x104f39u);
        flags_.logic(gp_[edx] & 1u, 1);
        at(0x104f3cu);
        if (!flags_.zf) {
            at(0x104f3eu);
            gp_[eax] = gp_[edi];
            call(dispatch, 0x106710u, 0x104f40u, 0x104f45u);
            at(0x104f45u);
        } else {
            at(0x104f47u);
            state_.set(eax, flags_.logic(0u, 1), 1, 0);
        }
    }

    template<class Dispatch>
    void retire_spent_source(Dispatch &dispatch) {
        state_.set(ecx, read(0x104f49u, local(0x13), 1), 1, 0);
        at(0x104f4du);
        flags_.logic(gp_[ecx] & 0xffu, 1);
        at(0x104f4fu);
        if (!flags_.zf)
            return;
        at(0x104f51u);
        flags_.logic(gp_[eax] & 0xffu, 1);
        at(0x104f53u);
        if (!flags_.zf)
            return;
        save(0x104f55u, edi);
        call(dispatch, 0xba570u, 0x104f56u, 0x104f5bu);
    }

    template<class Dispatch>
    void submit_pickup_sound(Dispatch &dispatch) {
        flags_.minus(read(0x104f5bu, local(0x40)), 0xffffffffu, 4);
        at(0x104f60u);
        if (flags_.zf)
            return;
        state_.set(ecx, read(0x104f62u, gp_[ebp], 1), 1, 0);
        at(0x104f65u);
        gp_[eax] = 1u;
        at(0x104f6au);
        gp_[eax] = flags_.shift(gp_[eax], gp_[ecx] & 0xffu, 4);
        at(0x104f6cu);
        flags_.logic(gp_[eax] & 4u, 1);
        at(0x104f6eu);
        if (!flags_.zf) {
            gp_[eax] = read(0x104f70u, gp_[esi] + 0x268u);
            at(0x104f76u);
        } else {
            gp_[ecx] = read(0x104f78u, gp_[ebx]);
            gp_[edx] = read(0x104f7au, 0x4f0414u);
            at(0x104f80u);
            gp_[ecx] = flags_.logic(low(ecx), 4);
            at(0x104f86u);
            gp_[ecx] = flags_.shift(gp_[ecx], 4u, 4);
            gp_[eax] = read(0x104f89u, gp_[edx] + gp_[ecx] + 8u);
            gp_[eax] = read(0x104f8du, gp_[eax] + 0x138u);
        }
        at(0x104f93u);
        flags_.minus(gp_[eax], 0xffffffffu, 4);
        at(0x104f96u);
        if (flags_.zf)
            return;
        state_.xmm[0] = _mm_set_ss(std::bit_cast<float>(read(0x104f98u, 0x46a0d0u)));
        save(0x104fa0u, eax);
        call(dispatch, 0x18c4b0u, 0x104fa1u, 0x104fa6u);
    }

    template<class Dispatch>
    void publish_ammunition(Dispatch &dispatch) {
        gp_[eax] = read(0x104fa6u, local(0x44));
        gp_[ecx] = extend(read(0x104faau, gp_[eax], 2));
        gp_[edx] = read(0x104fadu, local(0x18));
        gp_[edi] = read(0x104fb1u, gp_[edx]);
        gp_[esi] = read(0x104fb3u, gp_[ebx]);
        save(0x104fb5u, ecx);
        gp_[ecx] = read(0x104fb6u, local(0x40));
        call(dispatch, 0xb2ad0u, 0x104fbau, 0x104fbfu);
    }

    template<class Dispatch>
    void notify_weapon_change(Dispatch &dispatch) {
        gp_[eax] = read(0x104fbfu, local(0x34));
        call(dispatch, 0xb1f00u, 0x104fc3u, 0x104fc8u);
    }

    template<class Dispatch>
    void mark_source_ammunition_dirty(Dispatch &dispatch) {
        state_.set(ecx, read(0x104fc8u, gp_[ebp], 1), 1, 0);
        at(0x104fcbu);
        gp_[eax] = 1u;
        at(0x104fd0u);
        gp_[eax] = flags_.shift(gp_[eax], gp_[ecx] & 0xffu, 4);
        at(0x104fd2u);
        flags_.logic(gp_[eax] & 4u, 1);
        at(0x104fd4u);
        if (flags_.zf)
            return;
        gp_[ecx] = read(0x104fd6u, 0x4ecbd0u);
        gp_[edx] = read(0x104fdcu, gp_[ecx] + 0x44u);
        gp_[eax] = read(0x104fdfu, local(0x2c));
        gp_[eax] = read(0x104fe3u, gp_[edx] + gp_[eax] + 8u);
        gp_[eax] = read(0x104fe7u, gp_[eax] + 0xd4u);
        at(0x104fedu);
        flags_.minus(gp_[eax], 0xffffffffu, 4);
        at(0x104ff0u);
        if (flags_.zf)
            return;
        push(0x104ff2u, 0x2000u);
        save(0x104ff7u, eax);
        call(dispatch, 0xb7e50u, 0x104ff8u, 0x104ffdu);
    }

    void finish_positive() {
        state_.set(eax, read(0x104ffdu, local(0x12), 1), 1, 0);
        finish(true);
    }

    template<class Dispatch>
    void publish(Dispatch dispatch) {
        wake_receiver(dispatch);
        wake_source(dispatch);
        if (should_defer()) {
            finish_deferred();
            return;
        }
        check_source_weapon(dispatch);
        retire_spent_source(dispatch);
        submit_pickup_sound(dispatch);
        publish_ammunition(dispatch);
        notify_weapon_change(dispatch);
        mark_source_ammunition_dirty(dispatch);
        finish_positive();
    }
};

// 106710 reads the two authored weapon-definition flags used by the
// source-item retirement decision. Its return keeps the original AL ABI.
template<class State>
void source_weapon_retention_flags(State &state) {
    auto &gp = state.gp;
    auto &flags = state.flags;
    using physics_step_detail::r;
    state.instruction_literal(0x106710u);
    gp[ecx] = r(state.memory, 0x4ecbd0u);
    state.instruction_literal(0x106716u);
    gp[edx] = r(state.memory, gp[ecx] + 0x44u);
    state.instruction_literal(0x106719u);
    gp[eax] = flags.logic(gp[eax] & 0xffffu, 4);
    state.instruction_literal(0x10671eu);
    gp[eax] *= 3u;
    state.instruction_literal(0x106721u);
    gp[eax] = r(state.memory, gp[edx] + gp[eax] * 4u + 8u);
    state.instruction_literal(0x106725u);
    gp[ecx] = r(state.memory, gp[eax]);
    state.instruction_literal(0x106727u);
    gp[edx] = r(state.memory, 0x4f0414u);
    state.instruction_literal(0x10672du);
    gp[ecx] = flags.logic(gp[ecx] & 0xffffu, 4);
    state.instruction_literal(0x106733u);
    gp[ecx] = flags.shift(gp[ecx], 4u, 4);
    state.instruction_literal(0x106736u);
    gp[eax] = r(state.memory, gp[edx] + gp[ecx] + 8u);
    state.instruction_literal(0x10673au);
    gp[eax] = r(state.memory, gp[eax] + 0x12cu);
    state.instruction_literal(0x106740u);
    gp[ecx] = gp[eax];
    state.instruction_literal(0x106742u);
    gp[ecx] = flags.right(gp[ecx], 22u, 4, false);
    state.instruction_literal(0x106745u);
    flags.logic(gp[ecx] & 1u, 1);
    state.instruction_literal(0x106748u);
    if (flags.zf) {
        state.instruction_literal(0x10674au);
        gp[eax] = flags.right(gp[eax], 23u, 4, false);
        state.instruction_literal(0x10674du);
        flags.logic(gp[eax] & 1u, 1);
        state.instruction_literal(0x10674fu);
        if (flags.zf) {
            state.instruction_literal(0x106751u);
            state.set(eax, flags.logic(0u, 1), 1, 0);
            state.instruction_literal(0x106753u);
            (void)state.pop();
            return;
        }
    }
    state.instruction_literal(0x106754u);
    state.set(eax, 1u, 1, 0);
    state.instruction_literal(0x106756u);
    (void)state.pop();
}

} // namespace halo2::native_ammo_pickup_detail
