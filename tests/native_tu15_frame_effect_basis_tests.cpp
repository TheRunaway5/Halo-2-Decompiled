// The validator supplies physical 17BA7D..17BA8A intervals including the
// real 145560 callee. The same host fixture also compares refused transfers
// and every interrupted store to the ordinary DeathCycle/CombatAction path.
#include "physics/runtime/physics_world_runtime_internal.hpp"
#include "physics/runtime/native_tu15_live_support_fp_scope.hpp"
#include "physics/runtime/native_tu15_frame_effect_transfer_kernel.hpp"
#include "rendering/effects/native_tu15_effect_particle_frame_resolve_event_location_basis.hpp"
#include "gameplay/weapons/native_tu15_effect_transform_product.hpp"
#include <fstream>
#include <iostream>
#include <nlohmann/json.hpp>

namespace halo2 {
class PhysicsLiveWorldTu15 {
public:
    static void seal(SourcePhysicsContactRuntimeServices &s) { s.immutable_instruction_cursor.services_ = &s; }
};
}
namespace {
using namespace halo2;
using namespace native_frame_effect_transfer;
using State = physics_world_runtime_detail::WorldState;
using Serial = SourceRuntimeWriteSerial;
using Json = nlohmann::json;
using Access = SourceRuntimeMemory::Access;
namespace basis = native_effect_particle_frame_resolve_event_location_basis_detail;
constexpr std::array sites{0x38846eu, 0x21f590u, 0x33b595u};
void require(bool ok, const char *why) {
    if (!ok) throw std::runtime_error(why);
}
std::vector<std::byte> decode(const std::string &s) {
    auto digit = [](char c) { return c >= 'a' ? c - 'a' + 10 : c - '0'; };
    std::vector<std::byte> bytes;
    for (std::size_t i = 0; i < s.size(); i += 2) bytes.push_back(std::byte(16 * digit(s[i]) + digit(s[i + 1])));
    return bytes;
}
enum class Mode {
    normal, observed, watched, stale, trace, unsealed, anchored, retired, short_stack, wrong_thread, wrong_cursor,
    nested, direction, serial, readonly_output, missing_output, missing_left, missing_right, missing_stack,
    active_mmx, live_float, wrong_unit, after_query, after_product, guard, throwing_observer
};
struct Result {
    Abi abi;
    Word pc{}, calls{};
    std::uint64_t serial{}, direct{};
    std::vector<Word> events;
    SourceRuntimeMemory::Checkpoint memory;
    std::string fault;
};
struct Fixture {
    SourceRuntimeMemory memory;
    Services services;
    Observer observer;
    Result result;
    Mode mode;
    bool trace{}, second{};
    Word other{}, stop{};
    struct Required {
        Fixture *self;
        void operator()(Memory &m, const SourcePhysicsContactRuntimeCall &c, Abi &a, const Observer &o) const {
            require(c.instruction == 0x17ba85 && c.target == 0x145560 && !c.tail, "wrong child");
            ++self->result.calls;
            native_effect_transform_product_detail::product(m, a, o, &self->result.pc, c.instruction);
        }
        static bool matches(const Services::RequiredOwner &fn, const void *expected) noexcept {
            auto *provider = fn.target<Required>();
            return provider && provider->self == expected;
        }
    };
    static bool valid(const void *context, const Owner &owner, const Services &s) noexcept {
        const auto &f = *static_cast<const Fixture *>(context);
        return f.mode != Mode::retired && owner.receipts == &f && &owner.bank == &f.memory &&
               &s == &f.services && &owner.cursor == &f.result.pc;
    }
    void observe(Word at, Word bytes) {
        result.events.insert(result.events.end(), {result.pc, at, bytes});
        if (stop && result.events.size() == 3 * stop) throw std::runtime_error("interruption");
    }
    Fixture(Mode m, unsigned ordinal) : mode(m), stop(ordinal) {
        services.instruction = [this](Word site) { result.pc = site; };
        services.instruction_cursor = {&result.pc, &trace, &second, sites, std::this_thread::get_id(),
                                       &services.instruction.target_type(), true, true};
        services.required_owner = Required{this};
        services.required_owner_policy = {&services.required_owner.target_type(), std::this_thread::get_id(),
                                          this, Required::matches};
        if (mode == Mode::stale) services.required_owner_policy.owner = &other;
        if (mode == Mode::trace) second = true;
        if (mode == Mode::wrong_thread) services.instruction_cursor.executor = {};
        if (mode != Mode::unsealed) PhysicsLiveWorldTu15::seal(services);
        if (mode == Mode::observed || mode == Mode::throwing_observer)
            observer = [this](const SourcePhysicsContactRecordStore &s) { observe(s.address, s.written.size()); };
    }
    ~Fixture() {
        if (mode == Mode::guard) source_runtime_unregister_write_guard(memory, &observer);
        if (mode == Mode::watched) source_runtime_unregister_write_observer(memory, &observer);
    }
    Result run(const Json &row, bool bound, bool combat) {
        Abi input{};
        input.gp = row.at("gp");
        input.eflags = row.at("eflags");
        input.xmm = row.at("xmm");
        input.fs_base = 0x60310200u;
        const auto &fp = row.at("before_fp");
        input.floating_point = FloatingPoint{fp[0].get<std::uint16_t>(), fp[2].get<Word>()};
        input.x87_status = fp[1];
        if (mode == Mode::live_float) { input.x87_depth = 1; input.x87[0] = 1.25L; }
        if (mode == Mode::active_mmx) input.active_mmx.emplace();
        if (mode == Mode::direction) input.eflags |= 0x400u;
        if (mode == Mode::missing_right) input.gp[3] = 0x74000000u;
        if (mode == Mode::missing_output) input.gp[7] = 0x74000000u;
        const Word sp = input.gp[4];
        for (const auto &bank : row.at("banks")) {
            const Word base = bank.at("address");
            const auto bytes = decode(bank.at("before"));
            if (base == 0x62000000u && mode == Mode::missing_left)
                memory.mount(base, std::span(bytes).first(sp - base + 32u), Access::ReadWrite, "partial");
            else if (base == 0x62000000u && mode == Mode::missing_stack)
                memory.mount(sp, std::span(bytes).subspan(sp - base), Access::ReadWrite, "partial");
            else memory.mount(base, bytes, mode == Mode::readonly_output && base == 0x61000000u ?
                              Access::ReadOnly : Access::ReadWrite, "product");
        }
        // A foreign observer must not share the inert receipt identity.
        if (mode == Mode::guard) source_runtime_register_write_guard(memory, &observer,
            [this](Word at, std::size_t size) { observe(at, size); });
        if (mode == Mode::watched) source_runtime_register_write_observer(memory, &observer,
            [this](Word at, std::size_t size) { observe(at, size); });
        Serial serial(memory, Serial::Visibility::CallBoundary);
        std::optional<Serial> secondary;
        if (mode == Mode::serial) secondary.emplace(memory);
        const Owner owner{memory, serial, this, result.pc, mode == Mode::short_stack ? sp - 4u : sp - 512u, sp + 512u,
            [](const void *ctx, Word, std::size_t) noexcept {return static_cast<const Fixture *>(ctx)->mode != Mode::anchored;}};
        State state{memory, observer, services, SourcePhysicsContactImage::TitleUpdate15};
        native_live_support::FpScope fp_scope(*input.floating_point);
        state.load(input);
        const auto before = serial.load();
        const auto direct = basis_metrics()->direct;
        auto child = [&](State &s, Word target, Word site) {
            if (site == 0x17ba78u) {
                require(target == 0x17ddc0u, "wrong location entry");
                memory.restore(memory.checkpoint());
                s.load(input);
                s.gp[7] += 4;
                return;
            }
            s.required(site, target, false);
        };
        auto execute = [&]<bool Death, bool Combat>() {
            basis::Adapter<State, decltype(child), Death, Combat> frame(state,
                mode == Mode::wrong_cursor ? &other : &result.pc, nullptr, child);
            frame.load();
            if (mode == Mode::after_query) frame.call_query_and_compose();
            else frame.compose();
            if (mode == Mode::after_product) (void)frame.read(0x17ba8au, 0x74000000u, 2);
            require(state.gp == frame.gp && state.flags.bits() == frame.flags.bits() &&
                    frame.previous == 0x17ba85u, "missing completed child state");
        };
        {
            std::optional<Scope> scope, nested;
            if (bound) scope.emplace(owner, services, this, valid);
            if (bound && mode == Mode::nested) nested.emplace(owner, services, this, valid);
            try {
                if (mode == Mode::wrong_unit) execute.template operator()<false, false>();
                else if (combat) execute.template operator()<false, true>();
                else execute.template operator()<true, false>();
            } catch (const std::exception &error) { result.fault = error.what(); }
        }
        require(!Provider::current, "provider escaped");
        result.abi = state.save();
        result.direct = basis_metrics()->direct - direct;
        result.serial = serial.load() - before;
        result.memory = memory.checkpoint();
        if (mode == Mode::normal) {
            const auto &a = result.abi;
            require(result.fault.empty() && result.pc == 0x14566eu && result.serial == 11, "bad complete call");
            auto check = [&](const char *field, const Json &actual) {
                if (actual != row.at(field)) throw std::runtime_error("physical register mismatch " +
                    row.at("id").dump() + " " + field + " direct=" + std::to_string(result.direct) +
                    " actual=" + actual.dump() + " expected=" + row.at(field).dump());
            };
            check("final_gp", a.gp);
            check("final_xmm", a.xmm);
            check("final_eflags", a.eflags);
            check("final_fp", {a.floating_point->x87_control_word, a.x87_status, a.floating_point->mxcsr});
            for (const auto &bank : row.at("banks")) {
                const auto after = decode(bank.at("after"));
                require(std::ranges::equal(memory.view(bank.at("address"), after.size()), after), "physical store mismatch");
            }
        }
        return std::move(result);
    }
};

void same(const Result &a, const Result &b, Mode mode = Mode::normal) {
    if (!(a.memory == b.memory && a.pc == b.pc && a.events == b.events && a.fault == b.fault && a.serial == b.serial))
        throw std::runtime_error("effect or fault prefix mismatch " + Json{{"mode", unsigned(mode)},
            {"memory", a.memory == b.memory}, {"pc", {a.pc, b.pc}}, {"events", {a.events, b.events}},
            {"fault", {a.fault, b.fault}}, {"serial", {a.serial, b.serial}}, {"direct", b.direct}}.dump());
    const auto &x = a.abi, &y = b.abi;
    require(x.gp == y.gp && x.xmm == y.xmm && x.eflags == y.eflags && x.fs_base == y.fs_base &&
            x.x87_status == y.x87_status && x.x87_depth == y.x87_depth && x.x87 == y.x87 &&
            x.floating_point->mxcsr == y.floating_point->mxcsr &&
            x.floating_point->x87_control_word == y.floating_point->x87_control_word &&
            bool(x.active_mmx) == bool(y.active_mmx), "register prefix mismatch");
}
}

int main(int argc, char **argv) {
    const bool disabled = argc == 3;
    const auto rows = Json::parse(std::ifstream(argv[1]));
    unsigned admitted{}, fallback{}, controls{}, stopped{};
    for (bool combat : {false, true}) {
        for (const auto &row : rows) {
            const auto original = Fixture(Mode::normal, 0).run(row, false, combat);
            const auto current = Fixture(Mode::normal, 0).run(row, true, combat);
            same(original, current);
            const bool direct = !disabled && row.at("direct").get<bool>();
            require(original.calls == 1 && current.direct == direct && current.calls == !direct, "wrong normal route");
            if (direct) ++admitted; else ++fallback;
        }
        for (unsigned n = 1; n <= unsigned(Mode::throwing_observer); ++n) {
            const auto mode = Mode(n);
            for (unsigned stop = 1; stop <= (mode >= Mode::guard ? 11u : 1u); ++stop) {
                const Word ordinal = mode >= Mode::guard ? stop : 0;
                const auto original = Fixture(mode, ordinal).run(rows.at(0), false, combat);
                const auto current = Fixture(mode, ordinal).run(rows.at(0), true, combat);
                same(original, current, mode);
                const bool direct = !disabled && (mode == Mode::after_query || mode == Mode::after_product);
                if (current.direct != direct) throw std::runtime_error("wrong transfer control " + std::to_string(n));
                if (ordinal) require(current.fault == "interruption" && current.events.size() == ordinal * 3,
                                     "wrong interrupted store");
                if (mode == Mode::after_product)
                    require(!current.fault.empty() && current.pc == 0x17ba8a, "missing continuation fault");
                ++controls;
                stopped += !current.fault.empty();
            }
        }
    }
    std::cout << Json{{"admitted", admitted}, {"fallback", fallback}, {"controls", controls}, {"stopped", stopped}} << '\n';
}
