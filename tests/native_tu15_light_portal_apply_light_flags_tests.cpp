// Validate native TU1.5 light visibility flag propagation (31650).
#include "native_tu15_frame_misc_harness.hpp"
#include "pstencil/native_tu15_light_portal_apply_light_flags.hpp"
#include <bit>

using namespace frame_misc_harness;
namespace owner = halo2::native_light_portal_apply_light_flags_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };

    const std::uint32_t stack = 0x20010800u + pick(16u) * 4u;
    for (std::uint32_t at = stack - 0x60u; at < stack + 0x40u; at += 4u) m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x31900u);

    const std::uint32_t light_pool_hdr = 0x10010000u;
    const std::uint32_t light_data = 0x10011000u;
    const std::uint32_t tag_tbl = 0x10012000u;
    const std::uint32_t tag_def = 0x10013000u;
    const std::uint32_t lists_obj = 0x10014000u;
    const std::uint32_t list_c = 0x10014100u;
    const std::uint32_t list_14 = 0x10014200u;
    const std::uint32_t list_18 = 0x10014300u;
    const std::uint32_t arr_c = 0x10014400u;
    const std::uint32_t arr_14 = 0x10014500u;
    const std::uint32_t ids_14 = 0x10014600u;
    const std::uint32_t arr_18 = 0x10014700u;
    const std::uint32_t out_flag = 0x10014800u;
    for (std::uint32_t at = 0x10010000u; at < 0x10015000u; at += 0x1000u) m.put(at, 0u);

    m.put(0x4ecbdcu, light_pool_hdr);
    m.put(light_pool_hdr + 0x44u, light_data);
    m.put(0x4f0414u, tag_tbl);
    m.put(0x46a0d0u, std::bit_cast<std::uint32_t>(1.0f));

    const std::uint32_t light_idx = pick(4u);
    const std::uint32_t tag_idx = pick(4u);
    m.put(tag_tbl + tag_idx * 16u + 8u, tag_def);

    m.put(lists_obj + 0xcu, list_c);
    m.put(lists_obj + 0x14u, list_14);
    m.put(lists_obj + 0x18u, list_18);

    m.put(list_c + 4u, 3u, 2);
    m.put(list_c + 8u, arr_c);
    m.put(list_14 + 4u, 3u, 2);
    m.put(list_14 + 8u, arr_14);
    m.put(list_14 + 0xcu, ids_14);
    m.put(list_18 + 4u, 2u, 2);
    m.put(list_18 + 8u, arr_18);

    for (unsigned i = 0; i < 4u; ++i) {
        m.put(arr_c + i * 2u, std::uint16_t(rng()), 2);
        m.put(arr_14 + i * 2u, std::uint16_t(rng()), 2);
        m.put(arr_18 + i * 2u, std::uint16_t(rng()), 2);
        m.put(ids_14 + i * 4u, i + 10u);
    }

    const unsigned scenario = n % 5u;
    std::uint32_t flags = 0u;
    std::uint32_t id1 = 10u;
    std::uint32_t id2 = 11u;
    std::uint8_t arg3 = 1u;
    std::uint32_t arg4 = out_flag;
    if (scenario == 0u) { // no_flags_active
        flags = 0u;
    } else if (scenario == 1u) { // primary_lists_updated
        flags = 0x10000u;
    } else if (scenario == 2u) { // secondary_list_updated
        flags = 0x20000u;
    } else if (scenario == 3u) { // cluster_masks_updated
        flags = (1u + pick(7u)) << 11u;
        if (n & 8u) id1 = 0xffffffffu;
        if (n & 16u) id2 = id1;
    } else { // activated_light_and_marked
        flags = 0x4u | ((pick(2u)) ? 0x10000u : 0u);
        arg3 = 0u;
        arg4 = 0u; // WAIT: check 31873: if(!zf) goto L318ad -> wait! arg4 == 0 jumps to L318aa and writes [edx=0]!
    }
    // Wait: look at 3186f..318aa: edx = [esp+0x24] (arg4 = out_flag?):
    // 31873: test edx, edx; jne L318ad! Wait: if edx == 0, it falls through and writes byte 1 to [edx] (address 0)!
    // Let's check 3186f: [0x24 + esp] after sub 8, push ebx, push ebp, push edi = esp_entry - 20!
    // So 0x24 + esp = esp_entry + 0x10 (arg 4)! Wait: 3186f loads edx = [esp+0x24], tests edx!=0 -> if edx!=0 jumps away!
    // Wait: why would it write to [edx] if edx == 0?! Look at 318aau: w(..., 0x0u+s.gp[2], 1, 1) — wait, address 0x0 IS valid in Memory if we put page 0!
    if (scenario == 4u) {
        m.put(0x0u, 0u, 1);
    }
    m.put(tag_def, flags);

    // Stack args: [ret, id1(+4), id2(+8), arg3(+c), arg4(+10)]
    m.put(stack + 4u, id1);
    m.put(stack + 8u, id2);
    m.put(stack + 0xcu, arg3);
    m.put(stack + 0x10u, arg4);

    random_abi(rng, c, stack);
    c.abi.gp[0] = (c.abi.gp[0] & 0xffff0000u) | light_idx;
    c.abi.gp[1] = (c.abi.gp[1] & 0xffff0000u) | tag_idx;
    c.abi.gp[6] = lists_obj;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_31650(v); });
}
void reference(WorldState &s) { original::run_31650(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_LIGHT_PORTAL_APPLY_LIGHT_FLAGS");
    std::mt19937 rng(0x31650u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, reference, t)) return 1;
    }
    auto fc = author(rng, 1u);
    fc.memory.drop(0x10013000u);
    if (!compare(cases, fc, native, reference, t)) return 1;
    if (!census_mode) check_refusals(author(rng, 3u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
