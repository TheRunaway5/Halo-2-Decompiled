#pragma once
#include "physics/runtime/native_tu15_frame_vehicle_calls_kernel.hpp"

// The selected image's direct 113D30 and F8BD0 children. The separate
// route for calls through the original dispatch is kept for both owners.
namespace halo2::native_frame_vehicle_calls {
namespace live = native_split_physics_live_support_tu15_generated;
struct Children {
    void operator()(live::LiveState &s, Word target, Word site) const {
        switch (target) {
        case 0x10b160u: return live::run_10b160(s);
        case 0x110350u: return live::run_110350(s);
        case 0x1111d0u: return live::run_1111d0(s);
        case 0x1115d0u: return live::run_1115d0(s);
        case 0x111b10u: return live::run_111b10(s);
        case 0x111cd0u: return live::run_111cd0(s);
        case 0x1136a0u: return live::run_1136a0(s);
        case 0x1136f0u: return live::run_1136f0(s);
        case 0x115ff0u: return live::run_115ff0(s);
        case 0x116a10u: return live::run_116a10(s);
        case 0x145070u: return live::run_145070(s);
        case 0x1ce6d0u: return live::run_1ce6d0(s);
        case 0x1ceb70u: return live::run_1ceb70(s);
        case 0x1cf630u: return live::run_1cf630(s);
        case 0x1d39c0u: return live::run_1d39c0(s);
        case 0x1d4e50u: return live::run_1d4e50(s);
        case 0x1d6430u: return live::run_1d6430(s);
        case 0xb1870u: return live::run_b1870(s);
        case 0xb8780u: return live::run_b8780(s);
        case 0xbac00u: return live::run_bac00(s);
        case 0xbc380u: return live::run_bc380(s);
        case 0xc1cc0u: return live::run_c1cc0(s);
        case 0xc9550u: return live::run_c9550(s);
        case 0xd9110u: return live::run_d9110(s);
        case 0xe8f70u: return live::run_e8f70(s);
        case 0xe9050u: return live::run_e9050(s);
        default: return live::dispatch(s,target,site,false);
        }
    }
    void operator()(live::LiveState &s, Word target) const {
        switch (target) {
        case 0x121e30u: return live::run_121e30(s);
        case 0x16bda0u: return live::run_16bda0(s);
        case 0x185670u: return live::run_185670(s);
        case 0x18be50u: return live::run_18be50(s);
        case 0x1e5160u: return live::run_1e5160(s);
        case 0xbad60u: return live::run_bad60(s);
        default: throw std::logic_error("Unbound F8BD0 direct child");
        }
    }
};
} // namespace halo2::native_frame_vehicle_calls
