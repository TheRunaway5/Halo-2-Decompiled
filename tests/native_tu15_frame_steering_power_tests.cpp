// Compare the real F0562 caller and 37CE0C adapter to the prepared path.
// Each child records the complete incoming state. The stopping cases
// verify that child writes and register changes survive interruption.
#include "physics/vehicles/native_tu15_vehicle_controller.hpp"
#include "physics/runtime/native_tu15_frame_steering_power_kernel.hpp"
#include "physics/runtime/native_tu15_crt_pow.hpp"
#include <iostream>
#include <random>

namespace {
using namespace halo2;
namespace steer = native_frame_steering_power;
namespace crt = native_crt_x87_pow_core_detail;
using steer::State;
using steer::Word;
using steer::Services;
using Live = physics_world_runtime_detail::WorldState;
using Snapshot = native_object_tick_detail::Registers<Live>;
using Image = SourcePhysicsContactImage;
using Remap = PhysicsInstructionRemapTu15;
using physics_vehicle_runtime_detail::read_double_word;
constexpr Word low=0x60010000, high=low+0x5000, entry=high-20;
enum class Mode {
    normal, subnormal, zero, zero_zero, sign_change, crossing, odd, early, late, range,
    guard, policy, serial, anchor, observed, trace, service, remap, late_remap, bounds,
    foreign, receipt, control, negative_zero, precision, direction, unbound, nested, count
};
void check(bool ok, const char *what) { if (!ok) throw std::logic_error(what); }
struct Result {
    std::vector<Word> sequence;
    std::vector<Snapshot> children;
    Snapshot exit{};
    SourceRuntimeMemory::Checkpoint memory;
    Word cursor{}, routed{};
    std::uint64_t writes{};
    std::uint16_t cw{};
    std::string error;
};

long double round_int(long double x, std::uint16_t &status) {
    long double y;
    asm volatile("frndint\n\tfnstsw %1" : "=t"(y), "=m"(status) : "0"(x));
    return y;
}
long double exp_fraction(long double x, std::uint16_t &status) {
    long double y;
    asm volatile("f2xm1\n\tfnstsw %1" : "=t"(y), "=m"(status) : "0"(x));
    return y;
}
long double scale(long double x, long double k, std::uint16_t &status) {
    long double y;
    asm volatile("fldt %3\n\tfldt %2\n\tfscale\n\tfnstsw %1\n\tfstpt %0\n\tfstp %%st(0)"
        : "=m"(y), "=m"(status) : "m"(x), "m"(k) : "st", "st(1)");
    return y;
}
void control(std::uint16_t cw) { asm volatile("fldcw %0" : : "m"(cw) : "memory"); }

struct Route {
    Result &out;
    Mode mode;
    void operator()(Live &s, Word target, Word site, bool tail) const {
        if (target==0x3320c9u) {
            check(!tail && site==0x37ce36u, "base load path");
            native_tu15_crt_pow::load_argument<true>(s,read_double_word,[](auto &,Word) -> long double {
                throw std::logic_error("unexpected extended input");
            });
            return;
        }
        out.sequence.insert(out.sequence.end(),{site,target,Word(tail)});
        out.children.push_back(Snapshot::capture(s));
        if ((mode==Mode::early && !tail) || (mode==Mode::late && tail) ||
            (mode==Mode::range && target==0x33216du)) {
            s.gp[3]^=0xcafeu;
            s.flags.logic(s.gp[3],4);
            s.xmm[2]=_mm_set1_ps(-0.5f);
            s.fp.st(0)=-s.fp.st(0);
            physics_step_detail::w(s.memory,s.observe,site,s.gp[4]-12,4,0x12345678);
            throw std::runtime_error("interrupted");
        }
        switch (target) {
        case 0x332084:
            native_tu15_crt_pow::exp2<true>(s,round_int,exp_fraction,scale);
            return;
        case 0x37cfd1:
            native_tu15_crt_pow::classify_integer_exponent<true>(s,read_double_word,round_int);
            if (mode==Mode::sign_change)
                physics_step_detail::w(s.memory,s.observe,site,s.gp[4]+15,1,0x80u);
            return;
        case 0x332122:
            native_tu15_crt_angle::restore_control<true>(s,control);
            return;
        case 0x332099:
            native_tu15_crt_angle::mask_control<true>(s,control);
            return;
        default: throw std::logic_error("unexpected power child");
        }
    }
};
struct World {
    Result *out;
    const Services *services;
    Mode mode;
    static bool matches(const Services::RequiredOwner &fn, const void *context) noexcept {
        const auto *w=fn.target<World>();
        return w && w->out==context;
    }
    void operator()(SourcePhysicsContactMemory &bank,const SourcePhysicsContactRuntimeCall &call,
                    SourcePhysicsWorldRuntimeAbi &abi,const SourcePhysicsContactRecordObserver &observer) const {
        check(!call.tail && call.target==0x37ce0cu,"core dispatch");
        ++out->routed;
        Live s{bank,observer,*services,Image::TitleUpdate15};
        s.load(abi);
        Route route{*out,mode};
        crt::Adapter<Live,Route> adapter{s,&out->cursor,nullptr,route};
        adapter.load();
        try { adapter.run(); }
        catch (...) { abi=s.save();throw; }
        abi=s.save();
    }
};
Word selected(Word value,Image image) {
    check(image==Image::TitleUpdate15,"image");
    switch (value) {
    case 0xf0567u:return 0xf1487u;
    case 0x379338u:return 0x37cde8u;
    case 0x37934fu:return 0x37cdffu;
    case 0x37935cu:return 0x37ce0cu;
    default:throw std::logic_error("unexpected vehicle selector");
    }
}
void dispatch(State &s, Word target, Word site, bool tail);
bool flip(State &) { return false; }
using Frame=native_vehicle_controller::Frame<selected,nullptr,dispatch,flip>;
void dispatch(State &s, Word target, Word site, bool tail) {
    if (target==0x37cde8u) Frame{s}.power(true);
    else s.required(site,target,tail);
}
bool enter(State &s,const steer::Owner &owner,const Services &services) {
    const auto *w=services.required_owner.target<World>();
    return steer::run<Live>(s,owner,services,Route{*w->out,w->mode});
}

// The original-image checker consumes a stream of input and output
// registers, live ST(0), the caller's stack and the seven ordered writes.
void packet(State &s, Word top, std::ostream &stream) {
    const auto abi=s.save();
    auto put=[&](const auto &v) {stream.write(reinterpret_cast<const char *>(&v),sizeof v);};
    put(abi.gp);
    put(abi.eflags);
    put(abi.xmm);
    put(Word(abi.floating_point->x87_control_word));
    put(Word(abi.x87_status));
    put(Word(abi.floating_point->mxcsr));
    put(Word(abi.x87_depth));
    stream.write(reinterpret_cast<const char *>(abi.x87.data()),10);
    std::array<std::byte,128> stack{};
    s.memory.read(top-64,stack);
    put(stack);
}

Result exercise(bool direct,Mode mode,unsigned seed,std::ostream *stream=nullptr) {
    Result result;
    SourceRuntimeMemory bank;
    std::mt19937 random(seed+0x379338);
    const Word top=low+0x2000u+(mode==Mode::crossing?8u:0x100u+(seed%4u)*4u+(mode==Mode::odd));
    auto mount=[&](Word base,Word bytes) {
        bank.mount(base,std::vector<std::byte>(bytes),SourceRuntimeMemory::Access::ReadWrite,"power");
    };
    mount(low,high-low);
    mount(0x473360,8);
    mount(native_crt_x87_pow_core::globals::kMathErrorFlagAddr,4);
    auto put=[&](Word at,auto value) { bank.write(at,std::as_bytes(std::span{&value,1})); };
    for (Word at=top-64;at<top+48;at+=4) put(at,Word(random()));
    put(0x473360,0.5);
    put(native_crt_x87_pow_core::globals::kMathErrorFlagAddr,Word(mode!=Mode::range));
    put(entry,Word(mode==Mode::receipt?0x10dd5c:0x10dd5d));
    Services live;
    bool trace=mode==Mode::trace;
    const std::array sites{mode==Mode::service?0x37ce36u:0x38846eu,0x21f590u,0x33b595u};
    live.instruction=[&](Word pc) {result.cursor=pc;};
    live.instruction_cursor={&result.cursor,&trace,nullptr,sites,std::this_thread::get_id(),
                             &live.instruction.target_type(),true,true};
    live.required_owner=World{&result,&live,mode};
    live.required_owner_policy={&live.required_owner.target_type(),std::this_thread::get_id(),
                                &result,World::matches};
    if (mode==Mode::foreign) live.required_owner_policy.executor={};
    Remap::Binding map[]{
        {0xf0554,0xf1474},{0xf0558,0xf1478},{0xf055e,0xf147e},
        {0xf0562,0xf1482},{0xf0567,0xf1487},{0xf1420,0xf2340},
        {0x379338,0x37cde8},{0x37933a,0x37cdea},{0x37933d,0x37cded},{0x37933f,0x37cdef},
        {0x379342,0x37cdf2},{0x379346,0x37cdf6},{0x37934a,0x37cdfa},{0x37934f,0x37cdff},{0x379352,0x37ce02}
    };
    if (mode==Mode::remap) ++map[5].value;
    auto bound=live;
    bound.instruction=Remap{&live,map};
    bound.required_owner=[&](auto &bank,auto call,auto &abi,const auto &o) {
        call.instruction=bound.instruction.target<Remap>()->find(call.instruction)->value;
        live.required_owner(bank,call,abi,o);
    };
    SourcePhysicsContactRecordObserver observer;
    if (mode==Mode::observed) observer=[&](const auto &ev) { result.sequence.push_back(ev.instruction); };
    State parent{bank,observer,bound,Image::TitleUpdate15};
    SourcePhysicsWorldRuntimeAbi abi{};
    for (auto &v:abi.gp) v=random();
    for (auto &x:abi.xmm) for (auto &v:x) v=static_cast<std::remove_reference_t<decltype(v)>>(random());
    abi.gp[4]=entry;
    abi.fs_base=random();
    abi.eflags=0x202|(random()&0x8d5u);
    abi.x87_status=((seed%8u)<<11)|(seed&63u);
    abi.floating_point=SourcePhysicsFactoryFloatingPoint{
        std::uint16_t(mode==Mode::control?0x37f:0x27f),0x1f80u|((seed%4u)<<13)};
    physics_step_detail::FpScope fp(*abi.floating_point);
    parent.load(abi);
    SourceRuntimeWriteSerial serial(bank,SourceRuntimeWriteSerial::Visibility::CallBoundary);
    std::optional<SourceRuntimeWriteSerial> watched;
    if (mode==Mode::serial) watched.emplace(bank);
    auto guard=[&](Word at,std::size_t) {result.sequence.push_back(at);};
    if (mode==Mode::guard) source_runtime_register_write_guard(bank,&guard,guard);
    steer::Owner owner{bank,serial,&mode,result.cursor,mode==Mode::bounds?top-35:low,high,
        [](const void *context,Word,std::size_t) noexcept {return *static_cast<const Mode*>(context)!=Mode::anchor;}};
    const auto valid=[](const void *context,const steer::Owner &,const Services &s) noexcept {
        return World::matches(s.required_owner,context) && s.required_owner.target<World>()->mode!=Mode::policy;
    };
    std::optional<steer::Scope> scope;
    if (direct && mode!=Mode::unbound) scope.emplace(owner,live,&result,valid,entry,enter);
    steer::Controller controller{parent};
    if (mode==Mode::late_remap) ++map[9].value;
    if (mode==Mode::direction) parent.other_flags|=0x400;
    parent.gp[4]=top;
    long double base=float(1u+random()%1024u)/512.0f;
    long double power=float(1u+random()%128u)/32.0f;
    if (mode==Mode::subnormal) base=std::bit_cast<float>(1u<<(seed%23));
    if (mode==Mode::zero || mode==Mode::zero_zero || mode==Mode::sign_change) base=0;
    if (mode==Mode::zero_zero) power=(seed&1u)?-0.L:0.L;
    if (mode==Mode::sign_change || (mode==Mode::zero && !(seed%4))) power=3;
    if (mode==Mode::normal && (seed&1u)) power=-power;
    if (mode==Mode::negative_zero) base=-0.L;
    if (mode==Mode::precision) base=1.L+0x1p-35L;
    if (stream) {
        put(top+0x18,static_cast<float>(base));
        put(top+0x1c,static_cast<float>(power));
        packet(parent,top,*stream);
    } else {
        parent.fp.push(base);
        parent.fp.push(power);
    }
    std::optional<steer::Scope> nested;
    if (mode==Mode::nested) nested.emplace(owner,live,&result,valid,entry,enter);
    try {
        Frame frame{parent};
        if (stream) frame.apply_steering_power();
        else frame.steering_power();
    }
    catch (const std::runtime_error &e) {result.error=e.what();}
    if (mode==Mode::guard) source_runtime_unregister_write_guard(bank,&guard);
    result.exit=Snapshot::capture(parent);
    result.memory=bank.checkpoint();
    result.writes=serial.load();
    result.cw=crt::read_control_word();
    if (stream) {
        check(result.error.empty() && result.routed==0 && result.cursor==0x37ce02u,"typed sample");
        packet(parent,top,*stream);
        const auto count=Word(result.writes-2); // Two input scalars were installed after the serial began.
        stream->write(reinterpret_cast<const char *>(&count),sizeof count);
        const steer::Arguments args{physics_vehicle_runtime_detail::double_word(base),
                                    physics_vehicle_runtime_detail::double_word(power)};
        steer::emit(top,args,[&](Word p,auto v) {
            stream->write(reinterpret_cast<const char *>(&p),sizeof p);
            stream->write(reinterpret_cast<const char *>(&v),sizeof v);
        });
    }
    return result;
}
} // namespace

int main(int argc,char **argv) try {
    if (argc==2 && std::string_view(argv[1])=="--samples") {
        for (auto mode : {Mode::normal,Mode::subnormal,Mode::zero,Mode::zero_zero,Mode::odd,Mode::crossing})
            for (unsigned i=0;i<32;++i) exercise(true,mode,i,&std::cout);
        return 0;
    }
    unsigned cases{},direct{},faults{},children{};
    check(!steer::exact_input(std::numeric_limits<long double>::infinity(),false) &&
          !steer::exact_input(std::numeric_limits<long double>::quiet_NaN(),false) &&
          !steer::exact_input(-1.L,true) && !steer::exact_input(0x1p-150L,false) &&
          !steer::exact_input(0x1p128L,false) && steer::exact_input(-0x1p-149L,false) &&
          steer::exact_input(std::numeric_limits<float>::max(),true),"input range");
    for (unsigned m=0;m<unsigned(Mode::count);++m) for (unsigned i=0;i!=32;++i) {
        const auto mode=Mode(m);
        const auto expected=exercise(false,mode,i);
        const auto actual=exercise(true,mode,i);
        const bool typed=!steer::reference() && m<unsigned(Mode::guard);
        if (expected.routed!=1 || actual.routed==unsigned(typed) ||
            !expected.exit.same(actual.exit) || expected.sequence!=actual.sequence ||
            expected.children.size()!=actual.children.size() || expected.memory!=actual.memory ||
            expected.error!=actual.error || expected.cursor!=actual.cursor ||
            expected.writes!=actual.writes || expected.cw!=actual.cw) {
            std::cerr<<"mode="<<m<<" seed="<<i<<" routed="<<actual.routed
                     <<" state="<<expected.exit.same(actual.exit)<<" sequence="<<(expected.sequence==actual.sequence)
                     <<" memory="<<(expected.memory==actual.memory)<<" writes="<<expected.writes<<"/"<<actual.writes
                     <<" status="<<expected.exit.fp.status<<"/"<<actual.exit.fp.status
                     <<" cursor="<<expected.cursor<<"/"<<actual.cursor<<" error="<<actual.error<<'\n';
            return 1;
        }
        for (unsigned j=0;j!=actual.children.size();++j) {
            if (!actual.children[j].same(expected.children[j])) {
                std::cerr<<"child="<<j<<" mode="<<m<<" seed="<<i<<" status="<<expected.children[j].fp.status
                         <<"/"<<actual.children[j].fp.status<<'\n';
                return 1;
            }
        }
        check((actual.error=="interrupted")==(mode==Mode::early || mode==Mode::late || mode==Mode::range),
              "interruption");
        check(!actual.error.empty() || actual.cursor==0x37ce02,"return cursor");
        ++cases;
        direct+=typed;
        faults+=!actual.error.empty();
        children+=actual.children.size();
    }
    std::cout<<"TU1.5 steering comparisons="<<cases<<" typed="<<direct<<" faults="<<faults
             <<" children="<<children<<'\n';
} catch (const std::exception &e) { std::cerr<<e.what()<<'\n';return 1; }
