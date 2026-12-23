// The physical CD5A9 interval contains the complete 11FA50 child.
#include "physics/runtime/native_tu15_frame_camera_aim_scope.hpp"
#include "native_tu15_local_vector_common.hpp"

namespace {
using namespace motion_transfer_test;
namespace aim = native_frame_camera_aim;
namespace basis = native_frame_camera_basis;
struct CameraBasis {
    using Provider = aim::Provider;
    static constexpr Word target=0x11fa50u, output_offset=0x28u, split_depth=8u, short_depth=8u,
                          short_size=0x24u, misalignment=2u, limit=24u;
    static Word site(const Json &row) { return row.at("entry"); }
    static auto child(WorldState &state, Word &pc) {
        return native_perpendicular_detail::Perpendicular<WorldState>{state,&pc,nullptr};
    }
    static void rewrite(auto &fixture, Word address) {
        if(address==fixture.input.gp[4]-4u) fixture.put(fixture.input.gp[4]+0x1cu,0x7fc45678u);
    }
    static void unused(WorldState &, Word *, const aim::Arguments &, aim::Counts *) {
        throw std::logic_error("Reached correction after the end of the interval");
    }
    template<class World> struct Scope : aim::Scope {
        Scope(const native_frame_tick::Owner &owner, const Services &services, World &world) :
            aim::Scope(owner,services,&world,World::valid_frame_transfer,world.input.gp[4]+0xb4u,unused) {
            bind_sandbox_basis();
        }
    };
    static void call(WorldState &state, Word &pc, const Abi &abi, Word, bool) {
        aim::Forwarded route{[](auto &s, Word target, Word site) { s.required(site,target,false); }};
        aim::camera::Adapter<WorldState,decltype(route)> parent{state,&pc,nullptr,route};
        parent.load();
        aim::camera::Kept kept{};
        parent.camera_basis(kept);
        require(kept.handle==abi.gp[3] && kept.base==abi.gp[5] &&
                kept.output==abi.gp[6] && kept.unit_address==abi.gp[7],"Camera caller registers changed");
        parent.publish(pc);
    }
    static void write(WorldState &s, SourceRuntimeMemory &bank, const Json &, Word, Word top, auto emit) {
        Word cursor=0;
        struct Writer {
            Word &cursor;
            decltype(emit) &send;
            bool store(Word address, std::span<const std::byte> bytes) {
                require(bytes.size()==4,"Invalid camera store width");
                Word value;
                std::memcpy(&value,bytes.data(),sizeof(value));
                send(cursor,address,value);
                return true;
            }
        } writer{cursor,emit};
        auto gp=s.gp;
        auto flags=s.flags;
        std::array<Word,3> input;
        std::memcpy(input.data(),bank.view(gp[1],12).data(),12);
        basis::issue(s,cursor,top,gp,flags,nullptr,input,writer);
    }
};
} // namespace

int main(int argc, char **argv) try {
    require(argc==2,"Expected camera fixture");
    const auto rows=Json::parse(std::ifstream(argv[1]));
    unsigned direct{},ordered{};
    for(const auto &row:rows) {
        using Test=local_vector_test::Fixture<CameraBasis>;
        Test prior(row,local_vector_test::Mode::ordinary,false,false);
        Test current(row,local_vector_test::Mode::ordinary,true,false);
        const auto checked=prior.run(),actual=current.run();
        require(checked.calls==1 && actual.calls<=1 && checked.fault.empty() && actual.fault.empty(),
                "Camera reference did not complete");
        require(checked.cursor==0x11fb31u && actual.cursor==checked.cursor &&
                same(actual.abi,checked.abi) && checked.memory==actual.memory,
                "Camera basis differs from the ordinary caller");
        local_vector_test::original(row,current,actual,checked);
        ordered+=actual.writes;
        direct+=actual.calls==0;
    }
    std::cout<<Json{{"direct",direct},{"ordered",ordered},{"physical",rows.size()}}.dump()<<'\n';
    return 0;
} catch (const std::exception &e) {std::cerr<<e.what()<<'\n';return 1;}
