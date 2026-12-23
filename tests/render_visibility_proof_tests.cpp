#include "gameplay/multiplayer/render_visibility_proof.hpp"
#include <iostream>
#include <memory>
#include <sstream>
#include <stdexcept>
#include <thread>

namespace {
using Stats=halo2::detail::RenderVisibilityStats;
using Proof=halo2::detail::RenderVisibilityProof;
constexpr unsigned body=0x10009,child=0x1000a,vehicle=0x1000b,none=~0u;

void check(bool condition,const char* message) {
    if(!condition)throw std::runtime_error(message);
}

void decision(Proof& proof,Stats::View view,unsigned id,unsigned cluster,bool visible,bool merge=false) {
    // Each secondary walk visits one link before entering 135B60.
    if(view==Stats::Secondary)proof.visit(id,cluster);
    Stats::Walk walk(view);
    check(walk.ledger,"missing visibility ledger");
    if(view!=Stats::Secondary)proof.visit(id,cluster);
    if(merge)walk.ledger->merge(id);
    else {
        walk.ledger->outcome(id,visible);
        if(visible)Stats::Frame::note(id,Stats::submitted);
    }
}

void run() {
    auto owner=std::make_unique<Proof>();
    auto& proof=*owner;
    Stats::TraceScope active(proof);
    for(unsigned i=0;i<2;++i) {
        const auto display=proof.start(2+i);
        proof.presented(body,none,true,false,false);
        proof.presented(child,body,true,false,false);
        proof.presented(vehicle,none,true,false,false);
        proof.placement({1,2,17});
        proof.camera(0);
        check(proof.begin_memberships() && !proof.begin_memberships(),"duplicate census");
        const auto cluster=3+i;
        proof.member(body,cluster);
        proof.location(body,none,cluster,{0x3f800000u+i,0,0});
        proof.member(vehicle,5);
        proof.location(vehicle,none,5,{0,0,0});
        {
            Stats::Walk walk(Stats::Main);
            check(walk.ledger,"missing visibility ledger");
            proof.visit(body,cluster);walk.ledger->outcome(body,false);
            proof.visit(vehicle,5);walk.ledger->outcome(vehicle,false);
        }
        decision(proof,Stats::Secondary,body,cluster,false);
        proof.camera(1);
        decision(proof,Stats::Main,body,cluster,true);
        decision(proof,Stats::Light,body,cluster,true);
        decision(proof,Stats::Secondary,body,cluster,true);
        decision(proof,Stats::Secondary,body,cluster,true,true);
        proof.sample(display,body,1,false,false);
        proof.sample(display,body,1,false,true);
        proof.sample(display,body,2,false,false);
        proof.sample(display,child,1,false,false);
        proof.sample(display,child,1,false,true);
        proof.camera(0,true);
        std::thread packet([&] {
            check(!Stats::Trace::current,"diagnostic binding leaked into worker");
            proof.sample(display,vehicle,7,true,false);
            proof.sample(display,vehicle,7,true,true);
        });
        packet.join();
        proof.finish();
    }
    const auto& t=proof.totals();
    check(!t.invalid && !t.outside_membership && !t.walk_requests && !t.walk_builds,"invalid walk");
    check(t.cameras==4 && t.visits==14 && t.decisions==14 && t.queued==6,"walk counts");
    check(t.split==2 && t.split_builds==2 && t.main_to_secondary==2,"later views");
    check(t.direct==2 && t.independent==2 && t.attached==2 && !t.unclassified,"consumers");
    check(t.requests==6 && t.builds==6 && t.after_reject_builds==2 && !t.unexplained_reject,"pose counts");
    check(t.changes==1 && t.moving==1 && t.point_crossings==1 && t.cross_both==1,"cluster transition");
    check(t.crossing.from==3 && t.crossing.to==4 && t.crossing.owner==body &&
          t.crossing.old_main.query==1 && t.crossing.secondary.query==2 &&
          t.crossing.old_secondary.cluster==3 && t.crossing.main.cluster==4,"cluster witness");
    const auto& s=t.cameras_example;
    check(s.reject.order<s.admit.order && s.admit.order<s.request.order &&
        s.request.order<s.build.order && s.reject.camera==0 && s.admit.camera==1,"split chronology");
    check(t.relocations==2 && t.rebuilds==4 && t.matrices==34 && !t.late_placement,"placement");
    std::ostringstream log;
    proof.report(log);
    check(log.str().find("Local visibility crossing: owner=65545 ")!=std::string::npos,"missing witness");
    std::cout<<log.str();

    const auto count=t.point_crossings;
    for(unsigned i=0;i<3;++i) {
        proof.start(19+i);
        proof.camera(0);
        proof.begin_memberships();
        const auto replacement=body+0x10000;
        proof.member(replacement,7+i);
        proof.location(replacement,none,7+i,{i==1?0x80000000u:0u,0,0});
        decision(proof,Stats::Main,replacement,7+i,false);
        proof.finish();
    }
    check(t.point_crossings==count,"stale slot or signed zero counted as motion");
    const auto display=proof.start(22);
    proof.camera(0);proof.begin_memberships();
    proof.presented(body,none,true,false,false);
    proof.member(body,1);proof.location(body,none,1,{});
    {
        Stats::Walk walk(Stats::Main);
        proof.visit(body,2);
        walk.ledger->outcome(body,false);
        proof.sample(display,body,1,false,false);
        proof.sample(display,body,1,false,true);
    }
    proof.placement({1,0,0});
    proof.finish();
    check(t.outside_membership==1 && t.walk_requests==1 && t.walk_builds==1 &&
          t.unexplained_reject==2 && t.late_placement==1,"forbidden work escaped detection");
    proof.sample(display,body,1,false,false);
    check(t.invalid==1,"late request was attributed to another display");
}
}

int main() {
    try {
        run();
        check(!Stats::Trace::current,"binding lifetime");
        return 0;
    } catch(const std::exception& error) {
        std::cerr<<error.what()<<'\n';return 1;
    }
}
