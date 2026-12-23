// Static host for tools/validate_native_frame_light_model_tu15.py. The packet
// contains inputs only. Both paths start at the caller's physical CALL.
#include "physics/runtime/native_tu15_frame_light_model_scope.hpp"
#include "rendering/models/native_tu15_object_model_view.hpp"
#include "physics/vehicles/native_tu15_vehicle_motion_updates.hpp"
#include "physics/vehicles/native_tu15_motion_transforms.hpp"
#include <iostream>
#include <stdexcept>

namespace {
using namespace halo2;
namespace light = native_frame_light_model;
namespace vehicle = native_vehicle_motion_updates;
using Motion = physics_vehicle_motion_detail::MotionState;
using light::Word;
using light::State;
using Page = std::array<std::byte,4096>;
using Access = SourceRuntimeMemory::Access;
constexpr Word stack=0x600fe000, data=0x61000000, call=0x118222, resume=0x118227;
enum class Mode : Word {
    direct, record, no_model, no_render, alias, guard, observer, after, watched, serial,
    split, readonly, bounds, mismatch, unaligned, wrong_handle
};

void check(bool condition,const char* text) {
    if(!condition)throw std::runtime_error(text);
}
template<class T> void read_packet(T &t) {
    std::cin.read(reinterpret_cast<char*>(&t),sizeof t);
    check(bool(std::cin),"Truncated light model input");
}
template<class T> void send(const T &t) {
    std::cout.write(reinterpret_cast<const char*>(&t),sizeof t);
    check(bool(std::cout),"Short light model result");
}

struct Registers {
    std::array<Word,8> gp;
    Word flags,control,status,mxcsr,depth;
    std::array<std::array<Word,4>,8> xmm;
    friend bool operator==(const Registers&,const Registers&)=default;
};
struct Event {
    Word pc,address,width;
    std::array<std::byte,8> before,written;
};
static_assert(sizeof(Registers)==45*4 && sizeof(Event)==28);
Registers capture(const auto& state) {
    const auto s=state.save();
    check(!s.active_mmx && s.floating_point && (!s.x87_depth || (s.x87_depth==1 && s.x87[0]==1.L)),
          "Light model changed live x87 contents");
    return {s.gp,s.eflags,s.floating_point->x87_control_word,s.x87_status,s.floating_point->mxcsr,s.x87_depth,s.xmm};
}

// The motion provider uses map-pack observation addresses. Relocate only
// events and cursor publications. Return words must stay at their TU1.5 sites.
Word selected(Word site) {
    if(site>=0xbb050 && site<=0xbb0b4)return site+0x1140;
    if((site>=0x143860 && site<=0x143911) || (site>=0x1441d0 && site<=0x1442de))return site+0x1390;
    return site;
}

struct Trace {
    Word pc{call},count{},calls{},attempted{},width{};
    std::array<Registers,4> entries{};
    std::array<Event,51> stores{};
    void entered(const auto& state) {
        check(calls<entries.size(),"Unexpected lighting child");
        entries[calls++]=capture(state);
    }
    void checked(State &state) {
        auto route=[&](State &s,Word target,Word site) {
            check(site==0x212cf8 && target==0xbc190,"Wrong 212C70 child");
            entered(s);
            SourcePhysicsWorldRuntimeServices services;
            services.instruction=[&](Word at){pc=selected(at);};
            const SourcePhysicsContactRecordObserver observer=[&](auto event) {
                event.instruction=selected(event.instruction);
                s.observe(event);
            };
            Motion child{s.memory,observer,services,s.image};
            child.load(s.save());
            try {
                vehicle::Placement{{child}}.world([&](Motion &v){
                    entered(v);
                    vehicle::Matrix{{v}}.basis();
                },[&](Motion &v){
                    entered(v);
                    using Frame=native_motion_transforms::Frame<Motion>;
                    const Frame frame{{v,&pc}};
                    Frame::Product{frame}.run();
                });
            } catch(...) {s.load(child.save());throw;}
            s.load(child.save());
        };
        native_object_model_view_detail::ModelView<State,decltype(route)> parent(state,&pc,nullptr,route);
        parent.load();
        parent.run();
    }
};

#ifdef HALO2_LIGHT_MODEL_TRACE_DIRECT
// A separate linked control watches only memmoves into this case's active
// scratch page. No registered observer is allowed on the direct path.
Trace *active_trace{};
std::uintptr_t active_base{};
#endif

struct Interrupted {};
void run(const Page& one,const Page& objects,const Page& tags) {
    Mode mode;
    Word stop;
    Registers seed;
    Page scratch,rows;
    read_packet(mode);read_packet(stop);read_packet(seed);read_packet(scratch);read_packet(rows);
    const auto sp=seed.gp[4]-4;
    SourceRuntimeMemory bank;
    const auto mount=[&](Word base,const Page& bytes,Word cut,Word readonly) {
        auto part=[&](Word start,Word size,Access access) {
            if(size)bank.mount(base+start,std::span(bytes).subspan(start,size),access,"light model operand");
        };
        part(0,cut,Access::ReadWrite);
        part(cut,readonly,Access::ReadOnly);
        part(cut+readonly,4096-cut-readonly,Access::ReadWrite);
    };
    const auto last=sp+99-stack;
    mount(stack,scratch,mode==Mode::readonly?last:4096,mode==Mode::readonly?1u:0u);
    mount(data,rows,mode==Mode::split?seed.gp[5]+0x11b-data:4096,0);
    bank.mount(0x46a000,one,Access::ReadOnly,"unit scale");
    bank.mount(0x4ec000,objects,Access::ReadOnly,"object header");
    bank.mount(0x4f0000,tags,Access::ReadOnly,"tag instances");

    Trace trace;
    SourcePhysicsWorldRuntimeServices services;
    services.instruction=[&](Word at){trace.pc=at;};
    SourcePhysicsContactRecordObserver observer;
    if(mode!=Mode::direct)observer=[&](const SourcePhysicsContactRecordStore& event) {
        check(trace.count<trace.stores.size() && event.instruction==trace.pc &&
              event.before.size()==event.written.size() && event.written.size()<=8,"Wrong light model store");
        auto& e=trace.stores[trace.count++];
        e.pc=trace.pc;e.address=event.address;e.width=Word(event.before.size());
        std::ranges::copy(event.before,e.before.begin());
        std::ranges::copy(event.written,e.written.begin());
        if(mode==Mode::after && trace.pc==stop)throw Interrupted{};
    };
    SourcePhysicsWorldRuntimeAbi input{};
    input.gp=seed.gp;input.eflags=seed.flags;input.xmm=seed.xmm;
    input.floating_point=SourcePhysicsFactoryFloatingPoint{std::uint16_t(seed.control),seed.mxcsr};
    input.x87_status=std::uint16_t(seed.status);
    input.x87_depth=seed.depth;
    if(seed.depth)input.x87[0]=1.L;
    physics_step_detail::FpScope environment(*input.floating_point);
    State s{bank,observer,services,SourcePhysicsContactImage::TitleUpdate15};
    s.load(input);
    SourceRuntimeWriteSerial serial(bank,SourceRuntimeWriteSerial::Visibility::CallBoundary);
    s.gp[4]=sp;
    physics_step_detail::w(bank,observer,call,sp,4,resume);
    trace.entered(s);
    std::memcpy(scratch.data()+sp-stack,&resume,4);

    // A direct rejection must be side-effect free even on a callback that
    // stops the checked replay before its first store.
    Word attempts{};
    const auto watch=[&](Word at,std::size_t size) {
        ++attempts;
        if(mode!=Mode::after && trace.pc==stop) {
            trace.attempted=at;trace.width=Word(size);
            throw Interrupted{};
        }
    };
    const bool guard=mode==Mode::guard || mode==Mode::after;
    if(guard)source_runtime_register_write_guard(bank,&watch,watch);
    if(mode==Mode::observer)source_runtime_register_write_observer(bank,&watch,watch);
    std::optional<SourceRuntimeWriteSerial> other;
    if(mode==Mode::serial)other.emplace(bank);
    const light::Owner owner{bank,serial,&mode,trace.pc,mode==Mode::bounds?sp-59:stack,stack+4096,
        [](const void* ctx,Word,std::size_t n) noexcept {
            return *static_cast<const Mode*>(ctx)!=Mode::watched || n!=84;
        }};
    light::Counts counts;
    Word result=3;
    if(mode!=Mode::record) {
        const auto before=capture(s);
        const auto handle=s.gp[0]^(mode==Mode::wrong_handle?0x10000u:0u);
#ifdef HALO2_LIGHT_MODEL_TRACE_DIRECT
        if(mode==Mode::direct) {
            active_base=reinterpret_cast<std::uintptr_t>(bank.try_write_extent(stack,4096).value().data());
            active_trace=&trace;
        }
#endif
        result=Word(light::deliver(owner,s,handle,s.gp[5],&counts));
#ifdef HALO2_LIGHT_MODEL_TRACE_DIRECT
        active_trace=nullptr;
#endif
        if(result!=Word(light::Result::completed)) {
            Page current;
            bank.read(stack,current);check(current==scratch,"Light refusal changed scratch");
            bank.read(data,current);check(current==rows,"Light refusal changed source data");
            check(before==capture(s) && serial.load()==1 && trace.pc==call && !attempts &&
                  !counts.direct && !counts.parented && !counts.stores,"Light refusal changed caller state");
        }
    }
    bool interrupted{};
    try {
        if(result!=Word(light::Result::completed))trace.checked(s);
    } catch(const Interrupted&) {interrupted=true;}
    catch(const std::exception&) {
        if(mode!=Mode::readonly || trace.pc!=stop)throw;
        interrupted=true;
    }
    if(guard)source_runtime_unregister_write_guard(bank,&watch);
    if(mode==Mode::observer)source_runtime_unregister_write_observer(bank,&watch);
    check(interrupted==bool(stop) && (!stop || trace.pc==stop),"Unexpected light interruption");
    const auto final=capture(s);
    bank.read(stack,scratch);bank.read(data,rows);
    send(result);send(trace.pc);send(Word(serial.load()));send(trace.count);send(trace.calls);
    send(trace.attempted);send(trace.width);send(attempts);
    send(Word(counts.direct));send(Word(counts.parented));send(Word(counts.stores));
    send(final);send(trace.entries);send(scratch);send(rows);send(trace.stores);
}
}
#ifdef HALO2_LIGHT_MODEL_TRACE_DIRECT
extern "C" void *__real_memmove(void*,const void*,std::size_t) noexcept;
extern "C" void *__wrap_memmove(void *to,const void *from,std::size_t size) noexcept {
    const auto offset=reinterpret_cast<std::uintptr_t>(to)-active_base;
    Event *record{};
    if(active_trace && offset<4096) {
        if(size>4096-offset || (size!=4 && size!=8) || active_trace->count>=active_trace->stores.size())
            std::terminate();
        record=&active_trace->stores[active_trace->count++];
        record->address=stack+Word(offset);
        record->width=Word(size);
        std::memcpy(record->before.data(),to,size);
    }
    auto *result=__real_memmove(to,from,size);
    if(record)std::memcpy(record->written.data(),to,size);
    return result;
}
#endif
int main() try {
    Page one,objects,tags;
    read_packet(one);read_packet(objects);read_packet(tags);
    while(std::cin.peek()!=EOF)run(one,objects,tags);
} catch(const std::exception& e) {
    std::cerr<<e.what()<<'\n';
    return 1;
}
