// Validate native TU1.5 sound chunk ensure-ready helper (21F260) against
// its source bodies in source_sound_chunk_readiness_tu15_generated.cpp and
// physics_live_support_tu15_generated.cpp.
#include "audio/native_tu15_sound_chunk_ensure_ready.hpp"
#include "native_tu15_frame_misc_harness.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_sound_chunk_ensure_ready_detail;

namespace {
constexpr std::uint32_t chunk_base = 0x10000000u;
constexpr std::uint32_t mgr_base = 0x10010000u;
constexpr std::uint32_t lru_arr_base = 0x10020000u;
constexpr std::uint32_t lru_data_base = 0x10030000u;
constexpr std::uint32_t entries_arr_base = 0x10040000u;
constexpr std::uint32_t entries_data_base = 0x10050000u;
constexpr std::uint32_t scratch = 0x10060000u;

void load_child(WorldState &s) {
    auto hash = entry_hash(s, 0x21f420u);
    hash = mix(hash, r(s.memory, s.gp[4] + 4u, 4));
    log_call(hash);
    const std::uint32_t chunk = s.gp[3];
    const std::uint32_t new_datum = r(s.memory, scratch, 4);
    w(s.memory, s.observe, 0x21f420u, scratch + 4u, 4, std::uint32_t(hash));
    if (new_datum != 0xffffffffu) {
        w(s.memory, s.observe, 0x21f420u, chunk + 8u, 4, new_datum);
    }
    std::mt19937_64 random(hash);
    s.gp[0] = std::uint32_t(random());
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.gp[3] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 8u; // ret 4
}

void spin_child(WorldState &s) {
    const auto hash = entry_hash(s, 0x2dbf74u);
    log_call(hash);
    const std::uint32_t entry = r(s.memory, scratch + 8u, 4);
    const std::uint32_t left = r(s.memory, scratch + 12u, 4);
    const std::uint32_t next = left > 0u ? (left - 1u) : 0u;
    w(s.memory, s.observe, 0x2dbf74u, scratch + 12u, 4, next);
    if (next == 0u) {
        w(s.memory, s.observe, 0x2dbf74u, entry + 2u, 1, 1u);
    }
    std::mt19937_64 random(hash);
    s.gp[0] = std::uint32_t(random());
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 4u; // ret 0
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
static std::uint32_t selected(std::uint32_t p, SourcePhysicsContactImage) { return p; }
static void run_21f420(WorldState &s) { load_child(s); }
static void run_2dbf74(WorldState &s) { spin_child(s); }
static void dispatch(WorldState &s, std::uint32_t target, std::uint32_t site, bool tail) {
    if (target == 0x21f420u) { load_child(s); return; }
    if (target == 0x2dbf74u) { spin_child(s); return; }
    s.required(site, target, tail);
}
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const unsigned shape = n % 13u;
    const auto stack = 0x20010200u + pick(32u) * 4u;

    for (std::uint32_t at = stack - 0x40u; at < stack + 0x40u; at += 4u) m.put(at, std::uint32_t(rng()));
    const std::uint32_t chunk = chunk_base + pick(16u) * 0x40u;
    const std::uint32_t cache_idx = 1u + pick(32u);
    const std::uint32_t valid_datum = ((1u + pick(0x7fffu)) << 16u) | cache_idx;
    const std::uint32_t entry = entries_data_base + cache_idx * 16u;

    m.put(0x50ebe4u, mgr_base);
    m.put(0x50ebdcu, entries_arr_base);
    m.put(mgr_base + 0x38u, std::uint32_t(rng()));
    m.put(mgr_base + 0x64u, lru_arr_base);
    m.put(lru_arr_base + 0x44u, lru_data_base);
    m.put(entries_arr_base + 0x44u, entries_data_base);
    m.put(lru_data_base + cache_idx * 24u + 0x14u, std::uint32_t(rng()));

    std::uint32_t tag_datum = 0x00010000u | pick(0x1000u);
    std::uint32_t init_datum = valid_datum;
    std::uint32_t load_result_datum = 0xffffffffu;
    std::uint32_t req_flags = std::uint32_t(rng()) & ~7u;
    std::uint8_t ready = 1u;
    std::uint8_t was_used = 0u;
    std::uint32_t spins = 0u;

    switch (shape) {
    case 0: // missing, tag_datum == -1 (no load)
        init_datum = 0xffffffffu;
        tag_datum = 0xffffffffu;
        req_flags |= 2u;
        break;
    case 1: // missing, load bit clear (no load)
        init_datum = 0xffffffffu;
        req_flags |= (n & 16u ? 4u : 0u);
        break;
    case 2: // missing -> call load -> still missing
        init_datum = 0xffffffffu;
        load_result_datum = 0xffffffffu;
        req_flags |= 2u | (n & 16u ? 4u : 0u);
        break;
    case 3: // missing -> call load -> valid & ready
        init_datum = 0xffffffffu;
        load_result_datum = valid_datum;
        req_flags |= 2u | (n & 16u ? 4u : 0u);
        ready = 1u;
        was_used = (n & 32u) ? 1u : 0u;
        break;
    case 4: // valid, no wait, not ready, unpinned
        ready = 0u;
        break;
    case 5: // valid, no wait, not ready, pinned
        ready = 0u;
        req_flags |= 4u;
        break;
    case 6: // valid, no wait, ready, already used
        ready = 1u;
        was_used = static_cast<std::uint8_t>(1u + pick(7u));
        break;
    case 7: // valid, no wait, ready, mark used, pinned
        ready = 1u;
        was_used = 0u;
        req_flags |= 4u;
        break;
    case 8: // valid, wait, already ready on first check
        req_flags |= 1u | (n & 16u ? 4u : 0u);
        ready = 1u;
        was_used = (n & 32u) ? 1u : 0u;
        break;
    case 9: // valid, wait, spin 1 iteration
        req_flags |= 1u;
        ready = 0u;
        was_used = 0u;
        spins = 1u;
        break;
    case 10: // valid, wait, spin 2 iterations + pin
        req_flags |= 1u | 4u;
        ready = 0u;
        was_used = 1u;
        spins = 2u;
        break;
    case 11: // missing -> load -> valid & wait spin
        init_datum = 0xffffffffu;
        load_result_datum = valid_datum;
        req_flags |= 1u | 2u | 4u;
        ready = 0u;
        was_used = 0u;
        spins = 1u;
        break;
    default: // fault injection
        ready = 1u;
        req_flags |= 4u;
        break;
    }

    m.put(stack + 0x0u, 0x1289dbu);
    m.put(stack + 0x4u, tag_datum);
    m.put(stack + 0x8u, chunk);
    m.put(stack + 0xcu, req_flags);
    m.put(chunk + 8u, init_datum);
    m.put(entry + 2u, ready, 1);
    m.put(entry + 3u, was_used, 1);
    m.put(entry + 4u, static_cast<std::uint8_t>(rng() & 0xffu), 1);

    m.put(scratch, load_result_datum);
    m.put(scratch + 4u, 0u);
    m.put(scratch + 8u, entry);
    m.put(scratch + 12u, spins);

    if (shape == 12u) {
        const std::uint32_t drops[]{chunk + 8u, 0x50ebe4u, 0x50ebdcu, entry + 2u};
        m.drop(drops[pick(4u)]);
    }

    random_abi(rng, c, stack);
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_21f260(v); },
                         load_child, spin_child);
}
void reference(WorldState &s) { original::run_21f260(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_SOUND_CHUNK_ENSURE_READY");
    std::mt19937 rng(0x21f260u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, reference, t)) return 1;
    }
    if (!census_mode) check_refusals(author(rng, 2u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
