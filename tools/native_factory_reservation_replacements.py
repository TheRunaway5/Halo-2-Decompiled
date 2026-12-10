"""Bind native TU1.5 factory validation and real body reservation."""

from hashlib import sha256

from native_frame_misc_replacements import PARTITIONED_NATIVE_OWNER_END
from native_weapon_reload_replacements import function


INCLUDE = '#include "gameplay/objects/native_tu15_factory_reservation.hpp"\n'
PINS = {
    '10d950': ('797183465fd125d9146b1510747401bf97eed531bfbbe9ed707359e22bd69072',
               '5b30f97eea65e6f271bc71eff95fa9b2cf3e627b63b5f2b432ae5b4d622bb3a8',
               'definition_type(s)'),
    '10daf0': ('5efecc5e788d2f3ebb001c35f5e80edd49d1c3ec03b84cb6b2886215f094d7b5',
               'aecd1a207a7110e46ce811f723e749a7e60c8ddc2ce6b64cf88e4fb80375a34d',
               'validate_placement(s, run_10d950,\n'
               '        [](WorldState &active, std::uint32_t target, std::uint32_t site) {\n'
               '            dispatch(active, target, site, false);\n'
               '        })'),
}
RAW_PREFIX = '7c0802691e254eb47e2119772934460c6f9eab64034e668d4f7b4f9cdcdb71bd'
PREPARED_PREFIX = '5951725fcd16380a59d04dde50478788387fd85423d5108b234f7a1a2fbb16d3'

PREFIX = '''static void run_b9b70(WorldState &s) {
    using Reservation = halo2::native_tu15_factory_reservation::Reservation;
    const auto reservation = halo2::native_tu15_factory_reservation::reserve_object(
        s, run_10daf0, [](WorldState &active) { dispatch(active, 0x1496f0u, 0xb9bffu, false); },
        run_be2b0);
    if (reservation == Reservation::missing_definition) goto Lba3c7;
    if (reservation == Reservation::allocation_refused) goto Lba3c6;
'''


def install_entry(canonical, output, entry):
    original = function(canonical, entry)
    prepared = function(output, entry)
    if entry == 'b9b70':
        raw_marker = 'if(s.services.instruction){s.services.instruction(0xb9c1du);}'
        prepared_marker = 's.instruction_literal(0xb9c1du);'
        if original.count(raw_marker) != 1 or prepared.count(prepared_marker) != 1:
            raise ValueError('Original TU1.5 factory reservation continuation changed')
        original = original[:original.index(raw_marker)]
        prepared = prepared[:prepared.index(prepared_marker)]
        raw_pin, prepared_pin = RAW_PREFIX, PREPARED_PREFIX
        replacement = PREFIX
    else:
        raw_pin, prepared_pin, operation = PINS[entry]
        replacement = (
            f'static void run_{entry}(WorldState &s) {{\n'
            f'    halo2::native_tu15_factory_reservation::{operation};\n'
            + PARTITIONED_NATIVE_OWNER_END
        )
    if sha256(original.encode()).hexdigest() != raw_pin:
        raise ValueError(f'Canonical TU1.5 factory reservation owner {entry} changed')
    if prepared == replacement:
        return output
    if sha256(prepared.encode()).hexdigest() != prepared_pin:
        raise ValueError(f'Prepared TU1.5 factory reservation owner {entry} changed')
    return output.replace(prepared, replacement, 1)


def install(canonical, output):
    for entry in (*PINS, 'b9b70'):
        output = install_entry(canonical, output, entry)
    if INCLUDE not in output:
        output = INCLUDE + output
    return output, list(PINS)
