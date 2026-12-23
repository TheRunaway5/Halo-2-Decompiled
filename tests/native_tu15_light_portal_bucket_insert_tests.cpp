// Validate native TU1.5 portal cluster hash bucket insert (176990).
#include "native_tu15_frame_misc_harness.hpp"
#include "pstencil/native_tu15_light_portal_bucket_insert.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_light_portal_bucket_insert_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };

    const std::uint32_t stack = 0x20010800u + pick(16u) * 4u;
    for (std::uint32_t at = stack - 0x40u; at < stack + 0x40u; at += 4u) m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x176a00u);

    const std::uint32_t table = 0x10010000u;
    for (std::uint32_t at = table; at < table + 0x640u; at += 4u) m.put(at, std::uint32_t(rng()));

    const std::uint16_t bucket = std::uint16_t(pick(256u));
    const std::uint16_t item = std::uint16_t(pick(256u));
    const std::uint32_t word_addr = table + (bucket >> 5u) * 4u;
    const std::uint32_t bit = 1u << (bucket & 31u);
    std::uint32_t word = r(m, word_addr, 4);
    if ((n % 2u) == 0u) word &= ~bit;
    else word |= bit;
    m.put(word_addr, word);

    random_abi(rng, c, stack);
    c.abi.gp[0] = (c.abi.gp[0] & 0xffff0000u) | bucket;
    c.abi.gp[2] = table;
    c.abi.gp[6] = (c.abi.gp[6] & 0xffff0000u) | item;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_176990(v); });
}
void reference(WorldState &s) { original::run_176990(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_LIGHT_PORTAL_BUCKET_INSERT");
    std::mt19937 rng(0x176990u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, reference, t)) return 1;
    }
    auto fc = author(rng, 0u);
    fc.memory.drop(0x10010000u + ((fc.abi.gp[0] & 0xffffu) >> 5u) * 4u);
    if (!compare(cases, fc, native, reference, t)) return 1;
    if (!census_mode) check_refusals(author(rng, 0u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
