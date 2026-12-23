#pragma once
#include "halo2/detail/render_visibility_stats.hpp"
#include <array>
#include <bitset>
#include <cstdint>
#include <cstdlib>
#include <mutex>
#include <ostream>

namespace halo2::detail {

// One optional recorder per match. Only the display owner submits queries,
// in source order. Independent packet workers can read a sealed pose after
// admission. Keep their first request and actual call_once build separate
// from the deterministic query digest compared between executors.
class RenderVisibilityProof final : public RenderVisibilityStats::Trace {
    using Stats=RenderVisibilityStats;
    using Word=std::uint32_t;
    using Count=std::uint64_t;
    using Position=std::array<Word,3>;
    static constexpr Word none=~Word{};
    static constexpr unsigned absent=0xffffu;
    static constexpr Count seed=14695981039346656037ull;
    static void mix(Count& hash,Count value) noexcept {hash=(hash^value)*1099511628211ull;}
    struct Event {
        Count order{},query{};
        unsigned camera{},cluster=absent;
    };
    struct Test {
        Count query{};
        unsigned camera{},cluster=absent,verdict{};
    };
    struct Location {
        Word owner=none,parent=none;
        unsigned point=absent;
        Position position{};
        std::bitset<512> members;
        Count display{},tick{};
        unsigned tested{};
        Test main,secondary;
    };
    struct Row {
        Location location;
        Word parent=none;
        bool presented{},pending{},early{};
        unsigned accepted{},submitted{},rejected{};
        Count approved_query{};
        unsigned approved_cluster=absent;
        Event reject,admit,request,build;
        unsigned consumer{};
    };
    struct Pass {
        Count queries{},tested{},rejected{},merged{},queued{},order=seed;
    };
    struct Transition {
        Word owner=none;
        Count before{},after{},from_tick{},to_tick{};
        unsigned from=absent,to=absent,added=absent,removed=absent;
        Position old_position{},position{};
        unsigned old_tests{},tests{};
        Test old_main,main,old_secondary,secondary;
    };
    struct Sequence {
        Word owner=none;
        Count display{},tick{};
        Event reject,admit,request,build;
        unsigned consumer{};
    };
public:
    struct Totals {
        Count displays{},cameras{},censuses{},locations{},memberships{},visits{},decisions{},queued{};
        Count order=seed,membership_order=seed,pose_order=seed;
        Count invalid{},outside_membership{},walk_requests{},walk_builds{};
        Count changes{},moving{},point_crossings{},cross_main{},cross_secondary{},cross_both{};
        Count split{},split_fresh{},split_requests{},split_builds{},main_to_secondary{};
        Count rows{},early{},anchored{},relocations{},rebuilds{},matrices{},late_placement{};
        Count requests{},builds{},direct{},attached{},independent{},unclassified{};
        Count direct_builds{},attached_builds{},independent_builds{},unclassified_builds{};
        Count after_reject{},after_reject_builds{},unexplained_reject{},untested{};
        std::array<Pass,3> passes;
        Transition crossing;
        Sequence cameras_example;
    };
    static bool enabled() noexcept {
        const auto* v=std::getenv("HALO2_RENDER_VISIBILITY_PROOF");
        return v && v[0]=='1' && !v[1];
    }
    const Totals& totals() const noexcept {return totals_;}
private:
    Totals totals_;
    std::array<Row,2048> rows_;
    std::array<Location,2048> previous_;
    std::mutex lock_;
    Count tick_{},sequence_{},query_{},events_{};
    unsigned camera_{},cluster_=absent;
    unsigned cameras_{},main_views_{};
    Word visiting_=none;
    bool open_{},in_query_{},census_{};
    Stats::View view_=Stats::Main;
    Row& row(Word owner) noexcept {
        const auto slot=owner&65535u;
        if(slot>=rows_.size()) {++totals_.invalid;return rows_[0];}
        auto& r=rows_[slot];
        if(r.location.owner==none)r.location.owner=owner;
        if(r.location.owner!=owner)++totals_.invalid;
        return r;
    }
    void record(Count value) noexcept {
        mix(totals_.order,value);
        mix(totals_.passes[view_].order,value);
    }
    static bool moved(const Position& a,const Position& b) noexcept {
        bool different=false;
        for(unsigned n=0;n<a.size();++n) {
            // Compare finite coordinates, ignoring a change of sign on zero.
            if((a[n]&0x7fffffffu)>=0x7f800000u || (b[n]&0x7fffffffu)>=0x7f800000u)return false;
            different|=a[n]!=b[n] && ((a[n]|b[n])&0x7fffffffu)!=0;
        }
        return different;
    }
    static unsigned first(const std::bitset<512>& bits) noexcept {
        for(unsigned n=0;n<bits.size();++n)if(bits[n])return n;
        return absent;
    }
    void transition(const Location& old,const Location& now) noexcept {
        if(old.owner!=now.owner || old.display+1!=now.display ||
           old.members.none() || now.members.none())return;
        const bool changed=old.members!=now.members;
        totals_.changes+=changed;
        // +64 is parent-relative on a child. A root on both displays
        // supplies a direct WORLD position without sampling any pose.
        if(old.parent!=none || now.parent!=none || !moved(old.position,now.position))return;
        totals_.moving+=changed;
        // A sphere may straddle a portal for several frames. Its location
        // cluster can cross while the registered set still contains both.
        if(old.point==now.point || old.point>=512 || now.point>=512 ||
           !old.members[old.point] || !now.members[now.point])return;
        ++totals_.point_crossings;
        const auto tests=old.tested|now.tested;
        const bool main=tests&(1u<<Stats::Main),secondary=tests&(1u<<Stats::Secondary);
        totals_.cross_main+=main;totals_.cross_secondary+=secondary;
        totals_.cross_both+=main && secondary;
        const unsigned rank=(main?2u:0u)+(secondary?2u:0u)+unsigned(changed);
        if(totals_.crossing.owner==none || rank>crossing_rank_) {
            crossing_rank_=rank;
            totals_.crossing={now.owner,old.display,now.display,old.tick,now.tick,old.point,now.point,
                first(now.members&~old.members),first(old.members&~now.members),old.position,now.position,
                old.tested,now.tested,old.main,now.main,old.secondary,now.secondary};
        }
    }
    unsigned crossing_rank_{},camera_rank_{};
    void split(const Row& r) noexcept {
        if(!r.reject.order || !r.admit.order)return;
        ++totals_.split;
        const bool fresh=r.presented && !r.early && (!r.request.order || r.request.order>r.admit.order);
        totals_.split_fresh+=fresh;
        totals_.split_requests+=fresh && r.request.order;
        totals_.split_builds+=fresh && r.build.order;
        const unsigned rank=unsigned(fresh)+unsigned(fresh && r.request.order)+unsigned(fresh && r.build.order);
        if(totals_.cameras_example.owner==none || rank>camera_rank_) {
            camera_rank_=rank;
            totals_.cameras_example={r.location.owner,sequence_,tick_,r.reject,r.admit,r.request,r.build,r.consumer};
        }
    }
    bool attached_to_visible(Word parent) const noexcept {
        for(unsigned n=0;n<rows_.size() && parent!=none;++n) {
            const auto slot=parent&65535u;
            if(slot>=rows_.size() || rows_[slot].location.owner!=parent)return false;
            const auto& r=rows_[slot];
            if(r.submitted)return true;
            parent=r.parent;
        }
        return false;
    }
public:
    Count start(Count tick) noexcept {
        std::lock_guard guard(lock_);
        if(open_)++totals_.invalid;
        for(auto& r:rows_)r=Row{};
        sequence_=++totals_.displays;tick_=tick;camera_=cameras_=main_views_=0;events_=query_=0;
        open_=true;census_=in_query_=false;visiting_=none;
        mix(totals_.membership_order,sequence_);mix(totals_.membership_order,tick);
        return sequence_;
    }
    void camera(unsigned index,bool packet=false) noexcept {
        std::lock_guard guard(lock_);
        if(in_query_ || index>=4)++totals_.invalid;
        camera_=index;
        if(!packet) {
            if(index!=cameras_++)++totals_.invalid;
            ++totals_.cameras;
        }
    }
    void presented(Word owner,Word parent,bool pending,bool eager,bool anchored) noexcept {
        auto& r=row(owner);
        if(r.presented || query_)++totals_.invalid;
        r.presented=true;r.parent=parent;r.pending=pending;r.early=eager||anchored;
        ++totals_.rows;totals_.early+=eager;totals_.anchored+=anchored;
    }
    void placement(Stats::Spatial work) noexcept {
        totals_.relocations+=work.relocations;totals_.rebuilds+=work.rebuilds;totals_.matrices+=work.matrices;
        if(query_)++totals_.late_placement;
    }
    bool begin_memberships() noexcept override {
        if(census_)return false;
        census_=true;++totals_.censuses;return true;
    }
    void member(Word owner,unsigned cluster) noexcept override {
        auto& r=row(owner);
        if(cluster>=512 || r.location.members[cluster]){++totals_.invalid;return;}
        r.location.members[cluster]=true;++totals_.memberships;
        mix(totals_.membership_order,owner);mix(totals_.membership_order,cluster);
    }
    void location(Word owner,Word parent,unsigned point,Position position) noexcept override {
        auto& r=row(owner);
        if(r.parent==none)r.parent=parent;
        auto& at=r.location;
        if(at.display)++totals_.invalid;
        at.parent=parent;
        at.point=point;at.position=position;at.display=sequence_;at.tick=tick_;
        ++totals_.locations;
        mix(totals_.membership_order,owner);mix(totals_.membership_order,parent);mix(totals_.membership_order,point);
        for(auto word:position)mix(totals_.membership_order,word);
    }
    void begin(Stats::View view) noexcept override {
        std::lock_guard guard(lock_);
        if(in_query_ || !open_)++totals_.invalid;
        if(view==Stats::Main && camera_!=main_views_++)++totals_.invalid;
        in_query_=true;view_=view;++query_;++totals_.passes[view].queries;
        record(10);record(sequence_);record(tick_);record(camera_);record(view);record(query_);
    }
    void end() noexcept override {
        std::lock_guard guard(lock_);
        if(!in_query_ || visiting_!=none)++totals_.invalid;
        record(11);in_query_=false;visiting_=none;
    }
    void visit(Word owner,unsigned cluster) noexcept override {
        std::lock_guard guard(lock_);
        if(visiting_!=none)++totals_.invalid;
        visiting_=owner;cluster_=cluster;++totals_.visits;
        const auto& at=row(owner).location;
        if(!at.display || cluster>=512 || !at.members[cluster])++totals_.outside_membership;
    }
    void decision(Word owner,unsigned kind) noexcept override {
        std::lock_guard guard(lock_);
        if(!in_query_ || visiting_!=owner || kind<1 || kind>3)++totals_.invalid;
        visiting_=none;++totals_.decisions;
        record(kind);record(owner);record(cluster_);
        auto& p=totals_.passes[view_];
        auto& r=row(owner);
        const Event event{++events_,query_,camera_,cluster_};
        if(kind==3){++p.merged;return;}
        ++p.tested;
        r.location.tested|=1u<<view_;
        const Test test{query_,camera_,cluster_,kind};
        if(view_==Stats::Main && !r.location.main.query)r.location.main=test;
        if(view_==Stats::Secondary && !r.location.secondary.query)r.location.secondary=test;
        if(kind==1) {
            ++p.rejected;r.rejected|=1u<<view_;
            if(view_==Stats::Main && !r.reject.order && !r.submitted)r.reject=event;
        } else {
            r.accepted|=1u<<view_;
            r.approved_query=query_;
            r.approved_cluster=cluster_;
        }
    }
    void queued(Word owner) noexcept override {
        std::lock_guard guard(lock_);
        auto& r=row(owner);
        if(!in_query_ || r.approved_query!=query_)++totals_.invalid;
        record(4);record(owner);++totals_.queued;++totals_.passes[view_].queued;
        const Event event{++events_,query_,camera_,r.approved_cluster};
        if(r.reject.order && view_==Stats::Main && camera_>r.reject.camera && !r.admit.order)
            r.admit=event;
        if(r.reject.order && view_==Stats::Secondary && !(r.submitted&(1u<<Stats::Secondary)))
            ++totals_.main_to_secondary;
        r.submitted|=1u<<view_;
    }
    // The event number is shared with decisions. An independent draw can
    // legitimately precede a later camera's first admission for this owner.
    void sample(Count display,Word owner,unsigned consumer,bool independent,bool build) noexcept {
        std::lock_guard guard(lock_);
        if(!open_ || display!=sequence_){++totals_.invalid;return;}
        if(in_query_)++(build?totals_.walk_builds:totals_.walk_requests);
        auto& r=row(owner);
        if(!r.presented || (build && (!r.request.order || !r.pending || r.build.order)))++totals_.invalid;
        if(!build && r.request.order)return;
        auto& target=build?r.build:r.request;
        target={++events_,query_,camera_};
        mix(totals_.pose_order,sequence_);mix(totals_.pose_order,camera_);mix(totals_.pose_order,query_);
        mix(totals_.pose_order,owner);mix(totals_.pose_order,consumer);mix(totals_.pose_order,build);
        if(!build){
            r.consumer=consumer;
            totals_.untested+=!r.location.tested;
        }
        ++(build?totals_.builds:totals_.requests);
        const bool linked=attached_to_visible(r.parent);
        if(independent)++(build?totals_.independent_builds:totals_.independent);
        else if(r.submitted)++(build?totals_.direct_builds:totals_.direct);
        else if(linked)++(build?totals_.attached_builds:totals_.attached);
        else ++(build?totals_.unclassified_builds:totals_.unclassified);
        if(r.rejected && !r.accepted && !r.submitted) {
            ++(build?totals_.after_reject_builds:totals_.after_reject);
            if(!independent && !linked)++totals_.unexplained_reject;
        }
    }
    void finish() noexcept {
        std::lock_guard guard(lock_);
        if(!open_ || in_query_ || visiting_!=none || !census_ || main_views_!=cameras_)++totals_.invalid;
        for(std::size_t i=0;i<rows_.size();++i) {
            const auto& r=rows_[i];
            if(r.location.owner==none)continue;
            if(r.location.display) {
                transition(previous_[i],r.location);
                previous_[i]=r.location;
            }
            if(r.request.order && r.pending && !r.early && !r.build.order)++totals_.invalid;
            split(r);
        }
        open_=false;
    }
    void report(std::ostream& out) const {
        const auto& t=totals_;
        out<<"Local visibility proof: displays="<<t.displays<<" cameras="<<t.cameras
           <<" censuses="<<t.censuses<<" locations="<<t.locations<<" memberships="<<t.memberships
           <<" visits="<<t.visits<<" decisions="<<t.decisions<<" queued="<<t.queued
           <<" order="<<t.order<<" membership_order="<<t.membership_order<<" pose_order="<<t.pose_order
           <<" invalid="<<t.invalid<<" outside_membership="<<t.outside_membership
           <<" walk_requests="<<t.walk_requests<<" walk_builds="<<t.walk_builds
           <<" changes="<<t.changes<<" moving="<<t.moving<<" point_crossings="<<t.point_crossings
           <<" cross_main="<<t.cross_main<<" cross_secondary="<<t.cross_secondary<<" cross_both="<<t.cross_both
           <<" split="<<t.split<<" split_fresh="<<t.split_fresh<<" split_requests="<<t.split_requests
           <<" split_builds="<<t.split_builds<<" main_to_secondary="<<t.main_to_secondary
           <<" rows="<<t.rows<<" early="<<t.early<<" anchored="<<t.anchored<<" relocations="<<t.relocations
           <<" rebuilds="<<t.rebuilds<<" matrices="<<t.matrices<<" late_placement="<<t.late_placement
           <<" requests="<<t.requests<<" builds="<<t.builds<<" direct="<<t.direct<<" attached="<<t.attached
           <<" independent="<<t.independent<<" unclassified="<<t.unclassified
           <<" direct_builds="<<t.direct_builds<<" attached_builds="<<t.attached_builds
           <<" independent_builds="<<t.independent_builds<<" unclassified_builds="<<t.unclassified_builds
           <<" after_reject="<<t.after_reject<<" after_reject_builds="<<t.after_reject_builds
           <<" unexplained_reject="<<t.unexplained_reject<<" untested="<<t.untested;
        constexpr std::array names{"main","light","secondary"};
        for(unsigned i=0;i<names.size();++i) {
            const auto& pass=t.passes[i];const auto name=names[i];
            out<<' '<<name<<"_queries="<<pass.queries<<' '<<name<<"_tested="<<pass.tested
               <<' '<<name<<"_rejected="<<pass.rejected<<' '<<name<<"_merged="<<pass.merged
               <<' '<<name<<"_queued="<<pass.queued<<' '<<name<<"_order="<<pass.order;
        }
        out<<'\n';
        const auto& c=t.crossing;
        if(c.owner!=none) {
            out<<"Local visibility crossing: owner="<<c.owner<<" before="<<c.before<<" after="<<c.after
               <<" from_tick="<<c.from_tick<<" to_tick="<<c.to_tick<<" from="<<c.from<<" to="<<c.to
               <<" added="<<c.added<<" removed="<<c.removed<<" old_tests="<<c.old_tests<<" tests="<<c.tests;
            for(unsigned i=0;i<3;++i)out<<" old_"<<i<<'='<<c.old_position[i]<<" new_"<<i<<'='<<c.position[i];
            const auto test=[&](auto name,const Test& sample) {
                out<<' '<<name<<"_query="<<sample.query<<' '<<name<<"_camera="<<sample.camera
                   <<' '<<name<<"_cluster="<<sample.cluster<<' '<<name<<"_verdict="<<sample.verdict;
            };
            test("old_main",c.old_main);test("main",c.main);
            test("old_secondary",c.old_secondary);test("secondary",c.secondary);
            out<<'\n';
        }
        const auto& s=t.cameras_example;
        if(s.owner!=none) {
            out<<"Local visibility cameras: owner="<<s.owner<<" display="<<s.display<<" tick="<<s.tick
               <<" consumer="<<s.consumer;
            const auto show=[&](auto name,const Event& e) {
                out<<' '<<name<<'='<<e.order<<' '<<name<<"_query="<<e.query<<' '<<name<<"_camera="<<e.camera
                   <<' '<<name<<"_cluster="<<e.cluster;
            };
            show("reject",s.reject);show("admit",s.admit);show("request",s.request);show("build",s.build);
            out<<'\n';
        }
    }
};

} // namespace halo2::detail
