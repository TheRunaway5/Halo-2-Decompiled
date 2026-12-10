#pragma once

#include "gameplay/weapons/native_tu15_weapon_reload.hpp"

namespace halo2::native_tu15_weapon_fire_observation {
using native_tu15_weapon_reload::Frame;
inline constexpr std::uint32_t no_datum = 0xffffffffu;

template<class State>
void observation_category(State &state) {
    Frame frame{state};
    auto &g = frame.gp;
    auto &flags = frame.flags;
    frame.at(0x19b8f0u); g[1] = flags.logic(g[1] & 0x3fu, 4);
    frame.at(0x19b8f3u); g[0] = flags.logic(0u, 4);
    frame.at(0x19b8f5u); flags.minus(g[1], 0x28u, 4);
    frame.at(0x19b8f8u);
    if (!flags.cf && !flags.zf) {
        frame.finish(0x19b9f7u, 0);
        return;
    }

    const auto route = frame.read(0x19b8feu, 0x19b9f8u + g[1] * 4u);
    if (route == 0x19b9f7u) {
        frame.finish(route, 0);
        return;
    }
    if (route == 0x19b905u) {
        frame.at(route); g[0] = flags.logic(0u, 4);
        frame.finish(0x19b907u, 0);
        return;
    }
    constexpr std::uint32_t first = 0x19b908u;
    constexpr std::array categories{
        1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 9u, 10u, 11u, 12u, 13u, 14u,
        15u, 16u, 17u, 18u, 19u, 22u, 23u, 24u, 25u, 26u, 40u, 27u, 28u,
        29u, 30u, 31u, 32u, 33u, 34u, 35u, 36u, 37u, 38u, 39u, 20u, 21u,
    };
    const auto difference = route - first;
    if (difference % 6u || difference / 6u >= categories.size())
        throw std::runtime_error("Original solver table branch escaped authenticated CFG");
    frame.at(route); g[0] = categories[difference / 6u];
    frame.finish(route + 5u, 0);
}

template<class State>
void increment_observation_count(State &state) {
    Frame frame{state};
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = frame.gp;
    auto &flags = frame.flags;
    state.set(2, frame.read(0x19b860u, 0x51dfa0u, 1), 1);
    frame.at(0x19b866u); flags.logic(edx, 1);
    frame.at(0x19b868u);
    if (!flags.zf) {
        state.set(2, frame.read(0x19b86au, 0x51dfa1u, 1), 1);
        frame.at(0x19b870u); flags.logic(edx, 1);
        frame.at(0x19b872u);
        if (flags.zf) {
            edx = frame.read(0x19b874u, esp + 4u);
            frame.at(0x19b878u); ecx = flags.product(ecx, 0x1b5u);
            frame.at(0x19b87eu); ecx = flags.plus(ecx, eax, 4);
            frame.at(0x19b880u); eax = flags.shift(eax, 4u, 4);
            frame.push(0x19b883u, esi);
            frame.at(0x19b884u); esi = ecx + edx * 8u;
            edx = frame.read(0x19b887u, 0x47a658u + eax, 2);
            frame.push(0x19b88eu, edi);
            edi = frame.read(0x19b88fu, 0x47a65au + eax, 2);
            frame.at(0x19b896u); eax = flags.logic(0u, 4);
            state.set(0, frame.read(0x19b898u, 0x51ef90u + esi * 2u, 2), 2);
            frame.at(0x19b8a0u); esi = 0x51ef90u + esi * 2u;
            frame.at(0x19b8a7u); ecx = eax;
            frame.at(0x19b8a9u); ecx = flags.logic(ecx & 0x7fffu, 4);
            frame.at(0x19b8afu); ecx = flags.plus(ecx, ebx, 4);
            frame.at(0x19b8b1u); flags.minus(ecx, edx, 4);
            frame.at(0x19b8b3u);
            if (flags.sf != flags.of) {
                frame.at(0x19b8b5u); ecx = edx;
                frame.at(0x19b8b7u); edx = eax;
                frame.at(0x19b8b9u); edx = flags.logic(edx ^ ecx, 4);
                frame.at(0x19b8bbu); edx = flags.logic(edx & 0x7fffu, 4);
                frame.at(0x19b8c1u); edx = flags.logic(edx ^ eax, 4);
                frame.pop(0x19b8c3u, 7);
                frame.store(0x19b8c4u, esi, 2, edx);
                frame.pop(0x19b8c7u, 6);
                frame.finish(0x19b8c8u, 4);
                return;
            }
            frame.at(0x19b8cbu); flags.minus(ecx, edi, 4);
            frame.at(0x19b8cdu);
            if (!flags.zf && flags.sf == flags.of) {
                frame.at(0x19b8cfu); ecx = edi;
            }
            frame.at(0x19b8d1u); edx = eax;
            frame.at(0x19b8d3u); edx = flags.logic(edx ^ ecx, 4);
            frame.at(0x19b8d5u); edx = flags.logic(edx & 0x7fffu, 4);
            frame.at(0x19b8dbu); edx = flags.logic(edx ^ eax, 4);
            frame.pop(0x19b8ddu, 7);
            frame.store(0x19b8deu, esi, 2, edx);
            frame.pop(0x19b8e1u, 6);
        }
    }
    frame.finish(0x19b8e2u, 4);
}

template<class State, class Category, class Count>
struct FireObservation : Frame<State> {
    Category category;
    Count count;

    void record() {
        auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = this->gp;
        auto &flags = this->flags;
        this->push(0x15f6e0u, ecx);
        ecx = this->read(0x15f6e1u, 0x4f63b8u);
        edx = this->read(0x15f6e7u, ecx + 0xc14u);
        ecx = this->read(0x15f6edu, 0x56dfa0u + edx * 4u);
        this->push(0x15f6f4u, ebp);
        ebp = this->read(0x15f6f5u, esp + 0xcu);
        this->push(0x15f6f9u, edi);
        this->at(0x15f6fau); edi = flags.logic(0u, 4);
        this->at(0x15f6fcu); eax = flags.logic(no_datum, 4);
        this->at(0x15f6ffu); flags.minus(ecx, edi, 4);
        this->at(0x15f701u);
        if (!flags.zf) {
            this->at(0x15f707u); flags.minus(ebp, no_datum, 4);
            this->at(0x15f70au);
            if (!flags.zf) publish();
        }
        this->pop(0x15f7c1u, 7);
        this->pop(0x15f7c2u, 5);
        this->pop(0x15f7c3u, 1);
        this->finish(0x15f7c4u, 8);
    }

private:
    void select_slot() {
        auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = this->gp;
        auto &flags = this->flags;
        do {
            edx = this->read(0x15f750u, esp + 0x10u);
            edx = flags.minus(edx, this->read(0x15f754u, ebx + 4u), 4);
            flags.minus(this->read(0x15f757u, ebx, 2), no_datum, 2);
            this->at(0x15f75bu);
            if (flags.zf) break;
            this->at(0x15f75du); flags.minus(edx, ecx, 4);
            this->at(0x15f75fu);
            if (!flags.zf && flags.sf == flags.of) break;
            flags.minus(edx, this->read(0x15f761u, esp + 0x18u), 4);
            this->at(0x15f765u);
            if (!flags.zf && flags.sf == flags.of) {
                this->at(0x15f767u); esi = edi;
                this->store(0x15f769u, esp + 0x18u, 4, edx);
            }
            this->at(0x15f76du); edi = flags.increment(edi, 4, false);
            this->at(0x15f76eu); ebx = flags.plus(ebx, 8u, 4);
            this->at(0x15f771u); flags.minus(edi, 8u, 4);
            this->at(0x15f774u);
            if (flags.sf == flags.of) {
                this->at(0x15f776u);
                return;
            }
        } while (true);
        this->at(0x15f778u); esi = edi;
    }

    void publish() {
        auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = this->gp;
        auto &flags = this->flags;
        edx = this->read(0x15f710u, 0x51df54u);
        ecx = std::int16_t(this->read(0x15f716u, edx + 2u, 2));
        edx = this->read(0x15f71au, edx + 8u);
        this->at(0x15f71du); ecx = flags.product(ecx, 0x3cu);
        this->at(0x15f720u); ebp = flags.logic(ebp & 0xffffu, 4);
        this->at(0x15f726u); eax = ebp;
        this->at(0x15f728u); eax = flags.product(eax, 0x21cu);
        this->push(0x15f72eu, ebx);
        this->push(0x15f72fu, esi);
        esi = this->read(0x15f730u, 0x4f54f4u);
        eax = flags.plus(eax, this->read(0x15f736u, esi + 0x44u), 4);
        this->at(0x15f739u); esi = flags.logic(0u, 4);
        this->store(0x15f73bu, esp + 0x18u, 4, edi);
        this->store(0x15f73fu, esp + 0x10u, 4, edx);
        this->at(0x15f743u); ebx = eax + 0x1d8u;
        this->at(0x15f749u);
        select_slot();
        edi = this->read(0x15f77au, 0x48c7a4u);
        this->state.set(1, this->read(0x15f780u, esp + 0x1cu, 1), 1);
        edx = this->read(0x15f784u, esp + 0x10u);
        this->at(0x15f788u);
        using physics_step_detail::r;
        using physics_step_detail::w;
        auto &s = this->state;
        w(s.memory, s.observe, 0x15f788u, 0x48c7a4u, 2,
          flags.increment(r(s.memory, 0x48c7a4u, 2), 2, false));
        this->store(0x15f78fu, eax + esi * 8u + 0x1d8u, 2, edi);
        this->store(0x15f797u, eax + esi * 8u + 0x1dau, 1, ecx);
        this->store(0x15f79eu, eax + esi * 8u + 0x1dcu, 4, edx);
        this->child(0x15f7a5u, 0x15f7aau, category);
        this->push(0x15f7aau, eax);
        this->at(0x15f7abu); ebx = 1u;
        this->at(0x15f7b0u); eax = 4u;
        this->at(0x15f7b5u); ecx = ebp;
        this->child(0x15f7b7u, 0x15f7bcu, count);
        this->pop(0x15f7bcu, 6);
        this->at(0x15f7bdu); s.set(0, edi, 2);
        this->pop(0x15f7c0u, 3);
    }
};

template<class State, class Category, class Count>
void record(State &state, Category category, Count count) {
    FireObservation<State, Category, Count>{{state}, category, count}.record();
}

} // namespace halo2::native_tu15_weapon_fire_observation
