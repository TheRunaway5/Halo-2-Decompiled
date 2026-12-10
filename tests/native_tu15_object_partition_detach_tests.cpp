// Validate native TU1.5 object partition detach and cleanup sweep (C3750)
// against its source body in physics_live_support. Covers empty/negative array
// counts, sparse bitsets across multi-word boundaries, owner match/mismatch,
// unlink flag on/off, linked flag on/off (with 1D30F0 call & bit-3 clear),
// cleanup flag on/off (with required C4D30 call), multi-match loops, and faults.
#include "native_tu15_frame_misc_harness.hpp"
#include "physics/runtime/native_tu15_object_partition_detach.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_object_partition_detach_detail;

namespace {
constexpr std::uint32_t array_mem = 0x10100000u;
constexpr std::uint32_t bits_mem = 0x10110000u;
constexpr std::uint32_t data_mem = 0x10120000u;
constexpr std::uint32_t scratch_mem = 0x10180000u;

void stub_child(WorldState &s, std::uint32_t target, unsigned arg_count) {
    std::uint64_t ch = entry_hash(s, target);
    for (unsigned k = 1u; k <= arg_count; ++k)
        ch = mix(ch, r(s.memory, s.gp[4] + k * 4u, 4));
    log_call(ch);
    std::mt19937_64 rng(ch);
    w(s.memory, s.observe, target + 4u, scratch_mem + std::uint32_t(rng() % 32u) * 4u, 4, std::uint32_t(rng()));
    s.gp[0] = std::uint32_t(rng());
    s.gp[1] = std::uint32_t(rng());
    s.gp[2] = std::uint32_t(rng());
    s.flags.load(std::uint32_t(rng()) & 0x8d5u);
    s.pop();
    s.gp[4] += arg_count * 4u;
}

const SourcePhysicsContactRuntimeServices::RequiredOwner required_handler =
    [](SourcePhysicsContactMemory &m, const SourcePhysicsContactRuntimeCall &call,
       SourcePhysicsContactRuntimeAbi &a, const SourcePhysicsContactRecordObserver &o) {
        if (call.target != 0xc4d30u) throw std::runtime_error("Unexpected required target");
        SourcePhysicsWorldRuntimeServices none;
        WorldState s{m, o, none, SourcePhysicsContactImage::TitleUpdate15};
        s.load(a);
        stub_child(s, call.target, 1u);
        a = s.save();
    };
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
static std::uint32_t selected(std::uint32_t p, SourcePhysicsContactImage) { return p; }
static void run_1d30f0(WorldState &s) { stub_child(s, 0x1d30f0u, 2u); }
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned index) {
    Case c;
    auto &m = c.memory;
    const auto shape = index % 12u;
    const auto stack = 0x20020000u + std::uint32_t(rng() % 16u) * 4u;

    for (auto at = stack - 0x80u; at < stack + 0x40u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = array_mem; at < array_mem + 0x60u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = bits_mem; at < bits_mem + 0x20u; at += 4u) m.put(at, 0u);
    for (auto at = data_mem; at < data_mem + 0x110u * 40u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = scratch_mem; at < scratch_mem + 0x100u; at += 4u) m.put(at, std::uint32_t(rng()));

    m.put(0x4ecbdcu, array_mem);
    m.put(array_mem + 0x24u, 0x110u);
    m.put(array_mem + 0x44u, data_mem);
    m.put(array_mem + 0x48u, bits_mem);

    const std::uint32_t target_owner = 0x12340000u | (rng() & 0xffu);
    std::uint32_t count = 36u;
    std::uint32_t unlink_flag = rng() % 2u;
    std::uint32_t cleanup_flag = rng() % 2u;

    if (shape == 0u) {
        count = 0u;
    } else if (shape == 1u) {
        count = 0xfffffffcu; // negative count -> immediate past_limit
    } else if (shape == 2u) {
        count = 10u; // all active bits zero -> bits_exhausted
    } else if (shape == 3u) {
        // Multi-word bitset (word 0 and word 1, idx 0, 5, 33, 35) with mixed owners and flags
        count = 36u;
        m.put(bits_mem + 0u, (1u << 0u) | (1u << 5u));
        m.put(bits_mem + 4u, (1u << 1u) | (1u << 3u)); // indices 33 and 35
        unlink_flag = 1u;
        cleanup_flag = 1u;
        for (std::uint32_t slot : {0u, 5u, 33u, 35u}) {
            const std::uint32_t rec = data_mem + slot * 0x110u;
            m.put(rec + 0x00u, 0x8000u + slot, 2); // negative int16 salt to test sign-extension
            m.put(rec + 0x02u, (slot == 5u) ? 0x00u : 0x0au, 1); // bit 1 + bit 3
            m.put(rec + 0x58u, (slot == 0u) ? (target_owner ^ 1u) : target_owner);
        }
    } else if (shape == 4u) {
        count = 8u;
        m.put(bits_mem + 0u, (1u << 2u) | (1u << 6u));
        unlink_flag = 0u;
        cleanup_flag = 0u;
        for (std::uint32_t slot : {2u, 6u}) {
            const std::uint32_t rec = data_mem + slot * 0x110u;
            m.put(rec + 0x02u, 0x0fu, 1);
            m.put(rec + 0x58u, target_owner);
        }
    } else {
        count = 1u + (rng() % 38u);
        std::uint32_t w0 = 0u, w1 = 0u;
        for (std::uint32_t slot = 0u; slot < count; ++slot) {
            if (rng() % 4u == 0u) {
                if (slot < 32u) w0 |= (1u << slot);
                else w1 |= (1u << (slot - 32u));
                const std::uint32_t rec = data_mem + slot * 0x110u;
                m.put(rec + 0x02u, std::uint32_t(rng() & 0xffu), 1);
                m.put(rec + 0x58u, (rng() % 2u) ? target_owner : std::uint32_t(rng()));
            }
        }
        m.put(bits_mem + 0u, w0);
        m.put(bits_mem + 4u, w1);
    }

    m.put(array_mem + 0x38u, count);

    // Caller frame: [ret_addr, arg0=target_owner, arg1=unlink_flag, arg2=cleanup_flag]
    m.put(stack + 0u, 0x11112222u);
    m.put(stack + 4u, target_owner);
    m.put(stack + 8u, (std::uint32_t(rng()) & 0xffffff00u) | (unlink_flag & 0xffu));
    m.put(stack + 12u, (std::uint32_t(rng()) & 0xffffff00u) | (cleanup_flag & 0xffu));

    if (index % 17u == 0u) {
        const unsigned drop = (index / 17u) % 4u;
        if (drop == 0u) m.drop(0x4ecbdcu);
        else if (drop == 1u) m.drop(array_mem + 0x38u);
        else if (drop == 2u) m.drop(bits_mem);
        else m.drop(data_mem + 0x58u);
    }

    random_abi(rng, c, stack);
    return c;
}

void reference(WorldState &s) { original::run_c3750(s); }

bool native(WorldState &s) {
    return owner::bridge(s,
        [](auto &v) { original::native_frame_misc_reference_c3750(v); },
        [](auto &v) { original::run_1d30f0(v); },
        [](auto &v) { v.required(0xc3810u, 0xc4d30u, false); });
}
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_OBJECT_PARTITION_DETACH");
    std::mt19937 rng(0xc3750u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        const auto c = author(rng, n);
        if (!compare(n, c, native, reference, t, false, required_handler)) return 1;
    }
    if (!census_mode) check_refusals(author(rng, 3u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
