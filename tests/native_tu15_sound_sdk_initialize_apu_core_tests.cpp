// Validate native TU1.5 sound SDK initialize_apu_core (389378).
#include "native_tu15_frame_misc_harness.hpp"
#include "audio/native_tu15_sound_sdk_initialize_apu_core.hpp"
#include <array>
#include <cstdio>
#include <cstdlib>
#include <random>
#include <string>

using namespace frame_misc_harness;
namespace owner = halo2::native_sound_sdk_initialize_apu_core_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
struct LiveState : WorldState {
    using WorldState::WorldState;
    bool route_mapping_pool_to_owner{};
};
static constexpr std::uint32_t selected(std::uint32_t v, halo2::SourcePhysicsContactImage) { return v; }
static void run_38ec8b(WorldState &s) {
    log_call(mix(entry_hash(s, 0x38ec8bu), 0x389384u));
    s.pop();
    const std::uint32_t mode = r(s.memory, 0x30009000u, 4);
    s.gp[0] = (mode == 0u) ? 0x80004005u : 0u;
}
static void run_38a37c(WorldState &s) {
    log_call(mix(entry_hash(s, 0x38a37cu), 0x38939bu));
    s.pop();
    s.gp[4] += 4u;
    const std::uint32_t mode = r(s.memory, 0x30009000u, 4);
    s.gp[0] = (mode == 1u) ? 0x8007000eu : 0u;
}
static void dispatch(WorldState &s, std::uint32_t target, std::uint32_t site, bool) {
    if (target == 0x38ec8bu) { run_38ec8b(s); return; }
    if (target == 0x38a37cu) {
        if (static_cast<LiveState &>(s).route_mapping_pool_to_owner) s.required(site, target, false);
        else run_38a37c(s);
        return;
    }
    log_call(mix(entry_hash(s, target), site));
    s.pop();
    const std::uint32_t mode = r(s.memory, 0x30009000u, 4);
    if (target == 0x80010000u) { s.gp[4] += 12u; }
    else if (target == 0x80010001u) { s.gp[4] += 8u; }
    else if (target == 0x80010002u) { s.gp[4] += 8u; s.gp[0] = 0x35u; }
    else if (target == 0x80010003u) { s.gp[4] += 28u; }
    else if (target == 0x80010004u) { s.gp[4] += 4u; s.gp[0] = (mode == 2u) ? 0u : 1u; }
    else if (target == 0x38e53du) { s.gp[4] += 4u; }
    else if (target == 0x80010005u) { s.gp[4] += 8u; }
    else if (target == 0x388d73u) { s.gp[4] += 4u; s.gp[0] = (mode == 3u) ? 0x80004005u : 0u; }
    else if (target == 0x388daau) {
        const std::uint32_t idx = r(s.memory, s.gp[4], 4);
        s.gp[4] += 4u;
        s.gp[0] = (mode == 4u && idx == 2u) ? 0x80004005u : 0u;
    }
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
    fill_words(m, stack - 0x60u, 0x30u, rng);
    m.put(stack, 0x00123456u);
    random_abi(rng, c, stack);
    const std::uint32_t apu = 0x30001000u;
    fill_words(m, apu, 0x160u, rng);
    c.abi.gp[1] = apu;
    m.put(0x30009000u, n % 6u);
    m.put(0x41b70cu, 0x80010000u);
    m.put(0x41b708u, 0x80010001u);
    m.put(0x41b7a8u, 0x80010002u);
    m.put(0x41b7b4u, 0x80010003u);
    m.put(0x41b7b0u, 0x80010004u);
    m.put(0x41b670u, 0x80010005u);
    m.put(0xfe801000u, 0u);
    if ((n % 31u) == 30u && (n % 6u) >= 3u) m.denied_write = 0xfe801000u;
    return c;
}

bool native(original::LiveState &s) {
    WorldState &ws = s;
    return owner::bridge(ws, [](auto &v) { original::native_frame_misc_reference_389378(v); },
        [](auto &v, std::uint32_t t, std::uint32_t site) { original::dispatch(v, t, site, false); });
}
void reference(original::LiveState &s) { original::run_389378(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_SOUND_SDK_INITIALIZE_APU_CORE");
    std::mt19937 rng(0x389378u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    halo2::SourcePhysicsContactRuntimeServices::RequiredOwner req =
        [](halo2::SourcePhysicsContactMemory &mem, const halo2::SourcePhysicsContactRuntimeCall &call,
           halo2::SourcePhysicsContactRuntimeAbi &abi, const halo2::SourcePhysicsContactRecordObserver &) {
            std::uint64_t h = mix(call.target, call.instruction);
            for (const auto v : abi.gp) h = mix(h, v);
            h = mix(h, abi.eflags);
            log_call(h);
            std::array<std::byte, 4> tmp{};
            mem.read(abi.gp[4], tmp);
            abi.gp[4] += 8u;
            std::array<std::byte, 4> mode_bytes{};
            mem.read(0x30009000u, mode_bytes);
            std::uint32_t mval = 0u;
            for (unsigned i = 0; i < 4u; ++i) mval |= std::to_integer<std::uint32_t>(mode_bytes[i]) << (i * 8u);
            abi.gp[0] = (mval == 1u) ? 0x8007000eu : 0u;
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
