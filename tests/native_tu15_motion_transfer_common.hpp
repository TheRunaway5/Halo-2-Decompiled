#pragma once
#include "physics/runtime/physics_world_runtime_internal.hpp"
#include "halo2/source_runtime_memory.hpp"
#include "halo2/source_runtime_write_protection.hpp"
#include "halo2/cache.hpp"
#include <chrono>
#include <fstream>
#include <iostream>
#include <nlohmann/json.hpp>

// The standalone World double admits only its own address-stable table.
namespace halo2 {
class PhysicsLiveWorldTu15 {
public:
    static void seal(SourcePhysicsContactRuntimeServices &services) {
        services.immutable_instruction_cursor.services_ = &services;
    }
};
}
namespace motion_transfer_test {
using namespace halo2;
using namespace halo2::physics_world_runtime_detail;
using Word = std::uint32_t;
using Json = nlohmann::json;
using Services = SourcePhysicsWorldRuntimeServices;
using Abi = SourcePhysicsWorldRuntimeAbi;
using Observer = SourcePhysicsContactRecordObserver;
using Store = SourcePhysicsContactRecordStore;
using Serial = SourceRuntimeWriteSerial;
using Access = SourceRuntimeMemory::Access;
using Lease = SourceRuntimeNativeWriteLease;
constexpr Word stack = 0x62000000u;
constexpr std::array literal_sites{0x38846eu, 0x21f590u, 0x33b595u};

inline void require(bool value, const char *message) {
    if (!value) throw std::runtime_error(message);
}
inline std::vector<std::byte> decode(const std::string &hex) {
    std::vector<std::byte> bytes(hex.size() / 2u);
    const auto digit = [](char c) { return c >= 'a' ? c - 'a' + 10 : c - '0'; };
    for (std::size_t i = 0; i < bytes.size(); ++i)
        bytes[i] = std::byte((digit(hex[2*i]) << 4) | digit(hex[2*i + 1]));
    return bytes;
}
inline void floating(Abi &packet, const Json &fp) {
    packet.floating_point = SourcePhysicsFactoryFloatingPoint{fp[0].get<std::uint16_t>(), fp[2].get<Word>()};
    packet.x87_status = fp[1];
}
inline bool same(const Abi &a, const Abi &b) {
    if (a.gp != b.gp || a.xmm != b.xmm || a.eflags != b.eflags || a.fs_base != b.fs_base ||
        a.x87_status != b.x87_status || a.x87_depth != b.x87_depth || bool(a.active_mmx) != bool(b.active_mmx) ||
        (a.active_mmx && (a.active_mmx->known_mask != b.active_mmx->known_mask ||
                          a.active_mmx->physical != b.active_mmx->physical)) ||
        a.floating_point->x87_control_word != b.floating_point->x87_control_word ||
        a.floating_point->mxcsr != b.floating_point->mxcsr) return false;
    for (unsigned i = 0; i < a.x87_depth; ++i)
        if (std::memcmp(&a.x87[i], &b.x87[i], 10)) return false;
    return true;
}

inline void differences(const Abi &a, const Abi &b) {
    std::cerr << "gp " << Json(a.gp) << '/' << Json(b.gp) << " flags " << a.eflags << '/' << b.eflags
              << " XMM " << (a.xmm == b.xmm) << " x87 " << a.x87_status << '/' << b.x87_status
              << " MXCSR " << a.floating_point->mxcsr << '/' << b.floating_point->mxcsr << '\n';
}
} // namespace motion_transfer_test
