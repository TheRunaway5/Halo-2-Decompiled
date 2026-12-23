#include "native_tu15_frame_misc_harness.hpp"
#include "audio/native_tu15_portal_selection_output.hpp"

namespace halo2 {
class PhysicsLiveWorldTu15 {
public:
    static void seal(SourcePhysicsContactRuntimeServices &s) {
        s.immutable_instruction_cursor.services_ = &s;
    }
};
}

namespace {
using namespace halo2;
using namespace physics_world_runtime_detail;
using Word = std::uint32_t;
using Snapshot = native_object_tick_detail::Registers<WorldState>;
using Abi = SourcePhysicsContactRuntimeAbi;
using Services = SourcePhysicsContactRuntimeServices;
using Memory = frame_misc_harness::Memory;

constexpr Word stack = 0x600d8000, structure = 0x21000000, portals = structure + 0x1000;
constexpr Word partitions = structure + 0x2000, links = structure + 0x2100, connections = structure + 0x2400;
constexpr Word parameters = structure + 0x3000, outputs = structure + 0x6000;
constexpr Word calls[]{0x190638, 0x190652, 0x19077f, 0x1909b8};

struct Fault {};
struct Event {
    Word pc, address, width, data;
    bool operator==(const Event &) const = default;
};
struct Bank : Memory {
    Word pc{}, stop{}, interrupt{}, trace_after{};
    unsigned instructions{};
    bool trace{};
    mutable std::vector<Event> accesses;
    std::vector<std::pair<Word, Snapshot>> children;
    void read(Word at, std::span<std::byte> data) const override {
        accesses.push_back({pc, at, Word(data.size()), 0});
        if (accesses.size() == stop) throw Fault{};
        Memory::read(at, data);
    }
    void write(Word at, std::span<const std::byte> data) override {
        Word value{};
        if (data.size() > 4) throw std::logic_error("Unexpected wider store");
        std::memcpy(&value, data.data(), data.size());
        accesses.push_back({pc, at, Word(data.size()) | 0x100u, value});
        if (accesses.size() == stop) throw Fault{};
        Memory::write(at, data);
    }
};

void child(WorldState &s, Word target, Word site) {
    auto &m = static_cast<Bank &>(s.memory);
    if (m.pc != site || m.get(s.gp[4]) != site + 5) throw std::logic_error("Invalid service continuation");
    m.children.emplace_back(target, Snapshot::capture(s));
    if (site == m.interrupt) throw Fault{};
    if (site == m.trace_after) m.trace = true;
    if (target == 0x140910) {
        const Word sp = s.gp[4];
        const Word count = std::min(64u, s.gp[0]);
        if (m.get(sp + 8) != 0x18dc40 || m.get(sp + 12) != sp + 16 + 0x38 ||
            s.gp[1] != sp + 16 + 0x238 || m.get(sp + 4) != sp + 16 + 0x2c) throw std::logic_error("Invalid portal sort");
        // Exercise a reordered list without importing another owner.
        if (count > 1 && s.gp[3] & 1) {
            const auto first = m.get(s.gp[1]), last = m.get(s.gp[1] + 4 * (count - 1));
            m.put(s.gp[1], last);
            m.put(s.gp[1] + 4 * (count - 1), first);
        }
        if (m.get(structure + 0x54)) m.put(sp + 16 + 0x454, outputs + 0x500);
        s.gp[4] += 16;
        s.gp[2] = 0x110033u;
    } else {
        s.gp[4] += 4;
        if (target == 0x253070 || target == 0x14dd70) {
            s.xmm[0] = _mm_set_ss(target == 0x253070 ? -18.f : 3.f);
        } else if (target == 0x220200) {
            s.gp[0] = std::bit_cast<Word>(_mm_cvtss_f32(s.xmm[0]));
        } else throw std::logic_error("Invalid portal child");
    }
}
void dispatch(WorldState &s, Word target, Word site, bool tail) {
    if (tail) throw std::logic_error("Unexpected tail transfer");
    child(s, target, site);
}
void run_14dd70(WorldState &s) { child(s, 0x14dd70, 0x190652); }
void run_220200(WorldState &s) { child(s, 0x220200, 0x1909b8); }
#include "portal.inc"

struct Case {
    Word seed, fail_at{}, stop_child{}, trace_after{};
    bool trace{}, unsealed{};
};

void populate(Bank &m, Word seed) {
    m.put(stack - 2048, 0);
    m.put(stack, 0x4abcd);
    m.put(stack + 4, structure);
    m.put(stack + 8, 0);
    m.put(stack + 12, 3);
    m.put(stack + 16, std::bit_cast<Word>(-15.f));
    m.put(stack + 20, outputs + 4 * (seed % 2));
    m.put(stack + 24, (seed & 1) ? outputs + 0x100 : 0);
    m.put(stack + 28, (seed & 2) ? outputs + 0x200 : 0);
    m.put(stack + 32, (seed & 4) ? outputs + 0x300 : 0);
    m.put(stack + 36, (seed & 8) ? outputs + 0x400 : 0);
    if (seed % 17 == 9) m.put(stack + 28, outputs + 0x100);
    if (seed % 13 == 12) m.put(stack + 36, outputs + 0x200);
    m.put(structure + 0x54, seed % 3 == 2);
    m.put(structure + 0x60, connections);
    m.put(structure + 0xa0, portals);
    constexpr Word sizes[]{3, 8, 1, 0, 32, 2, 63, 64, 4, 6, ~0u};
    Word count = sizes[(seed / 16) % std::size(sizes)];
    m.put(structure + 0xd4, count);
    m.put(structure + 0xd8, parameters);
    m.put(structure + 0x14c, partitions);
    m.put(partitions + 4, seed % 5);
    m.put(partitions + 8, links);
    m.put(portals + 0x72, seed % 7 == 6 ? 0xffff : 0, 2);
    m.put(portals + 0x78, 0, 2);
    for (Word i = 0; i != 4; ++i) {
        m.put(links + 2 * i, i | ((i & 1) << 15), 2);
        m.put(connections + 36 * i + (i & 1) * 2, 1 + i, 2);
        m.put(connections + 36 * i + 0x18, seed % 13 == i ? 0x28 : 0, 1);
        m.put(portals + 0xb0 * (i + 1) + 0x72, i == 3 ? 0xffff : (i == 2 ? 0 : 1 + i), 2);
    }
    m.put(outputs, 0x76543210);
    constexpr Word levels[]{0, 0xc1000000, 0xc1500000, 0xc2800000, 0x7fc12345, 0x7f800000,
                            0x80000001, 0xff800000, 0x3f000000, 0x7f881234};
    for (Word i = 0; i < 64; ++i)
        m.put(parameters + i * 0x64 + 0x44, levels[(seed / 3 + i) % std::size(levels)]);
    m.put(0x45695c, std::bit_cast<Word>(-64.f));
    m.put(0x46a180, std::bit_cast<Word>(-64.f));
    m.put(0x46a0d0, std::bit_cast<Word>(1.f));
    m.put(0x46a0e4, std::bit_cast<Word>(3.f));
    m.put(0x46a11c, std::bit_cast<Word>(2.f));
    m.put(0x46a0ec, std::bit_cast<Word>(0.0001f));
    m.put(0x46a12c, std::bit_cast<Word>(0.05f));
    m.put(0x455b0c, seed % 11 ? 0xc2c00000u : 0x3f800000u);
    m.put(0x455b14, std::bit_cast<Word>(2.3025851f));
}

struct Run {
    Bank bank;
    Snapshot result;
    bool interrupted{};
    void execute(Case test, bool candidate) {
        auto &m = bank;
        populate(m, test.seed);
        m.stop = test.fail_at;
        m.interrupt = test.stop_child;
        m.trace_after = test.trace_after;
        m.trace = test.trace;
        Services services;
        services.instruction = [&](Word site) { ++m.instructions; m.pc = site; };
        const std::array sites{0x38846eu, 0x21f590u, 0x33b595u};
        services.instruction_cursor = {&m.pc, &m.trace, nullptr, sites, std::this_thread::get_id(),
                                       &services.instruction.target_type(), true, true};
        if (!test.unsealed) PhysicsLiveWorldTu15::seal(services);
        Abi abi{};
        std::mt19937 random(test.seed);
        for (auto &v : abi.gp) v = random();
        abi.gp[4] = stack;
        abi.eflags = 0x2u | (random() & 0x8d5u);
        SourcePhysicsContactRecordObserver observer;
        WorldState s(m, observer, services, SourcePhysicsContactImage::TitleUpdate15);
        s.load(abi);
        for (auto &x : s.xmm) x = _mm_castsi128_ps(_mm_set1_epi32(int(random())));
        const auto mxcsr = _mm_getcsr();
        _mm_setcsr(0x1f80u | ((test.seed & 3) << 13) | (test.seed & 4 ? 0x8040u : 0));
        try {
            (candidate ? active::run_190520 : original::run_190520)(s);
        } catch (const Fault &) { interrupted = true; }
        result = Snapshot::capture(s);
        _mm_setcsr(mxcsr);
    }
};
} // namespace

int main(int argc, char **argv) {
    const unsigned cases = argc == 2 ? std::stoul(argv[1]) : 4096;
    unsigned compared{}, faults{}, direct{}, stopped{}, activated{}, observed{};
    std::set<Word> sites, callbacks;
    setenv("HALO2_NATIVE_FRAME_TICK_STATS", "1", 1);
    const bool reference = std::getenv("HALO2_REFERENCE_AUDIO_PORTAL_OUTPUT");
    auto compare = [&](Case test) {
        Run left, right;
        left.execute(test, false);
        const auto before = native_portal_selection_seed::output_counts()->publications;
        right.execute(test, true);
        const bool published = native_portal_selection_seed::output_counts()->publications != before;
        auto &a = left.bank;
        auto &b = right.bank;
        const auto failure = [&] {
            std::fprintf(stderr, "seed=%u stop=%u child=%x trace=%x pc=%x/%x accesses=%zu/%zu "
                         "gp=%u flags=%x/%x mxcsr=%x/%x fp=%x/%x memory=%u\n", test.seed, test.fail_at,
                         test.stop_child, test.trace_after, a.pc, b.pc, a.accesses.size(), b.accesses.size(),
                         left.result.gp == right.result.gp, left.result.flags.bits(), right.result.flags.bits(),
                         left.result.mxcsr, right.result.mxcsr, left.result.fp.status, right.result.fp.status,
                         a.same(b));
            for (std::size_t i = 0; i < std::min(a.accesses.size(), b.accesses.size()); ++i)
                if (a.accesses[i] != b.accesses[i]) {
                    const auto x = a.accesses[i], y = b.accesses[i];
                    std::fprintf(stderr, "access %zu at %x/%x addr=%x/%x data=%x/%x\n", i,
                                 x.pc, y.pc, x.address, y.address, x.data, y.data);
                    break;
                }
            for (std::size_t i = 0; i < std::min(a.children.size(), b.children.size()); ++i) {
                const auto &x = a.children[i].second, &y = b.children[i].second;
                if (!x.same(y)) std::fprintf(stderr, "child=%zu target=%x gp=%u flags=%x/%x fp=%x/%x xmm=%u\n",
                        i, a.children[i].first, x.gp == y.gp, x.flags.bits(), y.flags.bits(),
                        x.fp.status, y.fp.status, x.xmm == y.xmm);
            }
            std::exit(1);
        };
        if (a.pc != b.pc || a.accesses != b.accesses || a.children.size() != b.children.size() ||
            left.interrupted != right.interrupted || !left.result.same(right.result) || !a.same(b)) failure();
        // The prepared literal path can publish a valid cursor without
        // calling the instruction hook. Tracing always requires the hook.
        if (test.trace && a.instructions != b.instructions) failure();
        if (published && (test.trace || test.unsealed || reference)) failure();
        for (const auto &e : b.accesses) sites.insert(e.pc);
        for (std::size_t i = 0; i < a.children.size(); ++i) {
            if (a.children[i].first != b.children[i].first || !a.children[i].second.same(b.children[i].second))
                failure();
            callbacks.insert(a.children[i].first);
        }
        ++compared;
        faults += left.interrupted;
        stopped += test.stop_child && left.interrupted;
        activated += test.trace_after && !test.trace && b.trace;
        observed += test.trace || test.unsealed;
        direct += published;
        return unsigned(a.accesses.size());
    };
    for (Word seed = 0; seed < cases; ++seed) {
        const auto total = compare({seed});
        if (seed < 32) for (Word i = 1; i <= total; ++i) compare({seed, i});
        if (seed < 128) {
            compare({seed, 0, 0, 0, true});
            compare({seed, 0, 0, 0, false, true});
            for (Word site : calls) {
                compare({seed, 0, site});
                compare({seed, 0, 0, site});
            }
        }
    }
    std::printf("{\"cases\":%u,\"faults\":%u,\"stopped\":%u,\"tracing\":%u,\"observed\":%u,"
                "\"sites\":%zu,\"children\":%zu,\"direct\":%u}\n",
                compared, faults, stopped, activated, observed, sites.size(), callbacks.size(), direct);
    return !faults || !stopped || !activated || callbacks.size() != 4 || (reference ? direct != 0 : direct < cases);
}
