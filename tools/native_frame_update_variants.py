"""Bind the TU1.5 animation variant paths after overlay setup."""
from hashlib import sha256
import re

from native_frame_misc_replacements import DETAIL, DIRECT
from native_weapon_overlay_query_replacements import PREFIX, EARLY_RETURN, VARIANT_RETURN
from native_weapon_reload_replacements import function


INCLUDE = '#include "physics/runtime/native_tu15_update_variants.hpp"\n'
PINS = {
    '1e3320': ('eaffce2da0d4962f82746970d65b99e610765e8467578efd73e6f6cfae1ea2af',
               '59f9bc25f820d46a0d23846fef89681eb75577fb1062ef4f742ad64fc8d23320'),
    '1e3f30': ('6053e475f8ae2be46fe43ebccc7bffaae70b7ea2bec63cd34ac9defaec3f60c3',
               'e7178b65ed237022572d0d21e0f3938f5fef61ef879e52f6ddac850bb22a015a'),
    '1e4b70': ('6d3cbd62115d2b7700bfc79579121a6daf35d206410024d26eb2e02e565d665d',
               'b0d6fb4070bd182d9d30d2d1345bc30e2f49ff791314adb325b60da5fe510b00'),
}


def literal(text):
    return re.sub(r'if\(s\.services\.instruction\)\{s\.services\.instruction\((0x[0-9a-f]+u)\);\}',
                  r's.instruction_literal(\1);', text)


def original_partition(name, original):
    if name != '1e3f30':
        return original
    # The overlay owner already completed the mode search. Starting here
    # makes the verifier replay only children actually owned by this pass.
    start = original.index('if(s.services.instruction){s.services.instruction(0x1e401cu);}')
    return original[:original.index('\n')+1] + original[start:original.index('L1e4a2b:')] + '}'


def reference(name, original):
    part = original_partition(name, original)
    part = DIRECT.sub(lambda m: f'{DETAIL}::replay(s,0x{m[1]}u)', part)
    # Keep the verification body inside its owning run_* definition.
    # The splitter uses the unindented CFG sentinel to delimit each owner.
    lines = part.splitlines()[1:-1]
    return '[](WorldState &s) {\n' + ''.join('        ' + line + '\n' for line in lines) + '    }'


def prepare(name, original, current):
    if name == '1e3f30':
        if not current.startswith(PREFIX):
            raise ValueError('Expected the TU1.5 overlay owner before its variant search')
        # 1E4A03 falls through the ECX publication at 1E4A07. Only the
        # zero-parent branch jumps directly to the EDX publication 1E4A17.
        # Preserve both outcomes in the traced/resumed body as well.
        early = literal(original[original.index(EARLY_RETURN):original.index(VARIANT_RETURN)])
        current = current.replace(VARIANT_RETURN, early + VARIANT_RETURN, 1)
        start = len(PREFIX)
    else:
        start = current.index('\n') + 1
    part = original_partition(name, original)
    returns = re.findall(r's\.push\(0x[0-9a-f]+u,0x([0-9a-f]+)u\);run_[0-9a-f]+\(s\);', part)
    if len(returns) != {'1e3320': 0, '1e3f30': 81, '1e4b70': 43}[name]:
        raise ValueError(f'TU1.5 {name} variant call sites changed')
    for pc in returns:
        pattern = rf'^(?:L{pc}: )?(?=s\.instruction_literal\(0x{pc}u\);)'
        current, matches = re.subn(pattern, f'L{pc}: ', current, flags=re.M)
        if matches != 1:
            raise ValueError(f'TU1.5 {name} continuation {pc} changed')
    route = ''.join(f'case 0x{target}u:run_{target}(v);return;' for target in sorted(set(DIRECT.findall(part))))
    args = (f's, {reference(name, original)}, [](WorldState &v, std::uint32_t target) {{'
            'switch(target){' + route + 'default:throw std::logic_error("Unknown TU1.5 variant child");}}')
    cases = ''.join(f'        case 0x{pc}u:goto L{pc};\n' for pc in returns)
    bridge = (f'    switch(halo2::native_update_variants::bridge<0x{name}u>({args})){{\n'
              '        case 0:return;\n' + cases + '        case 0xffffffffu:break;\n'
              '        default:throw std::logic_error("Unknown TU1.5 variant continuation");\n    }\n')
    return current[:start] + bridge + current[start:]


def install(canonical, prepared):
    for name, pins in PINS.items():
        original, current = function(canonical, name), function(prepared, name)
        if sha256(original.encode()).hexdigest() != pins[0]:
            raise ValueError(f'TU1.5 {name} animation variant body changed')
        if f'halo2::native_update_variants::bridge<0x{name}u>' in current:
            continue
        if sha256(current.encode()).hexdigest() != pins[1]:
            raise ValueError(f'Prepared TU1.5 {name} animation variant body changed')
        replacement = prepare(name, original, current)
        prepared = prepared.replace(current, replacement, 1)
    return prepared if INCLUDE in prepared else INCLUDE + prepared
