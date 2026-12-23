// C6920 and 1AF3E0 through the real prepared-argument and live-state handoff.
// Control the geometry outcome so each call can stop, resume or change policy.
#include "native_tu15_motion_transfer_common.hpp"
#include "gameplay/units/native_tu15_effect_combat.hpp"
#include "physics/runtime/native_tu15_aim_visibility.hpp"
#include <random>

namespace {
using namespace motion_transfer_test;
namespace ray = native_frame_collision_ray;
using Packet = std::array<Word, 7>;
constexpr Word raised = 0xc6a14, center = 0xc6a7c, segment = 0x1af479;
constexpr Word page = 0x600d0000, sp = page + 0x1100, data = page + 0x1500;
constexpr Word headers = data + 0x100, first = 0xabcd0003, second = 0x12340005;
constexpr Word root1 = 0xa0100007, root2 = 0xb0200009, none = ~0u;
constexpr Word origin = data + 0x500, end_point = origin + 0x20;
enum class Test {
    clean, blocked, interrupted, trace_return, change_service, stale, negative, top, depth,
    narrow, observer, deny_push, deny_call, watch, trace_call, revoke, edit_mask, edit_origin,
    edit_delta, edit_first, edit_second, edit_output, count
};
struct Result {
    Abi abi{};
    std::array<std::byte, 8192> stack{};
    std::vector<Word> events, instructions, typed;
    std::vector<Packet> packets;
    std::vector<Abi> calls;
    std::vector<Store> records;
    std::string error;
    std::uint64_t writes{};
    Word pc{}, resume{};
};
struct Live : ray::State {
    using ray::State::State;
    ray::PreparedArguments::Slot primary_ray;
};
struct World {
    Word site, seed;
    Test test;
    Result result;
    SourceRuntimeMemory bank;
    Services services;
    std::optional<Serial> serial;
    Observer observe;
    bool trace{}, second_trace{}, valid = true;
    Word &pc = result.pc;
    Word read(Word at) const { return physics_step_detail::r(bank, at, 4); }
    void put(Word at, Word value, Word n = 4) {
        bank.write(at, std::as_bytes(std::span(&value, 1)).first(n));
    }
    void point(Word at, float x, float y, float z) {
        for (float f : {x, y, z}) { put(at, std::bit_cast<Word>(f)); at += 4; }
    }
    struct Required {
        World *world;
        void operator()(SourcePhysicsContactMemory &, const SourcePhysicsContactRuntimeCall &,
                        Abi &, const Observer &) const { throw std::logic_error("Unexpected service"); }
        static bool matches(const Services::RequiredOwner &callback, const void *context) noexcept {
            const auto *p = callback.target<Required>();
            return p && p->world == context;
        }
    };
    static bool check(const void *p, const ray::Owner &owner, const Services &services) noexcept {
        const auto &w = *static_cast<const World *>(p);
        return w.valid && &w.services == &services && &w.bank == &owner.bank && &w.pc == &owner.cursor;
    }
    static bool enter(ray::State &s, const ray::Arguments &args) {
        return ray::deliver<Live>(s, args, [](Live &child) {
            const auto *ready = child.primary_ray.take();
            require(ready && !child.primary_ray.take(), "Packet must be consumed exactly once");
            auto &w = *child.services.required_owner.target<Required>()->world;
            w.result.typed.push_back(w.pc);
            w.query(child, w.pc, &ready->value());
        });
    }
    void query(ray::State &s, Word at, const ray::Arguments *delivered) {
        auto &g = s.gp;
        const Word entry = g[4], top = entry + 28u;
        require(pc == at && read(entry) == at + 5, "Wrong ray resume address");
        Packet packet{entry};
        for (Word i = 1; i < packet.size(); ++i) packet[i] = read(entry + 4*i);
        if (delivered) {
            const auto &[esp, mask, start, delta, ignore, other, output] = *delivered;
            require(packet == Packet{esp, mask, start, delta, ignore, other, output}, "Stale packet");
        }
        const auto expected = at == segment
            ? Packet{entry, 0x16808c2du, origin, top + 8u,
                     seed & 2u ? none : root2, seed & 1u ? none : root1, top + 0x14u}
            : Packet{entry, 0x14800001u, top + (at == raised ? 88u : 52u),
                     top + (at == raised ? 4u : 128u), second, first, top + 0xecu};
        auto actual = expected;
        if (at == site && test >= Test::edit_mask) actual[1 + unsigned(test)-unsigned(Test::edit_mask)] ^= 4;
        require(packet == actual, "Unexpected argument order or payload");
        result.packets.push_back(packet);
        result.calls.push_back(s.save());
        // The live child can stop after publishing memory and registers.
        physics_step_detail::w(bank, observe, 0x16c620u, expected[6], 4, seed ^ at);
        g[2] ^= 0xface1357;
        g[1] += 3;
        s.xmm[3] = _mm_set_ss(19.5f);
        s.flags.minus(1, 2, 4);
        if (at == site && test == Test::interrupted) {
            g[4] -= 8;
            throw std::runtime_error("Stopped collision child");
        }
        g[4] = top;
        g[0] = 0xcded1200u | (at == raised ? site == center : at == segment && test == Test::blocked);
        if (at == site && test == Test::trace_return) trace = true;
        if (at == site && test == Test::change_service)
            services.instruction = [this](Word address) { result.instructions.push_back(address); pc = address; };
    }
    void route(ray::State &s, Word target, Word at) {
        auto &g = s.gp;
        if (target == 0x16c620) return query(s, at, nullptr);
        if (target == 0xe1b40 && at == 0xc698b) {
            point(g[1], 2.f, -3.f, 1.f);
            put(read(g[4]+4), std::bit_cast<Word>(2.f));
            g[4] += 12;
        } else if (target == 0xfcec0 && at == 0xc69c0) {
            point(g[0], -1.f, 1.f, 2.f);
            g[4] += 4;
        } else throw std::logic_error("Wrong pickup route");
    }
    World(Word at, Word salt, Test variant) : site(at), seed(salt), test(variant) {
        std::mt19937 rng(seed);
        for (auto &v : result.stack) v = std::byte(rng());
        bank.mount(page, result.stack, Access::ReadWrite, "ray test stack");
        const std::array<std::byte, 4096> blank{};
        bank.mount(0x4ec000, blank, Access::ReadWrite, "object table");
        put(sp, 0x60300000u);
        put(0x4ecbd0, data);
        put(data + 0x44, headers);
        for (const auto &[handle, parent] : {std::pair{first,root1}, {second,root2}, {root1,none}, {root2,none}}) {
            const Word i = handle & 0xffffu, object = data + 0x200 + i*0x40;
            put(headers + i*12 + 8, object);
            put(headers + i*12 + 3, handle == first ? 2 : 0, 1);
            put(object + 0x14, parent);
        }
        point(origin, -1.25f, 2.f, 7.5f);
        point(end_point, 2.f, 4.f, -3.f);
        auto &a = result.abi;
        for (auto &r : a.gp) r = rng();
        for (auto &x : a.xmm) for (auto &r : x) r = rng();
        a.gp[4] = sp;
        a.gp[7] = site == segment ? origin : second;
        a.gp[6] = first;
        a.gp[0] = seed & 1u ? none : first;
        a.gp[1] = seed & 2u ? none : second;
        a.gp[3] = end_point;
        a.eflags = 2u | (rng() & 0x8d5u) | (test == Test::negative ? 0x400u : 0u);
        a.fs_base = rng();
        a.floating_point = SourcePhysicsFactoryFloatingPoint{0x27fu, 0x1f80u | (seed & 63u)};
        a.x87_status = (seed & 63u) | (test == Test::top ? 0x1800u : 0u);
        if (test == Test::depth) { a.x87_depth = 1; a.x87[0] = -1.25L; }
        services.instruction = [this](Word instruction) { pc = instruction; result.instructions.push_back(pc); };
        services.instruction_cursor = {&pc, &trace, &second_trace, literal_sites, std::this_thread::get_id(),
                                       &services.instruction.target_type(), true, true};
        services.required_owner = Required{this};
        services.required_owner_policy = {&services.required_owner.target_type(), std::this_thread::get_id(),
                                          this, &Required::matches};
        if (test == Test::stale) services.required_owner_policy.executor = {};
        if (test == Test::observer) observe = [this](const Store &record) { result.records.push_back(record); };
        if (test == Test::deny_push || test == Test::deny_call) {
            const auto refuse = test == Test::deny_call ? site :
                (site == segment ? 0x1af45cu : site == raised ? 0xc69f1u : 0xc6a53u);
            source_runtime_register_write_guard(bank, this, [this,refuse](Word address, std::size_t n) {
                result.events.insert(result.events.end(), {pc, address, Word(n)});
                if (pc == refuse) throw std::runtime_error("Rejected ray store");
            });
        }
        if (test >= Test::watch) source_runtime_register_write_observer(bank, this, [this](Word address, std::size_t n) {
            result.events.insert(result.events.end(), {pc, address, Word(n)});
            if (pc != site || address != sp - (site == segment ? 0x70u : 0x148u) - 28u) return;
            if (test == Test::trace_call) trace = true;
            if (test == Test::revoke) valid = false;
            if (test >= Test::edit_mask) {
                const Word word = address + 4u * (1u + unsigned(test)-unsigned(Test::edit_mask));
                put(word, read(word) ^ 4u);
            }
        });
        serial.emplace(bank, Serial::Visibility::CallBoundary);
    }
    ~World() {
        if (test == Test::deny_push || test == Test::deny_call) source_runtime_unregister_write_guard(bank,this);
        if (test >= Test::watch) source_runtime_unregister_write_observer(bank,this);
    }
    Result run(bool enabled, bool literal) {
        physics_step_detail::FpScope controls(*result.abi.floating_point);
        ray::State s(bank, observe, services, SourcePhysicsContactImage::TitleUpdate15);
        s.load(result.abi);
        const ray::Owner owner{bank, *serial, this, pc, test == Test::narrow ? sp : page, page + 0x2000u};
        std::optional<ray::Scope> scope;
        if (enabled) scope.emplace(owner, this, check, enter);
        auto dispatch = [&](ray::State &child, Word target, Word pc) { route(child, target, pc); };
        try {
            if (site != segment) {
                result.resume = native_effect_combat::bridge<0xc6920, 0xc6dc1>(s, dispatch);
            } else if (literal) native_aim_visibility::run<true>(s, dispatch);
            else native_aim_visibility::run<false>(s, dispatch);
        } catch (const std::runtime_error &e) { result.error = e.what(); }
        result.abi = s.save();
        result.writes = serial->load();
        bank.read(page, result.stack);
        return std::move(result);
    }
};

void compare(Word site, Word seed, Test test, bool literal, bool active) {
    const auto a = World(site, seed, test).run(false, literal);
    const auto b = World(site, seed, test).run(true, literal);
    require(a.stack == b.stack && a.events == b.events && a.instructions == b.instructions &&
            a.records == b.records && a.packets == b.packets && a.pc == b.pc && a.resume == b.resume &&
            same(a.abi, b.abi) && a.calls.size() == b.calls.size() && a.error == b.error &&
            a.writes == b.writes, "Gameplay ray parent mismatch");
    for (unsigned i = 0; i < a.calls.size(); ++i) require(same(a.calls[i], b.calls[i]), "Child ABI mismatch");
    const bool interrupted = test == Test::interrupted || test == Test::deny_push || test == Test::deny_call;
    require(interrupted == !a.error.empty(), "Lost ray interruption");
    const bool resume = test == Test::change_service || test == Test::trace_call || test == Test::trace_return;
    require(a.resume == (site != segment && resume ? site + 5 : 0u), "Wrong trace continuation");
    require(a.calls.size() == (site == center) + (test != Test::deny_push && test != Test::deny_call),
            "Wrong ray count");
    std::vector<Word> expected;
    if (active && (test < Test::stale || test > Test::observer)) {
        if (site == center) expected.push_back(raised);
        if (test < Test::stale || test == Test::watch) expected.push_back(site);
    }
    require(b.typed == expected && a.typed.empty(), "Incorrect prepared delivery count");
}
}

int main(int argc, char **) {
    unsigned runs = 0;
    for (auto site : {raised, center, segment}) for (bool literal : {true, false}) {
        if (site != segment && !literal) continue;
        for (unsigned n = 0; n < unsigned(Test::count); ++n) for (unsigned i = 0; i < 4; ++i) {
            try { compare(site, n*1016u + i, Test(n), literal, argc == 1); }
            catch (...) {
                std::cerr << "site " << std::hex << site << std::dec << " test " << n << " seed " << i << '\n';
                throw;
            }
            ++runs;
        }
    }
    std::cout << runs << " gameplay ray parent comparisons matched\n";
}
