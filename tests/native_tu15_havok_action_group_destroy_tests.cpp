// Validate native TU1.5 Havok action-group destructor (31F660).
#include "native_tu15_frame_misc_harness.hpp"
#include "physics/native_tu15_havok_action_group_destroy.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_havok_action_group_destroy_detail;

namespace {
constexpr std::uint32_t kFreeFn = 0x390300u;
constexpr std::uint32_t kScratch = 0x10050000u;

void base_dtor_child(WorldState &s) {
    const auto hash = entry_hash(s, 0x325af0u);
    log_call(hash);
    const std::uint32_t prev = r(s.memory, kScratch + 4u, 4);
    w(s.memory, s.observe, 0x325af0u, kScratch + 4u, 4, prev ^ s.gp[1] ^ std::uint32_t(hash));
    std::mt19937_64 random(hash);
    s.gp[0] = std::uint32_t(random());
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 4u;
}

void dispatch_stub(WorldState &s, std::uint32_t target, std::uint32_t, bool) {
    if (target == 0x325af0u) {
        base_dtor_child(s);
        return;
    }
    const auto hash = entry_hash(s, target);
    log_call(hash);
    if (target != kFreeFn) throw std::runtime_error("unexpected dispatch target");
    const std::uint32_t ptr = r(s.memory, s.gp[4] + 4u, 4);
    const std::uint32_t bytes = r(s.memory, s.gp[4] + 8u, 4);
    const std::uint32_t tag = r(s.memory, s.gp[4] + 12u, 4);
    const std::uint32_t acc = r(s.memory, kScratch, 4);
    w(s.memory, s.observe, kFreeFn, kScratch, 4, (acc * 33u) ^ ptr ^ bytes ^ tag ^ s.gp[1] ^ std::uint32_t(hash));
    std::mt19937_64 random(hash);
    s.gp[0] = std::uint32_t(random());
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 16u; // stdcall RET 12
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
static std::uint32_t selected(std::uint32_t p, SourcePhysicsContactImage) { return p; }
static void run_325af0(WorldState &s) { base_dtor_child(s); }
static void dispatch(WorldState &s, std::uint32_t t, std::uint32_t p, bool tail) { dispatch_stub(s, t, p, tail); }
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const unsigned shape = n % 9u;
    const auto stack = 0x20010400u + pick(32u) * 4u;
    for (std::uint32_t at = stack - 0x60u; at < stack + 0x20u; at += 4u)
        m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x31f715u);

    constexpr std::uint32_t fs_mem = 0x10020000u;
    constexpr std::uint32_t self = 0x10021000u;
    constexpr std::uint32_t alloc_obj = 0x10022000u;
    constexpr std::uint32_t alloc_vtbl = 0x10023000u;
    m.put(fs_mem, 0x11223344u ^ std::uint32_t(rng()));
    m.put(0x48c938u, alloc_obj);
    m.put(alloc_obj, alloc_vtbl);
    m.put(alloc_vtbl + 0x14u, kFreeFn);
    m.put(kScratch, 0u);
    m.put(kScratch + 4u, 0u);

    const std::uint32_t bits = shape % 8u;
    m.put(self + 0x20u, 0x30000000u | (std::uint32_t(rng()) & 0xffffu));
    m.put(self + 0x28u, ((bits & 1u) ? 0u : 0x80000000u) | (1u + (std::uint32_t(rng()) & 0x3fu)));
    m.put(self + 0x34u, 0x31000000u | (std::uint32_t(rng()) & 0xffffu));
    m.put(self + 0x3cu, ((bits & 2u) ? 0u : 0x80000000u) | (1u + (std::uint32_t(rng()) & 0x3fu)));
    m.put(self + 0x90u, 0x32000000u | (std::uint32_t(rng()) & 0xffffu));
    m.put(self + 0x98u, ((bits & 4u) ? 0u : 0x80000000u) | (1u + (std::uint32_t(rng()) & 0x3fu)));

    if (shape == 8u) {
        const std::uint32_t drops[]{fs_mem, self, 0x48c938u, alloc_obj};
        m.drop(drops[pick(4u)]);
    }

    random_abi(rng, c, stack);
    c.abi.fs_base = fs_mem;
    c.abi.gp[1] = self;
    return c;
}

bool native(WorldState &s) {
    auto route = [](auto &v, std::uint32_t t, std::uint32_t p) { dispatch_stub(v, t, p, false); };
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_31f660(v); }, route, base_dtor_child);
}
void reference(WorldState &s) { original::run_31f660(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_HAVOK_ACTION_GROUP_DESTROY");
    std::mt19937 rng(0x31f660u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
