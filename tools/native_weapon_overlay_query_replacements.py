"""Bind the source overlay search and publication around the TU1.5 variant search."""

from hashlib import sha256

from native_frame_misc_replacements import PARTITIONED_NATIVE_OWNER_END
from native_weapon_reload_replacements import function


ENTRY = '1e3f30'
INCLUDE = '#include "gameplay/weapons/native_tu15_weapon_overlay_query.hpp"\n'
RAW = '6053e475f8ae2be46fe43ebccc7bffaae70b7ea2bec63cd34ac9defaec3f60c3'
PREPARED = '7474669624cbb3bf5a5b8de1476dfefe67803809cb021e690c39db8817103ed1'
VARIANTS = 's.instruction_literal(0x1e401cu);'
EARLY_RETURN = 'L1e4a07:'
VARIANT_RETURN = 'L1e4a17:'
PREFIX = '''static void run_1e3f30(WorldState &s) {
    auto result = halo2::native_tu15_weapon_overlay_query::find_overlay(
        s, [](auto &v) { run_2a0100(v); }, [](auto &v) { run_1e5810(v); },
        [](auto &v, std::uint32_t key) {
            return source_weapon_animation_scoped_overlay_symbol_tu15(v.memory,key);
        });
    if (result == halo2::native_tu15_weapon_overlay_query::Result::returned) return;
'''
EPILOGUE = '''L1e4a17:
    halo2::native_tu15_weapon_overlay_query::finish_variants(s);
''' + PARTITIONED_NATIVE_OWNER_END


def install(canonical, output):
    original = function(canonical, ENTRY)
    prepared = function(output, ENTRY)
    if sha256(original.encode()).hexdigest() != RAW:
        raise ValueError('Canonical TU1.5 graph overlay query changed')
    if not prepared.startswith(PREFIX):
        if sha256(prepared.encode()).hexdigest() != PREPARED:
            raise ValueError('Prepared TU1.5 graph overlay query changed')
        if any(prepared.count(mark) != 1 for mark in (VARIANTS, EARLY_RETURN, VARIANT_RETURN)):
            raise ValueError('Expected one TU1.5 overlay continuation and each source return')
        variants = prepared[prepared.index(VARIANTS):prepared.index(EARLY_RETURN)]
        output = output.replace(prepared, PREFIX + variants + EPILOGUE, 1)
    if INCLUDE not in output:
        output = INCLUDE + output
    return output
