#pragma once

#include "campaign/native_campaign_cache_ascii_lowercase_tu15.hpp"

namespace halo2::native_campaign_cache_path_compare_tu15 {

// 11F2F0 compares the caller's path (ECX) against the row's path (EAX).
// Converting through the retained CRT lowercase owner preserves its locale
// policy and the original signed byte argument at each call.
template<class State> class PathCompare {
public:
    explicit PathCompare(State &state) : state_(state) {}

    void run() {
        push(0x11f2f0u, gp()[ebx]);
        push(0x11f2f1u, gp()[esi]);
        push(0x11f2f2u, gp()[edi]);
        gp()[ebx] = gp()[ecx];
        gp()[edi] = gp()[eax];
        character(eax,gp()[ebx]);
        lower(eax,0x11f2fbu,0x11f2fcu,0x11f301u);
        character(ecx,gp()[edi]);
        gp()[esi] = gp()[eax] & 0xffffu;
        lower(ecx,0x11f308u,0x11f309u,0x11f30eu);
        next_character_pair();
        if (flags().zf) return first_path_ended();
        gp()[ebx] = flags().minus(gp()[ebx],gp()[edi],4);

        for (;;) {
            if (!flags().logic(gp()[eax],4)) return second_path_ended();
            if (flags().minus(gp()[esi],gp()[eax],4)) return different_characters();
            character(edx,gp()[ebx]+gp()[edi]+1u);
            gp()[edi] = flags().increment(gp()[edi],4,false);
            lower(edx,0x11f32fu,0x11f330u,0x11f335u);
            gp()[esi] = gp()[eax] & 0xffffu;
            character(eax,gp()[edi]);
            lower(eax,0x11f33cu,0x11f33du,0x11f342u);
            next_character_pair();
            if (flags().zf) return first_path_ended();
        }
    }

    // 32F02C reads the original character-mask table when locale is active.
    void classify_character() {
        const auto value=read(gp()[esp]+4u,2);
        flags().minus(value,0xffffu,2);
        if (!flags().zf) flags().minus(value,0x100u,2);
        if (value<0x100u) {
            gp()[eax]=value;
            gp()[ecx]=read(0x46e8e4u);
            state_.set(eax,read(gp()[ecx]+value*2u,2),2,0);
        } else gp()[eax]=flags().logic(0,4);
        gp()[ecx]=read(gp()[esp]+8u,2);
        gp()[eax]=flags().logic((gp()[eax]&0xffffu)&gp()[ecx],4);
        state_.instruction_literal(0x32f05bu);
        state_.pop();
    }

private:
    using Word = std::uint32_t;
    enum Register : unsigned { eax, ecx, edx, ebx, esp, ebp, esi, edi };
    State &state_;

    auto &gp() { return state_.gp; }
    auto &flags() { return state_.flags; }
    Word read(Word address, unsigned width=4) { return physics_step_detail::r(state_.memory,address,width); }

    void character(Register reg, Word address) {
        const auto value=std::bit_cast<std::int8_t>(std::uint8_t(read(address,1)));
        state_.set(reg,Word(std::int32_t(value)),2,0);
    }

    void lower(Register reg, Word argument_site, Word call_site, Word resume) {
        push(argument_site,gp()[reg]);
        push(call_site,resume);
        auto dispatch=[this](auto &,Word,Word) { classify_character(); };
        native_campaign_cache_ascii_lowercase_tu15::AsciiLowercase(state_,dispatch).run();
    }

    void next_character_pair() {
        gp()[esp]=flags().plus(gp()[esp],8u,4);
        flags().logic(gp()[esi],4);
        gp()[eax]&=0xffffu;
    }

    void first_path_ended() {
        gp()[edi]=state_.pop();
        gp()[eax]=flags().minus(0,gp()[eax],4);
        gp()[esi]=state_.pop();
        gp()[eax]=flags().borrow(gp()[eax],gp()[eax],4);
        gp()[ebx]=state_.pop();
        finish(0x11f353u);
    }

    void second_path_ended() {
        gp()[eax]=flags().logic(0,4);
        gp()[edi]=state_.pop();
        flags().logic(gp()[esi],4);
        gp()[esi]=state_.pop();
        state_.set(eax,unsigned(!flags().zf),1,0);
        gp()[ebx]=state_.pop();
        finish(0x11f35eu);
    }

    void different_characters() {
        gp()[ecx]=flags().logic(0,4);
        flags().minus(gp()[esi],gp()[eax],4);
        gp()[ecx]=unsigned(!flags().zf && flags().sf==flags().of);
        gp()[edi]=state_.pop();
        gp()[esi]=state_.pop();
        gp()[ebx]=state_.pop();
        gp()[ecx]=gp()[ecx]*2u-1u;
        gp()[eax]=gp()[ecx];
        finish(0x11f36fu);
    }

    void push(Word site, Word value) {
        state_.instruction_literal(site);
        state_.push(site,value);
    }

    void finish(Word site) {
        state_.instruction_literal(site);
        state_.pop();
    }
};

} // namespace halo2::native_campaign_cache_path_compare_tu15
