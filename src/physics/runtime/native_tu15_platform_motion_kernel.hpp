#pragma once
#include "physics/runtime/native_tu15_platform_motion.hpp"
#include "physics/runtime/native_tu15_motion_basis_kernel.hpp"
#include <cstddef>

namespace halo2::native_platform_motion {
using namespace native_motion_storage;
using native_motion_basis::sum;
using native_motion_basis::difference;
using native_motion_basis::product;
using native_motion_basis::Constants;

struct Character {
    Word reserved0[2],definition,reserved1[2],flags,reserved2[2],scale;
    std::byte reserved3[0x8c-0x24];
    Vector surface;
    Word drag;
    Vector forward;
    Word inhibit;
    std::byte reserved4[0x100-0xac];
    Vector up;
    std::byte reserved5[0x130-0x10c];
    Word gravity,reserved6;
    Vector velocity;
    Word acceleration,planar_acceleration;
};
static_assert(offsetof(Character,definition)==8 && offsetof(Character,flags)==0x14 &&
              offsetof(Character,scale)==0x20 && offsetof(Character,surface)==0x8c &&
              offsetof(Character,forward)==0x9c && offsetof(Character,inhibit)==0xa8 &&
              offsetof(Character,up)==0x100 && offsetof(Character,velocity)==0x138 &&
              sizeof(Character)==0x14c);
struct Definition {
    Word flags;
    std::byte reserved[0x48];
    Word down_scale,up_scale,unused,down_limit,down_end,up_begin,up_limit;
};
static_assert(offsetof(Definition,down_scale)==0x4c && offsetof(Definition,up_limit)==0x64);
struct Input {
    Character character;
    Definition definition;
    Vector displacement;
    Constants constants;
    Word flags,seconds,clock,tick,apply_until,correction,threshold;
};
struct Counters {
    std::uint64_t free{},planar{},ground{},refused{},stores{};
    ~Counters() {
        if(free || planar || ground || refused)
            std::fprintf(stderr,"Native platform motion: free=%llu planar=%llu ground=%llu refused=%llu stores=%llu\n",
                (unsigned long long)free,(unsigned long long)planar,(unsigned long long)ground,
                (unsigned long long)refused,(unsigned long long)stores);
    }
};
inline Counters* counters() {
    static const bool enabled=std::getenv("HALO2_NATIVE_FRAME_TICK_STATS")!=nullptr;
    if(!enabled)return nullptr;
    thread_local Counters count;
    return &count;
}

inline Vector scaled(Vector v,Word a) {return {product(v.x,a),product(v.y,a),product(v.z,a)};}
inline Vector relative(Vector v,Vector other) {
    return {difference(v.x,other.x),difference(v.y,other.y),difference(v.z,other.z)};
}
struct XY {Word x,y;};
inline XY horizontal(const Character& c) {
    const auto& n=c.forward;
    const auto& v=c.velocity;
    return {difference(product(n.x,v.x),product(n.y,v.y)),sum(product(n.y,v.x),product(n.x,v.y))};
}

template<class State>
void free_motion(State& s,const Writes& out,const Character& c,Word body,Word base) {
    const auto& n=c.forward;
    const auto& u=c.up;
    const Vector side{difference(product(n.z,u.y),product(u.z,n.y)),
                      difference(product(u.z,n.x),product(u.x,n.z)),
                      difference(product(u.x,n.y),product(n.x,u.y))};
    const auto speed=scaled(c.velocity,c.scale);
    const auto a=scaled(n,speed.x);
    out.vector(body+12,a);
    const auto b=scaled(side,speed.y);
    const Vector along{sum(b.x,a.x),sum(b.y,a.y),sum(b.z,a.z)};
    out.vector(body+12,along);
    const auto d=scaled(u,speed.z);
    const Vector result{sum(d.x,along.x),sum(d.y,along.y),sum(d.z,along.z)};
    out.vector(body+12,result);
    out.byte(base+10,0);
    auto& x=s.xmm;
    x[0]=lane(result.z);x[1]=lane(along.y);x[2]=lane(along.z);
    x[3]=lane(speed.x);x[4]=lane(speed.y);x[5]=lane(speed.z);x[6]=lane(a.z);
}

// 1F8CA9. The displacement is accumulated along the two horizontal
// axes. Clamp the change in speed, retaining the 2B3E0 magnitude spill.
template<class State>
void planar_motion(State& s,const Writes& out,const Input& input,Word body,Word base) {
    const auto& c=input.character;
    const auto& delta=input.displacement;
    const auto xy=horizontal(c);
    XY change{difference(product(c.scale,xy.x),delta.x),difference(product(c.scale,xy.y),delta.y)};
    const auto limit=product(c.planar_acceleration,input.seconds);
    out.word(base+12,change.x);out.word(base+16,change.y);
    out.word(base+20,change.x);out.word(base+24,change.y);out.word(base+64,limit);
    out.word(base-4,0x1f8d46u);out.word(base-8,change.y);
    auto& x=s.xmm;
    x[3]=lane(change.y);
    const auto length=physics_solver_detail::root(math::add(square(change.x),square(change.y)));
    const auto rounded=native_tu15_x87::single_spill(length,s.fp.status);
    out.word(base-8,rounded);
    s.fp.push(math::ext(math::f(input.constants.epsilon)));
    s.compare_and_pop(std::fabs(length));s.fp.status&=~0x200u;
    const bool valid=s.flags.cf || s.flags.zf;
    auto unit=change;
    if(valid) {
        const auto factor=bits(_mm_div_ss(lane(input.constants.one),lane(rounded)));
        unit={product(change.x,factor),product(factor,change.y)};
        out.word(base+20,unit.x);out.word(base+24,unit.y);
    }
    s.flags.scalar_compare(lane(valid?rounded:0),lane(limit),false);
    if(!s.flags.cf && !s.flags.zf)change={product(unit.x,limit),product(unit.y,limit)};
    else {out.word(base+20,change.x);out.word(base+24,change.y);}
    const auto fall=product(c.gravity,input.seconds);
    x[0]=lane(fall);x[1]=lane(difference(delta.z,fall));x[2]=lane(change.x);
    out.vector(body+12,{sum(delta.x,change.x),sum(delta.y,change.y),bits(x[1])});
}

template<class State>
Word slope_speed(State& s,const Definition& d,Word z,Word speed,Word one) {
    s.flags.scalar_compare(lane(d.down_limit),lane(z),false);
    if(!s.flags.cf)return product(d.down_scale,speed);
    // 1F9639 compares the same operands a second time. Without an
    // observer the values cannot have changed between the two tests.
    s.flags.scalar_compare(lane(z),lane(d.up_limit),false);
    if(!s.flags.cf)return product(d.up_scale,speed);
    s.flags.scalar_compare(lane(z),lane(d.up_begin),false);
    if(s.flags.cf || s.flags.zf)return speed;
    const auto delta=product(difference(z,d.up_begin),difference(d.up_scale,one));
    const auto scale=bits(_mm_div_ss(lane(delta),lane(difference(d.up_limit,d.up_begin))));
    return product(sum(scale,one),speed);
}

// 1F93A6. On a walkable slope, project the desired speed into the tangent
// plane, apply the slope-dependent scale and cap the change per tick.
template<class State>
bool ground_motion(State& s,const Writes& out,const Input& input,Word body,Word base) {
    const auto& c=input.character;
    const auto& v=c.velocity;
    const auto& n=c.surface;
    const auto& constants=input.constants;
    const auto length=physics_solver_detail::root(math::add(math::add(square(v.x),square(v.y)),square(v.z)));
    const auto speed=math::u(math::spill(length));
    out.word(base+12,speed);
    const auto xy=horizontal(c);
    const auto slope=sum(product(n.y,xy.y),product(n.x,xy.x));
    Vector tangent{xy.x,xy.y,difference(v.z,bits(_mm_div_ss(lane(slope),lane(n.z))))};
    out.vector(base+32,tangent);
    out.word(base-4,0x1f9616u);out.word(base-8,low_byte(c.flags>>2,0));
    native_motion_basis::normalize(s,out,constants,base-8,base+32,tangent);
    const auto magnitude=slope_speed(s,input.definition,tangent.z,speed,constants.one);
    const auto rate=product(c.scale,magnitude);
    auto change=relative(scaled(tangent,rate),input.displacement);
    out.vector(base+44,change);out.vector(base+32,change);
    const auto limit=product(c.acceleration,input.seconds);
    out.word(base+12,limit);
    auto unit=change;
    out.word(base-4,0x1f911cu);out.word(base-8,change.z);
    native_motion_basis::normalize(s,out,constants,base-8,base+32,unit);
    auto& x=s.xmm;
    x[3]=lane(limit);
    s.flags.scalar_compare(x[0],x[3],false);
    const bool capped=!s.flags.cf && !s.flags.zf;
    const bool falling=capped && (c.flags&8u);
    if(capped)change=scaled(unit,limit);
    else {out.vector(base+32,change);out.byte(base+10,0);}
    if(!(c.inhibit&255u) && std::bit_cast<std::int32_t>(input.apply_until-input.tick)<=0) {
        const auto correction=scaled(n,input.correction);
        change=relative(change,correction);
        x[3]=lane(input.correction);x[4]=lane(correction.z);
    }
    if(c.flags&16u) {
        const auto drag=difference(constants.one,c.drag);
        change.x=product(drag,change.x);change.y=product(drag,change.y);
        x[4]=lane(change.x);x[3]=lane(change.y);
    }
    if(falling) {
        x[3]=lane(product(c.gravity,input.seconds));
        change.z=difference(change.z,bits(x[3]));
    }
    const auto& delta=input.displacement;
    const Vector result{sum(delta.x,change.x),sum(delta.y,change.y),sum(delta.z,change.z)};
    out.vector(body+12,result);
    x[0]=lane(result.z);x[1]=lane(change.y);x[2]=lane(change.z);x[3]=lane(result.x);
    return falling;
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

    bool update(State& s,Registers& gp,Flags& flags,const Motion& a) const {
        constexpr Word depth=76,extent=24;
        const auto top=gp[esp],base=top-68u;
        if(!available(owner_,s,top,depth,0x1f8b30u,0x1f9714u) ||
           !a.body || std::uint64_t(a.body)+extent>0x100000000ull ||
           (a.body<top && std::uint64_t(a.body)+extent>top-depth) ||
           !owner_.unwatched || !owner_.unwatched(owner_.receipts,a.body,extent))return refuse();

        Inputs inputs{owner_,top-depth,top};
        Input in{};
        in.flags=inputs.read(a.body);
        inputs.output=a.body;inputs.output_bytes=extent;
        const auto& c=in.character=inputs.read<Character>(a.character);
        const auto& d=in.definition=inputs.read<Definition>(c.definition);
        // An independently moving support requires a second state output
        // and may invoke the ground velocity constraint at B17D0.
        if(!inputs.valid || (!(d.flags&4u) && !(c.flags&4u)))return refuse();
        const bool active=(c.flags&1u)!=0,planar=active && (c.flags&4u);
        if(active) {
            Word* cursor{};
            if(!(planar?native_object_tick_detail::admitted(s,0x2b3e0u,0x2b434u,cursor)
                       :native_object_tick_detail::admitted(s,0x30bd0u,0x30c3du,cursor)) ||
               cursor!=&owner_.cursor)return refuse();
            in.displacement=inputs.read<Vector>(a.displacement);
            in.constants.one=inputs.read(0x46a0d0u);
            in.constants.epsilon=inputs.read(0x46a0ecu);
            in.clock=inputs.read(0x51df54u);
            in.seconds=inputs.read(in.clock,4);
            if(!planar) {
                if(d.flags&8u)return refuse();
                in.threshold=inputs.read(0x46a180u);
                if(!(c.inhibit&255u)) {
                    in.tick=inputs.read(in.clock,8);
                    in.apply_until=inputs.read(inputs.read(0x52be68u),0x18u);
                    in.correction=inputs.read(0x4502bcu);
                }
            }
        }
        if(!inputs.valid)return refuse();
        const std::array ranges{SourceRuntimeNativeWriteRange{top-depth,depth},
                                SourceRuntimeNativeWriteRange{a.body,extent}};
        SourceRuntimeNativeWriteWindow window(owner_.bank,ranges,owner_.serial,std::array{owner_.receipts});
        if(!window)return refuse();
        if(active && !planar) {
            // Do not publish FP exception flags on a declined steep slope.
            const auto mxcsr=_mm_getcsr();
            auto test=flags;
            test.scalar_compare(lane(c.surface.z),lane(in.threshold),false);
            if(test.cf || test.zf){_mm_setcsr(mxcsr);return refuse();}
        }
        const Writes out{window};
        s.gp=gp;s.flags=flags;
        out.word(top-4,a.displacement);out.word(top-8,a.ground);out.word(top-12,0x1f8935u);
        out.word(base+4,gp[ebx]);out.byte(base+11,(c.flags>>4)&1u);
        out.word(base,gp[ebp]);out.byte(base+10,(c.flags>>3)&1u);
        bool falling=false;
        if(!active) {
            free_motion(s,out,c,a.body,base);
            if(count_)++count_->free;
        } else if(planar) {
            planar_motion(s,out,in,a.body,base);
            falling=(c.flags&8u)!=0;
            if(count_)++count_->planar;
        } else {
            falling=ground_motion(s,out,in,a.body,base);
            if(count_)++count_->ground;
        }
        s.gp[eax]=falling?(in.flags|1u):(in.flags&~1u);
        s.gp[ecx]=c.definition;s.gp[edx]=d.flags>>2;s.gp[edi]=a.body;
        out.word(a.body,s.gp[eax]);
        owner_.cursor=falling?0x1f93a3u:0x1f9714u;
        s.flags.plus(top-60u,48u,4);
        gp=s.gp;flags=s.flags;
        if(count_)count_->stores+=window.writes();
        return true;
    }
public:
    explicit Batch(const Owner& owner)
        :api_{this,[](const void* context,State& s,Registers& regs,Flags& flags,const Motion& request) {
            return static_cast<const Batch*>(context)->update(s,regs,flags,request);
        }},owner_(owner) {
        static const bool reference=std::getenv("HALO2_REFERENCE_PLATFORM_MOTION")!=nullptr;
        if(!reference)API::current=&api_;
    }
    ~Batch(){API::current=previous_;}
    Batch(const Batch&)=delete;
    Batch& operator=(const Batch&)=delete;
};
} // namespace halo2::native_platform_motion
