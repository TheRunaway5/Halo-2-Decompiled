#include "native_tu15_frame_misc_harness.hpp"
#include "gameplay/units/native_tu15_move_services.hpp"
#include <tuple>

using namespace frame_misc_harness;
namespace {
using Word = std::uint32_t;
constexpr Word stack = 0x21000c00, object_table = 0x11010000, objects = 0x11020000;
constexpr Word datum = 0x11030000, tags = 0x11040000, definition = 0x11050000;
constexpr Word components = 0x11060000, rows = 0x11070000, component = rows + 5 * 0xa0;
constexpr Word contacts = 0x11080000, time_globals = 0x11090000, impact = 0x110a0000;
constexpr Word point = 0x110b0000, ground = 0x110c0000, marker = 0x110d0000, none = 0xffffffff;
constexpr Word handle = 0x89010005, peer = 0x89100006;

// The dispatched integrator sees the entire caller ABI and the argument
// packet at each real CALL boundary. Its writes also let tests enable an
// instruction trace inside any one of the seven children.
void dispatch(WorldState &s, Word target, Word site, bool tail) {
    if (tail) throw std::logic_error("Unexpected movement tail");
    const auto k = policy % 16;
    const Word args = target == 0xd8bb0 || target == 0x1d80e0 ? 4 :
                      target == 0xd8c20 ? 8 : target == 0xda0d0 ? 24 : 0;
    auto entry = mix(entry_hash(s, target), site);
    for (Word offset = 0; offset <= args; offset += 4) entry = mix(entry, r(s.memory, s.gp[4] + offset));
    log_call(entry);
    w(s.memory, s.observe, site + 0x10000000, marker, 4, site);
    if (k == 15 && target == 0xd8c20) throw std::runtime_error("Interrupted movement child");
    switch (target) {
    case 0x1e2eb0:
        s.gp[0] = k == 4 ? 0x12345600 : 0x12345601;
        break;
    case 0xd8bb0:
        w(s.memory, s.observe, target, s.gp[2] + 4, 4, 0x80);
        if (k == 5) s.xmm[1] = _mm_set_ss(-1.f);
        if (k == 6) s.xmm[1] = _mm_set_ss(12.f);
        if (k == 10) w(s.memory, s.observe, target, definition + 0x84, 4, 0x40400000);
        if (k == 13) s.xmm[1] = _mm_set_ss(f(0x7fc12345));
        break;
    case 0xd8c20: s.gp[7] ^= 0x12340000; break;
    case 0xda0d0: s.gp[0] = 7; break;
    case 0x1d80a0: s.gp[0] = k == 7 ? 0 : 1; break;
    case 0x1d80e0: s.gp[0] = 0xbad50000; break;
    default: throw std::logic_error("Unknown movement dispatch");
    }
    s.gp[1] = s.flags.plus(s.gp[1], target, 4);
    s.pop();
    s.gp[4] += args;
}

#include "move_services.inc"

Case fixture(Word pc, unsigned n, std::mt19937 &rng, std::mt19937_64 &random_fp) {
    Case c;
    random_abi(rng, c, stack);
    auto &m = c.memory;
    const auto k = n % 16;
    c.policy = n;
    c.abi.gp[0] = handle;
    m.put(stack, rng());
    m.put(0x51df54, time_globals);
    m.put(time_globals + 2, 30, 2);
    m.put(time_globals + 8, 100);
    m.put(0x4ecbd0, object_table);
    m.put(object_table + 0x44, objects);
    m.put(objects + 5 * 12 + 8, datum);
    m.put(0x52be5c, components);
    m.put(components + 0x44, rows);
    for (Word i = 0; i < 12; i += 4) m.put(point + i, rng());
    if (pc == 0x1ce4d0) {
        const Word now = n < 8 ? 100 : k == 8 ? 0x80000000 : k == 9 ? 0x80000002 : rng();
        m.put(time_globals + 8, now);
        m.put(0x48b86c, k == 0 ? none : k == 1 ? now + 1 : k < 10 ? now - (k - 2) : rng());
    } else if (pc == 0x1fa0b0) {
        c.abi.gp[1] = k == 2 ? ground + 0x60 : k == 3 ? ground + 0x65 : point;
        c.abi.gp[2] = k == 0 || k == 4 ? none : k == 7 ? 0x20000001 : 1;
        c.abi.gp[6] = ground;
        m.put(0x55d728, rng(), 2);
        m.put(component + 0x88, contacts);
        m.put(contacts + 72 + 18, rng(), 2);
        for (Word i = 0; i < 20; i += 4) m.put(ground + 0x60 + i, rng());
    } else if (pc == 0xe7e30) {
        c.abi.gp[0] = n % 2 ? 0x88050105 : handle;
        m.put(objects + 0x105 * 12 + 8, datum);
        m.put(datum + 0x3e8, k == 0 ? none : peer);
        m.put(datum + 0x3e4, k == 1 ? peer : handle);
        m.put(datum + 0xc0, (rng() & 0xff00) | (k < 2 ? 0 : k), 2);
    } else {
        m.put(stack + 4, k == 14 ? stack - 0x58 : point);
        m.put(stack + 8, k % 2 || k == 1 ? 0 : 0x40800000);
        m.put(stack + 12, k % 2);
        m.put(stack + 16, peer);
        m.put(datum, 0x81230009);
        m.put(datum + 0xb4, k == 0 ? none : handle);
        m.put(0x4f0414, tags);
        m.put(tags + 9 * 16 + 8, definition);
        m.put(component + 8, handle);
        m.put(component + 16, k == 1 ? 10 : 99);
        m.put(0x4ecc1c, impact);
        m.put(impact + 0xbc, impact + 0x100);
        m.put(impact + 0x104, rng());
        m.put(marker, rng());
        m.put(0x46a120, 0x3f800000);
        m.put(0x46a238, 0x3e800000);
        m.put(0x46a180, 0x3c000000);
        m.put(definition + 0x80, k == 2 ? 0x40800000 : 0x3f800000);
        m.put(definition + 0x84, k == 3 ? 0x3f800000 : 0x40800000);
        m.put(definition + 0x88, 0x3f800000);
        m.put(definition + 0x8c, 0x41000000);
        c.abi.xmm[0][0] = k % 2 ? 0x40400000 : 0x40000000;
        c.abi.xmm[1][0] = k % 2 ? 0x40000000 : 0x40400000;
        if (n >= 32) {
            if (n % 5 == 0) c.abi.xmm[1][0] = special_float(random_fp);
            if (n % 7 == 0) c.abi.xmm[0][0] = special_float(random_fp);
            if (n % 11 == 0) m.put(definition + 0x88, special_float(random_fp));
            if (n % 13 == 0) m.put(definition + 0x8c, special_float(random_fp));
            if (n % 17 == 0) m.put(0x46a238, special_float(random_fp));
            if (n % 19 == 0) m.put(time_globals + 2, rng(), 2);
            if (n % 23 == 0) c.abi.x87_depth = 8;
        }
    }
    if (n >= 32 && n % 31 == 0) m.drop(objects);
    if (n >= 32 && n % 37 == 0) m.drop(time_globals);
    if (n >= 32 && n % 41 == 0) m.drop(stack);
    if (n >= 32 && n % 43 == 0) m.drop(components);
    if (n >= 32 && n % 47 == 0) m.drop(definition);
    return c;
}

struct Bank : Memory {
    bool direct;
    mutable unsigned views{};
    mutable std::vector<std::tuple<bool, Word, std::size_t>> events;
    std::size_t reject{};
    Bank(const Case &c, bool ordinary, unsigned stop) : Memory(c.memory.clone()), direct(ordinary), reject(stop) {}
    void read(Word address, std::span<std::byte> out) const override {
        events.emplace_back(false, address, out.size());
        if (events.size() == reject) throw std::runtime_error("Read interrupted");
        Memory::read(address, out);
    }
    void write(Word address, std::span<const std::byte> data) override {
        events.emplace_back(true, address, data.size());
        if (events.size() == reject) throw std::runtime_error("Write interrupted");
        Memory::write(address, data);
    }
    std::optional<std::span<const std::byte>> try_read_view(Word address, std::size_t size) const noexcept override {
        if (!direct || size > 4096 - (address & 4095u)) return {};
        const auto p = pages.find(address >> 12);
        if (p == pages.end()) return {};
        ++views;
        return std::span(*p->second).subspan(address & 4095, size);
    }
};

Totals totals;
unsigned interruptions{}, views{}, resumed{};
void check(Word pc, void (*original)(WorldState &), bool (*native)(WorldState &), unsigned cases, bool reference) {
    std::mt19937 rng(pc);
    std::mt19937_64 random_fp(pc);
    auto compare_case = [&](const Case &c, bool ordinary, unsigned stop = 0) {
        Bank a(c, false, stop), b(c, ordinary, stop);
        const auto expected = execute(a, c, false, native, original);
        const auto actual = execute(b, c, true, native, original);
        if (reference) {
            if (actual.admitted || !b.events.empty() || !actual.fault.empty())
                throw std::runtime_error("Reference switch did not refuse");
            ++totals.refused;
            return 0u;
        }
        if ((!actual.admitted && actual.fault.empty()) || expected.fault != actual.fault ||
            expected.calls != actual.calls || expected.stores != actual.stores ||
            expected.mxcsr != actual.mxcsr || !same_abi(expected.abi, actual.abi) ||
            expected.instructions != actual.instructions || !a.same(b) || (!ordinary && a.events != b.events) ||
            (!census_mode && expected.cursor != actual.cursor) || (stop && expected.fault.empty())) {
            std::fprintf(stderr, "%x n=%u direct=%u stop=%u fault '%s'/'%s' pc=%x/%x events=%zu/%zu "
                         "stores=%zu/%zu calls=%zu/%zu flags=%x/%x MXCSR=%x/%x x87=%x/%x\n",
                         pc, c.policy, ordinary, stop, actual.fault.c_str(), expected.fault.c_str(),
                         actual.cursor, expected.cursor, b.events.size(), a.events.size(), actual.stores.size(),
                         expected.stores.size(), actual.calls.size(), expected.calls.size(), actual.abi.eflags,
                         expected.abi.eflags, actual.mxcsr, expected.mxcsr, actual.abi.x87_status, expected.abi.x87_status);
            for (unsigned i = 0; i < 8; ++i)
                if (actual.abi.gp[i] != expected.abi.gp[i])
                    std::fprintf(stderr, "r%u=%x/%x\n", i, actual.abi.gp[i], expected.abi.gp[i]);
            std::exit(1);
        }
        ++totals.compared;
        totals.children += actual.calls.size();
        totals.stores += actual.stores.size();
        totals.faults += !actual.fault.empty();
        interruptions += stop != 0;
        views += b.views;
        resumed += !actual.instructions.empty();
        return unsigned(a.events.size());
    };
    for (unsigned n = 0; n < cases; ++n) {
        auto c = fixture(pc, n, rng, random_fp);
        if (n == 0 && !census_mode) check_refusals(c, native);
        const auto events = compare_case(c, false);
        if (reference) break;
        compare_case(c, true);
        if (n == 0 || n == 1 || n == 8 || n == 9) {
            for (unsigned i = 1; i <= events; ++i) compare_case(c, false, i);
            if (!census_mode && pc == 0x1e2c90 && (n == 8 || n == 9)) {
                for (const auto site : {0x1e2d6eu, 0x1e2da8u, 0x1e2e41u, 0x1e2e55u, 0x1e2e79u, 0x1e2e80u, 0x1e2e8au}) {
                    if ((n == 8) == (site == 0x1e2e41)) continue;
                    c.activate_trace_at_store = site + 0x10000000;
                    compare_case(c, true);
                }
            }
        }
    }
}
} // namespace

int main(int argc, char **argv) {
    if (argc != 3) return 2;
    const auto cases = unsigned(std::stoul(argv[1]));
    const std::string mode = argv[2];
    const bool reference = mode == "reference";
    if (reference) setenv("HALO2_REFERENCE_MOVE_SERVICES", "1", 1);
    set_mode(mode, "HALO2_VERIFY_MOVE_SERVICES");
    check(0x1ce4d0, original_1ce4d0, candidate_1ce4d0, cases, reference);
    check(0x1fa0b0, original_1fa0b0, candidate_1fa0b0, cases, reference);
    check(0xe7e30, original_e7e30, candidate_e7e30, cases, reference);
    check(0x1e2c90, original_1e2c90, candidate_1e2c90, cases, reference);
    if (!reference && (interruptions < 200 || !views || (!census_mode && resumed != 7))) return 1;
    std::printf("{\"compared\":%llu,\"stores\":%llu,\"faults\":%llu,\"children\":%llu,"
                "\"refusals\":%llu,\"borrowed\":%u,\"interrupted\":%u,\"resumed\":%u}\n",
                (unsigned long long)totals.compared, (unsigned long long)totals.stores,
                (unsigned long long)totals.faults, (unsigned long long)totals.children,
                (unsigned long long)totals.refused, views, interruptions, resumed);
}
