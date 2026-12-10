#include "halo2/native_campaign_ai_group_orders_tu15.hpp"

#include <array>
#include <bit>
#include <stdexcept>

namespace halo2 {
namespace {

constexpr std::uint32_t none = 0xffffffffu;

std::uint32_t read(const SourcePhysicsContactMemory &memory, std::uint32_t address,
    unsigned width = 4) {
    std::array<std::byte, 4> bytes{};
    memory.read(address, std::span(bytes).first(width));
    std::uint32_t value{};
    for (unsigned i = 0; i < width; ++i)
        value |= std::to_integer<std::uint32_t>(bytes[i]) << (8u * i);
    return value;
}

std::int16_t signed_word(std::uint32_t value) {
    return std::bit_cast<std::int16_t>(std::uint16_t(value));
}

void write(SourcePhysicsContactMemory &memory, const SourcePhysicsContactRecordObserver &observe,
    std::uint32_t site, std::uint32_t address, std::uint32_t value, unsigned width = 4) {
    std::array<std::byte, 4> bytes{};
    for (unsigned i = 0; i < width; ++i)
        bytes[i] = std::byte(value >> (8u * i));
    const auto output = std::span(bytes).first(width);
    if (!observe) {
        memory.write(address, output);
        return;
    }
    SourcePhysicsContactRecordStore event{site, address, std::vector<std::byte>(width),
        {output.begin(), output.end()}};
    memory.read(address, event.before);
    memory.write(address, output);
    observe(event);
}

std::uint32_t order_row(const SourcePhysicsContactMemory &memory, std::uint32_t scenario,
    std::int16_t order) {
    return read(memory, scenario + 0x244u) + std::uint32_t(std::int32_t(order)) * 0x7cu;
}

bool protects_order(const SourcePhysicsContactMemory &memory, std::int16_t order) {
    if (order == -1) return false;
    const auto row = order_row(memory, read(memory, 0x4ecc20u), order);
    return row && (read(memory, row + 0x24u, 1) & 1u);
}

// 29B450. Obtain the reference lazily: the original script-less order never
// reads the caller's second word or changes the HS context.
template<class Reference, class Evaluate>
void order_script(SourcePhysicsContactMemory &memory, const SourcePhysicsContactRecordObserver &observe,
    std::int16_t order, Reference &&reference, Evaluate &&evaluate) {
    const auto scenario = read(memory, 0x4ecc20u);
    const auto row = order_row(memory, scenario, order);
    if (signed_word(read(memory, row + 0x4cu, 2)) == -1) return;

    write(memory, observe, 0x29b46fu, 0x50ef04u, reference());
    const auto index = signed_word(read(memory, row + 0x4cu, 2));
    const auto scripts = read(memory, scenario + 0x1bcu);
    const auto offset = std::uint32_t(std::int32_t(index)) * 5u;
    evaluate(NativeCampaignAiOrderScriptTu15{read(memory, scripts + offset * 8u + 0x24u),
        scripts, offset});
}

class GroupOrders {
    SourcePhysicsContactMemory &memory_;
    const NativeCampaignAiGroupOrderServicesTu15 &services_;
    const SourcePhysicsContactRecordObserver &observe_;

    std::uint32_t group_row(std::uint32_t group) const {
        const auto pool = read(memory_, 0x52be80u);
        return read(memory_, pool + 0x44u) + (group & 0xffffu) * 0x38u;
    }

    void publish(std::uint32_t group, std::int16_t order, std::uint8_t force) {
        // 20B0F0 reloads the retained group pool and reads the clock pointer
        // between its force and order stores.
        const auto row = group_row(group);
        write(memory_, observe_, 0x20b10au, row + 0x16u, force, 1);
        const auto clock = read(memory_, 0x51df54u);
        write(memory_, observe_, 0x20b112u, row + 0x14u, std::uint16_t(order), 2);
        write(memory_, observe_, 0x20b119u, row + 0x18u, read(memory_, clock + 8u));
        write(memory_, observe_, 0x20b122u, row + 0x1cu, 0xffffu, 2);
        write(memory_, observe_, 0x20b126u, row + 0x1eu, 0xffffu, 2);
        if (order != -1) {
            order_script(memory_, observe_, order, [&] { return 0x40000000u | (group & 0xffffu); },
                [&](const auto &call) {
                    if (!services_.script) throw std::runtime_error("Native AI order script requires 211690");
                    services_.script(call);
                });
        }
    }

    void squad(std::uint32_t datum, std::int16_t order, std::uint8_t force) {
        if (!services_.squad) throw std::runtime_error("Native AI squad order requires 20B150");
        services_.squad(datum, order, force);
    }

public:
    GroupOrders(SourcePhysicsContactMemory &memory, const NativeCampaignAiGroupOrderServicesTu15 &services,
        const SourcePhysicsContactRecordObserver &observe)
        : memory_(memory), services_(services), observe_(observe) {}

    void dispatch(std::uint32_t reference, std::int16_t order) {
        if (order < 0) return;
        const auto scenario = read(memory_, 0x4ecc20u);
        const auto count = std::bit_cast<std::int32_t>(read(memory_, scenario + 0x240u));
        if (order >= count) return;

        const auto index = reference & 0xffffu;
        if (reference & 0xc0000000u) group(index, order, 1);
        else squad(index, order, 1);
    }

    void group(std::uint32_t datum, std::int16_t order, std::uint8_t force) {
        const auto row = group_row(datum);
        if (!force && read(memory_, row + 0x16u, 1) &&
            protects_order(memory_, signed_word(read(memory_, row + 0x14u, 2)))) return;
        publish(datum, order, force);

        // Children precede the group's own squads. Read each next link from
        // the original row only after its owner returns.
        for (auto child = read(memory_, row + 4u); child != none;) {
            const auto child_row = group_row(child);
            if (read(memory_, child_row + 0x23u, 1)) group(child, order, 0);
            child = read(memory_, child_row + 0xcu);
        }
        for (auto member = read(memory_, row + 8u); member != none;) {
            const auto pool = read(memory_, 0x52be7cu);
            const auto member_row = read(memory_, pool + 0x44u) + (member & 0xffffu) * 0x98u;
            if ((read(memory_, member_row + 2u, 1) & 4u) &&
                !protects_order(memory_, signed_word(read(memory_, member_row + 0x2au, 2))))
                squad(member, order, 0);
            member = std::uint32_t(std::int32_t(signed_word(read(memory_, member_row + 0x74u, 2))));
        }
    }
};

}

void native_campaign_ai_set_orders_tu15(SourcePhysicsContactMemory &memory, std::uint32_t reference,
    std::int16_t order, const NativeCampaignAiGroupOrderServicesTu15 &services,
    const SourcePhysicsContactRecordObserver &observe) {
    GroupOrders(memory, services, observe).dispatch(reference, order);
}

void native_campaign_ai_group_order_tu15(SourcePhysicsContactMemory &memory, std::uint32_t group,
    std::int16_t order, std::uint8_t force, const NativeCampaignAiGroupOrderServicesTu15 &services,
    const SourcePhysicsContactRecordObserver &observe) {
    GroupOrders(memory, services, observe).group(group, order, force);
}

void native_campaign_ai_squad_order_script_call_tu15(SourcePhysicsContactMemory &memory,
    SourcePhysicsWorldRuntimeAbi &abi, const SourcePhysicsWorldRuntimeServices::RequiredOwner &required,
    const SourcePhysicsContactRecordObserver &observe) {
    const auto stack = abi.gp[4];
    if (read(memory, stack) != 0x20b28au)
        throw std::invalid_argument("Native AI squad order script lost its 20B285 caller");
    order_script(memory, observe, signed_word(abi.gp[0]), [&] { return read(memory, stack + 4u); },
        [&](const auto &call) {
            if (!required) throw std::runtime_error("Native AI order script requires 211690");
            write(memory, observe, 0x29b486u, stack - 4u, 0u);
            write(memory, observe, 0x29b488u, stack - 8u, call.expression);
            write(memory, observe, 0x29b489u, stack - 12u, 0x29b48eu);
            abi.gp[0] = call.script_index_times_five;
            abi.gp[1] = call.script_rows;
            abi.gp[2] = call.expression;
            abi.gp[4] = stack - 12u;
            required(memory, {0x29b489u, 0x211690u, false}, abi, observe);
            if (abi.gp[4] != stack)
                throw std::runtime_error("Native AI order script lost its 211690 return frame");
        });
    abi.gp[4] = stack + 8u;
}

}
