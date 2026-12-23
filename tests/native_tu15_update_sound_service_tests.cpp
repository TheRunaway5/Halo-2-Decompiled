#include "native_tu15_update_service_harness.hpp"
#include "physics/runtime/native_tu15_update_sound_service.hpp"

using namespace update_service_harness;
namespace {
void action_child(WorldState &s, Word target) {
    auto &g = s.gp;
    const Word bytes = target == 0x191350 || target == 0x17b1f0 ? 16 :
        target == 0x191480 || target == 0x1913f0 ? 12 : target == 0x178e30 ? 4 : 0;
    Child child(s, target, bytes);
    switch (target) {
    case 0x191480: g[0] = child.k % 4 == 0 ? row : 0; break;
    case 0x1913f0: g[0] = child.k % 4 == 1 ? row : 0; break;
    case 0x191350: g[0] = child.k % 4 == 3 ? 0 : row; break;
    case 0x33b590: g[0] = 0x1e02; break;
    case 0x1791c0: child.put(g[0], g[1]); g[0] = owner_id; break;
    case 0x16e6a0: g[0] = child.k == 4 ? none : other_id; break;
    }
    child.finish();
    if (target == 0x16e6a0) g[2] = child.k == 7 ? input : globals;
}
void dispatch(WorldState &s, Word target, Word site, bool tail) {
    log_call(mix(site, target | Word(tail) << 31));
    action_child(s, target);
}

#include "sound_service.inc"

Word trace_target(Word pc, Word n) {
    constexpr Word sites_1910a0[]{0x1910de, 0x1910ea, 0x1910f7};
    if (pc == 0x1910a0 && n < std::size(sites_1910a0)) return sites_1910a0[n];
    constexpr Word sites_191350[]{0x1913b6};
    if (pc == 0x191350 && n < std::size(sites_191350)) return sites_191350[n];
    constexpr Word sites_179540[]{0x1795dd, 0x1795e8, 0x179600};
    if (pc == 0x179540 && n < std::size(sites_179540)) return sites_179540[n];
    constexpr Word sites_17e060[]{0x17e0f0};
    if (pc == 0x17e060 && n < std::size(sites_17e060)) return sites_17e060[n];
    constexpr Word sites_18bd80[]{0x18bd93};
    if (pc == 0x18bd80 && n < std::size(sites_18bd80)) return sites_18bd80[n];
    return 0;
}

Case fixture(Word pc, unsigned n, std::mt19937 &rng, std::mt19937_64 &fp_rng) {
    auto c = initial(n, rng);
    auto &g = c.abi.gp;
    auto &m = c.memory;
    const Word sp = g[4], k = n % 32;
    m.put(0x46a0d0, u(1.f));
    m.put(0x4f720c, globals);
    m.put(0x4f9b5c, globals);
    m.put(globals + 0x44, pool);
    m.put(input + 0x44, owner);
    m.put(row, rng());
    m.put(output, 0);
    m.put(pool, rng());
    if (pc == 0x1910a0 || pc == 0x191350) {
        g[1] = globals;
        m.put(sp + 4, pc == 0x191350 ? globals : k == 14 ? row : output);
        m.put(sp + 8, k == 5 ? 0xfffffff5 : k == 6 ? 0x500 : 16 * (rng() % 6 + 1) + k % 4);
        m.put(globals + 0x28, pool);
        m.put(globals + 0x2c, k == 7 ? 0 : 0x400);
        m.put(globals + 0x30, rng());
        m.put(globals + 0x38, k % 2 ? pool + 0x100 : 0);
        m.put(pool + 0x100, 0x40);
        m.put(globals + 0x3c, k % 2, 1);
        m.put(globals + 0x3d, k < 4 || k >= 12, 1);
        m.put(globals + 0x3f, k % 3 != 1, 1);
        if (k == 15) m.denied_write = globals + 0x30;
        if (k == 16) m.denied_write = pool + 8;
        if (k == 17) m.denied_write = globals + 0x38;
        if (k == 18) m.drop(output);
    } else if (pc == 0x179540) {
        c.abi.eflags = (c.abi.eflags & ~1024u) | (k % 2) * 1024;
        if (k == 19) m.denied_write = sp - 0xa4;
        if (k == 20) m.drop(0x46a0d0);
    } else if (pc == 0x17e060) {
        g[0] = unit_id;
        m.put(unit + 0x11c, k == 1 ? 0 : k == 2 ? none : 24, 2);
        m.put(unit + 0x11e, 0x400, 2);
        m.put(unit + 0x410, k != 3 ? 2 : 0, 1);
        m.put(unit + 0x414, k == 4 ? none : k == 5 ? 0x81ff0002 : other_id);
        m.put(globals + 0x24, 0x70);
        m.put(globals + 0x38, k == 6 ? 2 : 3);
        m.put(pool + 0xe0, k == 7 ? 0 : k == 8 ? 1 : k == 5 ? 0x81ff : other_id >> 16, 2);
        m.put(pool + 0xe0 + 0x48, rng());
        m.put(pool + 0xe0 + 0x58, rng());
    } else if (pc == 0x18bd80) {
        g[6] = k == 6 ? none : unit_id;
        g[7] = k % 2 ? other_id : none;
        if (k == 9) m.denied_write = pool + 0x30 + 5;
    } else if (pc == 0x16ffe0) {
        g[1] = k == 1 ? none : unit_id;
        g[7] = k % 5;
        m.put(tag + 0x50, k == 2 || k == 5 ? 0 : k == 3 ? none : 3);
        m.put(tag + 0x54, row);
        for (Word i = 0; i < 3; ++i) m.put(row + i * 0x38, i + 1);
    } else if (pc == 0x170b40) {
        g[2] = k == 0 ? 0 : k == 1 ? 1 : k == 2 ? none : k % 11 + 2;
        g[3] = k == 13 ? sp - 32 : k == 18 ? input + 0xcda : input;
        m.put(0x4f3cd8, k == 15 ? g[3] + 24 : globals);
        m.put(globals, rng());
        m.put(0x46a160, u(1.f / 65536.f));
        for (Word i = 0; i < 14; ++i) m.put(g[3] + 24 + i * 28,
            k < 10 ? u(float(1 + rng() % 100)) : k == 14 ? 0x7fc00061u + i : special_float(fp_rng));
        c.abi.x87_depth = k == 11 ? 8 : k % 7;
        if (k == 21) m.drop(0x46a160);
        if (k == 22) m.denied_write = globals;
        if (k == 23) { m.denied_write = sp - 8; m.writes_before_denial = 1; }
    }
    if (k == 24) m.drop(input);
    if (k == 25) m.drop(globals);
    if (k == 26) m.drop(pool);
    if (k == 27) m.drop(unit);
    if (k == 28) m.drop(table);
    if (k == 29) m.drop(rows);
    if (k == 30) m.drop(sp);
    if (n >= 32 && n % 47 == 0) m.drop(sp);
    return c;
}

// The stack and current block can belong to a separate memory adapter.
// A read there can replace the page holding arena metadata.
struct RebindingBank : Bank {
    Word address;
    mutable std::shared_ptr<std::array<std::byte, 4096>> detached;
    RebindingBank(const Case &c, bool direct, Word trigger) : Bank(c, direct, 0), address(trigger) {}
    void read(Word at, std::span<std::byte> out) const override {
        Bank::read(at, out);
        if (at == address && !detached) {
            auto &arena = const_cast<RebindingBank *>(this)->pages.at(globals >> 12);
            detached = arena;
            arena = std::make_shared<std::array<std::byte, 4096>>(*detached);
            (*arena)[(globals + 0x3d) & 4095] ^= std::byte{1};
            (*arena)[(globals + 0x3f) & 4095] ^= std::byte{1};
            if (address == pool + 0x100)
                const_cast<RebindingBank *>(this)->put(globals + 0x2c, 0);
        }
    }
};

template<class Original, class Native>
void check_rebind(Word pc, Word trigger, Original original, Native native) {
    std::mt19937 rng(pc);
    std::mt19937_64 fp_rng(pc);
    auto c = fixture(pc, 1, rng, fp_rng);
    RebindingBank a(c, false, trigger), b(c, true, trigger);
    const auto expected = execute(a, c, false, native, original);
    const auto actual = execute(b, c, true, native, original);
    if (!a.detached || !b.detached || !actual.admitted || !actual.fault.empty() ||
        !expected.fault.empty() || expected.calls != actual.calls || expected.stores != actual.stores ||
        !same_abi(expected.abi, actual.abi) || expected.mxcsr != actual.mxcsr || !a.same(b) ||
        (!census_mode && expected.cursor != actual.cursor))
        throw std::runtime_error("Allocator retained an expired arena view");
    ++totals.compared;
    totals.children += actual.calls.size();
    totals.stores += actual.stores.size();
    views += b.views;
}
} // namespace

int main(int argc, char **argv) {
    if (argc != 3) return 2;
    const Run run(argv);
    if (!run.reference) {
        check_rebind(0x1910a0, top + 9, owner_1910a0::original::run_1910a0, owner_1910a0::candidate::run_1910a0);
        for (const auto trigger : {top + 9, pool + 0x100})
            check_rebind(0x191350, trigger, owner_191350::original::run_191350, owner_191350::candidate::run_191350);
    }
    run.compare(0x1910a0, owner_1910a0::original::run_1910a0, owner_1910a0::candidate::run_1910a0, fixture, trace_target);
    run.compare(0x191350, owner_191350::original::run_191350, owner_191350::candidate::run_191350, fixture, trace_target);
    run.compare(0x179540, owner_179540::original::run_179540, owner_179540::candidate::run_179540, fixture, trace_target);
    run.compare(0x17e060, owner_17e060::original::run_17e060, owner_17e060::candidate::run_17e060, fixture, trace_target);
    run.compare(0x18bd80, owner_18bd80::original::run_18bd80, owner_18bd80::candidate::run_18bd80, fixture, trace_target);
    run.compare(0x16ffe0, owner_16ffe0::original::run_16ffe0, owner_16ffe0::candidate::run_16ffe0, fixture, trace_target);
    run.compare(0x170b40, owner_170b40::original::run_170b40, owner_170b40::candidate::run_170b40, fixture, trace_target);
    return report(9, run.reference) ? 0 : 1;
}
