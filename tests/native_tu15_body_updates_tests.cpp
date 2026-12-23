// validate_native_body_updates_tu15.py supplies both the pinned originals
// and the exact entry dispatch expressions from the build.
#include "native_tu15_frame_misc_harness.hpp"
#include "physics/runtime/native_tu15_body_updates.hpp"

namespace {
using namespace frame_misc_harness;
using Word = std::uint32_t;
struct Pair {
    Word entry;
    void (*original)(WorldState &);
    void (*replacement)(WorldState &);
};
Word selected(Word value, SourcePhysicsContactImage) { return value; }
constexpr Word stack = 0x60080000, origin = 0x61000000, output = 0x62000000;
constexpr Word vector = 0x63000000, bodies = 0x64000000, entry = 0x65000000, motion = 0x66000000;

void child(WorldState &s, Word target, Word arguments) {
    auto digest = entry_hash(s, target);
    for (Word i = 0; i <= arguments; i += 4) digest = mix(digest, r(s.memory, s.gp[4] + i, 4));
    log_call(digest);
    if (policy % 29 == 28) throw std::runtime_error("Interrupted body child");
    s.pop();
    s.gp[4] += arguments;
    s.gp[0] ^= policy;
    s.gp[6] += policy * 3;
    s.flags.logic(policy, 4);
}
void run_1d9080(WorldState &s) { child(s, 0x1d9080, 4); }
void dispatch(WorldState &s, Word target, Word site, bool tail) {
    if (tail || site != 0x2e5f15) throw std::runtime_error("Invalid body component call");
    child(s, target, 12);
}
// TU1.5 2E5772 and 2E57DF are both MULPS xmm0,xmm1 (0F 59 C1).
// Execute those bytes in their original registers in the reference only.
__m128 xbe_product(__m128 a, __m128 b) {
    __m128 result;
    asm volatile("movaps %1,%%xmm0\n\tmovaps %2,%%xmm1\n\t"
                 ".byte 0x0f,0x59,0xc1\n\tmovaps %%xmm0,%0"
                 : "=x"(result) : "x"(a), "x"(b) : "xmm0", "xmm1", "memory");
    return result;
}
#include "body.inc"

unsigned compiler_payloads{};
void check_product(const Case &c) {
    auto a = c.memory.clone(), b = c.memory.clone();
    auto unused = [](WorldState &) { return false; };
    const auto compiled = execute(a, c, false, unused, compiler_2e5760);
    const auto xbe = execute(b, c, false, unused, run_2e5760);
    if (compiled.instructions != xbe.instructions || compiled.fault != xbe.fault ||
        compiled.stores.size() != xbe.stores.size() || compiled.mxcsr != xbe.mxcsr)
        throw std::runtime_error("Compiled normalization control flow differs from the XBE");
    for (std::size_t i = 0; i < xbe.stores.size(); ++i) {
        const auto &x = xbe.stores[i], &y = compiled.stores[i];
        if (x == y) continue;
        if (x.instruction != y.instruction || x.address != y.address ||
            (x.instruction != 0x2e57e2u && x.instruction != 0x2e57ffu) ||
            x.written.size() != 8 || y.written.size() != 8)
            throw std::runtime_error("Unexpected normalization control store");
        for (unsigned lane : {0, 4}) {
            Word expected{}, actual{};
            std::memcpy(&expected, x.written.data() + lane, 4);
            std::memcpy(&actual, y.written.data() + lane, 4);
            if (expected == actual) continue;
            if ((expected & 0x7fffffffu) <= 0x7f800000u || (actual & 0x7fffffffu) <= 0x7f800000u)
                throw std::runtime_error("Different non-NaN normalization results");
            if (!compiler_payloads++)
                std::fprintf(stderr, "TU1.5 %x XBE payload=%08x compiler=%08x\n", x.instruction, expected, actual);
        }
    }
}

void setup(Case &c, std::mt19937 &rng, Word owner, Word n) {
    random_abi(rng, c, stack + (n & 15));
    c.full_observation = true;
    c.abi.x87_depth %= 5;
    c.policy = n;
    auto &gp = c.abi.gp;
    auto &m = c.memory;
    m.put(stack - 0x1000, 0);
    for (Word i = 0; i < 16; i += 4) m.put(gp[4] + i, rng());
    const auto lane = [&]() -> Word {
        constexpr Word special[]{0u, 1u, 0x80000000u, 0x7f800000u, 0xff800000u, 0x7f802468u, 0xffc13579u};
        if (n % 7 == 2) return special[rng() % 7];
        if (n % 5 == 3) return rng();
        return u(float(int(rng() % 31) - 15) / 7.f);
    };
    for (const auto bank : {origin, output, vector, motion, motion + 0x40})
        for (Word i = 0; i < 16; i += 4) m.put(bank + i, lane());
    if (owner == 0x1d92c0) {
        gp[1] = n % 12;
        gp[2] = vector;
        gp[6] = origin;
        m.put(origin + 0x70, bodies);
        m.put(bodies + gp[1] * 96 + 0x40, entry);
        m.put(entry + 0x40, n % 2 ? (rng() | 1) : 0, 1);
        m.put(entry + 0x3c, motion);
        m.put(0x474d04, motion);
    } else if (owner == 0x2e5760) {
        gp[1] = origin;
        m.put(gp[4] + 4, n % 2 ? origin : output);
        m.put(0x46a0e8, 0);
        for (Word i = 0; i < 16; i += 4) m.put(0x461960 + i, 0x80000000u);
        if (n % 17) c.reciprocal_sqrt = [n](Word input) {
            log_call(input);
            if (n % 13 == 2) throw std::runtime_error("Interrupted estimate");
            if (n % 3 == 0) return input ^ 0x7ace3579u;
            return u(_mm_cvtss_f32(_mm_rsqrt_ss(_mm_set_ss(f(input)))));
        };
    } else {
        gp[1] = origin;
        m.put(origin + 0x30, bodies);
        m.put(bodies, entry);
        m.put(entry + 0x20, rng());
    }
}

unsigned exercise(Word count, Totals &totals) {
    std::mt19937 rng(0x1d92c0);
    std::set<Word> visited, committed;
    for (const auto &pair : updates) for (Word n = 0; n < count; ++n) {
        Case c;
        setup(c, rng, pair.entry, n);
        if (pair.entry == 0x2e5760) check_product(c);
        const auto native = [&](WorldState &s) { pair.replacement(s); return true; };
        const auto check = [&] {
            if (!compare(n, c, native, pair.original, totals, false, {}, true)) {
                std::fprintf(stderr, "body update %x case %u at %x store %x\n",
                             pair.entry, n, c.reject_instruction, c.reject_after_store_pc);
                throw std::runtime_error("Native body update differs");
            }
        };
        check();
        if (n < 256) {
            auto memory = c.memory.clone();
            const auto result = execute(memory, c, false, native, pair.original);
            for (auto pc : result.instructions) if (visited.insert(pc).second) {
                c.reject_instruction = pc;
                check();
                c.reject_instruction = 0;
            }
            for (const auto &event : result.stores) if (committed.insert(event.instruction).second) {
                c.reject_after_store_pc = event.instruction;
                check();
                c.reject_after_store_pc = 0;
                c.memory.denied_write = event.address;
                check();
                c.memory.denied_write.reset();
            }
        }
        c.full_observation = false;
        if (n % 5 == 1) c.activate_trace_at_store = pair.entry == 0x1d92c0 ? 0x1d92c3 :
            pair.entry == 0x2e5760 ? 0x2e578e : 0x2e5f09;
        check();
        if (n % 13 == 8) {
            c.memory.drop(pair.entry == 0x2e5760 ? 0x46a0e8 : entry);
            check();
        }
    }
    return visited.size();
}
} // namespace

int main(int argc, char **argv) {
    if (argc != 2) return 1;
    Totals totals;
    const auto sites = exercise(std::stoul(argv[1]), totals);
    std::printf("{\"compared\":%llu,\"sites\":%u,\"faults\":%llu,\"stores\":%llu,\"children\":%llu,"
                "\"compiler_nan_lane_differences\":%u}\n",
                (unsigned long long)totals.compared, sites, (unsigned long long)totals.faults,
                (unsigned long long)totals.stores, (unsigned long long)totals.children, compiler_payloads);
}
