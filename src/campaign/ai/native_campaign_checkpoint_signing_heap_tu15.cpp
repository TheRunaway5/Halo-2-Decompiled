#include "halo2/native_campaign_checkpoint_signing_heap_tu15.hpp"

#include "halo2/detail/physics_scalar_memory.hpp"

namespace halo2 {
namespace {
using physics_step_detail::r;
using Word = std::uint32_t;

constexpr Word published_heap = 0x56ee28u;
constexpr Word context_bytes = 0x7cu;
constexpr Word header_bytes = 0x10u;
constexpr Word entry_busy = 1u;
constexpr Word entry_virtual = 8u;
constexpr Word heap_signature = 0xeeffeeffu;
constexpr Word segment_signature = 0xffeeffeeu;

void require_context(SourceRuntimeMemory &memory, Word heap, Word address) {
    if (address < header_bytes || address > UINT32_MAX - context_bytes || address % header_bytes)
        throw std::runtime_error("Checkpoint signature requires an aligned process heap context");
    const auto header = address - header_bytes;
    const auto units = r(memory, header, 2u);
    const auto segment_id = r(memory, header + 4u, 1u);
    const auto flags = r(memory, header + 5u, 1u);
    const auto unused = r(memory, header + 6u, 1u);
    if ((flags & (entry_busy | entry_virtual)) != entry_busy || units * header_bytes != context_bytes + unused ||
        segment_id >= (0x160u - 0x60u) / 4u)
        throw std::runtime_error("Checkpoint signature requires its small busy process heap block");
    const auto segment = r(memory, heap + 0x60u + segment_id * 4u, 4u);
    if (!segment || segment > UINT32_MAX - 0x30u || r(memory, segment + 0x10u, 4u) != segment_signature ||
        r(memory, segment + 0x18u, 4u) != heap || header < r(memory, segment + 0x28u, 4u) ||
        std::uint64_t(header) + units * header_bytes > r(memory, segment + 0x2cu, 4u))
        throw std::runtime_error("Checkpoint signature block belongs to another process heap segment");
    memory.validate_mutable_view(address, context_bytes);
}

} // namespace

bool native_campaign_checkpoint_signing_heap_tu15(SourceRuntimeMemory &memory, NativeRuntimeAddress heap,
    SourcePhysicsContactMemory &bank, const SourcePhysicsContactRuntimeCall &call, SourcePhysicsWorldRuntimeAbi &abi,
    const SourcePhysicsWorldRuntimeServices &process_heap, const SourcePhysicsContactRecordObserver &observe) {
    const bool allocate = call.instruction == 0x2db434u;
    if (!allocate && call.instruction != 0x2db448u)
        return false;
    const auto sp = abi.gp[4];
    if (&bank != &memory || heap.is_null() || call.tail || !process_heap.required_owner || sp > UINT32_MAX - 16u ||
        call.target != (allocate ? 0x2de70eu : 0x2dee89u) || r(memory, sp, 4u) != call.instruction + 5u)
        throw std::runtime_error("Checkpoint signature heap requires its exact process call frame");
    const auto heap_source = memory.source_address(heap, 0x160u);
    if (heap_source != r(memory, published_heap, 4u) || r(memory, heap_source + 0x10u, 4u) != heap_signature ||
        r(memory, sp + 4u, 4u) != heap_source || r(memory, sp + 8u, 4u))
        throw std::runtime_error("Checkpoint signature requires the published process heap and default flags");
    const auto argument = r(memory, sp + 12u, 4u);
    if (allocate) {
        if (argument != context_bytes)
            throw std::runtime_error("Checkpoint signature allocation requires the original context size");
    } else {
        require_context(memory, heap_source, argument);
    }

    process_heap.required_owner(bank, call, abi, observe);
    if (abi.gp[4] != sp + 16u)
        throw std::runtime_error("Checkpoint signature process heap returned an unbalanced frame");
    if (allocate && abi.gp[0])
        require_context(memory, heap_source, abi.gp[0]);
    return true;
}

} // namespace halo2
