#include "rendering/renderer/native_tu15_body_place_2e58f0.hpp"
#include "physics/runtime/physics_world_runtime_internal.hpp"

#include <algorithm>
#include <array>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iostream>
#include <nlohmann/json.hpp>
#include <vector>

namespace {
using namespace halo2;
using namespace halo2::physics_world_runtime_detail;
using Json = nlohmann::json;

enum class Event : std::uint32_t { read, write, observe, child };
struct Interrupted {};

constexpr std::uint32_t stack_base = 0x62000000u;
constexpr std::uint32_t data_base = 0x61000000u;
constexpr std::uint32_t body = data_base + 0x100u;
constexpr std::uint32_t motion = data_base + 0x200u;
constexpr std::uint32_t vtable = data_base + 0x300u;
constexpr std::uint32_t position = data_base + 0x400u;
constexpr std::uint32_t rotation = data_base + 0x500u;
constexpr std::uint32_t body_link = data_base + 0x600u;
constexpr std::uint32_t first_setter = 0x401050u;
constexpr std::uint32_t second_setter = 0x401054u;
constexpr std::uint32_t return_site = 0x63000000u;
constexpr std::uint64_t no_fault = 0;

struct Bank {
    std::uint32_t address{};
    std::vector<std::byte> bytes;
    bool operator==(const Bank &) const = default;
};

struct Memory : SourcePhysicsContactMemory {
    std::vector<Bank> banks;
    mutable std::vector<std::vector<std::uint32_t>> log;
    mutable std::uint64_t accesses{};
    std::uint64_t fault = no_fault;
    std::uint32_t pc{};
    std::uint32_t physical_stop{};
    std::array<std::uint32_t, 4> provider_lanes{};
    unsigned seed{};
    bool retained_entry_seen{};

    template<class Self>
    static auto &bank(Self &self, std::uint32_t address, std::size_t size) {
        for (auto &entry : self.banks)
            if (address >= entry.address && std::uint64_t(address) + size <= entry.address + entry.bytes.size())
                return entry;
        throw std::runtime_error("Access escaped body-placement fixture at " + std::to_string(address) +
                                 " PC " + std::to_string(self.pc));
    }

    void trace(Event type, std::uint32_t address, std::size_t width) const {
        log.push_back({std::uint32_t(type), pc, address, std::uint32_t(width)});
        if (++accesses == fault)
            throw Interrupted{};
    }
    void read(std::uint32_t address, std::span<std::byte> dst) const override {
        trace(Event::read, address, dst.size());
        const auto &row = bank(*this, address, dst.size());
        std::copy_n(row.bytes.begin() + (address - row.address), dst.size(), dst.begin());
    }
    void write(std::uint32_t address, std::span<const std::byte> src) override {
        trace(Event::write, address, src.size());
        auto &row = bank(*this, address, src.size());
        std::copy_n(src.begin(), src.size(), row.bytes.begin() + (address - row.address));
    }
    std::uint32_t peek(std::uint32_t address) const {
        const auto &row = bank(*this, address, 4);
        std::uint32_t value;
        std::memcpy(&value, &row.bytes[address - row.address], 4);
        return value;
    }
    void poke(std::uint32_t address, std::uint32_t value) {
        auto &row = bank(*this, address, 4);
        std::memcpy(&row.bytes[address - row.address], &value, 4);
    }
    void lanes(std::uint32_t address, std::array<std::uint32_t, 4> values) {
        for (unsigned i = 0; i < values.size(); ++i)
            poke(address + i * 4u, values[i]);
    }
};

struct WorldState : halo2::physics_world_runtime_detail::WorldState {
    using halo2::physics_world_runtime_detail::WorldState::WorldState;

    void instruction_literal(std::uint32_t site) {
        if (site == 0x2e58f1u)
            static_cast<Memory &>(memory).retained_entry_seen = true;
        halo2::physics_world_runtime_detail::WorldState::instruction_literal(site);
    }
};

std::vector<std::uint32_t> packet(const SourcePhysicsWorldRuntimeAbi &abi) {
    std::vector<std::uint32_t> result(abi.gp.begin(), abi.gp.end());
    result.push_back(abi.eflags);
    for (const auto &lane : abi.xmm)
        result.insert(result.end(), lane.begin(), lane.end());
    result.push_back(abi.x87_status);
    result.push_back(abi.floating_point->x87_control_word);
    result.push_back(abi.floating_point->mxcsr);
    result.push_back(abi.x87_depth);
    for (unsigned n = 0; n < abi.x87_depth; ++n) {
        const auto *bytes = reinterpret_cast<const unsigned char *>(&abi.x87[n]);
        result.insert(result.end(), bytes, bytes + 10);
    }
    return result;
}

std::uint32_t native_single_spill(long double value, std::uint16_t &status) {
    std::uint32_t result;
    std::uint16_t actual;
    asm volatile("fldt %2\n\tfstps %0\n\tfnstsw %1"
                 : "=m"(result), "=m"(actual) : "m"(value) : "st");
    status = (status & ~0x200u) | (actual & 0x200u);
    return result;
}

// Differential cases declare child effects to exercise paths after a genuine
// call boundary. The independent physical cases stop at a genuine child, and
// the second group declares only the packet returned by the first provider.
void dispatch(WorldState &state, std::uint32_t target, std::uint32_t site, bool tail) {
    auto &memory = static_cast<Memory &>(state.memory);
    auto event = packet(state.save());
    event.insert(event.begin(), {std::uint32_t(Event::child), target, site});
    memory.log.push_back(std::move(event));
    if (tail)
        throw std::runtime_error("Unexpected body-placement route");
    if (memory.physical_stop == target)
        throw Interrupted{};
    if (memory.physical_stop) {
        if (target != 0x2e5810u || memory.physical_stop != 0x315c90u)
            throw std::runtime_error("Unexpected physical-fixture provider");
        memory.lanes(state.gp[1], memory.provider_lanes);
        state.gp[4] += 12u;
        return;
    }

    auto &gp = state.gp;
    unsigned bytes = 0;
    switch (target) {
    case 0x2e5810u:
        memory.lanes(gp[1], {0x3ea00000u, 0x3e900000u, 0x3e800000u, 0u});
        bytes = 8;
        break;
    case 0x315c90u: {
        const auto status = memory.peek(gp[4] + 4u);
        auto &row = Memory::bank(memory, status, 1);
        row.bytes[status - row.address] = std::byte(memory.seed % 3u == 0u);
        gp[0] = status;
        bytes = 4;
        break;
    }
    case 0x315cb0u:
        break;
    case 0x2e56a0u: {
        constexpr std::array w_values{0u, 0x3f800000u, 0x3e800000u, 0xbfc00000u,
                                      0x7fc00020u, 0x3f7fffffu, 0x80000000u, 0x00000001u};
        memory.lanes(gp[1], {0x3e000000u, 0xbe200000u, 0x3e400000u, w_values[memory.seed % w_values.size()]});
        bytes = 8;
        break;
    }
    case 0x1e1010u:
        break;
    case 0x32ccd8u: {
        constexpr std::array angles{0.75L, 0.0001L, 1.125L, -0.25L};
        state.fp.st(0) = angles[memory.seed % angles.size()];
        break;
    }
    case 0x2e5760u:
        memory.lanes(memory.peek(gp[4] + 4u), {0x3f000000u, 0x3f200000u, 0x3f400000u, 0u});
        bytes = 4;
        break;
    case first_setter:
    case second_setter:
        bytes = 4;
        break;
    default:
        throw std::runtime_error("Unbound body-placement fixture child");
    }
    gp[1] ^= 0x51a01000u;
    gp[2] ^= 0x08020400u;
    state.flags.logic(gp[2], 4);
    state.xmm[4] = _mm_castsi128_ps(_mm_cvtsi32_si128(static_cast<int>(target)));
    gp[4] += 4u + bytes;
}

// The runner extracts the reference and the prepared production owner from
// their authenticated source. Direct local edges use the same fixture child.
#include "body_place_2e58f0_owner.inc"

struct Result {
    std::vector<Bank> banks;
    std::vector<std::vector<std::uint32_t>> events;
    std::vector<std::uint32_t> final;
    unsigned accesses{};
    bool interrupted{};
    bool operator==(const Result &) const = default;
};

Result compare_run(Memory memory, SourcePhysicsWorldRuntimeAbi abi, bool native, bool trace = false) {
    FpScope scope(*abi.floating_point);
    SourcePhysicsWorldRuntimeServices services;
    services.instruction = [&](auto pc) { memory.pc = pc; };
    constexpr std::array instruction_sites{0x38846eu, 0x21f590u, 0x33b595u};
    services.instruction_cursor = {&memory.pc, &trace, nullptr, instruction_sites,
                                   std::this_thread::get_id(), &services.instruction.target_type(), true, true};
    SourcePhysicsContactRecordObserver observer = [&](const auto &record) {
        std::vector<std::uint32_t> event{std::uint32_t(Event::observe), record.instruction, record.address};
        for (auto byte : record.written)
            event.push_back(std::to_integer<std::uint32_t>(byte));
        memory.log.push_back(std::move(event));
    };
    WorldState state{memory, observer, services, SourcePhysicsContactImage::TitleUpdate15};
    state.load(abi);
    bool interrupted = false;
    try {
        if (native)
            run_2e58f0(state);
        else
            reference_2e58f0(state);
    } catch (const Interrupted &) {
        interrupted = true;
    }
    const bool pushed_base = std::ranges::any_of(memory.log, [](const auto &event) {
        return event[0] == std::uint32_t(Event::observe) && event[1] == 0x2e58f0u;
    });
    if (memory.retained_entry_seen != ((!native || trace) && pushed_base))
        throw std::runtime_error("Body placement fixture did not exercise the selected native or retained route");
    return {std::move(memory.banks), std::move(memory.log), packet(state.save()),
            static_cast<unsigned>(memory.accesses), interrupted};
}

Memory seeded_memory(unsigned seed, std::uint64_t fault = no_fault) {
    Memory memory;
    memory.seed = seed;
    memory.fault = fault;
    memory.banks = {{data_base, std::vector<std::byte>(4096)},
                    {stack_base, std::vector<std::byte>(8192)},
                    {0x46a000u, std::vector<std::byte>(4096)},
                    {0x41c000u, std::vector<std::byte>(4096)}};
    memory.poke(body + 0x3cu, motion);
    memory.poke(body + 0x44u, seed % 2u ? body_link : 0u);
    memory.poke(motion, vtable);
    memory.poke(vtable + 0x50u, first_setter);
    memory.poke(vtable + 0x54u, second_setter);
    constexpr std::array number{0u, 0x3f400000u, 0x3dcccccdu, 0xbf400000u, 0x7fc00020u,
                                0xffc06000u, 0x00000001u, 0x3f7fffffu};
    memory.lanes(motion + 0x70u, {0u, number[(seed + 1u) % 8u], 0x3ea00000u, 0x3f800000u});
    memory.lanes(position, {number[seed % 8u], 0x3f800000u, 0x3f800000u, 0u});
    memory.lanes(rotation, {0u, 0u, 0u, 0x3f800000u});
    memory.poke(0x46a0d0u, 0x3f800000u);
    memory.poke(0x46a0e8u, 0u);
    memory.poke(0x41c3b0u, 0x40490fdbu);
    memory.poke(0x46a180u, 0x3a83126fu);
    const auto sp = stack_base + 0x1000u + 4u * (seed % 4u);
    const std::array args{return_site, position, rotation, number[(seed + 1u) % 8u], body};
    for (unsigned i = 0; i < args.size(); ++i)
        memory.poke(sp + 4u * i, args[i]);
    return memory;
}

SourcePhysicsWorldRuntimeAbi seeded_abi(unsigned seed) {
    SourcePhysicsWorldRuntimeAbi abi{};
    for (unsigned i = 0; i < 8; ++i) {
        abi.gp[i] = 0x0301d100u + seed * 8u + i * 0x231700u;
        for (unsigned j = 0; j < 4; ++j)
            abi.xmm[i][j] = 0x3f000000u + seed * 64u + i * 4u + j;
    }
    abi.gp[4] = stack_base + 0x1000u + (seed % 4u) * 4u;
    abi.eflags = 0x202u | (seed * 13u & 0x8d5u);
    abi.x87_status = std::uint16_t((seed % 8u) << 11u);
    abi.x87_depth = seed % 4u;
    for (unsigned i = 0; i < abi.x87_depth; ++i)
        abi.x87[i] = static_cast<long double>(seed + i) / 4;
    abi.floating_point = SourcePhysicsFactoryFloatingPoint{
        std::uint16_t(0x27fu | ((seed % 4u) << 10u)), 0x1f80u | ((seed % 4u) << 13u)};
    return abi;
}

unsigned compare_uncertified_provider_refusals() {
    unsigned refusals = 0;
    for (const bool active_instruction : {false, true}) {
        auto memory = seeded_memory(0);
        auto abi = seeded_abi(0);
        FpScope scope(*abi.floating_point);
        SourcePhysicsWorldRuntimeServices services;
        const auto instruction = [&](std::uint32_t site) { memory.pc = site; };
        if (active_instruction)
            services.instruction = instruction;
        constexpr std::array instruction_sites{0x38846eu, 0x21f590u, 0x33b595u};
        services.instruction_cursor = {&memory.pc, nullptr, nullptr, instruction_sites,
            std::this_thread::get_id(), &services.instruction.target_type(), true, true};
        unsigned provider_calls = 0;
        services.required_owner = [&](auto &, const auto &, auto &, const auto &) {
            ++provider_calls;
            services.instruction = instruction;
            services.instruction_cursor.literal_service_sites = false;
        };
        const SourcePhysicsContactRecordObserver observer;
        WorldState state{memory, observer, services, SourcePhysicsContactImage::TitleUpdate15};
        state.load(abi);
        const auto before = packet(state.save());
        const auto invoke = [](auto &s, auto target, auto site) { s.required(site, target, false); };
        if (native_body_place_2e58f0::run(state, invoke, native_single_spill) ||
            provider_calls || !memory.log.empty() || packet(state.save()) != before)
            throw std::runtime_error("Body placement admitted an uncertified required owner");
        ++refusals;
    }
    return refusals;
}

std::vector<std::byte> decode(const std::string &hex) {
    std::vector<std::byte> bytes;
    for (std::size_t i = 0; i < hex.size(); i += 2)
        bytes.push_back(std::byte(std::stoul(hex.substr(i, 2), nullptr, 16)));
    return bytes;
}

void compare_original_prefix(const Json &row) {
    Memory memory;
    for (const auto &bank : row.at("banks"))
        memory.banks.push_back({bank.at("address"), decode(bank.at("before"))});
    memory.physical_stop = row.at("physical_stop");
    if (row.contains("provider_lanes"))
        memory.provider_lanes = row.at("provider_lanes").get<decltype(memory.provider_lanes)>();
    SourcePhysicsWorldRuntimeAbi abi{};
    abi.gp = row.at("gp").get<decltype(abi.gp)>();
    abi.xmm = row.at("xmm").get<decltype(abi.xmm)>();
    abi.eflags = row.at("eflags");
    auto floating = row.at("before_fp").get<std::array<std::uint32_t, 3>>();
    abi.floating_point = SourcePhysicsFactoryFloatingPoint{std::uint16_t(floating[0]), floating[2]};
    abi.x87_status = std::uint16_t(floating[1]);
    auto result = compare_run(memory, abi, true);
    if (!result.interrupted || result.events.empty() ||
        result.events.back()[0] != std::uint32_t(Event::child) || result.events.back()[1] != memory.physical_stop)
        throw std::runtime_error("Native placement did not reach the original child stop");
    const auto &observed = row.at("original");
    abi.gp = observed.at("boundary_gp").get<decltype(abi.gp)>();
    abi.xmm = observed.at("boundary_xmm").get<decltype(abi.xmm)>();
    abi.eflags = observed.at("boundary_eflags");
    floating = observed.at("after_fp").get<decltype(floating)>();
    abi.floating_point = SourcePhysicsFactoryFloatingPoint{std::uint16_t(floating[0]), floating[2]};
    abi.x87_status = std::uint16_t(floating[1]);
    // x86 AND leaves AF undefined. SUB immediately replaces it in this path,
    // and TF belongs to the physical single-step observer.
    auto expected = packet(abi);
    expected[8] &= ~0x100u;
    result.final[8] &= ~0x100u;
    if (result.final != expected)
        throw std::runtime_error("Original physical child ABI differed at " + row.at("name").get<std::string>());
    std::vector<Bank> original_banks;
    for (const auto &bank : observed.at("banks"))
        original_banks.push_back({bank.at("address"), decode(bank.at("after"))});
    if (result.banks != original_banks)
        throw std::runtime_error("Original physical child bank differed");
}

} // namespace

int main(int argc, char **argv) {
    try {
        const unsigned provider_refusals = compare_uncertified_provider_refusals();
        unsigned comparisons = 0, interruptions = 0, traced = 0, first_child = 0, packed = 0;
        for (unsigned seed = 0; seed < 24; ++seed) {
            const auto abi = seeded_abi(seed);
            const auto reference = compare_run(seeded_memory(seed), abi, false);
            for (unsigned fault = 0; fault <= reference.accesses; ++fault) {
                auto original = fault ? compare_run(seeded_memory(seed, fault), abi, false) : reference;
                auto candidate = compare_run(seeded_memory(seed, fault), abi, true);
                if (candidate != original)
                    throw std::runtime_error("Body-placement differential mismatch at seed " +
                                             std::to_string(seed) + " access " + std::to_string(fault));
                ++comparisons;
                interruptions += candidate.interrupted;
            }
            auto instructed = compare_run(seeded_memory(seed), abi, true, true);
            if (instructed != reference)
                throw std::runtime_error("Body placement trace guard changed the original route");
            ++traced;
        }
        if (argc == 2) {
            std::ifstream input(argv[1]);
            Json fixture;
            input >> fixture;
            for (const auto &row : fixture.at("cases")) {
                compare_original_prefix(row);
                if (row.at("physical_stop") == 0x2e5810u)
                    ++first_child;
                else
                    ++packed;
            }
        }
        std::cout << Json{{"comparisons", comparisons}, {"faults", interruptions},
            {"traced_reference", traced}, {"uncertified_provider_refusals", provider_refusals},
            {"physical_first_child_prefixes", first_child},
            {"physical_packed_prefixes", packed}}.dump() << '\n';
        return 0;
    } catch (const std::exception &error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
