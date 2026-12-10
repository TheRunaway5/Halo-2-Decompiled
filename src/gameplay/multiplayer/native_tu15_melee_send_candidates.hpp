#pragma once

#include <bit>
#include <cstdint>
#include <stdexcept>

#include "halo2/detail/physics_scalar_memory.hpp"

namespace halo2::native_tu15_melee_send {

// TU1.5 A10F0 consumes the publisher's queue and produces 20-byte selection
// records. The clock and last-subscriber destructor remain separate owners.
struct CandidateServices {
    std::uint32_t (*millisecond_clock)(void *);
    void (*discard_last_subscriber)(void *, std::uint32_t world, std::uint32_t queue,
                                    std::uint32_t event);
    void *context;
};

class Candidates {
    SourcePhysicsContactMemory &memory_;
    const SourcePhysicsContactRecordObserver &observe_;
    const CandidateServices &services_;

    static constexpr std::uint32_t melee_event = 0x17;
    static constexpr std::uint32_t no_entity = 0xffffffffu;

    std::uint32_t read(std::uint32_t address, unsigned bytes = 4) const {
        return physics_step_detail::r(memory_, address, bytes);
    }

    void write(std::uint32_t site, std::uint32_t address, std::uint32_t value) {
        physics_step_detail::w(memory_, observe_, site, address, 4, value);
    }

    std::int32_t age(std::uint32_t event) const {
        const bool override = read(0x51d048, 1) != 0;
        const auto published_at = read(event + 8);
        const auto now = override ? read(0x51d04c) : services_.millisecond_clock(services_.context);
        return std::bit_cast<std::int32_t>(now - published_at);
    }

    bool recipient_knows(std::uint32_t recipient_context, std::uint32_t entity) const {
        if (entity == no_entity)
            return true;
        const auto channel = read(recipient_context);
        const auto view = read(read(channel + 4) + 8);
        const auto index = entity & 0x3ff;
        const auto mapped_entity = view + 0x30 + 20 * index;
        if (read(mapped_entity + 0x24) != entity)
            return false;
        const auto delivery_flags = read(read(view + 0x44) + 0x44 + 8 * index, 1);
        if ((delivery_flags & 4) == 0)
            return true;
        return read(mapped_entity + 0x2c, 2) == 3 && (delivery_flags & 2) == 0;
    }

    // Event-world 8F0F0 on the registered melee descriptor. The verified leaf
    // methods 31D520, A5E80, 25BCA0, and A9550 declare two references, no
    // unrecognized-entity hold, unconditional final admission, and 42 bits.
    std::uint32_t score(std::uint32_t world, std::uint32_t event,
                        std::uint32_t recipient_context) const {
        if (read(read(world) + 0x10) != 0x8f0f0)
            throw std::runtime_error("Unqualified outgoing game event scoring method");
        const auto directory = read(world + 0x10);
        if (read(event + 4) != melee_event)
            throw std::runtime_error("Untested outgoing game event descriptor");
        const auto descriptor = read(directory + 0x88 + 4 * melee_event);
        const auto methods = read(descriptor);
        if (read(methods + 0xc) != 0x31d520)
            throw std::runtime_error("Unqualified melee event reference count");
        if (!recipient_knows(recipient_context, read(event + 0x10)) ||
            !recipient_knows(recipient_context, read(event + 0x14))) {
            if (read(read(descriptor) + 0x10) != 0xa5e80)
                throw std::runtime_error("Unqualified melee event entity admission method");
            return 0;
        }
        if (read(read(descriptor) + 0x14) != 0x25bca0 || read(read(descriptor) + 0x18) != 0xa9550)
            throw std::runtime_error("Unqualified melee event size method");
        const auto priority = read(0x4db5f8 + 20 * melee_event);
        if (!(std::bit_cast<float>(priority) > 0.0f))
            throw std::runtime_error("Unqualified dynamic melee event priority");
        return priority;
    }

    void expire(std::uint32_t view, std::uint32_t event) {
        const auto backlog = read(view + 0x20);
        const auto queue = read(view + 0x18);
        write(0xa117a, view + 0x20, backlog - 1);
        const auto subscriber_bit = 1u << (read(view + 0xc) & 31);
        const auto remaining = read(event + 0x20) & ~subscriber_bit;
        write(0xa118e, event + 0x20, remaining);
        if (remaining == 0)
            services_.discard_last_subscriber(services_.context, read(queue + 4), queue, event);
    }

public:
    Candidates(SourcePhysicsContactMemory &memory, const SourcePhysicsContactRecordObserver &observe,
               const CandidateServices &services)
        : memory_(memory), observe_(observe), services_(services) {}

    std::int32_t collect(std::uint32_t view, std::uint32_t recipient_context,
                         std::int32_t capacity, std::uint32_t output) {
        const auto queue = read(view + 0x18);
        auto event = read(queue + 0x4c);
        std::int32_t count = 0;
        while (event != 0) {
            const auto next = read(event + 0x28);
            if (count >= capacity)
                break;
            const auto subscriber_bit = 1u << (read(view + 0xc) & 31);
            if ((read(event + 0x20) & subscriber_bit) != 0 &&
                (read(event + 0x24) & subscriber_bit) == 0) {
                const auto lifetime = read(event + 0xc);
                if (lifetime != no_entity &&
                    age(event) >= std::bit_cast<std::int32_t>(read(event + 0xc))) {
                    expire(view, event);
                } else {
                    const auto priority = score(read(read(view + 0x18) + 4), event, recipient_context);
                    if (priority != 0) {
                        const auto bits = 42u + 8u + (read(event + 0x10) != no_entity ? 14u : 0u) +
                                          (read(event + 0x14) != no_entity ? 14u : 0u);
                        write(0xa1215, output, read(view + 4));
                        write(0xa1217, output + 4, priority);
                        write(0xa121c, output + 0x10, event);
                        write(0xa121f, output + 0xc, no_entity);
                        write(0xa1222, output + 8, bits);
                        output += 0x14;
                        ++count;
                    } else {
                        const auto elapsed = age(event);
                        const auto delay = std::bit_cast<std::int32_t>(read(0x4dbd1c));
                        if (elapsed >= delay && read(event + 0xc) == no_entity)
                            write(0xa1250, event + 0xc, 0);
                    }
                }
            }
            event = next;
        }
        return count;
    }
};

} // namespace halo2::native_tu15_melee_send
