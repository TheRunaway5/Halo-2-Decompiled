// Compiled by tools/validate_native_frame_body_query_tu15.py. The test
// headers retain each caller's exact mask PUSH through the BCDF0 return.
#include "physics/runtime/native_tu15_frame_body_query_scope.hpp"
#include "physics/runtime/native_tu15_motion_call.hpp"
#include "gameplay/objects/native_tu15_object_body_raw_frame.hpp"
#include "gameplay/units/native_tu15_seat_mode.hpp"
#include "physics/runtime/native_tu15_object_motion_tail.hpp"
#include "gameplay/units/native_tu15_effect_runtime_rows.hpp"
#include "gameplay/weapons/native_tu15_weapon_owner.hpp"
#include "gameplay/objects/native_tu15_placement_request.hpp"
#include "native_tu15_motion_transfer_common.hpp"

namespace {
using namespace motion_transfer_test;
namespace query = native_frame_body_query;
using Owner = native_frame_tick::Owner;
using State = query::State;
// Compare immediately before and after each attempted native delivery.
// A declined offer must not be repaired by the checked owner on its way out.
struct VerifyEntry {
    const Owner &owner;
    unsigned &declined;
    const query::Provider *saved = query::Provider::current;
    const query::Provider tracked{this, [](const void *self, State &s, query::Request r) {
                                      return static_cast<const VerifyEntry *>(self)->verify(s, r);
                                  }};
    VerifyEntry(const Owner &o, unsigned &n) : owner(o), declined(n) {
        if (saved)
            query::Provider::current = &tracked;
    }
    ~VerifyEntry() { query::Provider::current = saved; }
    bool verify(State &s, query::Request r) const {
        const auto entry = s.save();
        const auto before = owner.bank.checkpoint();
        const auto pc = owner.cursor;
        const auto fp = s.fp.status;
        const auto serial = owner.serial.load();
        if (saved->invoke(saved->context, s, r)) {
            require(owner.serial.load() == serial + 2 && owner.cursor == 0xbce48, "direct saves or cursor");
            return true;
        }
        require(owner.cursor == pc && owner.serial.load() == serial && s.fp.status == fp &&
                    same(s.save(), entry) && owner.bank.checkpoint() == before,
                "mutated query refusal");
        ++declined;
        return false;
    }
};
enum class Mode {
    normal,
    observed,
    before,
    after,
    stop,
    missing,
    readonly,
    split,
    watched,
    every_store,
    wrong_executor,
    unsealed,
    stale,
    nested,
    reset,
    depth,
    other,
    foreign,
    changed,
    tracing,
    replacement,
    mutation,
    descending,
    active_x87,
    bad_extent,
    first,
    parking,
    cursor,
    wrong_parent,
    shadow,
    short_mask,
    guard,
    corrupted,
    platform,
    platform_stop,
    alias,
    count
};
struct Result {
    Abi abi;
    Word cursor, calls;
    std::uint64_t writes;
    SourceRuntimeMemory::Checkpoint memory;
    std::vector<Word> events;
    std::vector<Store> stores;
    std::string fault;
};
struct Fixture {
    SourceRuntimeMemory bank;
    Services services;
    Abi input{};
    Observer observer;
    const Serial *serial{};
    Mode mode;
    Word site, pc{}, calls{}, stop, ordinal{}, gap{};
    unsigned declined{};
    bool trace{}, second_trace{}, nested_caller_frame{}, guarding{}, watching{};
    unsigned execution_depth{1};
    std::vector<Word> vehicle_input_resets, events;
    std::vector<Store> stores;
    struct Required {
        Fixture *self;
        void operator()(SourcePhysicsContactMemory &m, const SourcePhysicsContactRuntimeCall &call, Abi &a,
                        const Observer &o) const {
            require(&m == &self->bank && !call.tail && call.target == 0xbcdf0 && call.instruction == self->site,
                    "Unexpected body call");
            ++self->calls;
            physics_step_detail::FpScope fp(*a.floating_point);
            State child{m, o, self->services, SourcePhysicsContactImage::TitleUpdate15};
            child.load(a);
            try {
                native_object_body_detail::run_raw_frame<true>(child);
            } catch (...) {
                a = child.save();
                throw;
            }
            a = child.save();
        }
        static bool matches(const Services::RequiredOwner &fn, const void *ctx) noexcept {
            const auto *p = fn.target<Required>();
            return p && p->self == ctx;
        }
    };
    static bool valid_frame_transfer(const void *ctx, const Owner &owner, const Services &active) noexcept {
        const auto &self = *static_cast<const Fixture *>(ctx);
        return self.mode != Mode::stale && &active == &self.services && owner.receipts == &self &&
               &owner.bank == &self.bank && &owner.cursor == &self.pc && &owner.serial == self.serial &&
               active.immutable_instruction_cursor.identifies(active) &&
               Required::matches(active.required_owner, &self);
    }
    void put(Word at, Word value) { bank.write(at, std::as_bytes(std::span(&value, 1))); }
    Fixture(const Json &row, Mode test, Word interrupt = 0)
        : mode(test), site(row.at("site")), stop(interrupt) {
        input.gp = row.at("gp");
        input.xmm = row.at("xmm");
        input.eflags = row.at("eflags");
        input.fs_base = 0x62300000;
        floating(input, row.at("before_fp"));
        if (mode == Mode::active_x87) {
            input.x87_depth = 1;
            input.x87[0] = 3.25L;
        }
        if (mode == Mode::descending)
            input.eflags |= 0x400;
        if (mode == Mode::missing)
            gap = stop;
        if (mode == Mode::readonly)
            gap = input.gp[4] - 16;
        if (mode == Mode::split)
            gap = input.gp[4] - 12;
        if (mode == Mode::short_mask)
            gap = input.gp[4] - 4;
        for (const auto &p : row.at("banks")) {
            const Word base = p.at("address");
            auto bytes = decode(p.at("before"));
            if (base == stack &&
                (mode == Mode::platform || mode == Mode::platform_stop || mode == Mode::alias)) {
                auto holder = std::make_shared<std::vector<std::byte>>(bytes);
                SourceRuntimeMemoryBacking::WriteGuard guarded;
                if (mode != Mode::alias)
                    guarded = [this](Word a, std::size_t n) {
                        events.insert(events.end(), {pc, a, Word(n)});
                        if (mode == Mode::platform_stop && pc == 0xbcdf1)
                            throw std::runtime_error("platform guard");
                    };
                bank.mount(base,
                           std::make_shared<SourceRuntimeMemoryBacking>(holder, std::span(*holder), guarded),
                           Access::ReadWrite, "physical");
                if (mode == Mode::alias) {
                    bool refused = false;
                    try {
                        bank.mount(0x61100000,
                                   std::make_shared<SourceRuntimeMemoryBacking>(holder, std::span(*holder)),
                                   Access::ReadWrite, "physical alias");
                    } catch (const std::logic_error &e) {
                        refused =
                            std::string_view(e.what()) == "Native runtime allocations overlap their backing";
                    }
                    require(refused, "physical alias accepted by bank");
                    put(0x61000144, input.gp[4] - 16 - 36);
                }
            } else if (gap >= base && gap - base < bytes.size()) {
                const Word n = gap - base;
                if (n)
                    bank.mount(base, std::span(bytes).first(n), Access::ReadWrite, "prefix");
                if (mode != Mode::missing)
                    bank.mount(gap, std::span(bytes).subspan(n, mode == Mode::readonly ? 4 : bytes.size() - n),
                               mode == Mode::readonly ? Access::ReadOnly : Access::ReadWrite, "tail");
                if (mode == Mode::missing || mode == Mode::readonly) {
                    const Word k = n + (mode == Mode::missing ? 1 : 4);
                    if (k < bytes.size())
                        bank.mount(base + k, std::span(bytes).subspan(k), Access::ReadWrite, "rest");
                }
            } else
                bank.mount(base, bytes, Access::ReadWrite, "body query");
        }
        if (mode == Mode::observed || mode == Mode::after)
            observer = [this](const Store &e) {
                stores.push_back(e);
                if (mode == Mode::after && ++ordinal == stop)
                    throw std::runtime_error("after-store");
            };
        if (mode == Mode::reset)
            vehicle_input_resets.push_back(0);
        if (mode == Mode::depth)
            execution_depth = 2;
        if (mode == Mode::wrong_parent)
            nested_caller_frame = true;
        trace = mode == Mode::first || mode == Mode::stop;
        services.instruction = [this](Word p) {
            pc = p;
            events.push_back(pc);
            if (mode == Mode::stop && pc == stop)
                throw std::runtime_error("stop");
        };
        services.instruction_cursor = {&pc,
                                       &trace,
                                       &second_trace,
                                       literal_sites,
                                       std::this_thread::get_id(),
                                       &services.instruction.target_type(),
                                       true,
                                       true};
        services.required_owner = Required{this};
        services.required_owner_policy = {&services.required_owner.target_type(), std::this_thread::get_id(),
                                          this, Required::matches};
        if (mode != Mode::unsealed)
            PhysicsLiveWorldTu15::seal(services);
        if (mode == Mode::foreign)
            services.required_owner_policy.owner = &events;
        if (mode == Mode::wrong_executor)
            services.required_owner_policy.executor = {};
        if (mode == Mode::before || mode == Mode::guard) {
            source_runtime_register_write_guard(bank, &guarding, [this](Word a, std::size_t n) {
                events.insert(events.end(), {pc, a, Word(n)});
                if (mode == Mode::before && ++ordinal == stop)
                    throw std::runtime_error("before-store");
            });
            guarding = true;
        }
        if (mode == Mode::replacement || mode == Mode::changed || mode == Mode::tracing ||
            mode == Mode::mutation || mode == Mode::cursor || mode == Mode::corrupted) {
            source_runtime_register_write_observer(bank, &watching, [this](Word a, std::size_t n) {
                events.insert(events.end(), {pc, a, Word(n)});
                if (a != input.gp[4] - 8)
                    return;
                if (mode == Mode::replacement)
                    services.required_owner = [r = Required{this}](auto &b, auto &c, auto &packet, auto &o) {
                        r(b, c, packet, o);
                        packet.gp[0] = 0x12345678;
                    };
                if (mode == Mode::tracing)
                    second_trace = true;
                if (mode == Mode::changed)
                    services.instruction = [this](Word p) {
                        pc = p;
                        events.push_back(p);
                    };
                if (mode == Mode::mutation)
                    put(0x6100042c, 0xabcdef12);
                if (mode == Mode::corrupted)
                    put(a + 4, 0);
                if (mode == Mode::cursor)
                    pc = 0x444444;
            });
            watching = true;
        }
    }
    ~Fixture() {
        if (guarding)
            source_runtime_unregister_write_guard(bank, &guarding);
        if (watching)
            source_runtime_unregister_write_observer(bank, &watching);
    }
    Owner owner(const Serial &sn) {
        serial = &sn;
        return {bank,
                sn,
                mode == Mode::parking ? nullptr : this,
                pc,
                mode == Mode::bad_extent ? input.gp[4] - 12 : stack,
                stack + 4096,
                [](const void *p, Word, std::size_t) noexcept {
                    return static_cast<const Fixture *>(p)->mode != Mode::watched;
                }};
    }
    void invoke(State &s) {
        auto route = [](State &v, Word target, Word site) { v.required(site, target, false); };
        auto lookup = [&](State &v) { route(v, 0xbcdf0u, site); };
        if (site == query::weapon)
            return native_tu15_weapon_owner::resolve(s, lookup);
        if (site == query::placement)
            return native_tu15_placement_request::initialize<true>(s, lookup);
        if (site == query::seat) {
            namespace seats = native_seat_mode_detail;
            auto unused = [](auto &) { std::terminate(); };
            seats::Adapter<State, decltype(route), decltype(unused), decltype(unused)> seat{
                s, &pc, nullptr, route, unused, unused};
            seat.load();
            seat.pushed = 12;
            const Word store = seat.instruction(seats::Access::local_clear, 0);
            seat.store(store, seat.local(), 4, seat.gp[6]);
            seats::Kept kept{};
            seat.record(kept);
            return;
        }
        if (site == query::vehicle) {
            native_object_motion_tail::Update<0xfa430, State, decltype(route)> car{s, &pc, nullptr, route,
                                                                                   nullptr};
            car.load();
            car.vehicle_response();
            return;
        }
        require(site == query::effect, "unexpected effect query");
        using Base = native_effect_runtime::Call<0x17a420, 0x17a49a, State, decltype(route)>;
        native_effect_runtime::Rows<0x17a420, Base> effect{s, nullptr, nullptr, route};
        effect.cursor = &pc;
        effect.load();
        try {
            effect.detach();
        } catch (const Base::Resume &r) {
            require(r.next == 0x17a461 && !effect.in_child, "effect resume");
        }
    }
    Result run(bool candidate) {
        Serial sn(bank, mode == Mode::every_store ? Serial::Visibility::EveryStore
                                                  : Serial::Visibility::CallBoundary);
        auto permit = owner(sn);
        const auto before = sn.load();
        physics_step_detail::FpScope fp(*input.floating_point);
        State state{bank, observer, services, SourcePhysicsContactImage::TitleUpdate15};
        state.load(input);
        if (mode == Mode::shadow)
            services.required_owner_policy.matches = nullptr;
        if (mode == Mode::other)
            services.instruction_cursor.executor = {};
        std::string fault;
        {
            std::optional<query::Scope<Fixture>> outer, inner;
            if (candidate)
                outer.emplace(permit, services, *this);
            if (candidate && mode == Mode::nested)
                inner.emplace(permit, services, *this);
            VerifyEntry verified{permit, declined};
            try {
                invoke(state);
            } catch (const std::exception &e) {
                fault = e.what();
            }
        }
        require(!query::Provider::current, "scope leaked");
        return {state.save(), pc, calls, sn.load() - before, bank.checkpoint(), events, stores, fault};
    }
};
std::vector<Store> stream(const Json &row) {
    std::vector<Store> result;
    for (const auto &w : row.at("stores"))
        result.push_back({w[0], w[1], decode(w[2]), decode(w[3])});
    return result;
}
struct Compare {
    Json af = Json::array();
    unsigned declined{}, physical{}, observed{}, prefixes{}, controls{}, faults{}, omitted{}, checked{},
        direct{};
    void validate(const Json &row, Fixture &f, const Result &result) {
        auto expected = f.input;
        expected.gp = row.at("final_gp");
        expected.eflags = row.at("final_eflags");
        expected.xmm = row.at("final_xmm");
        floating(expected, row.at("final_fp"));
        if (f.mode == Mode::stop && result.cursor == 0xbce3du && expected.eflags == 0x212 &&
            result.abi.eflags == 0x202) {
            // BCE3B SHL EDX,CL (count=1). Record the exact physical and
            // existing checked values before BCE3D TEST replaces the flags.
            af.push_back({row.at("name"), expected.eflags, result.abi.eflags});
            expected.eflags = 0x202;
        }
        if (!same(expected, result.abi)) {
            differences(expected, result.abi);
            throw std::runtime_error("Original CPU differs " + row.at("name").get<std::string>());
        }
        const auto stores = stream(row);
        require(row.contains("stop") != result.fault.empty() && result.cursor == row.at("exit"),
                "unexpected stop");
        require(result.writes == stores.size(), "physical count");
        if (f.mode == Mode::observed) {
            require(result.stores == stores, "physical order");
            observed += stores.size();
        }
        for (const auto &region : row.at("banks")) {
            auto bytes = decode(region.at("before"));
            const Word base = region.at("address");
            for (const auto &w : stores) {
                const auto offset = w.address - base;
                if (offset >= bytes.size())
                    continue;
                require(std::equal(w.before.begin(), w.before.end(), bytes.begin() + offset),
                        "bad starting word");
                std::copy(w.written.begin(), w.written.end(), bytes.begin() + offset);
            }
            if (f.gap >= base && f.gap - base < bytes.size())
                continue;
            std::vector<std::byte> actual(bytes.size());
            f.bank.read(base, actual);
            require(actual == bytes, "physical bank");
        }
        if (row.contains("stop"))
            ++prefixes;
        else
            ++physical;
    }
    void pair(const Json &row, Mode mode, Word stop = 0, bool xbe = false) {
        Fixture f(row, mode, stop), g(row, mode, stop);
        auto a = f.run(false), b = g.run(true);
        declined += g.declined;
        const bool eligible = mode == Mode::normal && row.at("direct").get<bool>() && !query::reference();
        if (!same(a.abi, b.abi) || a.memory != b.memory || a.cursor != b.cursor || a.writes != b.writes ||
            a.events != b.events || a.stores != b.stores || a.fault != b.fault ||
            a.calls != b.calls + Word(eligible)) {
            std::cerr << row.at("name") << " mode " << int(mode) << " stop " << std::hex << stop << " old/new "
                      << a.calls << "/" << b.calls << " writes " << a.writes << "/" << b.writes << " pc "
                      << a.cursor << "/" << b.cursor << " failure " << a.fault << "/" << b.fault << " events "
                      << a.events.size() << "/" << b.events.size() << "\n";
            differences(a.abi, b.abi);
            throw std::runtime_error("checked differs");
        }
        if (xbe) {
            validate(row, f, a);
            validate(row, g, b);
        }
        if (mode == Mode::normal) {
            direct += eligible;
            checked += !eligible;
        } else
            ++controls;
        if (!b.fault.empty())
            ++faults;
        if (mode == Mode::before)
            require(!b.fault.empty() && b.writes == stop - 1, "guard prefix");
        if (mode == Mode::after)
            require(!b.fault.empty() && b.writes == stop, "store prefix");
        if (mode == Mode::missing || mode == Mode::stop || mode == Mode::readonly ||
            mode == Mode::platform_stop)
            require(!b.fault.empty(), "expected failure");
        if (mode == Mode::replacement)
            require(b.abi.gp[0] == 0x12345678, "replacement");
        if (mode == Mode::mutation)
            require(b.abi.gp[0] == 0xabcdef12, "mutation");
        if (mode == Mode::corrupted)
            require(b.abi.gp[0] == 0, "corrupted mask");
    }
    Json run(const Json &rows) {
        Word normal{}, active{};
        for (const auto &r : rows) {
            if (r.contains("stop")) {
                const Word pc = r.at("stop");
                pair(r, Mode::stop, pc, true);
                constexpr auto read_sites =
                    std::array{0xbcdfbu, 0xbce01u, 0xbce10u, 0xbce16u, 0xbce19u, 0xbce33u, 0xbce43u};
                if (std::find(read_sites.begin(), read_sites.end(), pc) != read_sites.end()) {
                    auto hit = std::find_if(rows.begin(), rows.end(), [&](auto &v) {
                        return v.at("site") == r.at("site") && v.at("k") == 0;
                    });
                    const auto &loads = hit->at("reads");
                    auto i = std::find_if(loads.begin(), loads.end(), [&](auto &v) { return v[0] == pc; });
                    require(i != loads.end(), "missing field load");
                    pair(r, Mode::missing, (*i)[1], true);
                    ++omitted;
                }
                continue;
            }
            ++normal;
            pair(r, Mode::normal, 0, true);
            pair(r, Mode::observed, 0, true);
            if (r.at("k") != 0)
                continue;
            ++active;
            for (unsigned n = 1; n <= r.at("stores").size(); ++n) {
                pair(r, Mode::before, n);
                pair(r, Mode::after, n);
            }
            for (unsigned n = unsigned(Mode::readonly); n < unsigned(Mode::count); ++n)
                pair(r, Mode(n));
        }
        const auto *stats = query::metrics();
        require(stats && stats->direct == direct, "counter drift");
        require(normal == 200 && active == 5 && omitted == 35, "coverage");
        require(declined == stats->calls - stats->direct, "unverified refusal");
        return Json{{"declined", declined},
                    {"trace_af", af},
                    {"completions", physical},
                    {"recorded_stores", observed},
                    {"prefixes", prefixes},
                    {"controls", controls},
                    {"faults", faults},
                    {"missing", omitted},
                    {"checked", checked},
                    {"direct", direct},
                    {"calls", stats->calls},
                    {"seats", stats->seats},
                    {"vehicles", stats->vehicles},
                    {"weapons", stats->weapons},
                    {"placements", stats->placements},
                    {"effects", stats->effects},
                    {"hits", stats->hits},
                    {"masks", stats->masks},
                    {"policy", stats->policy},
                    {"inputs", stats->inputs},
                    {"writes", stats->writes},
                    {"stores", stats->stores}};
    }
};
} // namespace

int main(int argc, char **argv) try {
    if (argc != 2)
        return 2;
    const auto rows = Json::parse(std::ifstream(argv[1]));
    std::cout << Compare{}.run(rows).dump() << '\n';
} catch (const std::exception &e) {
    std::cerr << e.what() << '\n';
    return 1;
}
