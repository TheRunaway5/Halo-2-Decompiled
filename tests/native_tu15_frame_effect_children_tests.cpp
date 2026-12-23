// Compiled by validate_native_frame_effect_children_tu15.py. The generated
// fragments are the unobserved 17BEB0 owner, binding and 17C236 caller.
#include "physics/runtime/native_tu15_frame_effect_body_kernel.hpp"
#include "physics/runtime/native_tu15_frame_effect_event_kernel.hpp"
#include "gameplay/units/native_tu15_effect_parts.hpp"
#include "gameplay/units/native_tu15_effect_follow.hpp"
#include <fstream>
#include <iostream>
#include <nlohmann/json.hpp>

namespace halo2 {
class PhysicsLiveWorldTu15 {
public:
    static void seal(SourcePhysicsContactRuntimeServices &s) { s.immutable_instruction_cursor.services_ = &s; }
};
namespace {
using namespace physics_world_runtime_detail;
using WorldState = native_frame_effect_update::SharedState;
thread_local void (*child)(WorldState &, std::uint32_t);
void dispatch(WorldState &s, std::uint32_t target, std::uint32_t site, bool tail) {
    if (site != 0x17bf01u || target != 0x158290u || tail) throw std::logic_error("wrong owner child");
    child(s, target);
}
void run_17bb10(WorldState &s) { child(s, 0x17bb10u); }
void run_17bd40(WorldState &s) { child(s, 0x17bd40u); }
#include "effect_children_owner.inc"
}
#include "effect_children_binding.inc"
}

namespace {
using namespace halo2;
using namespace native_frame_effect_transfer;
using State = native_frame_effect_update::SharedState;
using Serial = SourceRuntimeWriteSerial;
using Json = nlohmann::json;
using Access = SourceRuntimeMemory::Access;
constexpr std::array sites{0x38846eu, 0x21f590u, 0x33b595u};
constexpr Word root = 0x600f0000;
void require(bool ok, const std::string &why) {
    if (!ok) throw std::runtime_error(why);
}
std::vector<std::byte> decode(const std::string &s) {
    auto digit = [](char c) { return c >= 'a' ? c - 'a' + 10 : c - '0'; };
    std::vector<std::byte> bytes;
    bytes.reserve(s.size() / 2);
    for (std::size_t i = 0; i < s.size(); i += 2) bytes.push_back(std::byte(16 * digit(s[i]) + digit(s[i + 1])));
    return bytes;
}
enum class Mode {
    normal, observed, watched, guard, stale, trace, unsealed, anchored, retired, short_stack, wrong_thread,
    wrong_cursor, nested, direction, serial, missing_field, missing_stack, readonly_stack, wrong_return,
    wrong_caller, split, live_float, active_mmx, wrong_unit, changed, remount, shifted, policy, throwing
};
struct Result {
    Abi abi{};
    Word pc{}, stop{};
    std::uint64_t serial{}, direct{}, fields{}, ordered{};
    std::vector<Word> events, children;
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
    Word other{}, interrupt{};
    bool mutated{}, typed_child{};
    struct Required {
        Fixture *self;
        void operator()(Memory &m, const SourcePhysicsContactRuntimeCall &call, Abi &a, const Observer &o) const {
            require(!call.tail && call.instruction == 0x17c239u && call.target == 0x17beb0u, "wrong parts route");
            physics_step_detail::FpScope fp(*a.floating_point);
            State s{m, o, self->services, SourcePhysicsContactImage::TitleUpdate15};
            s.load(a);
            try { run_17beb0(s); } catch (...) { a = s.save(); throw; }
            a = s.save();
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
        if (!result.pc) return;
        result.events.insert(result.events.end(), {result.pc, at, bytes});
        if (interrupt && result.events.size() == 3 * interrupt) throw std::runtime_error("interruption");
    }
    Fixture(Mode m, unsigned ordinal) : mode(m), interrupt(ordinal) {
        services.instruction = [this](Word site) { result.pc = site; };
        services.instruction_cursor = {&result.pc, &trace, &second, sites, std::this_thread::get_id(),
                                       &services.instruction.target_type(), true, true};
        services.required_owner = Required{this};
        services.required_owner_policy = {&services.required_owner.target_type(), std::this_thread::get_id(),
                                          this, Required::matches};
        if (mode == Mode::stale) services.required_owner_policy.owner = &other;
        if (mode == Mode::trace) trace = true;
        if (mode == Mode::wrong_thread) services.instruction_cursor.executor = std::thread::id{};
        if (mode == Mode::wrong_cursor) services.instruction_cursor.position = &other;
        if (mode != Mode::unsealed) PhysicsLiveWorldTu15::seal(services);
        if (mode == Mode::observed)
            observer = [this](const SourcePhysicsContactRecordStore &s) { observe(s.address, s.written.size()); };
    }
    ~Fixture() {
        if (mode == Mode::guard) source_runtime_unregister_write_guard(memory, &observer);
        if (mode == Mode::watched) source_runtime_unregister_write_observer(memory, &observer);
    }
    void put(Word at, Word value) {
        memory.write(at, std::as_bytes(std::span(&value, 1)));
    }
    void descendant(State &s, Word target) {
        if (typed_child) {
            require(Provider::current && native_indexed_gate_transfer::Provider::current &&
                    !s.effect_input, "lost nested grants or leaked input");
        }
        const auto sp = s.gp[4];
        const auto arg = [&](Word offset) { return physics_step_detail::r(s.memory, sp + offset); };
        result.children.insert(result.children.end(), {target, sp, arg(0), s.gp[0], s.gp[2]});
        if (target == 0x17bd40u) {
            result.children.push_back(arg(4));
            if (mutated) require(arg(4) == 0xaacc0002u, "stale post-child handle");
        }
        if (target == 0x17bb10u) {
            result.children.push_back(arg(16));
            result.children.push_back(s.save().xmm[0][0]);
        }
        result.stop = target;
        if (mode < Mode::changed || mode == Mode::throwing) throw std::runtime_error("child entry");
        // These calls are independent adversarial return controls. Rebind
        // both the storage and the arguments before the next TU1.5 load.
        if (mode == Mode::remount) memory.restore(memory.checkpoint());
        if (mode == Mode::policy) services.required_owner_policy.owner = &other;
        const Word moved = mode == Mode::shifted ? 4u : 0u;
        s.gp[4] += (target == 0x17bb10u ? 24u : target == 0x17bd40u ? 8u : 4u) + moved;
        s.gp[0] = target == 0x17bd40u ? 0x13001100u : 1u;
        if (target == 0x17bb10u && mutated) {
            require(result.children[result.children.size() - 2] == 0x6a715432u &&
                    result.children.back() == 0x7fa78212u, "stale post-child position or scale");
            throw std::runtime_error("checked live arguments");
        }
        mutated = true;
        const Word base = s.gp[4] + (target == 0x158290u ? 24u : 28u);
        if (target == 0x17bb10u) {
            // A returning part can expose another part in the same walk.
            put(0x13000b30u, 2);
            put(0x13000618u, 0x13000c38u);
            put(0x1300061cu, 1);
            put(0x13000c40u, 2);
            put(base - 8u, 0);
        }
        put(base + 4u, 0xaacc0002u);
        put(base + 8u, 0x7fa78212u);
        put(base + 12u, 0x6a715432u);
        if (target == 0x158290u && moved) put(base - 12u, 0);
    }
    void parts_call(Abi &abi) {
        auto &gp = abi.gp;
        const auto save = [&](Word site, Word value) {
            result.pc = site;
            physics_step_detail::w(memory, observer, site, gp[4] - 4u, 4, value);
            gp[4] -= 4;
        };
        const auto recheck = [](Word) {};
        const auto invoke = [&](Word site, Word target) {
            typed_child = false;
            save(site, site + 5u);
            services.required_owner(memory, {site, target, false}, abi, observer);
        };
        typed_child = true;
#include "effect_children_call.inc"
        result.stop = 0x17c23eu;
    }
    template<bool DeathCycle>
    void body_call(Abi &abi, bool light) {
        physics_step_detail::FpScope controls(*abi.floating_point);
        State state{memory, observer, services, SourcePhysicsContactImage::TitleUpdate15};
        state.load(abi);
        auto route = [&](State &s, Word target, Word site) {
            require(target == 0xbcdf0u && site == (light ? 0x17c55cu : 0x17c3b7u), "wrong body route");
            native_object_body_detail::run_source_frame(s, [](const auto &) { return true; });
        };
        native_effect_follow_detail::Adapter<State, decltype(route), DeathCycle> frame(state, &result.pc, nullptr, route);
        frame.load();
        native_effect_follow_detail::Kept kept{};
        frame.refresh(kept);
        try { frame.verified(kept, 0, light); } catch (...) { abi = state.save(); throw; }
        require(frame.gp == state.gp && !frame.depth, "missing body publication");
        abi = state.save();
        result.stop = light ? 0x17c561u : 0x17c3bcu;
    }
    Result run(const Json &row, bool bound) {
        const bool parts = row.at("entry") == 0x17c236u;
        const bool light = row.at("entry") == 0x17c558u;
        auto &a = result.abi;
        a.gp = row.at("gp");
        a.eflags = row.at("eflags");
        a.xmm = row.at("xmm");
        a.fs_base = 0x60310200u;
        const auto &before_fp = row.at("before_fp");
        a.floating_point = FloatingPoint{before_fp[0].get<std::uint16_t>(), before_fp[2].get<Word>()};
        a.x87_status = before_fp[1];
        if (mode == Mode::live_float) { a.x87_depth = 1; a.x87[0] = 1.25L; }
        if (mode == Mode::active_mmx) a.active_mmx.emplace();
        if (mode == Mode::direction) a.eflags |= 0x400u;
        for (const auto &bank : row.at("banks")) {
            const Word at = bank.at("address");
            const auto data = decode(bank.at("before"));
            if (mode == Mode::missing_field && at == (parts ? 0x4f0000u : 0x4ec000u)) continue;
            if (at == root - 4096u && mode == Mode::missing_stack) {
                memory.mount(a.gp[4] - 8u, std::span(data).subspan(a.gp[4] - 8u - at), Access::ReadWrite, "partial");
            } else if (at == root - 4096u && mode == Mode::split) {
                const auto offset = a.gp[4] - 8u - at;
                memory.mount(at, std::span(data).first(offset), Access::ReadWrite, "lower");
                memory.mount(at + offset, std::span(data).subspan(offset), Access::ReadWrite, "upper");
            } else memory.mount(at, data, at == root - 4096u && mode == Mode::readonly_stack ?
                                Access::ReadOnly : Access::ReadWrite, "fixture");
        }
        if (mode == Mode::wrong_return) put(root, 0x60305555u);
        if (mode == Mode::wrong_caller) put(root - (parts ? 32u : 28u), 0x17c222u);
        if (mode == Mode::guard) source_runtime_register_write_guard(memory, &observer,
            [this](Word at, std::size_t size) { observe(at, size); });
        if (mode == Mode::watched) source_runtime_register_write_observer(memory, &observer,
            [this](Word at, std::size_t size) { observe(at, size); });
        Serial serial(memory, Serial::Visibility::CallBoundary);
        std::optional<Serial> secondary;
        if (mode == Mode::serial) secondary.emplace(memory);
        const Owner owner{memory, serial, this, result.pc,
            mode == Mode::short_stack ? a.gp[4] - 4u : root - 4096u, root + 4096u,
            [](const void *ctx, Word, std::size_t) noexcept {return static_cast<const Fixture *>(ctx)->mode != Mode::anchored;}};
        // Reproduce the already warm write dispatch of both real callers.
        const auto word = physics_step_detail::r(memory, 0x13000000u);
        put(0x13000000u, word);
        const auto before = serial.load();
        const auto *counts = parts_metrics();
        const auto fields = counts->fields, ordered = counts->ordered;
        const auto accepted = parts ? counts->direct : body_metrics()->direct;
        const auto fp = *a.floating_point;
        child = [](State &s, Word target) { s.services.required_owner.target<Required>()->self->descendant(s, target); };
        {
            std::optional<EventScope> event, nested_event;
            std::optional<BodyScope> body, nested_body;
            if (parts && bound) {
                event.emplace(owner, services, this, valid, root, &fp, native_frame_effect_update::parts);
                if (mode == Mode::nested)
                    nested_event.emplace(owner, services, this, valid, root, &fp, native_frame_effect_update::parts);
            }
            if (!parts && bound) {
                body.emplace(owner, services, this, valid, root);
                if (mode == Mode::nested) nested_body.emplace(owner, services, this, valid, root);
            }
            try {
                if (parts) parts_call(a);
                else if (mode == Mode::wrong_unit) body_call<false>(a, light);
                else body_call<true>(a, light);
            } catch (const std::exception &error) { result.fault = error.what(); }
        }
        require(!PartsCall::Provider::current && !Provider::current && !BodyQuery::Provider::current &&
                !native_indexed_gate_transfer::Provider::current,
                "provider escaped owner");
        result.direct = (parts ? counts->direct : body_metrics()->direct) - accepted;
        result.fields = counts->fields - fields;
        result.ordered = counts->ordered - ordered;
        result.serial = serial.load() - before;
        result.memory = memory.checkpoint();
        if (mode == Mode::normal) {
            auto check = [&](const char *field, const Json &value) {
                if (value != row.at(field)) throw std::runtime_error("physical mismatch " + row.at("name").dump() +
                    " " + field + " direct=" + std::to_string(result.direct) +
                    " actual=" + value.dump() + " expected=" + row.at(field).dump() + " fault=" + result.fault);
            };
            check("stop_before_entries", {result.stop});
            check("final_gp", a.gp);
            check("final_eflags", a.eflags);
            check("final_xmm", a.xmm);
            check("final_fp", {a.floating_point->x87_control_word, a.x87_status, a.floating_point->mxcsr});
            check("stores", result.serial);
            for (const auto &bank : row.at("banks")) {
                const auto after = decode(bank.at("after"));
                require(std::ranges::equal(memory.view(bank.at("address"), after.size()), after), "physical store mismatch");
            }
        }
        return std::move(result);
    }
};

void same(const Result &a, const Result &b, Mode mode) {
    if (!(a.memory == b.memory && a.pc == b.pc && a.events == b.events && a.fault == b.fault &&
          a.serial == b.serial && a.children == b.children && a.stop == b.stop))
        throw std::runtime_error("effect or fault prefix mismatch " + Json{{"mode", unsigned(mode)},
            {"memory", a.memory == b.memory}, {"pc", {a.pc, b.pc}}, {"events", {a.events, b.events}},
            {"fault", {a.fault, b.fault}}, {"serial", {a.serial, b.serial}}, {"direct", b.direct}}.dump());
    const auto &x = a.abi, &y = b.abi;
    require(x.gp == y.gp && x.xmm == y.xmm && x.eflags == y.eflags && x.fs_base == y.fs_base &&
            x.x87_status == y.x87_status && x.x87_depth == y.x87_depth && x.x87 == y.x87 &&
            x.floating_point->mxcsr == y.floating_point->mxcsr &&
            x.floating_point->x87_control_word == y.floating_point->x87_control_word &&
            bool(x.active_mmx) == bool(y.active_mmx), "register prefix mismatch " +
            Json{{"mode", unsigned(mode)}, {"direct", b.direct}, {"gp", {x.gp, y.gp}},
                 {"xmm", x.xmm == y.xmm}, {"flags", {x.eflags, y.eflags}}, {"x87", x.x87 == y.x87},
                 {"status", {x.x87_status, y.x87_status}}, {"depth", {x.x87_depth, y.x87_depth}},
                 {"mxcsr", {x.floating_point->mxcsr, y.floating_point->mxcsr}},
                 {"children", a.children}, {"pc", a.pc}, {"fault", a.fault}}.dump());
}
}

int main(int argc, char **argv) {
    require(argc == 4, "missing physical inputs and lane controls");
    const auto rows = Json::parse(std::ifstream(argv[1]));
    const bool parts_on = std::string(argv[2]) == "1", body_on = std::string(argv[3]) == "1";
    unsigned controls{}, stopped{}, admitted{}, fallback{}, changed{};
    for (const auto &row : rows) {
        const bool parts = row.at("entry") == 0x17c236u;
        const bool enabled = parts ? parts_on : body_on;
        auto run = [&](Mode mode, unsigned ordinal, bool expected) {
            const auto original = Fixture(mode, ordinal).run(row, false);
            const auto current = Fixture(mode, ordinal).run(row, true);
            same(original, current, mode);
            require(current.direct == (expected && enabled), "wrong transfer control " + row.at("name").dump() +
                    " mode=" + std::to_string(unsigned(mode)) + " direct=" + std::to_string(current.direct));
            if (ordinal) require(current.fault == "interruption" && current.events.size() == ordinal * 3,
                                 "wrong interrupted store");
            if (mode == Mode::normal) {
                admitted += current.direct;
                fallback += !current.direct;
            } else {
                ++controls;
                stopped += !current.fault.empty();
            }
            if (mode >= Mode::changed && mode < Mode::throwing) {
                require(current.fault == "checked live arguments", "lost mutated descendant " + current.fault);
                const auto reads = row.at("mode") == 3 ? 3u : 2u;
                const bool live = mode == Mode::changed || mode == Mode::remount;
                require(current.fields == (live && enabled ? reads : 0u) &&
                        current.ordered == (!live && enabled ? reads : 0u), "post-child read accounting");
                ++changed;
            }
        };
        run(Mode::normal, 0, row.at("direct"));
        if (row.at("id") >= 39) continue;
        if (parts && (row.at("mode") == 3 || row.at("mode") == 4 || row.at("mode") == 5)) {
            for (auto mode : {Mode::changed, Mode::remount, Mode::shifted, Mode::policy, Mode::throwing})
                run(mode, 0, true);
        }
        if (row.at("mode") != (parts ? 5 : 0)) continue;
        for (unsigned n = unsigned(Mode::observed); n <= unsigned(Mode::wrong_unit); ++n) {
            const auto mode = Mode(n);
            if (parts && mode == Mode::wrong_unit) continue;
            run(mode, 0, parts && mode == Mode::missing_field);
            if (mode == Mode::guard || mode == Mode::watched || mode == Mode::observed)
                for (unsigned i = 1; i <= row.at("stores").get<unsigned>(); ++i) run(mode, i, false);
        }
    }
    std::cout << Json{{"admitted", admitted}, {"fallback", fallback}, {"controls", controls},
                      {"stopped", stopped}, {"changed", changed}} << '\n';
}
