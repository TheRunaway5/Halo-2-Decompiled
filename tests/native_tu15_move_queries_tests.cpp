#include "native_tu15_frame_misc_harness.hpp"
#include "physics/runtime/native_tu15_move_queries.hpp"
#include <tuple>

using namespace frame_misc_harness;
namespace {
using Word = std::uint32_t;
constexpr Word stack = 0x2000ac00, handle = 0x81060005, parent = 0x83070006, other = 0x84080007;
constexpr Word table = 0x11010000, rows = 0x11020000, datum = 0x11030511, players = 0x11040000;
constexpr Word tags = 0x11050000, definition = 0x11060000, output = 0x11070000, none = 0xffffffff;

// The dispatch boundary receives the real stack and arithmetic state. The
// first channel and surface callbacks also produce values the caller reads.
void child(WorldState &s, Word target) {
    const auto sp = s.gp[4], k = policy % 16;
    auto hash = entry_hash(s, target);
    for (unsigned i = 0; i < (target == 0x116060 ? 9u : 1u); ++i)
        hash = mix(hash, r(s.memory, sp + i * 4));
    log_call(hash);
    s.gp[2] = target ^ policy;
    s.flags.logic(target, 4);
    if (policy % 53 == 15) throw std::runtime_error("Interrupted callback");
    const auto write = [&](Word address, Word value) { w(s.memory, s.observe, target, address, 4, value); };
    if (target == 0x1e1620) {
        s.xmm[0] = _mm_set_ss(f(k == 5 ? 0 : k == 6 ? 0x7fc01234 : k == 7 ? 0xbf800000 : 0x3f800000));
        write(stack + 12, policy ^ 0x211de9);
    } else if (target == 0xbbe00) {
        write(s.gp[6], 0x3fc00000);
        write(s.gp[6] + 4, 0xbf000000);
        write(s.gp[6] + 8, k == 12 ? 0x7fc01234 : 0x40000000);
        if (k == 11) write(players + 0x1d80, 1);
    } else if (target == 0x116060) {
        write(output, r(s.memory, sp + 16));
    } else throw std::logic_error("Unbound movement child");
    s.gp[0] = policy + target;
    s.gp[1] = ~s.gp[0];
    s.pop();
    if (target == 0x116060) s.gp[4] += 32;
}

#include "move_queries.inc"

Case fixture(std::mt19937 &rng, Word entry, unsigned n) {
    Case c;
    random_abi(rng, c, stack);
    c.policy = n;
    auto &m = c.memory;
    const auto k = n % 16;
    const auto object = n % 3 ? datum : datum + 0x78c;
    const auto channels = n % 2 ? object - 0x240 : object + 0x280;
    const auto state = object - 0x130;
    const auto value = [&](Word ordinary) -> Word {
        if (n < 32 || rng() % 4) return ordinary;
        constexpr Word edge[]{0, 0x80000000, 1, 0x807fffff, 0x7f800000, 0xff800000, 0xff800032, 0x7fc07896};
        return rng() & 1 ? Word(rng()) : edge[rng() % 8];
    };
    for (unsigned i = 0; i < 4; ++i) m.put(stack + i * 4, rng());
    c.abi.gp[0] = c.abi.gp[3] = handle;
    m.put(output, rng());
    m.put(0x4ecbd0, table);
    m.put(table + 0x44, rows);
    m.put(rows + 5 * 12 + 8, object);
    m.put(object + 0x33e, channels - object, 2);
    m.put(0x46a0ec, value(0x3c000000));
    if (entry == 0x116340) {
        m.put(stack + 4, k == 3 ? none : other);
        m.put(object + 0x12a, state - object, 2);
        m.put(state + 0x68, k == 0 ? none : handle);
        m.put(state, k == 1 ? none : 42);
        m.put(state + 6, k == 2 ? 0xffff : 3, 2);
        m.put(channels + 0x85, k == 4 ? 0 : 9, 1);
        if (k == 13) m.write_clear_dword_addr = stack + 4;
    } else if (entry == 0x1111d0) {
        m.put(channels + 0x60, value(k == 0 ? 0 : k == 1 ? 0xbf800000 : 0x3e800000));
        m.put(channels + 0x64, value(k == 2 ? 0xc0000000 : k == 3 ? 0x41400000 : 0x3f800000));
        m.put(channels + 0x68, value(0x3f000000));
        m.put(channels + 0x6c, k == 7 ? 0xffff : k, 2);
        for (unsigned i = 0; i < 13; ++i) m.put(channels + 0x6e + i, rng(), 1);
        m.put(0x46a0d0, value(0x3f800000));
        m.put(0x46a270, value(0x437f0000));
        m.put(0x5564dc, value(0x3b808081));
        if (k == 14) m.write_clear_dword_addr = stack - 4;
    } else {
        m.put(stack + 4, k == 1 ? none : handle);
        m.put(stack + 8, k == 13 ? players + 0x24 : output);
        m.put(stack + 12, k == 2 || k == 3 ? 1 : 0);
        m.put(rows + 6 * 12 + 8, datum + 0x1500);
        m.put(rows + 7 * 12 + 8, datum + 0x2000);
        const auto root = k % 2 ? object : datum + 0x1500;
        m.put(object + 0x14, k % 2 ? none : parent);
        m.put(root + 0x14, none);
        m.put(root + 0xc0, k == 0 ? 0x1200 : k & 1 ? 2 : 4, 2);
        m.put(root + 0xb8, other);
        m.put(0x51daf0, players);
        m.put(players + 0x1d80, k == 4 ? none : k == 5 ? 0 : 3);
        m.put(datum + 0x2000, 0xabcdef05);
        m.put(0x4f0414, tags);
        m.put(tags + 0xef05 * 16 + 8, definition);
        m.put(definition + 2, k == 2 ? 0 : 0x80, 1);
        for (Word i = 0; i < 3; ++i) {
            m.put(players + 0x1d00 + i * 4, i == 1 || k == 6 ? none : other);
            const auto base = players + i * 0xe8;
            for (const Word offset : {12, 16, 20, 36, 40, 44, 60, 64, 68})
                m.put(base + offset, value(0x3f800000 + i * 9283 + offset));
            m.put(base + 0xe5, k == 7 ? 0 : 1, 1);
        }
    }
    if (n >= 32 && n % 31 == 0) m.drop(rows);
    if (n >= 32 && n % 37 == 0) m.drop(object);
    if (n >= 32 && n % 43 == 0) m.drop(0x46a0ec);
    if (n >= 32 && n % 47 == 0) c.abi.x87_depth = 7;
    return c;
}

struct Bank : Memory {
    bool direct;
    mutable std::vector<std::tuple<bool, Word, std::size_t>> accesses;
    mutable unsigned views{};
    std::size_t reject{};
    Bank(const Case &c, bool views, std::size_t at) : Memory(c.memory.clone()), direct(views), reject(at) {}
    void read(Word at, std::span<std::byte> out) const override {
        accesses.emplace_back(false, at, out.size());
        if (accesses.size() == reject) throw std::runtime_error("Interrupted read");
        Memory::read(at, out);
    }
    void write(Word at, std::span<const std::byte> data) override {
        accesses.emplace_back(true, at, data.size());
        if (accesses.size() == reject) throw std::runtime_error("Interrupted write");
        Memory::write(at, data);
    }
    std::optional<std::span<const std::byte>> try_read_view(Word at, std::size_t n) const noexcept override {
        if (!direct || n > 4096 - (at & 4095u)) return {};
        const auto it = pages.find(at >> 12);
        if (it == pages.end()) return {};
        ++views;
        return std::span<const std::byte>(it->second->data() + (at & 4095u), n);
    }
};

Totals totals;
unsigned borrowed{}, resumed{}, interrupted{};
template<class Original, class Native>
void check(Word entry, Original original, Native native, unsigned cases, bool reference) {
    std::mt19937 rng(entry);
    const auto trial = [&](const Case &c, bool direct, unsigned reject) {
        Bank a(c, false, reject), b(c, direct, reject);
        const auto expected = execute(a, c, false, native, original);
        const auto actual = execute(b, c, true, native, original);
        if (reference) {
            if (actual.admitted || !b.accesses.empty() || !actual.fault.empty())
                throw std::runtime_error("Reference switch ran native code");
            ++totals.refused;
            return 0u;
        }
        if ((!actual.admitted && actual.fault.empty()) || expected.fault != actual.fault ||
            expected.calls != actual.calls || expected.stores != actual.stores || expected.mxcsr != actual.mxcsr ||
            !same_abi(expected.abi, actual.abi) || !a.same(b) || expected.instructions != actual.instructions ||
            (!census_mode && expected.cursor != actual.cursor) || (!direct && a.accesses != b.accesses)) {
            std::fprintf(stderr, "%x case %u direct %u interruption %u, PC %x/%x, flags %x/%x, MXCSR %x/%x, "
                         "x87 %x/%x, stores %zu/%zu, faults '%s'/'%s'\n", entry, c.policy, direct, reject,
                         expected.cursor, actual.cursor, expected.abi.eflags, actual.abi.eflags, expected.mxcsr, actual.mxcsr,
                         expected.abi.x87_status, actual.abi.x87_status, expected.stores.size(), actual.stores.size(),
                         expected.fault.c_str(), actual.fault.c_str());
            throw std::runtime_error("Movement query mismatch");
        }
        ++totals.compared;
        totals.stores += expected.stores.size();
        totals.children += expected.calls.size();
        totals.faults += !expected.fault.empty();
        borrowed += b.views;
        interrupted += reject != 0;
        resumed += !expected.instructions.empty();
        return unsigned(a.accesses.size());
    };
    for (unsigned i = 0; i < cases; ++i) {
        auto c = fixture(rng, entry, i);
        if (!i && !census_mode) check_refusals(c, native);
        const auto count = trial(c, false, 0);
        if (reference) break;
        trial(c, true, 0);
        if (i == 8) {
            for (unsigned fail = 1; fail <= count; ++fail) trial(c, false, fail);
            if (!census_mode && entry != 0x1111d0) {
                for (const auto target : {0x116060u, 0x1e1620u, 0xbbe00u}) {
                    if ((target == 0xbbe00) != (entry == 0x10eeb0)) continue;
                    c.activate_trace_at_store = target;
                    trial(c, true, 0);
                }
            }
        }
    }
}
}
int main(int argc, char **argv) {
    if (argc != 3) return 2;
    const auto cases = unsigned(std::atoi(argv[1]));
    const std::string mode = argv[2];
    const bool reference = mode == "reference";
    if (reference) setenv("HALO2_REFERENCE_MOVE_QUERIES", "1", 1);
    set_mode(mode, "HALO2_VERIFY_MOVE_QUERIES");
    check(0x116340, original_116340, candidate_116340, cases, reference);
    check(0x1111d0, original_1111d0, candidate_1111d0, cases, reference);
    check(0x10eeb0, original_10eeb0, candidate_10eeb0, cases, reference);
    if (!reference && (!borrowed || interrupted < 100 || (!census_mode && resumed != 3))) return 1;
    std::printf("{\"compared\":%llu,\"stores\":%llu,\"faults\":%llu,\"children\":%llu,"
                "\"refusals\":%llu,\"borrowed\":%u,\"interrupted\":%u,\"resumed\":%u}\n",
                (unsigned long long)totals.compared, (unsigned long long)totals.stores,
                (unsigned long long)totals.faults, (unsigned long long)totals.children,
                (unsigned long long)totals.refused, borrowed, interrupted, resumed);
}
