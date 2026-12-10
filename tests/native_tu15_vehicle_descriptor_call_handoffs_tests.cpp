#include "native_tu15_frame_misc_harness.hpp"
#include "halo2/physics_vehicle_constraint_cleanup.hpp"
#include "physics/vehicles/native_tu15_vehicle_explicit_calls.hpp"

#include <fstream>
#include <iostream>
#include <nlohmann/json.hpp>
#include <set>

namespace halo2 {
void source_run_physics_vehicle_contact_state_runtime(SourcePhysicsContactMemory &,std::uint32_t,
    SourcePhysicsContactRuntimeAbi &,SourcePhysicsFactoryFloatingPoint &,const SourcePhysicsContactRuntimeServices &,
    const SourcePhysicsContactRecordObserver &) {
    throw std::logic_error("The descriptor handoff fixture reached an undeclared downstream owner");
}
}

namespace original {
using namespace halo2;
using namespace halo2::physics_vehicle_motion_detail;
static void dispatch(MotionState &state,std::uint32_t target,std::uint32_t site,bool tail) {
    state.required(site,target,tail);
}
#include "vehicle_descriptor_call_handoffs.inc"
}

namespace {
using namespace frame_misc_harness;
using halo2::physics_vehicle_motion_detail::MotionState;
using Json = nlohmann::json;
using Abi = SourcePhysicsContactRuntimeAbi;

struct Interrupted {};
enum class Policy { cursor, remapped, trace };

std::string hex(std::span<const std::byte> bytes) {
    constexpr char digits[]="0123456789abcdef";
    std::string result;
    result.reserve(bytes.size()*2u);
    for (auto b:bytes) {
        const auto value=std::to_integer<unsigned>(b);
        result+=digits[value>>4u];
        result+=digits[value&15u];
    }
    return result;
}

std::vector<std::byte> unhex(const std::string &text) {
    const auto nibble=[](char c){return c<='9' ? unsigned(c-'0') : unsigned(c-'a'+10);};
    std::vector<std::byte> result;
    result.reserve(text.size()/2u);
    for (std::size_t n=0;n<text.size();n+=2u)
        result.push_back(std::byte(nibble(text[n])*16u+nibble(text[n+1u])));
    return result;
}

Json registers(const Abi &state) {
    auto extended=Json::array();
    for (unsigned n=0;n<state.x87_depth;++n)
        extended.push_back(hex(std::as_bytes(std::span(&state.x87[n],1)).first(10)));
    return {{"gp",state.gp},{"eflags",state.eflags&0xcd5u},{"xmm",state.xmm},
        {"fp",{state.floating_point->x87_control_word,state.x87_status,state.floating_point->mxcsr}},
        {"live_x87",extended}};
}

struct Provider : Memory {
    unsigned mode{};
    std::uint32_t caller{}, actual_caller{}, pc{}, child_fault_read{};

    bool parent() const { return pc==caller || pc==actual_caller; }
    void read(std::uint32_t address,std::span<std::byte> bytes)const override {
        if (parent() && mode==1u) throw Interrupted{};
        if (pc==child_fault_read && mode==5u) throw Interrupted{};
        Memory::read(address,bytes);
    }
    void write(std::uint32_t address,std::span<const std::byte> bytes)override {
        if (parent() && mode==2u) throw Interrupted{};
        Memory::write(address,bytes);
    }
};

Json exercise(const Json &row,Policy policy,bool rollback) {
    Provider memory;
    const auto actual_caller=row.at("entry").get<std::uint32_t>();
    const auto target=row.at("target").get<std::uint32_t>();
    const auto return_pc=actual_caller+5u;
    memory.mode=row.at("mode");
    memory.actual_caller=actual_caller;
    memory.caller=actual_caller-0x4900u;
    memory.child_fault_read=target==0x22e390u ? target : 0x22feaeu;
    memory.pc=memory.caller;
    for (const auto &bank:row.at("banks")) {
        const auto address=bank.at("address").get<std::uint32_t>();
        const auto data=unhex(bank.at("before"));
        for (std::size_t n=0;n<data.size();++n) memory.put(address+std::uint32_t(n),std::to_integer<unsigned>(data[n]),1);
    }
    Abi abi{};
    abi.gp=row.at("gp").get<decltype(abi.gp)>();
    abi.xmm=row.at("xmm").get<decltype(abi.xmm)>();
    abi.eflags=row.at("eflags");
    const auto &fp=row.at("before_fp");
    abi.floating_point=SourcePhysicsFactoryFloatingPoint{fp[0],fp[2]};
    abi.x87_status=fp[1];
    abi.x87_depth=std::uint32_t(row.at("live_x87").size());
    for (unsigned n=0;n<abi.x87_depth;++n) {
        const auto lane=unhex(row.at("live_x87")[n]);
        std::memcpy(&abi.x87[n],lane.data(),lane.size());
    }
    const auto old_stack=abi.gp[4];
    const auto expected_arguments=row.at("arguments").get<std::vector<std::uint32_t>>();
    auto observed_stores=Json::array();
    Json child=nullptr;
    std::set<std::uint32_t> seen{actual_caller};
    SourcePhysicsContactRuntimeServices services,source;
    auto &parent_cursor=policy==Policy::remapped ? source : services;
    bool tracing=policy==Policy::trace;
    parent_cursor.instruction=[&](std::uint32_t pc){memory.pc=pc;};
    constexpr std::array service_sites{0x38846eu,0x21f590u,0x33b595u};
    parent_cursor.instruction_cursor={&memory.pc,&tracing,nullptr,service_sites,std::this_thread::get_id(),
        &parent_cursor.instruction.target_type(),true,true};
    const std::array mapping{PhysicsInstructionRemapTu15::Binding{memory.caller,actual_caller}};
    if (policy==Policy::remapped) services.instruction=PhysicsInstructionRemapTu15{&source,mapping};
    SourcePhysicsContactRecordObserver observe=[&](const auto &event) {
        const auto pc=event.instruction==memory.caller ? actual_caller : event.instruction;
        observed_stores.push_back({{"instruction",pc},{"address",event.address},
            {"before",hex(event.before)},{"written",hex(event.written)}});
        if (pc==actual_caller && memory.mode==3u) throw Interrupted{};
    };
    services.required_owner=[&](auto &storage,const auto &edge,Abi &frame,const auto &observer) {
        if (!child.is_null() || edge.instruction!=memory.caller || edge.target!=target || edge.tail ||
            frame.gp[4]!=old_stack-4u || memory.get(frame.gp[4])!=return_pc)
            throw std::logic_error("The descriptor call selected a different original target or return slot");
        std::vector<std::uint32_t> arguments;
        for (std::size_t n=0;n<expected_arguments.size();++n)
            arguments.push_back(memory.get(old_stack+std::uint32_t(n)*4u));
        if (arguments!=expected_arguments)
            throw std::logic_error("The descriptor child arguments changed before dispatch");
        child=registers(frame);
        child["entry"]=target;
        child["arguments"]=arguments;
        SourcePhysicsContactRuntimeServices downstream;
        downstream.instruction=[&](std::uint32_t pc) {
            memory.pc=pc;
            if (pc==target && memory.mode==4u) throw Interrupted{};
            seen.insert(pc);
        };
        downstream.required_owner=[](auto &,const auto &,auto &,const auto &) {
            throw std::logic_error("The descriptor fixture reached an undeclared nested child");
        };
        auto child_environment=*frame.floating_point;
        source_run_physics_vehicle_constraint_cleanup_runtime(storage,target,frame,child_environment,downstream,observer);
    };
    FpScope environment(*abi.floating_point);
    MotionState state{memory,observe,services,SourcePhysicsContactImage::TitleUpdate15};
    state.load(abi);
    std::uint32_t continuation{};
    bool interrupted{};
    try {
        if (actual_caller==0x20f9f8u) continuation=rollback ? original::retained_first(state) : original::selected_first(state);
        else continuation=rollback ? original::retained_second(state) : original::selected_second(state);
    } catch (const Interrupted &) { interrupted=true; }
    const auto exit=state.save();
    if (interrupted!=(memory.mode!=0u) || (interrupted ? continuation!=0u :
        continuation!=return_pc || exit.gp[4]!=old_stack+4u*expected_arguments.size()))
        throw std::logic_error("The vehicle descriptor call completed at a different caller boundary");
    auto banks=Json::array();
    for (const auto &[page,data]:memory.pages)
        banks.push_back({{"address",page<<12u},{"after",hex(*data)}});
    return {{"id",row.at("id")},{"exit",registers(exit)},{"child",child},{"stores",observed_stores},
        {"banks",banks},{"seen",seen},{"stopped",interrupted},{"continuation",continuation},
        {"cursor",memory.parent() ? actual_caller : memory.pc}};
}
}

int main(int argc,char **argv) try {
    if (argc!=3) return 2;
    std::ifstream input(argv[1]);
    const Json rows=Json::parse(input);
    Json results=Json::array();
    unsigned count{};
    for (const auto &row:rows) {
        if (std::string_view(argv[2])=="hardware") {
            results.push_back(exercise(row,Policy::cursor,false));
            continue;
        }
        for (auto policy:{Policy::cursor,Policy::remapped,Policy::trace}) {
            const auto selected=exercise(row,policy,false);
            const auto retained=exercise(row,policy,true);
            if (selected!=retained)
                throw std::runtime_error("Descriptor handoff rollback mismatch in case "+row.at("id").dump());
            ++count;
        }
    }
    if (std::string_view(argv[2])=="hardware") std::cout<<results.dump()<<'\n';
    else std::cout<<Json{{"comparisons",count}}.dump()<<'\n';
    return 0;
} catch (const std::exception &error) {
    std::cerr<<error.what()<<'\n';
    return 1;
}
