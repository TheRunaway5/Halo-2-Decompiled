#include "native_tu15_frame_misc_harness.hpp"
#include "physics/vehicles/native_tu15_vehicle_contact_force_20f631.hpp"
#include <nlohmann/json.hpp>

namespace force = halo2::native_vehicle_contact_force_20f631_detail;
namespace original {
using halo2::SourcePhysicsContactImage;
using namespace halo2::physics_vehicle_motion_detail;
using frame_misc_harness::sign_extend;
#include "vehicle_contact_force_original.inc"
}

namespace {
using namespace frame_misc_harness;
using force::MotionState;
using Abi = SourcePhysicsContactRuntimeAbi;

constexpr std::array entries{force::first_sites[0],force::second_sites[0],force::append_sites[0],
                            force::skipped_sites[0],force::output_sites[0]};

std::span<const std::uint32_t> sites_for(std::uint32_t entry) {
    using namespace force;
    switch (entry) {
    case first_sites[0]: return first_sites;
    case second_sites[0]: return second_sites;
    case append_sites[0]: return append_sites;
    case skipped_sites[0]: return skipped_sites;
    default: return output_sites;
    }
}

Case fixture(std::mt19937 &random, unsigned i, bool hardware) {
    Case input;
    auto &memory = input.memory;
    const auto entry=entries[i/8u%entries.size()];
    const auto mode=i%8u;
    const auto stack=(i&32u ? 0x62001002u : 0x62000400u)+(i&3u);
    constexpr std::uint32_t wheel=0x64000100u;
    constexpr std::array counts{0u,1u,2u,2u,2u,32u,0xffffffffu,0u};
    random_abi(random,input,stack);
    input.policy=entry;
    input.abi.gp[0]=mode==7u?0xffffffffu:7u;
    input.abi.gp[7]=mode==6u?stack+0xd2u:wheel;
    for (unsigned n=1;n<=8u;++n) memory.put(stack-4u*n,random());
    for (auto offset:{0x154u,0x1cu,0x30u,0x5a0u,0x54u}) memory.put(stack+offset,random());
    memory.put(stack+0x2cu,counts[mode]);
    for (unsigned n=0;n<=32;++n) memory.put(stack+0x15cu+n*4u,0x0bad0000u+n);
    if (mode>=1u && mode<=3u) memory.put(stack+0x15cu+4u*(mode==2u),7u);
    if (mode==3u) memory.put(stack+0x15cu,4u);
    memory.put(input.abi.gp[7]+0x82u,mode==1u,1);
    memory.put(input.abi.gp[7]+0x83u,mode==2u,1);
    if (hardware) {
        input.abi.x87_depth=0;
        input.abi.x87_status=0;
        input.abi.floating_point=SourcePhysicsFactoryFloatingPoint{0x27fu,0x1f80u|((i&3u)<<13u)};
    }
    return input;
}

bool same_registers(const Abi &a, const Abi &b) {
    return same_abi(a, b) && a.fs_base == b.fs_base && a.floating_point->mxcsr == b.floating_point->mxcsr;
}

struct Access {
    char kind;
    std::uint32_t pc, address;
    std::size_t width;
    Abi before;
    bool operator==(const Access &other) const {
        return kind == other.kind && pc == other.pc && address == other.address && width == other.width &&
            same_registers(before, other.before);
    }
};

struct Provider : Memory {
    mutable std::vector<Access> accesses;
    std::function<Access(char, std::uint32_t, std::size_t)> snapshot;
    std::function<void()> enable_trace;
    unsigned fault{}, transition{};
    bool hardware{};

    explicit Provider(const Memory &input, unsigned reject = 0, unsigned enable = 0)
        : Memory(input.clone()), fault(reject), transition(enable) {}

    void visit(char kind, std::uint32_t address, std::size_t width) const {
        accesses.push_back(snapshot(kind, address, width));
        const auto counter = unsigned(accesses.size());
        if (!hardware) {
            _mm_setcsr(0x1f80u | ((counter & 3u) << 13u) | (counter & 0x3fu) | ((counter & 2u) ? 0x8040u : 0u));
            source_load_x87_exception_flags(std::uint16_t((counter * 7u) & 0x3fu));
        }
        if (counter == fault) throw std::runtime_error("Contact force provider rejection");
        if (counter == transition) enable_trace();
    }

    void read(std::uint32_t address, std::span<std::byte> out) const override {
        visit('r', address, out.size());
        Memory::read(address, out);
    }
    void write(std::uint32_t address, std::span<const std::byte> in) override {
        visit('w', address, in.size());
        Memory::write(address, in);
    }
};

enum class Policy { quiet, cursor, remap, silent_remap, trace, bad_map, disc, hardware };

struct Result {
    Abi abi;
    std::uint32_t cursor{}, continuation{};
    std::string fault;
    std::vector<std::uint32_t> trace;
    std::vector<SourcePhysicsContactRecordStore> stores;
};

Result execute(Provider &memory, const Case &input, Policy policy, bool reference) {
    using namespace force;
    Result result;
    const bool silent = policy == Policy::silent_remap;
    const bool remapped = policy == Policy::remap || policy == Policy::bad_map || silent;
    bool tracing = policy == Policy::trace;
    SourcePhysicsContactRuntimeServices services, source;
    auto &publisher = remapped ? source : services;
    const auto track = [&](auto pc) {
        result.cursor = pc;
        if (tracing) result.trace.push_back(pc);
    };
    constexpr std::array service_sites{0x38846eu, 0x21f590u, 0x33b595u};
    if (policy != Policy::quiet) {
        publisher.instruction = track;
        publisher.instruction_cursor = {&result.cursor, &tracing, nullptr, service_sites, std::this_thread::get_id(),
            &publisher.instruction.target_type(), true, true};
        if (silent) publisher.instruction = {};
    }
    std::vector<PhysicsInstructionRemapTu15::Binding> mapping;
    if (remapped) {
        for (auto pc : sites_for(input.policy)) mapping.push_back({pc, pc + image_delta});
        if (policy == Policy::bad_map) ++mapping[mapping.size() / 2u].value;
        services.instruction = PhysicsInstructionRemapTu15{&source, mapping};
    }
    SourcePhysicsContactRecordObserver observe;
    if (policy != Policy::quiet && !silent) observe = [&](const auto &event) {
        result.stores.push_back(event);
        memory.visit('o', event.address, event.written.size());
    };
    memory.hardware = policy == Policy::hardware;
    FpScope scope(*input.abi.floating_point);
    MotionState state{memory, observe, services, policy == Policy::disc ?
        SourcePhysicsContactImage::MapPack11 : SourcePhysicsContactImage::TitleUpdate15};
    state.load(input.abi);
    memory.snapshot = [&](auto kind, auto address, auto width) {
        return Access{kind, result.cursor, address, width, state.save()};
    };
    memory.enable_trace = [&] {
        tracing = true;
        if (silent) publisher.instruction = track;
    };
    try {
        if (memory.hardware) result.continuation = bridge(state, input.policy);
        else if (reference) result.continuation = original::retained(state, input.policy);
        else result.continuation = original::selected(state, input.policy);
    } catch (const std::exception &error) {
        result.fault = error.what();
    }
    result.abi = state.save();
    return result;
}

unsigned compare(const Case &input, Policy policy, unsigned fault = 0, unsigned transition = 0) {
    Provider reference(input.memory, fault, transition), native(input.memory, fault, transition);
    const auto expected = execute(reference, input, policy, true);
    const auto actual = execute(native, input, policy, false);
    if (!same_registers(expected.abi, actual.abi) || expected.continuation != actual.continuation ||
        expected.fault != actual.fault || actual.fault.empty() != (fault == 0) || expected.cursor != actual.cursor ||
        expected.trace != actual.trace || expected.stores != actual.stores || reference.accesses != native.accesses ||
        !reference.same(native)) {
        std::fprintf(stderr, "Contact force entry %x policy %u fault %u trace %u owner %x/%x IO %zu/%zu messages '%s' / '%s'\n",
            input.policy, unsigned(policy), fault, transition, expected.continuation, actual.continuation,
            reference.accesses.size(), native.accesses.size(), expected.fault.c_str(), actual.fault.c_str());
        throw std::runtime_error("Contact force differs from retained original state");
    }
    return unsigned(native.accesses.size());
}

nlohmann::json hardware_fixture(unsigned count) {
    using Json = nlohmann::json;
    using namespace force;
    const auto hex = [](std::span<const std::byte> bytes) {
        constexpr char digits[] = "0123456789abcdef";
        std::string result;
        result.reserve(bytes.size() * 2u);
        for (auto byte : bytes) {
            const auto bits = std::to_integer<unsigned>(byte);
            result.push_back(digits[bits >> 4u]);
            result.push_back(digits[bits & 15u]);
        }
        return result;
    };
    const auto banks = [&](const Memory &memory) {
        auto result = Json::array();
        for (const auto &[page, bytes] : memory.pages) result.push_back({{"address", page << 12u}, {"hex", hex(*bytes)}});
        return result;
    };
    const auto abi = [](const Abi &value) {
        if (value.x87_depth || value.active_mmx) throw std::runtime_error("Contact fixture expects an empty x87 stack");
        return Json{{"gp", value.gp}, {"eflags", value.eflags}, {"xmm_words", value.xmm},
            {"fs_base", value.fs_base}, {"mxcsr", value.floating_point->mxcsr}, {"x87_values", Json::array()},
            {"x87_control_word", value.floating_point->x87_control_word}, {"x87_status", value.x87_status}, {"x87_tag", 0xffffu}};
    };
    std::mt19937 random(0x20f631u);
    Json cases = Json::array();
    for (unsigned i = 0; i < count; ++i) {
        const auto input = fixture(random, i, true);
        Provider memory(input.memory);
        const auto result = execute(memory, input, Policy::hardware, false);
        if (!result.continuation || !result.fault.empty()) throw std::runtime_error("Contact hardware fixture did not complete natively");
        auto writes = Json::array();
        for (const auto &event : result.stores) writes.push_back({{"instruction", event.instruction + image_delta},
            {"address", event.address}, {"before", hex(event.before)}, {"written", hex(event.written)}});
        cases.push_back({{"id", i}, {"entry", input.policy + image_delta}, {"exit_entry", result.continuation + image_delta},
            {"return_address", 0x100f000u}, {"initial_banks", banks(input.memory)}, {"final_banks", banks(memory)},
            {"entry_abi", abi(input.abi)}, {"exit", abi(result.abi)}, {"native_writes", writes}});
    }
    return cases;
}
}

int main(int argc, char **argv) try {
    if (argc != 3) return 2;
    const auto count = std::stoul(argv[1]);
    if (std::string_view(argv[2]) == "hardware") {
        std::puts(hardware_fixture(count).dump().c_str());
        return 0;
    }
    std::mt19937 random(0x20f631u);
    unsigned compared{}, prefixes{};
    for (unsigned i = 0; i < count; ++i) {
        const auto input = fixture(random, i, false);
        for (auto policy : {Policy::quiet, Policy::cursor, Policy::remap, Policy::silent_remap}) {
            compare(input, policy);
            ++compared;
        }
    }
    for (unsigned i = 0; i < 40; ++i) {
        const auto input = fixture(random, i, false);
        for (auto policy : {Policy::cursor, Policy::remap, Policy::silent_remap}) {
            const auto accesses = compare(input, policy);
            ++compared;
            for (unsigned n = 1; n <= accesses; ++n) {
                compare(input, policy, n);
                compare(input, policy, 0, n);
                ++prefixes;
                compared += 2;
            }
        }
        for (auto policy : {Policy::trace, Policy::bad_map, Policy::disc}) {
            compare(input, policy);
            ++compared;
        }
    }
    std::printf("{\"cases\":%u,\"provider_faults\":%u,\"trace_resumes\":%u}\n", compared, prefixes, prefixes);
    return 0;
} catch (const std::exception &error) {
    std::fprintf(stderr, "%s\n", error.what());
    return 1;
}
