#pragma once
// Pure native logic for widget vtable slot-3 tail dispatch thunk (0x0023B861).
#include <cstddef>
#include <cstdint>

namespace halo2::native_ui_script_startup_invoke_widget_vtable_slot3 {

struct WidgetVtable {
    std::uint32_t slot0;
    std::uint32_t slot1;
    std::uint32_t slot2;
    std::uint32_t slot3_fn;
};
static_assert(offsetof(WidgetVtable, slot3_fn) == 0xcu);

namespace ui_script_startup_invoke_widget_vtable_slot3 {

enum class Access : unsigned {
    vtable_ptr_r,
    slot3_fn_r,
};

enum class Outcome : unsigned {
    dispatched,
};

template<class Memory, class Control>
Outcome run(Memory &memory, Control &control) {
    const std::uint32_t vtable = memory.load32(Access::vtable_ptr_r, control.widget_ptr());
    const std::uint32_t fn = memory.load32(
        Access::slot3_fn_r, vtable + std::uint32_t(offsetof(WidgetVtable, slot3_fn)));
    control.tail_dispatch(fn);
    return Outcome::dispatched;
}

} // namespace ui_script_startup_invoke_widget_vtable_slot3
} // namespace halo2::native_ui_script_startup_invoke_widget_vtable_slot3
