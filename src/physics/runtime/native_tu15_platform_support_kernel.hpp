#pragma once

#include "physics/runtime/native_tu15_platform_support.hpp"
#include "physics/runtime/native_tu15_motion_basis_kernel.hpp"

namespace halo2::native_platform_support {
using namespace native_motion_storage;
using native_motion_basis::sum;
using native_motion_basis::difference;
using native_motion_basis::product;

struct Counters {
    std::uint64_t empty{},scans{},contacts{},selected{},carried{},stores{},refused{};
    ~Counters() {
        if (empty || scans || refused)
            std::fprintf(stderr,"Native platform support: empty=%llu scans=%llu contacts=%llu selected=%llu "
                "carried=%llu stores=%llu refused=%llu\n",
                (unsigned long long)empty,(unsigned long long)scans,(unsigned long long)contacts,
                (unsigned long long)selected,(unsigned long long)carried,(unsigned long long)stores,
                (unsigned long long)refused);
    }
};
inline Counters* counters() {
    static const bool enabled=std::getenv("HALO2_NATIVE_FRAME_TICK_STATS")!=nullptr;
    if (!enabled) return nullptr;
    thread_local Counters count;
    return &count;
}

struct Character {
    Word unused[2],definition,reserved[2],flags,surface;
    std::byte padding[0x8c-0x1c];
    Vector normal;
    std::byte traits[0xe8-0x98];
    Vector position;
};
struct Group {
    Word data;
    std::int32_t count;
};
struct Contact {
    std::byte prefix[0x14];
    Word surface,object;
    Vector point,normal;
    Word separation;
    std::byte metadata[14];
    std::int8_t component;
    std::byte tail;
};
static_assert(offsetof(Character,flags)==0x14 && offsetof(Character,surface)==0x18 &&
              offsetof(Character,normal)==0x8c && offsetof(Character,position)==0xe8);
static_assert(offsetof(Contact,point)==0x1c && offsetof(Contact,normal)==0x28 &&
              offsetof(Contact,separation)==0x34 && offsetof(Contact,component)==0x46 && sizeof(Contact)==0x48);

struct Selection {
    Word character{},surfaces{},record{},radius{},initial{},width{},minimum{},wide{},narrow{},upper{},threshold{};
    Character body{};
    Group list{};
    std::span<const std::byte> rows{};
    bool load(Inputs& input,const Request& request) {
        character=input.read(request.character_slot);
        body=input.read<Character>(character);
        initial=input.read(0x44aac8u);
        surfaces=input.read(input.read(0x52be5cu),0x44);
        const auto offset=std::uint64_t(body.surface&0xffffu)*0xa0u;
        record=surfaces+Word(offset);
        list=input.read<Group>(surfaces,offset+0x88);
        radius=input.read(body.definition,12);
        if (!input.valid || list.count<=0) return input.valid;
        const auto bytes=std::uint64_t(list.count)*sizeof(Contact);
        if (bytes>0x100000000ull-list.data ||
            (list.data<input.end && list.data+bytes>input.first)) return false;
        const auto data=input.owner.bank.try_read_view(list.data,std::size_t(bytes));
        if (!data) return false;
        rows=*data;
        width=input.read(0x46a180u);
        minimum=input.read(0x4502c4u);
        wide=input.read(0x46a178u);
        narrow=input.read(0x46a16cu);
        upper=input.read(0x48b874u);
        threshold=input.read(0x46a510u);
        return input.valid;
    }
    Contact contact(Word i) const {
        Contact row;
        std::memcpy(&row,rows.data()+i*sizeof(row),sizeof(row));
        return row;
    }
};

template<class State>
bool equal_ordered(State& s,__m128 a,__m128 b) {
    s.flags.scalar_compare(a,b,true);
    return s.flags.zf && !s.flags.pf;
}

// 1FA283. Contact tolerance uses both the extended signed distance and
// its rounded single-precision spill. Operand order matters for NaNs.
template<class State>
bool within_radius(State& s,const Writes& out,Word base,const Selection& data,const Contact& row,Word height) {
    auto& x=s.xmm;
    const auto& p=data.body.position;
    const auto& point=row.point;
    const Vector offset{difference(point.x,p.x),difference(point.y,p.y),difference(point.z,height)};
    x[2]=lane(p.x);
    x[3]=lane(p.y);
    s.gp[edx]=point.z;
    out.vector(base+48,point);
    out.vector(base+32,offset);
    const auto length=physics_solver_detail::root(
        math::add(math::add(square(offset.z),square(offset.y)),square(offset.x)));
    const auto distance=math::sub(length,math::ext(math::f(data.radius)));
    const auto rounded=math::u(math::spill(distance));
    out.word(base+28,rounded);
    s.fp.push(distance);
    s.fp.push(math::ext(math::f(data.minimum)));
    x[1]=lane(rounded);
    s.compare_and_pop(s.fp.st(1));
    s.fp.pop();
    if (!s.flags.cf && !s.flags.zf) x[0]=x[4];
    else {
        x[0]=(data.body.flags&4u) ? x[5] : x[6];
        s.flags.scalar_compare(x[1],x[0],false);
        if (s.flags.cf || s.flags.zf) x[0]=x[1];
    }
    return equal_ordered(s,x[0],x[1]);
}

// 1FA346. On a flat or shallow contact the stored separation replaces
// the center-to-contact distance.
template<class State>
bool within_plane(State& s,const Selection& data,Word separation) {
    auto& x=s.xmm;
    s.flags.scalar_compare(x[4],lane(separation),false);
    if (!s.flags.cf && !s.flags.zf) x[0]=x[4];
    else {
        x[1]=lane(separation);
        x[0]=lane(data.upper);
        s.flags.scalar_compare(x[1],x[0],false);
        if (s.flags.cf || s.flags.zf) x[0]=x[1];
    }
    return equal_ordered(s,x[0],lane(separation));
}

template<class State>
Word best_contact(State& s,const Writes& out,Word base,const Selection& data) {
    const auto& normal=data.body.normal;
    auto& x=s.xmm;
    auto& g=s.gp;
    const auto height=bits(x[0]);
    const auto cutoff=difference(height,data.width);
    x[4]=lane(data.minimum); x[5]=lane(data.wide); x[6]=lane(data.narrow);
    out.word(base+60,cutoff);
    out.word(base+44,data.list.data);
    out.word(base,g[ebx]);
    Word selected=~Word{};
    const auto count=Word(data.list.count);
    for (Word i=0;i<count;++i) {
        const auto contact=data.contact(i);
        x[0]=lane(cutoff);
        s.flags.scalar_compare(x[0],lane(contact.point.z),false);
        if (!s.flags.cf && !s.flags.zf) {
            const auto z=data.body.position.z;
            x[0]=lane(z);
            x[1]=lane(data.radius);
            x[2]=lane(cutoff);
            s.flags.scalar_compare(x[2],x[0],false);
            out.word(base+64,data.radius);
            const bool close=(!s.flags.cf && !s.flags.zf)
                ? within_radius(s,out,base,data,contact,height)
                : within_plane(s,data,contact.separation);
            if (close) {
                const auto a=product(contact.normal.z,normal.z);
                const auto b=product(contact.normal.x,normal.x);
                const auto c=product(normal.y,contact.normal.y);
                x[0]=lane(sum(sum(a,b),c));
                x[1]=lane(c);
                s.flags.scalar_compare(x[0],lane(data.threshold),false);
                if (!s.flags.cf && !s.flags.zf) {
                    s.flags.scalar_compare(x[0],x[7],false);
                    if (!s.flags.cf && !s.flags.zf) {
                        selected=i;
                        x[7]=x[0];
                        out.word(base+20,i);
                    }
                }
            }
        }
        out.word(base+24,i+1);
    }
    g[ecx]=data.list.data+52u+count*0x48u;
    return selected;
}

// Only a selected physical support can cross into another live owner.
// The bindings below distinguish direct calls from required-owner calls.
template<class State> struct Actions {
    void (*query)(State&);
    void (*object_scale)(State&);
    void (*invert)(State&,Word site);
    void (*compose)(State&);
    void (*offset)(State&);
};

// The child can replace a contact, advance its frame or activate tracing.
// Do not keep any borrowed row or scratch pointer across the first call.
// The boundary publishes exact state and stores if observation starts
// in one of these children.
template<class State>
class Carry final : public native_object_tick_detail::boundary::Port<State,true> {
    using Base=native_object_tick_detail::boundary::Port<State,true>;
    using Base::s;
    using Base::at;
    using Base::gp;
    using Base::flags;
    using Base::push;
    using Base::pop;
    const Actions<State>& actions;
    Word local(Word offset) const {return gp[esp]+offset;}
    Word load(Word site,Word address) {return this->read(site,address,4);}
    Word component(Word site) {
        return Word(std::int32_t(std::bit_cast<std::int8_t>(std::uint8_t(this->read(site,gp[ebx]+0x46u,1)))));
    }
    void copy(Word pc) {
        at(pc);
        while (gp[ecx]) {
            const auto value=math::r(s.memory,gp[esi],4);
            math::w(s.memory,s.observe,pc,gp[edi],4,value);
            const Word delta=(s.other_flags&1024u) ? 0u-4u : 4u;
            gp[esi]+=delta;
            gp[edi]+=delta;
            --gp[ecx];
            if (s.services.instruction) s.services.instruction(pc);
        }
    }
    bool same_support() {
        gp[eax]=load(0x1fa411,local(20));
        flags.minus(gp[eax],load(0x1fa415,gp[edi]+0x54u),4);
        at(0x1fa418);
        if (!flags.zf) return false;
        gp[esi]=load(0x1fa41e,gp[ebx]+0x18u);
        at(0x1fa421); flags.minus(gp[esi],~Word{},4);
        at(0x1fa424);
        if (flags.zf) return true;
        gp[edx]=load(0x1fa426,0x4ecbd0u);
        gp[eax]=load(0x1fa42c,gp[edx]+0x44u);
        at(0x1fa42f); gp[ecx]=gp[esi];
        at(0x1fa431); gp[ecx]=flags.logic(gp[ecx]&0xffffu,4);
        at(0x1fa437); gp[ecx]*=3;
        gp[ecx]=low_byte(gp[ecx],this->read(0x1fa43a,gp[eax]+gp[ecx]*4u+3u,1));
        at(0x1fa43e); gp[edx]=1;
        at(0x1fa443); gp[edx]=flags.shift(gp[edx],gp[ecx]&255u,4);
        at(0x1fa445); flags.logic(gp[edx]&2u,1);
        at(0x1fa448);
        if (flags.zf) return true;
        at(0x1fa44a); gp[eax]=gp[esi];
        push(0x1fa44c,0x1fa451u);
        actions.object_scale(s);
        flags.scalar_compare(s.xmm[0],lane(load(0x1fa451,0x46a0d0u)),true);
        at(0x1fa458); s.set(eax,flags.bits()|2u,1,8);
        at(0x1fa459); flags.logic((gp[eax]>>8)&0x44u,1);
        at(0x1fa45c);
        // The TU1.5 branch skips the relative transform only for an
        // ordered equality with the control value. Unordered falls through.
        return flags.pf;
    }
    void relative_motion() {
        at(0x1fa45e); gp[eax]=local(0xb0);
        at(0x1fa465); gp[ecx]=local(0x7c);
        push(0x1fa469,0x1fa46eu);
        actions.invert(s,0x1fa469);
        at(0x1fa46e); gp[eax]=local(0x48);
        push(0x1fa472,gp[eax]);
        at(0x1fa473); gp[ecx]=gp[edi]+0x58u;
        at(0x1fa476); gp[edx]=local(0xb4);
        push(0x1fa47d,0x1fa482u);
        actions.compose(s);
        gp[eax]=component(0x1fa482);
        gp[esi]=load(0x1fa486,local(0xec));
        at(0x1fa48d); gp[ecx]=gp[edi]+0xe8u;
        push(0x1fa493,gp[ebp]);
        push(0x1fa494,0x1fa499u);
        actions.offset(s);
        at(0x1fa499); gp[eax]=local(0x48);
        at(0x1fa49d); gp[ecx]=gp[eax];
        push(0x1fa49f,0x1fa4a4u);
        actions.invert(s,0x1fa49f);
        gp[edi]=load(0x1fa4a4,local(0xf0));
        at(0x1fa4ab); gp[ecx]=9;
        at(0x1fa4b0); gp[esi]=local(0x4c);
        copy(0x1fa4b4);
        this->store(0x1fa4b6,local(19),1,1);
    }
    void remember_support() {
        gp[eax]=load(0x1fa4bb,local(0xe8));
        at(0x1fa4c2); gp[edi]=gp[eax]+0x24u;
        at(0x1fa4c5); gp[ecx]=13;
        at(0x1fa4ca); gp[esi]=local(0x7c);
        copy(0x1fa4ce);
        gp[ecx]=load(0x1fa4d0,local(20));
        this->store(0x1fa4d4,gp[eax]+0x1cu,4,gp[ecx]);
        gp[edx]=load(0x1fa4d7,gp[ebx]+0x18u);
        this->store(0x1fa4da,gp[eax]+0x5cu,4,gp[edx]);
        gp[ecx]=component(0x1fa4dd);
        this->store(0x1fa4e1,gp[eax]+0x20u,4,gp[ecx]);
    }
public:
    Carry(State& state,const Actions<State>& bindings)
        :Base(state,nullptr,nullptr,{}),actions(bindings) {}
    void update() {
        push(0x1fa40c,0x1fa411u);
        actions.query(s);
        if (same_support()) relative_motion();
        remember_support();
        s.set(eax,this->read(0x1fa4e4,local(19),1),1,0);
        gp[ebx]=pop(0x1fa4e8);
        gp[edi]=pop(0x1fa4e9);
        gp[esi]=pop(0x1fa4ea);
        gp[ebp]=pop(0x1fa4eb);
        at(0x1fa4ec); gp[esp]=flags.plus(gp[esp],0xd4u,4);
        pop(0x1fa4f2);
        gp[esp]+=12u;
    }
};

template<class State>
class Batch final {
    using API=Provider<State>;
    using Registers=typename API::Registers;
    using Flags=typename API::Flags;
    const API* previous_=API::current;
    const API api_;
    const Owner& owner_;
    const Actions<State> actions_;
    Counters* count_=counters();
    bool refuse() const {if (count_) ++count_->refused; return false;}

    static bool select(State& s,const Writes& out,Word base,const Request& request,
                       const Selection& data,Counters* stats) {
        auto& g=s.gp;
        const Word top=base+244;
        // Preserve the words read by a later callback and the final stack
        // contents. The search itself uses native arguments and locals.
        out.word(top-4,request.rotation);
        out.word(top-8,request.offset);
        out.word(top-12,request.ground);
        out.word(top-16,0x1f87dcu);
        out.word(top-232,g[ebp]);
        out.word(top-236,g[esi]);
        out.word(top-240,g[edi]);
        s.xmm[7]=lane(data.initial);
        s.xmm[0]=lane(sum(data.body.position.z,data.radius));
        out.byte(base+19,0);
        out.word(base+68,data.surfaces);
        out.word(base+20,~Word{});
        out.word(base+24,0);
        g[edx]=0;
        if (data.list.count<=0) {
            g[eax]=low_byte(data.record,0);
            g[ecx]=data.surfaces;
            if (stats) ++stats->empty;
            return false;
        }
        if (stats) {++stats->scans; stats->contacts+=Word(data.list.count);}
        const Word index=best_contact(s,out,base,data);
        g[eax]=0xffffff00u;
        if (index==~Word{}) return false;
        const auto row=data.contact(index);
        g[edx]=data.list.data;
        g[ecx]=index*9u;
        out.word(base+20,row.surface);
        if (row.surface==~Word{}) return false;
        if (stats) ++stats->selected;
        g[esp]=base;
        g[edi]=data.character;
        g[esi]=base+0x7cu;
        g[edx]=data.surfaces;
        g[ebx]=data.list.data+index*0x48u;
        g[eax]=Word(std::int32_t(row.component));
        g[ecx]=g[ebp]=s.flags.plus((row.surface&0xffffu)*0xa0u,data.surfaces,4);
        return true;
    }
    bool update(State& s,Registers& gp,Flags& flags,const Request& request) const {
        constexpr Word depth=244;
        const auto top=gp[esp],base=top-depth;
        if (!available(owner_,s,top,depth,0x1fa1a0u,0x1fa500u)) return refuse();
        bool selected;
        {
            Inputs input{owner_,base,top};
            Selection data;
            if (!data.load(input,request)) return refuse();
            const SourceRuntimeNativeWriteRange range{base,depth};
            SourceRuntimeNativeWriteWindow window(owner_.bank,std::span(&range,1),
                                                   owner_.serial,std::array{owner_.receipts});
            if (!window) return refuse();
            s.gp=gp;
            s.flags=flags;
            selected=select(s,Writes{window},base,request,data,count_);
            if (!selected) {
                s.flags.plus(top-228,212,4);
                owner_.cursor=data.list.count<=0 ? 0x1fa500u : 0x1fa4f2u;
            }
            if (count_) count_->stores+=window.writes();
        }
        if (selected) {
            Carry<State>(s,actions_).update();
            if (count_ && (s.gp[eax]&255u)) ++count_->carried;
        }
        gp=s.gp;
        flags=s.flags;
        return true;
    }
public:
    Batch(const Owner& owner,Actions<State> actions)
        :api_{this,[](const void* context,State& s,Registers& gp,Flags& flags,const Request& request) {
             return static_cast<const Batch*>(context)->update(s,gp,flags,request);
        }},owner_(owner),actions_(actions) {
        static const bool reference=std::getenv("HALO2_REFERENCE_PLATFORM_SUPPORT")!=nullptr;
        if (!reference) API::current=&api_;
    }
    Batch(const Batch&)=delete;
    Batch& operator=(const Batch&)=delete;
    ~Batch() {API::current=previous_;}
};
} // namespace halo2::native_platform_support
