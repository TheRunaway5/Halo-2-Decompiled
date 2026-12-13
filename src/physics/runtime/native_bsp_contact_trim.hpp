#pragma once

#include "physics/runtime/native_bsp_contact_clone.hpp"

namespace halo2::native_bsp_contact_trim {

// Drop retained marks until the driver has at most 128 marked contacts,
// following each admitted contact's link chain before resuming the pool scan.
template<bool Literal, class State>
void trim(State &state) {
    using namespace native_object_tick_detail::boundary;
    Port<State, true, Literal> port{state, nullptr, nullptr, {}};
    auto &g = state.gp;
    auto &flags = state.flags;
    auto &stack = g[esp];
    auto &record = g[eax];
    auto &bits = g[ecx];
    auto &index = g[edx];
    auto &argument = g[ebx];
    auto &pool = g[ebp];
    auto &row_base = g[esi];
    auto &driver = g[edi];
    const auto at = [&](std::uint32_t pc) { port.at(pc); };
    const auto read = [&](std::uint32_t pc, std::uint32_t address, unsigned width = 4u) {
        return port.read(pc, address, width);
    };
    const auto push = [&](std::uint32_t pc, std::uint32_t value) {
        at(pc);
        native_crt_stack::push(state, pc, value);
    };
    const auto test_byte = [&](std::uint32_t pc, unsigned mask) {
        at(pc);
        flags.logic(bits & mask, 1u);
    };
    const auto finish = [&](bool success) {
        driver = port.pop(success ? 0x17fd73u : 0x17fe25u);
        row_base = port.pop(success ? 0x17fd74u : 0x17fe26u);
        pool = port.pop(success ? 0x17fd75u : 0x17fe27u);
        at(success ? 0x17fd76u : 0x17fe28u);
        state.set(eax, success ? 1u : flags.logic(0u, 1u), 1u);
        argument = port.pop(success ? 0x17fd78u : 0x17fe2au);
        bits = port.pop(success ? 0x17fd79u : 0x17fe2bu);
        port.ret(success ? 0x17fd7au : 0x17fe2cu, 0u);
    };

    push(0x17fcf0u, bits);
    push(0x17fcf1u, argument);
    push(0x17fcf2u, pool);
    pool = read(0x17fcf3u, 0x4f7220u);
    push(0x17fcf9u, row_base);
    push(0x17fcfau, driver);
    driver = read(0x17fcfbu, 0x4f721cu);
    record = read(0x17fd01u, driver + 0x3804u);
    at(0x17fd07u); index = flags.logic(0xffffffffu, 4u);
    at(0x17fd0au); flags.minus(record, 0x80u, 4u);
    port.store(0x17fd0fu, stack + 0x10u, 4u, 0u);
    at(0x17fd17u);
    if (flags.zf || flags.sf != flags.of) {
        finish(true);
        return;
    }
    at(0x17fd19u);

    const auto trim_record = [&] {
        record = read(0x17fd80u, pool + 0x24u);
        argument = read(0x17fd83u, pool + 0x44u);
        at(0x17fd86u); record = flags.product(record, index);
        const auto salt = std::bit_cast<std::int16_t>(std::uint16_t(read(0x17fd89u, record + argument, 2u)));
        bits = std::uint32_t(salt);
        row_base = read(0x17fd8du, record + argument + 0x38u);
        at(0x17fd91u); record = flags.plus(record, argument, 4u);
        at(0x17fd93u); bits = flags.shift(bits, 16u, 4u);
        at(0x17fd96u); bits = flags.logic(bits | index, 4u);
        at(0x17fd98u); flags.minus(row_base, bits, 4u);
        at(0x17fd9au);
        if (!flags.zf) return;

        state.set(ecx, read(0x17fd9cu, record + 2u, 1u), 1u);
        test_byte(0x17fd9fu, 2u);
        at(0x17fda2u);
        if (!flags.zf) return;
        test_byte(0x17fda4u, 1u);
        at(0x17fda7u);
        if (flags.zf) return;

        row_base = read(0x17fda9u, 0x4f3cd8u);
        bits = read(0x17fdafu, row_base + 4u);
        at(0x17fdb2u); bits = flags.product(bits, 0x19660du);
        at(0x17fdb8u); bits = flags.plus(bits, 0x3c6ef35fu, 4u);
        port.store(0x17fdbeu, row_base + 4u, 4u, bits);
        at(0x17fdc1u); bits = flags.right(bits, 16u, 4u, false);
        at(0x17fdc4u); bits = flags.product(bits, 100u);
        at(0x17fdc7u); flags.minus(bits, 0x28ffd7u, 4u);
        at(0x17fdcdu);
        if (flags.sf == flags.of) {
            flags.minus(read(0x17fdcfu, record + 0xau, 2u), 0xffffu, 2u);
            at(0x17fdd4u);
            if (!flags.zf) return;
        }

        const auto address = record + 2u;
        const auto updated = read(0x17fdd6u, address, 1u) & 0xfeu;
        auto after = flags;
        after.logic(updated, 1u);
        if (state.observe) {
            const SourcePhysicsContactRecordObserver committed = [&](const auto &event) {
                flags = after;
                state.observe(event);
            };
            physics_step_detail::w(state.memory, committed, 0x17fdd6u, address, 1u, updated);
        } else {
            physics_step_detail::w(state.memory, state.observe, 0x17fdd6u, address, 1u, updated);
            flags = after;
        }
        native_bsp_contact_clone::update_counter(port, state, 0x17fddau, driver + 0x3804u, true);
        record = read(0x17fde0u, record + 0x3cu);
        at(0x17fde3u); flags.minus(record, 0xffffffffu, 4u);
        at(0x17fde6u);
        if (flags.zf) return;

        at(0x17fdecu);
        do {
            bits = read(0x17fdf0u, 0x4f7220u);
            argument = read(0x17fdf6u, bits + 0x44u);
            at(0x17fdf9u); record = flags.logic(record & 0xffffu, 4u);
            at(0x17fdfeu); record = flags.shift(record, 6u, 4u);
            state.set(ecx, read(0x17fe01u, record + argument + 2u, 1u), 1u);
            at(0x17fe05u); record = flags.plus(record, argument, 4u);
            test_byte(0x17fe07u, 1u);
            at(0x17fe0au);
            if (!flags.zf) {
                at(0x17fe0cu); state.set(ecx, flags.logic(bits & 0xfeu, 1u), 1u);
                port.store(0x17fe0fu, record + 2u, 1u, bits);
                native_bsp_contact_clone::update_counter(port, state, 0x17fe12u, driver + 0x3804u, true);
            }
            record = read(0x17fe18u, record + 0x3cu);
            at(0x17fe1bu); flags.minus(record, 0xffffffffu, 4u);
            at(0x17fe1eu);
        } while (!flags.zf);
        at(0x17fe20u);
    };

    for (;;) {
        at(0x17fd20u); index = flags.increment(index, 4u, false);
        at(0x17fd21u);
        bool found = false;
        if (!flags.sf) {
            row_base = read(0x17fd23u, pool + 0x38u);
            at(0x17fd26u); flags.minus(index, row_base, 4u);
            at(0x17fd28u);
            if (flags.sf != flags.of) {
                record = read(0x17fd2au, pool + 0x48u);
                at(0x17fd2du);
                for (;;) {
                    at(0x17fd30u); bits = index;
                    at(0x17fd32u); bits = flags.logic(bits & 31u, 4u);
                    at(0x17fd35u); argument = 1u;
                    at(0x17fd3au); argument = flags.shift(argument, bits & 0xffu, 4u);
                    at(0x17fd3cu); bits = index;
                    at(0x17fd3eu); bits = flags.right(bits, 5u, 4u, true);
                    flags.logic(read(0x17fd41u, record + 4u * bits) & argument, 4u);
                    at(0x17fd44u);
                    if (!flags.zf) {
                        at(0x17fd7bu); flags.minus(index, 0xffffffffu, 4u);
                        at(0x17fd7eu);
                        found = !flags.zf;
                        break;
                    }
                    at(0x17fd46u); index = flags.increment(index, 4u, false);
                    at(0x17fd47u); flags.minus(index, row_base, 4u);
                    at(0x17fd49u);
                    if (flags.sf == flags.of) break;
                }
            }
        }
        if (!found) {
            record = read(0x17fd4bu, stack + 0x10u);
            pool = read(0x17fd4fu, 0x4f7220u);
            at(0x17fd55u); index = flags.logic(0xffffffffu, 4u);
            at(0x17fd58u); record = flags.increment(record, 4u, false);
            at(0x17fd59u); flags.minus(record, 100u, 2u);
            port.store(0x17fd5du, stack + 0x10u, 4u, record);
            at(0x17fd61u);
            if (flags.sf == flags.of) {
                finish(false);
                return;
            }
        } else {
            trim_record();
        }
        flags.minus(read(0x17fd67u, driver + 0x3804u), 0x80u, 4u);
        at(0x17fd71u);
        if (flags.zf || flags.sf != flags.of) {
            finish(true);
            return;
        }
    }
}

} // namespace halo2::native_bsp_contact_trim
