// Validate native TU1.5 CRC32 buffer checksum updater (166A80) against
// its source bodies across 10 units (both direct run_166ae0 and dispatched 0x166AE0).
#include "native_tu15_frame_misc_harness.hpp"
#include "rendering/renderer/native_tu15_crc32_update.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_crc32_update_detail;

namespace {
constexpr std::uint32_t buf_base = 0x10010000u;
constexpr std::uint32_t crc_slot = 0x10020000u;
constexpr std::uint32_t scratch = 0x10030000u;

void init_table_child(WorldState &s) {
    const auto hash = entry_hash(s, 0x166ae0u);
    log_call(hash);
    const std::uint32_t dst = s.gp[2];
    for (std::uint32_t i = 0u; i < 256u; ++i) {
        std::uint32_t v = i;
        for (int b = 0; b < 8; ++b) v = (v & 1u) ? ((v >> 1u) ^ 0xedb88320u) : (v >> 1u);
        w(s.memory, s.observe, 0x166b09u, dst + i * 4u, 4, v);
    }
    w(s.memory, s.observe, 0x166ae0u, scratch, 4, std::uint32_t(hash));
    std::mt19937_64 random(hash);
    s.gp[0] = std::uint32_t(random());
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = dst + 0x400u;
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 4u; // ret 0
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
static std::uint32_t selected(std::uint32_t p, SourcePhysicsContactImage) { return p; }
static void run_166ae0(WorldState &s) { init_table_child(s); }
static void dispatch(WorldState &s, std::uint32_t target, std::uint32_t site, bool tail) {
    if (target == 0x166ae0u) { init_table_child(s); return; }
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
    const unsigned shape = n % 8u;
    const auto stack = 0x20010200u + pick(32u) * 4u;
    for (std::uint32_t at = stack - 0x40u; at < stack + 0x40u; at += 4u)
        m.put(at, std::uint32_t(rng()));
    m.put(stack + 0u, 0x12873u);
    m.put(stack + 4u, crc_slot);
    m.put(crc_slot, std::uint32_t(rng()));
    m.put(scratch, 0u);

    for (std::uint32_t i = 0u; i < 256u; ++i) {
        std::uint32_t v = i;
        for (int b = 0; b < 8; ++b) v = (v & 1u) ? ((v >> 1u) ^ 0xedb88320u) : (v >> 1u);
        m.put(0x56e258u + i * 4u, v);
    }
    const std::uint32_t buf = buf_base + pick(8u) * 0x40u;
    for (std::uint32_t i = 0u; i < 32u; ++i) m.put(buf + i, rng() & 0xffu, 1);

    std::uint8_t inited = 1u;
    std::uint32_t len = 1u + pick(16u);
    switch (shape) {
    case 0: // init_table_and_hash
        inited = 0u;
        len = 1u + pick(12u);
        break;
    case 1: // init_table_empty
        inited = 0u;
        len = (n & 16u) ? 0u : 0xfffffffcu; // test negative signed len too!
        break;
    case 2: // cached_table_empty (0 or negative)
        inited = 1u;
        len = (n & 16u) ? 0u : 0x80000001u;
        break;
    case 3:
    case 4:
    case 5:
    case 6: // cached_table_and_hash
        inited = static_cast<std::uint8_t>(1u + pick(7u));
        len = 1u + pick(24u);
        break;
    default: // fault injection
        inited = 1u;
        len = 4u;
        {
            const std::uint32_t drops[]{0x56e225u, crc_slot, buf + 2u};
            m.drop(drops[pick(3u)]);
        }
        break;
    }

    m.put(0x56e225u, inited, 1);
    random_abi(rng, c, stack);
    c.abi.gp[0] = buf;
    c.abi.gp[7] = len;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_166a80(v); }, init_table_child);
}
void reference(WorldState &s) { original::run_166a80(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_CRC32_UPDATE");
    std::mt19937 rng(0x166a80u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
