// Validate native TU1.5 sound SDK query_surround_caps (37DA9A).
#include "native_tu15_frame_misc_harness.hpp"
#include "audio/native_tu15_sound_sdk_query_surround_caps.hpp"
#include <array>
#include <cstdio>
#include <cstdlib>
#include <random>
#include <string>

using namespace frame_misc_harness;
namespace owner = halo2::native_sound_sdk_query_surround_caps_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static constexpr std::uint32_t selected(std::uint32_t v, halo2::SourcePhysicsContactImage) { return v; }
static void run_2e101c(WorldState &s) {
    log_call(mix(entry_hash(s, 0x2e101cu), 0x37daadu));
    s.pop();
    const std::uint32_t out_ptr = r(s.memory, s.gp[4] + 8u, 4);
    s.gp[4] += 20u;
    if (policy == 0u) {
        s.gp[0] = 0xc0000001u;
    } else {
        w(s.memory, s.observe, 0x2e101cu, out_ptr, 4, 0x00030002u ^ policy);
        s.gp[0] = 0u;
    }
}
static void dispatch(WorldState &s, std::uint32_t target, std::uint32_t site, bool) {
    if (target == 0x2e101cu) { run_2e101c(s); return; }
    log_call(mix(entry_hash(s, target), site));
    s.pop();
}
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
void fill_words(Memory &m, std::uint32_t base, std::uint32_t count, std::mt19937 &rng) {
    for (std::uint32_t k = 0; k < count; ++k) m.put(base + k * 4u, std::uint32_t(rng()));
}

Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const std::uint32_t stack = 0x20010800u + (std::uint32_t(rng() % 32u) * 4u);
    fill_words(m, stack - 0x40u, 0x20u, rng);
    m.put(stack, 0x00123456u);
    random_abi(rng, c, stack);
    c.policy = n % 4u;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_37da9a(v); },
        [](auto &v, std::uint32_t t, std::uint32_t site) { original::dispatch(v, t, site, false); });
}
void reference(WorldState &s) { original::run_37da9a(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_SOUND_SDK_QUERY_SURROUND_CAPS");
    std::mt19937 rng(0x37da9au + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    halo2::SourcePhysicsContactRuntimeServices::RequiredOwner req =
        [](halo2::SourcePhysicsContactMemory &mem, const halo2::SourcePhysicsContactRuntimeCall &call,
           halo2::SourcePhysicsContactRuntimeAbi &abi, const halo2::SourcePhysicsContactRecordObserver &) {
            std::uint64_t h = mix(call.target, call.instruction);
            for (const auto v : abi.gp) h = mix(h, v);
            h = mix(h, abi.eflags);
            log_call(h);
            std::array<std::byte, 4> tmp{};
            mem.read(abi.gp[4], tmp);
            abi.gp[4] += 4u;
            static constexpr std::uint32_t configs[]{3u, 6u, 0u, 2u};
            abi.gp[0] = configs[policy & 3u];
        };
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        const bool use_req = (n % 29u) != 28u;
        if (!compare(n, author(rng, n), native, reference, t, false,
                     use_req ? req : halo2::SourcePhysicsContactRuntimeServices::RequiredOwner{})) return 1;
    }
    if (!census_mode) check_refusals(author(rng, 0u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
