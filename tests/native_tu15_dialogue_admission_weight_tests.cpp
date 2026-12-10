// Validate native TU1.5 dialogue admission weight evaluator (217470) against
// its source body in source_dialogue_admission_tu15_generated.cpp.
#include "campaign/ai/native_tu15_dialogue_admission_weight.hpp"
#include "native_tu15_frame_misc_harness.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_dialogue_admission_weight_detail;

namespace {
constexpr std::uint32_t globals_base = 0x10000000u;
constexpr std::uint32_t ai_globals_base = 0x10010000u;
constexpr std::uint32_t tags_base = 0x10020000u;
constexpr std::uint32_t dlg_def_base = 0x10030000u;
constexpr std::uint32_t voc_table_base = 0x10040000u;
constexpr std::uint32_t obj_arr_base = 0x10050000u;
constexpr std::uint32_t obj_hdrs_base = 0x10060000u;
constexpr std::uint32_t unit_base = 0x10070000u;
constexpr std::uint32_t dlg_state_base = 0x10080000u;
constexpr std::uint32_t time_base = 0x10090000u;
constexpr std::uint32_t rec_arr_base = 0x100a0000u;
constexpr std::uint32_t rec_data_base = 0x100b0000u;
constexpr std::uint32_t scratch = 0x100c0000u;

void team_hostile_stub(WorldState &s) {
    auto hash = entry_hash(s, 0x217310u);
    log_call(hash);
    w(s.memory, s.observe, 0x217310u, scratch, 4, std::uint32_t(hash));
    std::mt19937_64 random(hash);
    s.gp[0] = (policy & 1u);
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 4u; // ret 0
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
static std::uint32_t selected(std::uint32_t p, SourcePhysicsContactImage) { return p; }
static void run_217310(WorldState &s) { team_hostile_stub(s); }
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const unsigned shape = n % 12u;
    const auto stack = 0x20010080u + pick(32u) * 4u;

    for (std::uint32_t at = stack - 0x40u; at < stack + 0x40u; at += 4u) m.put(at, std::uint32_t(rng()));
    m.put(scratch, 0u);
    m.put(0x46a0d0u, std::bit_cast<std::uint32_t>(1.0f));
    m.put(0x46a0ccu, std::bit_cast<std::uint32_t>(0.25f));
    m.put(0x4ecc1cu, globals_base);
    m.put(globals_base + 0xc8u, 1u);
    m.put(globals_base + 0xccu, ai_globals_base);
    const std::uint32_t dlg_tag_idx = (shape == 9u) ? 0x8002u : 2u;
    m.put(ai_globals_base + 0x64u, 0xabcd0000u | dlg_tag_idx);
    m.put(0x4f0414u, tags_base);
    m.put(tags_base + dlg_tag_idx * 16u + 8u, dlg_def_base);
    m.put(dlg_def_base + 0x4u, voc_table_base);

    const std::uint32_t unit_slot = (shape == 9u) ? 0x8003u : 3u;
    const std::uint32_t speaker_datum = 0x55aa0000u | unit_slot;
    m.put(0x4ecbd0u, obj_arr_base);
    m.put(obj_arr_base + 0x44u, obj_hdrs_base);
    m.put(obj_hdrs_base + unit_slot * 12u + 8u, unit_base);
    m.put(unit_base + 0x138u, static_cast<std::uint16_t>(pick(8u)), 2);

    const std::uint32_t side = pick(2u);
    m.put(0x505e74u, dlg_state_base);
    m.put(0x51df54u, time_base);
    m.put(time_base + 0x2u, static_cast<std::uint16_t>(30u), 2);
    m.put(time_base + 0x8u, 1000u);

    const std::int16_t voc_idx = static_cast<std::int16_t>(pick(4u));
    m.put(voc_table_base + voc_idx * 0x60u + 0x24u, std::bit_cast<std::uint32_t>(2.0f)); // +60 ticks -> cutoff 1060

    m.put(0x505e70u, rec_arr_base);
    m.put(rec_arr_base + 0x44u, rec_data_base);

    // Build 2-node list: node 1 -> node 2 -> -1 (terminate slot 0 too so shifted reads never cycle)
    const std::uint32_t n1 = 0x11110001u;
    const std::uint32_t n2 = 0x22220002u;
    m.put(rec_data_base + 0u * 0x54u + 0x50u, 0xffffffffu);
    m.put(dlg_state_base + side * 0x7dcu + 0x7d0u, n1);
    m.put(rec_data_base + 1u * 0x54u + 0x4u, speaker_datum ^ 1u);
    m.put(rec_data_base + 1u * 0x54u + 0x14u, 1020u); // <= 1060
    m.put(rec_data_base + 1u * 0x54u + 0x50u, n2);
    m.put(rec_data_base + 2u * 0x54u + 0x4u, speaker_datum);
    m.put(rec_data_base + 2u * 0x54u + 0x14u, 1050u); // <= 1060
    m.put(rec_data_base + 2u * 0x54u + 0x50u, 0xffffffffu);

    switch (shape) {
    case 0u: m.put(0x4ecc1cu, 0u); break;                           // null_globals
    case 1u: m.put(globals_base + 0xc8u, 0u); break;                // empty_ai_globals
    case 2u: m.put(ai_globals_base + 0x64u, 0xffffffffu); break;    // invalid_dialogue_tag
    case 3u: m.put(tags_base + dlg_tag_idx * 16u + 8u, 0u); break;  // null_dialogue_def
    case 4u: m.put(dlg_state_base + side * 0x7dcu + 0x7d0u, 0xffffffffu); break; // empty_active_list
    case 5u: m.put(rec_data_base + 1u * 0x54u + 0x14u, 1090u); break; // no_qualifying_record (cutoff stop)
    case 6u:
        m.put(rec_data_base + 2u * 0x54u + 0x14u, 1090u); // stops at node 2; last_match = node 1 (speaker_mismatch)
        break;
    case 7u: // speaker_matched at list end (node 2)
        break;
    case 8u: // speaker_matched at cutoff stop (node 1 matched, node 2 > cutoff)
        m.put(rec_data_base + 1u * 0x54u + 0x4u, speaker_datum);
        m.put(rec_data_base + 2u * 0x54u + 0x14u, 1090u);
        break;
    case 10u: // exact cutoff tie (rec_tick == cutoff_tick == 1060 -> must NOT break; kills gt-cutoff)
        m.put(rec_data_base + 1u * 0x54u + 0x14u, 1060u);
        m.put(rec_data_base + 2u * 0x54u + 0x14u, 1060u);
        break;
    case 11u: {
        const std::uint32_t targets[]{0x4ecc1cu, globals_base, 0x4f0414u, 0x505e74u, rec_data_base};
        m.drop(targets[pick(5u)]);
        break;
    }
    default:
        break;
    }

    m.put(stack + 0x0u, 0x217400u + pick(0x100u));
    m.put(stack + 0x4u, static_cast<std::uint16_t>(voc_idx) | (pick(0x10000u) << 16));
    random_abi(rng, c, stack);
    c.abi.gp[3] = speaker_datum; // EBX
    c.policy = side;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_217470(v); }, team_hostile_stub);
}
void reference(WorldState &s) { original::run_217470(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_DIALOGUE_ADMISSION_WEIGHT");
    std::mt19937 rng(0x217470u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, reference, t)) return 1;
    }
    if (!census_mode) check_refusals(author(rng, 7u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
