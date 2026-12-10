// Validate native TU1.5 sound allocator memory block registration (38A603)
// against its source body in source_sound_hardware_storage_tu15_generated.cpp.
#include "audio/native_tu15_sound_allocator_add_block.hpp"
#include "native_tu15_frame_misc_harness.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_sound_allocator_add_block_detail;

namespace {
constexpr std::uint32_t alloc_base = 0x10010000u;
constexpr std::uint32_t tail_base = 0x10020000u;
constexpr std::uint32_t block_base = 0x10030000u;
constexpr std::uint32_t existing_largest = 0x10040000u;
constexpr std::uint32_t total_counter = 0x10050000u;
constexpr std::uint32_t scratch = 0x10060000u;

void stub_call(WorldState &s, std::uint32_t tag, std::uint32_t cleanup, bool keep_node_in_eax) {
    const auto hash = entry_hash(s, tag);
    log_call(hash);
    const std::uint32_t node = keep_node_in_eax ? r(s.memory, s.gp[4] + 4u, 4) : 0u;
    const std::uint32_t sz = keep_node_in_eax ? r(s.memory, s.gp[4] + 8u, 4) : 0u;
    if (keep_node_in_eax) {
        w(s.memory, s.observe, tag, node + 8u, 4, sz);
    }
    w(s.memory, s.observe, tag, scratch, 4, std::uint32_t(hash));
    std::mt19937_64 random(hash);
    s.gp[0] = keep_node_in_eax ? node : std::uint32_t(random());
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 4u + cleanup;
}

void raise_child(WorldState &s) { stub_call(s, 0x383d70u, 0u, false); }
void link_child(WorldState &s) { stub_call(s, 0x38a313u, 12u, true); }
void lower_child(WorldState &s) { stub_call(s, 0x383d92u, 0u, false); }
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
static std::uint32_t selected(std::uint32_t p, SourcePhysicsContactImage) { return p; }
static void run_383d70(WorldState &s) { raise_child(s); }
static void run_38a313(WorldState &s) { link_child(s); }
static void run_383d92(WorldState &s) { lower_child(s); }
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
    for (std::uint32_t at = stack - 0x60u; at < stack + 0x40u; at += 4u)
        m.put(at, std::uint32_t(rng()));
    m.put(stack + 0u, 0x38eaf2u);
    m.put(scratch, 0u);

    const std::uint32_t alloc = alloc_base + pick(4u) * 0x40u;
    const std::uint32_t blk = block_base + pick(4u) * 0x200u;
    const std::uint32_t off = 0x10u + pick(4u) * 0x10u;

    for (std::uint32_t i = 0u; i < 0x40u; i += 4u) {
        m.put(alloc + i, std::uint32_t(rng()));
        m.put(tail_base + i, std::uint32_t(rng()));
        m.put(blk + off + i, std::uint32_t(rng()));
        m.put(existing_largest + i, std::uint32_t(rng()));
    }
    m.put(alloc + 0x0cu, tail_base);
    m.put(0x391350u, total_counter);
    m.put(total_counter, std::uint32_t(rng()));

    std::uint32_t total = off + 0x100u;
    std::uint32_t largest = 0u;
    switch (shape) {
    case 0: // block_too_small (usable <= 0x5c)
    case 1:
        total = off + pick(0x5du);
        break;
    case 2: // added_as_first_largest
    case 3:
        total = off + 0x60u + pick(0x400u);
        largest = 0u;
        break;
    case 4: // added_replaced_largest
        total = off + 0x200u + pick(0x200u);
        largest = existing_largest;
        m.put(existing_largest + 8u, 0x80u);
        break;
    case 5: // added_kept_existing_largest
    case 6:
        total = off + 0x60u + pick(0x80u);
        largest = existing_largest;
        m.put(existing_largest + 8u, 0x1000u);
        break;
    default: // fault injection
        total = off + 0x200u;
        largest = existing_largest;
        m.put(existing_largest + 8u, 0x80u);
        {
            const std::uint32_t drops[]{alloc + 0x0cu, alloc + 0x18u, 0x391350u, total_counter};
            m.drop(drops[pick(4u)]);
        }
        break;
    }

    m.put(alloc + 0x18u, largest);
    m.put(stack + 4u, blk);
    m.put(stack + 8u, total);
    m.put(stack + 12u, off);

    random_abi(rng, c, stack);
    c.abi.gp[1] = alloc;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_38a603(v); },
        raise_child, link_child, lower_child);
}
void reference(WorldState &s) { original::run_38a603(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_SOUND_ALLOCATOR_ADD_BLOCK");
    std::mt19937 rng(0x38a603u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
