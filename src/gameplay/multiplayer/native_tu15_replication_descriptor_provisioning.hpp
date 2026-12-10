#pragma once

#include "gameplay/multiplayer/native_tu15_replication_class_allocation.hpp"
#include "gameplay/multiplayer/native_tu15_replication_descriptor_initialization.hpp"
#include "gameplay/multiplayer/native_tu15_replication_directory_growth.hpp"
#include "gameplay/multiplayer/native_tu15_replication_free_class_list.hpp"
#include "gameplay/multiplayer/native_tu15_replication_pool_registration.hpp"

namespace halo2::native_replication_descriptor_provisioning_detail {

using namespace native_object_tick_detail::boundary;

template<class State>
class DescriptorProvisioning {
    State &state_;
    decltype(State::gp) &gp_ = state_.gp;
    decltype(State::flags) &flags_ = state_.flags;

    void at(std::uint32_t site) { state_.instruction_literal(site); }
    std::uint32_t stack(unsigned offset) const { return gp_[esp] + offset; }

    std::uint32_t load(std::uint32_t site, std::uint32_t address, unsigned width = 4) {
        at(site);
        return physics_step_detail::r(state_.memory, address, width);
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

    bool greater() const { return !flags_.zf && flags_.sf == flags_.of; }
    bool less() const { return flags_.sf != flags_.of; }

    bool foreign_thread(std::uint32_t branch, std::uint32_t read_thread, std::uint32_t comparison,
                        std::uint32_t owner_branch, unsigned policy) {
        at(branch);
        if (flags_.zf)
            return false;
        native_replication_lock_detail::read_thread_id(state_, read_thread, comparison);
        const auto owner = load(comparison, gp_[policy] + 4u);
        flags_.minus(gp_[eax], owner, 4);
        at(owner_branch);
        return !flags_.zf;
    }

    [[noreturn]] void locking_service(std::uint32_t site) {
        at(site);
        throw std::runtime_error("Replication descriptor provisioning requires the original lock operation");
    }

    bool try_provisioning_lock(std::uint32_t site) {
        if (physics_step_detail::r(state_.memory, stack(0x34u)) != 0x339ce9u)
            locking_service(site);
        native_replication_lock_detail::exchange_lock_word<true>(state_, site);
        at(site + 4u);
        flags_.logic(gp_[eax], 4);
        at(site + 6u);
        state_.set(eax, unsigned(flags_.zf), 1, 0);
        at(site + 9u);
        flags_.logic(gp_[eax], 1);
        at(site + 0xbu);
        return !flags_.zf;
    }

    template<class Dispatch>
    void release_provisioning_lock(Dispatch &dispatch, std::uint32_t site, unsigned lock) {
        if (physics_step_detail::r(state_.memory, stack(0x34u)) != 0x339ce9u)
            locking_service(site);
        native_replication_lock_detail::exchange_lock_word<false>(state_, site);
        gp_[eax] = load(site + 3u, gp_[lock] + 0x10u);
        at(site + 6u);
        flags_.logic(gp_[eax], 4);
        at(site + 8u);
        if (!greater())
            return;
        at(site + 0xau);
        gp_[ecx] = gp_[lock];
        push(site + 0xcu, site + 0x11u);
        dispatch(state_, 0x3350d0u, site + 0xcu);
    }

    template<class Dispatch>
    void enter_provisioning(Dispatch &dispatch) {
        push(0x3355a0u, 0xffffffffu);
        push(0x3355a2u, 0x3800e2u);
        gp_[eax] = load(0x3355a7u, state_.fs_base);
        push(0x3355adu, gp_[eax]);
        store(0x3355aeu, state_.fs_base, gp_[esp]);
        at(0x3355b5u);
        gp_[esp] = flags_.minus(gp_[esp], 0x18u, 4);
        gp_[eax] = load(0x3355b8u, stack(0x28u));
        push(0x3355bcu, gp_[ebx]);
        state_.set(ebx, load(0x3355bdu, gp_[eax] + 0x56u, 2), 2, 0);
        push(0x3355c1u, gp_[ebp]);
        push(0x3355c2u, gp_[esi]);
        at(0x3355c3u);
        gp_[esi] = gp_[ecx];
        push(0x3355c5u, gp_[edi]);
        gp_[edi] = load(0x3355c6u, gp_[esi] + 0x38u);
        state_.set(eax, load(0x3355c9u, gp_[edi] + 0x20u, 1), 1, 0);
        at(0x3355ccu);
        flags_.logic(gp_[eax], 1);
        store(0x3355ceu, stack(0x14u), 0);
        if (!foreign_thread(0x3355d6u, 0x3355d8u, 0x3355ddu, 0x3355e0u, edi))
            return;
        at(0x3355e2u);
        gp_[edi] = gp_[esi] + 0x3cu;
        at(0x3355e5u);
        gp_[ecx] = gp_[edi] + 0xcu;
        store(0x3355e8u, stack(0x20u), gp_[ecx]);
        gp_[ecx] = load(0x3355ecu, stack(0x20u));
        at(0x3355f0u);
        gp_[edx] = 1u;
        at(0x3355f5u);
        gp_[eax] = 0;
        if (try_provisioning_lock(0x3355fau))
            return;
        push(0x335607u, 0xffffffffu);
        at(0x335609u);
        gp_[ecx] = gp_[edi];
        push(0x33560bu, 0x335610u);
        dispatch(state_, 0x335020u, 0x33560bu);
    }

    void populate_metadata_slots() {
        gp_[ecx] = load(0x3356b2u, gp_[esi] + 0x1cu);
        gp_[edx] = load(0x3356b5u, gp_[esi] + 0x2cu);
        gp_[ebx] = load(0x3356b8u, stack(0x18u));
        store(0x3356bcu, gp_[edx] + gp_[ecx] * 4u, gp_[eax]);
        gp_[ecx] = load(0x3356bfu, gp_[esi] + 0x1cu);
        at(0x3356c2u);
        gp_[ecx] = flags_.increment(gp_[ecx], 4, false);
        at(0x3356c3u);
        flags_.logic(gp_[ebx], 4);
        store(0x3356c5u, gp_[esi] + 0x1cu, gp_[ecx]);
        at(0x3356c8u);
        gp_[edi] = gp_[eax];
        at(0x3356cau);
        if (!greater())
            return;
        gp_[eax] = load(0x3356ccu, stack(0x10u));
        at(0x3356d0u);
        gp_[eax] = flags_.plus(gp_[eax], 0xcu, 4);
        store(0x3356d3u, stack(0x18u), gp_[eax]);
        at(0x3356d7u);

        native_replication_descriptor_initialization_detail::DescriptorInitialization initialize{state_};
        native_replication_descriptor_reclamation_detail::DescriptorReclamation links{state_};
        do {
            initialize.initialize_metadata_slot();
            at(0x335708u);
            gp_[ecx] = gp_[edi];
            store(0x33570au, stack(0x30u), 0xffffffffu);
            push(0x335712u, 0x335717u);
            links.recycle_descriptor();
            gp_[edx] = load(0x335717u, stack(0x18u));
            push(0x33571bu, gp_[edx]);
            at(0x33571cu);
            gp_[ecx] = gp_[edi] + 8u;
            push(0x33571fu, 0x335724u);
            links.append_node();
            at(0x335724u);
            gp_[edi] = flags_.plus(gp_[edi], gp_[ebp], 4);
            at(0x335726u);
            gp_[ebx] = flags_.increment(gp_[ebx], 4, true);
            at(0x335727u);
        } while (!flags_.zf);
    }

    template<class Dispatch>
    void allocate_metadata_page(Dispatch &dispatch) {
        gp_[eax] = load(0x33562bu, gp_[ebx] + 0x1cu);
        at(0x33562eu);
        gp_[eax] = flags_.increment(gp_[eax], 4, true);
        at(0x33562fu);
        gp_[eax] = gp_[eax] * 4u + 0x40u;
        at(0x335636u);
        gp_[ebp] = gp_[eax] + 0x1fu;
        gp_[eax] = load(0x335639u, gp_[esi] + 0x10u);
        at(0x33563cu);
        gp_[edx] = 0u - (gp_[eax] >> 31u);
        at(0x33563du);
        gp_[ebp] = flags_.logic(gp_[ebp] & 0xffffffe0u, 4);
        at(0x335640u);
        state_.quotient(gp_[ebp], true);
        gp_[edx] = load(0x335642u, gp_[esi] + 0x1cu);
        store(0x335645u, stack(0x18u), gp_[eax]);
        const auto limit = load(0x335649u, gp_[esi] + 0xcu);
        flags_.minus(gp_[edx], limit, 4);
        at(0x33564cu);
        if (!less()) {
            at(0x33564eu);
            gp_[ecx] = gp_[esi];
            push(0x335650u, 0x335655u);
            native_replication_directory_growth_detail::DirectoryGrowth{state_}.run(dispatch);
            gp_[eax] = load(0x335655u, gp_[esi] + 0x28u);
            at(0x335658u);
            gp_[eax] = flags_.plus(gp_[eax], gp_[edi], 4);
            store(0x33565au, stack(0x10u), gp_[eax]);
            at(0x33565eu);
            gp_[ebx] = gp_[eax];
        }
        gp_[eax] = load(0x335660u, stack(0x18u));
        at(0x335664u);
        flags_.logic(gp_[eax], 4);
        at(0x335666u);
        if (!greater())
            return;
        gp_[eax] = load(0x33566cu, gp_[esi] + 0x1cu);
        const auto current_limit = load(0x33566fu, gp_[esi] + 0xcu);
        flags_.minus(gp_[eax], current_limit, 4);
        at(0x335672u);
        if (!less())
            return;
        gp_[edi] = load(0x335678u, gp_[esi] + 0x10u);
        gp_[ecx] = load(0x33567bu, gp_[esi] + 0x30u);
        gp_[edx] = load(0x33567eu, gp_[ecx]);
        push(0x335680u, 0);
        push(0x335682u, gp_[edi]);
        at(0x335683u);
        gp_[ebx] = gp_[edi] - 1u;
        push(0x335686u, gp_[ebx]);
        native_replication_arena_pages_detail::ArenaPages pages{state_};
        pages.template invoke_provider<true>(dispatch, 0x335687u, 0x33568au, gp_[edx]);
        at(0x33568au);
        flags_.logic(gp_[eax], 4);
        at(0x33568cu);
        if (!flags_.zf) {
            at(0x335692u);
            flags_.logic(gp_[ebx] & gp_[eax], 4);
            at(0x335694u);
            if (flags_.zf) {
                populate_metadata_slots();
            } else {
                gp_[ecx] = load(0x335696u, gp_[esi] + 0x30u);
                gp_[edx] = load(0x335699u, gp_[ecx]);
                push(0x33569bu, 0);
                push(0x33569du, gp_[edi]);
                push(0x33569eu, gp_[eax]);
                pages.template invoke_provider<false>(dispatch, 0x33569fu, 0x3356a1u, gp_[edx]);
                push(0x3356a1u, 1u);
                push(0x3356a3u, 0x420970u);
                push(0x3356a8u, 0x3356adu);
                dispatch(state_, 0x334f40u, 0x3356a8u);
                at(0x3356adu);
                gp_[esp] = flags_.plus(gp_[esp], 8u, 4);
                at(0x3356b0u);
            }
        }
        gp_[ebx] = load(0x335729u, stack(0x10u));
    }

    template<class Dispatch>
    bool detach_metadata_slot(Dispatch &dispatch) {
        gp_[eax] = load(0x33572du, gp_[ebx] + 0x10u);
        at(0x335730u);
        flags_.logic(gp_[eax], 4);
        at(0x335732u);
        if (flags_.zf)
            return false;
        gp_[ecx] = load(0x335738u, stack(0x38u));
        gp_[edx] = load(0x33573cu, gp_[ecx] + 0xcu);
        at(0x33573fu);
        gp_[edi] = gp_[eax] - 8u;
        at(0x335742u);
        gp_[eax] = gp_[ebx] + 0xcu;
        at(0x335745u);
        gp_[ecx] = gp_[edi] + 8u;
        push(0x335748u, gp_[eax]);
        store(0x335749u, stack(0x20u), gp_[edx]);
        store(0x33574du, stack(0x18u), gp_[edi]);
        store(0x335751u, stack(0x1cu), gp_[eax]);
        store(0x335755u, stack(0x24u), gp_[ecx]);
        push(0x335759u, 0x33575eu);
        native_replication_descriptor_reclamation_detail::DescriptorReclamation{state_}.unlink_node();

        gp_[ebp] = load(0x33575eu, gp_[esi] + 0x38u);
        state_.set(eax, load(0x335761u, gp_[ebp] + 0x20u, 1), 1, 0);
        at(0x335764u);
        flags_.logic(gp_[eax], 1);
        if (!foreign_thread(0x335766u, 0x335768u, 0x33576du, 0x335770u, ebp))
            return true;
        at(0x335772u);
        gp_[edx] = gp_[esi] + 0x3cu;
        at(0x335775u);
        gp_[eax] = gp_[edx] + 0xcu;
        store(0x335778u, stack(0x24u), gp_[eax]);
        gp_[ecx] = load(0x33577cu, stack(0x24u));
        at(0x335780u);
        gp_[eax] = 0;
        release_provisioning_lock(dispatch, 0x335785u, edx);
        return true;
    }

    template<class Dispatch>
    void allocate_backing_span(Dispatch &dispatch) {
        gp_[ecx] = load(0x335796u, stack(0x38u));
        gp_[ecx] = load(0x33579au, gp_[ecx] + 0xcu);
        at(0x33579du);
        flags_.minus(gp_[ecx], 0xffffffffu, 4);
        gp_[ebp] = load(0x3357a0u, stack(0x3cu));
        at(0x3357a4u);
        if (!flags_.zf) {
            at(0x3357a6u);
            flags_.minus(gp_[ebp], 0xffffffffu, 4);
            at(0x3357a9u);
            if (flags_.zf) {
                push(0x3357abu, 0x3357b0u);
                allocate_recursive_backing(dispatch);
                store(0x3357b0u, stack(0x3cu), gp_[eax]);
                at(0x3357b4u);
                return;
            }
        }
        gp_[edx] = load(0x3357b6u, gp_[esi] + 0x34u);
        gp_[ebx] = load(0x3357b9u, gp_[edx] + 0x24u);
        at(0x3357bcu);
        gp_[ebx] = flags_.increment(gp_[ebx], 4, true);
        at(0x3357bdu);
        flags_.minus(gp_[ebp], 0xffffffffu, 4);
        at(0x3357c0u);
        if (flags_.zf) {
            gp_[eax] = load(0x3357c2u, stack(0x38u));
            gp_[ebp] = load(0x3357c6u, gp_[eax] + 0x24u);
        }
        gp_[ecx] = load(0x3357c9u, gp_[esi] + 0x30u);
        gp_[edx] = load(0x3357ccu, gp_[ecx]);
        push(0x3357ceu, 1u);
        push(0x3357d0u, gp_[ebp]);
        push(0x3357d1u, gp_[ebx]);
        store(0x3357d2u, stack(0x28u), 0xffffffffu);
        native_replication_arena_pages_detail::ArenaPages pages{state_};
        pages.template invoke_provider<true>(dispatch, 0x3357dau, 0x3357ddu, gp_[edx]);
        at(0x3357ddu);
        flags_.logic(gp_[eax], 4);
        at(0x3357dfu);
        if (flags_.zf) {
            store(0x335805u, stack(0x3cu), 0);
        } else {
            at(0x3357e1u);
            flags_.logic(gp_[ebx] & gp_[eax], 4);
            at(0x3357e3u);
            if (flags_.zf) {
                store(0x3357e5u, stack(0x3cu), gp_[eax]);
                at(0x3357e9u);
            } else {
                gp_[ecx] = load(0x3357ebu, gp_[esi] + 0x30u);
                gp_[edx] = load(0x3357eeu, gp_[ecx]);
                push(0x3357f0u, 1u);
                push(0x3357f2u, gp_[ebp]);
                push(0x3357f3u, gp_[eax]);
                pages.template invoke_provider<false>(dispatch, 0x3357f4u, 0x3357f6u, gp_[edx]);
                push(0x3357f6u, 1u);
                push(0x3357f8u, 0x420970u);
                push(0x3357fdu, 0x335802u);
                dispatch(state_, 0x334f40u, 0x3357fdu);
                at(0x335802u);
                gp_[esp] = flags_.plus(gp_[esp], 8u, 4);
                store(0x335805u, stack(0x3cu), 0);
            }
        }
        gp_[ebx] = load(0x33580du, stack(0x10u));
    }

    template<class Dispatch>
    void reacquire_provisioning(Dispatch &dispatch) {
        gp_[eax] = load(0x335811u, gp_[esi] + 0x38u);
        state_.set(ecx, load(0x335814u, gp_[eax] + 0x20u, 1), 1, 0);
        at(0x335817u);
        flags_.logic(gp_[ecx], 1);
        store(0x335819u, stack(0x24u), gp_[eax]);
        at(0x33581du);
        if (flags_.zf)
            return;
        native_replication_lock_detail::read_thread_id(state_, 0x33581fu, 0x335824u);
        gp_[ecx] = load(0x335824u, stack(0x24u));
        const auto owner = load(0x335828u, gp_[ecx] + 4u);
        flags_.minus(gp_[eax], owner, 4);
        at(0x33582bu);
        if (flags_.zf)
            return;
        at(0x33582du);
        gp_[edx] = gp_[esi] + 0x48u;
        store(0x335830u, stack(0x24u), gp_[edx]);
        gp_[ecx] = load(0x335834u, stack(0x24u));
        at(0x335838u);
        gp_[edx] = 1u;
        at(0x33583du);
        gp_[eax] = 0;
        if (try_provisioning_lock(0x335842u))
            return;
        push(0x33584fu, 0xffffffffu);
        at(0x335851u);
        gp_[ecx] = gp_[esi] + 0x3cu;
        push(0x335854u, 0x335859u);
        dispatch(state_, 0x335020u, 0x335854u);
    }

    template<class Dispatch>
    void register_backing(Dispatch &dispatch) {
        native_replication_descriptor_initialization_detail::DescriptorInitialization initialize{state_};
        native_replication_descriptor_reclamation_detail::DescriptorReclamation links{state_};
        if (!initialize.initialize_backing_descriptor()) {
            gp_[ecx] = load(0x3358c4u, stack(0x18u));
            push(0x3358c8u, gp_[ecx]);
            gp_[ecx] = load(0x3358c9u, stack(0x24u));
            push(0x3358cdu, 0x3358d2u);
            links.append_node();
            store(0x3358d2u, stack(0x14u), 0);
            return;
        }
        push(0x335894u, gp_[edi]);
        at(0x335895u);
        gp_[ecx] = gp_[ebp];
        store(0x335897u, stack(0x34u), 0xffffffffu);
        push(0x33589fu, 0x3358a4u);
        native_replication_free_class_list_detail::FreeClassList{state_}.insert();
        push(0x3358a4u, gp_[edi]);
        at(0x3358a5u);
        gp_[ecx] = gp_[ebp];
        push(0x3358a7u, 0x3358acu);
        native_replication_pool_registration_detail::PoolRegistration{state_}.register_class_descriptor(dispatch);
        const auto backing_class = load(0x3358acu, gp_[ebp] + 0xcu);
        flags_.minus(backing_class, 0xffffffffu, 4);
        at(0x3358b0u);
        gp_[eax] = gp_[ebx] + 4u;
        at(0x3358b3u);
        if (!flags_.zf) {
            at(0x3358b5u);
            gp_[eax] = gp_[ebx] + 0x14u;
        }
        gp_[ecx] = load(0x3358b8u, stack(0x20u));
        push(0x3358bcu, gp_[eax]);
        push(0x3358bdu, 0x3358c2u);
        links.append_node();
        at(0x3358c2u);
    }

    template<class Dispatch>
    void leave_provisioning(Dispatch &dispatch) {
        gp_[edi] = load(0x3358dau, gp_[esi] + 0x38u);
        state_.set(eax, load(0x3358ddu, gp_[edi] + 0x20u, 1), 1, 0);
        at(0x3358e0u);
        flags_.logic(gp_[eax], 1);
        if (foreign_thread(0x3358e2u, 0x3358e4u, 0x3358e9u, 0x3358ecu, edi)) {
            at(0x3358eeu);
            gp_[esi] = flags_.plus(gp_[esi], 0x3cu, 4);
            at(0x3358f1u);
            gp_[edx] = gp_[esi] + 0xcu;
            store(0x3358f4u, stack(0x38u), gp_[edx]);
            gp_[ecx] = load(0x3358f8u, stack(0x38u));
            at(0x3358fcu);
            gp_[eax] = 0;
            release_provisioning_lock(dispatch, 0x335901u, esi);
        }
        gp_[ecx] = load(0x335912u, stack(0x28u));
        gp_[eax] = load(0x335916u, stack(0x14u));
        pop(0x33591au, edi);
        pop(0x33591bu, esi);
        pop(0x33591cu, ebp);
        pop(0x33591du, ebx);
        store(0x33591eu, state_.fs_base, gp_[ecx]);
        at(0x335925u);
        gp_[esp] = flags_.plus(gp_[esp], 0x24u, 4);
        at(0x335928u);
        (void)state_.pop();
        gp_[esp] += 8u;
    }

public:
    explicit DescriptorProvisioning(State &state) : state_(state) {}

    // 338240 requests a backing slot from the owning size class.
    template<class Dispatch>
    void allocate_recursive_backing(Dispatch &dispatch) {
        push(0x338240u, gp_[ecx]);
        push(0x338241u, gp_[ebx]);
        push(0x338242u, gp_[esi]);
        at(0x338243u);
        gp_[esi] = gp_[ecx];
        push(0x338245u, gp_[edi]);
        gp_[edi] = load(0x338246u, gp_[esi] + 0x68u);
        state_.set(eax, load(0x338249u, gp_[edi] + 0x20u, 1), 1, 0);
        at(0x33824cu);
        flags_.logic(gp_[eax], 1);
        if (foreign_thread(0x33824eu, 0x338250u, 0x338255u, 0x338258u, edi)) {
            at(0x33825au);
            gp_[edi] = gp_[esi] + 0x74u;
            at(0x33825du);
            gp_[eax] = gp_[edi] + 0xcu;
            store(0x338260u, stack(0xcu), gp_[eax]);
            gp_[ecx] = load(0x338264u, stack(0xcu));
            at(0x338268u);
            gp_[edx] = 1u;
            at(0x33826du);
            gp_[eax] = 0;
            if (physics_step_detail::r(state_.memory, stack(0x10u)) != 0x3357b0u)
                locking_service(0x338272u);
            native_replication_lock_detail::exchange_lock_word<true>(state_, 0x338272u);
            at(0x338276u);
            flags_.logic(gp_[eax], 4);
            at(0x338278u);
            if (!flags_.zf) {
                push(0x33827au, 0xffffffffu);
                at(0x33827cu);
                gp_[ecx] = gp_[edi];
                push(0x33827eu, 0x338283u);
                dispatch(state_, 0x335020u, 0x33827eu);
            }
        }
        push(0x338283u, 0xffffffffu);
        push(0x338285u, 1u);
        at(0x338287u);
        gp_[ecx] = gp_[esi];
        push(0x338289u, 0x33828eu);
        native_replication_class_allocation_detail::ClassAllocation{state_}.allocate_from_list(dispatch);
        gp_[edi] = load(0x33828eu, gp_[esi] + 0x68u);
        at(0x338291u);
        gp_[ebx] = gp_[eax];
        state_.set(eax, load(0x338293u, gp_[edi] + 0x20u, 1), 1, 0);
        at(0x338296u);
        flags_.logic(gp_[eax], 1);
        if (foreign_thread(0x338298u, 0x33829au, 0x33829fu, 0x3382a2u, edi)) {
            at(0x3382a4u);
            gp_[edx] = gp_[esi] + 0x74u;
            at(0x3382a7u);
            gp_[ecx] = gp_[edx] + 0xcu;
            store(0x3382aau, stack(0xcu), gp_[ecx]);
            gp_[ecx] = load(0x3382aeu, stack(0xcu));
            at(0x3382b2u);
            gp_[eax] = 0;
            if (physics_step_detail::r(state_.memory, stack(0x10u)) != 0x3357b0u)
                locking_service(0x3382b7u);
            native_replication_lock_detail::exchange_lock_word<false>(state_, 0x3382b7u);
            gp_[eax] = load(0x3382bau, gp_[edx] + 0x10u);
            at(0x3382bdu);
            flags_.logic(gp_[eax], 4);
            at(0x3382bfu);
            if (greater()) {
                at(0x3382c1u);
                gp_[ecx] = gp_[edx];
                push(0x3382c3u, 0x3382c8u);
                dispatch(state_, 0x3350d0u, 0x3382c3u);
            }
        }
        pop(0x3382c8u, edi);
        pop(0x3382c9u, esi);
        at(0x3382cau);
        gp_[eax] = gp_[ebx];
        pop(0x3382ccu, ebx);
        pop(0x3382cdu, ecx);
        at(0x3382ceu);
        (void)state_.pop();
    }

    // 3355A0 adds a descriptor backed by an arena span or a recursive class slot.
    template<class Dispatch>
    void run(Dispatch &&dispatch) {
        enter_provisioning(dispatch);
        at(0x335610u);
        gp_[edi] = std::uint32_t(std::bit_cast<std::int16_t>(std::uint16_t(gp_[ebx])));
        gp_[ebx] = load(0x335613u, gp_[esi] + 0x28u);
        at(0x335616u);
        gp_[edi] = flags_.shift(gp_[edi], 5u, 4);
        gp_[eax] = load(0x335619u, gp_[ebx] + gp_[edi] + 0x10u);
        at(0x33561du);
        gp_[ebx] = flags_.plus(gp_[ebx], gp_[edi], 4);
        at(0x33561fu);
        flags_.logic(gp_[eax], 4);
        store(0x335621u, stack(0x10u), gp_[ebx]);
        at(0x335625u);
        if (flags_.zf)
            allocate_metadata_page(dispatch);
        if (detach_metadata_slot(dispatch)) {
            allocate_backing_span(dispatch);
            reacquire_provisioning(dispatch);
            register_backing(dispatch);
        }
        leave_provisioning(dispatch);
    }
};

} // namespace halo2::native_replication_descriptor_provisioning_detail
