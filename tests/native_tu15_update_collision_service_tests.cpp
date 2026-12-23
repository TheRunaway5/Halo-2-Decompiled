#include "native_tu15_update_service_harness.hpp"
#include "physics/runtime/native_tu15_update_collision_service.hpp"

using namespace update_service_harness;
namespace {
constexpr Word start = 0x180000, advance = 0x180100, fetch = 0x180200, visit = 0x180300,
               predicate = 0x180400, rebound = 0x180500;
void dispatch(WorldState &s, Word target, Word site, bool tail) {
    log_call(mix(site, target | Word(tail) << 31));
    const Word bytes = target == start ? 0 : target == advance ? 4 : target == fetch || target == rebound ? 8 :
        target == visit ? 12 : 16;
    Child child(s, target, bytes);
    auto &g = s.gp;
    const Word k = child.k;
    switch (target) {
    case start:
        g[0] = k == 9 ? none : 1;
        if (k == 12) child.put(unit, row);
        if (k == 13) child.put(0x48c978, pool + 64);
        break;
    case advance:
        g[0] = child.arg(1) < 2 ? child.arg(1) + 1 : none;
        if (k == 25) child.put(input + 0x24, owner);
        break;
    case fetch:
    case rebound:
        child.put(child.arg(2), k == 20 ? none : other_tag);
        g[0] = child.arg(2);
        break;
    case visit: {
        const Word shape = child.arg(2);
        for (Word off = 0; off < 16; off += 4) log_call(mix(site, r(s.memory, shape + off)));
        if (k == 17) child.put(unit, row);
        if (k == 18) child.put(0x48c978, pool);
        break;
    }
    case predicate:
        g[0] = child.arg(1);
        child.put(g[0], k == 10 || (k == 11 && child.arg(4) == 1) ? 0 : 1, 1);
        if (k == 19) child.put(unit, row);
        break;
    default: throw std::runtime_error("Missing collision method");
    }
    child.finish();
}

#include "collision_service.inc"

Word trace_target(Word pc, Word n) {
    constexpr Word sites_305f00[]{0x305f4d, 0x305f65, 0x305f8c, 0x305f94, 0x305fa2, 0x305fbf, 0x305fd1, 0x305ff8, 0x306000};
    if (pc == 0x305f00 && n < std::size(sites_305f00)) return sites_305f00[n];
    return 0;
}

Case fixture(Word pc, unsigned n, std::mt19937 &rng, std::mt19937_64 &) {
    auto c = initial(n, rng);
    auto &g = c.abi.gp;
    auto &m = c.memory;
    const Word sp = g[4], k = n % 32;
    g[1] = unit;
    m.put(sp + 4, input);
    m.put(sp + 8, output);
    m.put(sp + 12, owner);
    m.put(output + 8, rng());
    m.put(input + 0x24, k >= 4 && k != 12 && k != 15 && k != 17 ? owner : 0);
    m.put(owner, tag);
    m.put(tag, predicate);
    m.put(unit, table);
    for (Word base : {row, table}) {
        m.put(base + 0x2c, start);
        m.put(base + 0x30, advance);
        m.put(base + 0x34, base == row ? rebound : fetch);
    }
    m.put(other_tag + 0x24, visit);
    m.put(0x48c974, pool);
    m.put(0x48c978, k == 13 || k == 14 || k == 10 ? pool : k == 15 ? pool + 12 : pool + 64);
    m.put(pool, 0);
    if (k != 16) c.timestamp_counter = [index = Word{0}, k]() mutable -> std::uint64_t {
        log_call(mix(0x305f26, index));
        if (k == 21 || (k == 22 && index == 1)) throw std::runtime_error("Timestamp interrupted");
        return 0x8100000200000123ull + 0x4291abacf3910aabull * index++;
    };
    if (k == 23) m.denied_write = pool + 4;
    if (k == 24) { m.denied_write = 0x48c974; m.writes_before_denial = 1; }
    if (k == 26) m.drop(output);
    if (k == 27) m.drop(input);
    if (k == 28) m.drop(unit);
    if (k == 29) m.drop(table);
    if (k == 30) m.drop(sp);
    if (n >= 32 && n % 47 == 0) m.drop(sp);
    return c;
}

Result trace_after_timestamp(Bank &bank, const Case &c, Word trigger, bool native) {
    Result result;
    bool active = false;
    Word calls = 0;
    const SourcePhysicsContactRecordObserver observe = [&](const auto &e) { result.stores.push_back(e); };
    SourcePhysicsWorldRuntimeServices services;
    services.timestamp_counter = [&]() -> std::uint64_t {
        if (++calls == trigger) active = true;
        log_call(calls);
        return 0x601ab98712345678ull * calls;
    };
    services.instruction = [&](Word pc) {
        if (native && !active) throw std::runtime_error("Collision traversal did not take its native route");
        result.cursor = pc;
        if (active) result.instructions.push_back(pc);
    };
    constexpr std::array sites{0x38846eu, 0x21f590u, 0x33b595u};
    if (native) {
        auto &cursor = services.instruction_cursor;
        cursor.position = &result.cursor;
        cursor.first_trace = &active;
        cursor.service_sites = sites;
        cursor.callback_type = &services.instruction.target_type();
        cursor.executor = std::this_thread::get_id();
        cursor.literal_service_sites = cursor.observation_only_stores = true;
    }
    const auto saved = _mm_getcsr();
    std::uint16_t control;
    asm volatile("fnstcw %0" : "=m"(control));
    WorldState state{bank, observe, services, SourcePhysicsContactImage::TitleUpdate15};
    state.load(c.abi);
    _mm_setcsr(c.mxcsr);
    policy = c.policy;
    call_log = &result.calls;
    if (native) result.admitted = owner_305f00::candidate::run_305f00(state);
    else owner_305f00::original::run_305f00(state);
    call_log = nullptr;
    result.abi = state.save();
    result.mxcsr = _mm_getcsr();
    asm volatile("fnclex\n\tfldcw %0" :: "m"(control));
    _mm_setcsr(saved);
    if (calls != 2 || result.instructions.empty() ||
        result.instructions[0] != (trigger == 1 ? 0x305f28 : 0x30601d))
        throw std::runtime_error("Timestamp callback repeated or resumed at the wrong site");
    return result;
}

void check_timestamp(Word trigger) {
    std::mt19937 rng(0x305f00);
    std::mt19937_64 fp_rng(0x305f00);
    auto c = fixture(0x305f00, trigger, rng, fp_rng);
    Bank a(c, false, 0), b(c, true, 0);
    const auto expected = trace_after_timestamp(a, c, trigger, false);
    const auto actual = trace_after_timestamp(b, c, trigger, true);
    if (!actual.admitted || expected.calls != actual.calls || expected.stores != actual.stores ||
        expected.instructions != actual.instructions || expected.cursor != actual.cursor ||
        !same_abi(expected.abi, actual.abi) || expected.mxcsr != actual.mxcsr || !a.same(b))
        throw std::runtime_error("Collision timestamp observer mismatch");
    ++totals.compared;
    ++resumed;
    totals.children += actual.calls.size();
    totals.stores += actual.stores.size();
    views += b.views;
}
} // namespace

int main(int argc, char **argv) {
    if (argc != 3) return 2;
    const Run run(argv);
    if (!run.reference && !census_mode) {
        check_timestamp(1);
        check_timestamp(2);
    }
    run.compare(0x305f00, owner_305f00::original::run_305f00, owner_305f00::candidate::run_305f00, fixture, trace_target);
    return report(11, run.reference) ? 0 : 1;
}
