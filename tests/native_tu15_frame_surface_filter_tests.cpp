// Built by tools/validate_native_frame_surface_filter_tu15.py
#include "native_tu15_motion_transfer_common.hpp"
#include "physics/runtime/native_tu15_frame_instance_query_scope.hpp"
#include "physics/runtime/native_tu15_world_shape_key_compaction.hpp"

namespace halo2::native_frame_instance_query {
void enter(State &, Transfer &) { throw std::runtime_error("unexpected instance query"); }
}

namespace {
using namespace motion_transfer_test;
namespace filter = native_frame_surface_filter;
namespace query = native_frame_instance_query;
namespace leaves = native_world_leaves_detail;
using Owner = native_frame_tick::Owner;
struct S : WorldState {
    using WorldState::WorldState;
    bool selected_observation_pcs = true;
};
enum class Mode {
    normal, observe, stale, guard, watch, refuse, inject, active, trace, alias, flag_alias, missing, wrong_pc,
    wrong_table, wrong_shape, wrong_frame, high, low, split, serial, protected_page, island, wrong_packet, count
};
struct Result {
    Abi packet;
    Word pc;
    std::uint64_t writes;
    SourceRuntimeMemory::Checkpoint after;
    std::vector<Store> stores;
    std::vector<Word> events;
    std::string error;
    unsigned calls;
    bool batched;
    bool same_as(const Result &b) const {
        return same(packet, b.packet) && pc == b.pc && writes == b.writes && after == b.after &&
               stores == b.stores && events == b.events && error == b.error;
    }
};

struct Fixture {
    SourceRuntimeMemory bank;
    Services services;
    Abi input{};
    Observer observer;
    Mode mode;
    bool trace{}, other{}, nested_caller_frame{};
    unsigned execution_depth = 1, calls{}, stop{};
    Word pc{}, top{};
    const Serial *serial{};
    std::vector<Word> vehicle_input_resets, events;
    std::vector<Store> stores;
    struct Required {
        Fixture *f;
        void operator()(SourcePhysicsContactMemory &, const SourcePhysicsContactRuntimeCall &, Abi &,
                        const Observer &) const {
            throw std::runtime_error("unselected owner");
        }
        static bool matches(const Services::RequiredOwner &fn, const void *ctx) noexcept {
            auto *target = fn.target<Required>();
            return target && target->f == ctx;
        }
    };
    static bool valid_frame_transfer(const void *ctx, const Owner &owner, const Services &services) noexcept {
        const auto &f = *static_cast<const Fixture *>(ctx);
        return f.mode != Mode::stale && owner.receipts == ctx && &owner.bank == &f.bank &&
               &owner.cursor == &f.pc && &owner.serial == f.serial && &services == &f.services &&
               services.immutable_instruction_cursor.identifies(services) &&
               Required::matches(services.required_owner, ctx);
    }
    static bool unwatched(const void *p, Word, std::size_t) noexcept {
        return static_cast<const Fixture *>(p)->mode != Mode::watch;
    }
    void put(Word at, Word value) { bank.write(at, std::as_bytes(std::span(&value, 1))); }
    bool guarded() const { return mode == Mode::guard || mode == Mode::refuse || mode == Mode::inject; }
    Fixture(const Json &row, Mode which, unsigned limit = 0) : mode(which), stop(limit) {
        input.gp = row.at("gp");
        input.xmm = row.at("xmm");
        input.eflags = row.at("eflags");
        floating(input, row.at("before_fp"));
        top = input.gp[4] + 8;
        if (mode == Mode::active) {
            input.x87_depth = 1;
            input.x87[0] = 3.25L;
        }
        if (mode == Mode::island || mode == Mode::wrong_packet) {
            execution_depth = 2;
            input.gp[5] = top + 0x100;
        }
        auto table = decode(row.at("targets"));
        bank.mount(0x1f77ac, table, Access::ReadWrite, "table");
        for (const auto &region : row.at("banks")) {
            Word base = region.at("address");
            auto bytes = decode(region.at("before"));
            if (base == stack && mode == Mode::split) {
                const auto n = top - stack - 20;
                bank.mount(base, std::span(bytes).first(n), Access::ReadWrite, "prefix");
                bank.mount(base + n, std::span(bytes).subspan(n), Access::ReadWrite, "suffix");
            } else if (base == stack && mode == Mode::protected_page) {
                auto holder = std::make_shared<std::vector<std::byte>>(bytes);
                auto protect = [this](Word at, std::size_t n) {
                    events.insert(events.end(), {pc, at, Word(n)});
                };
                bank.mount(base, std::make_shared<SourceRuntimeMemoryBacking>(holder, std::span(*holder), protect),
                           Access::ReadWrite, "protected");
            } else
                bank.mount(base, bytes, Access::ReadWrite, "input");
        }
        if (mode == Mode::alias) {
            // The first PUSH ESI overwrites a following key. The ordinary
            // loop must see that value and fail at its original site.
            put(input.gp[6], top - 24);
            put(top - 24, 0x40000005u);
            put(top - 20, 0x40000006u);
        }
        if (mode == Mode::flag_alias) {
            const auto index = row.at("id").get<Word>() % 4 ? row.at("id").get<Word>() : 3u;
            // On the first key, the saved EDI slot is safe but the next
            // return address overlaps the flags byte.
            put(0x6100002c, top - 20 - 8 * index);
        }
        if (mode == Mode::wrong_pc)
            put(top - 8, 0x1f6d39u);
        if (mode == Mode::wrong_table)
            put(0x1f77ac, 0x1f77a7u);
        if (mode == Mode::wrong_shape)
            ++input.gp[7];
        if (mode == Mode::wrong_frame)
            input.gp[5] += 0x1000;
        if (mode == Mode::missing)
            put(0x6100002c, 0x77777000);
        trace = mode == Mode::trace;
        services.instruction = [this](Word site) { pc = site; };
        services.instruction_cursor = {&pc, &trace, &other, literal_sites, std::this_thread::get_id(),
                                       &services.instruction.target_type(), true, true};
        services.required_owner = Required{this};
        services.required_owner_policy = {&services.required_owner.target_type(), std::this_thread::get_id(),
                                          this, &Required::matches};
        PhysicsLiveWorldTu15::seal(services);
        if (mode == Mode::observe)
            observer = [this](const Store &s) {
                stores.push_back(s);
                if (stop && stores.size() == stop)
                    throw std::runtime_error("observer stopped");
            };
        if (guarded())
            source_runtime_register_write_guard(bank, this, [this](Word at, std::size_t n) {
                events.insert(events.end(), {pc, at, Word(n)});
                if (mode == Mode::refuse && stop && events.size() == 3 * stop)
                    throw std::runtime_error("guard stopped");
                if (mode == Mode::inject && pc == 0x1f76a7u && events.size() == 12)
                    put(0x1f77ac, 0x1f77a7u);
            });
    }
    ~Fixture() {
        if (guarded())
            source_runtime_unregister_write_guard(bank, this);
    }

    void child(S &s) {
        ++calls;
        leaves::Port<S> port{s, {&pc, {}}, nullptr};
        auto invalid = [](auto &&...) { throw std::runtime_error("unexpected child"); };
        leaves::FilterChildren route{invalid, invalid};
        try {
            leaves::kernel_1f76a0(port, route);
        } catch (...) {
            port.abandon();
            throw;
        }
    }

    Result run(bool enabled) {
        physics_step_detail::FpScope controls(*input.floating_point);
        Serial writes(bank, Serial::Visibility::CallBoundary);
        serial = &writes;
        std::optional<Serial> every;
        if (mode == Mode::serial)
            every.emplace(bank);
        Owner owner{bank, writes, this, pc, mode == Mode::low ? top - 23 : stack,
                    mode == Mode::high ? top + 0x104 : stack + 4096, &unwatched};
        S s{bank, observer, services, SourcePhysicsContactImage::TitleUpdate15};
        s.load(input);
        const auto initial = writes.load();
        const auto before = filter::metrics()->batches;
        std::string error;
        {
            std::optional<query::Scope<Fixture>> scope;
            if (enabled && execution_depth == 2) {
                const Word parent = top + (mode == Mode::island ? 0x844 : 0x854);
                NativeTu15CollectionInputs packet{parent, 0x610000c0, 0, 0, 0, 0};
                auto origin = input;
                origin.gp[4] = parent;
                origin.gp[1] = packet.receiver;
                scope.emplace(owner, services, *this, packet, origin);
            } else if (enabled) {
                scope.emplace(owner, services, *this, *input.floating_point,
                              +[](query::State &, query::Transfer &) { throw std::runtime_error("query"); });
            }
            try {
                native_world_shape_key_compaction::run(s, [&] { child(s); });
            } catch (const std::exception &e) {
                error = e.what();
            }
        }
        require(!query::Provider::current, "surface provider escaped");
        return {s.save(), pc, writes.load() - initial, bank.checkpoint(), stores, events, error, calls,
                filter::metrics()->batches > before};
    }
};

void physical(const Json &row, const Fixture &f, const Result &r) {
    auto expected = f.input;
    expected.gp = row.at("final_gp");
    expected.xmm = row.at("final_xmm");
    expected.eflags = row.at("final_eflags");
    floating(expected, row.at("final_fp"));
    require(r.error.empty() && r.pc == 0x1f6feeu, "physical endpoint");
    if (!same(expected, r.packet)) {
        differences(expected, r.packet);
        throw std::runtime_error("physical packet");
    }
    require(r.writes == row.at("writes").size(), "physical write count");
    if (f.mode == Mode::observe) {
        std::vector<Store> stores;
        for (const auto &event : row.at("writes"))
            stores.push_back({event.at("instruction"), event.at("address"), decode(event.at("before")),
                              decode(event.at("written"))});
        require(r.stores == stores, "physical write sequence");
    }
    for (const auto &region : row.at("banks")) {
        const auto data = decode(region.at("after"));
        require(std::ranges::equal(data, f.bank.view(region.at("address"), data.size())), "physical bank");
    }
}
} // namespace

int main(int argc, char **argv) try {
    const auto rows = Json::parse(std::ifstream(argv[1]));
    const bool reference = argc == 3;
    auto *stats = filter::metrics();
    require(stats, "missing counters");
    unsigned pairs = 0, faults = 0, skipped = 0, checked = 0, reuse = 0, stores = 0;
    for (const auto &row : rows) {
        const unsigned id = row.at("id");
        const auto compare = [&](Mode mode, unsigned stop = 0) {
            Fixture baseline(row, mode, stop), candidate(row, mode, stop);
            const auto a = baseline.run(false), b = candidate.run(true);
            if (!a.same_as(b))
                throw std::runtime_error("surface result at " + std::to_string(id) + "/" + std::to_string(int(mode)));
            const bool direct = !reference && id < 48 && (mode == Mode::normal || mode == Mode::island);
            if (b.batched != direct || a.batched || b.calls != (direct ? 0 : a.calls))
                throw std::runtime_error("surface admission at " + std::to_string(id) + "/" +
                                         std::to_string(int(mode)) + " " + b.error);
            if (direct) {
                const auto &kinds = row.at("kinds");
                const unsigned bsp = std::count(kinds.begin(), kinds.end(), 1);
                require(a.calls == kinds.size(), "physical loop length");
                skipped += a.calls;
                checked += bsp;
                reuse += bsp ? bsp - 1 : 0;
                stores += 3 * a.calls;
            }
            if (!stop && (mode == Mode::normal || mode == Mode::observe))
                physical(row, candidate, b);
            if (stop)
                require(b.error == (mode == Mode::observe ? "observer stopped" : "guard stopped"), "missed stop");
            ++pairs;
            faults += !b.error.empty();
        };
        compare(Mode::normal);
        compare(Mode::observe);
        if (!reference && id < 16) {
            for (unsigned n = unsigned(Mode::stale); n < unsigned(Mode::count); ++n)
                if (Mode(n) != Mode::refuse)
                    compare(Mode(n));
            for (unsigned i = 1; i <= row.at("writes").size(); ++i) {
                compare(Mode::observe, i);
                compare(Mode::refuse, i);
            }
        }
    }
    require(skipped == stats->keys && stores == stats->stores && checked == stats->checked &&
                reuse == stats->reuses && stats->batches == (reference ? 0 : 64) &&
                stats->calls == stats->batches + stats->policy + stats->inputs + stats->writes,
            "surface accounting");
    std::cout << Json{{"pairs", pairs}, {"faults", faults}, {"keys", skipped}, {"checked", checked},
                      {"reuses", reuse}, {"stores", stores}, {"batches", stats->batches}, {"calls", stats->calls},
                      {"policy", stats->policy}, {"inputs", stats->inputs}, {"writes", stats->writes}} << '\n';
    return 0;
} catch (const std::exception &e) {
    std::cerr << e.what() << '\n';
    return 1;
}
