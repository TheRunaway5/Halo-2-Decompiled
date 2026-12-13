#include "native_tu15_frame_misc_harness.hpp"
#include "halo2/death_startup_runtime.hpp"
#include "halo2/physics_game_arena_runtime.hpp"
#include "physics/runtime/native_tu15_arena_crc32_table.hpp"
#include "physics/runtime/native_tu15_arena_crc32_update.hpp"

#include <algorithm>
#include <fstream>
#include <iostream>
#include <nlohmann/json.hpp>

#if defined(HALO2_TEST_LINKED_TU15_CRC32_INITIALIZER)
#include "native_tu15_crc32_public_owners.inc"
#endif

#if defined(HALO2_TEST_LINKED_ARENA_CRC32_TABLE)
namespace halo2 {
// The startup scheduler links this generated fixed-image provider internally.
void source_run_death_startup_bodies_1_1(
    SourcePhysicsContactMemory&, std::uint32_t, SourceUnitAnimationRuntimeAbi&,
    SourcePhysicsFactoryFloatingPoint, const SourceUnitAnimationRuntimeServices&,
    const SourcePhysicsContactRecordObserver&);
}
#endif

namespace {
using namespace frame_misc_harness;
using Json = nlohmann::json;

struct Interrupted {};
struct Fault {};

std::vector<std::byte> decode(std::string_view text) {
    std::vector<std::byte> bytes;
    for (std::size_t i = 0; i < text.size(); i += 2)
        bytes.push_back(std::byte(std::stoul(std::string(text.substr(i, 2)), nullptr, 16)));
    return bytes;
}

std::string encode(std::span<const std::byte> bytes) {
    constexpr std::string_view digits = "0123456789abcdef";
    std::string text;
    for (const auto byte : bytes) {
        const auto value = std::to_integer<unsigned>(byte);
        text.push_back(digits[value >> 4]);
        text.push_back(digits[value & 15]);
    }
    return text;
}

struct FixtureMemory : Memory {
    std::uint32_t fault_address{};
    unsigned fault_width{};
    bool admit_extents{};
    mutable unsigned admitted_writes{};

    bool touches_fault(std::uint32_t address, std::size_t width) const {
        return fault_width && fault_address - address < width;
    }
    void read(std::uint32_t address, std::span<std::byte> bytes) const override {
        if (touches_fault(address, bytes.size())) throw Fault{};
        Memory::read(address, bytes);
    }
    void write(std::uint32_t address, std::span<const std::byte> bytes) override {
        if (touches_fault(address, bytes.size())) throw Fault{};
        Memory::write(address, bytes);
    }
    std::optional<std::span<const std::byte>> try_read_view(std::uint32_t address,
                                                          std::size_t size) const noexcept override {
        const auto found = pages.find(address >> 12u);
        const auto offset = address & 4095u;
        if (!admit_extents || fault_width || found == pages.end() || size > 4096u - offset) return std::nullopt;
        return std::span(*found->second).subspan(offset, size);
    }
    std::optional<std::span<const std::byte>> try_write_extent(std::uint32_t address,
                                                             std::size_t size) const noexcept override {
        auto admitted = try_read_view(address, size);
        if (admitted) ++admitted_writes;
        return admitted;
    }
};

template<bool Literal>
Json run(const Json& row, SourcePhysicsContactImage image, unsigned delta) {
    FixtureMemory memory;
    memory.admit_extents = row.value("try_fast_extent", false);
    for (const auto& bank : row.at("initial_banks")) {
        auto address = bank.at("address").get<std::uint32_t>();
        for (const auto byte : decode(bank.at("hex").get<std::string>()))
            memory.put(address++, std::to_integer<unsigned>(byte), 1);
    }

    const auto& initial = row.at("entry_abi");
    SourcePhysicsWorldRuntimeAbi abi{};
    abi.gp = initial.at("gp");
    abi.eflags = initial.at("eflags");
    abi.fs_base = initial.at("fs_base");
    abi.floating_point = SourcePhysicsFactoryFloatingPoint{
        initial.at("x87_control_word").get<std::uint16_t>(), initial.at("mxcsr").get<std::uint32_t>()};
    abi.x87_status = initial.at("x87_status");
    abi.x87_depth = initial.at("x87_values").size();
    for (unsigned lane = 0; lane < abi.x87_depth; ++lane) {
        const auto bytes = decode(initial.at("x87_values")[lane].get<std::string>());
        std::memcpy(&abi.x87[lane], bytes.data(), bytes.size());
    }
    for (unsigned lane = 0; lane < abi.xmm.size(); ++lane) {
        auto bytes = decode(initial.at("xmm")[lane].get<std::string>());
        std::reverse(bytes.begin(), bytes.end());
        std::memcpy(abi.xmm[lane].data(), bytes.data(), bytes.size());
    }

    const auto stop = row.at("exit_entry").get<std::uint32_t>();
    const auto return_address = row.at("return_address").get<std::uint32_t>();
    const auto fault = row.value("fault", Json{});
    const auto mutation = row.value("mutation", Json{});
    const auto before_repeat = row.value("before_repeat", 0u);
    if (!fault.is_null()) {
        memory.fault_address = fault.at("address");
        memory.fault_width = fault.at("width");
    }

    Json instructions = Json::array(), writes = Json::array(), access_fault;
    unsigned stop_hits = 0, mutation_hits = 0;
    std::uint32_t cursor{};
    WorldState* live = nullptr;
    SourcePhysicsWorldRuntimeServices services;
    services.instruction = [&](std::uint32_t site) {
        cursor = site;
        const auto physical = site + delta;
        if (fault.is_null() && physical == stop && stop_hits++ == before_repeat) throw Interrupted{};
        instructions.push_back(physical);
        if (!mutation.is_null() && physical == mutation.at("site") &&
            mutation_hits++ == mutation.value("skip", 0u)) {
            for (const auto& change : mutation.at("gp"))
                live->gp[change.at(0).get<unsigned>()] = change.at(1).get<std::uint32_t>();
        }
    };
#if defined(HALO2_TEST_LINKED_TU15_CRC32_INITIALIZER)
    if (row.value("cursor_only", false)) {
        static constexpr std::uint32_t sites[]{0x38846eu, 0x21f590u, 0x33b595u};
        services.instruction_cursor.position = &cursor;
        services.instruction_cursor.callback_type = &services.instruction.target_type();
        services.instruction_cursor.executor = std::this_thread::get_id();
        services.instruction_cursor.service_sites = sites;
        services.instruction_cursor.literal_service_sites = true;
        services.instruction_cursor.observation_only_stores = true;
    } else if (row.value("no_callback", false)) {
        services.instruction = nullptr;
    }
#endif
    SourcePhysicsContactRecordObserver observer;
    if (!memory.admit_extents) {
        observer = [&](const auto& store) {
            writes.push_back({{"instruction", store.instruction + delta}, {"address", store.address},
                              {"before", encode(store.before)}, {"written", encode(store.written)}});
            if (writes.size() == row.value("observer_stop_after", 0u)) throw Interrupted{};
        };
    }
    WorldState state{memory, observer, services, image};
    live = &state;
    state.load(abi);
    bool interrupted = false;
    auto exit = abi;
#if defined(HALO2_TEST_LINKED_ARENA_CRC32_TABLE)
    halo2::SourceUnitAnimationRuntimeAbi fixed{};
    const auto use_fixed = row.value("fixed_startup", false);
    const auto entry = row.at("entry").get<std::uint32_t>() - delta;
#endif
    try {
#if defined(HALO2_TEST_LINKED_TU15_CRC32_INITIALIZER)
        crc32_public_owners.at(row.at("provider").get<unsigned>())(
            memory, row.at("entry").get<std::uint32_t>(), exit, *abi.floating_point, services, observer);
#elif defined(HALO2_TEST_LINKED_ARENA_CRC32_TABLE)
        if (use_fixed) {
            static_cast<SourcePhysicsContactRuntimeAbi&>(fixed) = abi;
            halo2::SourceUnitAnimationRuntimeServices fixed_services;
            fixed_services.instruction = services.instruction;
            halo2::source_run_death_startup_bodies_1_1(memory, entry, fixed, *abi.floating_point,
                                                     fixed_services, observer);
        } else {
            halo2::source_run_physics_game_arena_runtime(memory, entry, exit, image, *abi.floating_point,
                                                         services, observer);
        }
#else
        if (row.at("entry").get<std::uint32_t>() - delta == 0x1656a0u) {
            native_arena_crc32_update::run<Literal>(state, native_arena_crc32_table::run<Literal, WorldState>);
        } else {
            native_arena_crc32_table::run<Literal>(state);
        }
#endif
    } catch (const Interrupted&) {
        interrupted = true;
    } catch (const Fault&) {
        if (fault.is_null() || instructions.back() != stop) throw std::runtime_error("Unexpected access fault");
        access_fault = fault;
        access_fault["instruction_retired"] = false;
        interrupted = true;
        memory.fault_width = 0;
    }
    if (interrupted == (stop == return_address)) throw std::runtime_error("Unexpected boundary");

#if defined(HALO2_TEST_LINKED_ARENA_CRC32_TABLE)
    if (use_fixed) exit = static_cast<const SourcePhysicsContactRuntimeAbi&>(fixed);
#elif !defined(HALO2_TEST_LINKED_TU15_CRC32_INITIALIZER)
    exit = state.save();
#endif
    Json x87 = Json::array(), xmm = Json::array(), banks = Json::array();
    for (unsigned lane = 0; lane < exit.x87_depth; ++lane)
        x87.push_back(encode({reinterpret_cast<const std::byte*>(&exit.x87[lane]), 10}));
    for (const auto& lane : exit.xmm) {
        std::array<std::byte, 16> bytes;
        std::memcpy(bytes.data(), lane.data(), bytes.size());
        std::reverse(bytes.begin(), bytes.end());
        xmm.push_back(encode(bytes));
    }
    for (const auto& bank : row.at("initial_banks")) {
        const auto address = bank.at("address").get<std::uint32_t>();
        std::vector<std::byte> bytes(bank.at("hex").get_ref<const std::string&>().size() / 2);
        memory.read(address, bytes);
        banks.push_back({{"address", address}, {"hex", encode(bytes)}});
    }
    return {{"gp", exit.gp}, {"eflags", exit.eflags}, {"mxcsr", exit.floating_point->mxcsr},
            {"x87_control_word", exit.floating_point->x87_control_word},
            {"x87_status", exit.x87_status}, {"x87_values", x87}, {"xmm", xmm},
            {"instructions", instructions}, {"writes", writes}, {"final_banks", banks},
            {"access_fault", access_fault}, {"cursor", cursor}, {"admitted_writes", memory.admitted_writes}};
}
} // namespace

int main(int argc, char** argv) try {
    if (argc != 3) throw std::runtime_error("Supply a CRC image and request path");
    const std::string_view label(argv[1]);
    if (label != "tu15" && label != "mappack11" && label != "tu15-direct")
        throw std::runtime_error("Unknown CRC image");
    const auto image = label == "mappack11" ? SourcePhysicsContactImage::MapPack11 : SourcePhysicsContactImage::TitleUpdate15;
    const unsigned delta = label == "tu15" ? 0x13e0u : 0u;
    std::ifstream stream(argv[2]);
    Json result = Json::array();
    for (const auto& row : Json::parse(stream)) {
        auto raw = run<false>(row, image, delta);
#if defined(HALO2_TEST_LINKED_ARENA_CRC32_TABLE) || defined(HALO2_TEST_LINKED_TU15_CRC32_INITIALIZER)
        result.push_back({raw, raw});
#else
        result.push_back({std::move(raw), run<true>(row, image, delta)});
#endif
    }
    std::cout << result.dump() << '\n';
    return 0;
} catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
}
