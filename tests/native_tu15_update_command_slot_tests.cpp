#include "native_tu15_update_service_harness.hpp"
#include "physics/runtime/native_tu15_update_command_slot.hpp"

using namespace update_service_harness;
namespace {
void action_child(WorldState &s, Word target) {
    const Word bytes = target == 0xe9e50 ? 16 : target == 0x171440 || target == 0x1e3150 ? 4 : 0;
    Child child(s, target, bytes);
    if (target == 0x1e3150) s.gp[0] = output;
    if (target == 0xd23b0) child.put(s.gp[1], 0x7fc01122);
    if (target == 0xe9e50 && child.k == 7) s.gp[6] = other;
    child.finish();
}

#include "command_slot.inc"

Word trace_target(Word pc, Word n) {
    constexpr Word sites_e9910[]{0xe9988};
    if (pc == 0xe9910 && n < std::size(sites_e9910)) return sites_e9910[n];
    constexpr Word sites_ea970[]{0xea9a1};
    if (pc == 0xea970 && n < std::size(sites_ea970)) return sites_ea970[n];
    constexpr Word sites_bdec0[]{0xbdeeb};
    if (pc == 0xbdec0 && n < std::size(sites_bdec0)) return sites_bdec0[n];
    constexpr Word sites_f0550[]{0xf05e6};
    if (pc == 0xf0550 && n < std::size(sites_f0550)) return sites_f0550[n];
    constexpr Word sites_1cf190[]{0x1cf1c3};
    if (pc == 0x1cf190 && n < std::size(sites_1cf190)) return sites_1cf190[n];
    return 0;
}

Case fixture(Word pc, unsigned n, std::mt19937 &rng, std::mt19937_64 &fp_rng) {
    auto c = initial(n, rng);
    auto &g = c.abi.gp;
    auto &m = c.memory;
    const Word sp = g[4], k = n % 32;
    g[0] = g[1] = unit_id;
    if (pc == 0x106510) {
        if (k == 12) g[1] = none;
        m.put(unit + 0x178, k == 13 ? 0x80000000 : k);
        m.put(tag + 0x12c, rng());
    }
    if (pc == 0xf0e00 || pc == 0xe9910) {
        m.put(sp + 8, k % 4);
        if (pc == 0xf0e00) m.put(sp + 4, k & 1);
        m.put(unit + 0x212, k == 5 ? 0xff : 0, 1);
        m.put(unit + 0x213, k == 6 ? 0x80 : 1, 1);
        m.put(unit + 0x218, (k == 13) ? none : other_id);
        m.put(unit + 0x21c, (k == 9) ? none : other_id);
        m.put(other + 0x16c, k, 2);
    }
    if (pc == 0xea970) m.put(unit + 0x346, k % 2 ? 0x400 : 0xff80, 2);
    if (pc == 0xbdec0 && k == 4) g[1] = none;
    if (pc == 0xd23b0) {
        g[1] = k == 2 ? unit + 0x70 : input;
        m.put(unit + 0x14, k % 4 ? none : other_id);
        m.put(g[1], rng());
        m.put(g[1] + 4, rng());
        const auto up = k == 4 ? unit + 0x78 : output;
        m.put(0x474d10, up);
        for (Word i = 0; i < 3; ++i) m.put(up + 4*i, rng());
    }
    if (pc == 0xf0550) {
        m.put(unit + 0x168, k == 0 ? u(3.f) : special_float(fp_rng));
        m.put(unit + 0x16c, k == 0 ? u(4.f) : special_float(fp_rng));
        m.put(0x46a0ec, u(0.00001f)); m.put(0x46a0e8, u(0.01f)); m.put(0x46a0d0, u(1.f));
    }
    if (pc == 0x1cf190) {
        g[0] = input;
        m.put(input, unit_id); m.put(input + 4, k == 2 ? none : rng() & 0x7fffffff);
        m.put(0x46a0dc, special_float(fp_rng)); m.put(0x46a17c, special_float(fp_rng));
        m.put(output + 0x4c, k == 4 ? none : k == 6 ? 0 : 5);
        m.put(output + 0x50, row);
        for (Word i = 0; i < 5; ++i) {
            m.put(row + 4*i, i == k % 7 ? 0 : 1, 2);
            m.put(row + 4*i + 2, k == 3 ? none : rng(), 2);
        }
    }
    if (k == 29) m.drop(tag_table);
    if (k == 30) m.drop(rows);
    if (n >= 32 && n % 47 == 0) m.drop(sp);
    return c;
}

// Resolving the tag table can rebind the page behind the selected unit.
struct RebindingBank : Bank {
    mutable std::shared_ptr<std::array<std::byte, 4096>> detached;
    RebindingBank(const Case &c, bool direct) : Bank(c, direct, 0) {}
    void read(Word at, std::span<std::byte> out) const override {
        Bank::read(at, out);
        if (at == 0x4f0414 && !detached) {
            auto &bank = *const_cast<RebindingBank *>(this);
            auto &page = bank.pages.at(unit >> 12);
            detached = page;
            page = std::make_shared<std::array<std::byte, 4096>>(*detached);
            bank.put(unit + 0x178, 7);
        }
    }
};

template<class Original, class Native>
void check_rebind(Original original, Native native) {
    constexpr Word pc = 0x106510;
    std::mt19937 rng(pc);
    std::mt19937_64 fp_rng(pc);
    auto c = fixture(pc, 1, rng, fp_rng);
    c.memory.put(tag + 0x12c, 0);
    RebindingBank a(c, false), b(c, true);
    const auto expected = execute(a, c, false, native, original);
    const auto actual = execute(b, c, true, native, original);
    if (!a.detached || !b.detached || !actual.admitted || !actual.fault.empty() ||
        !expected.fault.empty() || expected.calls != actual.calls || expected.stores != actual.stores ||
        !same_abi(expected.abi, actual.abi) || expected.mxcsr != actual.mxcsr || !a.same(b) ||
        (!census_mode && expected.cursor != actual.cursor))
        throw std::runtime_error("Active mode read from an expired unit view");
    ++totals.compared;
    totals.children += actual.calls.size();
    totals.stores += actual.stores.size();
    views += b.views;
}
} // namespace

int main(int argc, char **argv) {
    if (argc != 3) return 2;
    const Run run(argv);
    if (!run.reference) check_rebind(owner_106510::original::run_106510, owner_106510::candidate::run_106510);
    run.compare(0x106510, owner_106510::original::run_106510, owner_106510::candidate::run_106510, fixture, trace_target);
    run.compare(0xf0e00, owner_f0e00::original::run_f0e00, owner_f0e00::candidate::run_f0e00, fixture, trace_target);
    run.compare(0xe9910, owner_e9910::original::run_e9910, owner_e9910::candidate::run_e9910, fixture, trace_target);
    run.compare(0xea970, owner_ea970::original::run_ea970, owner_ea970::candidate::run_ea970, fixture, trace_target);
    run.compare(0xbdec0, owner_bdec0::original::run_bdec0, owner_bdec0::candidate::run_bdec0, fixture, trace_target);
    run.compare(0xd23b0, owner_d23b0::original::run_d23b0, owner_d23b0::candidate::run_d23b0, fixture, trace_target);
    run.compare(0xf0550, owner_f0550::original::run_f0550, owner_f0550::candidate::run_f0550, fixture, trace_target);
    run.compare(0x1cf190, owner_1cf190::original::run_1cf190, owner_1cf190::candidate::run_1cf190, fixture, trace_target);
    return report(5, run.reference) ? 0 : 1;
}
