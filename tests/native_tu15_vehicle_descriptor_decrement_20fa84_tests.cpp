#include "native_tu15_frame_misc_harness.hpp"
#include "physics/vehicles/native_tu15_vehicle_descriptor_decrement_20fa84.hpp"
#include <nlohmann/json.hpp>

namespace update = halo2::native_vehicle_descriptor_decrement_20fa84_detail;
namespace original {
using halo2::SourcePhysicsContactImage;
using namespace halo2::physics_vehicle_motion_detail;
using frame_misc_harness::sign_extend;
#include "vehicle_descriptor_decrement_original.inc"
}

namespace {
using namespace frame_misc_harness;
using update::MotionState;
using Abi = SourcePhysicsContactRuntimeAbi;
constexpr std::uint32_t descriptor=0x64000200u, stack=0x62000400u;
constexpr unsigned arithmetic_flags=0x8d5u;

Case fixture(std::mt19937 &random,unsigned i,bool hardware) {
    Case input;
    constexpr std::array counts{0u,1u,2u,3u,0x7fffu,0x8000u,0x8001u,0xffffu};
    random_abi(random,input,stack);
    input.policy=update::decrement;
    input.abi.gp[7]=descriptor;
    input.abi.eflags=(input.abi.eflags&~1u)|((i/8u)&1u);
    input.memory.put(descriptor+6u,0xa92fu,2);
    input.memory.put(descriptor+8u,counts[i%counts.size()],2);
    input.memory.put(descriptor+10u,0x06d3u,2);
    input.memory.put(stack,0x63000000u);
    input.memory.put(stack+4u,0u);
    input.memory.put(stack+8u,0u);
    if (hardware) {
        input.abi.x87_depth=i%3u;
        input.abi.x87[0]=1.25L;
        input.abi.x87[1]=-2.625L;
        input.abi.x87_status=std::uint16_t(((i&7u)<<11u)|(i&1u ? 0x200u : 0u));
        input.abi.floating_point=SourcePhysicsFactoryFloatingPoint{std::uint16_t(0x27fu|((i&3u)<<10u)),
                                                                 0x1f80u|((i&3u)<<13u)};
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
    char boundary_access{};
    bool replace_observed_word{};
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
        if (counter==fault || (boundary_pc && accesses.back().pc==boundary_pc && kind==boundary_access))
            throw std::runtime_error("Vehicle descriptor decrement provider rejection");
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
    using namespace update;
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
        memory.visit('o',event.address,event.written.size());
        if (memory.replace_observed_word) memory.put(event.address,0u,2);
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
        if (memory.hardware) result.continuation = bridge(state);
        else if (reference) result.continuation = original::retained(state);
        else result.continuation = original::selected(state);
    } catch (const std::exception &error) {
        result.fault = error.what();
    }
    result.abi = state.save();
    return result;
}

unsigned compare(const Case &input, Policy policy, unsigned fault = 0, unsigned transition = 0,
                 bool replace_observed_word = false) {
    Provider reference(input.memory,fault,transition), native(input.memory,fault,transition);
    native.replace_observed_word=reference.replace_observed_word=replace_observed_word;
    const auto expected = execute(reference,input,policy,true);
    const auto actual = execute(native,input,policy,false);
    if (!same_registers(expected.abi,actual.abi) || expected.continuation!=actual.continuation ||
        expected.fault!=actual.fault || actual.fault.empty()!=(fault==0) || expected.cursor!=actual.cursor ||
        expected.trace!=actual.trace || expected.stores!=actual.stores || reference.accesses!=native.accesses ||
        !reference.same(native)) {
        std::fprintf(stderr,"Descriptor decrement entry %x policy %u fault %u trace %u expected %x native %x\n",
            input.policy,unsigned(policy),fault,transition,expected.continuation,actual.continuation);
        throw std::runtime_error("Vehicle descriptor decrement differs from retained original state");
    }
    if (replace_observed_word && actual.continuation!=update::advance)
        throw std::runtime_error("Vehicle descriptor decrement reused the written value");
    return unsigned(native.accesses.size());
}

nlohmann::json hardware_fixture(unsigned count) {
    using Json = nlohmann::json;
    using namespace update;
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
    const auto abi = [&](const Abi &value) {
        auto extended=Json::array();
        for (unsigned n=0;n<value.x87_depth;++n)
            extended.push_back(hex(std::as_bytes(std::span(&value.x87[n],1)).first(10)));
        if (value.active_mmx) throw std::runtime_error("Descriptor fixture activated MMX");
        return Json{{"gp",value.gp},{"eflags",value.eflags&arithmetic_flags},{"xmm",value.xmm},
            {"fp",{value.floating_point->x87_control_word,value.x87_status,value.floating_point->mxcsr}},
            {"live_x87",extended}};
    };
    std::mt19937 random(0x20fa84u);
    Json cases=Json::array();
    for (unsigned i=0;i<count*5u;++i) {
        const auto mode=i%5u;
        const auto input=fixture(random,i/5u,true);
        Provider memory(input.memory);
        if (mode) {
            memory.boundary_pc=mode==4u ? reread : decrement;
            memory.boundary_access=mode==2u ? 'w' : mode==3u ? 'o' : 'r';
        }
        const auto result=execute(memory,input,Policy::hardware,false);
        if (bool(mode)==result.fault.empty() || (!mode && !result.continuation))
            throw std::runtime_error("Descriptor decrement physical fixture missed its fault boundary");
        auto writes=Json::array();
        for (const auto &event : result.stores) writes.push_back({{"instruction",event.instruction+image_delta},
            {"address",event.address},{"before",hex(event.before)},{"written",hex(event.written)}});
        cases.push_back({{"id",i},{"mode",mode},{"initial_banks",banks(input.memory)},{"final_banks",banks(memory)},
            {"entry_abi",abi(input.abi)},{"exit",abi(result.abi)},{"native_writes",writes},
            {"continuation",result.continuation ? result.continuation+image_delta : 0u},{"cursor",result.cursor+image_delta}});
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
    std::mt19937 random(0x20fa84u);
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
    for (auto policy : {Policy::cursor,Policy::remap}) {
        compare(fixture(random,2u,false),policy,0,0,true);
        ++compared;
    }
    std::printf("{\"cases\":%u,\"provider_faults\":%u,\"trace_resumes\":%u,\"fresh_reread_cases\":2}\n",
                compared,prefixes,prefixes);
    return 0;
} catch (const std::exception &error) {
    std::fprintf(stderr, "%s\n", error.what());
    return 1;
}
