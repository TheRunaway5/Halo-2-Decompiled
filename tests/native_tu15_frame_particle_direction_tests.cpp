// Invoked by tools/validate_native_frame_particle_direction_tu15.py.
#include "rendering/effects/native_tu15_frame_particle_direction_kernel.hpp"
#include "rendering/effects/native_tu15_effect_particle_frame_evaluate_particle_property_input.hpp"
#include "rendering/effects/native_tu15_effect_owners.hpp"
#include "native_tu15_local_vector_common.hpp"

namespace {
using namespace motion_transfer_test;
namespace direction=native_frame_particle_direction;

struct ParticleDirection {
    using Provider=direction::Provider;
    template<class World> using Scope=direction::Scope<World>;
    static constexpr Word target=0x4efa0u,output_offset=4u,split_depth=4u,short_depth=4u,
                          short_size=12u,misalignment=2u,limit=4u;
    static constexpr std::array routes{false,true};
    static Word site(const Json &row){return row.at("entry");}
    static Word last(const Json &){return 0x4effdu;}
    static auto child(WorldState &s,Word &pc) {
        return native_vector3_normalize_detail::Adapter<WorldState,const direction::Spill>{
            s,&pc,nullptr,direction::spill_value};
    }
    static void rewrite(auto &fixture,Word address) {
        if(address==fixture.input.gp[4]-4u)fixture.put(fixture.input.gp[4]+4u,0x7fc45678u);
    }
    static void call(WorldState &state,Word &pc,const Abi &input,Word site,bool inlined) {
        if(inlined) {
            auto dispatch=[](WorldState &s,Word site){s.required(site,0x4efa0u,false);};
            using Frame=native_effect_owner_detail::ParticleInputs<WorldState,decltype(dispatch)>;
            Frame frame(state,&pc,nullptr,dispatch);
            frame.load();
            frame.current=site==0x252289u?Frame::Reader::explosion_animation:Frame::Reader::explosion_rotation;
            auto &g=state.gp;
            native_effects::particle_inputs::Kept kept{g[3],g[5],g[7],g[6]};
            frame.call_normalize(g[1],kept);
            require(kept.remaining==input.gp[3] && kept.outputs==input.gp[5] &&
                    kept.input==input.gp[7] && kept.particle==input.gp[6],"Kept values changed");
            frame.publish(pc);
        } else {
            auto dispatch=[](WorldState &s,Word target,Word site){s.required(site,target,false);};
            auto unused=[](WorldState &){throw std::logic_error("unrelated input call");};
            native_effect_particle_frame_evaluate_particle_property_input_detail::Adapter<
                WorldState,decltype(dispatch),decltype(unused)> frame(state,&pc,nullptr,dispatch,unused);
            frame.load();
            frame.call_normalize(site,site+5u);
            frame.publish(pc);
        }
    }
    static void write(WorldState &s,SourceRuntimeMemory &bank,const Json &row,Word site,Word top,auto store) {
        // Re-evaluate the in-place vector from the entry bytes.
        const auto initial=decode(row.at("banks").at(1).at("before"));
        const direction::Direction result(s,std::span(initial).subspan(top-stack+4u,12u),
                                          {r(bank,0x46a0d0u),r(bank,0x46a0e8u)});
        result.write(site,top,store);
    }
};
} // namespace

int main(int argc,char **argv){return local_vector_test::run<ParticleDirection>(argc,argv);}
