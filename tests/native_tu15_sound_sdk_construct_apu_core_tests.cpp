// Validate native TU1.5 sound SDK construct_apu_core (38871C).
#include "native_tu15_frame_misc_harness.hpp"
#include "audio/native_tu15_sound_sdk_construct_apu_core.hpp"
#include <array>
#include <cstdio>
#include <cstdlib>
#include <random>
#include <string>

using namespace frame_misc_harness;
namespace owner = halo2::native_sound_sdk_construct_apu_core_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
struct LiveState : WorldState {
    using WorldState::WorldState;
    bool route_mapping_pool_to_owner{};
};
static constexpr std::uint32_t selected(std::uint32_t v, halo2::SourcePhysicsContactImage) { return v; }
static void run_38e801(WorldState &s) { log_call(mix(entry_hash(s, 0x38e801u), 0x388736u)); s.pop(); s.gp[4] += 4u; s.gp[0] = s.gp[1]; }
static void run_38a33a(WorldState &s) { log_call(mix(entry_hash(s, 0x38a33au), 0x388758u)); s.pop(); s.gp[0] = s.gp[1]; }
static void dispatch(WorldState &s, std::uint32_t target, std::uint32_t site, bool) {
    if (target == 0x38e801u) { run_38e801(s); return; }
    if (target == 0x38a33au) {
        if (static_cast<LiveState &>(s).route_mapping_pool_to_owner) s.required(site, target, false);
        else run_38a33a(s);
        return;
    }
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
    const std::uint32_t apu = 0x30001000u;
    fill_words(m, apu, 0x140u, rng);
    c.abi.gp[1] = apu;
    m.put(stack + 4u, 0x30002000u);
    m.put(0x390bd0u, 0u);
    m.put(0x390bd4u, 0u);
    if ((n % 29u) == 28u) m.denied_write = 0x390bd4u;
    return c;
}

bool native(original::LiveState &s) {
    WorldState &ws = s;
    return owner::bridge(ws, [](auto &v) { original::native_frame_misc_reference_38871c(v); },
        [](auto &v, std::uint32_t t, std::uint32_t site) { original::dispatch(v, t, site, false); });
}
void reference(original::LiveState &s) { original::run_38871c(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_SOUND_SDK_CONSTRUCT_APU_CORE");
    std::mt19937 rng(0x38871cu + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
            abi.gp[0] = abi.gp[1];
        };
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        const bool route_owner = (n % 2u) == 1u;
        if (!compare<original::LiveState>(n, author(rng, n), native, reference, t, false, req, false,
                                          [route_owner](original::LiveState &st) { st.route_mapping_pool_to_owner = route_owner; }))
            return 1;
    }
    if (!census_mode) check_refusals<original::LiveState>(author(rng, 0u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
