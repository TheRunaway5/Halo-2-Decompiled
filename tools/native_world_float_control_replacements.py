"""Pin both TU1.5 CRT control families and each owner's image selector."""
import hashlib
import re

INCLUDE = '#include "physics/runtime/native_tu15_world_float_controls.hpp"\n'
STATES = {'world': 'ObservedWorldState', 'math': 'MathState'}
ENTRIES = ('3276fc', '32778e', '32781c', '327855', '327866')
PINS = {
    'world': {
        'selector': '20de37b96fc56e19b3ec67f5a2e7aedebe84b001436654380330b4704430f0f2',
        '3276fc': '919ffb7cbad2c33758060cf00374c296e9283a4af465c837c757858eba15b79b',
        '32778e': '6127f6d069fe37e918bfcfdefecf8db2b90b664a7a913f4724d6956b63ab876d',
        '32781c': '15854128d69d359a094b3f7d6baeeb2e98eb472124512f6a797ebc3b51d1a2b3',
        '327855': '8231042340ef84988cc5859de739d19f53b54b747d5f54254fc9bad3dbddbe0f',
        '327866': 'e96899a51ce31fb676561d58a6c15e207a5013dfc4bb67307c705ba6f3117852',
    },
    'math': {
        'selector': 'e619fa5505d32593b7c76e8c653ce60b5b044a75ed979d996344a806483f41c2',
        '3276fc': '5dd1572a1d0e5499850d41a2dfd284b4728419df94f3fe33db68bc658d96af28',
        '32778e': '46b687437a8c77eac8f06209b0e1fea13de9687dd59cbe7ae4ada026ec0fff06',
        '32781c': 'b48b6c5a6473ca9e927500f4c250c94ec0e3d04d504f6fe897ec358cb429d398',
        '327855': '0a1e4a5db35b48f03a47929953af989a8dfb6f6ff036d2579d02bc68eaca387c',
        '327866': '0718598fc255f15e7027c256b305e5ec7bc2fe7e2a1455d6665ba6b8efd5c5d7',
    },
}
OBSERVATION = """std::uint32_t world_observation_pc(std::uint32_t disc,std::uint32_t tu15,
    const ObservedWorldState &state) {
    return state.selected_observation_pcs && state.image==SourcePhysicsContactImage::TitleUpdate15?tu15:disc;
}"""


def body(source, unit, name):
    opening = 'static void run_' + name + '(' + STATES[unit] + ' &s) {'
    return re.search('^' + re.escape(opening) + r'.*?\n\}', source, re.M | re.S)


def prefix(unit, name):
    ops = {'3276fc': 'decode()', '32778e': 'encode()', '32781c': 'status()'}
    if unit == 'world':
        ops.update({
            '327855': 'clear([&]{s.require_x87();source_clear_exceptions(s);})',
            '327866': 'update([]{source_wait();},[&]{s.require_x87();return source_control_word();},'
                      '[&](auto p){s.require_x87();source_load_control_word(std::uint16_t(r(s.memory,p,2)));})',
        })
    else:
        ops.update({
            '327855': 'clear([&]{source_load_x87_exception_flags(0);s.fp.status&=~0x80ffu;})',
            '327866': 'update([]{},[]{return control_word();},'
                      '[&](auto p){load_control_word(std::uint16_t(r(s.memory,p,2)));})',
        })
    return ('\n    if(halo2::native_world_float_controls::admitted(s.image))\n'
            '        return halo2::native_world_float_controls::Call{s}.' + ops[name] + ';')


def install(canonical, emitted):
    if INCLUDE in emitted:
        return emitted, []
    unit = next((key for key, state in STATES.items()
                 if f'static void run_327866({state} &s)' in canonical), None)
    if not unit or (unit == 'world' and OBSERVATION not in canonical):
        return emitted, []
    selector = re.search(r'^std::uint32_t selected\([^\n]+', canonical, re.M)
    if not selector or hashlib.sha256(selector[0].encode()).hexdigest() != PINS[unit]['selector']:
        return emitted, []
    # The update and clear parents inline their own two exact child paths.
    # A missing or changed child disqualifies the entire family.
    edits = []
    for name in ENTRIES:
        original, current = body(canonical, unit, name), body(emitted, unit, name)
        if not original or not current or hashlib.sha256(original[0].encode()).hexdigest() != PINS[unit][name]:
            return emitted, []
        edits.append((emitted.index('{', current.start()) + 1, prefix(unit, name)))
    for pos, addition in sorted(edits, reverse=True):
        emitted = emitted[:pos] + addition + emitted[pos:]
    return INCLUDE + emitted, list(ENTRIES)
