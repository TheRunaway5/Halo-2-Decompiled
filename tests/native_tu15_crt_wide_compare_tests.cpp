#include "native_tu15_frame_misc_harness.hpp"
#include "physics/runtime/native_crt_ascii_compare.hpp"
#include "halo2/detail/native_crt_image.hpp"
#include "platform/native_tu15_crt_character.hpp"
#include "physics/runtime/native_tu15_crt_wide_compare.hpp"

#include <fstream>
#include <iostream>
#include <nlohmann/json.hpp>

#ifdef HALO2_TEST_ASCII_COMPARE_PUBLIC
#include "halo2/source_crt_float_tu15.hpp"
namespace halo2 {
void source_run_ai_frame_tu15(SourcePhysicsContactMemory&, std::uint32_t, SourcePhysicsContactRuntimeAbi&,
    SourcePhysicsFactoryFloatingPoint, const SourcePhysicsContactRuntimeServices&,
    const SourcePhysicsContactRecordObserver&);
}
#endif

namespace {
using namespace frame_misc_harness;
using Json = nlohmann::json;
using Word = std::uint32_t;

struct Prefix {};
struct AccessFault {};

struct FixtureMemory : Memory {
    std::optional<Word> fault_address;

    void read(Word address, std::span<std::byte> bytes) const override {
        if (fault_address && address <= *fault_address && *fault_address - address < bytes.size())
            throw AccessFault{};
        Memory::read(address, bytes);
    }

};

std::string encode(std::span<const std::byte> bytes) {
    constexpr std::string_view digits = "0123456789abcdef";
    std::string result;
    for (const auto byte : bytes) {
        const auto value = std::to_integer<unsigned>(byte);
        result += digits[value >> 4];
        result += digits[value & 15u];
    }
    return result;
}

template<bool Literal, SourcePhysicsContactImage Image>
Json compare(const Json& row) {
    FixtureMemory memory;
    for (const auto& bank : row.at("initial_banks")) {
        auto address = bank.at("address").get<Word>();
        const auto bytes = bank.at("hex").get<std::string>();
        for (std::size_t i = 0; i < bytes.size(); i += 2)
            memory.put(address++, std::stoul(bytes.substr(i, 2), nullptr, 16), 1);
    }
    const auto& initial = row.at("entry_abi");
    SourcePhysicsContactRuntimeAbi abi{};
    abi.gp = initial.at("gp");
    abi.eflags = initial.at("eflags");
    abi.fs_base = initial.at("fs_base");
    abi.floating_point = SourcePhysicsFactoryFloatingPoint{initial.at("x87_control_word"), initial.at("mxcsr")};
    abi.x87_status = initial.at("x87_status");
    for (unsigned index = 0; index < abi.xmm.size(); ++index) {
        const auto hex = initial.at("xmm").at(index).get<std::string>();
        auto lane = std::as_writable_bytes(std::span(abi.xmm[index]));
        for (unsigned byte = 0; byte < lane.size(); ++byte)
            lane[byte] = std::byte(std::stoul(hex.substr(2 * (lane.size() - byte - 1), 2), nullptr, 16));
    }
    const auto mutation = row.value("mutation", Json::object());
    const auto mutation_site = mutation.value("site", 0u);
    const auto fault = row.value("fault", Json::object());
    if (!fault.empty()) memory.fault_address = fault.at("address");
    const auto stop = row.at("exit_entry").get<Word>();
    Json instructions = Json::array(), writes = Json::array(), banks = Json::array();
    SourcePhysicsWorldRuntimeServices services;
    const physics_step_detail::FpScope environment{*abi.floating_point};
    const SourcePhysicsContactRecordObserver observer = [&](const auto& store) {
        writes.push_back({{"instruction", store.instruction}, {"address", store.address},
                          {"before", encode(store.before)}, {"written", encode(store.written)}});
    };
    WorldState state{memory, observer, services, Image};
    state.load(abi);
    services.instruction = [&](Word site) {
        if (site == stop && fault.empty()) throw Prefix{};
        instructions.push_back(site);
        if (site == mutation_site) {
            for (const auto& replacement : mutation.at("gp"))
                state.gp.at(replacement[0]) = replacement[1];
        }
    };
#ifdef HALO2_TEST_ASCII_COMPARE_PUBLIC
    services.required_owner = [&](auto& child_memory, const auto& call, auto& child_abi, const auto& child_observer) {
        if (call.target != 0x32b98du || call.tail ||
            (call.instruction != 0x32a629u && call.instruction != 0x32a635u))
            throw std::runtime_error("Unexpected owner in the bounded locale comparison");
        halo2::source_run_crt_float_tu15(child_memory, call.target, child_abi,
                                       *child_abi.floating_point, services, child_observer);
    };
#endif
    Json observed_fault;
    try {
#ifdef HALO2_TEST_ASCII_COMPARE_PUBLIC
        halo2::source_run_ai_frame_tu15(memory, row.at("entry"), abi, *abi.floating_point, services, observer);
#else
        constexpr auto crt = halo2::native_crt_image::Addresses<Image>::crt;
        if (row.at("entry") == crt(0x32a604u))
            halo2::native_crt_ascii_compare::compare_current_locale<Literal, Image>(state,
                [](auto& child) { halo2::native_crt_ascii_compare::compare_bounded<Literal, Image>(child); },
                [](auto& child, Word, Word) { halo2::native_tu15_crt_character::lowercase<Image>(child); });
        else if (row.at("entry") == crt(0x32d9e0u))
            halo2::native_crt_ascii_compare::compare_bounded<Literal, Image>(state);
        else
            halo2::native_tu15_crt_string::compare_bounded_utf16<Literal, Image>(state);
#endif
    } catch (const Prefix&) {
    } catch (const AccessFault&) {
        if (fault.empty() || instructions.empty() || instructions.back() != stop)
            throw std::runtime_error("Unexpected UTF-16 comparison memory fault");
        observed_fault = fault;
        observed_fault["instruction_retired"] = false;
    }
    memory.fault_address.reset();

#ifdef HALO2_TEST_ASCII_COMPARE_PUBLIC
    const auto& after = abi;
#else
    const auto after = state.save();
#endif
    for (const auto& bank : row.at("initial_banks")) {
        const auto address = bank.at("address").get<Word>();
        std::vector<std::byte> bytes(bank.at("hex").get_ref<const std::string&>().size() / 2);
        memory.read(address, bytes);
        banks.push_back({{"address", address}, {"hex", encode(bytes)}});
    }
    Json xmm = Json::array();
    for (const auto& lane : after.xmm) {
        std::array<std::byte, 16> bytes{};
        std::memcpy(bytes.data(), lane.data(), bytes.size());
        std::reverse(bytes.begin(), bytes.end());
        xmm.push_back(encode(bytes));
    }
    return {{"gp", after.gp}, {"eflags", after.eflags}, {"mxcsr", after.floating_point->mxcsr},
            {"x87_control_word", after.floating_point->x87_control_word}, {"x87_status", after.x87_status},
            {"x87_tag", (1u << ((8u - after.x87_depth) * 2u)) - 1u}, {"xmm", xmm},
            {"instructions", instructions}, {"writes", writes}, {"final_banks", banks},
            {"access_fault", observed_fault}};
}
}

int main(int argc, char** argv) try {
    if (argc != 3) throw std::invalid_argument("Supply CRT image and UTF-16 compare fixtures");
    std::ifstream input(argv[2]);
    Json output = Json::array();
    for (const auto& row : Json::parse(input)) {
        if (std::string_view(argv[1]) == "tu15")
            output.push_back({compare<false, SourcePhysicsContactImage::TitleUpdate15>(row),
                              compare<true, SourcePhysicsContactImage::TitleUpdate15>(row)});
        else if (std::string_view(argv[1]) == "mappack11")
            output.push_back({compare<false, SourcePhysicsContactImage::MapPack11>(row),
                              compare<true, SourcePhysicsContactImage::MapPack11>(row)});
        else throw std::invalid_argument("Unknown CRT image");
    }
    std::cout << output.dump() << '\n';
    return 0;
} catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
}
