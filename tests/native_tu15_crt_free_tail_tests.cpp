#include "native_tu15_frame_misc_harness.hpp"
#include "halo2/detail/native_process_startup.hpp"
#include "physics/runtime/native_tu15_crt_exit.hpp"
#include "physics/runtime/native_tu15_crt_lock_cleanup.hpp"

#if defined(HALO2_CRT_LOCK_FINALIZER_FIXTURE)
#include "halo2/physics_platform_call.hpp"
#if defined(HALO2_CRT_LOCK_FINALIZER_INSTALLED)
#include "halo2/death_startup_runtime.hpp"
#endif
#endif

#if defined(HALO2_CRT_FREE_LINKED_WORLD)
#include "halo2/death_startup_runtime.hpp"
#endif

#include <fstream>
#include <iostream>
#include <nlohmann/json.hpp>

namespace {
using namespace frame_misc_harness;
using Json = nlohmann::json;
using Word = std::uint32_t;

struct Boundary {};

std::vector<std::byte> decode(const std::string &text) {
    std::vector<std::byte> bytes;
    for (std::size_t i = 0; i < text.size(); i += 2)
        bytes.push_back(std::byte(std::stoul(text.substr(i, 2), nullptr, 16)));
    return bytes;
}

std::string encode(std::span<const std::byte> bytes) {
    constexpr std::string_view digits = "0123456789abcdef";
    std::string value;
    for (const auto byte : bytes) {
        const auto n = std::to_integer<unsigned>(byte);
        value += digits[n >> 4];
        value += digits[n & 15];
    }
    return value;
}

template<bool Literal, SourcePhysicsContactImage Image>
Json run(const Json &row) {
    constexpr auto pc = native_crt_image::Addresses<Image>::crt;
    constexpr bool legacy = Image == SourcePhysicsContactImage::MapPack11;
    constexpr Word frame_offset = legacy ? 0u : 0x3b70u;
    Memory memory;
    const auto &initial = row.at("entry_abi");
    const auto stop = row.at("exit_entry").get<Word>();
    const bool tail_only = row.value("tail_only", false);
    const bool standalone = row.value("standalone", false);
    const bool cleanup = row.value("cleanup", false);
    const bool route_release = row.value("route_release", true);
    const auto completed = row.value("completed_children", std::vector<Word>{});
#if defined(HALO2_CRT_LOCK_FINALIZER_FIXTURE)
    const bool finalizer = row.value("lock_finalizer", false);
    const bool host_release = row.value("host_release", false);
    const auto lock = row.value("lock_record", 0u);
    PhysicsPlatformLocks locks;
    Json lock_writes = Json::array(), wakes = Json::array();
#endif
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
    for (const auto &bank : row.at("initial_banks")) {
        auto address = bank.at("address").get<Word>();
        for (const auto byte : decode(bank.at("hex"))) memory.put(address++, std::to_integer<unsigned>(byte), 1);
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
    const auto mutation = row.value("mutation", Json::object());
    services.instruction = [&](Word address) {
        if (address == stop) throw Boundary{};
        instructions.push_back(address);
        if (mutation.value("site", 0u) == address)
            state.gp.at(mutation.at("register")) = mutation.at("value");
    };
    auto route = [&](WorldState &child, Word target, Word site) {
        calls.push_back({site, target, false});
        if (target == stop) throw Boundary{};
        if (target == pc(0x32a6e4u)) {
            native_process_startup::enter_exception_frame<frame_offset>(child, [](Word address) {
                return address + frame_offset;
            });
        } else if (target == pc(0x32a71fu)) {
            native_process_startup::leave_exception_frame<frame_offset>(child);
        } else if (std::ranges::find(completed, target) != completed.end()) {
            (void)child.pop();
        } else {
            throw std::runtime_error("Unexpected CRT free target");
        }
    };
    auto free = [&](WorldState &child) {
        if (route_release) native_tu15_crt_exit::free_crt_block<Literal, Image, true>(child, route);
        else native_tu15_crt_exit::free_crt_block<Literal, Image>(child, route);
    };
    bool interrupted = false;
    try {
#if defined(HALO2_CRT_LOCK_FINALIZER_FIXTURE)
        if (finalizer) {
            constexpr Word imported = 0x80000126u;
            const auto release = [&](WorldState &child, Word target, Word site) {
                calls.push_back({site, target, false});
                const auto stack = child.gp[4];
                if (site != pc(0x330be9u) || target != imported ||
                    memory.get(stack) != pc(0x330befu) || memory.get(stack + 4u) != lock)
                    throw std::runtime_error("Wrong initialization-lock release import frame");
                if (target == stop) throw Boundary{};
                if (host_release) {
                    auto incoming = child.save();
                    const PhysicsPlatformLockServices platform{{}, {}, [&](Word address) { wakes.push_back(address); }};
                    const auto observer = [&](const PhysicsPlatformLockStore &event) {
                        lock_writes.push_back({{"address", event.address}, {"before", encode(event.before)},
                                               {"written", encode(event.written)}});
                    };
                    if (!source_try_native_physics_lock_call(memory, {site, target, false}, incoming, Image,
                                                             locks, platform, observer))
                        throw std::runtime_error("Initialization-lock release has no native service");
                    child.load(incoming);
                } else {
                    child.gp[4] += 8u; // Declared native void stdcall continuation.
                }
            };
            const auto run_finalizer = [&] {
                native_tu15_crt_lock_cleanup::finish_initialization_lock<Literal, Image>(state, [&](auto &child) {
                    calls.push_back({pc(0x32b0aeu), pc(0x32e3dfu), false});
                    if (stop == pc(0x32e3dfu)) throw Boundary{};
                    native_tu15_crt_lock_cleanup::initialization_lock<Literal, false, Image>(child, [&](auto &lock_state) {
                        calls.push_back({pc(0x32e3e1u), pc(0x330bdeu), false});
                        if (stop == pc(0x330bdeu)) throw Boundary{};
                        native_tu15_crt_exit::release_lock<Literal, Image>(lock_state, release);
                    });
                });
            };
#if defined(HALO2_CRT_LOCK_FINALIZER_INSTALLED)
            if (legacy && row.value("installed_finalizer", false)) {
                SourceDeathWorldSchedulerServices death;
                death.runtime.instruction = services.instruction;
                death.runtime.required_owner = [&](auto &bank, const auto &call, auto &incoming, const auto &) {
                    if (&bank != &memory || call.tail)
                        throw std::runtime_error("Wrong installed fixed finalizer owner");
                    state.load(incoming);
                    release(state, call.target, call.instruction);
                    static_cast<SourcePhysicsContactRuntimeAbi &>(incoming) = state.save();
                };
                SourceUnitAnimationRuntimeAbi incoming{};
                static_cast<SourcePhysicsContactRuntimeAbi &>(incoming) = state.save();
                source_run_death_startup_1_1(memory, pc(0x32b0aeu), incoming,
                                             *incoming.floating_point, death, observer);
                state.load(incoming);
            } else {
                run_finalizer();
            }
#else
            run_finalizer();
#endif
        } else
#endif
#if defined(HALO2_CRT_FREE_LINKED_WORLD)
        if (row.value("linked_world", false)) {
            SourceDeathWorldSchedulerServices death;
            bool entered_startup_free = false;
            death.runtime.instruction = services.instruction;
            death.runtime.required_owner = [&](auto &, const auto &call, auto &nested, const auto &) {
                calls.push_back({call.instruction, call.target, call.tail});
                if (call.target == stop) throw Boundary{};
                throw std::runtime_error("Unbound linked DeathStartup child");
            };
            services.required_owner = [&](auto &bank, const auto &call, auto &incoming, const auto &observe) {
                calls.push_back({call.instruction, call.target, call.tail});
                if (!call.tail || !source_death_startup_owns_entry_1_1(call.target) || call.target != 0x32b221u)
                    throw std::runtime_error("Fixed World did not tail-enter public DeathStartup free");
                entered_startup_free = true;
                const auto sp = incoming.gp[4];
                if (memory.get(sp) != 0x27db6eu) throw std::runtime_error("Fixed World lost original free return word");
                SourceUnitAnimationRuntimeAbi nested{};
                static_cast<SourcePhysicsContactRuntimeAbi &>(nested) = incoming;
                try {
                    source_run_death_startup_1_1(bank, call.target, nested, *incoming.floating_point, death, observe);
                } catch (...) {
                    incoming = nested;
                    throw;
                }
                incoming = nested;
            };
            auto world = abi;
            try {
                source_run_physics_world_runtime(memory, 0x27db30u, world, Image, *world.floating_point, services, observer);
            } catch (...) {
                state.load(world);
                if (!entered_startup_free) throw std::runtime_error("Required DeathStartup free did not run");
                throw;
            }
            state.load(world);
            if (entered_startup_free) throw std::runtime_error("Free ran for a nondeleting original caller");
        } else
#endif
        if (cleanup) native_tu15_crt_lock_cleanup::release_dynamic_locks<Literal, Image>(state,
            [&](WorldState &child, Word target, Word site, bool tail) {
                if (tail || target != pc(0x32ed91u) || site != pc(0x330bc8u))
                    throw std::runtime_error("Wrong CRT cleanup free call");
                route(child, target, site);
            });
        else if (standalone) free(state);
        else native_tu15_crt_exit::tail_free_crt_block<Literal, Image>(state,
            [&](WorldState &child, Word target, Word site, bool tail) {
                if (tail_only) calls.push_back({site, target, tail});
                if (!tail || target != pc(0x32ed91u)) throw std::runtime_error("Wrong CRT free tail route");
                if (target == stop) throw Boundary{};
                free(child);
            });
    } catch (const Boundary &) {
        interrupted = true;
    }
    if (interrupted != (stop != row.at("return_address"))) throw std::runtime_error("Wrong CRT free stop");

    const auto after = state.save();
    Json banks = Json::array(), x87 = Json::array(), xmm = Json::array();
    for (const auto &bank : row.at("initial_banks")) {
        const auto address = bank.at("address").get<Word>();
        std::vector<std::byte> bytes(bank.at("hex").get_ref<const std::string &>().size() / 2u);
        memory.read(address, bytes);
        banks.push_back({{"address", address}, {"hex", encode(bytes)}});
    }
    for (unsigned lane = 0; lane < after.x87_depth; ++lane)
        x87.push_back(encode(std::as_bytes(std::span(&after.x87[lane], 1)).first(10)));
    for (const auto &lane : after.xmm) {
        std::array<std::byte, 16> bytes{};
        std::memcpy(bytes.data(), lane.data(), bytes.size());
        std::reverse(bytes.begin(), bytes.end());
        xmm.push_back(encode(bytes));
    }
    Json result = {{"gp", after.gp}, {"eflags", after.eflags}, {"mxcsr", after.floating_point->mxcsr},
            {"x87_control_word", after.floating_point->x87_control_word}, {"x87_status", after.x87_status},
            {"x87_tag", (1u << ((8u-after.x87_depth)*2u))-1u}, {"x87_values", x87}, {"xmm", xmm},
            {"calls", calls}, {"instructions", instructions}, {"writes", writes}, {"final_banks", banks}};
#if defined(HALO2_CRT_LOCK_FINALIZER_FIXTURE)
    if (finalizer) {
        result["lock_writes"] = lock_writes;
        result["wakes"] = wakes;
    }
#endif
    return result;
}

template<SourcePhysicsContactImage Image>
void append(Json &output, const Json &row) {
    output.push_back({run<false, Image>(row), run<true, Image>(row)});
}
} // namespace

int main(int argc, char **argv) try {
    if (argc != 3 && argc != 4) throw std::runtime_error("Supply CRT image and fixture");
    std::ifstream input(argv[2]);
    Json output = Json::array();
    for (const auto &row : Json::parse(input)) {
        if (std::string_view(argv[1]) == "tu15") append<SourcePhysicsContactImage::TitleUpdate15>(output, row);
        else if (std::string_view(argv[1]) == "mappack11") append<SourcePhysicsContactImage::MapPack11>(output, row);
        else throw std::runtime_error("Unknown CRT image");
    }
    if (argc == 4) {
        std::ofstream destination(argv[3]);
        destination << output.dump() << '\n';
        if (!destination) throw std::runtime_error("Could not publish CRT fixture results");
    } else {
        std::cout << output.dump() << '\n';
    }
    return 0;
} catch (const std::exception &error) {
    std::cerr << error.what() << '\n';
    return 1;
}
