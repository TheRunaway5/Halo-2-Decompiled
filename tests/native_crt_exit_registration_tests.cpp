#include "native_tu15_frame_misc_harness.hpp"
#include "physics/runtime/native_crt_exit_registration.hpp"

#include <fstream>
#include <iostream>
#include <nlohmann/json.hpp>

#ifdef HALO2_CRT_EXIT_REGISTRATION_INSTALLED
#include "halo2/death_startup_runtime.hpp"
#include "halo2/physics_platform_call.hpp"
#endif

namespace {
using namespace frame_misc_harness;
using Json = nlohmann::json;
using Word = std::uint32_t;

std::vector<std::byte> decode(std::string_view text) {
    std::vector<std::byte> bytes;
    for (std::size_t i = 0; i < text.size(); i += 2)
        bytes.push_back(std::byte(std::stoul(std::string(text.substr(i, 2)), nullptr, 16)));
    return bytes;
}

std::string encode(std::span<const std::byte> bytes) {
    constexpr std::string_view digits = "0123456789abcdef";
    std::string value;
    for (const auto byte : bytes) {
        const auto number = std::to_integer<unsigned>(byte);
        value += digits[number >> 4];
        value += digits[number & 15];
    }
    return value;
}

struct Boundary {};

template<bool Literal, SourcePhysicsContactImage Image>
Json run(const Json &row) {
    constexpr auto pc = native_crt_image::Addresses<Image>::crt;
    const auto &initial = row.at("entry_abi");
    const Word stop = row.at("exit_entry");
    Memory memory;
    for (const auto &bank : row.at("initial_banks")) {
        auto address = bank.at("address").get<Word>();
        for (const auto byte : decode(bank.at("hex").get_ref<const std::string&>()))
            memory.put(address++, std::to_integer<unsigned>(byte), 1);
    }
    SourcePhysicsWorldRuntimeAbi abi{};
    abi.gp = initial.at("gp");
    abi.eflags = initial.at("eflags");
    abi.fs_base = initial.at("fs_base");
    abi.floating_point = SourcePhysicsFactoryFloatingPoint{initial.at("x87_control_word"), initial.at("mxcsr")};
    abi.x87_status = initial.at("x87_status");
    abi.x87_depth = unsigned(initial.at("x87_values").size());
    for (unsigned lane = 0; lane < abi.x87_depth; ++lane) {
        const auto bytes = decode(initial.at("x87_values")[lane].get_ref<const std::string&>());
        std::memcpy(&abi.x87[lane], bytes.data(), bytes.size());
    }
    for (unsigned lane = 0; lane < abi.xmm.size(); ++lane) {
        auto bytes = decode(initial.at("xmm")[lane].get_ref<const std::string&>());
        std::reverse(bytes.begin(), bytes.end());
        std::memcpy(abi.xmm[lane].data(), bytes.data(), bytes.size());
    }

    Json instructions = Json::array(), writes = Json::array(), calls = Json::array();
    SourcePhysicsWorldRuntimeServices services;
    const SourcePhysicsContactRecordObserver observer = [&](const auto &event) {
        writes.push_back({{"instruction", event.instruction}, {"address", event.address},
                          {"before", encode(event.before)}, {"written", encode(event.written)}});
    };
    const physics_step_detail::FpScope environment{*abi.floating_point};
    WorldState state{memory, observer, services, Image};
    state.load(abi);
    const auto &watched = row.at("watch");
    services.instruction = [&](Word address) {
        if (address == stop) throw Boundary{};
        if (std::ranges::find(watched, Json(address)) != watched.end()) instructions.push_back(address);
    };
    bool interrupted = false;
    try {
#ifdef HALO2_CRT_EXIT_REGISTRATION_INSTALLED
        if (row.value("installed", false)) {
            if constexpr (Image == SourcePhysicsContactImage::MapPack11) {
                PhysicsPlatformLocks locks;
                const PhysicsPlatformLockServices platform{[] { return 0x27u; }, {}, {}};
                SourceDeathWorldSchedulerServices death;
                death.runtime.instruction = services.instruction;
                death.runtime.required_owner = [&](auto &bank, const auto &call, auto &incoming, const auto &) {
                    if (&bank != &memory || call.tail ||
                        (call.target != 0x80000115u && call.target != 0x80000126u))
                        throw std::runtime_error("Unexpected CRT registration child owner");
                    calls.push_back({call.instruction, call.target, false});
                    if (!source_try_native_physics_lock_call(bank, call, incoming, Image, locks, platform))
                        throw std::runtime_error("Unbound CRT registration lock import");
                };
                SourceUnitAnimationRuntimeAbi incoming{};
                static_cast<SourcePhysicsContactRuntimeAbi &>(incoming) = state.save();
                source_run_death_startup_1_1(memory, pc(0x32b0b4u), incoming,
                                             *incoming.floating_point, death, observer);
                state.load(incoming);
            }
        } else
#endif
        {
            native_crt_exit_registration::register_exit_status<Literal, Image>(state, [&](auto &child) {
                calls.push_back({pc(0x32b0b8u), pc(0x32b07cu), false});
                const auto stack = child.gp[4];
                if (memory.get(stack) != pc(0x32b0bdu) || memory.get(stack+4u) != row.at("callback"))
                    throw std::runtime_error("Wrong CRT registration frame");
                if (stop == pc(0x32b07cu)) throw Boundary{};
                child.gp[0] = row.at("child_result");
                child.gp[4] += 4u;
            });
        }
    } catch (const Boundary &) {
        interrupted = true;
    }
    if (interrupted != (stop != row.at("return_address")))
        throw std::runtime_error("Wrong CRT registration boundary");

    const auto after = state.save();
    Json banks = Json::array(), x87 = Json::array(), xmm = Json::array();
    for (const auto &bank : row.at("initial_banks")) {
        const auto address = bank.at("address").get<Word>();
        std::vector<std::byte> bytes(bank.at("hex").get_ref<const std::string&>().size()/2u);
        memory.read(address, bytes);
        banks.push_back({{"address", address}, {"hex", encode(bytes)}});
    }
    for (unsigned lane = 0; lane < after.x87_depth; ++lane)
        x87.push_back(encode(std::as_bytes(std::span(&after.x87[lane], 1)).first(10)));
    for (const auto &lane : after.xmm) {
        std::array<std::byte,16> bytes{};
        std::memcpy(bytes.data(), lane.data(), bytes.size());
        std::reverse(bytes.begin(), bytes.end());
        xmm.push_back(encode(bytes));
    }
    return {{"gp", after.gp}, {"eflags", after.eflags}, {"mxcsr", after.floating_point->mxcsr},
            {"x87_control_word", after.floating_point->x87_control_word}, {"x87_status", after.x87_status},
            {"x87_tag", (1u << ((8u-after.x87_depth)*2u))-1u}, {"x87_values", x87}, {"xmm", xmm},
            {"calls", calls}, {"instructions", instructions}, {"writes", writes}, {"final_banks", banks}};
}

template<SourcePhysicsContactImage Image>
void append(Json &output, const Json &row) {
    output.push_back({run<false, Image>(row), run<true, Image>(row)});
}
}

int main(int argc, char **argv) try {
    if (argc != 4) throw std::runtime_error("Required CRT image, input and output");
    std::ifstream input(argv[2]);
    std::ofstream output(argv[3]);
    Json rows = Json::array();
    for (const auto &row : Json::parse(input)) {
        if (std::string_view(argv[1]) == "mappack11")
            append<SourcePhysicsContactImage::MapPack11>(rows, row);
        else
            append<SourcePhysicsContactImage::TitleUpdate15>(rows, row);
    }
    output << rows.dump() << '\n';
    if (!output) throw std::runtime_error("CRT registration evidence output failed");
    return 0;
} catch (const std::exception &error) {
    std::cerr << error.what() << '\n';
    return 1;
}
