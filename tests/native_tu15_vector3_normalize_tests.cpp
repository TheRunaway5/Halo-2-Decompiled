// Validate native TU1.5 3D vector normalization (4EFA0) against both unit
// copies (source_effect_particle_frame and source_combat_action). Exercises
// zero/-zero vectors, regular vectors, subnormals, NaNs/infinities, stack
// aliasing, x87 stack fullness (depth 7 and 8), and memory faults.
#include "native_tu15_frame_misc_harness.hpp"
#include "native_tu15_particle_birth_observer_fixture.hpp"
#include "rendering/effects/native_tu15_vector3_normalize.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_vector3_normalize_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
std::uint32_t selected(std::uint32_t p, SourcePhysicsContactImage) { return p; }

std::uint32_t native_single_spill(long double value, std::uint16_t &status) {
    std::uint32_t result;
    std::uint16_t actual;
    asm volatile("fldt %2\n\tfstps %0\n\tfnstsw %1"
        : "=m"(result), "=m"(actual) : "m"(value) : "st");
    status = (status & ~0x200u) | (actual & 0x200u);
    return result;
}

#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
constexpr std::uint32_t vector_base = 0x10001020u;

Case author(std::mt19937 &rng, unsigned index) {
    Case c;
    auto &m = c.memory;
    const auto shape = index % 16u;
    const auto stack = 0x20020000u + std::uint32_t(rng() % 16u) * 4u;
    for (auto at = stack - 0x40u; at < stack + 0x20u; at += 4u)
        m.put(at, std::uint32_t(rng()));

    std::uint32_t vec = vector_base + std::uint32_t(rng() % 8u) * 4u;
    if (shape == 9u) vec = stack - 4u; // aliases the spilled squared-length slot!
    if (shape == 10u) vec = stack - 8u;
    if (shape == 11u) vec = 0x10001ff8u; // straddles page boundary

    std::mt19937_64 fp_rng(rng());
    if (shape == 0u) {
        m.put(vec, 0u);
        m.put(vec + 4u, 0u);
        m.put(vec + 8u, 0u);
    } else if (shape == 1u) {
        m.put(vec, 0x80000000u);
        m.put(vec + 4u, 0x80000000u);
        m.put(vec + 8u, 0u);
    } else if (shape == 2u) {
        m.put(vec, 0x7fc12345u);
        m.put(vec + 4u, 0xffc00019u);
        m.put(vec + 8u, u(1.0f));
    } else if (shape == 3u) {
        m.put(vec, u(1.0f));
        m.put(vec + 4u, 0x7fc04321u);
        m.put(vec + 8u, 0xffc00077u);
    } else if (shape == 4u || shape == 5u) {
        for (unsigned k = 0; k < 3u; ++k)
            m.put(vec + 4u * k, special_float(fp_rng));
    } else {
        for (unsigned k = 0; k < 3u; ++k)
            m.put(vec + 4u * k, u(float(int(rng() % 201u) - 100) * 0.25f));
    }

    m.put(0x46a0e8u, 0u);
    m.put(0x46a0d0u, u(1.0f));
    m.put(stack, 0x04e000u + std::uint32_t(rng() % 0x100u));
    random_abi(rng, c, stack);
    c.abi.gp[1] = vec;

    if (shape == 11u) m.drop(vec + 8u);
    else if (shape == 12u) m.drop(vec);
    else if (shape == 13u) m.drop(0x46a0e8u);
    else if (shape == 14u) m.drop(0x46a0d0u);
    else if (shape == 15u) c.abi.x87_depth = (rng() % 2u) ? 7u : 8u;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s,
        [](auto &v) { original::native_frame_misc_reference_4efa0(v); },
        original::native_single_spill);
}

void reference(WorldState &s) { original::run_4efa0(s); }

// The weapon birth collector is borrowed for this call only. Neither the
// three vector lanes nor the stack slot is a presentation color.
void compare_birth(Case c) {
    auto checked = c.memory.clone();
    const Result expected = execute(checked, c, false, native, reference);
    BirthObserverFixture birth;
    SourcePhysicsWorldRuntimeServices services;
    services.instruction = [](std::uint32_t) { throw std::runtime_error("Translated birth normalization"); };
    std::uint32_t cursor{};
    auto& policy = services.instruction_cursor;
    policy.position = &cursor;
    policy.service_sites = halo2::native_census_detail::service_sites;
    policy.callback_type = &services.instruction.target_type();
    policy.executor = std::this_thread::get_id();
    policy.literal_service_sites = true;
    WorldState state{c.memory, birth.collector.observer(), services, SourcePhysicsContactImage::TitleUpdate15};
    std::uint16_t control;
    asm volatile("fnstcw %0":"=m"(control));
    state.load(c.abi);
    const auto saved = _mm_getcsr();
    _mm_setcsr(c.mxcsr);
    bool admitted{};
    std::string fault;
    try { admitted = native(state); }
    catch (const std::exception& error) { fault = error.what(); }
    const auto flags = _mm_getcsr();
    const auto output = state.save();
    asm volatile("fnclex\n\tfldcw %0"::"m"(control));
    _mm_setcsr(saved);
    if ((!admitted && fault.empty()) || fault != expected.fault || flags != expected.mxcsr ||
        cursor != expected.cursor || !checked.same(c.memory) || birth.presentation.colors_observed ||
        !same_abi(output, expected.abi))
        throw std::runtime_error("Weapon birth normalization differs from TU1.5");
}
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_VECTOR3_NORMALIZE");
    std::mt19937 rng(0x4efa0u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        const auto c = author(rng, n);
        if (!compare(n, c, native, reference, t)) return 1;
    }
    if (!census_mode) check_refusals(author(rng, 6u), native);
    if (mode.empty() || mode == "release" || mode == "normal") {
        check_birth_observer_refusals(author(rng, 6u), native);
        for (unsigned n = 0; n < 96; ++n) compare_birth(author(rng, n));
    }
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
