"""Bind the native TU1.5 object sphere query closure (BD080/BA970/BAA40).

The prefix is installed only into the build-local specialized copy, and only
when the complete canonical BD080 body matches one of its pins (state type
normalized), every BA970/BAA40 body the unit carries matches its pin, and
every selected() operand of those bodies is the identity under TU1.5. The
pin fixes the unit's original 14D0E0 route, which the closure keeps: the
direct body where the unit has one, else the unit's dispatch (s.required).
The direct BD114 packet requires the exact Combat or scene-device dispatcher
and its own matching World scope. The BD080 body alone cannot identify them.
A changed or missing body keeps its translated route.
"""
import hashlib
import re

# BD080 variants: live support (literal operands, direct callees), AI frame
# (direct 14D0E0/BA970, dispatched BAA40), combat action and scene device
# (identical: dispatched 14D0E0/BA970, direct BAA40).
BD080_PINS = {
    '166c22e0fb724cc6d622674d91cfe79d309e51f4cbd03601dec01a262c4da6a8': 'direct',
    'ba7c0e0ed4501edae646d4f1c7bd56a3e69368921fedda497a50d7f6237151cc': 'direct',
    'c2bb1ab3109109307779e6317cb393a3452295fd9ea2dab1ffdda0271d9b044b': 'dispatch',
}
CALLEE_PINS = {
    'ba970': {'18e32701cea3b39caafab60d3b44490b579bdd7be9a3c13fa23cd2e977667378',
              'cc5a1abcaea01d2ecf4b5c3fbce5f7cde511e39119645f1e0d5c96fe5a9bd20b'},
    'baa40': {'8da10d078321a4170b0432b395a49fc2e85dc84e561d9ea429bc66fa88f76f83',
              '70e3e5146ef8e40d40faae142ba7c3334fbaa7929a2e5cefa2ecb9fa26e06ecb'},
}
INCLUDE = '#include "physics/runtime/native_tu15_object_sphere_query.hpp"\n'
FLOOD = {
    'direct': '[](auto &v){run_14d0e0(v);}',
    'dispatch': '[](auto &v){dispatch(v,0x14d0e0u,0xbd114u,false);}',
}


# Both the raw installer and the literal-operand preparation are supported.
# Pin the actual dispatcher as well: 14D0E0 must still reach s.required.
COMBAT = ('2f716e064af3a72690bbe766be88580a1927daa39319590d18444e94e00114ef',
          '170b837aa9b0af0f42f11b9efeb23de653e1ed85856ac3de81519c0d5834fe14')
COMBAT_LITERAL = ('ba92d4566306f2d5010c8f6b8276d209a573f7dfa97835e511faf7bc77644f5d',
                  'f6b4fa35085cbb5c6e21f5ed2d34712fa771bb9f79f155b56c4bc0e4ea2631bb')
SCENE = ('1a68d583722bac0a950594a436cbb9f1b28b09624517589c9ee8ad507712f605', COMBAT[1])
SCENE_LITERAL = ('30d34d2c58b7adae1e2a3132d26e1da47e7278086c1e5ad7904fdfb58626241f', COMBAT_LITERAL[1])
OWNERS = {
    'combat': ('void source_run_combat_action_tu15(', COMBAT, COMBAT_LITERAL),
    'machine': ('void source_run_scene_device_constructor_tu15(', SCENE, SCENE_LITERAL),
}


def owner_pin(text, owner):
    dispatch = re.search(r'^static void dispatch\(WorldState .*', text, re.M)
    sphere = body(text, 'bd080')
    if dispatch and sphere and text.count(OWNERS[owner][0]) == 1:
        return tuple(hashlib.sha256(match[0].encode()).hexdigest() for match in (dispatch, sphere))
    return None


def prefix(route, owner=None):
    target = f'bridge<halo2::native_frame_sphere_flood::Caller::{owner}>' if owner else 'bridge'
    return ('\n    // BEGIN native object sphere query bd080\n'
            f'    if(halo2::native_object_sphere_query_detail::{target}(s,[](auto &v){{run_bd080(v);}},\n'
            f'        {FLOOD[route]}))return;\n'
            '    // END native object sphere query bd080')


def body(text, name):
    return re.search(r'static void run_' + name + r'\((\w+) &s\) \{.*?\n\}', text, re.S)


def digest(found):
    return hashlib.sha256(found[0].replace(found[1] + ' &s', 'STATE &s').encode()).hexdigest()


def identity_operands(text, bodies):
    operands = {int(value, 16) for found in bodies for value in re.findall(r'selected\(0x([0-9a-f]+)u,s\.image\)', found[0])}
    if not operands:
        return True
    resolver = re.search(r'std::uint32_t selected\(std::uint32_t p,SourcePhysicsContactImage image\)\{.*?\}\}', text, re.S)
    if not resolver:
        return False
    mapping = {int(a, 16): int(b, 16) for a, b in re.findall(r'case 0x([0-9a-f]+)u:return 0x([0-9a-f]+)u;', resolver[0])}
    return all(mapping.get(value) == value for value in operands)


def route(canonical):
    """The authenticated 14D0E0 route of this unit, or None."""
    found = body(canonical, 'bd080')
    if not found:
        return None
    kind = BD080_PINS.get(digest(found))
    if not kind:
        return None
    bodies = [found]
    for name, pins in CALLEE_PINS.items():
        callee = body(canonical, name)
        if callee:
            if digest(callee) not in pins:
                return None
            bodies.append(callee)
        elif f'run_{name}(s);' in found[0]:
            return None
    if kind == 'direct' and not body(canonical, '14d0e0'):
        return None
    if kind == 'dispatch' and body(canonical, '14d0e0'):
        return None
    return kind if identity_operands(canonical, bodies) else None


def install(canonical, output):
    """Return (output, installed entries)."""
    kind = route(canonical)
    if not kind:
        return output, []
    current = body(output, 'bd080')
    if not current or '// BEGIN native object sphere query bd080' in current[0]:
        return output, []
    owner = None
    if kind == 'dispatch':
        matches = [name for name, (marker, _, _) in OWNERS.items() if marker in canonical]
        if len(matches) != 1:
            return output, []
        owner = matches[0]
        _, raw, literal = OWNERS[owner]
        if owner_pin(canonical, owner) != raw or owner_pin(output, owner) not in (raw, literal):
            return output, []
    text = prefix(kind, owner)
    start = current[0].index('{') + 1
    replaced = current[0][:start] + text + current[0][start:]
    output = output[:current.start()] + replaced + output[current.end():]
    if INCLUDE not in output:
        output = INCLUDE + output
    return output, ['bd080']
