// Invoked by tools/validate_native_frame_body_rotation_tu15.py.
#include "physics/runtime/native_tu15_frame_body_rotation_kernel.hpp"
#include "rendering/renderer/native_tu15_body_place.hpp"
#include "native_tu15_local_vector_common.hpp"

namespace {
using namespace motion_transfer_test;
namespace rot=native_frame_body_rotation;

struct BodyRotation {
    using Provider=rot::Provider;
    template<class World> using Scope=rot::Scope<World>;
    static constexpr Word target=0x2e4350u,output_offset=16u,split_depth=20u,short_depth=16u,
                          short_size=68u,misalignment=4u,limit=32u;
    static constexpr std::array routes{false};
    static Word site(const Json &){return 0x1d9287u;}
    static Word last(const Json &row){return row.at("positive").get<bool>()?0x2e43adu:0x2e4467u;}
    static auto child(WorldState &s,Word &pc) {
        return native_rotation_quaternion_detail::Adapter<WorldState>{s,&pc,nullptr};
    }
    static void rewrite(auto &fixture,Word address) {
        if(address==fixture.input.gp[4]-8u)fixture.put(address+4u,0x71000000u);
    }
    static void call(WorldState &state,Word &pc,const Abi &input,Word,bool) {
        auto dispatch=[](WorldState &s,Word target,Word site){s.required(site,target,false);};
        auto unused=[](WorldState &){throw std::logic_error("unrelated placement call");};
        native_body_place_detail::Adapter<WorldState,decltype(unused),decltype(unused),decltype(dispatch)>
            frame(state,&pc,nullptr,unused,unused,dispatch);
        frame.load();
        native_body_place_detail::Kept kept{input.gp[6],input.gp[7]};
        frame.rotation(kept);
        require(!frame.depth && kept.model==input.gp[6] && kept.index==input.gp[7],"Placement register loss");
        frame.publish(pc);
    }
    static void write(WorldState &s,SourceRuntimeMemory &bank,const Json &,Word,Word top,auto store) {
        const std::array words{r(bank,0x46a0ccu),r(bank,0x46a0d0u),r(bank,0x46a0e8u)};
        const rot::Conversion result(s,bank.view(top+32u,44u),words,top);
        result.write(s.gp,store);
    }
};
} // namespace

int main(int argc,char **argv){return local_vector_test::run<BodyRotation>(argc,argv);}
