// Validate native TU1.5 AI object callbacks find_unit_active_weapon (CE260).
#include "native_tu15_frame_misc_harness.hpp"
#include "campaign/ai/native_tu15_ai_object_callbacks_find_unit_active_weapon.hpp"
#include <cstdio>
#include <cstdlib>
#include <random>
#include <string>

using namespace frame_misc_harness;
namespace owner = halo2::native_ai_object_callbacks_find_unit_active_weapon_detail;
namespace logic = halo2::native_ai_object_callbacks_find_unit_active_weapon;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static constexpr std::uint32_t selected(std::uint32_t v, halo2::SourcePhysicsContactImage) { return v; }
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
void fill_words(Memory &m, std::uint32_t base, std::uint32_t count, std::mt19937 &rng) {
    for (std::uint32_t k = 0; k < count; ++k) m.put(base + k * 4u, std::uint32_t(rng()));
}
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const std::uint32_t stack = 0x20010800u + (std::uint32_t(rng() % 16u) * 4u);
    fill_words(m, stack - 0x80u, 0x40u, rng);
    m.put(stack, 0x00123456u);
    random_abi(rng, c, stack);
    const std::uint32_t ohdr = 0x20020000u, odata = 0x20021000u;
    const std::uint32_t u0 = 0x20022000u, u1 = 0x20023000u, u2 = 0x20024000u;
    const std::uint32_t tags = 0x20025000u, tdef = 0x20026000u, out = 0x20027000u;
    fill_words(m, u0, 0x100u, rng); fill_words(m, u1, 0x100u, rng); fill_words(m, u2, 0x100u, rng);
    fill_words(m, tags, 0x40u, rng); fill_words(m, tdef, 0x40u, rng); fill_words(m, out, 4u, rng);
    const unsigned shape = n % 6u;
    m.put(stack + 4u, 0x00010001u); // unit 1
    m.put(stack + 8u, (shape == 0u) ? 0u : out);
    m.put(logic::kObjectHeaderArrayPtrAddr, ohdr);
    m.put(ohdr + 0x44u, odata);
    m.put(odata + 1u * 12u + 8u, u0);
    m.put(odata + 2u * 12u + 8u, u1);
    m.put(odata + 3u * 12u + 8u, u2);
    m.put(logic::kTagInstancesPtrAddr, tags);
    m.put(tags + 1u * 16u + 8u, tdef);
    m.put(tdef + 0xbcu, (shape == 5u) ? 0u : (1u << 27u));

    if (shape == 0u || shape == 1u) { // direct weapon found
        m.put(u0 + 0x212u, 0u, 1);
        m.put(u0 + 0x218u, 0x00090009u);
    } else if (shape == 2u) { // no children
        m.put(u0 + 0x212u, 0xffu, 1);
        m.put(u0 + 0x10u, 0xffffffffu);
    } else if (shape == 3u) { // child 2 recurses and finds weapon
        m.put(u0 + 0x212u, 0xffu, 1);
        m.put(u0 + 0x10u, 0x00010002u);
        m.put(u1 + 0x0u, 0x00010001u); m.put(u1 + 0xaau, 1u, 1); m.put(u1 + 0xcu, 0xffffffffu);
        m.put(u1 + 0x212u, 1u, 1); m.put(u1 + 0x21cu, 0x00080008u);
    } else { // children present, none have weapon
        m.put(u0 + 0x212u, 0xffu, 1);
        m.put(u0 + 0x10u, 0x00010002u);
        m.put(u1 + 0x0u, 0x00010001u); m.put(u1 + 0xaau, (shape == 4u) ? 1u : 5u, 1); m.put(u1 + 0xcu, 0x00010003u);
        m.put(u1 + 0x212u, 0xffu, 1); m.put(u1 + 0x10u, 0xffffffffu);
        m.put(u2 + 0x0u, 0x00010001u); m.put(u2 + 0xaau, 0u, 1); m.put(u2 + 0xcu, 0xffffffffu);
        m.put(u2 + 0x212u, 0xffu, 1); m.put(u2 + 0x10u, 0xffffffffu);
    }
    if (n % 29u == 28u) m.drop(logic::kObjectHeaderArrayPtrAddr);
    if (n % 31u == 30u && shape == 1u) m.denied_write = out;
    return c;
}
bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_ce260(v); },
        [](auto &v, std::uint32_t t, std::uint32_t) { if (t == 0xce260u) { if (!native(v)) original::run_ce260(v); } });
}
void reference(WorldState &s) { original::run_ce260(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_AI_OBJECT_CALLBACKS_FIND_UNIT_ACTIVE_WEAPON");
    std::mt19937 rng(0xce260u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, reference, t)) return 1;
    }
    if (!census_mode) check_refusals(author(rng, 0u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
