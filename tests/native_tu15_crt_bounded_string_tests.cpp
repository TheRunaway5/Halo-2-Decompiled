#include "native_tu15_frame_misc_harness.hpp"
#include "physics/runtime/native_tu15_crt_bounded_string.hpp"

#ifdef HALO2_TEST_CRT_REVERSE_BYTE_SEARCH
#include "physics/runtime/native_crt_reverse_byte_search.hpp"
#endif
#ifdef HALO2_TEST_CRT_SINGLE_BYTE_WIDEN
#include "physics/runtime/native_crt_single_byte_widen.hpp"
#endif
#ifdef HALO2_TEST_SOUND_BOOT_MODE_PUBLIC
#include "halo2/source_sound_sdk_tu15.hpp"
#endif

#ifdef HALO2_TEST_BOUNDED_STRING_LEGACY_PUBLIC
#include "halo2/physics_pool_startup_runtime.hpp"
#include "halo2/unit_object_runtime.hpp"
#endif

#include <fstream>
#include <iostream>
#include <nlohmann/json.hpp>

namespace {
using namespace frame_misc_harness;
using Json = nlohmann::json;

std::vector<std::byte> decode(const std::string& text) {
    std::vector<std::byte> bytes;
    for (std::size_t offset = 0; offset < text.size(); offset += 2)
        bytes.push_back(std::byte(std::stoul(text.substr(offset, 2), nullptr, 16)));
    return bytes;
}

std::string encode(std::span<const std::byte> bytes) {
    constexpr std::string_view hex = "0123456789abcdef";
    std::string result;
    for (const auto byte : bytes) {
        const auto value = std::to_integer<unsigned>(byte);
        result += hex[value >> 4u];
        result += hex[value & 15u];
    }
    return result;
}

struct Interrupted {};
struct AccessFault {};

struct FixtureMemory : Memory {
    std::uint32_t fault_address{};
    unsigned fault_width{};
    bool write_only_fault{};

    void read(std::uint32_t at, std::span<std::byte> out) const override {
        if (!write_only_fault && fault_width == out.size() && at <= fault_address && fault_address - at < out.size())
            throw AccessFault{};
        Memory::read(at, out);
    }
    void write(std::uint32_t at, std::span<const std::byte> in) override {
        if (fault_width == in.size() && at <= fault_address && fault_address - at < in.size())
            throw AccessFault{};
        Memory::write(at, in);
    }
};

template<bool Literal, SourcePhysicsContactImage Image, SourcePhysicsContactImage Stores = Image>
Json run(const Json& row) {
    FixtureMemory memory;
    for (const auto& bank : row.at("initial_banks")) {
        auto address = bank.at("address").get<std::uint32_t>();
        for (auto byte : decode(bank.at("hex"))) memory.put(address++, std::to_integer<unsigned>(byte), 1);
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
        const auto bytes = decode(initial.at("x87_values")[lane]);
        std::memcpy(&abi.x87[lane], bytes.data(), bytes.size());
    }
    for (unsigned lane = 0; lane < abi.xmm.size(); ++lane) {
        auto bytes = decode(initial.at("xmm")[lane]);
        std::reverse(bytes.begin(), bytes.end());
        std::memcpy(abi.xmm[lane].data(), bytes.data(), bytes.size());
    }

    const auto stop = row.at("exit_entry").get<std::uint32_t>();
    const auto fault = row.value("fault", Json{});
    const auto mutation = row.value("mutation", Json{});
    const auto stop_after = row.value("before_repeat", 0u);
    unsigned stop_hits = 0, mutation_hits = 0;
    Json instructions = Json::array(), writes = Json::array(), access_fault;
    SourcePhysicsWorldRuntimeServices services;
    const SourcePhysicsContactRecordObserver observe = [&](const auto& store) {
        writes.push_back({{"instruction", store.instruction}, {"address", store.address},
                          {"before", encode(store.before)}, {"written", encode(store.written)}});
    };
    const physics_step_detail::FpScope fp_scope{*abi.floating_point};
    constexpr auto legacy = SourcePhysicsContactImage::MapPack11;
    const auto state_image = row.value("legacy_pool", false) ? legacy : Image;
    WorldState state{memory, observe, services, state_image};
    services.instruction = [&](std::uint32_t site) {
        if (site == stop && fault.is_null() && stop_hits++ == stop_after) throw Interrupted{};
        instructions.push_back(site);
        if (!mutation.is_null() && site == mutation.at("site") && mutation_hits++ == mutation.value("skip", 0u)) {
            for (const auto& reg : mutation.at("gp"))
                state.gp[reg.at(0).get<unsigned>()] = reg.at(1).get<std::uint32_t>();
            for (const auto& word : mutation.value("words", Json::array()))
                memory.put(word.at(0).get<std::uint32_t>(), word.at(1).get<std::uint32_t>());
            if (mutation.contains("direction"))
                state.other_flags = (state.other_flags & ~0x400u) | mutation.at("direction").get<unsigned>();
        }
        if (!fault.is_null() && site == fault.at("instruction") && stop_hits++ == stop_after) {
            memory.fault_address = fault.at("address");
            memory.fault_width = fault.at("width");
            memory.write_only_fault = row.value("write_only_fault", false);
        }
    };
    state.load(abi);
    bool interrupted = false;
    try {
#ifdef HALO2_TEST_BOUNDED_STRING_LEGACY_PUBLIC
        const auto provider = row.at("public_provider");
        const auto image = row.value("tu15_public_image", false) ? SourcePhysicsContactImage::TitleUpdate15 : state_image;
        const auto public_call = [&] {
            constexpr auto entry = 0x326970u;
            const auto controls = *abi.floating_point;
            if (provider == "pool")
                source_run_physics_pool_startup_runtime(memory, entry, abi, image, controls, services, observe);
            else if (provider == "world-selected")
                source_run_physics_world_runtime_selected_observations(memory, entry, abi, image, controls, services, observe);
            else if (provider == "world-canonical")
                source_run_physics_world_runtime(memory, entry, abi, image, controls, services, observe);
            else if (provider == "unit-object") {
                SourceUnitAnimationRuntimeAbi unit{};
                static_cast<SourcePhysicsContactRuntimeAbi&>(unit) = abi;
                SourceUnitAnimationRuntimeServices unit_services;
                unit_services.instruction = services.instruction;
                try {
                    source_run_unit_object_graph_1_1(memory, entry, unit, controls, unit_services, observe);
                } catch (...) {
                    abi = unit;
                    throw;
                }
                abi = unit;
            } else throw std::runtime_error("Unknown bounded copy provider");
        };
        try {
            public_call();
        } catch (...) {
            state.load(abi);
            throw;
        }
        state.load(abi);
#elif defined(HALO2_TEST_CRT_REVERSE_BYTE_SEARCH)
        native_crt_reverse_byte_search::run<Literal, Image>(state);
#elif defined(HALO2_TEST_CRT_SINGLE_BYTE_WIDEN)
        native_crt_single_byte_widen::convert<Literal, Image>(state);
#elif defined(HALO2_TEST_SOUND_BOOT_MODE_PUBLIC)
        try {
            if constexpr (Literal) {
                source_run_sound_sdk_tu15(memory, 0x33c29du, abi, *abi.floating_point, services, observe);
            } else {
                source_run_sound_sdk_native_mapping_tu15(memory, 0x33c29du, abi, *abi.floating_point, services, observe);
            }
        } catch (...) {
            state.load(abi);
            throw;
        }
        state.load(abi);
#else
        native_tu15_crt_string::copy_bounded_bytes<Literal, Image, Stores>(state);
#endif
    } catch (const Interrupted&) { interrupted = true; }
    catch (const AccessFault&) {
        if (instructions.empty() || instructions.back() != stop)
            throw std::runtime_error("Wrong byte-copy access fault boundary");
        access_fault = fault;
        access_fault["instruction_retired"] = false;
        interrupted = true;
        memory.fault_width = 0;
    }
    if (interrupted == (stop == 0x63000000u))
        throw std::runtime_error("Wrong byte-copy observation boundary");

    const auto out = state.save();
    Json x87 = Json::array(), xmm = Json::array(), banks = Json::array();
    for (unsigned lane = 0; lane < out.x87_depth; ++lane)
        x87.push_back(encode(std::span(reinterpret_cast<const std::byte*>(&out.x87[lane]), 10)));
    for (const auto& lane : out.xmm) {
        auto bytes = std::bit_cast<std::array<std::byte, 16>>(lane);
        std::reverse(bytes.begin(), bytes.end());
        xmm.push_back(encode(bytes));
    }
    for (const auto& bank : row.at("initial_banks")) {
        const auto address = bank.at("address").get<std::uint32_t>();
        std::vector<std::byte> bytes(bank.at("hex").get_ref<const std::string&>().size() / 2);
        memory.read(address, bytes);
        banks.push_back({{"address", address}, {"hex", encode(bytes)}});
    }
    return {{"gp", out.gp}, {"eflags", out.eflags}, {"mxcsr", out.floating_point->mxcsr},
            {"x87_control_word", out.floating_point->x87_control_word},
            {"x87_status", out.x87_status}, {"x87_values", x87}, {"xmm", xmm},
            {"instructions", instructions}, {"writes", writes}, {"final_banks", banks},
            {"access_fault", access_fault}};
}
} // namespace

int main(int argc, char** argv) try {
    if (argc != 3) throw std::runtime_error("Supply an image and request path");
    constexpr auto tu15 = SourcePhysicsContactImage::TitleUpdate15;
    constexpr auto legacy = SourcePhysicsContactImage::MapPack11;
    const std::string_view image(argv[1]);
    std::ifstream stream(argv[2]);
    const auto requests = Json::parse(stream);
    Json results = Json::array();
    for (const auto& row : requests) {
        if (image == "tu15") results.push_back({run<false, tu15>(row), run<true, tu15>(row)});
        else if (image == "mappack11") results.push_back({run<false, legacy>(row), run<true, legacy>(row)});
        else if (image == "pool-tu15") results.push_back({run<false, tu15, legacy>(row), run<true, tu15, legacy>(row)});
        else throw std::runtime_error("Unknown CRT image");
    }
    std::cout << results.dump() << '\n';
    return 0;
} catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
}
