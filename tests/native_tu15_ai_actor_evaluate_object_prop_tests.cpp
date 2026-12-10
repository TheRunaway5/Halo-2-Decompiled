// Validate native TU1.5 AI actor object prop evaluator (26EFA0).
#include "native_tu15_frame_misc_harness.hpp"
#include "campaign/ai/native_tu15_ai_actor_evaluate_object_prop.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_ai_actor_evaluate_object_prop_detail;

namespace {
constexpr std::uint32_t kScratch = 0x10050000u;

void find_prop_flag_stub(WorldState &s) {
    const auto hash = entry_hash(s, 0x26eef0u);
    log_call(hash);
    if (policy == 4u) throw std::runtime_error("find flag fault");
    const std::uint32_t out_ptr = r(s.memory, s.gp[4] + 4u, 4);
    const std::uint32_t acc = r(s.memory, kScratch, 4);
    w(s.memory, s.observe, 0x26eef0u, kScratch, 4, acc ^ s.gp[0] ^ out_ptr ^ std::uint32_t(hash));
    std::mt19937_64 random(hash);
    const bool hit = (policy == 1u);
    if (hit && out_ptr != 0u) {
        w(s.memory, s.observe, 0x26eef0u, out_ptr, 2, 0x0040u);
    }
    s.gp[0] = (std::uint32_t(random()) & ~0xffu) | (hit ? 1u : 0u);
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 8u;
}

void consider_activate_stub(WorldState &s) {
    const auto hash = entry_hash(s, 0x265620u);
    log_call(hash);
    if (policy == 5u) throw std::runtime_error("consider activate fault");
    const std::uint32_t acc = r(s.memory, kScratch, 4);
    w(s.memory, s.observe, 0x265620u, kScratch, 4, acc ^ s.gp[0] ^ s.gp[1] ^ std::uint32_t(hash));
    std::mt19937_64 random(hash);
    s.gp[0] = std::uint32_t(random());
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 4u;
}

void dispatch_stub(WorldState &s, std::uint32_t target, std::uint32_t site, bool tail) {
    if (tail) throw std::runtime_error("unexpected tail");
    const auto hash = entry_hash(s, target);
    log_call(hash);
    const std::uint32_t acc = r(s.memory, kScratch, 4);
    std::mt19937_64 random(hash);
    if (target == 0x1e7810u && site == 0x26f22du) {
        if (policy == 3u) throw std::runtime_error("team fault");
        w(s.memory, s.observe, target, kScratch, 4, acc ^ s.gp[0] ^ s.gp[1] ^ std::uint32_t(hash));
        s.gp[0] = (policy == 2u) ? 0u : 1u;
        s.gp[1] = std::uint32_t(random());
        s.gp[2] = std::uint32_t(random());
        s.flags.load(std::uint32_t(random()) & 0x8d5u);
        s.gp[4] += 4u;
        return;
    }
    throw std::runtime_error("unexpected dispatch");
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
using frame_misc_harness::sign_extend;
static void dispatch(WorldState &s, std::uint32_t t, std::uint32_t p, bool tail) { dispatch_stub(s, t, p, tail); }
static void run_26eef0(WorldState &s) { find_prop_flag_stub(s); }
static void run_265620(WorldState &s) { consider_activate_stub(s); }
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const unsigned shape = n % 24u;
    const auto stack = 0x20010400u + pick(32u) * 4u;
    constexpr std::uint32_t actors_table = 0x20020000u;
    constexpr std::uint32_t actors_data = 0x20030000u;
    constexpr std::uint32_t refs_table = 0x20021000u;
    constexpr std::uint32_t refs_data = 0x20022000u;
    constexpr std::uint32_t objs_table = 0x20023000u;
    constexpr std::uint32_t objs_data = 0x20024000u;
    constexpr std::uint32_t tag_insts = 0x20025000u;
    constexpr std::uint32_t target_obj = 0x20040000u;
    constexpr std::uint32_t held_obj = 0x20041000u;
    constexpr std::uint32_t parent_obj = 0x20042000u;
    constexpr std::uint32_t target_def = 0x20043000u;
    constexpr std::uint32_t held_def = 0x20044000u;

    const auto actor_idx = pick(3u);
    const auto ref_idx = pick(3u);
    const auto actor_h = (0x0010u << 16u) | actor_idx;
    const auto ref_h = (0x0020u << 16u) | ref_idx;
    constexpr std::uint32_t target_h = 0x00300000u;
    constexpr std::uint32_t held_h = 0x00400001u;
    constexpr std::uint32_t parent_h = 0x00500002u;

    const auto actor = actors_data + actor_idx * 0x888u;
    const auto prop_ref = refs_data + ref_idx * 0x3cu;

    for (std::uint32_t at = stack - 0x40u; at < stack + 0x20u; at += 4u)
        m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x26efa011u);
    m.put(stack + 4u, actor_h);
    m.put(stack + 8u, ref_h);
    m.put(kScratch, std::uint32_t(rng()));

    m.put(0x5020c8u, actors_table);
    m.put(actors_table + 0x44u, actors_data);
    m.put(0x50eef0u, refs_table);
    m.put(refs_table + 0x44u, refs_data);
    m.put(0x4ecbd0u, objs_table);
    m.put(objs_table + 0x44u, objs_data);
    m.put(0x4f0414u, tag_insts);

    m.put(objs_data + 0u * 12u + 8u, target_obj);
    m.put(objs_data + 1u * 12u + 8u, held_obj);
    m.put(objs_data + 2u * 12u + 8u, parent_obj);

    m.put(tag_insts + 0u * 16u + 8u, target_def);
    m.put(tag_insts + 1u * 16u + 8u, held_def);

    m.put(target_obj + 0u, 0x00010000u);
    m.put(held_obj + 0u, 0x00020001u);
    m.put(parent_obj + 0x138u, static_cast<std::uint16_t>(pick(4u)), 2);

    m.put(0x46a6d8u, std::bit_cast<std::uint32_t>(10.0f));
    m.put(0x4500d0u, std::bit_cast<std::uint32_t>(2.5f));
    m.put(0x46a0d0u, std::bit_cast<std::uint32_t>(1.0f));
    m.put(0x46a110u, std::bit_cast<std::uint32_t>(3.0f));

    for (std::uint32_t off = 0x350u; off < 0x3c0u; off += 4u)
        m.put(actor + off, std::uint32_t(rng()));
    m.put(actor + 0x24u, static_cast<std::uint16_t>(pick(4u)), 2);
    m.put(actor + 0x18u, 0xffffffffu);
    m.put(actor + 0x54u, 0u);
    m.put(actor + 0x394u, std::bit_cast<std::uint32_t>(9.0f));
    m.put(prop_ref + 0x20u, target_h);

    m.put(prop_ref + 0x28u, std::bit_cast<std::uint32_t>(4.0f));
    m.put(target_obj + 0x248u, 0xffffffffu);
    m.put(target_obj + 0x10au, 0u, 1);
    m.put(target_def + 0x04u, std::bit_cast<std::uint32_t>(5.0f));
    m.put(target_def + 0x1ecu, 0x80u);
    m.put(target_def + 0x244u, 5u, 2);
    m.put(held_def + 0x244u, 2u, 2);
    m.put(target_obj + 0x88u, std::bit_cast<std::uint32_t>(2.0f));
    m.put(target_obj + 0x8cu, std::bit_cast<std::uint32_t>(1.0f));
    m.put(target_obj + 0x90u, std::bit_cast<std::uint32_t>(0.5f));
    m.put(actor + 0x26cu, 0xffffffffu);
    m.put(actor + 0x358u, 1u, 2);
    m.put(actor + 0x35eu, 0u, 1);

    if (shape < 4u) {
        if (shape == 1u) {
            m.put(actor + 0x358u, 4u, 2);
            m.put(actor + 0x360u, target_h ^ 1u);
        }
    } else if (shape == 5u) {
        m.put(actor + 0x26cu, held_h);
        m.put(held_def + 0x244u, 9u, 2);
    } else if (shape == 6u) {
        m.put(target_def + 0x1ecu, 0u);
    } else if (shape == 7u) {
        m.put(target_obj + 0x88u, 0u);
        m.put(target_obj + 0x8cu, 0u);
        m.put(target_obj + 0x90u, 0u);
    } else if (shape == 8u) {
        m.put(prop_ref + 0x28u, std::bit_cast<std::uint32_t>(50.0f));
    } else if (shape == 9u) {
        m.put(actor + 0x358u, 4u, 2);
    } else if (shape >= 10u && shape < 18u) {
        m.put(target_obj + 0x248u, parent_h);
        if (shape == 11u) {
            m.put(actor + 0x358u, 3u, 2);
            m.put(actor + 0x360u, target_h ^ 1u);
        }
    }

    if (shape == 22u) m.drop(target_obj + 0x248u);
    else if (shape == 23u) m.drop(target_def + 0x1ecu);

    random_abi(rng, c, stack);
    c.abi.eflags &= ~0x400u;
    if (shape < 4u) c.policy = 1u;
    else if (shape == 18u) c.policy = 4u;
    else if (shape == 19u) c.policy = 5u;
    else if (shape == 20u) c.policy = 3u;
    else if (shape >= 10u && shape < 18u && (shape & 1u)) c.policy = 2u;
    else c.policy = 0u;
    return c;
}

bool native(WorldState &s) {
    auto route = [](auto &v, std::uint32_t t, std::uint32_t p) { dispatch_stub(v, t, p, false); };
    return owner::bridge(s,
        [](auto &v) { original::native_frame_misc_reference_26efa0(v); },
        route,
        [](auto &v) { find_prop_flag_stub(v); },
        [](auto &v) { consider_activate_stub(v); });
}
void reference(WorldState &s) { original::run_26efa0(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_AI_ACTOR_EVALUATE_OBJECT_PROP");
    std::mt19937 rng(0x26efa0u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
