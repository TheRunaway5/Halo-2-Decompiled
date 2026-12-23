// Compiled with the authenticated LiveSupport, MapWorld and sound owners by
// tools/validate_native_firing_audio_tu15.py.
#include "native_tu15_movement_differential.hpp"
#include "native_tu15_particle_birth_observer_fixture.hpp"
#include "audio/native_tu15_sound_class_lookup.hpp"
#include "audio/native_tu15_sound_source_extra_info.hpp"
#include "audio/native_tu15_sound_tag_extra_info.hpp"
#include "physics/runtime/native_tu15_move_contacts.hpp"
#include "physics/runtime/native_tu15_update_pose_service.hpp"

using namespace frame_misc_harness;
using namespace movement_differential;

namespace {
struct Owner {
    Word entry;
    const char *unit;
    void (*original)(WorldState &);
    bool (*native)(WorldState &);
};
constexpr Word selected(Word pc,SourcePhysicsContactImage) { return pc; }
Word sign_extend(Word v,unsigned width) {
    if (width==1) return Word(std::int32_t(std::bit_cast<std::int8_t>(std::uint8_t(v))));
    if (width==2) return Word(std::int32_t(std::bit_cast<std::int16_t>(std::uint16_t(v))));
    throw std::logic_error("unexpected sign extension");
}
void child(WorldState &,Word);
void dispatch(WorldState &s,Word target,Word site,bool tail) {
    if (!tail || site!=0x18ff57 || target!=0x21feb0) throw std::logic_error("unexpected sound tail");
    child(s,target);
}
#include "firing_audio.inc"

constexpr Word color=0x22011000u, record=0x22012000u, result_block=0x22013000u;
Case fixture(std::mt19937 &rng,Word entry,unsigned n) {
    auto c=[&] {
        if (entry==0x228220) return input_228220::author(rng,n);
        if (entry==0x18ff60) return input_18ff60::author(rng,n);
        return input_18fe80::author(rng,entry==0x18fe80?n:3u);
    }();
    auto &m=c.memory;
    auto &g=c.abi.gp;
    m.put(color,rng());m.put(color+4,rng());
    c.policy=n%16;
    if (entry==0x18fe80 && n==12) {
        // The 0x38-byte stride wraps bit 29 out of the result. Keeping the
        // low index small makes that high bit visible in IMUL's CF and OF.
        g[2]=0x60000003u;
    } else if (entry==0x1902a0) {
        m.put(input_18fe80::def_base,(n&1)?4:0,1);
    } else if (entry==0x224740) {
        const auto k=c.policy;
        g[7]=g[1];
        m.put(g[4]+4,k==3 || k==5 ? 0x40112233u : 0xffffffffu);
        m.put(g[4]+8,k==9 ? g[4]-8 : record+0x80);
        m.put(record+0x80,0);
        m.put(input_18fe80::def_base+0xd,0,1);
        for (const auto row:{record,input_18fe80::extras_data}) {
            m.put(row+0x2c,k==4 ? 0u : k==6 ? ~0u : 1u);
            m.put(row+0x30,k==7 ? 0u : result_block);
        }
        m.put(result_block+8,k==8 ? 0u : k==11 ? ~0u : 2u);
    }
    return c;
}

bool candidate;
void child(WorldState &s,Word target) {
    const bool tail=target==0x21feb0;
    const auto after=tail ? 0x18ff57u : r(s.memory,s.gp[4],4);
    returns.insert(after);
    const auto digest=entry_hash(s,target);
    log_call(digest);
    if (after==reject_child) {
        s.gp[1]=0x11335577;
        s.flags.minus(1,3,4);
        throw std::runtime_error("interrupted sound child");
    }
    // Both colors are emitted under the actual nested observer. The
    // recorder is a storage provider and does not wrap the callable.
    w(s.memory,s.observe,0x17b0a3,color,4,Word(digest));
    w(s.memory,s.observe,0x17b0a9,color+4,4,Word(digest>>32));
    if ((target==0x18fe80 || target==0x18ff60) && policy<2) {
        const auto &nested=owners[target==0x18fe80?1:2];
        if (nested.entry!=target) throw std::logic_error("wrong nested query");
        if (!candidate || !nested.native(s)) nested.original(s);
    } else {
        auto &g=s.gp;
        if (target==0x1902e0) {
            const auto out=r(s.memory,g[4]+8,4);
            w(s.memory,s.observe,0x1902f0,out,1,Word(digest)&0xff);
        }
        g[1]=g[2]=Word(digest>>32);
        s.flags.minus(g[2],0xff00,4);
        s.pop();
        if (target==0x1902e0) g[4]+=12;
        if (target==0x18fe80) g[0]=policy==2 || policy==3 ? 0u : record;
        else if (target==0x18ff60) g[0]=policy==4 ? 0u : input_18fe80::extras_data;
        else g[0]=Word(digest);
    }
    if (after==trace_after) activate_trace();
}

struct Recording : Bank {
    using Bank::Bank;
    Result *result{};
    void write(Word address,std::span<const std::byte> data) override {
        SourcePhysicsContactRecordStore e;
        e.instruction=result->cursor;
        e.address=address;
        e.before.resize(data.size());
        Memory::read(address,e.before);
        Bank::write(address,data);
        e.written.assign(data.begin(),data.end());
        result->stores.push_back(std::move(e));
    }
};

Result run(const Owner &owner,const Case &c,Recording &memory,bool use_native,bool control,
           bool nested,unsigned change) {
    Result out;
    memory.result=&out;
    std::fenv_t saved;
    std::fegetenv(&saved);
    SourcePhysicsContactRecordObserver outer;
    SourceWeaponEffectPresentation a,b;
    NativeWeaponEffectBirthColorCollector parent(a,outer);
    auto first=parent.borrow();
    NativeWeaponEffectBirthColorCollector leaf(b,parent.observer());
    auto second=leaf.borrow();
    const auto &observer=nested ? leaf.observer() : parent.observer();
    bool tracing=false;
    SourcePhysicsWorldRuntimeServices services;
    services.instruction=[&](Word pc) {
        out.cursor=pc;
        if (tracing) {
            // A changed service list alone (change 5) requests only its
            // listed PC. Trace flags and stale executors request all sites.
            if (change!=5 || pc==trace_after) out.instructions.push_back(pc);
        }
        else if (candidate && !outer) throw std::logic_error("unexpected retained sound callback");
    };
    auto &cursor=services.instruction_cursor;
    cursor.position=&out.cursor;
    cursor.executor=std::this_thread::get_id();
    cursor.callback_type=&services.instruction.target_type();
    cursor.service_sites=halo2::native_census_detail::service_sites;
    cursor.literal_service_sites=true;
    if (change==0) cursor.first_trace=&tracing;
    if (change==1) cursor.second_trace=&tracing;
    const std::array<Word,1> substituted_sites{trace_after};
    activate_trace=[&] {
        if (change<=1) tracing=true;
        if (change==2) services.instruction=[&](Word pc) { out.cursor=pc;out.instructions.push_back(pc); };
        if (change==3) outer=[&](const auto &event){log_call(mix(event.instruction,event.address));};
        if (change==4) {cursor.executor={};tracing=true;}
        if (change==5) {cursor.service_sites=substituted_sites;tracing=true;}
    };
    WorldState state(memory,observer,services,SourcePhysicsContactImage::TitleUpdate15);
    state.load(c.abi);
    _mm_setcsr(c.mxcsr);
    policy=c.policy;
    call_log=&out.calls;
    candidate=use_native && !control;
    try {
        if (use_native) out.admitted=owner.native(state);
        if (!use_native || (control && !out.admitted)) {
            if (use_native && (out.cursor || !memory.log.empty()))
                throw std::logic_error("refused sound entry was not pristine");
            owner.original(state);
            out.admitted=true;
        } else if (out.admitted==control) throw std::logic_error("wrong sound entry admission");
    } catch (const std::runtime_error &e) { out.fault=e.what(); }
    if (a.colors_observed) {
        if (nested && (!b.colors_observed || a.colors.a!=b.colors.a || a.colors.b!=b.colors.b))
            throw std::logic_error("nested collector mismatch");
        log_call(mix(a.colors.a,a.colors.b));
    }
    call_log=nullptr;activate_trace={};
    out.mxcsr=_mm_getcsr();out.abi=state.save();
    std::fesetenv(&saved);
    return out;
}

void wrong_thread(const Owner &owner,Case &c) {
    BirthObserverFixture watched;
    bool refused{};
    // The local cursor is authentic for this worker. The collector borrow
    // belongs to another thread and cannot authorize this call.
    std::thread worker([&] {
        Word pc{};
        SourcePhysicsWorldRuntimeServices services;
        services.instruction=[](Word){};
        auto &cursor=services.instruction_cursor;
        cursor.position=&pc;
        cursor.service_sites=halo2::native_census_detail::service_sites;
        cursor.executor=std::this_thread::get_id();
        cursor.callback_type=&services.instruction.target_type();
        cursor.literal_service_sites=true;
        Bank memory(c.memory);
        WorldState s(memory,watched.collector.observer(),services,SourcePhysicsContactImage::TitleUpdate15);
        s.load(c.abi);
        refused=!owner.native(s) && !pc && memory.log.empty() && memory.same(c.memory);
    });
    worker.join();
    if (!refused) throw std::logic_error("foreign sound observer admitted");
}

void verify(const Owner &owner,unsigned samples,bool control) {
    std::mt19937 rng(owner.entry);
    unsigned pairs{},faults{},stores{},calls{},fast{},views{};
    std::set<Word> resumed;
    for (unsigned n=0;n<samples;++n) {
        auto c=fixture(rng,owner.entry,n);
        if (!n) {check_birth_observer_refusals(c,owner.native);wrong_thread(owner,c);}
        auto compare=[&](Storage storage,std::size_t reject=0,Word after=0,unsigned change=0) {
            Recording left(c.memory),right(c.memory,storage);
            left.reject=right.reject=reject;
            returns.clear();
            trace_after=after;
            const auto a=run(owner,c,left,false,control,n&1u,change);
            const auto b=run(owner,c,right,true,control,n&1u,change);
            trace_after=0;
            if (!match(owner.entry,n,a,left,b,right)) {
                std::fprintf(stderr,"storage %u resume %x change %u mismatch in stores=%d calls=%d trace=%d memory=%d log=%d\n",
                    unsigned(storage),after,change,a.stores!=b.stores,a.calls!=b.calls,
                    a.instructions!=b.instructions,!left.same(right),left.log!=right.log);
                throw std::logic_error("sound state mismatch");
            }
            if ((reject || reject_child) && a.fault.empty()) throw std::logic_error("missing sound fault");
            if (after && change!=3 && after!=0x18ff57 &&
                (b.instructions.empty() || b.instructions.front()!=after))
                throw std::logic_error("sound owner failed to resume at the next instruction");
            ++pairs;faults+=!a.fault.empty();stores+=a.stores.size();calls+=a.calls.size();
            fast+=storage==Storage::pages && left.log.size()>right.log.size();
            views+=right.views;
            return left.log.size();
        };
        const auto accesses=compare(Storage::ordered);
        const auto sites=returns;
        compare(Storage::pages);compare(Storage::view);
        if (n<32)
            for (std::size_t i=1;i<=accesses;++i) compare(Storage::ordered,i);
        for (Word after:sites) {
            if (!resumed.insert(after).second) continue;
            reject_child=after;
            compare(Storage::ordered);
            reject_child=0;
            for (unsigned change=0;change<6;++change) compare(Storage::ordered,0,after,change);
        }
    }
    const unsigned expected=owner.entry==0x224740 ? 2u :
        (owner.entry==0x18fe80 || owner.entry==0x1902a0) ? 1u : 0u;
    if (resumed.size()!=expected || !faults || !fast) throw std::logic_error("sound branch coverage missing");
    std::printf(R"({"owner":"%s/%x","pairs":%u,"faults":%u,"calls":%u,"stores":%u,)"
                R"("pages":%u,"views":%u,"children":%zu})" "\n",
                owner.unit,owner.entry,pairs,faults,calls,stores,fast,views,resumed.size());
    std::fflush(stdout);
}
} // namespace

int main(int argc,char **argv) try {
    if (argc!=2) return 2;
    const bool control=std::getenv("HALO2_REFERENCE_PARTICLE_BIRTH_OBSERVER") ||
                       std::getenv("HALO2_REFERENCE_MOVE_CONTACTS");
    for (const auto &owner:owners) verify(owner,unsigned(std::stoul(argv[1])),control);
    return 0;
} catch (const std::exception &error) {
    std::fprintf(stderr,"%s\n",error.what());
    return 1;
}
