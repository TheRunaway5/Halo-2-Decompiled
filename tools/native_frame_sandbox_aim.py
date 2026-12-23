"""Admit Sandbox firing only under the exact TU1.5 direct and service call graph."""
import re

from native_model_marker_lookup_replacements import digest, function
from native_sandbox_dispatch_preservation import CANONICAL_PIN, RESOLVER_PIN, dispatcher
from native_selected_operand_binding import require_selected_identity

HEADER = '#include "gameplay/weapons/native_tu15_frame_launch.hpp"\n'
STATE = 'struct LiveState : physics_world_runtime_detail::WorldState {\n'
ALIAS = '    using FrameFiring = halo2::native_frame_firing::Launch;\n'
STATE_PIN = '457d3eb1f274d921aee28c9dd02f321d20e0b442a4469a1734c55e74cd543575'
ROUTE = '54a433bf119c9bd552d8bdfeb94cfe15fbd77991041ed35bc5aae7e75f820d74'
PUBLIC = '97e57106fff2fdabcfb9ff01fbcb3f9289a2468d05a4a7b40eafd8ead03947cb'
PINS = {
    '1ad7f0': ('549df4ca9100b420c7b111c7a655d5b5c13ddec9a35685b4294bb01d8536a26a',
               '4888e9a08c40709ff0c529dbd741e93cc721bf5399934ac216574c2f0d793839'),
    '1af670': ('a24625be5e26ea4c815d0886412616061b1dfa18983197c1c266eff72f0d6698',
               '1c28dc25ef2c78f9924a188aae04af52df19e4574289f434caab38c8e1c7f2c7'),
    '1af920': ('a639df351ac27c1e856d60361783e40d6c6e9731728b7b7ca3cc31d02061ed05',
               '286942efd9da632f6e646ec3c89fef01878b500df5ba7bb1247a67b40bdbffba'),
    '109220': ('46bc17713d93d1ee221d9e60ff037a75cf8d393edf510704593a5c6798de06af',
               '658fd3d8661f269938ae68ea2af6ec35074497aa74ff976d9ba21a1437cd5339'),
    'ff100': ('88b8254c6dc0550a549afe2dedb0c7317092007870295e0ae5aa9bd925159391',
               '8f92181752a823e429d543f358c8a23cbcc7b2cfdd9cdd888aa76bfd9734a825'),
    '10a680': ('2278dc9fab28889fe3875cf1eb31c722ccba9907c024770bbfc21615670fad74',
               'a9add79e0a11476db193246d88cd940a02ece40c2ea5d6573000ebcbc0eb4d6f'),
}
CONTINUATIONS = ('1ad96d', '1ad9cd', '1ada22', '1adab2', '1adac7', '1adb02', '1adbf3', '1adc1e')
OWNERS = {
    '1ad7f0': 'Motion projection, candidate weighting, direction normalization and seat angle constraint',
    '1ad903': 'Direct 1AF670 return for inactive aim ranges',
    '1adbee': 'Direct 1AF920 checked player, unit, parent and seat query',
    '10a114': 'Direct 10A680 spread angle with original in-place rotation',
    '10a2b0': 'Placement gate and checked B9B70 factory arguments',
    '10a379': 'Activation gate and checked B1A70 arguments',
    '10a395': 'Direct FF100 deferred motion, retained immediate FDEB0 service',
}


def hook():
    edges = ''.join(f'case 0x{pc}u: goto L{pc};\n' for pc in CONTINUATIONS)
    return '''    switch (halo2::native_frame_firing::solve(s,
        [](auto &v, std::uint32_t target, std::uint32_t pc) {
            switch (target) {
            case 0x30bd0u: run_30bd0(v); return;
            case 0xbcfb0u: run_bcfb0(v); return;
            case 0x1af920u: run_1af920(v); return;
            case 0x11fd70u: run_11fd70(v); return;
            case 0xbbe00u: case 0x16c620u: dispatch(v,target,pc,false); return;
            default: throw std::logic_error("Unknown Sandbox aim child");
            }
        }, native_single_spill, native_fcos, native_fsin)) {
    case 0u: return;
    case 0xffffffffu: break;
''' + edges + '''    default: throw std::logic_error("Unknown Sandbox aim continuation");
    }
'''


def body(source, name):
    prefix = f'static void run_{name}(WorldState &s) ' + '{\n'
    if source.count(prefix) != 1:
        raise ValueError('Expected one Sandbox owner at ' + name)
    start = source.index(prefix)
    end = source.find('\nstatic void ', start + len(prefix))
    return function(source[start:end if end != -1 else None], 'run_' + name)


def label(pc):
    return f'L{pc}:\ns.instruction_literal(0x{pc}u);'


def bind_aim(before):
    for pc in CONTINUATIONS:
        needle = f'\ns.instruction_literal(0x{pc}u);'
        if before.count(needle) != 1:
            raise ValueError('Missing Sandbox continuation ' + pc)
        before = before.replace(needle, '\n' + label(pc), 1)
    return before.replace('s.instruction_literal(0x1ad91bu);', hook() + 's.instruction_literal(0x1ad91bu);', 1)


def validate_route(source, canonical):
    layout = re.findall(re.escape(STATE) + r'.*?\n};\nusing WorldState=LiveState;', source, flags=re.S)
    if len(layout) != 1 or digest(layout[0]) != STATE_PIN:
        raise ValueError('Changed Sandbox entry storage')
    if digest(function(source, 'source_run_sandbox_special_tu15')) != PUBLIC:
        raise ValueError('Changed Sandbox public route')
    if canonical:
        if digest(dispatcher(source)[0]) != CANONICAL_PIN:
            raise ValueError('Changed Sandbox canonical dispatch')
    elif digest(function(source, 'dispatch')) != ROUTE:
        raise ValueError('Changed Sandbox prepared dispatch')
    for name, hashes in PINS.items():
        current = body(source, name)
        if digest(current) != hashes[0 if canonical else 1]:
            raise ValueError('Changed Sandbox firing owner ' + name)
        if canonical:
            require_selected_identity(source, current, {RESOLVER_PIN})


def install(canonical, prepared):
    validate_route(canonical, True)
    prior = prepared
    if HEADER in prepared:
        prior = prior.replace(HEADER, '', 1).replace(STATE + ALIAS, STATE, 1).replace(hook(), '', 1)
        for pc in CONTINUATIONS:
            prior = prior.replace(label(pc), label(pc).split('\n')[1], 1)
    validate_route(prior, False)
    aim = body(prior, '1ad7f0')
    bound = prior.replace(STATE, STATE + ALIAS, 1).replace(aim, bind_aim(aim), 1)
    at = prepared.index(HEADER) if HEADER in prepared else 0
    bound = bound[:at] + HEADER + bound[at:]
    if HEADER in prepared and prepared != bound:
        raise ValueError('Inconsistent Sandbox firing route')
    return bound, OWNERS
