"""Bind the original projectile timer at TU1.5 FDF59."""

from hashlib import sha256
import re


INCLUDE = '#include "gameplay/weapons/native_tu15_projectile_timer_fdf59.hpp"\n'
ENTRY = 'Lfdf59: '
EXIT = 'Lfe018: '
STAGE = re.compile(r'^Lfdf59:[\s\S]*?(?=^Lfe018:)', re.M)
CANONICAL = 'f6ab6653e92d15569e0686757815e8b06dcd8b95f2bc266294ea300cfdb5ec41'
PREPARED = 'c1592f947ff22c96891f31d2ccd96fd6ecb3bc80074e5670af712aceb9adef3d'
DETAIL = 'halo2::native_projectile_timer_fdf59'
HOOK = f'{ENTRY}\n    switch ({DETAIL}::run(s)) {{\n'
CALLBACK = re.compile(r's\.instruction_literal\(0x([0-9a-f]+)u\);')
ORIGINAL_CALLBACK = re.compile(r'if\(s\.services\.instruction\)\{s\.services\.instruction\((0x[0-9a-f]+u)\);\}')
OWNER = re.compile(r'^static void run_fdeb0\(WorldState &s\) \{[\s\S]+?(?=^static void )', re.M)


def digest(value):
    return sha256(value.encode()).hexdigest()


def bound_stage(prepared):
    sites = CALLBACK.findall(prepared)
    if len(sites) != 48 or len(set(sites)) != 48 or sites[0] != 'fdf59':
        raise ValueError('Original projectile timer instruction sites changed')
    fallback = prepared.removeprefix(ENTRY)
    for old, new, count in (
        ('w(s.memory,s.observe,0xfdf69u,(0x1aau+s.gp[5]),2,s.flags.increment(r(s.memory,(0x1aau+s.gp[5]),2),2,false));',
         f'{DETAIL}::advance_age(s);', 1),
        ('w(s.memory,s.observe,0xfdfcfu,(0x12cu+s.gp[5]),4,s.flags.logic((r(s.memory,(0x12cu+s.gp[5]),4))|(0x20u),4));',
         f'{DETAIL}::mark_timer_running(s);', 1),
        ('_mm_add_ss(', f'{DETAIL}::ordered_add_ss(', 2),
    ):
        if fallback.count(old) != count:
            raise ValueError('Original projectile timer fallback changed')
        fallback = fallback.replace(old, new)
    routes = ['    case 0: break;\n', f'    case 0xfe018u: goto {EXIT.strip().removesuffix(":")};\n']
    for site in sites[1:]:
        marker = f's.instruction_literal(0x{site}u);'
        label = f'L_projectile_timer_resume_{site}'
        fallback = fallback.replace(marker, f'{label}: {marker}', 1)
        routes.append(f'    case 0x{site}u: goto {label};\n')
    return (HOOK+''.join(routes)+'    default: throw std::logic_error("Unexpected projectile timer continuation");\n'
            '    }\n'+fallback)


def install(canonical, output):
    original = STAGE.search(canonical)
    prepared = STAGE.search(output)
    owner = OWNER.search(canonical)
    if not original or digest(original[0]) != CANONICAL or not prepared or not owner:
        raise ValueError('Canonical projectile timer changed')
    labels = set(re.findall(r'^L([0-9a-f]+):', original[0], re.M))
    after_removing_stage = owner[0].replace(original[0], '', 1)
    if [pc for pc in re.findall(r'goto L([0-9a-f]+);', after_removing_stage) if pc in labels] != ['fdf59']:
        raise ValueError('Canonical branches into the projectile timer changed')
    reference = ORIGINAL_CALLBACK.sub(r's.instruction_literal(\1);', original[0])
    if digest(reference) != PREPARED:
        raise ValueError('Projectile timer reference no longer matches the canonical instructions')
    candidate = bound_stage(reference)
    if prepared[0] == candidate and output.count(INCLUDE) == 1:
        return output, ['fdf59']
    if prepared[0] != reference or INCLUDE in output:
        raise ValueError('Prepared projectile timer changed')
    return INCLUDE+output[:prepared.start()]+candidate+output[prepared.end():], ['fdf59']
