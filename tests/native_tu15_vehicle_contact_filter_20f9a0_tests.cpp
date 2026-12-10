#include "native_tu15_frame_misc_harness.hpp"
#include "physics/vehicles/native_tu15_vehicle_contact_filter_20f9a0.hpp"
#include "physics/vehicles/native_tu15_vehicle_explicit_calls.hpp"
#include <nlohmann/json.hpp>

namespace filter = halo2::native_vehicle_contact_filter_20f9a0_detail;
namespace original {
using halo2::SourcePhysicsContactImage;
using namespace halo2::physics_vehicle_motion_detail;
using frame_misc_harness::sign_extend;
static void dispatch(MotionState &s,std::uint32_t target,std::uint32_t site,bool tail) {
    s.required(site,target,tail);
}
#include "vehicle_contact_filter_original.inc"
}

namespace {
using namespace frame_misc_harness;
using filter::MotionState;
using Abi = SourcePhysicsContactRuntimeAbi;
constexpr auto match_site = filter::apply_match;
constexpr auto match_return = filter::resume_sites[0];
constexpr std::uint32_t match_child = 0x230eb0u, legacy_match_child = 0x22c5b0u;
constexpr std::array match_sites{match_site};

constexpr std::array entries{filter::setup_sites[0],filter::advance_sites[0],filter::scan_sites[0],
                            filter::scan_candidate,filter::resume_sites[0]};

std::span<const std::uint32_t> sites_for(std::uint32_t entry) {
    using namespace filter;
    switch (entry) {
    case setup_sites[0]: return setup_sites;
    case advance_sites[0]: return advance_sites;
    case resume_sites[0]: return resume_sites;
    case match_site: return match_sites;
    default: return scan_sites;
    }
}

Case fixture(std::mt19937 &random, unsigned i, bool hardware) {
    Case input;
    auto &memory = input.memory;
    const auto entry = entries[i / 12u % entries.size()];
    const auto mode = i % 12u;
    const auto stack_base = !(i & 32u) ? 0x62000400u : hardware ? 0x62001022u : 0x62000fd2u;
    const auto stack = stack_base + (i & 3u);
    constexpr std::uint32_t list = 0x63000200u, tag = 2u, group = list + 64u * tag;
    constexpr std::uint32_t shape_table = 0x64000200u, active_shape = 0x65000200u;
    constexpr std::uint32_t descriptor = 0x902f0007u;
    constexpr auto shape = [](std::uint32_t index) { return shape_table + 0xa0u * index; };
    constexpr std::array setup_counts{0u, 0xffffffffu, 1u, 0x7fffffffu, 0x80000000u};
    constexpr std::array advance_values{0u, 0xffffffffu, 1u, 0x7fffffffu, 0x80000000u};
    random_abi(random, input, stack);
    input.policy = entry;
    input.abi.gp[0] = list;
    input.abi.gp[1] = mode == 1u ? 0xffffffffu : descriptor;
    input.abi.gp[2] = descriptor;
    input.abi.gp[3] = mode == 11u ? 1u : 0u;
    input.abi.gp[5] = tag;
    input.abi.gp[6] = shape_table;
    input.abi.gp[7] = active_shape;
    const unsigned outer_count = mode >= 8u ? 3u : 1u;
    memory.put(stack + 0x2cu, entry == filter::setup_sites[0] ? setup_counts[mode % 5u] : outer_count);
    memory.put(stack + 0x13u, mode == 10u, 1);
    memory.put(stack + 0x28u, random());
    memory.put(stack + 0x30u, input.abi.gp[1]);
    memory.put(stack + 0x38u, advance_values[mode % 5u]);
    memory.put(stack + 0x3cu, input.abi.gp[3]);
    memory.put(stack + 0x40u, descriptor);
    memory.put(stack + 0x98u, list);
    const unsigned matching_index = mode == 9u ? 2u : input.abi.gp[3];
    for (unsigned n = 0; n < outer_count; ++n)
        memory.put(stack + 0x15cu + 4u*n, n == matching_index && mode != 10u
            ? descriptor : descriptor + n + 1u);
    memory.put(group + 2u, mode == 2u ? 0xffffu : mode >= 7u ? 2u : 1u, 2);
    memory.put(group + 4u, 0xb9420003u);
    memory.put(group + 8u, 0xbc300004u);
    memory.put(shape(3u) + 0xdu, mode == 3u || mode == 7u ? 0xffu : 1u, 1);
    memory.put(shape(3u) + 0xeu, mode == 4u, 1);
    memory.put(shape(3u) + 0x2cu, mode == 5u ? 0x1279u : 0x1234u, 2);
    memory.put(shape(3u) + 0x2eu, mode == 6u ? 0x3879u : 0x3838u, 2);
    memory.put(shape(4u) + 0xdu, 1u, 1);
    memory.put(shape(4u) + 0xeu, mode == 8u, 1);
    memory.put(shape(4u) + 0x2cu, 0x1234u, 2);
    memory.put(shape(4u) + 0x2eu, 0x3838u, 2);
    memory.put(active_shape + 0x2cu, 0x1234u, 2);
    memory.put(active_shape + 0x2eu, 0x3838u, 2);
    if (hardware) {
        input.abi.x87_depth = 0;
        input.abi.x87_status = 0;
        input.abi.floating_point = SourcePhysicsFactoryFloatingPoint{0x27fu, 0x1f80u | ((i & 3u) << 13u)};
    }
    return input;
}

Case match_fixture(std::mt19937 &random,unsigned i,bool hardware) {
    auto input = fixture(random,i,hardware);
    input.policy = match_site;
    input.memory.put(input.abi.gp[4]-4u,random());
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
        if (counter == fault) throw std::runtime_error("Vehicle contact filter provider rejection");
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
    std::optional<Abi> child;
    std::uint32_t cursor{}, continuation{};
    std::string fault;
    std::vector<std::uint32_t> trace;
    std::vector<SourcePhysicsContactRecordStore> stores;
};

Result execute(Provider &memory, const Case &input, Policy policy, bool reference, bool reject_child = false) {
    using namespace filter;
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
    services.required_owner = [&](auto &,const auto &edge,Abi &frame,const auto &) {
        const auto sp = input.abi.gp[4]-4u;
        const bool legacy = policy==Policy::disc;
        if (result.child || input.policy!=match_site || edge.instruction!=match_site || edge.tail ||
            edge.target!=(legacy ? legacy_match_child : match_child) || frame.gp[4]!=sp ||
            memory.get(sp)!=(legacy ? match_return : match_return+image_delta))
            throw std::logic_error("Vehicle match child route or return frame changed");
        result.child = frame;
        if (policy==Policy::hardware) throw std::runtime_error("Vehicle match child entry captured");
        frame.gp[0]^=0x659fa7c3u;
        if (reject_child) throw std::runtime_error("Vehicle match child rejected after publishing ABI");
        frame.gp[4]+=4u;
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
        if (memory.hardware && input.policy!=match_site) result.continuation = bridge(state,input.policy);
        else if (reference) result.continuation = original::retained(state, input.policy);
        else result.continuation = original::selected(state, input.policy);
    } catch (const std::exception &error) {
        result.fault = error.what();
    }
    result.abi = state.save();
    return result;
}

unsigned compare(const Case &input, Policy policy, unsigned fault = 0, unsigned transition = 0,
                 bool reject_child = false) {
    Provider reference(input.memory, fault, transition), native(input.memory, fault, transition);
    const auto expected = execute(reference,input,policy,true,reject_child);
    const auto actual = execute(native,input,policy,false,reject_child);
    if (!same_registers(expected.abi, actual.abi) || expected.continuation != actual.continuation ||
        expected.fault != actual.fault || actual.fault.empty() != (!fault && !reject_child) || expected.cursor != actual.cursor ||
        expected.child.has_value() != actual.child.has_value() ||
        (expected.child && !same_registers(*expected.child,*actual.child)) ||
        expected.trace != actual.trace || expected.stores != actual.stores || reference.accesses != native.accesses ||
        !reference.same(native)) {
        std::fprintf(stderr, "Vehicle contact filter entry %x policy %u fault %u trace %u owner %x/%x IO %zu/%zu messages '%s' / '%s'\n",
            input.policy, unsigned(policy), fault, transition, expected.continuation, actual.continuation,
            reference.accesses.size(), native.accesses.size(), expected.fault.c_str(), actual.fault.c_str());
        throw std::runtime_error("Vehicle contact filter differs from retained original state");
    }
    if (input.policy==match_site) {
        const auto stack = input.abi.gp[4];
        const bool committed = fault==3 || reject_child;
        if (actual.child.has_value()!=!fault || actual.abi.gp[4]!=(committed ? stack-4u : stack) ||
            (!fault && actual.abi.gp[0]!=(input.abi.gp[0]^0x659fa7c3u)))
            throw std::runtime_error("Vehicle match call published a different parent/child fault boundary");
    }
    return unsigned(native.accesses.size());
}

nlohmann::json hardware_fixture(unsigned count) {
    using Json = nlohmann::json;
    using namespace filter;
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
    std::mt19937 random(0x20f9a0u);
    Json cases = Json::array();
    for (unsigned i = 0; i < count+48u; ++i) {
        const bool call = i>=count;
        const auto mode = call ? (i-count)%4u : 0u;
        const auto input = call ? match_fixture(random,i-count,true) : fixture(random,i,true);
        Provider memory(input.memory,mode);
        const auto result = execute(memory, input, Policy::hardware, false);
        if (call) {
            const auto expected = mode ? "Vehicle contact filter provider rejection" : "Vehicle match child entry captured";
            if (result.fault!=expected || result.child.has_value()!=(mode==0u))
                throw std::runtime_error("Contact match hardware fixture missed the call boundary");
        } else if (!result.continuation || !result.fault.empty())
            throw std::runtime_error("Contact hardware fixture did not complete natively");
        const auto end = !call ? result.continuation+image_delta : mode==1 || mode==2 ? match_site+image_delta : match_child;
        auto writes = Json::array();
        for (const auto &event : result.stores) writes.push_back({{"instruction", event.instruction + image_delta},
            {"address", event.address}, {"before", hex(event.before)}, {"written", hex(event.written)}});
        cases.push_back({{"id", i}, {"entry", input.policy + image_delta}, {"exit_entry", end}, {"mode",mode},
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
    std::mt19937 random(0x20f9a0u);
    unsigned compared{}, prefixes{};
    for (unsigned i = 0; i < count; ++i) {
        const auto input = fixture(random, i, false);
        for (auto policy : {Policy::quiet, Policy::cursor, Policy::remap, Policy::silent_remap}) {
            compare(input, policy);
            ++compared;
        }
    }
    for (unsigned i = 0; i < 60; ++i) {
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
    unsigned calls{}, call_faults{}, call_transitions{};
    for (unsigned i=0;i<12;++i) {
        const auto input = match_fixture(random,i,false);
        for (auto policy : {Policy::quiet,Policy::cursor,Policy::remap,Policy::silent_remap,
                            Policy::trace,Policy::bad_map,Policy::disc}) {
            compare(input,policy);
            compare(input,policy,0,0,true);
            calls+=2;
            ++call_faults;
        }
        for (auto policy : {Policy::cursor,Policy::remap}) {
            for (unsigned event=1;event<=3;++event) {
                compare(input,policy,event);
                compare(input,policy,0,event);
                calls+=2;
                ++call_faults;
                ++call_transitions;
            }
        }
    }
    std::printf("{\"cases\":%u,\"provider_faults\":%u,\"trace_resumes\":%u,\"call_cases\":%u,"
                "\"call_faults\":%u,\"call_trace_activations\":%u}\n",
                compared,prefixes,prefixes,calls,call_faults,call_transitions);
    return 0;
} catch (const std::exception &error) {
    std::fprintf(stderr, "%s\n", error.what());
    return 1;
}
