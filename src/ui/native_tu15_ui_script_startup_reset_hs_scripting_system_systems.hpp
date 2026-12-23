#pragma once
// Pure native logic for HS scripting subsystem reset for new map (0x00212A20).
#include <cstddef>
#include <cstdint>

namespace halo2::native_ui_script_startup_reset_hs_scripting_system {

inline constexpr std::uint32_t kScenarioDatumIndexAddr = 0x474c20u;
inline constexpr std::uint32_t kScenarioTagPtrAddr = 0x4ecc20u;
inline constexpr std::uint32_t kSyntaxNodesPtrAddr = 0x505e6cu;
inline constexpr std::uint32_t kGlobalsTablePtrAddr = 0x5020b0u;
inline constexpr std::uint32_t kSecondaryTablePtrAddr = 0x5020acu;
inline constexpr std::uint32_t kCopyExternalDataTarget = 0x16e510u;
inline constexpr std::uint32_t kCompileSyntaxTreeTarget = 0x2aa6d0u;
inline constexpr std::uint32_t kClearDatumArrayTarget = 0x16e600u;
inline constexpr std::uint32_t kResetHsRuntimeTarget = 0x211360u;
inline constexpr std::uint8_t kExternalBackedFlagBit = 0x2u;

struct HsScenarioSyntaxFields {
    std::uint8_t prefix[0x1b8];
    std::uint32_t script_count;
    std::uint8_t mid[0x14];
    std::uint32_t source_file_count;
    std::uint8_t mid2[0x64];
    std::uint32_t syntax_data_size;
    std::uint32_t syntax_data_ptr;
};
static_assert(offsetof(HsScenarioSyntaxFields, script_count) == 0x1b8u);
static_assert(offsetof(HsScenarioSyntaxFields, source_file_count) == 0x1d0u);
static_assert(offsetof(HsScenarioSyntaxFields, syntax_data_size) == 0x238u);
static_assert(offsetof(HsScenarioSyntaxFields, syntax_data_ptr) == 0x23cu);

struct HsArrayHeader {
    std::uint8_t prefix[0x29];
    std::uint8_t valid_flag;
    std::uint8_t flags;
};
static_assert(offsetof(HsArrayHeader, valid_flag) == 0x29u);
static_assert(offsetof(HsArrayHeader, flags) == 0x2au);

namespace ui_script_startup_reset_hs_scripting_system {

enum class Access : unsigned {
    scenario_idx_r,
    scenario_ptr_r,
    syntax_ptr_r,
    syntax_flags_r,
    syntax_data_ptr_r,
    syntax_data_size_r,
    script_count_r,
    source_file_count_r,
    globals_table_ptr_r,
    globals_valid_w,
    secondary_table_ptr_r,
    secondary_valid_w,
};

enum class Outcome : unsigned {
    no_active_scenario,
    copied_and_skipped_compile,
    copied_and_compiled_scripts,
    unbacked_and_compiled_source_nonpos,
};

template<class Memory, class Control>
Outcome run(Memory &memory, Control &control) {
    control.enter();
    const std::uint32_t scen_idx = memory.load32(Access::scenario_idx_r, kScenarioDatumIndexAddr);
    control.prepare_scenario_check(scen_idx);
    const std::uint32_t scen = memory.load32(Access::scenario_ptr_r, kScenarioTagPtrAddr);
    Outcome outcome = Outcome::no_active_scenario;
    if (control.has_scenario_and_ptr(scen)) {
        const std::uint32_t syntax = memory.load32(Access::syntax_ptr_r, kSyntaxNodesPtrAddr);
        const std::uint32_t sflags = memory.load8(
            Access::syntax_flags_r, syntax + std::uint32_t(offsetof(HsArrayHeader, flags)));
        const bool backed = control.test_external_backed(sflags);
        if (backed) {
            (void)memory.load32(Access::syntax_data_ptr_r, scen + std::uint32_t(offsetof(HsScenarioSyntaxFields, syntax_data_ptr)));
            (void)memory.load32(Access::syntax_data_size_r, scen + std::uint32_t(offsetof(HsScenarioSyntaxFields, syntax_data_size)));
            control.call_copy_external_data();
        }
        const std::uint32_t scount = memory.load32(
            Access::script_count_r, scen + std::uint32_t(offsetof(HsScenarioSyntaxFields, script_count)));
        bool compiled = false;
        if (control.test_scripts_nonzero(scount)) {
            compiled = true;
            control.call_compile_syntax();
        } else {
            const std::uint32_t fcount = memory.load32(
                Access::source_file_count_r, scen + std::uint32_t(offsetof(HsScenarioSyntaxFields, source_file_count)));
            if (!control.test_source_files_positive(fcount)) {
                compiled = true;
                control.call_compile_syntax();
            }
        }
        if (!backed) outcome = Outcome::unbacked_and_compiled_source_nonpos;
        else outcome = compiled ? Outcome::copied_and_compiled_scripts : Outcome::copied_and_skipped_compile;
    }
    const std::uint32_t globals = memory.load32(Access::globals_table_ptr_r, kGlobalsTablePtrAddr);
    memory.store8(Access::globals_valid_w, globals + std::uint32_t(offsetof(HsArrayHeader, valid_flag)), 1u);
    control.call_clear_globals();
    const std::uint32_t secondary = memory.load32(Access::secondary_table_ptr_r, kSecondaryTablePtrAddr);
    memory.store8(Access::secondary_valid_w, secondary + std::uint32_t(offsetof(HsArrayHeader, valid_flag)), 1u);
    control.call_clear_secondary_and_tail_reset();
    return outcome;
}

} // namespace ui_script_startup_reset_hs_scripting_system
} // namespace halo2::native_ui_script_startup_reset_hs_scripting_system
