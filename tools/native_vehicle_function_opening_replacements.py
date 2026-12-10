"""Bind the vehicle function's shared TU1.5 ABI opening and first selector tree."""

from native_model_marker_lookup_replacements import digest, function


INCLUDE = '#include "gameplay/objects/native_tu15_vehicle_function_opening.hpp"\n'
OWNER = 'run_f9270'
CANONICAL_PIN = '61333ac724adc3b2f000562a513d91b05af8c00375c5fe75a8c7ea41b6e0c1f8'
PREPARED_PREFIX_PIN = '6b9e8111d646fccf476d8c0b893b1b98aa83b4bd7c6885abd8981adf4506edfa'
FALLTHROUGH = 's.instruction_literal(0xf9306u);'
TARGETS = ('f932a', 'f9354', 'f9361', 'f939f', 'f93b6', 'f9484', 'f94b7',
           'f98e0', 'f9948', 'f9d89')


def install(canonical, prepared):
    if digest(function(canonical, OWNER)) != CANONICAL_PIN:
        raise ValueError('Canonical vehicle function F9270 changed')
    if canonical.count('case 0xf9270u:run_f9270(s);break;') != 1:
        raise ValueError('Canonical vehicle function F9270 export changed')

    owner = function(prepared, OWNER)
    if (owner.count(FALLTHROUGH) != 1 or prepared.count(owner) != 1 or INCLUDE in prepared
            or any(owner.count(f'\nL{target}:') != 1 for target in TARGETS)):
        raise ValueError('Prepared vehicle function F9270 continuation changed')
    opening, tail = owner.split(FALLTHROUGH, 1)
    if digest(opening) != PREPARED_PREFIX_PIN:
        raise ValueError('Prepared vehicle function F9270 opening changed')

    probe = opening.index('{') + 1
    routes = ('\n    switch (halo2::native_vehicle_function_opening::run(s)) {\n'
              '    case 0: break;\n'
              + ''.join(f'    case 0x{target}u: goto L{target};\n' for target in (*TARGETS, 'f9306'))
              + '    default: throw std::logic_error("Unexpected F9270 native continuation");\n'
              '    }')
    replacement = opening[:probe] + routes + opening[probe:] + 'Lf9306: ' + FALLTHROUGH + tail
    return INCLUDE + prepared.replace(owner, replacement, 1)
