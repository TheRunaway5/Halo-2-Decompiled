// 2E5E9E through 306760 and 306690, including both actual FP stages.
// Test with the genuine virtual target, changed targets and checked storage.
#include "native_tu15_motion_transfer_common.hpp"
#include "physics/runtime/native_tu15_component_updates.hpp"
#include "physics/runtime/native_tu15_frame_convex_bounds_kernel.hpp"
#include "physics/runtime/native_tu15_live_support_fp_scope.hpp"
#include "bounds_owners.inc"

namespace {
using namespace motion_transfer_test;
namespace step = native_frame_convex_bounds;
namespace live = native_split_physics_live_support_tu15_generated;
constexpr auto image = SourcePhysicsContactImage::TitleUpdate15;
enum class Mode {
    ordinary, observer, trace, second_trace, guard, stopped_store, per_store,
    stale, unsealed, executor, nested, composed, resets, dirty_fp, nonzero_top, direction,
    shortened, unaligned, displaced, receipt, absent, alternate_owner, alternate_target,
    bad_matrix, bad_radius, stopped_first, stopped_second, rewrite, canonical,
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
    std::optional<Abi> child, resume;
    bool capture{true};
    struct Required {
        Fixture *self;
        void operator()(SourcePhysicsContactMemory &memory, const SourcePhysicsContactRuntimeCall &call,
                        Abi &abi, const Observer &o) const {
            require(&memory == &self->bank && !call.tail && call.instruction == 0x2e239eu, "wrong checked route");
            if (self->mode == Mode::alternate_target) {
                require(call.target == 0x11223344u,"wrong replacement");
                ++self->routed;
                abi.gp[4] += 16u;
                self->put(self->input.gp[1]+0x34,0u);
                return;
            }
            require(call.target == 0x306760u,"wrong virtual target");
            ++self->routed;
            if (self->capture) self->child = abi;
            native_live_support::FpScope scope(*abi.floating_point);
            live::LiveState state{memory,o,self->services,image};
            state.load(abi);
            try { live::run_306760(state); }
            catch (...) { abi = state.save(); throw; }
            abi = state.save();
            if (self->capture) self->resume = abi;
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
            if (test == Mode::bad_radius && base == 0x61000000u) {
                bank.mount(base,std::span(bytes).first(0x20c),Access::ReadWrite,"shape");
                bank.mount(base+0x210,std::span(bytes).subspan(0x210),Access::ReadWrite,"shape data");
            } else bank.mount(base,bytes,Access::ReadWrite,"bounds fixture");
        }
        if (test == Mode::alternate_target) put(0x4620a8u,0x11223344u);
        if (test == Mode::bad_matrix) put(input.gp[4]+4u,0x10000000u);
        if (test == Mode::displaced) put(input.gp[4]+4u,((input.gp[4]-4)&~15u)-0x50u);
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
            if (e.instruction == 0x2e5e9eu) {
                put(top+8u,0x40a00000u);
                put(top+12u,0x61000900u);
            }
            if (e.instruction == 0x30676cu) put(top+4u,0x61000310u);
        };
        if (test == Mode::guard || test == Mode::stopped_store ||
            test == Mode::stopped_first || test == Mode::stopped_second) {
            source_runtime_register_write_guard(bank,this,[this](Word addr,std::size_t size) {
                events.insert(events.end(), {pc,addr,Word(size)});
                if ((mode == Mode::stopped_store && pc == 0x306770u) ||
                    (mode == Mode::stopped_first && pc == 0x30676bu) ||
                    (mode == Mode::stopped_second && pc == 0x30676cu))
                    throw std::runtime_error("guarded convex save");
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
    static void direct(WorldState &state, const step::Call &args) {
        auto *self = state.services.required_owner.target<Required>()->self;
        self->child = state.save();
        step::enter(state,args);
        self->resume = state.save();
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
        motion::ObservedWorldState s{bank,observer,services,image};
        s.selected_observation_pcs = mode != Mode::canonical;
        s.load(input);
        std::optional<step::Scope<Fixture>> step_scope;
        if (enable) step_scope.emplace(owner,services,*this,mode == Mode::absent ? nullptr : direct);
        std::string stop;
        try { motion::run_2e2380(s); } catch (const std::exception &e) { stop = e.what(); }
        return {s.save(),bank.checkpoint(),writes.load(),stop};
    }

    void witness(const Json &row) {
        // The normal observer takes the checked route. Also exercise the
        // prepared child directly with an observation-only store recorder.
        auto abi = input;
        const auto &edge = row.at("child");
        abi.gp = edge.at("gp"); abi.eflags = edge.at("eflags");
        abi.xmm = edge.at("xmm"); floating(abi,edge.at("fp"));
        unsigned prefix = 0;
        for (const auto &w : row.at("writes")) {
            bank.write(w.at("address").get<Word>(),decode(w.at("written")));
            ++prefix;
            if (w.at("instruction") == 0x2e5e9eu) break;
        }
        require(prefix == 7,"unexpected parent setup");
        physics_step_detail::FpScope controls(*abi.floating_point);
        motion::ObservedWorldState s{bank,observer,services,image};
        s.selected_observation_pcs = true;
        s.load(abi);
        const auto &args = edge.at("arguments");
        step::enter(s,step::Call{args[2],args[1],args[0],0x306760u});
        require(observed.size() == 16u,"wrong prepared child stores");
        for (const auto &value : observed) {
            const auto &w = row.at("writes")[prefix++];
            require(value == Store{w.at("instruction"),w.at("address"),decode(w.at("before")),
                                   decode(w.at("written"))},"prepared store changed");
        }
    }
    double bench(bool enabled, unsigned count) {
        physics_step_detail::FpScope controls(*input.floating_point);
        Serial writes(bank, Serial::Visibility::CallBoundary);
        const auto owner = permit(writes);
        motion::ObservedWorldState s{bank,observer,services,image};
        s.selected_observation_pcs = mode != Mode::canonical;
        s.load(input);
        capture = false;
        std::optional<step::Scope<Fixture>> step_scope;
        if (enabled) step_scope.emplace(owner,services,*this,step::enter);
        const auto clock = [] {
            timespec value{};
            clock_gettime(CLOCK_THREAD_CPUTIME_ID,&value);
            return double(value.tv_sec)*1e9+double(value.tv_nsec);
        };
        const auto start = clock();
        for (unsigned i=0; i<count; ++i) {
            s.gp = input.gp;
            motion::run_2e2380(s);
        }
        const auto end = clock();
        require(routed == (enabled ? 0 : count), "wrong benchmark route");
        return (end-start)/count;
    }
};

void physical(const Json &row, Fixture &actual, const Fixture::Result &result, const Fixture &observed) {
    Abi expected = actual.input;
    expected.gp = row.at("final_gp"); expected.eflags = row.at("final_eflags");
    expected.xmm = row.at("final_xmm"); floating(expected,row.at("final_fp"));
    if (!same(expected,result.abi)) {
        differences(expected,result.abi);
        throw std::runtime_error("Xbox bounds exit state differs");
    }
    const auto &call = row.at("child");
    expected.gp = call.at("gp"); expected.eflags = call.at("eflags"); expected.xmm = call.at("xmm");
    floating(expected,call.at("fp"));
    require(actual.child.has_value(),"missing child entry");
    require(same(expected,*actual.child),"physical virtual child entry differs");
    const auto &resume = row.at("resume");
    expected.gp = resume.at("gp"); expected.eflags = resume.at("eflags");
    expected.xmm = resume.at("xmm"); floating(expected,resume.at("fp"));
    if (!actual.resume || !same(expected,*actual.resume)) {
        if (actual.resume) differences(expected,*actual.resume);
        throw std::runtime_error("physical virtual child exit differs");
    }
    std::vector<Store> original;
    for (const auto &w : row.at("writes"))
        original.push_back({w.at("instruction"),w.at("address"),decode(w.at("before")),decode(w.at("written"))});
    require(original == observed.observed && original.size() == result.stores, "Xbox bounds ordered stores differ");
    for (const auto &region : row.at("banks")) {
        auto expected_bytes = decode(region.at("after"));
        std::vector<std::byte> bytes(expected_bytes.size());
        actual.bank.read(region.at("address").get<Word>(),bytes);
        require(bytes == expected_bytes,"Xbox bounds bank differs");
    }
}
} // namespace

int main(int argc, char **argv) try {
    require(argc == 2 || argc == 3, "expected physical cases");
    const auto rows = Json::parse(std::ifstream(argv[1]));
    if (argc == 3) {
        Json results;
        for (unsigned which : {0u,1u}) {
            auto &pairs = results[which ? "stationary" : "moving"] = Json::array();
            for (unsigned n=0;n<31;++n) {
                Fixture before(rows[which],Mode::ordinary), after(rows[which],Mode::ordinary);
                double a,b;
                auto time = [&](bool direct) {
                    return (direct ? after : before).bench(direct, 640);
                };
                if (n%2) { b = time(true); a = time(false); }
                else { a = time(false); b = time(true); }
                if (n) pairs.push_back({a,b});
            }
        }
        std::cout << results << '\n';
        return 0;
    }
    unsigned pairs{}, direct{}, stopped{}, checked{}, ordered{};
    for (const auto &row : rows) {
        const auto id = row.at("id").get<unsigned>();
        {
            Fixture observed(row, Mode::observer);
            const auto visible = observed.run(true);
            require(visible.stop.empty() && observed.routed == 1, "observer escaped checked owner");
            for (unsigned n=0; n<(id<12 ? unsigned(Mode::end) : 1u); ++n) {
                const auto mode = Mode(n);
                Fixture before(row,mode), after(row,mode);
                const auto a = before.run(false), b = after.run(true);
                if (!same(a.abi,b.abi) || a.memory != b.memory || a.stores != b.stores ||
                    a.stop != b.stop || before.pc != after.pc || before.events != after.events ||
                    before.observed != after.observed || bool(before.child) != bool(after.child) || bool(before.resume) != bool(after.resume) ||
                    (before.resume && !same(*before.resume,*after.resume)) ||
                    (before.child && !same(*before.child,*after.child))) {
                    differences(a.abi,b.abi);
                    std::cerr << "case " << id << " mode " << n << " " << a.stop << '/' << b.stop << '\n';
                    throw std::runtime_error("checked owner differs");
                }
                const bool ordinary = mode == Mode::ordinary && (id%20 < 12 || id%20 > 15);
                const bool may = ordinary || mode == Mode::bad_matrix || mode == Mode::bad_radius;
                if (before.routed != 1 || after.routed != (step::reference() || !may)) {
                    std::cerr << "case " << id << " mode " << n << " routed " << before.routed << '/' << after.routed << '\n';
                    throw std::runtime_error("wrong admission");
                }
                if (mode == Mode::rewrite) {
                    const auto &writes = after.observed;
                    require(b.stop.empty() && writes.at(7).instruction == 0x30676bu &&
                            writes.at(7).written == decode("00090061") &&
                            writes.at(11).instruction == 0x306778u && writes.at(11).written == decode("10030061"),
                            "callback did not replace output and transform");
                    // The fourth physical case has a zero shape radius.
                    if (id == 3) require(writes.at(9).instruction == 0x306770u &&
                                         writes.at(9).written == decode("0000a040"), "callback margin ignored");
                }
                if (mode == Mode::ordinary) {
                    require(b.stop.empty() && b.memory == visible.memory && same(visible.abi,b.abi),
                            "ordinary path differs from observed path");
                    try {
                        physical(row,after,b,observed);
                        Fixture(row,Mode::observer).witness(row);
                    } catch (...) { std::cerr << "case " << id << '\n'; throw; }
                    ordered += b.stores;
                }
                ++pairs;
                direct += !after.routed;
                checked += after.routed;
                stopped += !b.stop.empty();
                require(!step::Provider::current, "retained provider");
            }
        }
    }
    std::cout << Json{{"pairs",pairs},{"direct",direct},{"checked",checked},{"stops",stopped},
                      {"physical",rows.size()},{"ordered",ordered}} << '\n';
    return 0;
} catch (const std::exception &e) {
    std::cerr << e.what() << '\n';
    return 1;
}
