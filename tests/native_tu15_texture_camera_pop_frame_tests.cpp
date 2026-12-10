#include "native_tu15_frame_misc_harness.hpp"
#include "rendering/world/native_tu15_texture_camera_pop_frame.hpp"
#include <cstdio>
#include <cstdlib>
#include <random>
#include <string>

using namespace frame_misc_harness;
namespace owner = halo2::native_texture_camera_pop_frame_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static constexpr std::uint32_t selected(std::uint32_t v, halo2::SourcePhysicsContactImage) { return v; }
static void dispatch(WorldState &s, std::uint32_t target, std::uint32_t site, bool) {
    log_call(mix(entry_hash(s, target), site));
    s.pop();
    if (target == 0x4040a0u) {
        s.gp[4] += 24u;
        s.gp[0] = 0x1111u ^ policy;
    } else if (target == 0x132b0u) {
        s.gp[4] += 4u;
        s.gp[0] = 0x2222u ^ policy;
        s.gp[1] ^= 0x55u;
        s.gp[2] ^= 0xaau;
    }
}
#include "body.inc"
#include "reference.inc"
} // namespace original

static void fill_words(Memory &m, std::uint32_t base, std::uint32_t count, std::mt19937 &rng) {
    for (std::uint32_t i = 0; i < count; ++i) m.put(base + i * 4u, std::uint32_t(rng()));
}

static Case make_case(unsigned i, std::mt19937 &rng, bool &want_required) {
    Case c;
    const std::uint32_t stack = 0x20002000u + (std::uint32_t(rng() % 32u) * 4u);
    random_abi(rng, c, stack);
    fill_words(c.memory, stack - 0x40u, 0x20u, rng);
    const unsigned shape = i % 10u;
    want_required = true;
    const std::uint32_t depth = (shape % 2u == 0u) ? (2u + (rng() % 3u)) : (rng() % 2u);
    const std::uint32_t top = (shape < 3u) ? 0u : (1u + (rng() % 2u));
    c.memory.put(0x4c686cu, depth);
    c.memory.put(0x47357cu, top);
    c.memory.put(0x4c66f4u, std::uint32_t(rng()));
    fill_words(c.memory, 0x4c65c0u - 0x200u, 0x200u, rng);
    fill_words(c.memory, 0x4c6710u - 0x200u, 0x200u, rng);
    for (std::uint32_t slot = 0; slot < 3u; ++slot) {
        const std::uint32_t b = 0x4918f0u + slot * 0x298u;
        fill_words(c.memory, b - 0x200u, 0x150u, rng);
        fill_words(c.memory, b + 0x100u, 0x150u, rng);
    }
    if (shape == 8u) c.memory.drop(0x47357cu);
    if (shape == 9u) want_required = false;
    return c;
}

int main(int argc, char **argv) {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_TEXTURE_CAMERA_POP_FRAME");
    auto native = [](WorldState &s) { return owner::bridge(s, original::native_frame_misc_reference_13c00, original::dispatch); };
    auto orig = [](WorldState &s) { original::run_13c00(s); };
    halo2::SourcePhysicsContactRuntimeServices::RequiredOwner req =
        [](halo2::SourcePhysicsContactMemory &mem, const halo2::SourcePhysicsContactRuntimeCall &call,
           halo2::SourcePhysicsContactRuntimeAbi &abi, const halo2::SourcePhysicsContactRecordObserver &) {
            { std::uint64_t h = mix(call.target, call.instruction); for (const auto v : abi.gp) h = mix(h, v); h = mix(h, abi.eflags); log_call(h); }
            std::array<std::byte, 4> tmp{};
            mem.read(abi.gp[4], tmp);
            abi.gp[4] += 4u;
            abi.gp[0] ^= (call.target + policy);
            abi.gp[1] ^= 0x1357u;
            abi.gp[2] ^= 0x2468u;
        };
    std::mt19937 rng(0x13c00u);
    Totals totals;
    for (unsigned i = 0; i < cases; ++i) {
        bool want_req = true;
        auto c = make_case(i, rng, want_req);
        if (i == 0 && !census_mode) check_refusals(c, native);
        if (!compare(i, c, native, orig, totals, false, want_req ? req : halo2::SourcePhysicsContactRuntimeServices::RequiredOwner{}))
            return 1;
    }
    report(cases, totals, owner::coverage().load(), owner::branch_count, mode);
    return 0;
}
