#include "physics/runtime/native_tu15_frame_channel_position_kernel.hpp"
#include "physics/runtime/native_tu15_node_descriptor_lookup.hpp"
#include "physics/runtime/native_tu15_node_resource_lifecycle.hpp"
#include "physics/runtime/native_tu15_node_resource.hpp"
#include "native_tu15_motion_transfer_common.hpp"
namespace {
using namespace motion_transfer_test;
namespace p = native_frame_channel_position;
namespace nodes = native_frame_descriptor_nodes;
void unexpected(WorldState &) {
    throw std::runtime_error("unexpected child");
}
void run_1e3270(WorldState &s) {
    unexpected(s);
}
void run_126200(WorldState &s) {
    unexpected(s);
}
#include "resource_child.inc"
static void run_1e5c80(WorldState &);
void dispatch(WorldState &s, Word target, Word, bool tail) {
    if (!tail && target == 0x1e5af0u) return run_1e5af0(s);
    require(!tail && target == 0x1e5c80u, "Unexpected descriptor child");
    run_1e5c80(s);
}
#include "channel_children.inc"
enum class Mode {
    normal,
    observed,
    stale,
    watched,
    depth,
    partial,
    guard,
    split,
    badframe,
    unsealed,
    per_store,
    changed_executor,
    active_fp,
    missing_event,
    replace,
    trace,
    missing_descriptor,
    no_lookup,
    missing_time,
    alias_channel,
    alias_stack,
    alias_node,
    resource,
    unloaded,
    nested,
    stale_cursor,
    reset,
    high,
    unaligned,
    missing_argument,
    active_direction,
    count
};
struct Result {
    Abi abi;
    Word pc, tails;
    std::uint64_t stores;
    SourceRuntimeMemory::Checkpoint memory;
    std::vector<Store> observed;
    std::string error;
};
struct Fixture {
    SourceRuntimeMemory bank;
    Services services;
    Abi input{};
    Observer observer;
    std::vector<Store> observed;
    bool trace{}, other{}, nested_caller_frame{};
    unsigned execution_depth = 1;
    std::vector<Word> vehicle_input_resets;
    Word pc{}, tails{}, entry{}, channel{}, top{};
    const Serial *serial{};
    Mode mode;
    bool guard{};
    void window(WorldState &s) {
        p::events::Adapter<WorldState, decltype(run_1e3150)> frame(s, &pc, nullptr, run_1e3150);
        frame.load();
        frame.run();
    }
    void clamp(WorldState &s) {
        auto update = [&](WorldState &s) { window(s); };
        p::clamp::Clamp<WorldState, decltype(run_1e3150), decltype(update)> clip(s, &pc, nullptr, run_1e3150,
                                                                                 update);
        clip.load();
        clip.run();
    }
    void invoke(WorldState &s) {
        if (entry == 0x1ce810) return clamp(s);
        auto route = [](WorldState &s, Word target, Word at, bool tail) {
            if (!tail && target == 0x1e3150) return run_1e3150(s);
            s.required(at, target, tail);
        };
        p::fraction::Adapter<WorldState, decltype(route)> normalized(s, &pc, nullptr, route);
        normalized.load();
        normalized.run();
    }
    struct Required {
        Fixture *self;
        void operator()(SourcePhysicsContactMemory &bank, const SourcePhysicsContactRuntimeCall &c, Abi &a,
                        const Observer &o) const {
            require(&self->bank == &bank && c.tail && c.target == 0x1ce810 &&
                        (c.instruction == 0x1ce948 || c.instruction == 0x1ce928),
                    "bad tail");
            ++self->tails;
            physics_step_detail::FpScope controls(*a.floating_point);
            WorldState state{bank, o, self->services, SourcePhysicsContactImage::TitleUpdate15};
            state.load(a);
            try {
                self->clamp(state);
            } catch (...) {
                a = state.save();
                throw;
            }
            a = state.save();
        }
        static bool matches(const Services::RequiredOwner &f, const void *ctx) noexcept {
            const auto *fn = f.target<Required>();
            return fn && fn->self == ctx;
        }
    };
    static bool valid_frame_transfer(const void *ctx, const p::Owner &owner, const Services &svc) noexcept {
        const auto &f = *static_cast<const Fixture *>(ctx);
        return f.mode != Mode::stale && owner.receipts == ctx && &owner.bank == &f.bank &&
               &owner.cursor == &f.pc && &owner.serial == f.serial && &svc == &f.services &&
               svc.immutable_instruction_cursor.identifies(svc) && Required::matches(svc.required_owner, ctx);
    }
    static bool unwatched(const void *ctx, Word, std::size_t) noexcept {
        return static_cast<const Fixture *>(ctx)->mode != Mode::watched;
    }
    void put(Word at, Word value) { bank.write(at, std::as_bytes(std::span(&value, 1))); }
    Fixture(const Json &row, Mode which) : mode(which) {
        input.gp = row.at("gp");
        input.xmm = row.at("xmm");
        input.eflags = row.at("eflags");
        floating(input, row.at("before_fp"));
        entry = row.at("entry");
        top = input.gp[4];
        channel = input.gp[entry == 0x1ce810 ? 0 : 6];
        for (const auto &region : row.at("banks")) {
            const Word base = region.at("address");
            auto bytes = decode(region.at("before"));
            if (mode == Mode::split && base == stack) {
                const auto n = top - stack - 24u;
                bank.mount(base, std::span(bytes).first(n), Access::ReadWrite, "low");
                bank.mount(base + n, std::span(bytes).subspan(n), Access::ReadWrite, "high");
            } else
                bank.mount(base, bytes, Access::ReadWrite, "session");
        }
        Word node = 0x61000800 + (row.at("id").get<Word>() % 5) * 0x6c;
        if (mode == Mode::missing_event) {
            put(node + 0x50, 0xbadf0000);
            put(node + 0x4c, 4);
        }
        if (mode == Mode::missing_time) {
            put(channel + 0x11, 0x100);
            put(0x51df54, 0xbadf0000);
        }
        if (mode == Mode::alias_channel || mode == Mode::alias_stack) {
            put(node + 0x4c, 4);
            put(node + 0x50, mode == Mode::alias_stack ? top - 36 : channel + 16);
        }
        if (mode == Mode::alias_node) {
            put(0x61000330, channel - (row.at("id").get<Word>() % 5) * 0x6c);
            put(0x51df20, 0);
            put(channel + 0x4c, 0);
            put(channel + 0x50, 0);
        }
        if (mode == Mode::resource || mode == Mode::unloaded) {
            put(0x51df20, 0x101);
            put(node + 0x16, 0x10);
            put(node + 0x24, 0);
            put(0x610003b0, 0x61000400);
            put(0x61000410, mode == Mode::resource);
        }
        if (mode == Mode::reset) vehicle_input_resets.push_back(0xb);
        if (mode == Mode::unaligned) input.gp[4]++;
        if (mode == Mode::missing_argument) input.gp[4] = stack + 8192 - 4;
        if (mode == Mode::active_direction) input.eflags |= 0x400;
        if (mode == Mode::missing_descriptor) put(0x61000330, 0x81818180);
        if (mode == Mode::depth) execution_depth = 2;
        if (mode == Mode::active_fp) {
            input.x87_depth = 1;
            input.x87[0] = 1.25L;
        }
        services.instruction = [this](Word site) { pc = site; };
        trace = mode == Mode::trace;
        services.instruction_cursor = {
            &pc,  &trace, &other, literal_sites, std::this_thread::get_id(), &services.instruction.target_type(),
            true, true};
        services.required_owner = Required{this};
        services.required_owner_policy = {&services.required_owner.target_type(), std::this_thread::get_id(), this,
                                          &Required::matches};
        if (mode == Mode::changed_executor) services.required_owner_policy.executor = {};
        if (mode == Mode::stale_cursor) services.instruction_cursor.executor = {};
        if (mode != Mode::unsealed) PhysicsLiveWorldTu15::seal(services);
        if (mode == Mode::observed) observer = [this](const Store &e) { observed.push_back(e); };
        if (mode == Mode::guard || mode == Mode::partial || mode == Mode::replace) {
            source_runtime_register_write_guard(bank, this, [this](Word at, std::size_t) {
                if (mode == Mode::partial && at == channel + 0x16) throw std::runtime_error("mark stopped");
                if (mode == Mode::guard && at == top - 4) throw std::runtime_error("push stopped");
                if (mode == Mode::replace && at == channel + 0x1c) put(0x61000330, 0x81818180u);
            });
            guard = true;
        }
    }
    ~Fixture() {
        if (guard) source_runtime_unregister_write_guard(bank, this);
    }
    Result run(bool enabled) {
        physics_step_detail::FpScope controls(*input.floating_point);
        Serial writes(bank, Serial::Visibility::CallBoundary);
        serial = &writes;
        std::optional<Serial> every;
        if (mode == Mode::per_store) every.emplace(bank);
        p::Owner owner{bank,
                       writes,
                       this,
                       pc,
                       mode == Mode::badframe ? top - 52 : stack,
                       mode == Mode::high ? top + 4 : stack + 8192,
                       &unwatched};
        WorldState state{bank, observer, services, SourcePhysicsContactImage::TitleUpdate15};
        state.load(input);
        const auto initial = writes.load();
        std::string error;
        {
            std::optional<nodes::Scope> descriptors;
            if (mode != Mode::no_lookup) descriptors.emplace(owner);
            std::optional<p::Scope<Fixture>> provider, inner;
            if (enabled) provider.emplace(owner, services, *this);
            if (enabled && mode == Mode::nested) inner.emplace(owner, services, *this);
            try {
                invoke(state);
            } catch (const std::exception &e) {
                error = e.what();
            }
        }
        require(!nodes::Provider::current && !p::Provider::current, "provider escaped");
        return {state.save(), pc, tails, writes.load() - initial, bank.checkpoint(), observed, error};
    }
};
void physical(const Json &row, Fixture &f, const Result &r) {
    auto expected = f.input;
    expected.gp = row.at("final_gp");
    expected.xmm = row.at("final_xmm");
    expected.eflags = row.at("final_eflags");
    floating(expected, row.at("final_fp"));
    if (!same(expected, r.abi)) {
        differences(expected, r.abi);
        throw std::runtime_error("physical CPU changed");
    }
    if (f.mode == Mode::observed) {
        require(r.observed.size() == row.at("writes").size(), "observer length");
        for (size_t k = 0; k < r.observed.size(); ++k) {
            const auto &w = row.at("writes").at(k);
            const auto &got = r.observed.at(k);
            if (got.instruction != w.at("instruction") || got.address != w.at("address") ||
                got.before != decode(w.at("before")) || got.written != decode(w.at("written"))) {
                std::cerr << "event " << k << " pc " << std::hex << got.instruction << " addr " << got.address
                          << " " << w << "\n";
                throw std::runtime_error("original ordered write");
            }
        }
    }
    require(r.stores == row.at("writes").size(), "physical stores");
    for (auto &region : row.at("banks")) {
        const auto bytes = decode(region.at("after"));
        const auto span = f.bank.view(region.at("address").get<Word>(), bytes.size());
        require(std::ranges::equal(span, bytes), "physical bytes changed");
    }
}
} // namespace
int main(int argc, char **argv) try {
    auto data = Json::parse(std::ifstream(argv[1]));
    const bool enabled = argc == 2;
    auto *stats = p::metrics();
    require(stats, "Expected animation counters");
    unsigned comparisons = 0, errors = 0;
    for (auto &row : data) {
        const auto id = row.at("id").get<unsigned>();
        for (unsigned j = 0; j < (enabled ? (id < 8 ? unsigned(Mode::count) : 2u) : 1u); ++j) {
            const auto mode = Mode(j);
            auto before = stats->positions + stats->clamps;
            Fixture base(row, mode), active(row, mode);
            auto a = base.run(false), b = active.run(true);
            const bool selected =
                enabled && (mode == Mode::normal || mode == Mode::unloaded || mode == Mode::missing_time);
            if (a.pc != b.pc || a.stores != b.stores || a.memory != b.memory || !same(a.abi, b.abi) ||
                a.observed != b.observed || a.error != b.error ||
                stats->positions + stats->clamps != before + selected ||
                (mode == Mode::normal &&
                 (a.tails != (base.entry == 0x1ce8d0) || b.tails != (base.entry == 0x1ce8d0 && !enabled))) ||
                (mode == Mode::normal && !b.error.empty())) {
                differences(a.abi, b.abi);
                std::cerr << "id " << id << " mode " << j << " pc " << std::hex << a.pc << '/' << b.pc << std::dec
                          << " stores " << a.stores << '/' << b.stores << " selected "
                          << (stats->positions + stats->clamps - before) << "/" << selected << " faults "
                          << a.error << "/" << b.error << "\n";
                throw std::runtime_error("different result");
            }
            if (mode == Mode::normal || mode == Mode::observed) {
                physical(row, base, a);
                physical(row, active, b);
            }
            ++comparisons;
            errors += !a.error.empty();
        }
    }
    std::cout << Json{{"comparisons", comparisons},   {"errors", errors},
                      {"fraction", stats->positions}, {"clamp", stats->clamps},
                      {"requests", stats->requests},  {"reuses", stats->reuses},
                      {"stores", stats->stores}}
              << "\n";
} catch (const std::exception &e) {
    std::cerr << e.what() << "\n";
    return 2;
}
