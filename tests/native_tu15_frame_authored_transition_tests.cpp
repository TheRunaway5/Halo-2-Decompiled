#include "native_tu15_frame_misc_harness.hpp"
#include "core/native_tu15_authored_transition.hpp"

namespace {
using namespace halo2;
using namespace physics_world_runtime_detail;
using Word = std::uint32_t;
using Snapshot = native_object_tick_detail::Registers<WorldState>;
using Memory = frame_misc_harness::Memory;
constexpr Word stack = 0x600ebff0, blob = 0x68000000, endpoints = blob + 20;
struct Stop {};
struct Store {
    Word pc, address, value;
    bool operator==(const Store &) const = default;
};
struct Bank : Memory {
    Word pc{}, seed{}, stop{}, child_index{}, activate{};
    bool trace{}, views{}, mutate{};
    unsigned instructions{};
    mutable unsigned borrowed{};
    std::vector<Snapshot> children;
    std::vector<Store> stores;
    std::vector<Word> traced;
    std::optional<std::span<const std::byte>> try_read_view(Word at, std::size_t n) const noexcept override {
        if (!views || (at & 4095u) + n > 4096u || stop) return {};
        auto i = pages.find(at >> 12);
        if (i == pages.end()) return {};
        ++borrowed;
        return std::span(*i->second).subspan(at & 4095u, n);
    }
    void read(Word at, std::span<std::byte> data) const override {
        if (pc == stop) throw Stop{};
        Memory::read(at, data);
        if (pc == 0x13defe && mutate)
            const_cast<Bank *>(this)->put(endpoints, 0x3e000000);
    }
    void write(Word at, std::span<const std::byte> data) override {
        if (pc == stop) throw Stop{};
        if (data.size() != 4) throw std::logic_error("Invalid transition store");
        Word value;
        std::memcpy(&value, data.data(), 4);
        stores.push_back({pc, at, value});
        Memory::write(at, data);
    }
};
__m128 reference_mul(__m128 a, __m128 b) {
    asm volatile("mulss %1,%0" : "+x"(a) : "x"(b));
    return a;
}
__m128 reference_add(__m128 a, __m128 b) {
    asm volatile("addss %1,%0" : "+x"(a) : "x"(b));
    return a;
}
void run_17f8a0(WorldState &s) {
    auto &b = static_cast<Bank &>(s.memory);
    b.children.push_back(Snapshot::capture(s));
    if (b.pc + 5 != b.get(s.gp[4])) throw std::logic_error("Wrong transition return");
    if (b.activate == ++b.child_index) b.trace = true;
    if (b.seed % 23 == 5) {
        b.put(s.gp[6] + 4, 0x7fc12345);
        b.put(blob + 1, 1, 1);
    }
    if (b.seed % 19 == 6) s.gp[6] = stack + 4;
    s.gp[2] = 0x99881144;
    s.gp[4] += 4;
    s.xmm[0] = _mm_set_ss(std::bit_cast<float>(b.get(endpoints + 16 + 4 * b.child_index)));
}
#include "transition.inc"
constexpr Word sites[]{0x13dee5, 0x13deea, 0x13def0, 0x13def5, 0x13defa, 0x13defe,
    0x13df06, 0x13df0a, 0x13df16, 0x13df1b, 0x13df24, 0x13df29, 0x13df2e,
    0x13df36, 0x13e0a9, 0x13e0af, 0x13e0bb, 0x13e0c9};
struct Result {
    Bank b;
    Snapshot state;
    bool failed{};
    void run(void (*routine)(WorldState &), Word seed, Word stop, unsigned change) {
        b.stop = stop;
        b.seed = seed;
        b.trace = change == 3;
        b.activate = change;
        b.views = seed % 5 != 3;
        b.mutate = seed % 7 == 4;
        std::mt19937 random(0x13dee5 + seed);
        constexpr Word special[]{0x7fc12345, 0xff818001, 0x7f800000, 0xff800000, 0x80000000,
                                  0x3f800000, 0, 1, 0x80800000};
        for (auto base : {stack, endpoints})
            for (Word i = 0; i <= 48; i += 4)
                b.put(base + i, seed % 3 ? Word(random()) : special[random() % std::size(special)]);
        b.put(blob, Word(random()) | 0x100u);
        b.put(blob + 1, stop ? 1 : seed & 1, 1);
        b.put(0x46a0d0, 0x3f800000);
        SourcePhysicsContactRuntimeServices services;
        services.instruction = [&](Word pc) {
            b.pc = pc;
            ++b.instructions;
            if (b.trace) b.traced.push_back(pc);
        };
        constexpr std::array policy{0x38846eu, 0x21f590u, 0x33b595u};
        services.instruction_cursor = {&b.pc, &b.trace, nullptr, policy, std::this_thread::get_id(),
                                       &services.instruction.target_type(), true, true};
        SourcePhysicsContactRecordObserver observer;
        WorldState s(b, observer, services, SourcePhysicsContactImage::TitleUpdate15);
        for (auto &v : s.gp) v = random();
        s.gp[3] = blob;
        s.gp[4] = stack;
        s.gp[6] = seed % 31 == 7 ? stack + 4 : endpoints;
        for (auto &x : s.xmm) x = _mm_castsi128_ps(_mm_set1_epi32(int(random())));
        const auto before = _mm_getcsr();
        _mm_setcsr(0x1f80u | ((seed & 3u) << 13) | (seed & 4u ? 0x8040u : 0u));
        try { routine(s); } catch (const Stop &) { failed = true; }
        state = Snapshot::capture(s);
        _mm_setcsr(before);
    }
};
} // namespace

int main(int argc, char **argv) {
    const Word cases = argc == 2 ? std::stoul(argv[1]) : 4096;
    const bool reference = std::getenv("HALO2_REFERENCE_AUTHORED_TRANSITION");
    unsigned comparisons{}, faults{}, borrowed{}, resumed{}, complete{};
    auto compare = [&](auto original, auto candidate, Word seed, Word stop, Word trace) {
        Result a, b;
        a.run(original, seed, stop, trace);
        b.run(candidate, seed, stop, trace);
        auto fail = [&] {
            std::fprintf(stderr, "seed=%u stop=%x trace=%u site=%x/%x gp=%u sse=%u mxcsr=%x/%x\n",
                         seed, stop, trace, a.b.pc, b.b.pc, a.state.gp == b.state.gp, a.state.xmm == b.state.xmm,
                         a.state.mxcsr, b.state.mxcsr);
            std::exit(1);
        };
        if (a.failed != b.failed || a.b.pc != b.b.pc || a.b.traced != b.b.traced ||
            a.b.stores != b.b.stores || !a.b.same(b.b) || !a.state.same(b.state) ||
            a.b.children.size() != b.b.children.size()) fail();
        for (std::size_t i = 0; i < a.b.children.size(); ++i)
            if (!a.b.children[i].same(b.b.children[i])) fail();
        ++comparisons;
        faults += b.failed;
        borrowed += b.b.borrowed;
        resumed += b.b.trace && trace && trace < 3;
        complete += !b.failed && !b.b.instructions;
    };
    for (Word n = 0; n < cases; ++n) {
        const Word stop = n < 576 ? sites[n % std::size(sites)] : 0;
        const Word trace = n % 8 < 4 ? n % 4 : 0;
        compare(support::original, support::candidate, n, stop, trace);
        compare(lens::original, lens::candidate, n, stop, trace);
    }
    std::printf("{\"cases\":%u,\"faults\":%u,\"borrowed\":%u,\"resumed\":%u,\"direct\":%u}\n",
                comparisons, faults, borrowed, resumed, complete);
    return !resumed || !faults || (reference ? borrowed || complete : !borrowed || !complete);
}
