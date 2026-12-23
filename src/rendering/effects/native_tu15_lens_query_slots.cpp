#include "halo2/native_tu15_lens_query_slots.hpp"
#include "halo2/detail/physics_scalar_memory.hpp"
#include "halo2/source_lens_retirement_tu15.hpp"
#include <array>
#include <bit>
#include <stdexcept>
#include <utility>

namespace halo2 {
namespace {
std::uint32_t word(const SourcePhysicsContactMemory& memory, std::uint32_t address) {
    std::array<std::byte, 4> bytes{};
    memory.read(address, bytes);
    std::uint32_t value{};
    for (unsigned i = 0; i < bytes.size(); ++i)
        value |= std::to_integer<std::uint32_t>(bytes[i]) << (i * 8);
    return value;
}
void store(SourcePhysicsContactMemory& memory, std::uint32_t address,
    std::uint32_t value, std::uint32_t site, const SourcePhysicsContactRecordObserver& observe) {
    std::array<std::byte, 4> bytes{};
    for (unsigned i = 0; i < bytes.size(); ++i) bytes[i] = std::byte(value >> (i * 8));
    SourcePhysicsContactRecordStore event{site, address, {}, {}};
    if (observe) {
        event.before.resize(bytes.size());
        memory.read(address, event.before);
        event.written.assign(bytes.begin(), bytes.end());
    }
    memory.write(address, bytes);
    if (observe) observe(event);
}
}
std::uint32_t native_tu15_retire_lens_query_slot(SourcePhysicsContactMemory& memory,
    std::uint32_t slot, const SourcePhysicsContactRecordObserver& observe) {
    if (slot >= native_tu15_lens_query_slot_count)
        throw std::out_of_range("Native TU1.5 lens query slot exceeds its 511-record owner");
    const auto keep = ~(std::uint32_t{1} << (slot & 31));
    for (unsigned bank = 0; bank < 3; ++bank) {
        const auto address = 0x531fc0u + bank * 0x40u + (slot >> 5) * 4;
        store(memory, address, word(memory, address) & keep, 0x20e60u, observe);
    }
    const auto record = 0x52dfdcu + slot * 32;
    constexpr std::array sites{0x20e6cu, 0x20e6eu, 0x20e71u, 0x20e74u,
        0x20e77u, 0x20e7au, 0x20e7du, 0x20e80u};
    for (unsigned i = 0; i < sites.size(); ++i)
        store(memory, record + i * 4, 0, sites[i], observe);
    // Reread after the zero stores: retained-memory adapters and observers
    // can expose aliases. The source performs OR, not an unconditional preset.
    const auto flags = word(memory, record + 4) | 0xff80u;
    store(memory, record + 4, flags, 0x20e8bu, observe);
    return flags;
}

namespace {
// 2E1C0 compares the low word of the argument with the 12-bit owner
// encoded in the query key. In particular, an index above 4095 must not
// alias a valid owner. 2E1FE reloads the signed limit after every slot.
void retire_object(SourcePhysicsContactMemory& memory,std::uint32_t object) {
    if(object==0xffffffffu)return;
    const auto owner=object&0xffffu;
    for(std::int32_t i=0;i<std::bit_cast<std::int32_t>(physics_step_detail::r(memory,0x531fbcu));++i) {
        const auto slot=std::uint32_t(i);
        const auto key=physics_step_detail::r(memory,0x52dfdcu+slot*0x20u);
        if((key&0x10u) && ((key>>6)&0xfffu)==owner)
            native_tu15_retire_lens_query_slot(memory,slot);
    }
}
}

void detail::retire_object_lens_queries_tu15(SourcePhysicsContactMemory& memory,std::uint32_t object,
                                            const SourcePhysicsContactMemory& owner) {
    retire_object(memory,object);
    SourceLensRetirementTu15::completed(owner,object);
}

SourceLensRetirementTu15::SourceLensRetirementTu15(const SourcePhysicsContactMemory& command,
                                                   SourcePhysicsContactMemory& display,
                                                   std::thread::id recipient) {
    if(&command==&display || recipient==std::thread::id{} || !active_.expired())
        throw std::logic_error("Local lens retirement requires distinct banks and an available executor");
    binding_=std::make_shared<Binding>(command,display,recipient);
    active_=binding_;
}

void SourceLensRetirementTu15::completed(const SourcePhysicsContactMemory& command,std::uint32_t object) {
    if(object==0xffffffffu)return;
    const auto binding=active_.lock();
    if(!binding || &command!=&binding->command)return;
    if(binding->phase.load(std::memory_order_acquire)==Phase::replaying)
        throw std::logic_error("Local command reentered lens retirement");
    binding->objects.push_back(object);
}

SourceLensRetirementTu15::Packet SourceLensRetirementTu15::publish(std::uint64_t generation) {
    const auto binding=active_.lock();
    if(binding!=binding_ || binding->phase.load(std::memory_order_acquire)!=Phase::recording ||
       generation<=binding->generation)
        throw std::logic_error("Local lens retirement crossed its executor or command generation");
    Packet packet;
    packet.origin_=binding;
    packet.generation_=generation;
    packet.objects_.swap(binding->objects);
    binding->generation=generation;
    binding->phase.store(Phase::published,std::memory_order_release);
    return packet;
}
void SourceLensRetirementTu15::replay(Packet&& packet) {
    const auto binding=packet.origin_.lock();
    const auto local=active_.lock();
    if(binding!=binding_ || std::this_thread::get_id()!=binding->recipient ||
       (local && local!=binding) || binding->phase.load(std::memory_order_acquire)!=Phase::published ||
       binding->generation!=packet.generation_)
        throw std::logic_error("Local lens packet has a stale recipient or generation");
    // A display executor has no recorder between packets. Claim its slot
    // only for this replay so a nested activation cannot steal either bank.
    // The two executor checks above and in publish leave one writer for
    // each transition. No command vector or borrowed slot crosses threads.
    struct Restore {
        std::weak_ptr<Binding> previous;
        ~Restore(){active_=std::move(previous);}
    } restore{std::exchange(active_,binding)};
    binding->phase.store(Phase::replaying,std::memory_order_release);
    const auto accepted=std::move(packet);
    // Use the display's live table, including any completed rollback. Never
    // feed a replay back into the command recorder. A fault leaves its exact
    // committed prefix and invalidates this binding for any later generation.
    for(const auto object:accepted.objects_)retire_object(binding->display,object);
    binding->phase.store(Phase::recording,std::memory_order_release);
}
}
