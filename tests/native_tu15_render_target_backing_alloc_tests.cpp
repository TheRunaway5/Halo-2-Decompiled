// Validate native TU1.5 render target backing store allocator (1DAF0) against
// its source body in source_renderer_target_storage_tu15_generated.cpp.
#include "native_tu15_frame_misc_harness.hpp"
#include "rendering/renderer/native_tu15_render_target_backing_alloc.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_render_target_backing_alloc_detail;

namespace {
constexpr std::uint32_t scratch = 0x10030000u;

void stub_stdcall(WorldState &s, std::uint32_t target, std::uint32_t pop_bytes) {
    const auto hash = entry_hash(s, target);
    log_call(hash);
    w(s.memory, s.observe, target, scratch, 4, std::uint32_t(hash));
    std::mt19937_64 random(hash);
    s.gp[0] = std::uint32_t(random());
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 4u + pop_bytes;
}
void protect_child(WorldState &s) { stub_stdcall(s, 0x2db4cau, 12u); }
void config_child(WorldState &s) { stub_stdcall(s, 0x1df00u, 28u); }
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
static std::uint32_t selected(std::uint32_t p, SourcePhysicsContactImage) { return p; }
static void run_2db4ca(WorldState &s) { protect_child(s); }
static void run_1df00(WorldState &s) { config_child(s); }
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const unsigned shape = n % 5u;
    const auto stack = 0x20010400u + pick(32u) * 4u;
    for (std::uint32_t at = stack - 0x40u; at < stack + 0x40u; at += 4u)
        m.put(at, std::uint32_t(rng()));
    m.put(stack + 0u, 0x1db80u);
    m.put(scratch, 0u);

    const std::uint32_t heap_idx = pick(4u);
    m.put(0x4f2cf0u, heap_idx);
    const std::uint32_t width = (shape == 2u) ? 32u : 64u;
    const std::uint32_t height = (shape == 2u) ? 10u : 64u;
    const std::uint32_t alloc_bytes = 64u * 64u * 4u; // 0x4000 for shape 1 (width=64, height=64)

    switch (shape) {
    case 0: // heap_exhausted
        m.put(0x4f2d10u + heap_idx * 4u, 0x02002000u);
        m.put(0x4f2cfcu + heap_idx * 4u, 0x02000000u);
        break;
    case 1: // allocated_zero_addr (new_top == 0, floor <= 0)
        m.put(0x4f2d10u + heap_idx * 4u, alloc_bytes);
        m.put(0x4f2cfcu + heap_idx * 4u, 0u);
        break;
    case 2: // allocated_and_protected
    case 3:
        m.put(0x4f2d10u + heap_idx * 4u, 0x03000000u + pick(16u) * 0x1000u);
        m.put(0x4f2cfcu + heap_idx * 4u, 0x01000000u);
        break;
    default: // fault injection
        m.put(0x4f2d10u + heap_idx * 4u, 0x03000000u);
        m.put(0x4f2cfcu + heap_idx * 4u, 0x01000000u);
        {
            const std::uint32_t drops[]{0x4f2cf0u, 0x4f2d10u + heap_idx * 4u, 0x4f2cfcu + heap_idx * 4u};
            m.drop(drops[pick(3u)]);
        }
        break;
    }

    m.put(stack + 4u, pick(0x1cu));  // slot_index
    m.put(stack + 8u, width);        // width
    m.put(stack + 12u, pick(2u));    // linear_flag
    m.put(stack + 16u, pick(2u));    // fmt_flag

    random_abi(rng, c, stack);
    c.abi.gp[3] = height;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_1daf0(v); },
        protect_child, config_child);
}
void reference(WorldState &s) { original::run_1daf0(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_RENDER_TARGET_BACKING_ALLOC");
    std::mt19937 rng(0x1daf0u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
