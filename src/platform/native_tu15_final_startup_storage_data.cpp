#include "halo2/source_final_startup_storage_tu15.hpp"
#include "halo2/native_campaign_ai_vehicle_movement_tu15.hpp"
#include <algorithm>
#include <array>
#include <stdexcept>

namespace halo2 {
namespace {
void cold(SourceRuntimeMemory& memory, std::uint32_t address, std::size_t bytes) {
    memory.mount(address, std::vector<std::byte>(bytes), SourceRuntimeMemory::Access::ReadWrite,
        "TU1.5 final startup loader-zeroed constructor destination");
}
template<std::size_t N> void literal(SourceRuntimeMemory& memory, std::uint32_t address,
    const std::array<std::uint8_t, N>& values) {
    const auto bytes = std::as_bytes(std::span(values));
    // Most constructor literals occupy a new range. Prove the complete
    // gap in one topology query instead of throwing for each missing byte.
    // A reservation or even a single shared byte takes the checked path.
    if (memory.find_unowned_range(address, std::uint64_t(address) + N, N, 1)) {
        memory.mount(address, bytes, SourceRuntimeMemory::Access::ReadOnly,
            "TU1.5 final startup immutable constructor metadata");
        return;
    }
    // Some immutable operands/vtables already belong to earlier startup
    // declarations. Check their exact bytes/access; mount only uncovered
    // portions, without replacing an existing region or joining its lifetime.
    auto accessible = [&](std::uint32_t at, std::size_t count) {
        if (count == 1 && memory.find_unowned_range(at, std::uint64_t(at) + 1, 1, 1)) return false;
        try { (void)memory.view(at, count); return true; }
        catch (const std::exception&) { return false; }
    };
    for (std::size_t offset = 0; offset < N;) {
        const bool existing = accessible(address + offset, 1);
        std::size_t count = 1;
        while (offset + count < N && (existing ? accessible(address + offset, count + 1) :
            !accessible(address + offset + count, 1))) ++count;
        const auto part = bytes.subspan(offset, count);
        if (existing) {
            if (!memory.is_read_only(address + offset, count) ||
                !std::ranges::equal(memory.view(address + offset, count), part))
                throw std::invalid_argument("Final startup shared immutable metadata differs");
        } else memory.mount(address + offset, part, SourceRuntimeMemory::Access::ReadOnly,
            "TU1.5 final startup immutable constructor metadata");
        offset += count;
    }
}
template<std::size_t N> void descriptor_cache(SourceRuntimeMemory& memory, std::uint32_t address,
    const std::array<std::uint8_t, N>& values) {
    // Original1B07B7/1B07BD and1AFBB4 update these descriptor-local cache
    // words. Preserve their authored -2/0 inputs, not a completed query result.
    memory.mount(address, std::as_bytes(std::span(values)), SourceRuntimeMemory::Access::ReadWrite,
        "TU1.5 authored AI descriptor cache words");
}
std::uint32_t word(const SourceRuntimeMemory& memory, std::uint32_t address) {
    const auto bytes = memory.view(address, 4);
    std::uint32_t value = 0;
    for (unsigned i = 0; i < 4; ++i) value |= std::to_integer<std::uint32_t>(bytes[i]) << (8 * i);
    return value;
}
struct Binding { std::uint32_t cell, bytes; };
constexpr std::array<Binding, 33> bindings{{
    {0x5020a8,0x374},{0x5020a4,0x38},{0x5020c8,0x8886c},{0x505e78,0x640},
    {0x56aeb0,0x203c},{0x510fa8,0x6d0},{0x510fa4,0x190},
    {0x50eef4,0xc46c},{0x50eef0,0xf0cc},{0x50eeec,0x726c},
    {0x52be7c,0xc760},{0x52be80,0x163c},{0x510fac,0x20},
    {0x50eef8,0x690},{0x50eefc,0xf00},{0x52d87c,0x440c},
    {0x50eee0,0x2174},{0x50eedc,0x5c8},{0x505e74,0xfb8},{0x505e70,0x53c},
    {0x510fb0,0x10},{0x52d88c,0x1e0},{0x5112d4,0x24},
    {0x52be44,4},{0x52be70,0x1f40},{0x52d68c,0x1450},{0x52d690,0x850},
    {0x52be5c,0x1409b},{0x48605c,0x105470},{0x486070,0x24},
    {0x505e7c,0x40},{0x4f3010,0x204},{0x52d688,4}}};
NativeTu15FinalStartupStorageViews::Region region(const SourceRuntimeMemory& memory, Binding binding) {
    const auto source = word(memory, binding.cell);
    if (!source) throw std::invalid_argument("Final startup source storage binding is absent");
    memory.validate_mutable_view(source, binding.bytes);
    const auto native = memory.native_address(source, binding.bytes);
    if (native.value <= 0xffffffffu)
        throw std::invalid_argument("Final startup storage lacks native64 backing");
    return {binding.cell, source, binding.bytes, native};
}
void validate(const SourceRuntimeMemory& memory, std::uint32_t entry) {
    unsigned first = 0, count = 0;
    switch (entry) {
    case 0x1cfa40: count = 23; break;
    case 0x1cb130: first = 23; count = 7; break;
    case 0x219080: first = 30; count = 1; break;
    case 0x137870: first = 31; count = 1; break;
    case 0x22c980: first = 32; count = 1; break;
    case 0x31d400: return;
    default: throw std::invalid_argument("Final startup entry is not an initializer");
    }
    for (unsigned i = first; i < first + count; ++i) (void)region(memory, bindings[i]);
    if (entry == 0x1cb130) {
        const auto aligned = word(memory, 0x48605c), heap = word(memory, 0x486070);
        const auto prior = word(memory, 0x51df44);
        if ((aligned & 0xfffu) || heap != aligned + 0x105410u ||
            word(memory, aligned - 8) != 0x105470u || word(memory, aligned - 4) != 0x1000u ||
            word(memory, heap) != 0x46393cu || word(memory, heap + 0x18) != prior ||
            word(memory, heap + 0x1c) != 0x452e8u)
            throw std::invalid_argument("Final startup aligned heap constructor differs");
        memory.validate_mutable_view(prior, 0x452e8);
    }
}
}
void mount_native_tu15_final_startup_storage_data(SourceRuntimeMemory& memory) {
#include "platform/native_tu15_final_startup_storage_data.inc"
    // Startup's header/child reads do not cover the callback fields used by
    // actual actor activation. Keep the complete typed descriptor interfaces;
    // the original71 CRT constructors still own their separate writable masks.
#include "campaign/ai/native_tu15_ai_behavior_descriptor_data.inc"
    // Child-list construction previously needed only row headers. Complete
    // the selector's authored timer/seconds inputs, preserving unread gaps.
#include "campaign/ai/native_tu15_ai_behavior_child_data.inc"
    //1AFA90 can also publish an authored property's embedded child row.
#include "campaign/ai/native_tu15_ai_behavior_property_child_data.inc"
    // The original list builder clears/writes each row's independent head.
#include "campaign/ai/native_tu15_campaign_ai_child_link_storage.inc"
    // The compiled AI frame consumes these original bounded switch tables.
#include "campaign/ai/native_tu15_ai_behavior_dispatch_data.inc"
    // Original _cinit identities and immutable operands; callbacks publish
    // their eight mutable geometry/aiming scalars before AI startup.
#include "campaign/ai/native_tu15_ai_scalar_defaults_data.inc"
    // Two additional kind2 callbacks are read only after the original kind
    // guard. The following record or alignment keeps its separate ownership.
#include "campaign/ai/native_tu15_ai_behavior_callback_tail_data.inc"
#include "campaign/ai/native_tu15_ai_object_tracking_data.inc"
#include "campaign/ai/native_tu15_ai_tracking_dispatch_data.inc"
#include "campaign/ai/native_tu15_ai_object_decision_data.inc"
#include "campaign/ai/native_tu15_ai_object_callback_data.inc"
#include "campaign/ai/native_tu15_ai_object_callback_body_data.inc"
#include "campaign/ai/native_tu15_ai_callback_numeric_data.inc"
#include "campaign/ai/native_tu15_ai_prop_selector_data.inc"
#include "campaign/ai/native_tu15_campaign_ai_actor_behavior_data.inc"
#include "campaign/native_tu15_campaign_geometry_projection_data.inc"
#include "campaign/ai/native_tu15_campaign_ai_difficulty_data.inc"
#include "campaign/native_tu15_campaign_camera_effect_type_data.inc"
#include "campaign/native_tu15_campaign_damage_literal_data.inc"
#include "campaign/native_tu15_campaign_damage_reaction_data.inc"
#include "campaign/ai/native_tu15_campaign_prop_creation_storage.inc"
#include "campaign/ai/native_tu15_campaign_hs_function_data.inc"
    // 2A2AA0 writes the vehicle movement candidate rows before 2A3EA0
    // reads them. The rows and count are in the source loader's zero tail.
    cold(memory, vehicle_candidates_tu15::rows, vehicle_candidates_tu15::bytes);
    // 2A2E65 compares the rounded heading with the original -1.0 double.
    literal(memory, 0x46a4e0u, std::array<std::uint8_t,8>{0,0,0,0,0,0,0xf0,0xbf});
    // Authenticated TU1.5 switch jump tables for compiled scene/AI owners
    // 1B15F0 (1B17E4/1B17F4), 1FD650 (1FD808), and 279100 (2795E8).
    literal(memory, 0x1b17e4u, std::array<std::uint8_t,16>{
        0x5c,0x16,0x1b,0x00,0x73,0x16,0x1b,0x00,0x87,0x16,0x1b,0x00,0x87,0x16,0x1b,0x00});
    literal(memory, 0x1b17f4u, std::array<std::uint8_t,16>{
        0x86,0x17,0x1b,0x00,0x9e,0x17,0x1b,0x00,0xb2,0x17,0x1b,0x00,0xb2,0x17,0x1b,0x00});
    literal(memory, 0x1fd808u, std::array<std::uint8_t,20>{
        0x57,0xd7,0x1f,0x00,0x70,0xd7,0x1f,0x00,0x76,0xd6,0x1f,0x00,0x8a,0xd6,0x1f,0x00,
        0xa7,0xd6,0x1f,0x00});
    literal(memory, 0x2795e8u, std::array<std::uint8_t,24>{
        0x32,0x91,0x27,0x00,0x18,0x95,0x27,0x00,0xd8,0x95,0x27,0x00,0xd8,0x95,0x27,0x00,
        0xf8,0x93,0x27,0x00,0x32,0x91,0x27,0x00});
    // Authenticated TU1.5 evasion animation candidate table read by 1B15F0
    // (six 12-byte rows from 450058 plus the 0xffffffff sentinel dword at 4500A0).
    literal(memory, 0x450058u, std::array<std::uint8_t,76>{
        0x12,0x00,0x00,0x09,0x00,0x00,0x00,0x00,0x00,0x00,0xc0,0x3f,
        0x2d,0x00,0x00,0x0a,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
        0x13,0x00,0x00,0x0a,0x01,0x00,0x00,0x00,0x00,0x00,0xc0,0x3f,
        0x2e,0x00,0x00,0x0b,0x01,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
        0x10,0x00,0x00,0x0a,0x02,0x00,0x00,0x00,0x00,0x00,0xc0,0x3f,
        0x11,0x00,0x00,0x09,0x03,0x00,0x00,0x00,0x00,0x00,0xc0,0x3f,
        0xff,0xff,0xff,0xff});
}
bool source_final_startup_storage_tu15_is_initializer(std::uint32_t entry) {
    switch (entry) {
    case 0x1cfa40: case 0x1cb130: case 0x31d400: case 0x219080: case 0x137870: case 0x22c980:
        return true;
    default: return false;
    }
}
void source_run_final_startup_storage_with_native_storage(SourceRuntimeMemory& memory, std::uint32_t entry,
    SourcePhysicsWorldRuntimeAbi& abi, SourcePhysicsFactoryFloatingPoint fp,
    const SourcePhysicsWorldRuntimeServices& services, SourcePhysicsPoolHostStorage& raw,
    const SourcePhysicsContactRecordObserver& observer) {
    if (!raw.backs(memory) || !source_final_startup_storage_tu15_is_initializer(entry))
        throw std::invalid_argument("Final startup native storage owner or initializer differs");
    auto joined = services;
    joined.required_owner = [&](auto& bank, const auto& call, auto& state, const auto& observe) {
        if (raw.try_call(bank, call, state)) return;
        if (!services.required_owner) throw std::runtime_error("Final startup has an unowned dependency");
        services.required_owner(bank, call, state, observe);
    };
    source_run_final_startup_storage_tu15(memory, entry, abi, fp, joined, observer);
    validate(memory, entry);
}
NativeTu15FinalStartupStorageViews native_tu15_final_startup_storage_views(const SourceRuntimeMemory& memory) {
    for (const auto entry : {0x1cfa40u,0x1cb130u,0x219080u,0x137870u,0x22c980u}) validate(memory, entry);
    NativeTu15FinalStartupStorageViews result;
    for (const auto binding : bindings) result.regions.push_back(region(memory, binding));
    for (const auto [address, bytes] : std::array<std::pair<unsigned, unsigned>, 3>{{
        {0x4fd538,0x20fc},{0x4ff798,131*20*4},{0x510fb8,0x31c}}}) {
        const auto native = memory.native_address(address, bytes);
        if (native.value <= 0xffffffffu) throw std::invalid_argument("Final startup static metadata lacks native64 backing");
        result.regions.push_back({address,address,bytes,native});
    }
    return result;
}
}
