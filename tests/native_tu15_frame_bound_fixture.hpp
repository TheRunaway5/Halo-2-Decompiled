#pragma once
#include "physics/runtime/native_tu15_frame_bound_sweep_kernel.hpp"
#include "physics/runtime/native_tu15_live_hull_updates.hpp"
#include <fstream>
#include <iostream>
#include <nlohmann/json.hpp>

namespace halo2 {
class PhysicsLiveWorldTu15 {
public:
    static void seal(SourcePhysicsContactRuntimeServices &s) { s.immutable_instruction_cursor.services_ = &s; }
};
}

namespace {
using namespace halo2;
using namespace native_frame_bound_sweep;
using Json = nlohmann::json;
using Abi = SourcePhysicsContactRuntimeAbi;
using Observer = SourcePhysicsContactRecordObserver;
using Store = SourcePhysicsContactRecordStore;
using Serial = SourceRuntimeWriteSerial;
using Access = SourceRuntimeMemory::Access;
constexpr std::array sites{0x38846eu, 0x21f590u, 0x33b595u};
constexpr Word data = 0x61000000u, stack = 0x62000000u;
constexpr FloatingPoint defaults{0x27f, 0x1f80};
void require(bool ok, const std::string &why) {
    if (!ok) throw std::runtime_error(why);
}
std::vector<std::byte> decode(const std::string &text) {
    auto digit = [](char c) { return c >= 'a' ? c - 'a' + 10 : c - '0'; };
    std::vector<std::byte> bytes;
    bytes.reserve(text.size() / 2);
    for (std::size_t i = 0; i < text.size(); i += 2) bytes.push_back(std::byte(16 * digit(text[i]) + digit(text[i+1])));
    return bytes;
}
struct Caller : native_live_hull::Update<State> {
    void step() {
        using namespace native_live_hull;
        [[maybe_unused]] auto &x = s.xmm;
        auto dispatch = [](native_frame_bound_sweep::State &s, Word target, Word site, bool tail) {
            auto abi = s.save();
            try { s.services.required_owner(s.memory, {site, target, tail}, abi, s.observe); }
            catch (...) { s.load(abi); throw; }
            s.load(abi);
        };
#include "caller.inc"
    }
};
struct Result {
    Abi abi{};
    Word pc{}, stop{};
    std::uint64_t serial{}, direct{}, args{}, locals{}, lanes{};
    std::vector<Word> events, children;
    std::vector<Store> stores;
    SourceRuntimeMemory::Checkpoint memory;
    std::string fault;
};
}
