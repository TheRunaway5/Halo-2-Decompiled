#pragma once

#include "physics/runtime/native_tu15_object_tick.hpp"

namespace halo2::native_tu15_scenario_placement_identity {
using namespace native_object_tick_detail::boundary;

// B9A70/B8930 finds a scenario placement by the object's unique ID, kind
// and source. Source zero also requires the object's origin BSP to match.
template<bool LiteralCallbacks, SourcePhysicsContactImage Image, class State>
class Lookup final {
    using PortType = Port<State, true, LiteralCallbacks>;
    PortType frame;
    State &state;
    typename PortType::GeneralRegisters &g = frame.gp;
    typename PortType::Flags &flags = frame.flags;
    static constexpr bool title = Image == SourcePhysicsContactImage::TitleUpdate15;
    static constexpr std::uint32_t descriptors = title ? 0x474b90u : 0x46fad0u;
    static constexpr std::uint32_t scenario = title ? 0x4ecc20u : 0x4e7920u;

    static constexpr std::uint32_t pc(std::uint32_t site) { return title ? site : site - 0x1140u; }
    void at(std::uint32_t site) { frame.at(pc(site)); }
    std::uint32_t read(std::uint32_t site, std::uint32_t address, unsigned bytes = 4u) {
        return frame.read(pc(site), address, bytes);
    }
    void load(std::uint32_t site, Register reg, std::uint32_t address, unsigned bytes = 4u) {
        state.set(reg, read(site, address, bytes), bytes);
    }
    void set(std::uint32_t site, Register reg, std::uint32_t value, unsigned bytes = 4u) {
        at(site);
        state.set(reg, value, bytes);
    }
    void test(std::uint32_t site, std::uint32_t value, unsigned bytes = 4u) {
        at(site);
        flags.logic(value, bytes);
    }
    void push(std::uint32_t site, Register reg) { frame.push(pc(site), g[reg]); }
    void pop(std::uint32_t site, Register reg) { g[reg] = frame.pop(pc(site)); }
    void write(std::uint32_t site, std::uint32_t address, unsigned bytes, std::uint32_t value) {
        frame.store(pc(site), address, bytes, value);
    }

    bool open_identity() {
        at(0xb9a70u);
        g[esp] = flags.minus(g[esp], 0xcu, 4u);
        push(0xb9a73u, ebx);
        push(0xb9a74u, esi);
        load(0xb9a75u, esi, g[esp] + 0x18u);
        load(0xb9a79u, ecx, g[esi] + 7u, 1u);
        write(0xb9a7cu, g[esp] + 0xbu, 1u, low_byte(g[ecx]));
        set(0xb9a80u, ecx, native_object_tick_detail::sx8(low_byte(g[ecx])));
        at(0xb9a83u);
        g[ebx] = flags.logic(0u, 4u);
        at(0xb9a85u);
        flags.minus(g[ecx], 1u, 4u);
        at(0xb9a88u);
        if (!flags.zf) {
            test(0xb9a8au, g[ecx]);
            at(0xb9a8cu);
            if (!flags.zf) return false;
        }
        load(0xb9a92u, eax, g[esi] + 6u, 1u);
        set(0xb9a95u, ecx, native_object_tick_detail::sx8(low_byte(g[eax])));
        load(0xb9a98u, edx, descriptors + g[ecx] * 4u);
        flags.minus(read(0xb9a9fu, g[edx] + 0xau, 2u), 0xffffu, 2u);
        write(0xb9aa4u, g[esp] + 0xau, 1u, low_byte(g[eax]));
        at(0xb9aa8u);
        return !flags.zf;
    }

    bool open_block() {
        set(0xb9aaeu, ecx, g[edx]);
        load(0xb9ab0u, edx, scenario);
        push(0xb9ab6u, ebp);
        g[ebp] = native_object_tick_detail::sx16(read(0xb9ab7u, g[ecx] + 0xeu, 2u));
        g[ecx] = native_object_tick_detail::sx16(read(0xb9abbu, g[ecx] + 0xau, 2u));
        at(0xb9abfu);
        g[ecx] = flags.plus(g[ecx], g[edx], 4u);
        load(0xb9ac1u, edx, g[ecx]);
        push(0xb9ac3u, edi);
        at(0xb9ac4u);
        g[edi] = flags.logic(0u, 4u);
        test(0xb9ac6u, g[edx]);
        write(0xb9ac8u, g[esp] + 0x18u, 4u, g[edx]);
        at(0xb9accu);
        if (flags.zf || flags.sf != flags.of) return false;

        load(0xb9ad2u, ecx, g[ecx] + 4u);
        load(0xb9ad5u, ebx, g[esi]);
        write(0xb9ad7u, g[esp] + 0x14u, 4u, g[ecx]);
        set(0xb9adbu, esi, g[ecx] + 0x2fu);
        at(0xb9adeu);
        return true;
    }

    bool row_matches() {
        // ESI points at source, field 0x2f. The remaining identity fields
        // stay in their packed row and retain the original read order.
        load(0xb9ae4u, ecx, g[esi] - 7u);
        load(0xb9ae7u, edx, g[esi], 1u);
        at(0xb9ae9u);
        flags.minus(g[ecx], g[ebx], 4u);
        set(0xb9aebu, ecx, flags.zf, 1u);
        flags.minus(read(0xb9aeeu, g[esi] - 1u, 1u), low_byte(g[eax]), 1u);
        set(0xb9af1u, eax, flags.zf, 1u);
        at(0xb9af4u);
        set_low_byte(g[ecx], flags.logic(low_byte(g[ecx] & g[eax]), 1u));
        const auto source = read(0xb9af6u, g[esp] + 0x13u, 1u);
        flags.minus(low_byte(g[edx]), source, 1u);
        set(0xb9afau, eax, flags.zf, 1u);
        at(0xb9afdu);
        set_low_byte(g[ecx], flags.logic(low_byte(g[ecx] & g[eax]), 1u));
        at(0xb9affu);
        set_low_byte(g[ecx], flags.logic(g[ecx] & 1u, 1u));
        at(0xb9b02u);
        if (flags.zf) return false;

        test(0xb9b04u, low_byte(g[edx]), 1u);
        at(0xb9b06u);
        if (flags.zf) {
            load(0xb9b08u, edx, g[esi] - 3u, 2u);
            load(0xb9b0cu, eax, g[esp] + 0x20u);
            const auto origin = read(0xb9b10u, g[eax] + 4u, 2u);
            flags.minus(g[edx] & 0xffffu, origin, 2u);
            set(0xb9b14u, edx, flags.zf, 1u);
            at(0xb9b17u);
            set_low_byte(g[ecx], flags.logic(low_byte(g[ecx] & g[edx]), 1u));
        }
        test(0xb9b19u, low_byte(g[ecx]), 1u);
        at(0xb9b1bu);
        return !flags.zf;
    }

    bool advance() {
        load(0xb9b1du, edx, g[esp] + 0x14u);
        load(0xb9b21u, eax, g[esp] + 0x18u);
        at(0xb9b25u);
        g[edi] = flags.increment(g[edi], 4u, false);
        at(0xb9b26u);
        g[edx] = flags.plus(g[edx], g[ebp], 4u);
        at(0xb9b28u);
        g[esi] = flags.plus(g[esi], g[ebp], 4u);
        at(0xb9b2au);
        flags.minus(g[edi], g[eax], 4u);
        write(0xb9b2cu, g[esp] + 0x14u, 4u, g[edx]);
        at(0xb9b30u);
        if (flags.sf == flags.of) return false;
        load(0xb9ae0u, eax, g[esp] + 0x12u, 1u);
        return true;
    }

    void finish(std::uint32_t restore_base, std::uint32_t cleanup, std::uint32_t ret) {
        pop(restore_base, ebx);
        at(cleanup);
        g[esp] = flags.plus(g[esp], 0xcu, 4u);
        frame.ret(pc(ret), 8u);
    }
    void publish_match() {
        load(0xb9b3eu, eax, g[esp] + 0x24u);
        test(0xb9b42u, g[eax]);
        at(0xb9b44u);
        if (!flags.zf) write(0xb9b46u, g[eax], 4u, g[edi]);
        load(0xb9b48u, eax, g[esp] + 0x14u);
        pop(0xb9b4cu, edi);
        pop(0xb9b4du, ebp);
        pop(0xb9b4eu, esi);
        finish(0xb9b4fu, 0xb9b50u, 0xb9b53u);
    }

public:
    explicit Lookup(State &state) : frame{state, nullptr, nullptr, {}}, state(state) {}
    void run() {
        if (!open_identity()) {
            pop(0xb9b62u, esi);
            set(0xb9b63u, eax, g[ebx]);
            finish(0xb9b65u, 0xb9b66u, 0xb9b69u);
            return;
        }
        if (!open_block()) {
            pop(0xb9b56u, edi);
            pop(0xb9b57u, ebp);
            pop(0xb9b58u, esi);
            set(0xb9b59u, eax, g[ebx]);
            finish(0xb9b5bu, 0xb9b5cu, 0xb9b5fu);
            return;
        }
        do {
            if (row_matches()) {
                publish_match();
                return;
            }
        } while (advance());
        pop(0xb9b32u, edi);
        pop(0xb9b33u, ebp);
        pop(0xb9b34u, esi);
        at(0xb9b35u);
        g[eax] = flags.logic(0u, 4u);
        finish(0xb9b37u, 0xb9b38u, 0xb9b3bu);
    }
};

template<bool LiteralCallbacks, SourcePhysicsContactImage Image, class State>
void find(State &state) {
    Lookup<LiteralCallbacks, Image, State>{state}.run();
}
}
