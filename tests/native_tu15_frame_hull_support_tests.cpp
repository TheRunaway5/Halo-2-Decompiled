// Full physical TU1.5 313390 -> swept support -> box support.
#include "native_tu15_motion_transfer_common.hpp"
#include "physics/runtime/native_tu15_frame_hull_support_kernel.hpp"
#include "physics/runtime/native_tu15_swept_support_world.hpp"
#include "physics/runtime/native_tu15_solver_hull_support_pair_source_owner.hpp"
#include "physics/runtime/native_tu15_box_shape_support_source_owner.hpp"
#include "physics/runtime/native_tu15_live_support_fp_scope.hpp"
#include "hull_owners.inc"

namespace {
using namespace motion_transfer_test;
namespace step = native_frame_hull_support;
namespace live = native_split_physics_live_support_tu15_generated;
constexpr auto image = SourcePhysicsContactImage::TitleUpdate15;
enum class Mode {
    ordinary, observer, trace, second_trace, guard, stopped_store, per_store,
    stale, unsealed, executor, nested, composed, resets, dirty_fp, nonzero_top, direction,
    shortened, unaligned, receipt, absent, alternate_owner, alternate_target, alternate_box,
    bad_direction, bad_extent, stopped_first, stopped_second, stopped_box, rewrite, no_box, no_swept,
    end
};

struct Fixture {
    SourceRuntimeMemory bank;
    Services services;
    Abi input{};
    Observer observer;
    Mode mode;
    bool trace{}, other_trace{}, nested_caller_frame{}, guarded{};
    unsigned execution_depth = 1;
    std::vector<Word> vehicle_input_resets, events;
    std::vector<Store> observed;
    Word pc{}, routed{};
    const Serial *serial{};
    std::vector<Abi> edges;
    unsigned direct{}, boxes{};
    bool capture{true};
    struct Required {
        Fixture *self;
        void operator()(SourcePhysicsContactMemory &memory, const SourcePhysicsContactRuntimeCall &call,
                        Abi &abi, const Observer &o) const {
            require(&memory == &self->bank && !call.tail, "wrong checked route");
            ++self->routed;
            if (self->capture) self->edges.push_back(abi);
            if (call.target == 0x2e5db0u) {
                require(call.instruction == 0x3133abu || call.instruction == 0x313425u, "wrong support site");
                physics_step_detail::FpScope controls(*abi.floating_point);
                ObservedWorldState state{memory,o,self->services,image};
                state.selected_observation_pcs = true;
                state.load(abi);
                try { run_2e22b0(state); }
                catch (...) { abi = state.save(); throw; }
                abi = state.save();
            } else if (call.target == 0x306790u) {
                require(call.instruction == 0x2e22c9u, "wrong box site");
                native_live_support::FpScope controls(*abi.floating_point);
                live::LiveState state{memory,o,self->services,image};
                state.load(abi);
                try { live::run_306790(state); }
                catch (...) { abi = state.save(); throw; }
                abi = state.save();
            } else {
                require((self->mode == Mode::alternate_target && call.target == 0x1f6610u) ||
                        (self->mode == Mode::alternate_box && call.target == 0x2e7d90u), "wrong replacement");
                abi.gp[4] += 12u;
                abi.gp[0] = 0x55aaa55au;
            }
            if (self->capture) self->edges.push_back(abi);
        }
        static bool matches(const Services::RequiredOwner &fn, const void *expected) noexcept {
            const auto *route = fn.target<Required>();
            return route && route->self == expected;
        }
    };
    static bool valid_frame_transfer(const void *self, const native_frame_tick::Owner &owner,
                                     const Services &services) noexcept {
        const auto &f = *static_cast<const Fixture *>(self);
        return f.mode != Mode::stale && owner.receipts == &f && &owner.bank == &f.bank &&
               &owner.serial == f.serial && &owner.cursor == &f.pc && &services == &f.services &&
               services.immutable_instruction_cursor.identifies(services);
    }
    explicit Fixture(const Json &row, Mode test) : mode(test) {
        input.gp = row.at("gp");
        input.xmm = row.at("xmm");
        input.eflags = row.at("eflags");
        input.fs_base = 0x44556677u;
        floating(input,row.at("before_fp"));
        for (const auto &region : row.at("banks")) {
            auto bytes = decode(region.at("before"));
            const Word base = region.at("address");
            if (test == Mode::bad_extent && base == 0x61000000u) {
                bank.mount(base,std::span(bytes).first(0x310),Access::ReadWrite,"shape");
                bank.mount(base+0x320,std::span(bytes).subspan(0x320),Access::ReadWrite,"shape data");
            } else bank.mount(base,bytes,Access::ReadWrite,"hull fixture");
        }
        if (test == Mode::alternate_target) {
            put(0x61000280u,0x61000800u); put(0x61000830u,0x1f6610u);
        }
        if (test == Mode::alternate_box) put(0x4620c0u,0x2e7d90u);
        if (test == Mode::bad_direction) put(input.gp[4]+4u,0x10000000u);
        trace = test == Mode::trace;
        other_trace = test == Mode::second_trace;
        services.instruction = [this](Word cursor) {
            pc = cursor;
            if (trace || other_trace) events.push_back(cursor);
        };
        services.instruction_cursor = {&pc,&trace,&other_trace,literal_sites,std::this_thread::get_id(),
                                       &services.instruction.target_type(),true,true};
        services.required_owner = Required{this};
        services.required_owner_policy = {&services.required_owner.target_type(),std::this_thread::get_id(),
                                          this,&Required::matches};
        if (test == Mode::executor) services.required_owner_policy.executor = {};
        if (test == Mode::alternate_owner)
            services.required_owner = [this](auto &m, const auto &c, Abi &a, const auto &o) {
                Required{this}(m,c,a,o);
                a.gp[0] ^= 0x44440000u;
            };
        if (test != Mode::unsealed) PhysicsLiveWorldTu15::seal(services);
        if (test == Mode::observer) observer = [this](const Store &e) { observed.push_back(e); };
        if (test == Mode::rewrite) observer = [this](const Store &e) {
            observed.push_back(e);
            const Word top = ((input.gp[4]-4u)&~15u)-32u;
            if (e.instruction == 0x3133abu) {
                put(top-4u,0x61000900u);
                put(top-8u,0x61000910u);
            }
            if (e.instruction == 0x2e5dc9u) {
                put(top-36u,0x61000920u);
                put(top-40u,0x61000930u);
            }
        };
        if (test == Mode::guard || test == Mode::stopped_store || test == Mode::stopped_box ||
            test == Mode::stopped_first || test == Mode::stopped_second) {
            source_runtime_register_write_guard(bank,this,[this](Word addr,std::size_t size) {
                events.insert(events.end(), {pc,addr,Word(size)});
                if ((mode == Mode::stopped_store && pc == 0x30679du) ||
                    (mode == Mode::stopped_first && pc == 0x3133abu) ||
                    (mode == Mode::stopped_second && pc == 0x31341du) ||
                    (mode == Mode::stopped_box && pc == 0x2e5dc9u))
                    throw std::runtime_error("guarded hull save");
            });
            guarded = true;
        }
        if (test == Mode::nested) execution_depth = 2;
        if (test == Mode::composed) nested_caller_frame = true;
        if (test == Mode::resets) vehicle_input_resets.push_back(4);
        if (test == Mode::dirty_fp) { input.x87_depth = 1; input.x87[0] = -1.25L; }
        if (test == Mode::nonzero_top) input.x87_status |= 0x800;
        if (test == Mode::direction) input.eflags |= 0x400;
        if (test == Mode::unaligned) put(input.gp[4]+4u,0x61000304u);
    }
    void put(Word address, Word value) {
        bank.write(address,std::as_bytes(std::span(&value,1)));
    }
    ~Fixture() {
        if (guarded) source_runtime_unregister_write_guard(bank,this);
    }
    struct Result {
        Abi abi;
        SourceRuntimeMemory::Checkpoint memory;
        std::uint64_t stores;
        std::string stop;
    };
    static bool transfer(WorldState &state, step::Ticket &ticket) {
        auto *self = state.services.required_owner.target<Required>()->self;
        self->edges.push_back(state.save());
        const bool box = ticket.args.site == step::box;
        ++(box ? self->boxes : self->direct);
        const bool ok = (box ? step::enter_box : step::enter_world)(state,ticket);
        require(ok, "typed owner refused");
        self->edges.push_back(state.save());
        return true;
    }
    native_frame_tick::Owner permit(Serial &writes) {
        serial = &writes;
        return {bank,writes,this,pc,mode == Mode::shortened ? input.gp[4]-28u : stack,stack+4096,
             [](const void *ctx, Word, std::size_t) noexcept {
                 return static_cast<const Fixture *>(ctx)->mode != Mode::receipt;
             }};
    }
    Result run(bool enable) {
        physics_step_detail::FpScope controls(*input.floating_point);
        Serial writes(bank, Serial::Visibility::CallBoundary);
        std::optional<Serial> extra;
        if (mode == Mode::per_store) extra.emplace(bank);
        const auto owner = permit(writes);
        live::LiveState s{bank,observer,services,image};
        s.load(input);
        std::optional<step::Scope<Fixture>> step_scope;
        if (enable) step_scope.emplace(owner,services,*this,
                mode == Mode::absent || mode == Mode::no_swept ? nullptr : transfer,
                mode == Mode::absent || mode == Mode::no_box ? nullptr : transfer);
        std::string stop;
        try { live::run_313390(s); }
        catch (const native_mopp_ray_caller_detail::AlignedLoadFault &f) {
            stop = Json{f.instruction,f.address,f.execution_eflags,f.saved_eflags}.dump();
        }
        catch (const std::exception &e) { stop = e.what(); }
        return {s.save(),bank.checkpoint(),writes.load(),stop};
    }

    void stale() {
        physics_step_detail::FpScope controls(*input.floating_point);
        Serial writes(bank, Serial::Visibility::CallBoundary);
        const auto owner = permit(writes);
        live::LiveState s{bank,observer,services,image};
        step::Scope scope(owner,services,*this,step::enter_world,step::enter_box);
        constexpr Word top = stack + 0x700u;
        for (auto site : {step::first,step::second,step::box}) {
            s.load(input);
            const auto direction = site == step::second ? top+16u : 0x61000500u;
            const step::Arguments args{site,top,direction,0x61000600u};
            s.gp[4] = top;
            pc = site;
            step::Ticket ticket;
            ticket.begin(s,args);
            require(!ticket.provider,"stale preparation cursor admitted");
            pc = site == step::first ? 0x3133a7u : site == step::second ? 0x3133c3u : 0x2e5dc5u;
            ticket.begin(s,args);
            require(ticket.provider,"valid preparation cursor refused");
            step::Ticket nested;
            nested.begin(s,args);
            require(!nested.provider,"reentrant preparation admitted");
            s.gp[4] = top-12u;
            s.gp[site == step::second ? 0u : 3u] = direction;
            s.gp[site == step::second ? 3u : 7u] = args.output;
            pc = site+1u;
            require(!ticket.consume(s,site == step::box ? 0x306790u : 0x2e5db0u,site) &&
                    !ticket.provider,"stale CALL cursor admitted");
        }
        require(writes.load()==0,"admission alone changed memory");
    }

    // A real observer always declines the fast path. Feed the actual two
    // child entries to the integer frame with a test-only store recorder.
    void witness(const Json &row, unsigned index) {
        auto abi = input;
        const auto &edge = row.at("edges")[index];
        abi.gp = edge.at("gp"); abi.eflags = edge.at("eflags");
        abi.xmm = edge.at("xmm"); floating(abi,edge.at("fp"));
        unsigned prefix = 0, remaining = index==1 ? 1 : 2;
        for (const auto &store : row.at("writes")) {
            bank.write(store.at("address").get<Word>(),decode(store.at("written")));
            ++prefix;
            if (store.at("instruction")==0x2e5dc9u && --remaining==0u) break;
        }
        require(!remaining,"missing box call");
        physics_step_detail::FpScope controls(*abi.floating_point);
        WorldState state{bank,observer,services,image};
        state.load(abi);
        using namespace native_box_shape_support_detail;
        using Io = native_mopp_ray_caller_detail::DirectIo;
        Noop before;
        Frame<WorldState,Noop,Publication::retained,Io> frame{state,before,Io{}};
        const auto &args = edge.at("arguments");
        frame.run(step::Arguments{step::box,abi.gp[4]+12u,args[0],args[1]});
        require(observed.size()==6,"wrong prepared box store count");
        for (const auto &event : observed) {
            const auto &store = row.at("writes")[prefix++];
            require(event==Store{store.at("instruction"),store.at("address"),decode(store.at("before")),
                                 decode(store.at("written"))},"prepared box store changed");
        }
    }

    double bench(unsigned mode, unsigned count) {
        physics_step_detail::FpScope controls(*input.floating_point);
        Serial writes(bank, Serial::Visibility::CallBoundary);
        const auto owner = permit(writes);
        live::LiveState s{bank,observer,services,image};
        s.load(input);
        capture = false;
        std::optional<step::Scope<Fixture>> step_scope;
        if (mode) step_scope.emplace(owner,services,*this,
            (mode&1u) ? step::enter_world : nullptr, (mode&2u) ? step::enter_box : nullptr);
        const auto clock = [] {
            timespec value{};
            clock_gettime(CLOCK_THREAD_CPUTIME_ID,&value);
            return double(value.tv_sec)*1e9+double(value.tv_nsec);
        };
        const auto start = clock();
        for (unsigned i=0; i<count; ++i) {
            s.gp = input.gp;
            live::run_313390(s);
        }
        const auto end = clock();
        require(routed == (mode==3 ? 0u : mode ? 2u*count : 4u*count), "wrong benchmark route");
        return (end-start)/count;
    }
};

void physical(const Json &row, Fixture &actual, const Fixture::Result &result, const Fixture &observed) {
    Abi expected = actual.input;
    expected.gp = row.at("final_gp"); expected.eflags = row.at("final_eflags");
    expected.xmm = row.at("final_xmm"); floating(expected,row.at("final_fp"));
    if (!same(expected,result.abi)) {
        differences(expected,result.abi);
        throw std::runtime_error("Xbox hull exit state differs");
    }
    require(actual.edges.size() == 8,"missing physical boundary");
    unsigned n = 0;
    for (const auto &edge : row.at("edges")) {
        expected.gp = edge.at("gp"); expected.eflags = edge.at("eflags");
        expected.xmm = edge.at("xmm"); floating(expected,edge.at("fp"));
        if (!same(expected,actual.edges.at(n))) {
            differences(expected,actual.edges.at(n));
            std::cerr << "edge " << n << '\n';
            throw std::runtime_error("physical hull boundary differs");
        }
        ++n;
    }
    std::vector<Store> original;
    for (const auto &w : row.at("writes"))
        original.push_back({w.at("instruction"),w.at("address"),decode(w.at("before")),decode(w.at("written"))});
    require(original == observed.observed && original.size() == result.stores, "Xbox hull ordered stores differ");
    for (const auto &region : row.at("banks")) {
        auto expected_bytes = decode(region.at("after"));
        std::vector<std::byte> bytes(expected_bytes.size());
        actual.bank.read(region.at("address").get<Word>(),bytes);
        require(bytes == expected_bytes,"Xbox hull bank differs");
    }
}
} // namespace

int main(int argc, char **argv) try {
    require(argc == 2 || argc == 3, "expected physical cases");
    const auto rows = Json::parse(std::ifstream(argv[1]));
    if (argc == 3) {
        Json results;
        for (const auto &[label,which,mode] : {std::tuple{"finite",0u,3u},{"zero",1u,3u},
                                             {"world_only",0u,1u},{"box_only",0u,2u}}) {
            auto &pairs = results[label] = Json::array();
            for (unsigned n=0;n<31;++n) {
                Fixture before(rows[which],Mode::ordinary), after(rows[which],Mode::ordinary);
                double a,b;
                auto time = [&](bool direct) {
                    return (direct ? after : before).bench(direct ? mode : 0u, 640);
                };
                if (n%2) { b = time(true); a = time(false); }
                else { a = time(false); b = time(true); }
                if (n) pairs.push_back({a,b});
            }
        }
        std::cout << results << '\n';
        return 0;
    }
    if (!step::reference()) Fixture(rows[0],Mode::ordinary).stale();
    unsigned pairs{}, swept{}, boxes{}, stopped{}, checked{}, ordered{};
    for (const auto &row : rows) {
        const auto id = row.at("id").get<unsigned>();
        Fixture observed(row, Mode::observer);
        const auto visible = observed.run(true);
        require(visible.stop.empty() && observed.routed == 4, "observer escaped checked owner");
        for (unsigned n=0; n<(id<8 ? unsigned(Mode::end) : 1u); ++n) {
            const auto mode = Mode(n);
            Fixture before(row,mode), after(row,mode);
            const auto a = before.run(false), b = after.run(true);
            if (!same(a.abi,b.abi) || a.memory != b.memory || a.stores != b.stores ||
                a.stop != b.stop || before.pc != after.pc || before.events != after.events ||
                before.observed != after.observed || before.edges.size() != after.edges.size() ||
                !std::equal(before.edges.begin(),before.edges.end(),after.edges.begin(),same)) {
                differences(a.abi,b.abi);
                std::cerr << "case " << id << " mode " << n << " stops [" << a.stop << "][" << b.stop << "] "
                          << before.edges.size() << '/' << after.edges.size() << ' ' << before.pc << '/' << after.pc << '\n';
                throw std::runtime_error("checked owner differs");
            }
            if (mode == Mode::ordinary) {
                require(b.stop.empty() && b.memory == visible.memory && same(visible.abi,b.abi),
                        "ordinary path differs from observed path");
                try {
                    physical(row,after,b,observed);
                    Fixture(row,Mode::observer).witness(row,1);
                    Fixture(row,Mode::observer).witness(row,5);
                }
                catch (...) { std::cerr << "case " << id << '\n'; throw; }
                ordered += b.stores;
                if (!step::reference())
                    require(after.direct==2 && after.boxes==2 && !after.routed,"missing hull admission");
            }
            if (!step::reference()) {
                if (mode==Mode::alternate_target)
                    require(after.direct==1 && after.boxes==1 && after.routed==1, "lost second polygon");
                if (mode==Mode::alternate_box || mode==Mode::no_box)
                    require(after.direct==2 && !after.boxes && after.routed==2, "wrong checked child");
                if (mode==Mode::no_swept)
                    require(!after.direct && after.boxes==2 && after.routed==2, "wrong checked World");
            }
            if (mode == Mode::rewrite) {
                const auto &writes = after.observed;
                require(b.stop.empty() && writes.at(12).written == decode("00090061") &&
                        writes.at(13).written == decode("10090061") && writes.at(16).address == 0x61000920u,
                        "callback arguments ignored");
            }
            ++pairs;
            swept += after.direct;
            boxes += after.boxes;
            checked += after.routed;
            stopped += !b.stop.empty();
            require(!step::Provider::current, "retained provider");
        }
    }
    std::cout << Json{{"pairs",pairs},{"swept",swept},{"boxes",boxes},{"checked",checked},{"stops",stopped},
                      {"physical",rows.size()},{"ordered",ordered}} << '\n';
    return 0;
} catch (const std::exception &e) {
    std::cerr << e.what() << '\n';
    return 1;
}
