#pragma once

#include "physics/runtime/native_tu15_slide_contacts.hpp"
#include "physics/runtime/native_tu15_motion_storage.hpp"

namespace halo2::native_slide_contacts {
using namespace native_motion_storage;
struct Plane {
    Vector point,normal;
    Word separation;
};
static_assert(sizeof(Plane)==28 && offsetof(Plane,normal)==12);

struct Limits {
    Word height,minimum,minimum_moving,maximum,maximum_steep,maximum_flat;
    Word clock{},step{};
    static Limits read(Inputs& inputs,bool moving) {
        Limits limits{inputs.read(0x46a180u),inputs.read(0x4502c4u),inputs.read(0x4502c8u),
                      inputs.read(0x46a16cu),inputs.read(0x46a178u),inputs.read(0x48b874u)};
        if(moving) {
            limits.clock=inputs.read(0x51df54u);
            limits.step=inputs.read(limits.clock,4u);
        }
        return limits;
    }
};
struct Probe {
    Word origin_address,radius;
    Vector origin,velocity;
    Plane plane;
    bool moving,steep;
};
struct Counters {
    std::uint64_t contacts{},normal_calls{},internal{},refused{},stores{};
    ~Counters() {
        if(contacts || normal_calls || refused)
            std::fprintf(stderr,"Native slide contacts: contacts=%llu normals=%llu internal=%llu refused=%llu stores=%llu\n",
                (unsigned long long)contacts,(unsigned long long)normal_calls,(unsigned long long)internal,
                (unsigned long long)refused,(unsigned long long)stores);
    }
};
inline Counters* counters() {
    static const bool enabled=std::getenv("HALO2_NATIVE_FRAME_TICK_STATS")!=nullptr;
    if(!enabled)return nullptr;
    thread_local Counters count;
    return &count;
}

// 1FB120. The forward prediction stays scalar SSE. Squared distance is
// accumulated in the original Z,Y,X order in x87 extended precision and
// rounded exactly once when the solver subtracts the radius.
template<class State>
bool eligible(State& s,const Writes& writes,const Probe& p,const Limits& bounds,
              Word top,Word return_site) {
    auto& x=s.xmm;
    auto& g=s.gp;
    auto& flags=s.flags;
    writes.word(top-4,p.radius);
    writes.word(top-8,p.origin_address);
    writes.word(top-12,return_site);
    x[0]=lane(p.origin.z);
    x[3]=lane(p.radius);
    x[1]=_mm_sub_ss(ordered_add_ss(x[0],x[3]),lane(bounds.height));
    const auto above=[&](__m128 a,__m128 b) {
        flags.scalar_compare(a,b,false);
        return !flags.cf && !flags.zf;
    };
    if(above(x[1],x[0])) {
        writes.word(top-28,g[edi]);
        writes.vector(top-24,p.plane.point);
        g[edx]=p.plane.point.z;
        x[2]=lane(p.plane.point.x);x[1]=lane(p.plane.point.y);x[0]=lane(p.plane.point.z);
        if(p.moving) {
            g[edx]=bounds.clock;
            x[4]=lane(bounds.step);
            x[2]=ordered_add_ss(ordered_mul_ss(lane(p.velocity.x),x[4]),x[2]);
            x[1]=ordered_add_ss(ordered_mul_ss(lane(p.velocity.y),x[4]),x[1]);
            x[0]=ordered_add_ss(ordered_mul_ss(lane(p.velocity.z),x[4]),x[0]);
        }
        x[3]=ordered_add_ss(x[3],lane(p.origin.z));
        x[5]=lane(p.origin.y);x[4]=lane(p.origin.x);
        x[0]=_mm_sub_ss(x[0],x[3]);
        const auto dz=bits(x[0]);
        writes.word(top-16,dz);
        const auto z2=square(dz);
        x[1]=_mm_sub_ss(x[1],x[5]);
        const auto dy=bits(x[1]);
        writes.word(top-20,dy);
        const auto y2=square(dy);
        x[2]=_mm_sub_ss(x[2],x[4]);
        const auto dx=bits(x[2]);
        writes.word(top-24,dx);
        const auto partial=math::add(z2,y2);
        const auto length=physics_solver_detail::root(math::add(partial,square(dx)));
        const Word distance=math::u(math::spill(math::sub(length,math::ext(math::f(p.radius)))));
        // The three FLDs each clear C1, including on a later rejected plane.
        s.fp.status&=~0x200u;
        writes.word(top-4,distance);
        x[2]=lane(bounds.minimum_moving);x[0]=lane(bounds.minimum);
        x[1]=p.moving?x[2]:x[0];
        x[3]=lane(distance);
        if(above(x[1],x[3]))x[0]=x[1];
        else {
            x[2]=lane(bounds.maximum_steep);x[0]=lane(bounds.maximum);
            x[1]=p.steep?x[2]:x[0];
            x[0]=above(x[3],x[1])?x[1]:x[3];
        }
        flags.scalar_compare(x[0],x[3],true);
    } else {
        const auto separation=lane(p.plane.separation);
        x[0]=lane(bounds.minimum);
        if(!above(x[0],separation)) {
            x[1]=separation;x[0]=lane(bounds.maximum_flat);
            if(!above(x[1],x[0]))x[0]=x[1];
        }
        flags.scalar_compare(x[0],separation,true);
    }
    const bool accepted=flags.zf && !flags.pf;
    g[eax]=(p.origin_address&0xffff0000u)|(((flags.bits()|2u)&255u)<<8)|Word(accepted);
    flags.plus(top-24u,12u,4);
    return accepted;
}

// 30BD0 and 1FB086 compare the unrounded extended length with epsilon
// but divide by its binary32 spill. Their multiply order differs for Z.
template<class State>
bool normalize(State& s,const Writes& writes,Word length_at,Vector& value,
               Word epsilon,Word one,bool average) {
    const auto sum=math::add(math::add(square(value.x),square(value.y)),square(value.z));
    const auto length=physics_solver_detail::root(sum);
    const auto rounded=math::u(math::spill(length));
    writes.word(length_at,rounded);
    s.fp.push(math::ext(math::f(epsilon)));
    s.compare_and_pop(std::fabs(length));
    if(!s.flags.cf && !s.flags.zf)return false;
    const auto scale=_mm_div_ss(lane(one),lane(rounded));
    const auto z=average?ordered_mul_ss(scale,lane(value.z)):ordered_mul_ss(lane(value.z),scale);
    value={bits(ordered_mul_ss(lane(value.x),scale)),bits(ordered_mul_ss(scale,lane(value.y))),bits(z)};
    if(!average){s.xmm[0]=scale;s.xmm[1]=z;}
    return true;
}

// The order of the two planes determines the direction of the edge
// tangent, and the selected contact determines which way to cross it.
template<class Xmm>
Vector edge_normal(Xmm& x,Vector a,Vector b,Word selected) {
    const auto mul=[](Word l,Word r){return ordered_mul_ss(lane(l),lane(r));};
    const auto n=selected?b:a;
    x[1]=_mm_sub_ss(mul(a.y,b.z),mul(a.z,b.y));
    x[2]=_mm_sub_ss(mul(b.x,a.z),mul(a.x,b.z));
    x[0]=_mm_sub_ss(mul(a.x,b.y),mul(a.y,b.x));
    const auto z0=ordered_mul_ss(x[1],lane(n.y)),z1=ordered_mul_ss(lane(n.x),x[2]);
    const auto y0=ordered_mul_ss(lane(n.x),x[0]),y1=ordered_mul_ss(lane(n.z),x[1]);
    const auto x0=ordered_mul_ss(lane(n.z),x[2]),x1=ordered_mul_ss(x[0],lane(n.y));
    if(!selected) {
        x[3]=_mm_sub_ss(z0,z1);x[4]=_mm_sub_ss(y0,y1);x[5]=y1;
        x[0]=x1;x[1]=_mm_sub_ss(x0,x1);
        return {bits(x[1]),bits(x[4]),bits(x[3])};
    }
    x[3]=_mm_sub_ss(z1,z0);x[4]=_mm_sub_ss(y1,y0);
    x[0]=_mm_sub_ss(x1,x0);x[1]=x0;
    return {bits(x[0]),bits(x[4]),bits(x[3])};
}

template<class State>
class Batch final {
    using API=Calls<State>;
    using Registers=typename API::Registers;
    using Flags=typename API::Flags;
    const API* previous_=API::current;
    const API api_;
    const Owner& owner_;
    Counters *count_=counters();

    bool available(const State& s,Word top,Word depth) const {
        return native_motion_storage::available(owner_,s,top,depth,0x1fad40u,0x1fb29du);
    }
    bool refuse() const {if(count_)++count_->refused;return false;}
    bool test(State& s,Registers& gp,Flags& flags,const Contact& args) const {
        const auto top=gp[esp];
        if(!available(s,top,28u) || args.physics>0xffffffe3u)return refuse();
        Inputs input{owner_,top-28,top};
        const auto mode=input.read<std::uint8_t>(top,0x7cu);
        const auto at=args.site==Site::scan?input.read(top,0x20u):args.contact;
        const auto origin=args.physics+0x1cu;
        const auto mask=args.site==Site::scan?args.flags:args.flags>>1;
        const bool moving=mode!=0;
        const Probe p{origin,args.radius,input.read<Vector>(origin),
            moving?input.read<Vector>(args.velocity):Vector{},input.read<Plane>(at,0x1cu),moving,bool(mask&1u)};
        const auto limits=Limits::read(input,moving);
        if(!input.valid)return refuse();
        const std::array ranges{SourceRuntimeNativeWriteRange{top-28,28}};
        SourceRuntimeNativeWriteWindow window(owner_.bank,ranges,owner_.serial,std::array{owner_.receipts});
        if(!window)return refuse();
        const auto ret=args.site==Site::preferred?0x1fa686u:args.site==Site::scan?0x1fa8efu:0x1fac3du;
        s.gp=gp;s.flags=flags;
        s.gp[ecx]=low_byte(args.site==Site::preferred?origin:gp[ecx],mode);
        s.gp[ebx]=low_byte(args.site==Site::scan?gp[ebx]:mask,mask&1u);
        s.gp[edx]=at;
        const bool accepted=eligible(s,Writes{window},p,limits,top,ret);
        owner_.cursor=accepted?0x1fb295u:0x1fb29du;
        gp=s.gp;flags=s.flags;
        if(count_){++count_->contacts;count_->stores+=window.writes();}
        return true;
    }
    bool normal(State&,Registers&,Flags&,const Normal&) const;
public:
    explicit Batch(const Owner& owner)
        :api_{this,
            [](const void* context,State& s,Registers& regs,Flags& flags,const Contact& q) {
                return static_cast<const Batch*>(context)->test(s,regs,flags,q);
            },
            [](const void* context,State& s,Registers& regs,Flags& flags,const Normal& q) {
                return static_cast<const Batch*>(context)->normal(s,regs,flags,q);
            }},owner_(owner) {
        static const bool reference=std::getenv("HALO2_REFERENCE_SLIDE_CONTACTS")!=nullptr;
        if(!reference)API::current=&api_;
    }
    ~Batch(){API::current=previous_;}
    Batch(const Batch&)=delete;
    Batch& operator=(const Batch&)=delete;
};

template<class State>
bool Batch<State>::normal(State& s,Registers& gp,Flags& flags,const Normal& args) const {
    const auto top=gp[esp];
    if(!available(s,top,92u) || args.count>3 || args.output<top ||
       std::uint64_t(args.output)+sizeof(Vector)>owner_.high || args.physics>0xffffffbbu)return refuse();
    Word* cursor{};
    if(args.count==2 && (!native_object_tick_detail::admitted(s,0x30bd0u,0x30c3du,cursor) ||
                         cursor!=&owner_.cursor))return refuse();
    Inputs input{owner_,top-92,top,args.output};
    const auto mode=input.read(top,0x7cu);
    const bool moving=(mode&255u)!=0;
    const auto index=input.read(args.physics,0x40u)&0xffffu;
    const auto rows=input.read(input.read(0x52be5cu),0x44u);
    const auto row=std::uint64_t(rows)+index*0xa0u;
    if(row>0xffffff77u)return refuse();
    const auto contacts=args.count?input.read(Word(row),0x88u):0u;
    struct Face {Word index,address;Plane plane;};
    std::array<Face,3> faces{};
    for(Word i=0;i<args.count;++i) {
        const auto id=input.read(top,0x68u+4*i);
        const auto address=std::uint64_t(contacts)+0x48ull*id;
        if(address>0xffffffc8u)return refuse();
        faces[i]={id,Word(address),input.read<Plane>(Word(address),0x1cu)};
    }
    const auto direction=args.count==2?input.read<Vector>(top,0x38u):Vector{};
    const auto defaults=input.read(0x474d10u);
    const auto up=input.read<Vector>(defaults);
    const auto threshold=input.read(0x46a718u);
    const auto epsilon=input.read(0x46a0ecu),one=input.read(0x46a0d0u);
    const auto mask=input.read(args.physics,0x18u)>>1;
    const auto radius=input.read(input.read(args.physics),0xcu);
    const auto origin=input.read<Vector>(args.physics,0x1cu);
    const auto velocity=moving?input.read<Vector>(args.velocity):Vector{};
    const auto limits=Limits::read(input,moving);
    if(!input.valid)return refuse();
    const std::array ranges{SourceRuntimeNativeWriteRange{top-92,92},
                            SourceRuntimeNativeWriteRange{args.output,sizeof(Vector)}};
    SourceRuntimeNativeWriteWindow window(owner_.bank,ranges,owner_.serial,std::array{owner_.receipts});
    if(!window)return refuse();
    const Writes writes{window};
    const Word base=top-64;
    writes.word(top-4,args.output);writes.word(top-8,args.count);
    writes.word(top-12,top+0x68u);writes.word(top-16,top+0x38u);
    writes.word(top-20,mode);writes.word(top-24,args.physics);writes.word(top-28,0x1fabc9u);
    writes.word(top-52,gp[ebx]);writes.word(top-56,gp[ebp]);
    writes.word(top-60,gp[esi]);writes.word(top-64,gp[edi]);
    auto& x=s.xmm;
    auto& g=s.gp;
    g=gp;s.flags=flags;
    constexpr Word none=~Word{};
    Word best=none;
    x[6]=x[7]=_mm_setzero_ps();
    writes.word(base+16,best);writes.word(base+20,0);
    const auto above=[&](__m128 left,__m128 right) {
        s.flags.scalar_compare(left,right,false);
        return !s.flags.cf && !s.flags.zf;
    };
    for(Word i=0;i<args.count;++i) {
        const auto& face=faces[i];
        const auto z=lane(face.plane.normal.z);
        if(above(x[6],z)) {
            x[0]=z;
            if(above(z,lane(threshold))) {
                g[edi]=Word(row);g[edx]=face.address;
                const Probe probe{args.physics+0x1cu,radius,origin,velocity,face.plane,moving,bool(mask&1u)};
                if(eligible(s,writes,probe,limits,base,0x1fadc6u)) {
                    best=i;x[6]=z;writes.word(base+16,best);
                }
                if(count_)++count_->internal;
            }
        }
        writes.word(base+20,i+1);
    }
    g=gp;g[ecx]=defaults;g[edx]=best;g[eax]=args.count-3;
    Vector normal=up;
    writes.vector(args.output,normal);
    if(args.count==1 || (args.count==3 && best==none)) {
        if(args.count==1)normal=faces[0].plane.normal;
        g[edx]=normal.z;g[eax]=args.output;
    } else if(args.count==3) {
        const auto& face=faces[best];
        const auto& n=face.plane.normal;
        g[edx]=9u*face.index;g[eax]=face.address+0x28u;
        x[7]=_mm_sub_ss(x[7],lane(n.z));
        normal.x=bits(ordered_add_ss(ordered_mul_ss(lane(n.x),x[7]),lane(up.x)));
        x[1]=ordered_add_ss(ordered_mul_ss(lane(n.y),x[7]),lane(up.y));
        x[0]=ordered_add_ss(ordered_mul_ss(x[7],lane(n.z)),lane(up.z));
        normal.y=bits(x[1]);normal.z=bits(x[0]);
    } else if(args.count==2) {
        const auto a=faces[0].plane.normal,b=faces[1].plane.normal;
        if(best!=none) {
            g[eax]=faces[1].address+0x28u;
            normal=edge_normal(x,a,b,best);
        } else {
            const auto sum=[](Word l,Word r){return bits(ordered_add_ss(lane(l),lane(r)));};
            Vector average{sum(b.x,a.x),sum(b.y,a.y),sum(b.z,a.z)};
            writes.vector(base+24,average);
            writes.word(base-4,0x1fafd4u);writes.word(base-8,9u*faces[1].index);
            if(normalize(s,writes,base-8,average,epsilon,one,true))writes.vector(base+24,average);
            const auto mul=[](Word l,Word r){return ordered_mul_ss(lane(l),lane(r));};
            x[0]=ordered_add_ss(ordered_add_ss(mul(a.x,direction.x),mul(direction.z,a.z)),mul(a.y,direction.y));
            x[2]=mul(direction.y,average.y);
            x[1]=ordered_add_ss(ordered_add_ss(mul(direction.x,average.x),mul(direction.z,average.z)),x[2]);
            if(above(x[1],x[0])) {
                normal=a;g[eax]=a.z;g[edx]=args.output;
            } else {
                normal=average;g[eax]=average.y;g[edx]=average.z;
            }
        }
    }
    if(args.count)writes.vector(args.output,normal);
    if(normalize(s,writes,base+44,normal,epsilon,one,false))owner_.cursor=0x1fb0f4u;
    else {
        normal=up;g[eax]=up.z;g[edx]=up.y;
        owner_.cursor=0x1fb10eu;
    }
    writes.vector(args.output,normal);
    s.flags.plus(top-48u,20u,4);
    gp=g;flags=s.flags;
    if(count_){++count_->normal_calls;count_->stores+=window.writes();}
    return true;
}
} // namespace halo2::native_slide_contacts
