#include "native_tu15_frame_misc_harness.hpp"
#include "physics/runtime/native_tu15_stack_probe_observed.hpp"

#include <fstream>
#include <iostream>
#include <nlohmann/json.hpp>

#if defined(HALO2_STACK_PROBE_TEST_VEHICLE_PUBLIC)
#include "halo2/physics_vehicle_runtime.hpp"
#endif
#if defined(HALO2_TEST_VIRTUAL_ALLOC_OBSERVED)
#include "rendering/renderer/native_tu15_virtual_alloc_observed.hpp"
#endif

#if defined(HALO2_STACK_PROBE_TEST_BOUND_COPIES)
#include "stack_probe_observed_copies.inc"
#endif

#if defined(HALO2_TEST_CRT_POW_PUBLIC)
#include "halo2/physics_live_support_tu15.hpp"
#include "halo2/source_ai_frame_tu15.hpp"
#include "halo2/source_campaign_dof_recipe_tu15.hpp"
#include "halo2/source_campaign_ai_actor_behavior_tu15.hpp"
#endif

namespace {
using namespace frame_misc_harness;
using Json = nlohmann::json;
using Word = std::uint32_t;

struct Interrupted {};
struct AccessFault {};

struct TestMemory : Memory {
    Word blocked_read{}, blocked_write{};
    void read(Word address, std::span<std::byte> out) const override {
        if (address == blocked_read
#if defined(HALO2_TEST_VIRTUAL_ALLOC_OBSERVED)
            || address == blocked_write
#endif
        ) throw AccessFault{};
        Memory::read(address, out);
    }
    void write(Word address, std::span<const std::byte> in) override {
        if (address == blocked_write) throw AccessFault{};
        Memory::write(address, in);
    }
};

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
Json run(const Json &row, std::string_view provider) {
    const auto &initial = row.at("entry_abi");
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
    TestMemory memory;
    for (const auto &bank : row.at("initial_banks")) {
        auto address = bank.at("address").get<Word>();
        for (const auto byte : decode(bank.at("hex"))) memory.put(address++, std::to_integer<unsigned>(byte), 1);
    }
    const auto blocked_read = row.value("blocked_read", 0u);
    const auto blocked_write = row.value("blocked_write", 0u);
    const auto stop = row.at("exit_entry").get<Word>();
    const bool fault = blocked_read || blocked_write;
    const std::string mode = row.value("mode", "full");
    Word position = 0;
    const bool cursor_policy = mode == "cursor";
    Json instructions = Json::array(), writes = Json::array();
    SourcePhysicsWorldRuntimeServices services;
    SourcePhysicsContactRecordObserver observer;
    if (mode != "no-store-observer") observer = [&](const auto &event) {
        writes.push_back({{"instruction", event.instruction}, {"address", event.address},
                          {"before", encode(event.before)}, {"written", encode(event.written)}});
    };
    physics_step_detail::FpScope environment{*abi.floating_point};
    WorldState *live = nullptr;
    unsigned occurrence = 0;
    if (mode != "uncallbacked") services.instruction = [&](Word site) {
        position = site;
        if (!fault && site == stop) throw Interrupted{};
        instructions.push_back(site);
#if !defined(HALO2_TEST_WORLD_CONSTANT_QUERIES)
        if (row.contains("mutation") && site == row["mutation"]["site"] &&
            ++occurrence == row["mutation"].value("occurrence", 1u)) {
            const auto &mutation = row["mutation"];
            if (mutation.contains("gp")) {
                for (const auto &replacement : mutation.at("gp"))
                    live->gp.at(replacement.at(0).get<unsigned>()) = replacement.at(1);
            } else {
                live->gp.at(mutation["register"].get<unsigned>()) = mutation["value"];
            }
        }
#endif
    };
    constexpr std::array service_sites{0x38846eu, 0x21f590u, 0x33b595u};
    if (cursor_policy) {
        auto &cursor = services.instruction_cursor;
        cursor.position = &position;
        cursor.service_sites = service_sites;
        cursor.callback_type = &services.instruction.target_type();
        cursor.executor = std::this_thread::get_id();
        cursor.literal_service_sites = true;
        cursor.observation_only_stores = true;
    }
#if defined(HALO2_TEST_CRT_POW_PUBLIC)
    services.required_owner = [&](auto &bank, const auto &call, auto &packet, const auto &stores) {
        if (call.target == 0x3334f0u && call.instruction == 0x33206bu && !call.tail) {
            if (stop == call.target) {
                services.instruction(call.target);
                throw std::runtime_error("Expected CRT exception child stop");
            }
            halo2::source_run_campaign_ai_actor_behavior_tu15(
                bank, call.target, packet, *packet.floating_point, services, stores);
            return;
        }
        if (call.target == 0x32ece9u) {
            halo2::source_run_physics_live_support_tu15(
                bank, call.target, packet, *packet.floating_point, services, stores);
            return;
        }
        throw std::runtime_error("Unexpected CRT exception required owner");
    };
#endif
    WorldState state{memory, observer, services, Image};
    live = &state;
    state.load(abi);
    memory.blocked_read = blocked_read;
    memory.blocked_write = blocked_write;
    bool interrupted = false, faulted = false;
    try {
#if defined(HALO2_STACK_PROBE_TEST_VEHICLE_PUBLIC)
        halo2::source_run_physics_vehicle_runtime(memory, row.at("canonical_entry"), abi, Image,
                                                 *abi.floating_point, services, observer);
#elif defined(HALO2_TEST_WORLD_CONSTANT_QUERIES)
        const auto execute = row.value("selected_observations", false)
            ? halo2::source_run_physics_world_runtime_selected_observations
            : halo2::source_run_physics_world_runtime;
        execute(memory, row.at("canonical_entry"), abi, Image, *abi.floating_point, services, observer);
#elif defined(HALO2_TEST_CRT_POW_PUBLIC)
        const auto execute = provider == "campaign_dof_recipe" ? halo2::source_run_campaign_dof_recipe_tu15
            : provider == "physics_live_support" ? halo2::source_run_physics_live_support_tu15
            : halo2::source_run_ai_frame_tu15;
        execute(memory, row.at("canonical_entry"), abi, *abi.floating_point, services, observer);
#elif defined(HALO2_TEST_VIRTUAL_ALLOC_OBSERVED)
        const auto boundary = [&](WorldState &child, Word target, Word call_site, const char *reply) {
            services.instruction(target);
            const auto &result = row.at(reply);
            const auto stack = child.gp[4];
            if (call_site == 0x33b3bfu) {
                const auto base_out = r(memory, stack + 4u, 4);
                const auto size_out = r(memory, stack + 12u, 4);
                w(memory, observer, target, base_out, 4, result.at("base"));
                w(memory, observer, target, size_out, 4, result.at("size"));
            }
            child.gp[0] = result.at("eax");
            child.gp[1] = result.at("ecx");
            child.gp[2] = result.at("edx");
            child.flags.load(result.at("flags"));
            child.gp[4] = stack + (call_site == 0x33b3bfu ? 24u : 8u);
        };
        halo2::native_virtual_alloc_wrapper_detail::run_observed<Literal>(
            state, [&](WorldState &child, Word target, Word site) { boundary(child, target, site, "allocate"); },
            [&](WorldState &child) { boundary(child, 0x2dbc84u, 0x33b3cfu, "status"); });
#else
#if defined(HALO2_STACK_PROBE_TEST_VEHICLE)
        if (provider == "physics_vehicle_runtime") {
            if constexpr (Literal) physics_vehicle_runtime_literal::run_326af0(state);
            else physics_vehicle_runtime_raw::run_326af0(state);
        } else
#elif defined(HALO2_STACK_PROBE_TEST_BOUND_COPIES)
        if (provider == "ai_frame") {
            if constexpr (Literal) ai_frame_literal::run_32a660(state);
            else ai_frame_raw::run_32a660(state);
        } else if (provider == "player_departure") {
            if constexpr (Literal) player_departure_literal::run_32a660(state);
            else player_departure_raw::run_32a660(state);
        } else if (provider == "shadow_frame") {
            if constexpr (Literal) shadow_frame_literal::run_32a660(state);
            else shadow_frame_raw::run_32a660(state);
        } else
#endif
            native_stack_probe_detail::run_observed<Literal, Image>(state);
#endif
    } catch (const Interrupted &) {
        interrupted = true;
    } catch (const AccessFault &) {
        faulted = true;
    }
    if (faulted != fault || interrupted != (!fault && stop != row["return_address"]))
        throw std::runtime_error("Unexpected stack probe disposition");
    memory.blocked_read = memory.blocked_write = 0;
#if defined(HALO2_STACK_PROBE_TEST_VEHICLE_PUBLIC) || defined(HALO2_TEST_WORLD_CONSTANT_QUERIES) || defined(HALO2_TEST_CRT_POW_PUBLIC)
    const auto &after = abi;
#else
    const auto after = state.save();
#endif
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
    return {{"gp", after.gp}, {"eflags", after.eflags}, {"mxcsr", after.floating_point->mxcsr},
            {"x87_control_word", after.floating_point->x87_control_word}, {"x87_status", after.x87_status},
            {"x87_tag", (1u << ((8u-after.x87_depth)*2u))-1u}, {"x87_values", x87}, {"xmm", xmm},
            {"position", position}, {"instructions", instructions}, {"writes", writes}, {"final_banks", banks}};
}

template<SourcePhysicsContactImage Image>
void append(Json &output, const Json &row, std::string_view provider) {
#if defined(HALO2_STACK_PROBE_TEST_VEHICLE_PUBLIC) || defined(HALO2_TEST_WORLD_CONSTANT_QUERIES) || defined(HALO2_TEST_CRT_POW_PUBLIC)
    output.push_back(run<false, Image>(row, provider));
#else
    output.push_back({run<false, Image>(row, provider), run<true, Image>(row, provider)});
#endif
}
} // namespace

int main(int argc, char **argv) try {
    if (argc != 4) throw std::runtime_error("Supply stack probe image, provider and fixture");
    std::ifstream fixture(argv[3]);
    Json output = Json::array();
    for (const auto &row : Json::parse(fixture)) {
        if (std::string_view(argv[1]) == "tu15") append<SourcePhysicsContactImage::TitleUpdate15>(output, row, argv[2]);
        else if (std::string_view(argv[1]) == "mappack11") append<SourcePhysicsContactImage::MapPack11>(output, row, argv[2]);
        else throw std::runtime_error("Unrecognized stack probe source image");
    }
    std::cout << output.dump() << '\n';
    return 0;
} catch (const std::exception &error) {
    std::cerr << error.what() << '\n';
    return 1;
}
