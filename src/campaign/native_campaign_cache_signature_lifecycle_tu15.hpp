#pragma once

#include "physics/runtime/physics_step_internal.hpp"

namespace halo2::native_campaign_cache_signature_lifecycle_tu15 {

template<class State, class Dispatch>
class SignatureLifecycle {
public:
    SignatureLifecycle(State &state, Dispatch &dispatch) : state_(state), dispatch_(dispatch) {}

    void begin_request() {
        load_stack(0x2e07a4u, 0, 4);
        compare(0x2e07a8u, 0x2e07abu, gp()[0], 1);
        if (flags().cf || flags().zf) {
            push_word(0x2e07ccu, gp()[4] + 8u);
            push(0x2e07d0u, gp()[0]);
            push(0x2e07d1u, 0x2e07d6u);
            begin_keyed();
            mark(0x2e07d6u);
        } else {
            compare(0x2e07adu, 0x2e07b0u, gp()[0], 2);
            if (!flags().zf) compare(0x2e07b2u, 0x2e07b5u, gp()[0], 4);
            if (flags().zf) {
                push(0x2e07c5u, 0x2e07cau);
                begin_sha1();
                mark(0x2e07cau);
            } else {
                compare(0x2e07b7u, 0x2e07bau, gp()[0], 8);
                if (flags().zf) {
                    push(0x2e07bcu, gp()[0]);
                    mark(0x2e07bdu);
                    const auto owner = read(0x48c92cu);
                    state_.push(0x2e07bdu, 0x2e07c3u);
                    dispatch_(state_, owner, 0x2e07bdu);
                    mark(0x2e07c3u);
                } else {
                    push(0x2e07d8u, 0x32u);
                    publish_error(0x2e07dau, 0x2e07dfu);
                }
            }
        }
        ret(0x2e07e2u, 8);
    }

    void begin_sha1() {
        push(0x2e0709u, gp()[6]);
        push(0x2e070au, signature_tag);
        push(0x2e070fu, signature_bytes);
        push(0x2e0711u, 0x2e0716u);
        allocate_tagged();
        mark(0x2e0716u);
        gp()[6] = gp()[0];
        test(0x2e0718u, 0x2e071au, gp()[6]);
        if (flags().zf) {
            push(0x2e071cu, 8);
            publish_error(0x2e071eu, 0x2e0723u);
            pop(0x2e0726u, 6);
            ret(0x2e0727u, 0);
            return;
        }
        mark(0x2e0728u);
        write(0x2e0728u, gp()[6] + 4u, flags().logic(read(gp()[6] + 4u) & 0u, 4));
        mark(0x2e072cu);
        gp()[0] = gp()[6] + 8u;
        push(0x2e072fu, gp()[0]);
        store(0x2e0730u, gp()[6], 2);
        call(0x2e0736u, 0x2e1010u, 0x2e073bu);
        mark(0x2e073bu);
        gp()[0] = gp()[6];
        pop(0x2e073du, 6);
        ret(0x2e073eu, 0);
    }

    void begin_keyed() {
        push(0x2e0627u, gp()[3]);
        push(0x2e0628u, gp()[6]);
        mark(0x2e0629u);
        gp()[6] = read(0x10118u);
        push(0x2e062fu, gp()[7]);
        push(0x2e0630u, signature_tag);
        push(0x2e0635u, signature_bytes);
        push(0x2e0637u, 0x2e063cu);
        allocate_tagged();
        mark(0x2e063cu);
        gp()[7] = gp()[0];
        test(0x2e063eu, 0x2e0640u, gp()[7]);
        if (flags().zf) {
            push(0x2e0642u, 8);
            mark(0x2e0644u);
            keyed_error();
            return;
        }
        load_stack(0x2e0646u, 0, 0x10);
        load_stack(0x2e064au, 3, 0x14);
        store(0x2e064eu, gp()[7], gp()[0]);
        mark(0x2e0650u);
        flags().minus(read(gp()[6] + 8u), gp()[3], 4);
        mark(0x2e0653u);
        if (flags().zf) {
            mark(0x2e0689u);
            gp()[0] = read(0x41b744u);
        } else {
            mark(0x2e0655u);
            gp()[0] = flags().logic(0, 4);
            mark(0x2e0657u);
            gp()[1] = gp()[6] + 0x5cu;
            do {
                mark(0x2e065au);
                gp()[2] = read(gp()[1]);
                test(0x2e065cu, 0x2e065eu, gp()[2]);
                if (flags().zf) {
                    push(0x2e0672u, 5);
                    keyed_error();
                    return;
                }
                compare(0x2e0660u, 0x2e0662u, gp()[3], gp()[2]);
                if (flags().zf) break;
                mark(0x2e0664u);
                gp()[0] = flags().increment(gp()[0], 4, false);
                mark(0x2e0665u);
                gp()[1] = flags().plus(gp()[1], 4, 4);
                compare(0x2e0668u, 0x2e066bu, gp()[0], 0x10);
            } while (flags().cf);
            compare(0x2e066du, 0x2e0670u, gp()[0], 0x40);
            if (!flags().cf) {
                push(0x2e0672u, 5);
                keyed_error();
                return;
            }
            mark(0x2e067eu);
            gp()[0] = flags().shift(gp()[0], 4, 4);
            mark(0x2e0681u);
            gp()[0] = flags().plus(gp()[0], read(0x41b748u), 4);
            mark(0x2e0687u);
        }
        store(0x2e068eu, gp()[7] + 4u, gp()[0]);
        mark(0x2e0691u);
        gp()[0] = gp()[7] + 8u;
        push(0x2e0694u, gp()[0]);
        push(0x2e0695u, 0x10);
        push_word(0x2e0697u, gp()[7] + 4u);
        push(0x2e069au, 0x2e069fu);
        prepare_keyed_sha1();
        mark(0x2e069fu);
        gp()[0] = gp()[7];
        keyed_return();
    }

    void close_keyed() {
        enter_frame(0x2e06a7u, 0x2e06a8u, 0x2e06aau, 0x14u);
        mark(0x2e06adu);
        gp()[0] = read(gp()[5] + 12u);
        push(0x2e06b0u, gp()[3]);
        push(0x2e06b1u, gp()[6]);
        push(0x2e06b2u, gp()[7]);
        mark(0x2e06b3u);
        gp()[7] = read(gp()[5] + 8u);
        mark(0x2e06b6u);
        gp()[6] = read(gp()[7]);
        mark(0x2e06b8u);
        gp()[3] = flags().logic(0, 4);
        mark(0x2e06bau);
        gp()[3] = flags().increment(gp()[3], 4, false);
        mark(0x2e06bbu);
        gp()[6] = flags().logic(gp()[6] & gp()[3], 4);
        test(0x2e06bdu, 0x2e06bfu, gp()[0]);
        if (!flags().zf) {
            test(0x2e06c1u, 0x2e06c3u, gp()[6]);
            if (!flags().zf) {
                mark(0x2e06c5u);
                gp()[0] = gp()[5] - 0x14u;
            }
            push(0x2e06c8u, gp()[0]);
            push(0x2e06c9u, 0x10);
            push_word(0x2e06cbu, gp()[7] + 4u);
            mark(0x2e06ceu);
            gp()[0] = gp()[7] + 8u;
            push(0x2e06d1u, gp()[0]);
            push(0x2e06d2u, 0x2e06d7u);
            finish_keyed_sha1();
            test(0x2e06d7u, 0x2e06d9u, gp()[6]);
            if (!flags().zf) {
                push_word(0x2e06dbu, gp()[5] + 12u);
                mark(0x2e06deu);
                gp()[0] = gp()[5] - 0x14u;
                push(0x2e06e1u, gp()[0]);
                push(0x2e06e2u, gp()[7]);
                push(0x2e06e3u, 0x2e06e8u);
                sign_with_console_key();
                mark(0x2e06e8u);
                gp()[3] = gp()[0];
            }
        }
        push(0x2e06eau, signature_tag);
        push(0x2e06efu, gp()[7]);
        push(0x2e06f0u, 0x2e06f5u);
        free_tagged();
        pop(0x2e06f5u, 7);
        pop(0x2e06f6u, 6);
        mark(0x2e06f7u);
        flags().logic(gp()[3], 4);
        pop(0x2e06f9u, 3);
        mark(0x2e06fau);
        if (flags().zf) {
            push(0x2e0700u, 0x2e0705u);
            get_last_error();
        } else {
            mark(0x2e06fcu);
            gp()[0] = flags().logic(0, 4);
            mark(0x2e06feu);
        }
        leave_frame(0x2e0705u, 0x2e0706u, 8);
    }

    void allocate_tagged() {
        const auto tag = read(gp()[4] + 8u);
        require_signature_tag(tag);
        tag_group(0x12280u, 0x12284u, 0x12287u, 0x1228au, 0x1228fu, 0x12291u, 0x12296u);
        mark(0x122b0u);
        push(0x2da8b0u, gp()[5]);
        mark(0x2da8b1u);
        gp()[5] = gp()[4];
        push(0x2da8b3u, gp()[6]);
        mark(0x2da8b4u);
        gp()[6] = read(gp()[5] + 12u);
        test(0x2da8b7u, 0x2da8b9u, gp()[6]);
        push_word(0x2da938u, gp()[5] + 8u);
        mark(0x2da93bu);
        gp()[6] = flags().right(gp()[6], 24, 4, false);
        mark(0x2da93eu);
        gp()[6] = flags().logic(gp()[6] & 0x40u, 4);
        push(0x2da941u, gp()[6]);
        push(0x2da942u, 0x2da947u);
        allocate_heap();
        mark(0x2da947u);
        gp()[2] = gp()[0];
        mark(0x2da949u);
        gp()[0] = gp()[2];
        pop(0x2da94bu, 6);
        pop(0x2da94cu, 5);
        ret(0x2da94du, 8);
    }

    void free_tagged() {
        const auto tag = read(gp()[4] + 8u);
        require_signature_tag(tag);
        tag_group(0x122c0u, 0x122c4u, 0x122c7u, 0x122cau, 0x122cfu, 0x122d1u, 0x122d6u);
        mark(0x122feu);
        mark(0x2da950u);
        flags().logic((read(gp()[4] + 11u, 1) & 0x80u), 1);
        push_word(0x2da955u, gp()[4] + 4u);
        mark(0x2da959u);
        push(0x2da962u, 0x2da967u);
        free_heap();
        ret(0x2da967u, 8);
    }

private:
    static constexpr std::uint32_t signature_tag = 0x24830000u;
    static constexpr std::uint32_t signature_bytes = 0x7cu;
    State &state_;
    Dispatch &dispatch_;

    auto &gp() { return state_.gp; }
    auto &flags() { return state_.flags; }
    void mark(std::uint32_t pc) { state_.instruction_literal(pc); }
    std::uint32_t read(std::uint32_t address, unsigned width = 4) {
        return physics_step_detail::r(state_.memory, address, width);
    }
    void write(std::uint32_t site, std::uint32_t address, std::uint32_t value) {
        physics_step_detail::w(state_.memory, state_.observe, site, address, 4, value);
    }
    void store(std::uint32_t site, std::uint32_t address, std::uint32_t value) {
        mark(site);
        write(site, address, value);
    }
    void load_stack(std::uint32_t site, unsigned reg, unsigned offset) {
        mark(site);
        gp()[reg] = read(gp()[4] + offset);
    }
    void push(std::uint32_t site, std::uint32_t value) {
        mark(site);
        state_.push(site, value);
    }
    void push_word(std::uint32_t site, std::uint32_t address) {
        mark(site);
        state_.push(site, read(address));
    }
    void pop(std::uint32_t site, unsigned reg) {
        mark(site);
        gp()[reg] = state_.pop();
    }
    void ret(std::uint32_t site, unsigned args) {
        mark(site);
        state_.pop();
        gp()[4] += args;
    }
    void enter_frame(std::uint32_t save, std::uint32_t frame, std::uint32_t reserve, unsigned bytes) {
        push(save, gp()[5]);
        mark(frame);
        gp()[5] = gp()[4];
        mark(reserve);
        gp()[4] = flags().minus(gp()[4], bytes, 4);
    }
    void leave_frame(std::uint32_t leave, std::uint32_t return_site, unsigned args) {
        mark(leave);
        gp()[4] = gp()[5];
        gp()[5] = state_.pop();
        ret(return_site, args);
    }
    void call(std::uint32_t site, std::uint32_t owner, std::uint32_t resume) {
        push(site, resume);
        dispatch_(state_, owner, site);
    }
    void compare(std::uint32_t site, std::uint32_t branch, std::uint32_t left, std::uint32_t right) {
        mark(site);
        flags().minus(left, right, 4);
        mark(branch);
    }
    void test(std::uint32_t site, std::uint32_t branch, std::uint32_t value) {
        mark(site);
        flags().logic(value, 4);
        mark(branch);
    }
    void publish_error(std::uint32_t site, std::uint32_t resume) {
        push(site, resume);
        set_last_error();
        mark(resume);
        gp()[0] = flags().logic(0xffffffffu, 4);
    }
    void set_last_error() {
        mark(0x2dbc56u);
        gp()[0] = read(state_.fs_base + 0x24u, 1);
        mark(0x2dbc5eu);
        flags().minus(gp()[0], 2, 1);
        mark(0x2dbc60u);
        if (flags().cf) {
            mark(0x2dbc62u);
            gp()[0] = read(state_.fs_base + 0x28u);
        }
        mark(0x2dbc68u);
        gp()[1] = read(state_.fs_base + 4u);
        mark(0x2dbc6fu);
        gp()[0] = read(0x48c920u);
        mark(0x2dbc74u);
        gp()[0] = read(gp()[1] + gp()[0] * 4u);
        load_stack(0x2dbc77u, 1, 4);
        store(0x2dbc7bu, gp()[0] + 8u, gp()[1]);
        ret(0x2dbc81u, 4);
    }
    void get_last_error() {
        mark(0x2dbc2eu);
        gp()[0] = read(state_.fs_base + 0x24u, 1);
        mark(0x2dbc36u);
        flags().minus(gp()[0], 2, 1);
        mark(0x2dbc38u);
        if (flags().cf) {
            mark(0x2dbc3au);
            gp()[0] = read(state_.fs_base + 0x28u);
        }
        mark(0x2dbc40u);
        gp()[0] = read(0x48c920u);
        mark(0x2dbc45u);
        gp()[1] = read(state_.fs_base + 4u);
        mark(0x2dbc4cu);
        gp()[0] = read(gp()[1] + gp()[0] * 4u);
        mark(0x2dbc4fu);
        gp()[0] = read(gp()[0] + 8u);
        ret(0x2dbc55u, 0);
    }
    void keyed_error() {
        publish_error(0x2e0674u, 0x2e0679u);
        mark(0x2e067cu);
        keyed_return();
    }
    void keyed_return() {
        pop(0x2e06a1u, 7);
        pop(0x2e06a2u, 6);
        pop(0x2e06a3u, 3);
        ret(0x2e06a4u, 8);
    }
    void prepare_keyed_sha1() {
        push(0x2e04d9u, gp()[5]);
        mark(0x2e04dau);
        gp()[5] = gp()[4];
        mark(0x2e04dcu);
        gp()[4] = flags().minus(gp()[4], 0x40, 4);
        mark(0x2e04dfu);
        flags().minus(read(gp()[5] + 12u), 0x40, 4);
        mark(0x2e04e3u);
        if (!flags().cf && !flags().zf) store(0x2e04e5u, gp()[5] + 12u, 0x40);
        push(0x2e04ecu, gp()[6]);
        mark(0x2e04edu);
        gp()[6] = read(gp()[5] + 8u);
        push(0x2e04f0u, gp()[7]);
        push(0x2e04f1u, 0x10);
        pop(0x2e04f3u, 1);
        mark(0x2e04f4u);
        gp()[0] = flags().logic(0, 4);
        const auto pad = gp()[5] - 0x40u;
        mark(0x2e04f6u);
        gp()[7] = pad;
        const auto direction = (state_.other_flags & 0x400u) ? 0xffffffffu : 1u;
        mark(0x2e04f9u);
        for (; gp()[1]; --gp()[1], gp()[7] += direction * 4u) write(0x2e04f9u, gp()[7], 0);
        mark(0x2e04fbu);
        gp()[1] = read(gp()[5] + 12u);
        mark(0x2e04feu);
        gp()[0] = gp()[1];
        mark(0x2e0500u);
        gp()[1] = flags().right(gp()[1], 2, 4, false);
        mark(0x2e0503u);
        gp()[7] = pad;
        copy_key(0x2e0506u, 4, direction);
        mark(0x2e0508u);
        gp()[1] = gp()[0];
        mark(0x2e050au);
        gp()[1] = flags().logic(gp()[1] & 3u, 4);
        copy_key(0x2e050du, 1, direction);
        pop(0x2e050fu, 7);
        mark(0x2e0510u);
        gp()[0] = flags().logic(0, 4);
        pop(0x2e0512u, 6);
        do {
            const auto address = pad + gp()[0] * 4u;
            mark(0x2e0513u);
            write(0x2e0513u, address, flags().logic(read(address) ^ 0x36363636u, 4));
            mark(0x2e051bu);
            gp()[0] = flags().increment(gp()[0], 4, false);
            compare(0x2e051cu, 0x2e051fu, gp()[0], 0x10);
        } while (flags().cf);
        mark(0x2e0521u);
        state_.push(0x2e0521u, read(gp()[5] + 16u));
        call(0x2e0524u, 0x2e1010u, 0x2e0529u);
        push(0x2e0529u, 0x40);
        mark(0x2e052bu);
        gp()[0] = pad;
        push(0x2e052eu, gp()[0]);
        mark(0x2e052fu);
        state_.push(0x2e052fu, read(gp()[5] + 16u));
        call(0x2e0532u, 0x2e100au, 0x2e0537u);
        mark(0x2e0537u);
        gp()[4] = gp()[5];
        gp()[5] = state_.pop();
        ret(0x2e0538u, 12);
    }
    void copy_key(std::uint32_t site, unsigned width, std::uint32_t direction) {
        mark(site);
        for (; gp()[1]; --gp()[1], gp()[6] += direction * width, gp()[7] += direction * width)
            physics_step_detail::w(state_.memory, state_.observe, site, gp()[7], width, read(gp()[6], width));
    }
    void finish_keyed_sha1() {
        enter_frame(0x2e0540u, 0x2e0541u, 0x2e0543u, 0x54u);
        push(0x2e0546u, 0x40);
        pop(0x2e0548u, 0);
        mark(0x2e0549u);
        flags().minus(read(gp()[5] + 16u), gp()[0], 4);
        mark(0x2e054cu);
        if (!flags().cf && !flags().zf) store(0x2e054eu, gp()[5] + 16u, gp()[0]);
        push(0x2e0551u, gp()[6]);
        mark(0x2e0552u);
        gp()[6] = read(gp()[5] + 12u);
        push(0x2e0555u, gp()[7]);
        push(0x2e0556u, 0x10);
        mark(0x2e0558u);
        gp()[0] = flags().logic(0, 4);
        pop(0x2e055au, 1);
        const auto pad = gp()[5] - 0x54u;
        mark(0x2e055bu);
        gp()[7] = pad;
        const auto direction = (state_.other_flags & 0x400u) ? 0xffffffffu : 1u;
        mark(0x2e055eu);
        for (; gp()[1]; --gp()[1], gp()[7] += direction * 4u) write(0x2e055eu, gp()[7], 0);
        mark(0x2e0560u);
        gp()[1] = read(gp()[5] + 16u);
        mark(0x2e0563u);
        gp()[0] = gp()[1];
        mark(0x2e0565u);
        gp()[1] = flags().right(gp()[1], 2, 4, false);
        mark(0x2e0568u);
        gp()[7] = pad;
        copy_key(0x2e056bu, 4, direction);
        mark(0x2e056du);
        gp()[1] = gp()[0];
        mark(0x2e056fu);
        gp()[1] = flags().logic(gp()[1] & 3u, 4);
        copy_key(0x2e0572u, 1, direction);
        mark(0x2e0574u);
        gp()[0] = flags().logic(0, 4);
        do {
            const auto address = pad + gp()[0] * 4u;
            mark(0x2e0576u);
            write(0x2e0576u, address, flags().logic(read(address) ^ 0x5c5c5c5cu, 4));
            mark(0x2e057eu);
            gp()[0] = flags().increment(gp()[0], 4, false);
            compare(0x2e057fu, 0x2e0582u, gp()[0], 0x10);
        } while (flags().cf);
        mark(0x2e0584u);
        gp()[6] = read(gp()[5] + 8u);
        mark(0x2e0587u);
        gp()[0] = gp()[5] - 0x14u;
        push(0x2e058au, gp()[0]);
        push(0x2e058bu, gp()[6]);
        call(0x2e058cu, 0x2e1004u, 0x2e0591u);
        push(0x2e0591u, gp()[6]);
        call(0x2e0592u, 0x2e1010u, 0x2e0597u);
        push(0x2e0597u, 0x54);
        mark(0x2e0599u);
        gp()[0] = pad;
        push(0x2e059cu, gp()[0]);
        push(0x2e059du, gp()[6]);
        call(0x2e059eu, 0x2e100au, 0x2e05a3u);
        push_word(0x2e05a3u, gp()[5] + 20u);
        push(0x2e05a6u, gp()[6]);
        call(0x2e05a7u, 0x2e1004u, 0x2e05acu);
        pop(0x2e05acu, 7);
        pop(0x2e05adu, 6);
        leave_frame(0x2e05aeu, 0x2e05afu, 16);
    }
    void sign_with_console_key() {
        enter_frame(0x2e05b2u, 0x2e05b3u, 0x2e05b5u, 0x108u);
        push(0x2e05bbu, gp()[6]);
        mark(0x2e05bcu);
        gp()[6] = read(0x41b6c8u);
        mark(0x2e05c2u);
        gp()[0] = (gp()[0] & 0xffffff00u) | flags().logic(0, 1);
        push(0x2e05c4u, gp()[7]);
        mark(0x2e05c5u);
        gp()[1] = flags().logic(0, 4);
        do {
            mark(0x2e05c7u);
            gp()[0] = (gp()[0] & 0xffffff00u) |
                flags().logic((gp()[0] & 0xffu) | read(gp()[6] + gp()[1], 1), 1);
            mark(0x2e05cau);
            gp()[1] = flags().increment(gp()[1], 4, false);
            compare(0x2e05cbu, 0x2e05ceu, gp()[1], 0x10);
        } while (flags().sf != flags().of);
        mark(0x2e05d0u);
        flags().logic(gp()[0] & 0xffu, 1);
        mark(0x2e05d2u);
        if (flags().zf) {
            mark(0x2e05d4u);
            gp()[0] = gp()[5] - 8u;
            push(0x2e05d7u, gp()[0]);
            push(0x2e05d8u, 0x100);
            mark(0x2e05ddu);
            gp()[0] = gp()[5] - 0x108u;
            push(0x2e05e3u, gp()[0]);
            mark(0x2e05e4u);
            gp()[0] = gp()[5] - 4u;
            push(0x2e05e7u, gp()[0]);
            push(0x2e05e8u, 0xffffu);
            call(0x2e05edu, 0x2e0fe2u, 0x2e05f2u);
            mark(0x2e05f2u);
            gp()[6] = gp()[5] - 0xd2u;
        }
        mark(0x2e05f8u);
        gp()[7] = read(gp()[5] + 8u);
        mark(0x2e05fbu);
        gp()[7] = flags().plus(gp()[7], 8, 4);
        push(0x2e05feu, gp()[7]);
        push(0x2e05ffu, 0x10);
        push(0x2e0601u, gp()[6]);
        push(0x2e0602u, 0x2e0607u);
        prepare_keyed_sha1();
        push(0x2e0607u, 0x14);
        push_word(0x2e0609u, gp()[5] + 12u);
        push(0x2e060cu, gp()[7]);
        call(0x2e060du, 0x2e100au, 0x2e0612u);
        push_word(0x2e0612u, gp()[5] + 16u);
        push(0x2e0615u, 0x10);
        push(0x2e0617u, gp()[6]);
        push(0x2e0618u, gp()[7]);
        push(0x2e0619u, 0x2e061eu);
        finish_keyed_sha1();
        mark(0x2e061eu);
        gp()[0] = flags().logic(0, 4);
        pop(0x2e0620u, 7);
        mark(0x2e0621u);
        gp()[0] = flags().increment(gp()[0], 4, false);
        pop(0x2e0622u, 6);
        leave_frame(0x2e0623u, 0x2e0624u, 12);
    }
    static void require_signature_tag(std::uint32_t tag) {
        if (tag != signature_tag) throw std::invalid_argument("TU1.5 signature allocation tag differs");
    }
    void tag_group(std::uint32_t load, std::uint32_t shift, std::uint32_t narrow,
                   std::uint32_t check_device, std::uint32_t device_branch,
                   std::uint32_t check_pool, std::uint32_t pool_branch) {
        load_stack(load, 0, 8);
        mark(shift);
        gp()[0] = flags().right(gp()[0], 16, 4, false);
        mark(narrow);
        gp()[0] &= 0xffu;
        compare(check_device, device_branch, gp()[0], 0x82u);
        compare(check_pool, pool_branch, gp()[0], 0x88u);
    }
    void allocate_heap() {
        load_stack(0x2db41fu, 0, 4);
        push_word(0x2db423u, gp()[4] + 8u);
        mark(0x2db427u);
        gp()[0] = flags().right(gp()[0], 3, 4, false);
        mark(0x2db42au);
        gp()[0] = flags().logic(gp()[0] & 8u, 4);
        push(0x2db42du, gp()[0]);
        push_word(0x2db42eu, 0x56ee28u);
        call(0x2db434u, 0x2de70eu, 0x2db439u);
        ret(0x2db439u, 8);
    }
    void free_heap() {
        push_word(0x2db43cu, gp()[4] + 4u);
        push(0x2db440u, 0);
        push_word(0x2db442u, 0x56ee28u);
        call(0x2db448u, 0x2dee89u, 0x2db44du);
        mark(0x2db44du);
        gp()[0] = (gp()[0] & 0xffffff00u) | flags().minus(0, gp()[0] & 0xffu, 1);
        mark(0x2db44fu);
        gp()[0] = flags().borrow(gp()[0], gp()[0], 4);
        mark(0x2db451u);
        gp()[0] = ~gp()[0];
        mark(0x2db453u);
        gp()[0] = flags().logic(gp()[0] & read(gp()[4] + 4u), 4);
        ret(0x2db457u, 4);
    }
};

} // namespace halo2::native_campaign_cache_signature_lifecycle_tu15
