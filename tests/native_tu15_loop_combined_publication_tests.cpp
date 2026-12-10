// Validate native TU1.5 looping sound combined speaker gains publication (2216D0)
// against its source body in source_loop_combined_publication_tu15_generated.cpp.
#include "native_tu15_frame_misc_harness.hpp"
#include "audio/native_tu15_loop_combined_publication.hpp"
#include <bit>

using namespace frame_misc_harness;
namespace owner = halo2::native_loop_combined_publication_detail;

namespace {
constexpr std::uint32_t scratch = 0x10030000u;

std::uint32_t fbits(float v) { return std::bit_cast<std::uint32_t>(v); }

void db_child(WorldState &s) {
    const auto hash = entry_hash(s, 0x220200u);
    log_call(hash);
    w(s.memory, s.observe, 0x220200u, scratch, 4, std::uint32_t(hash));
    std::mt19937_64 random(hash);
    s.gp[0] = fbits(-1.5f);
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 4u;
}

void comb_child(WorldState &s) {
    const auto hash = entry_hash(s, 0x127cf0u);
    log_call(hash);
    w(s.memory, s.observe, 0x127cf0u, scratch, 4, std::uint32_t(hash));
    std::mt19937_64 random(hash);
    s.gp[0] = (hash & 1u) ? special_float(random) : fbits(-4.25f);
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 12u; // ret 8
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
static std::uint32_t sign_extend(std::uint32_t x, unsigned n) {
    if (n == 1) return std::uint32_t(std::int32_t(std::bit_cast<std::int8_t>(std::uint8_t(x))));
    if (n == 2) return std::uint32_t(std::int32_t(std::bit_cast<std::int16_t>(std::uint16_t(x))));
    throw std::runtime_error("Unverified sign-extension width");
}
static void run_220200(WorldState &s) { db_child(s); }
static void run_127cf0(WorldState &s) { comb_child(s); }
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const unsigned shape = n % 8u;
    const auto stack = 0x20010400u + pick(32u) * 4u;
    for (std::uint32_t at = stack - 0x40u; at < stack + 0x40u; at += 4u)
        m.put(at, std::uint32_t(rng()));
    m.put(stack + 0u, 0x221800u);
    m.put(scratch, 0u);

    const std::uint32_t arr = 0x10010000u;
    const std::uint32_t data = 0x10011000u;
    const std::uint32_t tags = 0x10012000u;
    const std::uint32_t out_pkt = 0x10013000u;
    const std::uint32_t dsize = 0xe0u;
    const std::uint32_t idx = pick(4u);
    const std::uint16_t salt = static_cast<std::uint16_t>(0x1001u + pick(0x5000u));
    const std::uint32_t entry = data + idx * dsize;
    const std::uint32_t tag_idx = 1u + pick(6u);

    m.put(0x50ebe8u, arr);
    m.put(arr + 0x24u, dsize);
    m.put(arr + 0x38u, 6u);
    m.put(arr + 0x44u, data);

    m.put(entry + 0x00u, salt, 2);
    m.put(entry + 0x04u, 0x00000123u);
    m.put(entry + 0x08u, 0x00006123u);
    m.put(entry + 0x10u, fbits(0.8f));
    m.put(entry + 0x14u, (shape == 6u) ? fbits(-0.0f) : fbits(-2.0f));
    for (std::uint32_t ch = 0u; ch < 4u; ++ch) {
        m.put(entry + 0xc4u + ch * 4u, fbits(-float(ch) * 3.0f));
    }

    m.put(0x4f0414u, tags);
    m.put(tags + tag_idx * 16u + 8u, 0x10014000u);

    for (std::uint32_t off = 0u; off < 0x40u; off += 4u)
        m.put(out_pkt + off, std::uint32_t(rng()));

    std::uint32_t datum = (std::uint32_t(salt) << 16) | idx;

    switch (shape) {
    case 0: // invalid_datum_arg
        datum = 0xffffffffu;
        break;
    case 1: // index_out_of_range
        datum = (std::uint32_t(salt) << 16) | 8u;
        break;
    case 2: // salt_zero
        m.put(entry + 0x00u, 0u, 2);
        break;
    case 3: // salt_mismatch
        m.put(entry + 0x00u, static_cast<std::uint16_t>(salt ^ 1u), 2);
        break;
    case 4: // ready_mask_mismatch
        m.put(entry + 0x08u, 0x00000123u);
        break;
    case 5:
    case 6: // published_gains
        break;
    default: // fault injection
        {
            const std::uint32_t drops[]{0x50ebe8u, arr, data, 0x4f0414u, out_pkt};
            m.drop(drops[pick(5u)]);
        }
        break;
    }

    m.put(stack + 4u, datum);
    m.put(stack + 8u, (0xabcd0000u) | tag_idx);
    m.put(stack + 12u, 0u);
    m.put(stack + 16u, out_pkt);

    random_abi(rng, c, stack);
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_2216d0(v); }, db_child, comb_child);
}
void reference(WorldState &s) { original::run_2216d0(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_LOOP_COMBINED_PUBLICATION");
    std::mt19937 rng(0x2216d0u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, reference, t)) return 1;
    }
    if (!census_mode) check_refusals(author(rng, 5u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
