// Compare both unobserved lookup policies and the observed checked path
// against the physical TU1.5 caller, iterator, and two-level search.
#include "native_tu15_motion_transfer_common.hpp"
#include "gameplay/objects/native_tu15_record_iterator_start.hpp"
#include "physics/runtime/native_tu15_record_iterator.hpp"
#include "physics/runtime/native_tu15_record_search.hpp"
#include "physics/runtime/native_tu15_frame_record_step_kernel.hpp"
#include "physics/runtime/native_tu15_live_support_fp_scope.hpp"
#include "physics/runtime/native_tu15_frame_search_kernel.hpp"
#include "record_step_owners.inc"

namespace {
using namespace motion_transfer_test;
namespace step = native_frame_record_step;
namespace live = native_split_physics_live_support_tu15_generated;
constexpr auto image = SourcePhysicsContactImage::TitleUpdate15;
enum class Mode {
    ordinary, observer, trace, second_trace, guard, stopped_store, per_store,
    stale, unsealed, executor, nested, composed, resets, dirty_fp, nonzero_top, direction,
    shortened, unaligned, displaced, receipt, absent, alternate_owner, bad_jump, failed_index,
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
    std::optional<Abi> child;
    bool capture{true};
    struct Required {
        Fixture *self;
        void operator()(SourcePhysicsContactMemory &memory, const SourcePhysicsContactRuntimeCall &call,
                        Abi &abi, const Observer &o) const {
            require(&memory == &self->bank && !call.tail && call.target == 0x1e5250u &&
                    call.instruction == 0x1d3fb6u, "wrong checked route");
            ++self->routed;
            if (self->capture) self->child = abi;
            native_live_support::FpScope scope(*abi.floating_point);
            live::LiveState state{memory,o,self->services,image};
            state.load(abi);
            try { live::run_1e5250(state); }
            catch (...) { abi = state.save(); throw; }
            abi = state.save();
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
        auto entries = decode(row.at("branch"));
        if (test == Mode::bad_jump)
            for (auto &b : entries) b = std::byte{0x7d};
        bank.mount(0x1e5350u, entries, Access::ReadOnly, "jump table");
        for (const auto &region : row.at("banks")) {
            auto bytes = decode(region.at("before"));
            const Word base = region.at("address");
            if (test == Mode::failed_index && base == 0x61000000u) {
                // A non-empty definition points outside the mounted rows.
                const Word missing = 0x34000000u;
                std::memcpy(bytes.data()+0x258, &missing, 4);
            }
            bank.mount(base, bytes, Access::ReadWrite, "iterator fixture");
        }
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
        if (test == Mode::guard || test == Mode::stopped_store) {
            source_runtime_register_write_guard(bank,this,[this](Word addr,std::size_t size) {
                events.insert(events.end(), {pc,addr,Word(size)});
                if (mode == Mode::stopped_store && pc == 0x1e5257u) throw std::runtime_error("guarded index");
            });
            guarded = true;
        }
        if (test == Mode::nested) execution_depth = 2;
        if (test == Mode::composed) nested_caller_frame = true;
        if (test == Mode::resets) vehicle_input_resets.push_back(4);
        if (test == Mode::dirty_fp) { input.x87_depth = 1; input.x87[0] = -1.25L; }
        if (test == Mode::nonzero_top) input.x87_status |= 0x800;
        if (test == Mode::direction) input.eflags |= 0x400;
        if (test == Mode::displaced) input.gp[5] += 4;
        if (test == Mode::unaligned) ++input.gp[4];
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
    static void direct(WorldState &state) {
        auto *self = state.services.required_owner.target<Required>()->self;
        self->child = state.save();
        step::enter(state);
    }
    native_frame_tick::Owner permit(Serial &writes) {
        serial = &writes;
        return {bank,writes,this,pc,mode == Mode::shortened ? input.gp[4]-28u : stack,stack+4096,
             [](const void *ctx, Word, std::size_t) noexcept {
                 return static_cast<const Fixture *>(ctx)->mode != Mode::receipt;
             }};
    }
    Result run(bool enable, bool search) {
        physics_step_detail::FpScope controls(*input.floating_point);
        Serial writes(bank, Serial::Visibility::CallBoundary);
        std::optional<Serial> extra;
        if (mode == Mode::per_store) extra.emplace(bank);
        const auto owner = permit(writes);
        sandbox::LiveState s{bank,observer,services,image};
        s.load(input);
        std::optional<native_frame_search::Scope> queries;
        if (search) queries.emplace(owner);
        std::optional<step::Scope<Fixture>> step_scope;
        if (enable) step_scope.emplace(owner,services,*this,mode == Mode::absent ? nullptr : direct);
        std::string stop;
        try { sandbox::run_1d3f90(s); } catch (const std::exception &e) { stop = e.what(); }
        return {s.save(),bank.checkpoint(),writes.load(),stop};
    }

    // Start at the physical 1E5250 entry with all original EFLAGS bits.
    // The parent has already made its five stores, ending in the CALL.
    void from_child(const Json &row, bool search) {
        for (unsigned n=0; n<5; ++n) {
            const auto &w = row.at("writes").at(n);
            bank.write(w.at("address").get<Word>(),decode(w.at("written")));
        }
        auto packet = [&](const Json &edge) {
            Abi a = input;
            a.gp = edge.at("gp");
            a.xmm = edge.at("xmm");
            a.eflags = edge.at("eflags");
            floating(a,edge.at("fp"));
            return a;
        };
        const auto physical = packet(row.at("child"));
        physics_step_detail::FpScope controls(*physical.floating_point);
        Serial writes(bank,Serial::Visibility::CallBoundary);
        const auto owner = permit(writes);
        sandbox::LiveState s{bank,observer,services,image};
        s.load(physical);
        std::optional<native_frame_search::Scope> queries;
        if (search) queries.emplace(owner);
        step::Scope<Fixture> transfer(owner,services,*this,step::enter);
        pc = 0x1d3fbbu;
        const auto before = bank.checkpoint();
        require(!step::advance(s,&pc) && pc == 0x1d3fbbu && !writes.load() &&
                same(physical,s.save()) && before == bank.checkpoint(),"stale return cursor entered iterator");
        pc = 0x1d3fb6u;
        require(same(physical,s.save()),"physical entry load");
        if (!step::advance(s,&pc)) s.required(0x1d3fb6u,0x1e5250u,false);
        require(routed == step::reference(),"physical entry route");
        require(same(packet(row.at("resume")),s.save()),"physical child result differs");
        require(writes.load()+5 == row.at("writes").size(),"physical child store count");
        for (const auto &region : row.at("banks")) {
            auto expected = decode(region.at("after"));
            std::vector<std::byte> actual(expected.size());
            bank.read(region.at("address").get<Word>(),actual);
            require(expected == actual,"physical child bank differs");
        }
    }

    double bench(bool enabled, bool search, unsigned count) {
        physics_step_detail::FpScope controls(*input.floating_point);
        Serial writes(bank, Serial::Visibility::CallBoundary);
        const auto owner = permit(writes);
        sandbox::LiveState s{bank,observer,services,image};
        s.load(input);
        capture = false;
        std::optional<native_frame_search::Scope> queries;
        if (search) queries.emplace(owner);
        std::optional<step::Scope<Fixture>> step_scope;
        if (enabled) step_scope.emplace(owner,services,*this,step::enter);
        const auto clock = [] {
            timespec value{};
            clock_gettime(CLOCK_THREAD_CPUTIME_ID,&value);
            return double(value.tv_sec)*1e9+double(value.tv_nsec);
        };
        const auto start = clock();
        for (unsigned i=0; i<count; ++i) {
            const Word position = 0xffffu;
            bank.write(input.gp[1]+8u,std::as_bytes(std::span(&position,1)));
            for (unsigned n=0;n<2;++n) {
                s.gp = input.gp;
                sandbox::run_1d3f90(s);
                if ((s.gp[0]&255u) != 1u-n) throw std::runtime_error("changed iterator result");
            }
        }
        const auto end = clock();
        require(routed == (enabled ? 0 : count*2), "wrong benchmark route");
        return (end-start)/count;
    }
};

bool physical(const Json &row, Fixture &actual, const Fixture::Result &result, const Fixture &observed) {
    Abi expected = actual.input;
    expected.gp = row.at("final_gp"); expected.eflags = row.at("final_eflags");
    expected.xmm = row.at("final_xmm"); floating(expected,row.at("final_fp"));
    if (!same(expected,result.abi)) {
        differences(expected,result.abi);
        throw std::runtime_error("Xbox iterator exit state differs");
    }
    const auto &call = row.at("child");
    expected.gp = call.at("gp"); expected.eflags = call.at("eflags"); expected.xmm = call.at("xmm");
    floating(expected,call.at("fp"));
    require(actual.child.has_value(),"missing child entry");
    // The checked SHL ECX,4 model clears AF. AF is undefined for this
    // instruction. Report any difference explicitly. INC EAX replaces it
    // at 1E5255 before use. Check full EFLAGS independently in from_child.
    const Word delta = expected.eflags ^ actual.child->eflags;
    require(delta == 0 || delta == 0x10u,"unexplained child flags");
    expected.eflags = actual.child->eflags;
    require(same(expected,*actual.child),"Xbox iterator entry registers differ");
    std::vector<Store> original;
    for (const auto &w : row.at("writes"))
        original.push_back({w.at("instruction"),w.at("address"),decode(w.at("before")),decode(w.at("written"))});
    require(original == observed.observed && original.size() == result.stores, "Xbox iterator ordered stores differ");
    for (const auto &region : row.at("banks")) {
        auto expected_bytes = decode(region.at("after"));
        std::vector<std::byte> bytes(expected_bytes.size());
        actual.bank.read(region.at("address").get<Word>(),bytes);
        require(bytes == expected_bytes,"Xbox iterator bank differs");
    }
    return delta != 0;
}
} // namespace

int main(int argc, char **argv) try {
    require(argc == 2 || argc == 3, "expected physical cases");
    const auto rows = Json::parse(std::ifstream(argv[1]));
    if (argc == 3) {
        Json results;
        for (bool search : {true,false}) {
            auto &pairs = results[search ? "lookup" : "child"] = Json::array();
            for (unsigned n=0;n<31;++n) {
                Fixture before(rows[0],Mode::ordinary), after(rows[0],Mode::ordinary);
                double a,b;
                auto time = [&](bool direct) {
                    return (direct ? after : before).bench(direct, search, 640);
                };
                if (n%2) { b = time(true); a = time(false); }
                else { a = time(false); b = time(true); }
                if (n) pairs.push_back({a,b});
            }
        }
        std::cout << results << '\n';
        return 0;
    }
    unsigned pairs{}, direct{}, stopped{}, checked{}, ordered{}, af{};
    for (const auto &row : rows) {
        const auto id = row.at("id").get<unsigned>();
        for (bool search : {true,false}) {
            Fixture observed(row, Mode::observer);
            const auto visible = observed.run(true,search);
            require(visible.stop.empty() && observed.routed == 1, "observer escaped checked owner");
            for (unsigned n=0; n<(id<12 ? unsigned(Mode::end) : 1u); ++n) {
                const auto mode = Mode(n);
                Fixture before(row,mode), after(row,mode);
                const auto a = before.run(false,search), b = after.run(true,search);
                if (!same(a.abi,b.abi) || a.memory != b.memory || a.stores != b.stores ||
                    a.stop != b.stop || before.pc != after.pc || before.events != after.events ||
                    before.observed != after.observed || bool(before.child) != bool(after.child) ||
                    (before.child && !same(*before.child,*after.child))) {
                    differences(a.abi,b.abi);
                    std::cerr << "case " << id << " mode " << n << " " << a.stop << '/' << b.stop << '\n';
                    throw std::runtime_error("checked owner differs");
                }
                const bool may = mode == Mode::ordinary || mode == Mode::bad_jump || mode == Mode::failed_index;
                if (before.routed != 1 || after.routed != (step::reference() || !may)) {
                    std::cerr << "case " << id << " mode " << n << " routed " << before.routed << '/' << after.routed << '\n';
                    throw std::runtime_error("wrong admission");
                }
                if (mode == Mode::ordinary) {
                    require(b.stop.empty() && b.memory == visible.memory && same(visible.abi,b.abi),
                            "ordinary path differs from observed path");
                    af += physical(row,after,b,observed);
                    Fixture(row,Mode::ordinary).from_child(row,search);
                    ordered += b.stores;
                }
                ++pairs;
                direct += !after.routed;
                checked += after.routed;
                stopped += !b.stop.empty();
                require(!step::Provider::current && !native_frame_search::Provider::current, "retained provider");
            }
        }
    }
    std::cout << Json{{"pairs",pairs},{"direct",direct},{"checked",checked},{"stops",stopped},
                      {"physical",rows.size()},{"ordered_each",ordered/2},{"entry_af_each",af/2},
                      {"stale_refusals",rows.size()*2}} << '\n';
    return 0;
} catch (const std::exception &e) {
    std::cerr << e.what() << '\n';
    return 1;
}
