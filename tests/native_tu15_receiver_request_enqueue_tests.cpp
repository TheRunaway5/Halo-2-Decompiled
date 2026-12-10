// Validate native TU1.5 receiver transparent render request enqueue (47860)
// against its source body in source_receiver_request_tu15_generated.cpp.
#include "gameplay/units/native_tu15_receiver_request_enqueue.hpp"
#include "native_tu15_frame_misc_harness.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_receiver_request_enqueue_detail;

namespace {
constexpr std::uint32_t pos_base = 0x10000000u;
constexpr std::uint32_t node_base = 0x10010000u;
constexpr std::uint32_t scratch = 0x10020000u;

void dispatch_child(WorldState &s, std::uint32_t target, std::uint32_t site, bool tail) {
    if (tail || target != 0x1e2b0u || site != 0x47868u) {
        throw std::runtime_error("Unexpected 47860 dispatch");
    }
    auto hash = mix(entry_hash(s, target), site);
    log_call(hash);
    w(s.memory, s.observe, site, scratch, 4, std::uint32_t(hash));
    std::mt19937_64 random(hash);
    s.gp[0] = (policy == 1u) ? 0u : node_base;
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 4u; // ret 0
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
static std::uint32_t selected(std::uint32_t p, SourcePhysicsContactImage) { return p; }
static void dispatch(WorldState &s, std::uint32_t target, std::uint32_t site, bool tail) {
    dispatch_child(s, target, site, tail);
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
    const auto stack = 0x20010080u + pick(32u) * 4u;
    std::mt19937_64 fp_rng(rng());
    const auto rand_f = [&](bool spec) {
        return spec ? special_float(fp_rng)
                    : std::bit_cast<std::uint32_t>(float(int(pick(200u)) - 100) * 0.25f);
    };

    for (std::uint32_t at = stack - 0x40u; at < stack + 0x40u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (std::uint32_t at = node_base; at < node_base + 0x80u; at += 4u) m.put(at, std::uint32_t(rng()));
    m.put(scratch, 0u);
    for (std::uint32_t i = 0u; i < 3u; ++i) m.put(pos_base + i * 4u, rand_f(shape == 4u));
    for (std::uint32_t i = 0u; i < 6u; ++i) m.put(0x491e38u + i * 4u, rand_f(shape == 4u || shape == 5u));
    m.put(0x56e198u, 0u, 1);

    std::uint32_t callback_pc = 0x8fdb0u;
    std::uint32_t custom_policy = 0u;
    if (shape == 0u) {
        callback_pc = 0u;
    } else if (shape == 1u) {
        custom_policy = 1u;
        m.put(0x56e198u, 0u, 1);
    } else if (shape == 2u) {
        custom_policy = 1u;
        m.put(0x56e198u, 1u, 1);
    } else if (shape == 7u) {
        const std::uint32_t targets[]{pos_base, 0x491e38u, node_base};
        m.drop(targets[pick(3u)]);
    }

    m.put(stack + 0x0u, 0x47800u + pick(0x100u));
    m.put(stack + 0x4u, std::uint32_t(rng()));
    m.put(stack + 0x8u, std::uint32_t(rng()));
    random_abi(rng, c, stack);
    c.abi.gp[6] = pos_base;    // ESI
    c.abi.gp[7] = callback_pc; // EDI
    c.policy = custom_policy;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_47860(v); }, dispatch_child);
}
void reference(WorldState &s) { original::run_47860(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_RECEIVER_REQUEST_ENQUEUE");
    std::mt19937 rng(0x47860u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, reference, t)) return 1;
    }
    if (!census_mode) check_refusals(author(rng, 3u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
