// Emit synthetic collision queries and results for a separate TU1.5 replay.
// The Python runner removes the results before invoking the original routine.
#include "physics/runtime/physics_world_runtime_internal.hpp"
#include "physics/runtime/native_tu15_world_leaves.hpp"
#include "native_tu15_collection_mopp_tests.hpp"
#include <nlohmann/json.hpp>

namespace {
using namespace collection_mopp_tests;
using Json=nlohmann::json;

std::string hex_bytes(std::span<const std::byte> bytes) {
    constexpr char digits[]="0123456789abcdef";
    std::string text;
    text.reserve(bytes.size()*2);
    for(const auto byte:bytes) {
        const auto v=std::to_integer<unsigned>(byte);
        text+=digits[v>>4];text+=digits[v&15u];
    }
    return text;
}
Json live_values(const Abi &state) {
    auto values=Json::array();
    for(unsigned n=0;n<state.x87_depth;++n)
        values.push_back(hex_bytes(std::as_bytes(std::span(&state.x87[n],1)).first(10)));
    return values;
}
Json controls(const Abi &state) {
    return Json::array({state.floating_point->x87_control_word,state.x87_status,state.floating_point->mxcsr});
}
Json query(unsigned i) {
    constexpr std::array variants{0u,1u,2u,3u,4u,8u,9u,10u,11u};
    const auto variant=variants[(i/4u)%variants.size()];
    const auto seed=world_query(i,variant);
    const auto &in=seed.abi;
    Fixture f(seed);
    physics_step_detail::FpScope environment(*in.floating_point);
    const auto access=(i/(4u*variants.size()))%2?Scope::Access::traversal:Scope::Access::collection;
    Scope active(f.bank,f.serial,f.services,f.receipts,access,Scope::TraversalCalls::world);
    auto *counts=native_collection_mopp::child_counts();
    check(counts,"Enable the native collection counters");
    const auto entered=counts->direct,returned=counts->returned,appended=counts->appended;
    const auto actual=run(f,seed,false);
    const auto out=f.state.save();
    check(!actual.stopped && f.cursor==0x309f2cu,"MOPP root missed its final leaf");
    check(live_values(in)==live_values(out),"MOPP changed live x87 values");
    const Json result{
        {"gp",out.gp},{"eflags",out.eflags},{"xmm",out.xmm},{"fp",controls(out)},
        {"after",hex_bytes(f.bank.view(stack,seed.data.size()))},{"stores",f.serial.load()},
        {"direct",counts->direct-entered},{"routed",actual.entries.size()},
        {"returned",counts->returned-returned},{"appended",counts->appended-appended}};
    return Json{{"id",i},{"name","world_split_"+std::to_string(i)},{"entry",0x309940u},
        {"stop_pc",0x63000000u},{"stop_before_entries",Json::array()},
        {"max_steps",10000},{"gp",in.gp},{"eflags",in.eflags},
        {"xmm",in.xmm},{"live_x87",live_values(in)},{"before_fp",controls(in)},
        {"matrix",variables},{"source",program},
        {"banks",Json::array({Json{{"address",stack},{"before",hex_bytes(seed.data)}}})},
        {"result",result}};
}
}
int main()try {
    for(unsigned i=0;i<576;++i)std::cout<<query(i).dump()<<'\n';
}catch(const std::exception &error) {
    std::cerr<<error.what()<<'\n';
    return 1;
}
