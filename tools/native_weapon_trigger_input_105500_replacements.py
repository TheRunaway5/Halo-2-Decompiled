"""Bind the authenticated TU1.5 per-hand input receiver without fallback."""

from hashlib import sha256

from native_frame_misc_replacements import PARTITIONED_NATIVE_OWNER_END
from native_model_marker_lookup_replacements import function


ENTRY = '105500'
INCLUDE = '#include "gameplay/weapons/native_tu15_trigger_input_105500.hpp"\n'
CANONICAL = '82b667e22766bcbcc1c0b8dadd600d3726a3d1459e10bfc347bb4672ea9cefef'
PREPARED = {
    'd9f17ff177a4206939b0a4d017f8467afc933402890de24a069326b541afbecc',
    '37e94903f1b8a9e205cf17cac86414d7f97cb580d6f4c6406b7163eebf53e2ce',
}
NATIVE = ('void run_105500(WorldState &s) {\n'
          '    halo2::native_weapon_trigger_input_tu15::receive(s,\n'
          '        [](auto &v) { run_106ff0(v); },\n'
          '        [](auto &v) { run_10b270(v); },\n'
          '        [](auto &v) { dispatch(v,0xb9390u,0x1055ddu,false); });\n'
          + PARTITIONED_NATIVE_OWNER_END)


def digest(body):
    return sha256(body.removeprefix('static ').encode()).hexdigest()


def install(canonical, output):
    original = function(canonical, 'run_' + ENTRY)
    prepared = function(output, 'run_' + ENTRY)
    if digest(original) != CANONICAL:
        raise ValueError('Canonical TU1.5 weapon input receiver changed')
    if output.count(INCLUDE) == 1 and prepared.removeprefix('static ') == NATIVE:
        return output, [ENTRY]
    if INCLUDE in output or digest(prepared) not in PREPARED:
        raise ValueError('Prepared TU1.5 weapon input receiver changed')
    linkage = 'static ' if prepared.startswith('static ') else ''
    return INCLUDE + output.replace(prepared, linkage + NATIVE, 1), [ENTRY]
