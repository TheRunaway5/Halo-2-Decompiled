#pragma once
#include "physics/runtime/native_tu15_motion_basis.hpp"
#include "physics/runtime/native_tu15_motion_storage.hpp"
#include "gameplay/native_tu15_x87_helpers.hpp"

namespace halo2::native_motion_basis {
using namespace native_motion_storage;

struct Counters {
    std::uint64_t horizontal{},sloped{},defaults{},refused{},stores{};
    ~Counters() {
        if(horizontal || sloped || refused)
            std::fprintf(stderr,"Native motion basis: horizontal=%llu sloped=%llu defaults=%llu refused=%llu stores=%llu\n",
                (unsigned long long)horizontal,(unsigned long long)sloped,(unsigned long long)defaults,
                (unsigned long long)refused,(unsigned long long)stores);
    }
};
inline Counters* counters() {
    static const bool enabled=std::getenv("HALO2_NATIVE_FRAME_TICK_STATS")!=nullptr;
    if(!enabled)return nullptr;
    thread_local Counters count;
    return &count;
}

struct Constants {
    Vector forward,up;
    Word epsilon,one,zero;
    static Constants read(Inputs& input) {
        return {input.read<Vector>(input.read(0x474d08u)),input.read<Vector>(input.read(0x474d10u)),
                input.read(0x46a0ecu),input.read(0x46a0d0u),input.read(0x46a0e8u)};
    }
};

// The comparison uses the extended length, the reciprocal uses the rounded
// length. Preserve the original multiply operand order for signed NaNs.
template<class State>
Word normalize(State& s,const Writes& out,const Constants& constants,Word local,Word target,Vector& n) {
    const auto sum=math::add(math::add(square(n.x),square(n.y)),square(n.z));
    const auto length=physics_solver_detail::root(sum);
    const auto rounded=math::u(math::spill(length));
    out.word(local,rounded);
    s.fp.push(math::ext(math::f(constants.epsilon)));
    s.compare_and_pop(std::fabs(length));
    s.fp.status&=~0x200u;
    auto& x=s.xmm;
    if(!s.flags.cf && !s.flags.zf) {
        x[0]=_mm_setzero_ps();
        return rounded;
    }
    x[0]=lane(rounded);
    const auto scale=_mm_div_ss(lane(constants.one),x[0]);
    const auto a=ordered_mul_ss(lane(n.x),scale);
    x[2]=ordered_mul_ss(scale,lane(n.y));
    x[1]=ordered_mul_ss(scale,lane(n.z));
    n={bits(a),bits(x[2]),bits(x[1])};
    out.vector(target,n);
    return rounded;
}

struct Slope {
    Vector up,target;
    Word seconds,rate;
};

inline Word product(Word a,Word b) {return bits(ordered_mul_ss(lane(a),lane(b)));}
inline Word sum(Word a,Word b) {return bits(ordered_add_ss(lane(a),lane(b)));}
inline Word difference(Word a,Word b) {return bits(_mm_sub_ss(lane(a),lane(b)));}
inline Vector cross(Vector a,Vector b) {
    return {difference(product(a.y,b.z),product(a.z,b.y)),
            difference(product(a.z,b.x),product(a.x,b.z)),
            difference(product(a.x,b.y),product(a.y,b.x))};
}

// Rotate the previous up vector toward the ground normal by the original
// rate per simulation tick. The sine and cosine are x87 operations, the
// vector products are the original scalar SSE operations in source order.
template<class State>
Vector turn(State& s,const Writes& out,Word base,const Slope& slope,Vector axis,Word one) {
    const auto& n=slope.up;
    out.vector(base+40,n);
    const auto angle=math::mul(math::ext(math::f(slope.seconds)),math::ext(math::f(slope.rate)));
    std::uint16_t status{};
    const auto sine=math::u(math::spill(native_tu15_x87::fsin(angle,status)));
    out.word(base+12,sine);
    const auto cosine=math::u(math::spill(native_tu15_x87::fcos(angle,status)));
    s.fp.status=(s.fp.status&~0x600u)|(status&0x600u);
    out.word(base+56,cosine);
    const auto dot=sum(sum(product(n.z,axis.z),product(n.y,axis.y)),product(n.x,axis.x));
    const auto radial=product(dot,difference(one,cosine));
    const auto side=cross(n,axis);
    Vector result{
        difference(sum(product(radial,axis.x),product(n.x,cosine)),product(side.x,sine)),
        difference(sum(product(axis.y,radial),product(n.y,cosine)),product(side.y,sine)),
        difference(sum(product(axis.z,radial),product(n.z,cosine)),product(side.z,sine))};
    out.vector(base+40,result);
    return result;
}

// Project the forward direction into the plane of the chosen normal.
// The two paths leave distinct scratch lanes after their second cross.
template<class Xmm>
Vector project(Xmm& x,Vector n,Vector edge,bool alternative) {
    const auto ax=product(edge.z,n.y),bx=product(edge.y,n.z);
    const auto ay=product(n.z,edge.x),by=product(edge.z,n.x);
    const auto az=product(edge.y,n.x),bz=product(n.y,edge.x);
    Vector horizontal{difference(ax,bx),difference(ay,by),difference(az,bz)};
    x[0]=lane(horizontal.z);x[1]=lane(by);x[2]=lane(edge.x);x[5]=lane(n.x);
    if(alternative) {
        x[3]=lane(horizontal.y);x[4]=lane(bz);x[6]=lane(horizontal.x);x[7]=lane(bx);
    } else {
        x[3]=lane(horizontal.x);x[4]=lane(bx);x[6]=lane(bz);x[7]=lane(horizontal.y);
    }
    return horizontal;
}

template<class State>
bool align(State& s,const Writes& out,const Constants& constants,Word base,const Request& args,
           Vector forward,const Slope& slope) {
    const auto& up=slope.up;
    auto n=slope.target;
    out.word(base,s.gp[esi]);out.vector(base+16,n);
    auto axis=cross(up,n);
    auto unit=[&](Vector& value,Word offset,Word return_site,Word saved) {
        out.vector(base+offset,value);
        out.word(base-4,return_site);out.word(base-8,saved);
        normalize(s,out,constants,base-8,base+offset,value);
        s.flags.scalar_compare(s.xmm[0],lane(offset==28?0u:constants.zero),true);
        return !s.flags.zf || s.flags.pf;
    };
    const bool distinct=unit(axis,28,0x1f97d1u,n.y);
    bool rotate=distinct;
    if(!distinct) {
        const auto dot=sum(sum(product(up.z,n.z),product(up.y,n.y)),product(up.x,n.x));
        s.flags.scalar_compare(lane(dot),lane(0),false);
        rotate=s.flags.cf || s.flags.zf;
        if(rotate){axis=up;out.vector(base+28,axis);}
    }
    if(rotate) {
        const auto candidate=turn(s,out,base,slope,axis,constants.one);
        const auto remaining=cross(candidate,n);
        const auto side=sum(sum(product(remaining.z,axis.z),product(remaining.y,axis.y)),
                            product(remaining.x,axis.x));
        s.flags.scalar_compare(lane(side),lane(constants.zero),false);
        if(!s.flags.cf && !s.flags.zf){n=candidate;out.vector(base+16,n);}
    }
    auto p=project(s.xmm,n,cross(forward,n),false);
    bool fallback=false;
    // The saved scratch word in each normalization is unconditionally
    // overwritten by the rounded length before anything can read it.
    if(!unit(p,40,0x1f9a83u,0)) {
        p=project(s.xmm,n,cross(n,up),true);
        if(!unit(p,40,0x1f9b25u,0)) {
            fallback=true;
            p=constants.forward;n=constants.up;
            out.word(base+24,n.z);
        }
    }
    out.vector(args.forward,p);out.vector(args.up,n);
    s.gp[eax]=n.z;s.gp[ecx]=p.x;s.gp[edx]=p.z;
    return fallback;
}

template<class State>
class Batch final {
    using API=Provider<State>;
    using Registers=typename API::Registers;
    using Flags=typename API::Flags;
    const API* previous_=API::current;
    const API api_;
    const Owner& owner_;
    Counters* count_=counters();
    bool refuse() const {if(count_)++count_->refused;return false;}

    // 1EDDB5 -> 1F9720. For upright movement the solver projects the
    // controller direction onto XY and produces two adjacent vectors.
    bool prepare(State& s,Registers& gp,Flags& flags,const Request& a) const {
        constexpr Word depth=68,extent=2*sizeof(Vector);
        const Word top=gp[esp];
        Word* cursor{};
        if(!available(owner_,s,top,depth,0x1f9720u,0x1f9beau) ||
           !native_object_tick_detail::admitted(s,0x30bd0u,0x30c3du,cursor) || cursor!=&owner_.cursor ||
           !a.forward || std::uint64_t(a.forward)+extent>0x100000000ull ||
           a.up!=a.forward+sizeof(Vector) || (a.forward<top && std::uint64_t(a.forward)+extent>top-depth) ||
           !owner_.unwatched || !owner_.unwatched(owner_.receipts,a.forward,extent))return refuse();
        Inputs inputs{owner_,top-depth,top,a.forward,extent};
        const auto definition=inputs.read(a.controller,8);
        const bool sloped=(inputs.read(definition)&8u)!=0;
        const auto direction=inputs.read<Vector>(a.controller,0xf4u);
        const auto constants=Constants::read(inputs);
        Slope surface{};
        if(sloped) {
            surface={inputs.read<Vector>(a.controller,0x100u),inputs.read<Vector>(a.body,0x64u),
                     inputs.read(inputs.read(0x51df54u),4),inputs.read(0x46a724u)};
        }
        if(!inputs.valid)return refuse();
        const std::array ranges{SourceRuntimeNativeWriteRange{top-depth,depth},
                                SourceRuntimeNativeWriteRange{a.forward,extent}};
        // The controller is on the live stack. The resulting object
        // orientation can be in the host's protected physical arena.
        SourceRuntimeNativeWriteWindow window(owner_.bank,ranges,owner_.serial,std::array{owner_.receipts},
                                              SourceRuntimeNativeWriteWindow::PinPhysicalPages{});
        if(!window)return refuse();
        const Writes out{window};
        s.gp=gp;s.flags=flags;
        auto& g=s.gp;
        out.word(top-4,a.up);out.word(top-8,0x1eddbau);
        out.word(top-52,g[ebp]);out.word(top-56,g[edi]);
        if(sloped) {
            const bool fallback=align(s,out,constants,top-60,a,direction,surface);
            s.flags.plus(top-48,40u,4);
            owner_.cursor=0x1f9b82u;
            gp=g;flags=s.flags;
            if(count_){++count_->sloped;count_->defaults+=fallback;count_->stores+=window.writes();}
            return true;
        }
        out.vector(a.forward,direction);out.vector(a.up,constants.up);
        out.word(a.forward+8,0);
        out.word(top-60,0x1f9bc2u);out.word(top-64,constants.up.x);
        // 30BD0 uses its saved ECX as the magnitude spill and restores
        // that rounded word on both exits.
        Vector horizontal{direction.x,direction.y,0};
        const auto length=normalize(s,out,constants,top-64,a.forward,horizontal);
        s.flags.scalar_compare(s.xmm[0],lane(constants.zero),true);
        const auto ah=(s.flags.bits()|2u)&255u;
        g[eax]=(a.forward&~0xff00u)|(ah<<8);
        g[ecx]=length;g[edx]=constants.up.y;
        s.flags.logic(ah&0x44u,1);
        if(!s.flags.pf) {
            out.vector(a.forward,constants.forward);
            g[eax]=constants.forward.y;g[ecx]=constants.forward.z;g[edx]=constants.forward.x;
            if(count_)++count_->defaults;
        }
        s.flags.plus(top-48,40u,4);
        owner_.cursor=0x1f9beau;
        gp=g;flags=s.flags;
        if(count_){++count_->horizontal;count_->stores+=window.writes();}
        return true;
    }
public:
    explicit Batch(const Owner& owner)
        :api_{this,[](const void* context,State& s,Registers& registers,Flags& flags,const Request& args) {
            return static_cast<const Batch*>(context)->prepare(s,registers,flags,args);
        }},owner_(owner) {
        static const bool reference=std::getenv("HALO2_REFERENCE_MOTION_BASIS")!=nullptr;
        if(!reference)API::current=&api_;
    }
    ~Batch(){API::current=previous_;}
    Batch(const Batch&)=delete;
    Batch& operator=(const Batch&)=delete;
};
} // namespace halo2::native_motion_basis
