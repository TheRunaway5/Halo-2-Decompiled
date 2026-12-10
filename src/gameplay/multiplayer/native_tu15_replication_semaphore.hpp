#pragma once

#include "gameplay/multiplayer/native_tu15_replication_lock_abi.hpp"
#include "gameplay/multiplayer/native_tu15_replication_store.hpp"

namespace halo2::native_replication_semaphore_detail {

using namespace native_object_tick_detail::boundary;

template<class State>
class ReplicationSemaphore {
    State &state_;
    decltype(State::gp) &gp_ = state_.gp;
    decltype(State::flags) &flags_ = state_.flags;

    static constexpr std::uint32_t class_create_gate = 0x48d7d8u;
    static constexpr std::uint32_t pool_create_gate = 0x48d7f0u;

    void at(std::uint32_t site) { state_.instruction_literal(site); }
    std::uint32_t stack(unsigned offset) const { return gp_[esp] + offset; }

    std::uint32_t load(std::uint32_t site, std::uint32_t address) {
        at(site);
        return physics_step_detail::r(state_.memory, address, 4u);
    }

    void store(std::uint32_t site, std::uint32_t address, std::uint32_t value) {
        at(site);
        physics_step_detail::w(state_.memory, state_.observe, site, address, 4u, value);
    }

    void push(std::uint32_t site, std::uint32_t value) {
        at(site);
        native_two_bone_solve::push_word(state_, site, value);
    }

    void push_field(std::uint32_t site, std::uint32_t address) {
        const auto value = load(site, address);
        native_two_bone_solve::push_word(state_, site, value);
    }

    void pop(std::uint32_t site, unsigned reg) {
        at(site);
        gp_[reg] = state_.pop();
    }

    void leave(std::uint32_t site, unsigned arguments = 0) {
        at(site);
        (void)state_.pop();
        gp_[esp] += arguments;
    }

    void leave_frame(std::uint32_t site) {
        at(site);
        gp_[esp] = gp_[ebp];
        gp_[ebp] = state_.pop();
    }

    bool signed_negative() const { return flags_.sf != flags_.of; }

    void set_last_error() {
        at(0x2dbc56u);
        gp_[eax] = physics_step_detail::r(state_.memory, state_.fs_base + 0x24u, 1u);
        at(0x2dbc5eu);
        flags_.minus(gp_[eax], 2u, 1u);
        at(0x2dbc60u);
        if (flags_.cf)
            gp_[eax] = load(0x2dbc62u, state_.fs_base + 0x28u);
        gp_[ecx] = load(0x2dbc68u, state_.fs_base + 4u);
        gp_[eax] = load(0x2dbc6fu, 0x48c920u);
        gp_[eax] = load(0x2dbc74u, gp_[ecx] + gp_[eax] * 4u);
        gp_[ecx] = load(0x2dbc77u, stack(4u));
        store(0x2dbc7bu, gp_[eax] + 8u, gp_[ecx]);
        leave(0x2dbc81u, 4u);
    }

    void enter_destructor(std::uint32_t entry, std::uint32_t handler) {
        push(entry, 0xffffffffu);
        push(entry + 2u, handler);
        gp_[eax] = load(entry + 7u, state_.fs_base);
        push(entry + 0xdu, gp_[eax]);
        store(entry + 0xeu, state_.fs_base, gp_[esp]);
        push(entry + 0x15u, gp_[ecx]);
        push(entry + 0x16u, gp_[esi]);
        at(entry + 0x17u);
        gp_[esi] = gp_[ecx];
        store(entry + 0x19u, stack(4u), gp_[esi]);
    }

    void leave_destructor(std::uint32_t tail) {
        at(tail);
        gp_[ecx] = gp_[esi];
        store(tail + 2u, stack(0x10u), 0xffffffffu);
        push(tail + 0xau, tail + 0xfu);
        adjust_create_gate(0x338f40u, 0x48d7dcu, true);
        leave(0x338f4fu);
        gp_[ecx] = load(tail + 0xfu, stack(8u));
        pop(tail + 0x13u, esi);
        store(tail + 0x14u, state_.fs_base, gp_[ecx]);
        at(tail + 0x1bu);
        gp_[esp] = flags_.plus(gp_[esp], 0x10u, 4);
        leave(tail + 0x1eu);
    }

    template<class Dispatch>
    void close_destructor_handle(Dispatch &dispatch, std::uint32_t site, std::uint32_t diagnostic) {
        push(site, gp_[eax]);
        push(site + 1u, site + 6u);
        close(dispatch);
        at(site + 6u);
        flags_.logic(gp_[eax], 4);
        at(site + 8u);
        if (!flags_.zf)
            return;
        push(site + 0xau, 1u);
        push(site + 0xcu, diagnostic);
        push(site + 0x11u, site + 0x16u);
        dispatch(state_, 0x334f40u, site + 0x11u);
        at(site + 0x16u);
        gp_[esp] = flags_.plus(gp_[esp], 8u, 4);
    }

    void adjust_create_gate(std::uint32_t first, std::uint32_t gate, bool decrement) {
        at(first);
        gp_[ecx] = gate;
        at(first + 5u);
        gp_[eax] = decrement ? 0xffffffffu : 1u;
        native_replication_lock_detail::exchange_add(state_, first + 10u);
        at(first + 14u);
        gp_[eax] = flags_.increment(gp_[eax], 4, decrement);
    }

    template<class Dispatch>
    void import(Dispatch &dispatch, std::uint32_t site, std::uint32_t slot, std::uint32_t resume) {
        const auto target = load(site, slot);
        native_two_bone_solve::push_word(state_, site, resume);
        dispatch(state_, target, site);
    }

    // 2E01BA writes a negative relative time in 100 ns units, or returns
    // a null pointer for the original infinite wait value.
    void make_timeout() {
        gp_[eax] = load(0x2e01bau, stack(8u));
        at(0x2e01beu);
        flags_.minus(gp_[eax], 0xffffffffu, 4);
        at(0x2e01c1u);
        if (flags_.zf) {
            at(0x2e01c3u);
            gp_[eax] = flags_.logic(0, 4);
            at(0x2e01c5u);
            leave(0x2e01e5u, 8u);
            return;
        }
        at(0x2e01c7u);
        gp_[ecx] = 10000u;
        at(0x2e01ccu);
        const auto ticks = std::uint64_t(gp_[eax]) * gp_[ecx];
        gp_[eax] = std::uint32_t(ticks);
        gp_[edx] = std::uint32_t(ticks >> 32u);
        flags_.cf = flags_.of = gp_[edx] != 0;
        gp_[ecx] = load(0x2e01ceu, stack(4u));
        store(0x2e01d2u, gp_[ecx], gp_[eax]);
        at(0x2e01d4u);
        gp_[eax] = flags_.minus(0, gp_[eax], 4);
        store(0x2e01d6u, gp_[ecx] + 4u, gp_[edx]);
        at(0x2e01d9u);
        gp_[edx] = flags_.plus(gp_[edx], unsigned(flags_.cf), 4);
        at(0x2e01dcu);
        gp_[edx] = flags_.minus(0, gp_[edx], 4);
        store(0x2e01deu, gp_[ecx], gp_[eax]);
        store(0x2e01e0u, gp_[ecx] + 4u, gp_[edx]);
        at(0x2e01e3u);
        gp_[eax] = gp_[ecx];
        leave(0x2e01e5u, 8u);
    }

    template<class Dispatch>
    void wait_with_mode(Dispatch &dispatch) {
        push(0x2e0362u, gp_[ebp]);
        at(0x2e0363u);
        gp_[ebp] = gp_[esp];
        push(0x2e0365u, gp_[ecx]);
        push(0x2e0366u, gp_[ecx]);
        push(0x2e0367u, gp_[esi]);
        push_field(0x2e0368u, gp_[ebp] + 0xcu);
        at(0x2e036bu);
        gp_[eax] = gp_[ebp] - 8u;
        push(0x2e036eu, gp_[eax]);
        push(0x2e036fu, 0x2e0374u);
        make_timeout();
        at(0x2e0374u);
        gp_[esi] = gp_[eax];
        for (;;) {
            push(0x2e0376u, gp_[esi]);
            push_field(0x2e0377u, gp_[ebp] + 0x10u);
            push(0x2e037au, 1u);
            push_field(0x2e037cu, gp_[ebp] + 8u);
            import(dispatch, 0x2e037fu, 0x41b738u, 0x2e0385u);
            at(0x2e0385u);
            flags_.logic(gp_[eax], 4);
            at(0x2e0387u);
            if (signed_negative()) {
                push(0x2e0398u, gp_[eax]);
                push(0x2e0399u, 0x2e039eu);
                dispatch(state_, 0x2dbc84u, 0x2e0399u);
                at(0x2e039eu);
                gp_[eax] = flags_.logic(0xffffffffu, 4);
                break;
            }
            const auto alertable = load(0x2e0389u, gp_[ebp] + 0x10u);
            flags_.minus(alertable, 0, 4);
            at(0x2e038du);
            if (flags_.zf)
                break;
            at(0x2e038fu);
            flags_.minus(gp_[eax], 0x101u, 4);
            at(0x2e0394u);
            if (!flags_.zf) {
                at(0x2e0396u);
                break;
            }
        }
        pop(0x2e03a1u, esi);
        leave_frame(0x2e03a2u);
        leave(0x2e03a3u, 12u);
    }

public:
    explicit ReplicationSemaphore(State &state) : state_(state) {}

    // 338F00 registers the lock and initializes the first lock's shared limits.
    void register_lock() {
        at(0x338f00u);
        gp_[edx] = gp_[ecx];
        adjust_create_gate(0x338f02u, 0x48d7dcu, false);
        at(0x338f11u);
        flags_.minus(gp_[eax], 1u, 4);
        at(0x338f14u);
        gp_[eax] = gp_[edx];
        at(0x338f16u);
        if (flags_.zf) {
            store(0x338f18u, 0x48d7e0u, 0x10000u);
            at(0x338f22u);
            physics_step_detail::w(state_.memory, state_.observe, 0x338f22u, 0x48d7e4u, 2u, 1u);
            store(0x338f2bu, 0x48d7e8u, 0x4000000u);
            store(0x338f35u, 0x48d7ecu, 0x1000u);
        }
        leave(0x338f3fu);
    }

    // 334F70 constructs a registered class lock with no backing semaphore yet.
    void construct_class() {
        push(0x334f70u, gp_[esi]);
        at(0x334f71u);
        gp_[esi] = gp_[ecx];
        push(0x334f73u, 0x334f78u);
        register_lock();
        gp_[eax] = load(0x334f78u, stack(8u));
        gp_[ecx] = load(0x334f7cu, stack(0xcu));
        store(0x334f80u, gp_[esi], gp_[eax]);
        at(0x334f82u);
        gp_[eax] = flags_.logic(0, 4);
        store(0x334f84u, gp_[esi] + 0xcu, gp_[eax]);
        store(0x334f87u, gp_[esi] + 8u, gp_[eax]);
        store(0x334f8au, gp_[esi] + 0x10u, gp_[eax]);
        store(0x334f8du, gp_[esi] + 4u, gp_[ecx]);
        at(0x334f90u);
        gp_[eax] = gp_[esi];
        pop(0x334f92u, esi);
        leave(0x334f93u, 8u);
    }

    // 339F80 owns the two lazy pool semaphore slots and reader/writer state.
    template<class Dispatch>
    void construct_pool(Dispatch &&dispatch) {
        push(0x339f80u, 0xffffffffu);
        push(0x339f82u, 0x3802e8u);
        gp_[eax] = load(0x339f87u, state_.fs_base);
        push(0x339f8du, gp_[eax]);
        store(0x339f8eu, state_.fs_base, gp_[esp]);
        push(0x339f95u, gp_[ecx]);
        push(0x339f96u, gp_[esi]);
        at(0x339f97u);
        gp_[esi] = gp_[ecx];
        push(0x339f99u, gp_[edi]);
        store(0x339f9au, stack(8u), gp_[esi]);
        push(0x339f9eu, 0x339fa3u);
        register_lock();

        gp_[eax] = load(0x339fa3u, stack(0x1cu));
        at(0x339fa7u);
        gp_[edi] = flags_.logic(0, 4);
        at(0x339fa9u);
        flags_.minus(gp_[eax], gp_[edi], 4);
        store(0x339fabu, gp_[esi] + 8u, gp_[edi]);
        store(0x339faeu, gp_[esi] + 0xcu, gp_[edi]);
        store(0x339fb1u, gp_[esi] + 0x14u, gp_[edi]);
        store(0x339fb4u, stack(0x14u), gp_[edi]);
        store(0x339fb8u, gp_[esi] + 0x10u, gp_[edi]);
        store(0x339fbbu, gp_[esi] + 0x18u, gp_[edi]);
        store(0x339fbeu, gp_[esi] + 0x1cu, gp_[edi]);
        at(0x339fc1u);
        if (flags_.zf || signed_negative()) {
            push(0x339fc7u, 1u);
            push(0x339fc9u, 0x420e64u);
            push(0x339fceu, 0x339fd3u);
            dispatch(state_, 0x334f40u, 0x339fceu);
            at(0x339fd3u);
            gp_[esp] = flags_.plus(gp_[esp], 8u, 4);
        } else {
            store(0x339fc3u, gp_[esi], gp_[eax]);
            at(0x339fc5u);
        }

        gp_[eax] = load(0x339fd6u, stack(0x20u));
        at(0x339fdau);
        flags_.minus(gp_[eax], gp_[edi], 4);
        at(0x339fdcu);
        auto capacity_valid = !flags_.zf && !signed_negative();
        if (capacity_valid) {
            at(0x339fdeu);
            flags_.minus(gp_[eax], 0x100u, 4);
            at(0x339fe3u);
            capacity_valid = flags_.zf || signed_negative();
        }
        if (capacity_valid) {
            store(0x339fe5u, gp_[esi] + 4u, gp_[eax]);
            pop(0x339fe8u, edi);
            at(0x339fe9u);
            gp_[eax] = gp_[esi];
            pop(0x339febu, esi);
            gp_[ecx] = load(0x339fecu, stack(4u));
            store(0x339ff0u, state_.fs_base, gp_[ecx]);
            at(0x339ff7u);
            gp_[esp] = flags_.plus(gp_[esp], 0x10u, 4);
            leave(0x339ffau, 8u);
            return;
        }
        push(0x339ffdu, 1u);
        push(0x339fffu, 0x420e30u);
        push(0x33a004u, 0x33a009u);
        dispatch(state_, 0x334f40u, 0x33a004u);
        gp_[ecx] = load(0x33a009u, stack(0x14u));
        at(0x33a00du);
        gp_[esp] = flags_.plus(gp_[esp], 8u, 4);
        pop(0x33a010u, edi);
        at(0x33a011u);
        gp_[eax] = gp_[esi];
        pop(0x33a013u, esi);
        store(0x33a014u, state_.fs_base, gp_[ecx]);
        at(0x33a01bu);
        gp_[esp] = flags_.plus(gp_[esp], 0x10u, 4);
        leave(0x33a01eu, 8u);
    }

    // 335150 retires the one class semaphore before the lock base destructor.
    template<class Dispatch>
    void destroy_class(Dispatch &&dispatch) {
        enter_destructor(0x335150u, 0x380048u);
        gp_[eax] = load(0x33516du, gp_[esi] + 8u);
        at(0x335170u);
        flags_.logic(gp_[eax], 4);
        store(0x335172u, stack(0x10u), 0);
        at(0x33517au);
        if (!flags_.zf)
            close_destructor_handle(dispatch, 0x33517cu, 0x4208a8u);
        leave_destructor(0x335195u);
    }

    // 33A1B0 retires the writer and reader semaphore aliases in source order.
    template<class Dispatch>
    void destroy_pool(Dispatch &&dispatch) {
        enter_destructor(0x33a1b0u, 0x3802e8u);
        gp_[eax] = load(0x33a1cdu, gp_[esi] + 0x18u);
        at(0x33a1d0u);
        flags_.logic(gp_[eax], 4);
        store(0x33a1d2u, stack(0x10u), 0);
        at(0x33a1dau);
        if (!flags_.zf)
            close_destructor_handle(dispatch, 0x33a1dcu, 0x420ef0u);
        gp_[eax] = load(0x33a1f5u, gp_[esi] + 0x10u);
        at(0x33a1f8u);
        flags_.logic(gp_[eax], 4);
        at(0x33a1fau);
        if (!flags_.zf)
            close_destructor_handle(dispatch, 0x33a1fcu, 0x420ef0u);
        leave_destructor(0x33a215u);
    }

    // 334FA0 publishes the class semaphore under the creation counter.
    template<class Dispatch>
    void ensure_class(Dispatch &&dispatch) {
        push(0x334fa0u, gp_[esi]);
        at(0x334fa1u);
        gp_[esi] = gp_[ecx];
        gp_[eax] = load(0x334fa3u, gp_[esi] + 8u);
        at(0x334fa6u);
        flags_.logic(gp_[eax], 4);
        at(0x334fa8u);
        if (flags_.zf) {
            at(0x334faau);
            do {
                adjust_create_gate(0x334fb0u, class_create_gate, false);
                at(0x334fbfu);
                flags_.minus(gp_[eax], 1u, 4);
                at(0x334fc2u);
                if (flags_.zf) {
                    gp_[eax] = load(0x334fc4u, gp_[esi] + 8u);
                    at(0x334fc7u);
                    flags_.logic(gp_[eax], 4);
                    at(0x334fc9u);
                    if (flags_.zf) {
                        gp_[eax] = load(0x334fecu, gp_[esi] + 4u);
                        push(0x334fefu, 0);
                        push(0x334ff1u, gp_[eax]);
                        push(0x334ff2u, 0);
                        push(0x334ff4u, 0);
                        push(0x334ff6u, 0x334ffbu);
                        dispatch(state_, 0x2e0269u, 0x334ff6u);
                        store(0x334ffbu, gp_[esi] + 8u, gp_[eax]);
                        adjust_create_gate(0x334ffeu, class_create_gate, true);
                        gp_[eax] = load(0x33500du, gp_[esi] + 8u);
                        at(0x335010u);
                        flags_.logic(gp_[eax], 4);
                        at(0x335012u);
                        state_.set(eax, unsigned(!flags_.zf), 1, 0);
                        pop(0x335015u, esi);
                        leave(0x335016u);
                        return;
                    }
                }
                adjust_create_gate(0x334fcbu, class_create_gate, true);
                push(0x334fdau, 1u);
                push(0x334fdcu, 0x334fe1u);
                dispatch(state_, 0x2e04a4u, 0x334fdcu);
                gp_[eax] = load(0x334fe1u, gp_[esi] + 8u);
                at(0x334fe4u);
                flags_.logic(gp_[eax], 4);
                at(0x334fe6u);
            } while (flags_.zf);
        }
        at(0x334fe8u);
        state_.set(eax, 1u, 1, 0);
        pop(0x334feau, esi);
        leave(0x334febu);
    }

    // 33A030 publishes either pool semaphore under the pool creation counter.
    template<class Dispatch>
    void ensure_pool(Dispatch &&dispatch) {
        push(0x33a030u, gp_[esi]);
        gp_[esi] = load(0x33a031u, stack(8u));
        flags_.minus(load(0x33a035u, gp_[esi]), 0, 4);
        at(0x33a038u);
        if (flags_.zf) {
            at(0x33a03au);
            do {
                adjust_create_gate(0x33a040u, pool_create_gate, false);
                at(0x33a04fu);
                flags_.minus(gp_[eax], 1u, 4);
                at(0x33a052u);
                if (flags_.zf) {
                    flags_.minus(load(0x33a054u, gp_[esi]), 0, 4);
                    at(0x33a057u);
                    if (flags_.zf) {
                        push(0x33a07au, 0);
                        push(0x33a07cu, 0x100u);
                        push(0x33a081u, 0);
                        push(0x33a083u, 0);
                        push(0x33a085u, 0x33a08au);
                        dispatch(state_, 0x2e0269u, 0x33a085u);
                        store(0x33a08au, gp_[esi], gp_[eax]);
                        adjust_create_gate(0x33a08cu, pool_create_gate, true);
                        flags_.minus(load(0x33a09bu, gp_[esi]), 0, 4);
                        at(0x33a09eu);
                        state_.set(eax, unsigned(!flags_.zf), 1, 0);
                        pop(0x33a0a1u, esi);
                        leave(0x33a0a2u, 4u);
                        return;
                    }
                }
                adjust_create_gate(0x33a059u, pool_create_gate, true);
                push(0x33a068u, 1u);
                push(0x33a06au, 0x33a06fu);
                dispatch(state_, 0x2e04a4u, 0x33a06au);
                flags_.minus(load(0x33a06fu, gp_[esi]), 0, 4);
                at(0x33a072u);
            } while (flags_.zf);
        }
        at(0x33a074u);
        state_.set(eax, 1u, 1, 0);
        pop(0x33a076u, esi);
        leave(0x33a077u, 4u);
    }

    // 2E0478 supplies the nonalertable mode to the original wait wrapper.
    template<class Dispatch>
    void wait(Dispatch &&dispatch) {
        push(0x2e0478u, 0);
        push_field(0x2e047au, stack(0xcu));
        push_field(0x2e047eu, stack(0xcu));
        push(0x2e0482u, 0x2e0487u);
        wait_with_mode(dispatch);
        leave(0x2e0487u, 8u);
    }

    // 2E04A4 supplies the nonalertable mode to the semaphore creation delay.
    template<class Dispatch>
    void delay_creation(Dispatch &&dispatch) {
        push(0x2e04a4u, 0);
        push_field(0x2e04a6u, stack(8u));
        push(0x2e04aau, 0x2e04afu);
        push(0x2e0426u, gp_[ebp]);
        at(0x2e0427u);
        gp_[ebp] = gp_[esp];
        push(0x2e0429u, gp_[ecx]);
        push(0x2e042au, gp_[ecx]);
        push(0x2e042bu, gp_[esi]);
        push_field(0x2e042cu, gp_[ebp] + 8u);
        at(0x2e042fu);
        gp_[eax] = gp_[ebp] - 8u;
        push(0x2e0432u, gp_[eax]);
        push(0x2e0433u, 0x2e0438u);
        make_timeout();
        at(0x2e0438u);
        gp_[esi] = gp_[eax];
        at(0x2e043au);
        flags_.logic(gp_[esi], 4);
        at(0x2e043cu);
        if (flags_.zf) {
            const auto low = load(0x2e043eu, gp_[ebp] - 8u);
            auto next_flags = flags_;
            const auto zeroed = next_flags.logic(low & gp_[eax], 4);
            native_replication_store_detail::store_and_commit(
                state_, 0x2e043eu, gp_[ebp] - 8u, 4u, zeroed, [&] { flags_ = next_flags; });
            store(0x2e0441u, gp_[ebp] - 4u, 0x80000000u);
            at(0x2e0448u);
            gp_[esi] = gp_[ebp] - 8u;
        }
        for (;;) {
            push(0x2e044bu, gp_[esi]);
            push_field(0x2e044cu, gp_[ebp] + 0xcu);
            push(0x2e044fu, 1u);
            import(dispatch, 0x2e0451u, 0x41b740u, 0x2e0457u);
            const auto alertable = load(0x2e0457u, gp_[ebp] + 0xcu);
            flags_.minus(alertable, 0, 4);
            at(0x2e045bu);
            if (flags_.zf)
                break;
            at(0x2e045du);
            flags_.minus(gp_[eax], 0x101u, 4);
            at(0x2e0462u);
            if (!flags_.zf)
                break;
        }
        at(0x2e0464u);
        gp_[ecx] = 0xc0u;
        at(0x2e0469u);
        flags_.minus(gp_[eax], gp_[ecx], 4);
        pop(0x2e046bu, esi);
        at(0x2e046cu);
        if (flags_.zf) {
            at(0x2e046eu);
            gp_[eax] = gp_[ecx];
            at(0x2e0470u);
        } else {
            at(0x2e0472u);
            gp_[eax] = flags_.logic(0, 4);
        }
        leave_frame(0x2e0474u);
        leave(0x2e0475u, 8u);
        leave(0x2e04afu, 4u);
    }

    // 2E02C4 crosses the original semaphore release import and maps its status.
    template<class Dispatch>
    void release(Dispatch &&dispatch) {
        push_field(0x2e02c4u, stack(0xcu));
        push_field(0x2e02c8u, stack(0xcu));
        push_field(0x2e02ccu, stack(0xcu));
        import(dispatch, 0x2e02d0u, 0x41b72cu, 0x2e02d6u);
        at(0x2e02d6u);
        flags_.logic(gp_[eax], 4);
        at(0x2e02d8u);
        if (signed_negative()) {
            push(0x2e02dfu, gp_[eax]);
            push(0x2e02e0u, 0x2e02e5u);
            dispatch(state_, 0x2dbc84u, 0x2e02e0u);
            at(0x2e02e5u);
            gp_[eax] = flags_.logic(0, 4);
        } else {
            at(0x2e02dau);
            gp_[eax] = flags_.logic(0, 4);
            at(0x2e02dcu);
            gp_[eax] = flags_.increment(gp_[eax], 4, false);
            at(0x2e02ddu);
        }
        leave(0x2e02e7u, 12u);
    }

    // CloseHandle for the authenticated class and pool destructor callers.
    template<class Dispatch>
    void close(Dispatch &&dispatch) {
        push_field(0x2dbe2au, stack(4u));
        import(dispatch, 0x2dbe2eu, 0x41b624u, 0x2dbe34u);
        at(0x2dbe34u);
        flags_.logic(gp_[eax], 4);
        at(0x2dbe36u);
        if (signed_negative()) {
            push(0x2dbe3du, gp_[eax]);
            push(0x2dbe3eu, 0x2dbe43u);
            dispatch(state_, 0x2dbc84u, 0x2dbe3eu);
            at(0x2dbe43u);
            gp_[eax] = flags_.logic(0, 4);
        } else {
            at(0x2dbe38u);
            gp_[eax] = flags_.logic(0, 4);
            at(0x2dbe3au);
            gp_[eax] = flags_.increment(gp_[eax], 4, false);
            at(0x2dbe3bu);
        }
        leave(0x2dbe45u, 4u);
    }

    // 2E0269 initializes the native semaphore request and retains the real import.
    template<class Dispatch>
    void create(Dispatch &&dispatch) {
        push(0x2e0269u, gp_[ebp]);
        at(0x2e026au);
        gp_[ebp] = gp_[esp];
        at(0x2e026cu);
        gp_[esp] = flags_.minus(gp_[esp], 0x14u, 4);
        const auto name = load(0x2e026fu, gp_[ebp] + 0x14u);
        flags_.minus(name, 0, 4);
        at(0x2e0273u);
        if (flags_.zf) {
            at(0x2e0287u);
            gp_[eax] = flags_.logic(0, 4);
        } else {
            push(0x2e0275u, name);
            at(0x2e0278u);
            gp_[eax] = gp_[ebp] - 8u;
            push(0x2e027bu, gp_[eax]);
            at(0x2e027cu);
            gp_[eax] = gp_[ebp] - 0x14u;
            push(0x2e027fu, gp_[eax]);
            push(0x2e0280u, 0x2e0285u);
            dispatch(state_, 0x2e0192u, 0x2e0280u);
            at(0x2e0285u);
        }
        push_field(0x2e0289u, gp_[ebp] + 0x10u);
        push_field(0x2e028cu, gp_[ebp] + 0xcu);
        push(0x2e028fu, gp_[eax]);
        at(0x2e0290u);
        gp_[eax] = gp_[ebp] + 0x14u;
        push(0x2e0293u, gp_[eax]);
        import(dispatch, 0x2e0294u, 0x41b728u, 0x2e029au);
        at(0x2e029au);
        flags_.logic(gp_[eax], 4);
        at(0x2e029cu);
        if (signed_negative()) {
            push(0x2e02b8u, gp_[eax]);
            push(0x2e02b9u, 0x2e02beu);
            dispatch(state_, 0x2dbc84u, 0x2e02b9u);
            at(0x2e02beu);
            gp_[eax] = flags_.logic(0, 4);
        } else {
            at(0x2e029eu);
            flags_.minus(gp_[eax], 0x40000000u, 4);
            at(0x2e02a3u);
            if (flags_.zf) {
                push(0x2e02a5u, 0xb7u);
                at(0x2e02aau);
            } else {
                push(0x2e02acu, 0);
            }
            push(0x2e02aeu, 0x2e02b3u);
            set_last_error();
            gp_[eax] = load(0x2e02b3u, gp_[ebp] + 0x14u);
            at(0x2e02b6u);
        }
        leave_frame(0x2e02c0u);
        leave(0x2e02c1u, 16u);
    }
};

} // namespace halo2::native_replication_semaphore_detail
