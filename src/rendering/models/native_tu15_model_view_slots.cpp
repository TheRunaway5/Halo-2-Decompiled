#include "halo2/native_tu15_model_view_slots.hpp"
#include "native_tu15_model_slot_writes.hpp"
#include <array>

namespace halo2 {
namespace {
void store(SourcePhysicsContactMemory& memory, std::uint32_t address,
    std::uint32_t value, unsigned width, std::uint32_t site,
    const SourcePhysicsContactRecordObserver& observe) {
    std::array<std::byte, 4> bytes{};
    for (unsigned i = 0; i < width; ++i) bytes[i] = std::byte(value >> (i * 8));
    SourcePhysicsContactRecordStore event{site, address, {}, {}};
    if (observe) {
        event.before.resize(width);
        memory.read(address, event.before);
        event.written.assign(bytes.begin(), bytes.begin() + width);
    }
    memory.write(address, std::span(bytes).first(width));
    if (observe) observe(event);
}
}
void native_tu15_reset_model_view_slots(SourcePhysicsContactMemory& memory,
    const SourcePhysicsContactRecordObserver& observe) {
    if(!observe && model_slot_writes::Scope::try_reset(memory))return;
    model_slot_writes::reset([&](auto at,auto value,auto width,auto site) {
        store(memory,at,value,width,site,observe);
    });
}
}
