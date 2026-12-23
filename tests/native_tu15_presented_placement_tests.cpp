#include "physics/runtime/native_tu15_presented_placement.hpp"
#include <array>
#include <iostream>
#include <map>
#include <stdexcept>

namespace {
namespace placement=halo2::native_presented_placement;
namespace notice=halo2::native_cluster_notify::cluster_notify;
using placement::Word;
constexpr Word object=0x12340003u,handle=0x67890002u,headers=0x1000,rows=0x2000,body=0x3000,
    components=0x4000,data=0x5000,row=data+0x140u,slots=0x6000,stack=0x600f0000;
void check(bool value,const char* what) {if(!value)throw std::runtime_error(what);}

struct Scene {
    std::map<Word,Word> mem{
        {0x4ecbd0,headers},{headers+0x44,rows},{rows+3*12+8,body},{body+0xb4,handle},{body+0x114,52},
        {0x52be5c,components},{components+0x44,data},{components+0x24,0xa0},{row+8,object},
        {row+4,0x28831},{row+0x70,slots},{row+0x74,2},{slots+0x40,0x7000},{slots+0xa0,0x7100},
        {0x7040,0},{0x7140,0},{0x7044,0x8000},{0x7144,0x8100},{0x8029,1},{0x8129,1},
        {0x703c,0x9000},{0x713c,0x9100},{0x9000,0xa000},{0x9100,0xa000},{0xa04c,0x323b20}
    };
    Word load32(notice::Access,Word at) const {return mem.at(at);}
    Word load8(notice::Access,Word at) const {
        check(at==stack-0x78u || at==stack-0x74u,"unexpected notice argument");
        return 0;
    }
    auto inspect(Word type)const {
        return placement::inspect(object,body,type,
            [&](Word at,unsigned width) {
                const Word value=mem.at(at);
                check(width==4 || (width==2 && value<=65535) || (width==1 && value<=255),"bad read");
                return value;
            },[](Word pool,Word datum){return pool==components && datum==handle?row:0u;});
    }
};
struct Reference {
    Word touched=placement::none;
    Word argument(unsigned i) const {return stack-0x78u+4u*i;}
    void examined(Word,bool) {}
    void notify(Word datum){touched=datum;}
};
struct Frame {
    std::array<Word,8> gp{};
    std::array<std::array<Word,4>,8> xmm{};
    Word eflags=2;
};
void compare(const Scene& scene,Word type) {
    using namespace notice;
    const auto move=scene.inspect(type);
    check(move.has_value(),"admissible move refused");
    Reference ref;
    const auto result=notify(scene,ref,object);
    Frame frame;
    unsigned transforms=0;
    const placement::Placement pose{stack,object,headers,rows+36,body,0x2014100};
    std::map<Word,Word> args;
    const auto put=[&](Word at,Word value){args[at]=value;};
    pose.prepare_nodes(*move,0x3f800000,frame,put,[&] {
        ++transforms;
        check(args.at(stack-0x88)==0x1cd692 && args.at(stack-0x84)==ref.touched &&
            args.at(stack-0x80)==36 && args.at(stack-0x7c)==0xb958f &&
            !args.at(stack-0x78) && !args.at(stack-0x74),"1DC270 saved frame");
        const auto flags=scene.mem.at(row+4);
        check(frame.gp==std::array<Word,8>{row,flags>>7,(flags>>8)&0xffffff00u,0x20101,
            stack-0x88u,headers,handle,body} && frame.eflags==0x46u,"1DC270 entry");
        frame.gp[0]=0xabcdefffu;
        frame.gp[2]=0x4527u;
        frame.gp[4]+=8;
        frame.gp[6]=0xf00;
    });
    check(transforms==unsigned(result==Outcome::notified),"1CD620 route");
    check(frame.gp[6]==36 && frame.gp[1]==object && frame.gp[4]==stack-0x78 &&
        frame.eflags==2 && frame.xmm[2][0]==0x3f800000 &&
        args.at(stack-0x78)==0xb95a1 && args.at(stack-0x74)==object,"BF050 frame");
    if(transforms) {
        check(frame.gp[0]==0xabcdef01u && frame.gp[2]==0x4527u,"lost child results");
    } else if(result==Outcome::no_cluster) {
        check(frame.gp[0]==body+1 && frame.gp[2]==rows,"component-free registers");
    } else {
        check(frame.gp[0]==((row&~255u)|1u) && frame.gp[2]==((scene.mem.at(row+4)>>16)<<8 |
            Word(result==Outcome::sealed)),"held component registers");
    }
    frame.gp[1]=0x78123101;
    pose.prepare_reconnect(frame,put);
    check(frame.gp==std::array<Word,8>{object,0x78123101,0,0,stack-0x6c,stack-0x24,0,object} &&
        frame.eflags==0x46 && args.at(stack-0x6c)==0xb95c0 && args.at(stack-0x68)==object &&
        !args.at(stack-0x64),"BA630 frame");
}
}

#ifdef HALO2_TEST_PRESENTED_PLACEMENT_ORIGINAL
// Optional instruction differential. Generate the reference include only
// inside the managed scratch directory. Run from the repository root.
/*
python3 -B tools/run_test.py -- bash -euc '
{
body() {
    unit="$1"
    shift
    for fn in "$@"; do
        sed -n "/^static void run_${fn}(WorldState &s) {/,/^}/p" "$unit"
    done
}
live=src/physics/physics_live_support_tu15_generated.cpp
sed -n "/^__m128 native_load_half(/,/^}/p; /^void native_store_half(/,/^}/p" "$live"
body "$live" e24f0 e32c0 145560 1dc680 1dc610 1d30f0 c5250 bbd10 c0f60 ba7e0
body "$live" 2e4350 2e4470 323b20 1d8fa0 1d8ed0 1dc270 1cd620 b9460
body src/runtime/source_map_world_support_tu15_generated.cpp 144090 2e4820
body src/rendering/renderer/source_scene_device_constructor_tu15_generated.cpp b9390 144bf0 bc190 2e44d0 2e4650 1d8b90 315c90
body src/gameplay/units/death_cycle_runtime_tu15_generated.cpp 10e340 b95d0
} > "$HALO2_TEST_SCRATCH/presented_placement_reference.inc"
g++ -std=c++20 -O1 -Iinclude -Isrc -I"$HALO2_TEST_SCRATCH" -DHALO2_TEST_PRESENTED_PLACEMENT_ORIGINAL -fno-fast-math -ffp-contract=off -frounding-math tests/native_tu15_presented_placement_tests.cpp -o "$HALO2_TEST_SCRATCH/placement"
"$HALO2_TEST_SCRATCH/placement"
'
*/
#include "native_tu15_frame_misc_harness.hpp"
#include "physics/runtime/native_tu15_affine_inverse.hpp"
#include "physics/runtime/native_tu15_world_position_transform_2e4690.hpp"

namespace differential {
using namespace frame_misc_harness;
constexpr Word point=0x60060000u,header=rows+36u;
using Abi=SourcePhysicsWorldRuntimeAbi;
struct Entry {
    Word pc;
    Abi abi;
    std::vector<Word> arguments;
};
struct Trace {
    std::vector<Entry> calls;
    std::vector<Word> motion;
    std::vector<SourcePhysicsContactRecordStore> stores;

    void enter(Word pc,const Abi& abi,SourcePhysicsContactMemory& memory,unsigned words) {
        auto& event=calls.emplace_back(Entry{pc,abi,{}});
        for(unsigned i=0;i<words;++i)event.arguments.push_back(r(memory,abi.gp[4]+4u*i,4));
    }
};
Trace* trace;
Word selected(Word value,SourcePhysicsContactImage){return value;}
void dispatch(WorldState&,Word,Word,bool);
void run_ba630(WorldState& s) {
    trace->enter(0xba630u,s.save(),s.memory,3);
    s.gp[4]+=12u;
}
void run_30bd0(WorldState&){throw std::runtime_error("unexpected orientation filter");}
void run_c3750(WorldState&){throw std::runtime_error("unexpected light attachment");}
void run_b7e50(WorldState&){throw std::runtime_error("unexpected simulation entity");}
void run_1d9510(WorldState&){throw std::runtime_error("unexpected deactivate");}
void run_1d8470(WorldState&){throw std::runtime_error("unexpected rebuild");}
void run_1d73d0(WorldState&){throw std::runtime_error("unexpected rebuild");}
void run_1e1130(WorldState&){throw std::runtime_error("unexpected fixed body");}
#include "presented_placement_reference.inc"

void dispatch(WorldState& s,Word target,Word,bool) {
    switch(target) {
    case 0xe24f0:return run_e24f0(s);
    case 0xb9460:return run_b9460(s);
    case 0xb9390:return run_b9390(s);
    case 0xbc190:return run_bc190(s);
    case 0x144090:return run_144090(s);
    case 0x1d8b90:return run_1d8b90(s);
    case 0x2e4650:return run_2e4650(s);
    case 0x2e4820:return run_2e4820(s);
    case 0x315c90:return run_315c90(s);
    case 0x323b20:return run_323b20(s);
    case 0x2e4690: {
        using Transport=native_world_position_transform_2e4690_detail::WorldTransport<WorldState>;
        Word cursor{};
        native_geometry_leaf_detail::Frame<Transport> f{native_geometry_leaf_detail::Kind::position,false,s,cursor};
        f.begin();transformed_position(f);f.finish();return;
    }
    default:throw std::runtime_error("unexpected placement child "+std::to_string(target));
    }
}

Memory fixture(const Scene& scene,Word type,Word flags,const std::array<Word,3>& position) {
    Memory m;
    for(auto [at,value]:scene.mem)m.put(at,value);
    m.put(stack-4096,0);m.put(stack,0x60300000);m.put(stack+4,object);
    for(unsigned i=0;i<3;++i)m.put(point+4u*i,position[i]);
    m.put(0x474b90+4*type,0xb000);m.put(0xb084,0xb100);m.put(0xb168,type?0:0xe24f0);
    m.put(0x4f0414,0xc000);m.put(0xc008,0xd000);m.put(0xd264,0);
    m.put(body+0xaa,type,1);m.put(header+3,type,1);m.put(header+2,0x41,1);m.put(body+4,flags);
    for(auto at:{0x10,0x14,0x60,0xd4})m.put(body+at,~0u);
    constexpr Word one=0x3f800000;
    m.put(body+0x70,one);m.put(body+0x84,one);m.put(body+0x3aa,2,1);
    m.put(0x51df54,0xe000);m.put(0xe004,0x3d088889);m.put(0x44a8a0,one);
    m.put(0x46aa04,0xc7000000);m.put(0x46a530,0x47000000);m.put(0x46a0ec,0x38d1b717);
    m.put(0x46a0d0,one);m.put(0x46a0cc,0x3f000000);m.put(0x41bf00,0x3d088889);m.put(0x461960,one);
    m.put(row+0x19,0xff,1);
    for(auto at:{0x9080u,0x9180u,row+0x30u}) {
        m.put(at,one);m.put(at+0x14,one);m.put(at+0x28,one);
    }
    m.put(0x91b0,one);
    return m;
}

Trace run(Memory& m,const placement::PhysicsMove* move,Word mxcsr) {
    Abi abi{};
    abi.eflags=2;abi.gp[0]=point;abi.gp[4]=stack;
    abi.floating_point=SourcePhysicsFactoryFloatingPoint{0x27f,mxcsr};
    Trace result;
    trace=&result;
    SourcePhysicsWorldRuntimeServices services;
    WorldState* state=nullptr;
    bool in_motion=false;
    services.instruction=[&](Word pc) {
        if(pc==0x1dc270) {
            result.enter(pc,state->save(),m,6);
            in_motion=true;
        }
        if(pc==0x1cd692)in_motion=false;
        if(in_motion)result.motion.push_back(pc);
    };
    services.required_owner=[&](auto&,const auto& call,auto& child,const auto&) {
        check(call.instruction==0xb959c && call.target==0xbf050 && !call.tail,"unexpected rebuild site");
        result.enter(call.target,child,m,2);
        child.gp[1]=0x5c3d6a80;child.xmm[1][2]=0x55aaff00;child.gp[4]+=8;
    };
    SourcePhysicsContactRecordObserver observer=[&](const auto& store) {
        if(in_motion)result.stores.push_back(store);
    };
    WorldState s{m,observer,services,SourcePhysicsContactImage::TitleUpdate15};
    state=&s;
    s.load(abi);
    if(!move) {
        run_b95d0(s);
        check(s.gp[4]==stack+16u,"B95D0 did not return");
    } else {
        // The surrounding factory owners are tested independently. Model
        // their simple root effects for an empty partition and no lights.
        const placement::Placement pose{stack,object,headers,header,body,m.get(body+4)};
        m.put(body+4,pose.flags&~0x100u);m.put(header+2,1,1);
        for(unsigned i=0;i<3;++i) {
            m.put(stack-0x24u+4*i,m.get(point+4*i));
            m.put(body+0x64u+4*i,m.get(point+4*i));
        }
        const auto put=[&](Word at,Word value){m.put(at,value);};
        pose.prepare_nodes(*move,m.get(point+8),abi,put,[&] {
            s.load(abi);run_1dc270(s);abi=s.save();in_motion=false;
            check(abi.gp[4]==stack-0x80u,"1DC270 did not return");
        });
        s.load(abi);s.required(0xb959cu,0xbf050u,false);abi=s.save();
        pose.prepare_reconnect(abi,put);
        s.load(abi);run_ba630(s);
        m.put(header+2,3,1);
    }
    trace=nullptr;
    return result;
}

void verify() {
    unsigned cases=0;
    for(Word type:{0u,1u,2u,3u,7u,11u})
    for(Word flags:{0x28a31u,0x28831u,0x38831u,0x28871u,0x28931u,0x288b1u})
    for(Word csr:{0x1f80u,0x9fc0u})
    for(const auto& xyz:{std::array<Word,3>{0x417c0000,0xc1300000,0x3f800000},
                         std::array<Word,3>{0x47000000,0xc7000000,0x80000000}}) {
        Scene scene;
        scene.mem[row+4]=flags;
        if(csr==0x9fc0u)scene.mem[0x7044]=0;
        if(type==2 || type==3)scene.mem[body+0xb4]=placement::none;
        const auto move=scene.inspect(type);
        if(!move)continue;
        auto left=fixture(scene,type,0x2014100,xyz),right=left.clone();
        auto original=run(left,nullptr,csr),direct=run(right,&*move,csr);
        check(original.calls.size()==2u+move->moves_body() && original.calls.size()==direct.calls.size(),
            "different placement branch");
        for(unsigned i=0;i<original.calls.size();++i) {
            const auto& a=original.calls[i];const auto& b=direct.calls[i];
            check(a.pc==b.pc && a.arguments==b.arguments,"different child target or arguments");
            check(same_abi(a.abi,b.abi) && a.abi.fs_base==b.abi.fs_base &&
                a.abi.floating_point->mxcsr==b.abi.floating_point->mxcsr,"different placement child ABI");
        }
        check(original.motion==direct.motion,"different 1DC270 path");
        check(original.stores.size()==direct.stores.size(),"different 1DC270 store count");
        for(unsigned i=0;i<direct.stores.size();++i) {
            const auto& a=original.stores[i];const auto& b=direct.stores[i];
            // Skipped calls can leave different dead words below ESP.
            // Check every overwrite, and all preimages outside that stack.
            const bool scratch=a.address>=stack-4096u && a.address<stack;
            check(a.instruction==b.instruction && a.address==b.address && a.written==b.written &&
                (scratch || a.before==b.before),"different 1DC270 store");
        }
        const auto visits=std::count(original.motion.begin(),original.motion.end(),0x323b20u);
        check(visits==(move->moves_body()?(flags&0x200u?1:2):0),"incorrect number of updated slots");
        left.drop(stack-1);right.drop(stack-1);
        check(left.same(right),"non-scratch placement memory differs");
        ++cases;
    }
    check(cases==124,"missing original placements");
    std::cout<<"Compared "<<cases<<" original B95D0 placements, child frames and motion stores\n";
}
}
#endif

int main() {
#ifdef HALO2_TEST_PRESENTED_PLACEMENT_ORIGINAL
    differential::verify();
#endif
    Scene scene;
    for(Word flags=0;flags<0x400u;++flags) {
        scene.mem[row+4]=0x81230000u|flags;
        for(Word type:{0u,1u,11u})compare(scene,type);
        if(flags&0x80u)compare(scene,7);
        else check(!scene.inspect(7),"unexpected machine component");
    }
    scene.mem[body+0xb4]=placement::none;
    for(Word type:{2u,3u})compare(scene,type);
    for(Word type:{0u,1u,7u,11u})check(!scene.inspect(type),"missing required component");
    scene=Scene{};
    for(Word type:{2u,3u,4u,5u,6u,8u,9u,10u,12u,255u})
        check(!scene.inspect(type),"unsupported type");
    for(const auto& [address,value]:std::map<Word,Word>{
        {body+0xb4,handle^0x10000u},{components+0x24,0x90},{row+8,object^0x10000u},
        {row+4,0x28431},{row+0x70,0},{row+0x74,33},{0x7140,1},{0x8129,0},
        {0x713c,0},{0xa04c,0x3239f0}}) {
        auto other=scene;
        other.mem[address]=value;
        check(!other.inspect(1),"unsafe multi-body motion admitted");
    }
    scene.mem[row+4]=0x28a31;
    scene.mem[0x8129]=0;
    compare(scene,11); // The single-body path visits only slot zero.
    scene.mem[0x7044]=0;
    compare(scene,0);
    scene.mem[row+4]=0x80;
    scene.mem[body+0x114]=104;
    check(!scene.inspect(7),"unexpected machine node count");
    std::cout<<"Presented placement matched 3,588 unforced TU1.5 component notices and refused unsafe motion\n";
}
