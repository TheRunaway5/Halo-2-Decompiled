// Validate native TU1.5 Havok binary-action base destructor (325AF0).
#include "native_tu15_frame_misc_harness.hpp"
#include "physics/native_tu15_havok_binary_action_destroy.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_havok_binary_action_destroy_detail;

namespace {
constexpr std::uint32_t kDeleteFn = 0x390350u;
constexpr std::uint32_t kScratch = 0x10050000u;

void detach_child(WorldState &s) {
    const auto hash = entry_hash(s, 0x315d10u);
    log_call(hash);
    const std::uint32_t act = r(s.memory, s.gp[4] + 4u, 4);
    const std::uint32_t acc = r(s.memory, kScratch, 4);
    w(s.memory, s.observe, 0x315d10u, kScratch, 4, acc ^ act ^ s.gp[1] ^ std::uint32_t(hash));
    std::mt19937_64 random(hash);
    s.gp[0] = std::uint32_t(random());
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 8u; // stdcall RET 4
}

void keepalive_child(WorldState &s) {
    const auto hash = entry_hash(s, 0x283450u);
    log_call(hash);
    const std::uint32_t body = r(s.memory, s.gp[4] + 4u, 4);
    const std::uint32_t keep = r(s.memory, body + 0x10u, 1);
    std::mt19937_64 random(hash);
    s.gp[0] = (std::uint32_t(random()) & 0xffffff00u) | (keep & 0xffu);
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 4u; // cdecl: caller cleans arg
}

void dispatch_stub(WorldState &s, std::uint32_t target, std::uint32_t, bool) {
    const auto hash = entry_hash(s, target);
    log_call(hash);
    std::mt19937_64 random(hash);
    if (target == kDeleteFn) {
        const std::uint32_t flg = r(s.memory, s.gp[4] + 4u, 4);
        const std::uint32_t acc = r(s.memory, kScratch + 4u, 4);
        w(s.memory, s.observe, kDeleteFn, kScratch + 4u, 4, acc ^ s.gp[1] ^ flg ^ std::uint32_t(hash));
        s.gp[0] = std::uint32_t(random());
        s.gp[1] = std::uint32_t(random());
        s.gp[2] = std::uint32_t(random());
        s.flags.load(std::uint32_t(random()) & 0x8d5u);
        s.gp[4] += 8u; // stdcall RET 4
        return;
    }
    if (target == 0xb4150u) {
        w(s.memory, s.observe, 0xb4150u, kScratch + 8u, 4, s.gp[1] ^ std::uint32_t(hash));
        s.gp[0] = std::uint32_t(random());
        s.gp[1] = std::uint32_t(random());
        s.gp[2] = std::uint32_t(random());
        s.flags.load(std::uint32_t(random()) & 0x8d5u);
        s.gp[4] += 4u;
        return;
    }
    throw std::runtime_error("unexpected dispatch target");
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
static std::uint32_t selected(std::uint32_t p, SourcePhysicsContactImage) { return p; }
static void run_315d10(WorldState &s) { detach_child(s); }
static void run_283450(WorldState &s) { keepalive_child(s); }
static void dispatch(WorldState &s, std::uint32_t t, std::uint32_t p, bool tail) { dispatch_stub(s, t, p, tail); }
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const auto stack = 0x20010400u + pick(32u) * 4u;
    for (std::uint32_t at = stack - 0x60u; at < stack + 0x20u; at += 4u)
        m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x325bbbu);

    constexpr std::uint32_t fs_mem = 0x10020000u;
    constexpr std::uint32_t self = 0x10021000u;
    constexpr std::uint32_t body_a = 0x10022000u;
    constexpr std::uint32_t body_b = 0x10023000u;
    constexpr std::uint32_t vtbl = 0x10024000u;
    m.put(fs_mem, 0x55667788u ^ std::uint32_t(rng()));
    m.put(vtbl, kDeleteFn);
    m.put(body_a, vtbl);
    m.put(body_b, vtbl);
    m.put(kScratch, 0u);
    m.put(kScratch + 4u, 0u);
    m.put(kScratch + 8u, 0u);

    const std::uint32_t mode_a = n % 4u;
    const std::uint32_t mode_b = (n / 4u) % 4u;
    m.put(self + 0x00u, 0u);
    m.put(self + 0x08u, 0u);
    m.put(self + 0x0cu, (mode_a == 0u) ? 0u : body_a);
    m.put(self + 0x10u, (mode_b == 0u) ? 0u : body_b);
    m.put(body_a + 0x06u, (mode_a == 1u) ? 2u : 1u, 2);
    m.put(body_a + 0x10u, (mode_a == 2u) ? 1u : 0u, 1);
    m.put(body_b + 0x06u, (mode_b == 1u) ? 3u : 1u, 2);
    m.put(body_b + 0x10u, (mode_b == 2u) ? 1u : 0u, 1);

    if (n % 17u == 16u) {
        const std::uint32_t drops[]{fs_mem, self, body_a, body_b};
        m.drop(drops[pick(4u)]);
    }

    random_abi(rng, c, stack);
    c.abi.fs_base = fs_mem;
    c.abi.gp[1] = self;
    return c;
}

bool native(WorldState &s) {
    auto route = [](auto &v, std::uint32_t t, std::uint32_t p) { dispatch_stub(v, t, p, false); };
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_325af0(v); },
        route, detach_child, keepalive_child);
}
void reference(WorldState &s) { original::run_325af0(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_HAVOK_BINARY_ACTION_DESTROY");
    std::mt19937 rng(0x325af0u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, reference, t)) return 1;
    }
    if (!census_mode) check_refusals(author(rng, 15u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
