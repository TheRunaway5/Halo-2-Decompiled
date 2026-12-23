#include "native_tu15_frame_misc_harness.hpp"
#include "physics/runtime/native_tu15_update_axes.hpp"
#include <tuple>

using namespace frame_misc_harness;
namespace {
using Word = std::uint32_t;
constexpr Word stack = 0x23000b80, target_axis = 0x20000110, current_axis = 0x20010110;
constexpr Word velocity = 0x20020110, zero = 0x20030110, up = 0x20040110;
constexpr Word controller = 0x20050110, actor = 0x20060110, output = 0x20070110;
constexpr Word object = 0x20080110, time_globals = 0x20090110, marker = 0x200a0110;
Word root_owner{};

void math_entry(WorldState &s, Word address) {
    log_call(entry_hash(s, address));
}
void dispatch(WorldState &s, Word target, Word site, bool tail) {
    const Word args = target == 0x1f8710 || target == 0x202ad0 ? 12 :
                      target == 0x1f4970 || target == 0x1f39d0 ? 8 : target == 0x204770 ? 4 : 0;
    auto hash = mix(entry_hash(s, target), (std::uint64_t(site) << 1) | tail);
    for (Word n = 0; n <= args; n += 4) hash = mix(hash, r(s.memory, s.gp[4] + n));
    log_call(hash);
    if (target == 0x3334f0 || target == 0xb9770)
        throw std::runtime_error("External error owner");
    if (!args && target != 0x203170 && target != 0x2048e0)
        throw std::logic_error("Unknown controller call");
    w(s.memory, s.observe, target, marker, 4, site);
    s.gp[0] = s.flags.plus(s.gp[0], target, 4);
    s.gp[1] ^= target;
    s.gp[2] = site;
    s.pop();
    s.gp[4] += args;
}
void child(WorldState &s, Word target) { dispatch(s, target, 0x1ed945, false); }

#include "update_axes.inc"

void vector(Memory &memory, Word at, float x, float y, float z) {
    memory.put(at, u(x));
    memory.put(at + 4, u(y));
    memory.put(at + 8, u(z));
}

Case fixture(Word pc, unsigned n, std::mt19937 &rng, std::mt19937_64 &fp_rng) {
    Case c;
    const Word sp = stack + (n % 4) * 4;
    random_abi(rng, c, sp);
    c.policy = n;
    const auto k = n % 16;
    auto &m = c.memory;
    m.put(sp, rng());
    m.put(0x474d04, zero);
    m.put(0x474ce8, up);
    vector(m, zero, 0, 0, 0);
    vector(m, up, 0, 0, 1);
    m.put(0x46a0dc, u(-1.f));
    m.put(0x46a0d0, u(1.f));
    m.put(0x46a0e8, u(0.f));
    m.put(0x46a0ec, u(0.00001f));
    m.put(0x46a100, u(1.f));
    m.put(0x46a178, u(0.3f));
    m.put(0x48d4f4, k % 2);
    m.put(0x46ec98, 0);
    m.put(marker, 0);
    if (n < 32) {
        c.abi.x87_depth = 0;
        c.abi.floating_point->x87_control_word = 0x27f;
    }
    if (pc == 0x121a90) {
        c.census_child_range = {0x30bd0, 0x33215f};
        c.abi.gp[3] = k == 8 ? current_axis - 4 : velocity;
        c.abi.gp[6] = current_axis;
        c.abi.gp[7] = k == 12 ? current_axis : target_axis;
        m.put(sp + 4, u(k == 4 ? 0.f : 0.033f));
        m.put(sp + 8, u(k == 0 ? 0.f : k == 5 ? 20.f : 1.f));
        m.put(sp + 12, u(k == 0 ? 0.f : k == 2 ? 1000.f : k == 9 ? -1.f : 3.f));
        vector(m, velocity, 0, 0, k == 3 ? 0.95f : 0.f);
        vector(m, current_axis, 1, 0, 0);
        vector(m, target_axis, k == 6 ? -2.f : k == 7 ? 2.f : 0.f, 1, 0);
        if (n >= 32) {
            if (n % 3 == 0) {
                for (const auto at : {current_axis, target_axis, velocity})
                    for (Word offset = 0; offset < 12; offset += 4) m.put(at + offset, rng());
            }
            if (n % 5 == 0) m.put(target_axis + 8, special_float(fp_rng));
            if (n % 7 == 0) m.put(sp + 4, special_float(fp_rng));
            if (n % 11 == 0) m.put(sp + 8, special_float(fp_rng));
            if (n % 13 == 0) m.put(sp + 12, special_float(fp_rng));
            if (n % 17 == 0) m.put(velocity, special_float(fp_rng));
            if (n % 19 == 0) c.abi.x87_depth = 8;
            if (n % 31 == 0) m.drop(current_axis);
            if (n % 37 == 0) m.drop(target_axis);
            if (n % 41 == 0) m.drop(velocity);
        }
    } else {
        const Word mode = n % 5;
        constexpr Word input_cases[]{0x1ed93f, 0x1ed94c, 0x1ed959, 0x1ed965, 0x1ed99e};
        constexpr Word direction_cases[]{0x1ede1d, 0x1ede26, 0x1ede2d, 0x1ede11, 0x1ede34};
        m.put(0x1edcf4 + mode * 4, k == 14 ? 0x12345678 : input_cases[mode]);
        m.put(0x1ede40 + mode * 4, k == 15 ? 0x12345678 : direction_cases[mode]);
        m.put(controller, mode + 1, 1);
        m.put(controller + 1, k % 2 ? 0 : k, 1);
        m.put(0x51df54, time_globals);
        m.put(time_globals + 2, rng(), 2);
        m.put(0x456918, u(0.2f));
        m.put(actor + 8, object);
        m.put(actor + 0x14, k == 6 ? 0x20 : 0);
        m.put(actor + 0x14c, !census_mode && k == 12 ? object : 0);
        m.put(object, !census_mode && k == 13 ? 0x20 : 0);
        m.put(actor + 0xbc, k % 2 ? 0 : 1);
        m.put(actor + 0xd8, u(k % 3 == 0 ? -1.f : 1.f));
        vector(m, actor + 0xdc, k == 0 ? 0.f : k < 4 ? -1.f : 1.f,
               k == 1 ? -2.f : k == 2 ? 2.f : 0.f, k == 0 ? -0.f : 0.5f);
        vector(m, actor + 0xf4, 1, 0, 0);
        vector(m, actor + 0x100, 0, 0, 1);
        if (n >= 32) {
            if (n % 3 == 0) m.put(actor + 0xdc, special_float(fp_rng));
            if (n % 5 == 0) m.put(actor + 0xe0, special_float(fp_rng));
            if (n % 7 == 0) m.put(actor + 0xd8, special_float(fp_rng));
            if (n % 11 == 0) c.abi.x87_depth = 7;
            if (n % 17 == 0) m.drop(actor);
            if (n % 19 == 0) m.drop(up);
            if (n % 23 == 0) m.drop(0x1edcf4);
        }
        for (Word offset = 0; offset < 0x70; offset += 4) m.put(output + offset, rng());
        const auto body = k == 11 ? actor + 0xe0 : output;
        c.abi.gp[0] = pc == 0x1ed880 ? body : actor;
        c.abi.gp[1] = pc == 0x1f9bf0 ? actor : controller;
        c.abi.gp[2] = c.abi.gp[6] = body;
        m.put(sp + 4, pc == 0x1f46d0 ? body : controller);
        m.put(sp + 8, actor);
    }
    if (n >= 32 && n % 43 == 0) m.drop(sp);
    return c;
}

struct Bank : Memory {
    bool ordinary;
    mutable unsigned views{};
    mutable std::vector<std::tuple<bool, Word, std::size_t>> events;
    std::size_t reject{};
    Bank(const Case &c, bool direct, unsigned stop) : Memory(c.memory.clone()), ordinary(direct), reject(stop) {}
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
        if (!ordinary || size > 4096 - (address & 4095u)) return {};
        const auto p = pages.find(address >> 12);
        if (p == pages.end()) return {};
        ++views;
        return std::span(*p->second).subspan(address & 4095, size);
    }
};

Totals totals;
unsigned interruptions{}, views{}, resumed{};
void check(Word pc, void (*reference_body)(WorldState &), bool (*native)(WorldState &), unsigned cases, bool reference) {
    root_owner = pc;
    std::mt19937 rng(pc);
    std::mt19937_64 random_fp(pc);
    auto compare_case = [&](const Case &c, bool ordinary, unsigned stop = 0) {
        Bank a(c, false, stop), b(c, ordinary, stop);
        const auto expected = execute(a, c, false, native, reference_body);
        const auto actual = execute(b, c, true, native, reference_body);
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
            for (unsigned i = 0; i < 8; ++i) {
                if (actual.abi.gp[i] != expected.abi.gp[i])
                    std::fprintf(stderr, "r%u=%x/%x\n", i, actual.abi.gp[i], expected.abi.gp[i]);
                if (actual.abi.xmm[i] != expected.abi.xmm[i])
                    std::fprintf(stderr, "x%u=%x/%x\n", i, actual.abi.xmm[i][0], expected.abi.xmm[i][0]);
            }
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
        if (n < 6)
            for (unsigned i = 1; i <= events; ++i) compare_case(c, false, i);
        if (!census_mode && pc == 0x121a90 && n == 1) {
            for (const Word site : {0x32ccdbu, 0x30bd0u}) {
                c.activate_trace_at_store = site;
                compare_case(c, true);
            }
        }
        if (!census_mode && pc == 0x1ed880 && n < 5) {
            constexpr Word modes[]{0x1f8710, 0x202ad0, 0x1f4970, 0x1f39d0, 0x204770};
            c.activate_trace_at_store = modes[n];
            compare_case(c, true);
            if (n == 1) {
                c.activate_trace_at_store = 0x203170;
                compare_case(c, true);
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
    if (reference) setenv("HALO2_REFERENCE_UPDATE_AXES", "1", 1);
    set_mode(mode, "HALO2_VERIFY_UPDATE_AXES");
    check(0x121a90, original::run_121a90, candidate::run_121a90, cases, reference);
    check(0x1f9bf0, original::run_1f9bf0, candidate::run_1f9bf0, cases, reference);
    check(0x1f46d0, original::run_1f46d0, candidate::run_1f46d0, cases, reference);
    check(0x1ede00, original::run_1ede00, candidate::run_1ede00, cases, reference);
    check(0x1ed880, original::run_1ed880, candidate::run_1ed880, cases, reference);
    std::printf("{\"compared\":%llu,\"stores\":%llu,\"faults\":%llu,\"children\":%llu,"
                "\"refusals\":%llu,\"borrowed\":%u,\"interrupted\":%u,\"resumed\":%u}\n",
                (unsigned long long)totals.compared, (unsigned long long)totals.stores,
                (unsigned long long)totals.faults, (unsigned long long)totals.children,
                (unsigned long long)totals.refused, views, interruptions, resumed);
    if (!reference && (interruptions < 500 || !views || (!census_mode && resumed != 8))) return 1;
}
