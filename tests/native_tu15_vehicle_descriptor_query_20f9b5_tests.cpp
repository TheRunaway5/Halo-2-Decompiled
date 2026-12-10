#include "native_tu15_frame_misc_harness.hpp"
#include "physics/vehicles/native_tu15_vehicle_descriptor_query_20f9b5.hpp"
#include <nlohmann/json.hpp>

namespace query = halo2::native_vehicle_descriptor_query_20f9b5_detail;
namespace original {
using halo2::SourcePhysicsContactImage;
using namespace halo2::physics_vehicle_motion_detail;
using frame_misc_harness::sign_extend;
#include "vehicle_descriptor_query_original.inc"
}

namespace {
using namespace frame_misc_harness;
using query::MotionState;
using Abi = SourcePhysicsContactRuntimeAbi;
constexpr std::uint32_t descriptor = 0x64000300u;
constexpr std::array pushes{0x20b0f0u,0x20b0f5u,0x20b0f6u,0x20b0f7u};
constexpr std::array after_push{0x20b0f1u,0x20b0f6u,0x20b0f7u,query::query_call};

Case fixture(std::mt19937 &random, unsigned i, bool hardware) {
    Case input;
    const auto mode = i % 12u;
    const bool recheck = i / 12u % 2u;
    const auto stack = (hardware ? 0x62000400u : 0x62001002u) + (i & 3u);
    constexpr std::array counts{0u, 0xffffu, 0x8000u, 2u, 0x7fffu, 1u, 1u, 1u, 1u, 1u, 1u, 1u};
    constexpr std::array types{1u, 1u, 1u, 1u, 1u, 0x80u, 0xffu, 0u, 2u, 0x7fu, 1u, 1u};
    random_abi(random,input,stack);
    input.policy = recheck ? query::recheck : query::count_gate;
    input.abi.gp[7] = descriptor;
    input.memory.put(descriptor+8u,counts[mode],2);
    input.memory.put(descriptor+0x10u,types[mode],1);
    input.memory.put(stack+0x40u,random());
    for (unsigned n=1;n<=4;++n) input.memory.put(stack-4u*n,random());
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
    std::uint32_t boundary_pc{};
    bool after_commit{}, change_count{};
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
        if (change_count && counter==2u && address==descriptor+8u)
            const_cast<Provider*>(this)->put(address,2u,2);
        if (counter==fault || (boundary_pc && accesses.back().pc==boundary_pc && kind==(after_commit ? 'o' : 'w')))
            throw std::runtime_error("Vehicle descriptor query provider rejection");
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
    using namespace query;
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
        for (auto pc : sites) mapping.push_back({pc, pc + image_delta});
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
        if (memory.hardware) result.continuation = bridge(state,input.policy);
        else if (reference) result.continuation = original::retained(state, input.policy);
        else result.continuation = original::selected(state, input.policy);
    } catch (const std::exception &error) {
        result.fault = error.what();
    }
    result.abi = state.save();
    return result;
}

unsigned compare(const Case &input, Policy policy, unsigned fault = 0, unsigned transition = 0,
                 bool change_count = false) {
    Provider reference(input.memory,fault,transition), native(input.memory,fault,transition);
    native.change_count = reference.change_count = change_count;
    const auto expected = execute(reference,input,policy,true);
    const auto actual = execute(native,input,policy,false);
    if (!same_registers(expected.abi,actual.abi) || expected.continuation!=actual.continuation ||
        expected.fault!=actual.fault || actual.fault.empty()!=(fault==0) || expected.cursor!=actual.cursor ||
        expected.trace!=actual.trace || expected.stores!=actual.stores || reference.accesses!=native.accesses ||
        !reference.same(native)) {
        std::fprintf(stderr,"Descriptor query entry %x policy %u fault %u trace %u expected %x native %x\n",
            input.policy,unsigned(policy),fault,transition,expected.continuation,actual.continuation);
        throw std::runtime_error("Vehicle descriptor query differs from retained original state");
    }
    if (change_count && actual.continuation!=query::retire_candidate)
        throw std::runtime_error("Vehicle descriptor query reused the earlier count read");
    return unsigned(native.accesses.size());
}

nlohmann::json hardware_fixture(unsigned count) {
    using Json = nlohmann::json;
    using namespace query;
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
    std::mt19937 random(0x20f9b5u);
    Json cases = Json::array();
    for (unsigned i=0;i<count+16u;++i) {
        const bool fault = i>=count;
        const auto mode = fault ? i-count : 0u;
        const auto input = fixture(random,fault ? 10u+12u*(mode/8u) : i,true);
        Provider memory(input.memory);
        if (fault) {
            memory.boundary_pc=pushes[(mode/2u)%4u];
            memory.after_commit=(mode&1u)!=0;
        }
        const auto result=execute(memory,input,Policy::hardware,false);
        if (fault==result.fault.empty() || (!fault && !result.continuation))
            throw std::runtime_error("Descriptor query physical fixture missed its boundary");
        const auto end=!fault ? result.continuation : memory.after_commit ? after_push[(mode/2u)%4u] : memory.boundary_pc;
        auto writes=Json::array();
        for (const auto &event : result.stores) writes.push_back({{"instruction",event.instruction+image_delta},
            {"address",event.address},{"before",hex(event.before)},{"written",hex(event.written)}});
        cases.push_back({{"id",i},{"entry",input.policy+image_delta},{"exit_entry",end+image_delta},
            {"return_address",0x100f000u},{"mode",mode},{"fault_prefix",fault},
            {"initial_banks",banks(input.memory)},{"final_banks",banks(memory)},{"entry_abi",abi(input.abi)},
            {"exit",abi(result.abi)},{"native_writes",writes}});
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
    std::mt19937 random(0x20f9b5u);
    unsigned compared{}, prefixes{};
    for (unsigned i=0;i<count;++i) {
        const auto input=fixture(random,i,false);
        for (auto policy : {Policy::quiet,Policy::cursor,Policy::remap,Policy::silent_remap,
                            Policy::trace,Policy::bad_map,Policy::disc}) {
            compare(input,policy);
            ++compared;
        }
    }
    for (unsigned i=0;i<24;++i) {
        const auto input=fixture(random,i,false);
        for (auto policy : {Policy::cursor,Policy::remap,Policy::silent_remap}) {
            const auto accesses=compare(input,policy);
            ++compared;
            for (unsigned n=1;n<=accesses;++n) {
                compare(input,policy,n);
                compare(input,policy,0,n);
                ++prefixes;
                compared+=2;
            }
        }
    }
    for (auto policy : {Policy::cursor,Policy::remap,Policy::silent_remap}) {
        compare(fixture(random,10u,false),policy,0,0,true);
        ++compared;
    }
    std::printf("{\"cases\":%u,\"provider_faults\":%u,\"trace_resumes\":%u,\"fresh_count_cases\":3}\n",
                compared,prefixes,prefixes);
    return 0;
} catch (const std::exception &error) {
    std::fprintf(stderr, "%s\n", error.what());
    return 1;
}
