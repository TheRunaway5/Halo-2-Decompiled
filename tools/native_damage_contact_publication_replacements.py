"""Keep both native contact publications reversible for paired source audits."""

from hashlib import sha256
import re

from native_model_marker_lookup_replacements import function


INCLUDE_ANCHOR = '// END native damage model lookup include\n'
INCLUDES = ('#include "gameplay/units/native_tu15_damage_material_lookup.hpp"\n'
            '#include "gameplay/units/native_tu15_damage_body_health.hpp"\n')
REFERENCE_START = '#if 0  // Preserved original paired instructions for source audits.\n'
REFERENCE_END = '#endif\n'
MATERIAL_OPEN = 'static void run_18a0c0(ObservedDamageState &s) {\n'
MATERIAL_NATIVE = '''    native_tu15_damage_material_lookup::find(s, selected(0x4e791cu, s.image), [&](std::uint32_t pc) {
        return damage_observation_pc(pc - 0x3c0u, pc, s);
    });
'''
HEALTH_NATIVE = '''    native_tu15_damage_body_health::apply(s, [&](auto canonical, auto actual) {
        return damage_observation_pc(canonical, actual, s);
    }, damage_mulss);
'''
HEALTH_REFERENCE = re.compile(r'^if\(s\.services\.instruction\)\{s\.services\.instruction'
                              r'\(damage_observation_pc\(0xda3efu,0xdb33fu,s\)\);\}[\s\S]*?(?=^Lda43e:)', re.M)
HEALTH_END = re.compile(r'^Lda43e: (?=if\(s\.services\.instruction\)\{s\.services\.instruction'
                        r'\(damage_observation_pc\(0xda43eu,0xdb38eu,s\)\);\})', re.M)
PAIRED_PINS = (
    'd4bed1916fffadf244ec236854560472f0418a2035293694ebf9912d03e72c2f',
    '2bd3fe53322885812cfc25d410d90a30d1a88c8c8ea769c5e7ffdb9d6ec02390',
)


def authenticate(parts):
    if tuple(sha256(part.encode()).hexdigest() for part in parts) != PAIRED_PINS:
        raise ValueError('Authenticated paired contact publication changed')


def strip(source):
    if INCLUDES not in source:
        if MATERIAL_NATIVE in source or HEALTH_NATIVE in source:
            raise ValueError('Native paired contact publication include changed')
        return source
    if source.count(INCLUDES) != 1 or any(source.count(part) != 1 for part in (MATERIAL_NATIVE, HEALTH_NATIVE)):
        raise ValueError('Duplicate paired contact publication hook')
    references = []
    for phase in (MATERIAL_NATIVE, HEALTH_NATIVE):
        anchor = phase + REFERENCE_START
        first = source.index(anchor)
        end = source.index(REFERENCE_END, first + len(anchor))
        raw = source[first + len(anchor):end]
        references.append(raw)
        if phase == HEALTH_NATIVE:
            raw += 'Lda43e: '
        source = source[:first] + raw + source[end + len(REFERENCE_END):]
    authenticate(references)
    return source.replace(INCLUDES, '', 1)


def install(source):
    raw = strip(source)
    if raw != source:
        return source
    material = function(raw, 'run_18a0c0')
    health = function(raw, 'run_da2b0')
    if not material.startswith(MATERIAL_OPEN) or raw.count(INCLUDE_ANCHOR) != 1:
        raise ValueError('Paired contact publication owner layout changed')
    material_reference = material[len(MATERIAL_OPEN):-1]
    health_reference, = HEALTH_REFERENCE.findall(health)
    end, = HEALTH_END.findall(health)
    authenticate((material_reference, health_reference))
    bound_material = MATERIAL_OPEN + MATERIAL_NATIVE + REFERENCE_START + material_reference + REFERENCE_END + '}'
    bound_health = health.replace(health_reference + end,
                                  HEALTH_NATIVE + REFERENCE_START + health_reference + REFERENCE_END, 1)
    output = raw.replace(INCLUDE_ANCHOR, INCLUDE_ANCHOR + INCLUDES, 1)
    return output.replace(material, bound_material, 1).replace(health, bound_health, 1)
