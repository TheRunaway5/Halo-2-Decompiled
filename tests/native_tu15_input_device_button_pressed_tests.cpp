// Validate native TU1.5 input device button state test (23BC5B).
#include "native_tu15_frame_misc_harness.hpp"
#include "input/native_tu15_input_device_button_pressed.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_input_device_button_pressed_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
using frame_misc_harness::sign_extend;
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const unsigned shape = n % 6u;
    const auto stack = 0x20010400u + pick(32u) * 4u;
    constexpr std::uint32_t dev = 0x20020000u;
    constexpr std::uint32_t st = 0x20021000u;

    const std::uint32_t bit = pick(24u);
    m.put(stack, 0x23bc80u);
    m.put(stack + 4u, bit);
    m.put(dev + 0x34u, (shape == 0u) ? 0u : st);
    std::uint16_t mask = (shape == 1u) ? 0x0000u : ((shape == 2u) ? 0xffffu : std::uint16_t(rng()));
    m.put(st + 8u, mask, 2);

    if (shape == 4u) m.drop(dev);
    else if (shape == 5u) m.drop(st);

    random_abi(rng, c, stack);
    c.abi.gp[1] = dev;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_23bc5b(v); });
}
void reference(WorldState &s) { original::run_23bc5b(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_INPUT_DEVICE_BUTTON_PRESSED");
    std::mt19937 rng(0x23bc5bu + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
