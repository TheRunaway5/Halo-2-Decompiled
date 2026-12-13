#include "native_tu15_frame_misc_harness.hpp"

#include <fstream>
#include <iostream>
#include <nlohmann/json.hpp>

#include "halo2/unit_object_runtime.hpp"
#if defined(HALO2_TEST_MAPPACK_SEGMENT_SPHERE)
#include "halo2/source_segment_collision.hpp"
#include "physics/runtime/native_tu15_observed_segment_sphere.hpp"
#elif defined(HALO2_TEST_OBSERVED_DATUM_COPIES)
#include "halo2/physics_pool_startup_runtime.hpp"
#include "halo2/source_ai_frame_tu15.hpp"
#include "halo2/source_effect_particle_frame_tu15.hpp"
#elif defined(HALO2_TEST_OBSERVED_VEHICLE_DATUM)
#include "halo2/physics_vehicle_environment_state.hpp"
#elif defined(HALO2_TEST_OBSERVED_TU15_SEGMENT)
#include "halo2/source_ai_frame_tu15.hpp"
#endif

namespace halo2 {
#if defined(HALO2_TEST_MAPPACK_SEGMENT_SPHERE)
void test_run_title_segment_sphere(
    SourcePhysicsContactMemory &memory, SourcePhysicsContactRuntimeAbi &abi,
    SourcePhysicsFactoryFloatingPoint fp, const SourcePhysicsContactRuntimeServices &services,
    const SourcePhysicsContactRecordObserver &observer) {
    physics_step_detail::FpScope scope(fp);
    physics_world_runtime_detail::WorldState state{memory, observer, services, SourcePhysicsContactImage::TitleUpdate15};
    state.load(abi);
    try { native_tu15_observed_segment_sphere::test(state); }
    catch (...) { abi = state.save(); throw; }
    abi = state.save();
}
#elif defined(HALO2_TEST_OBSERVED_TU15_SEGMENT)
void test_run_title_segment_sphere(SourcePhysicsContactMemory &, SourcePhysicsContactRuntimeAbi &,
    SourcePhysicsFactoryFloatingPoint, const SourcePhysicsContactRuntimeServices &,
    const SourcePhysicsContactRecordObserver &);
#elif defined(HALO2_TEST_OBSERVED_BSP_TREE)
void test_run_bsp_sphere_tree(SourcePhysicsContactMemory &, SourcePhysicsContactRuntimeAbi &,
    SourcePhysicsContactImage, SourcePhysicsFactoryFloatingPoint, const SourcePhysicsContactRuntimeServices &,
    const SourcePhysicsContactRecordObserver &);
#elif defined(HALO2_TEST_OBSERVED_OBJECT_DISCONNECT)
void test_run_title_object_disconnect(
    SourcePhysicsContactMemory &, SourcePhysicsContactRuntimeAbi &,
    SourcePhysicsFactoryFloatingPoint, const SourcePhysicsContactRuntimeServices &,
    const SourcePhysicsContactRecordObserver &);
#elif defined(HALO2_TEST_OBSERVED_PARTITION_REMOVAL)
void source_run_death_object_phase_bodies_1_1(
    SourcePhysicsContactMemory &, std::uint32_t, SourceUnitAnimationRuntimeAbi &,
    SourcePhysicsFactoryFloatingPoint, const SourceUnitAnimationRuntimeServices &,
    const SourcePhysicsContactRecordObserver &);
void test_run_title_partition_removal(
    SourcePhysicsContactMemory &, std::uint32_t, SourcePhysicsContactRuntimeAbi &,
    SourcePhysicsFactoryFloatingPoint, const SourcePhysicsContactRuntimeServices &,
    const SourcePhysicsContactRecordObserver &);
#elif !defined(HALO2_TEST_OBSERVED_DATUM_COPIES) && !defined(HALO2_TEST_OBSERVED_VEHICLE_DATUM)
void source_run_death_world_scheduler_bodies_1_1(
    SourcePhysicsContactMemory &, std::uint32_t, SourceUnitAnimationRuntimeAbi &,
    SourcePhysicsFactoryFloatingPoint, const SourceUnitAnimationRuntimeServices &,
    const SourcePhysicsContactRecordObserver &);

// Test-only owner of the scoped World services, to qualify both the ordinary
// observer and the production immutable, callback-free cursor policy.
class PhysicsLiveWorldTu15 {
public:
    static void seal(const SourcePhysicsContactRuntimeServices &services) {
        services.immutable_instruction_cursor.services_ = &services;
    }
};
#endif
}

namespace {
using namespace frame_misc_harness;
using Json = nlohmann::json;
using Word = std::uint32_t;

struct Interrupted {};

struct PressureMemory : Memory {
    SourceDirectPageIndex direct_index;

    void admit_direct_page(Word address) {
        auto &block = direct_index.blocks[address >> 22];
        if (!block) block = std::make_unique<SourceDirectPageIndex::Block>();
        (*block)[(address >> 12) & 1023u] = {page(address, false).data(), true};
        direct_pages_ = &direct_index;
    }

    std::optional<Word> denied_read;
    Word pc{}, denied_read_pc{};
    void read(Word address, std::span<std::byte> output) const override {
        if (pc == denied_read_pc && address == denied_read) throw std::runtime_error("Authored read rejected");
        Memory::read(address, output);
    }
};

std::vector<std::byte> decode(const std::string &text) {
    std::vector<std::byte> bytes;
    bytes.reserve(text.size()/2u);
    for (std::size_t i = 0; i < text.size(); i += 2)
        bytes.push_back(std::byte(std::stoul(text.substr(i, 2), nullptr, 16)));
    return bytes;
}

std::string encode(std::span<const std::byte> bytes) {
    constexpr std::string_view digits = "0123456789abcdef";
    std::string value;
    value.reserve(bytes.size()*2u);
    for (const auto byte : bytes) {
        const auto n = std::to_integer<unsigned>(byte);
        value += digits[n >> 4];
        value += digits[n & 15];
    }
    return value;
}

Json run(const Json &row, SourcePhysicsContactImage image, std::string_view provider) {
    auto &initial = row.at("entry_abi");
    SourcePhysicsWorldRuntimeAbi abi{};
    abi.gp = initial.at("gp");
    abi.eflags = initial.at("eflags");
    abi.fs_base = initial.at("fs_base");
    abi.floating_point = SourcePhysicsFactoryFloatingPoint{initial.at("x87_control_word"), initial.at("mxcsr")};
    abi.x87_status = initial.at("x87_status");
    abi.x87_depth = unsigned(initial.at("x87_values").size());
    for (unsigned lane = 0; lane < abi.x87_depth; ++lane) {
        const auto bytes = decode(initial.at("x87_values")[lane]);
        std::memcpy(&abi.x87[lane], bytes.data(), bytes.size());
    }
    for (unsigned lane = 0; lane < abi.xmm.size(); ++lane) {
        auto bytes = decode(initial.at("xmm")[lane]);
        std::reverse(bytes.begin(), bytes.end());
        std::memcpy(abi.xmm[lane].data(), bytes.data(), bytes.size());
    }

    PressureMemory memory;
    for (const auto &bank : row.at("initial_banks")) {
        auto address = bank.at("address").get<Word>();
        for (const auto byte : decode(bank.at("hex"))) memory.put(address++, std::to_integer<unsigned>(byte), 1);
    }
    if (row.contains("direct_pages"))
        for (const auto &page : row.at("direct_pages")) memory.admit_direct_page(page);
    const auto stop = row.at("exit_entry").get<Word>();
    const auto mode = row.value("mode", "observed");
    const bool reject_write = row.contains("blocked_write");
    const bool reject_read = row.contains("blocked_read");
    const bool stop_after_store = row.contains("stop_after_store");
    Word position = 0;
    Json instructions = Json::array(), writes = Json::array();
    SourcePhysicsContactRuntimeServices services;
    SourcePhysicsContactRecordObserver observer;
    if (mode == "observed") observer = [&](const auto &event) {
        writes.push_back({{"instruction", event.instruction}, {"address", event.address},
                          {"before", encode(event.before)}, {"written", encode(event.written)}});
        if (stop_after_store && event.instruction == row["stop_after_store"])
            throw Interrupted{};
    };
    if (mode != "quiet") services.instruction = [&](Word site) {
        position = site;
        memory.pc = site;
        if (!reject_write && !reject_read && !stop_after_store && site == stop) throw Interrupted{};
        instructions.push_back(site);
        if (row.contains("mutation") && site == row["mutation"]["site"])
            memory.put(row["mutation"]["address"], row["mutation"]["value"]);
    };
#if !defined(HALO2_TEST_MAPPACK_SEGMENT_SPHERE) && !defined(HALO2_TEST_OBSERVED_PARTITION_REMOVAL) && \
    !defined(HALO2_TEST_OBSERVED_OBJECT_DISCONNECT) && !defined(HALO2_TEST_OBSERVED_DATUM_COPIES) && \
    !defined(HALO2_TEST_OBSERVED_VEHICLE_DATUM) && !defined(HALO2_TEST_OBSERVED_BSP_TREE) && \
    !defined(HALO2_TEST_OBSERVED_TU15_SEGMENT)
    if (mode == "cursor") {
        constexpr static std::array service_sites{0x38846eu, 0x21f590u, 0x33b595u};
        auto &cursor = services.instruction_cursor;
        cursor.position = &position;
        cursor.service_sites = service_sites;
        cursor.callback_type = &services.instruction.target_type();
        cursor.executor = std::this_thread::get_id();
        cursor.literal_service_sites = true;
        halo2::PhysicsLiveWorldTu15::seal(services);
    }
#endif
    if (reject_write) memory.denied_write = row["blocked_write"].get<Word>();
    if (reject_read) {
        memory.denied_read = row["blocked_read"].get<Word>();
        memory.denied_read_pc = stop;
    }

    bool interrupted = false, write_failed = false, read_failed = false;
    const auto host_mxcsr = _mm_getcsr();
    const auto entry = row.at("canonical_entry").get<Word>();
    const auto controls = *abi.floating_point;
    try {
#if defined(HALO2_TEST_MAPPACK_SEGMENT_SPHERE)
        if (image == SourcePhysicsContactImage::TitleUpdate15) {
            halo2::test_run_title_segment_sphere(memory, abi, controls, services, observer);
        } else {
            SourceUnitAnimationRuntimeAbi fixed{};
            static_cast<SourcePhysicsContactRuntimeAbi &>(fixed) = abi;
            SourceUnitAnimationRuntimeServices owners{};
            owners.instruction = services.instruction;
            try { halo2::source_run_segment_collision_1_1(memory, entry, fixed, controls, owners, observer); }
            catch (...) { abi = fixed; throw; }
            abi = fixed;
        }
#elif defined(HALO2_TEST_OBSERVED_TU15_SEGMENT)
        if (provider == "ai")
            halo2::source_run_ai_frame_tu15(memory, entry, abi, controls, services, observer);
        else
            halo2::test_run_title_segment_sphere(memory, abi, controls, services, observer);
#elif defined(HALO2_TEST_OBSERVED_BSP_TREE)
        halo2::test_run_bsp_sphere_tree(memory, abi, image, controls, services, observer);
#elif defined(HALO2_TEST_OBSERVED_OBJECT_DISCONNECT)
        halo2::test_run_title_object_disconnect(memory, abi, controls, services, observer);
#elif defined(HALO2_TEST_OBSERVED_VEHICLE_DATUM)
        auto mutable_controls = controls;
        halo2::source_run_physics_vehicle_environment_state_runtime(memory, entry, abi, mutable_controls, services, observer);
#elif defined(HALO2_TEST_OBSERVED_DATUM_COPIES)
        if (provider == "pool")
            halo2::source_run_physics_pool_startup_runtime(memory, 0x16d4c0u, abi, image, controls, services, observer);
        else if (provider == "ai")
            halo2::source_run_ai_frame_tu15(memory, entry, abi, controls, services, observer);
        else if (provider == "effect")
            halo2::source_run_effect_particle_frame_tu15(memory, entry, abi, controls, services, observer);
        else
            throw std::logic_error("Unknown datum deletion provider");
#elif defined(HALO2_TEST_OBSERVED_PARTITION_REMOVAL)
        if (image == SourcePhysicsContactImage::TitleUpdate15) {
            halo2::test_run_title_partition_removal(memory, entry, abi, controls, services, observer);
        } else {
            SourceUnitAnimationRuntimeAbi fixed{};
            static_cast<SourcePhysicsContactRuntimeAbi &>(fixed) = abi;
            SourceUnitAnimationRuntimeServices owners{};
            owners.instruction = services.instruction;
            owners.required_owner = [&](auto &bank, const auto &call, auto &child, const auto &sink) {
                if (call.target != 0x16d4c0u || call.tail ||
                    (call.instruction != 0x1ce861u && call.instruction != 0x1ce8a0u))
                    throw std::runtime_error("Unrelated fixed-image datum owner");
                halo2::source_run_unit_object_graph_1_1(bank, call.target, child,
                                                       child.floating_point.value_or(controls), owners, sink);
            };
            const auto execute = entry==0x16d4c0u ? source_run_unit_object_graph_1_1 : source_run_death_object_phase_bodies_1_1;
            try { execute(memory, entry, fixed, controls, owners, observer); }
            catch (...) { abi = fixed; throw; }
            abi = fixed;
        }
#else
        if (provider == "world") {
            const auto execute = row.value("selected_observations", false)
                ? halo2::source_run_physics_world_runtime_selected_observations
                : halo2::source_run_physics_world_runtime;
            execute(memory, entry, abi, image, controls, services, observer);
        } else {
            SourceUnitAnimationRuntimeAbi fixed{};
            static_cast<SourcePhysicsContactRuntimeAbi &>(fixed) = abi;
            SourceUnitAnimationRuntimeServices owners{};
            owners.instruction = services.instruction;
            const auto execute = provider == "scheduler" ? source_run_death_world_scheduler_bodies_1_1
                                                          : source_run_unit_object_graph_1_1;
            try { execute(memory, entry, fixed, controls, owners, observer); }
            catch (...) { abi = fixed; throw; }
            abi = fixed;
        }
#endif
    } catch (const Interrupted &) { interrupted = true; }
    catch (const std::runtime_error &error) {
        const std::string_view reason = error.what();
        if (reason == "Authored write rejected") write_failed = true;
        else if (reason == "Authored read rejected") read_failed = true;
        else throw;
    }
    if (_mm_getcsr() != host_mxcsr) throw std::runtime_error("World did not restore the caller's FP controls");
    if (write_failed != reject_write || read_failed != reject_read ||
        interrupted != (!write_failed && !read_failed && stop != row["return_address"]))
        throw std::runtime_error("Unexpected fixture disposition for " + row["id"].dump());
    memory.denied_read.reset();

    Json banks = Json::array(), x87 = Json::array(), xmm = Json::array();
    Word hardware_tag = 0xffffu;
    for (const auto &bank : row.at("initial_banks")) {
        const auto address = bank.at("address").get<Word>();
        std::vector<std::byte> bytes(bank.at("hex").get_ref<const std::string &>().size() / 2u);
        memory.read(address, bytes);
        banks.push_back({{"address", address}, {"hex", encode(bytes)}});
    }
    for (unsigned lane = 0; lane < abi.x87_depth; ++lane) {
        const auto bytes = std::as_bytes(std::span(&abi.x87[lane], 1)).first(10);
        x87.push_back(encode(bytes));
#if defined(HALO2_TEST_OBSERVED_BSP_TREE)
        std::uint64_t significand;
        std::uint16_t exponent;
        std::memcpy(&significand,bytes.data(),8);
        std::memcpy(&exponent,bytes.data()+8,2);
        exponent &= 0x7fffu;
        Word tag = 0;
        if ((exponent == 0 && significand != 0) || exponent == 0x7fffu ||
            (exponent != 0 && (significand >> 63u) == 0)) tag = 2;
        else if (exponent == 0) tag = 1;
        const auto shift = ((((abi.x87_status >> 11u) & 7u) + lane) & 7u)*2u;
        hardware_tag = (hardware_tag & ~(3u << shift)) | (tag << shift);
#endif
    }
    for (const auto &lane : abi.xmm) {
        std::array<std::byte, 16> bytes{};
        std::memcpy(bytes.data(), lane.data(), bytes.size());
        std::reverse(bytes.begin(), bytes.end());
        xmm.push_back(encode(bytes));
    }
#if !defined(HALO2_TEST_OBSERVED_BSP_TREE)
    hardware_tag = (1u << ((8u-abi.x87_depth)*2u))-1u;
#endif
    return {{"gp", abi.gp}, {"eflags", abi.eflags}, {"mxcsr", abi.floating_point->mxcsr},
            {"x87_control_word", abi.floating_point->x87_control_word}, {"x87_status", abi.x87_status},
            {"x87_tag", hardware_tag}, {"x87_values", x87}, {"xmm", xmm},
            {"position", position}, {"instructions", instructions}, {"writes", writes}, {"final_banks", banks}};
}
}

int main(int argc, char **argv) try {
    if (argc != 4) throw std::runtime_error("Supply an original image, linked provider and fixture");
    const auto image = std::string_view(argv[1]) == "tu15" ? SourcePhysicsContactImage::TitleUpdate15
                                                         : SourcePhysicsContactImage::MapPack11;
    std::ifstream fixture(argv[3]);
    Json output = Json::array();
    for (const auto &row : Json::parse(fixture)) output.push_back(run(row, image, argv[2]));
    std::cout << output.dump() << '\n';
    return 0;
} catch (const std::exception &error) {
    std::cerr << error.what() << '\n';
    return 1;
}
