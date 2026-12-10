#pragma once

#include "campaign/native_campaign_cache_path_compare_tu15.hpp"
#include "physics/runtime/native_tu15_live_support_leaves.hpp"

namespace halo2::native_campaign_cache_signature_result_tu15 {

template<class State> class SignatureResult {
public:
    explicit SignatureResult(State &state) : state_(state) {}

    // 21B630 returns acceptance in AL and constructs the original 0x120-byte
    // diagnostic when digest verification or the hardware operation failed.
    void run() {
        push(0x21b630u,gp()[ebx]);
        push(0x21b631u,gp()[ebp]);
        gp()[ebp]=read(gp()[esp]+12u);
        push(0x21b636u,gp()[esi]);
        push(0x21b637u,gp()[edi]);
        clear_diagnostic();

        state_.set(eax,read(signature_failed,1),1,0);
        const bool failed=flags().logic(gp()[eax]&0xffu,1)!=0;
        state_.set(ebx,1u,1,0);
        if (failed) state_.set(ebx,flags().logic(0,1),1,0);
        state_.set(ecx,read(signature_required,1),1,0);
        if (flags().logic(gp()[ecx]&0xffu,1)) {
            if (!flags().logic(gp()[eax]&0xffu,1)) {
                push(0x21b65eu,signature_path);
                state_.set(ebx,flags().logic(0,1),1,0);
                push(0x21b665u,0x21b66au);
                lookup_expected_digest();
                if (!flags().logic(gp()[eax],4)) return failure_diagnostic();
                compare_digest();
            }
        }
        if (!flags().logic(gp()[ebx]&0xffu,1)) return failure_diagnostic();
        finish_result();
    }

    // 21B830 returns the matching row's five digest words. The registered
    // table takes precedence over the thirteen authenticated built-in rows.
    void lookup_expected_digest() {
        state_.set(eax,read(registered_enabled,1),1,0);
        push(0x21b835u,gp()[ebp]);
        gp()[ebp]=read(gp()[esp]+8u);
        push(0x21b83au,gp()[esi]);
        gp()[esi]=flags().logic(0,4);
        flags().logic(gp()[eax]&0xffu,1);
        push(0x21b83fu,gp()[edi]);
        store(0x21b840u,gp()[esp]+0x10u,gp()[esi]);
        if (!flags().zf && registered_rows_present()) {
            gp()[edi]=registered_count+4u;
            do {
                compare_path(gp()[edi],0x21b857u,0x21b85cu);
                if (!flags().logic(gp()[eax],4)) {
                    gp()[esi]=flags().product(gp()[esi],row_size);
                    gp()[esi]=flags().plus(gp()[esi],registered_count+4u+name_size,4);
                    store(0x21b87eu,gp()[esp]+0x10u,gp()[esi]);
                    if (!flags().zf) {
                        gp()[eax]=read(gp()[esp]+0x10u);
                        return finish_lookup(0x21b8d9u);
                    }
                    break;
                }
                gp()[eax]=read(registered_count);
                gp()[esi]=flags().increment(gp()[esi],4,false);
                gp()[edi]=flags().plus(gp()[edi],row_size,4);
                flags().minus(gp()[esi],gp()[eax],4);
            } while (flags().sf!=flags().of);
        }
        scan_builtin_rows();
    }

private:
    using Word=std::uint32_t;
    enum Register : unsigned { eax, ecx, edx, ebx, esp, ebp, esi, edi };
    static constexpr Word signature_path=0x47c610u;
    static constexpr Word signature_digest=0x47c714u;
    static constexpr Word signature_required=0x47c72cu;
    static constexpr Word signature_failed=0x47c72eu;
    static constexpr Word registered_enabled=0x52d494u;
    static constexpr Word registered_count=0x52beb0u;
    static constexpr Word builtin_rows=0x453c28u;
    static constexpr Word name_size=0x104u;
    static constexpr Word row_size=0x118u;
    State &state_;

    auto &gp() { return state_.gp; }
    auto &flags() { return state_.flags; }
    Word read(Word address, unsigned width=4) { return physics_step_detail::r(state_.memory,address,width); }

    void push(Word site, Word value) {
        state_.instruction_literal(site);
        state_.push(site,value);
    }

    void store(Word site, Word address, Word value, unsigned width=4) {
        state_.instruction_literal(site);
        physics_step_detail::w(state_.memory,state_.observe,site,address,width,value);
    }

    Word string_step() const { return state_.other_flags&0x400u ? 0xfffffffcu : 4u; }

    void clear_diagnostic() {
        gp()[eax]=flags().logic(0,4);
        gp()[ecx]=0x48u;
        gp()[edi]=gp()[ebp];
        do {
            store(0x21b641u,gp()[edi],gp()[eax]);
            gp()[edi]+=string_step();
        } while (--gp()[ecx]);
    }

    bool registered_rows_present() {
        flags().minus(read(registered_count),gp()[esi],4);
        return !flags().zf && flags().sf==flags().of;
    }

    void compare_path(Word row, Word site, Word resume) {
        gp()[eax]=row;
        gp()[ecx]=gp()[ebp];
        push(site,resume);
        native_campaign_cache_path_compare_tu15::PathCompare(state_).run();
    }

    void scan_builtin_rows() {
        push(0x21b884u,gp()[ebx]);
        gp()[edi]=flags().logic(0,4);
        gp()[ebx]=builtin_rows;
        gp()[esi]=flags().logic(0,4);
        do {
            compare_path(gp()[ebx],0x21b894u,0x21b899u);
            if (!flags().logic(gp()[eax],4)) {
                gp()[edi]=flags().product(gp()[edi],row_size);
                gp()[edi]=flags().plus(gp()[edi],builtin_rows+name_size,4);
                gp()[ebx]=state_.pop();
                gp()[eax]=gp()[edi];
                return finish_lookup(0x21b8cfu);
            }
            gp()[esi]=flags().plus(gp()[esi],row_size,4);
            gp()[edi]=flags().increment(gp()[edi],4,false);
            gp()[ebx]=flags().plus(gp()[ebx],row_size,4);
            flags().minus(gp()[esi],13u*row_size,4);
        } while (flags().cf);
        gp()[eax]=read(gp()[esp]+0x14u);
        gp()[ebx]=state_.pop();
        finish_lookup(0x21b8bau);
    }

    void finish_lookup(Word ret) {
        gp()[edi]=state_.pop();
        gp()[esi]=state_.pop();
        gp()[ebp]=state_.pop();
        finish(ret);
    }

    void compare_digest() {
        gp()[edi]=gp()[eax];
        gp()[ecx]=5u;
        gp()[esi]=signature_digest;
        gp()[eax]=flags().logic(0,4);
        do {
            const auto observed=read(gp()[esi]);
            const auto expected=read(gp()[edi]);
            flags().minus(observed,expected,4);
            gp()[esi]+=string_step();
            gp()[edi]+=string_step();
            --gp()[ecx];
        } while (gp()[ecx] && flags().zf);
        state_.set(ebx,unsigned(flags().zf),1,0);
    }

    void copy_diagnostic_name() {
        struct Io {
            State &state;
            void at(Word site) { state.instruction_literal(site); }
            Word rd(Word site, Word address, unsigned width) {
                at(site);
                return physics_step_detail::r(state.memory,address,width);
            }
            void st(Word site, Word address, unsigned width, std::uint64_t value) {
                at(site);
                physics_step_detail::w(state.memory,state.observe,site,address,width,value);
            }
        } io{state_};
        native_tu15_leaves::Machine<decltype(state_.flags)> machine{gp(),{},flags()};
        machine.other_flags=state_.other_flags;
        native_tu15_leaves::kernel_32a4e0(io,machine);
        gp()=machine.gp;
        flags()=machine.flags;
    }

    void failure_diagnostic() {
        push(0x21b685u,name_size);
        gp()[esi]=gp()[ebp]+8u;
        push(0x21b68du,signature_path);
        push(0x21b692u,gp()[esi]);
        store(0x21b693u,gp()[ebp],0);
        push(0x21b69au,0x21b69fu);
        copy_diagnostic_name();
        store(0x21b69fu,gp()[esi]+0x103u,0,1);
        state_.set(eax,read(signature_failed,1),1,0);
        gp()[esp]=flags().plus(gp()[esp],12u,4);
        if (flags().logic(gp()[eax]&0xffu,1)) {
            gp()[edi]=state_.pop();
            gp()[esi]=state_.pop();
            store(0x21b6b4u,gp()[ebp]+4u,2);
            return restore_result(0x21b6bfu);
        }
        store(0x21b6c2u,gp()[ebp]+4u,1);
        gp()[ecx]=read(signature_digest);
        gp()[ebp]=flags().plus(gp()[ebp],0x10cu,4);
        store(0x21b6d5u,gp()[ebp],gp()[ecx]);
        gp()[edx]=read(signature_digest+4u);
        store(0x21b6deu,gp()[ebp]+4u,gp()[edx]);
        gp()[eax]=read(signature_digest+8u);
        store(0x21b6e6u,gp()[ebp]+8u,gp()[eax]);
        gp()[ecx]=read(signature_digest+12u);
        store(0x21b6efu,gp()[ebp]+12u,gp()[ecx]);
        gp()[edx]=read(signature_digest+16u);
        store(0x21b6f8u,gp()[ebp]+16u,gp()[edx]);
        finish_result();
    }

    void finish_result() {
        gp()[edi]=state_.pop();
        gp()[esi]=state_.pop();
        restore_result(0x21b701u);
    }

    void restore_result(Word ret) {
        gp()[ebp]=state_.pop();
        state_.set(eax,gp()[ebx]&0xffu,1,0);
        gp()[ebx]=state_.pop();
        finish(ret);
    }

    void finish(Word site) {
        state_.instruction_literal(site);
        state_.pop();
        gp()[esp]+=4u;
    }
};

} // namespace halo2::native_campaign_cache_signature_result_tu15
