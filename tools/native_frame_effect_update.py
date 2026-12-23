"""Bind authentic CombatAction and DeathCycle effect entries to one register file."""
from hashlib import sha256
from pathlib import Path
import re


COMBAT = '980ce3a373bfa35a05fbb75d9dcdaae189f264c1e93aee09cdbaa9f50863e995'
DEATH = 'd7539dd9ba2f1f9e13131c1cef6c4779d5e816e416a8029978b84bf74bc4b8fa'
STATE = 'b74ea574f7d3366504b838721cad7858641d1be3590b08bec61f05acac66a171'
HEADER = 'physics/runtime/native_tu15_frame_effect_update_state.hpp'
SHARED = '::halo2::native_frame_effect_update::SharedState'
CALLER = (
    'halo2::native_tu15_leaves::kernel_179cd0(io,m,[](auto &r){run_16ea60(r);},'
    '[](auto &r){dispatch(r,0x17c370u,0x179d18u,false);},'
    '[](auto &r){dispatch(r,0x17c5c0u,0x179d21u,false);},'
    '[](auto &r){dispatch(r,0x17a380u,0x179d59u,false);},'
    '[](auto &r){dispatch(r,0x17c140u,0x179d6fu,false);});'
)


def digest(text):
    return sha256(text.encode()).hexdigest()


def state(text):
    match = re.findall(r'^struct LiveState : physics_world_runtime_detail::WorldState \{.*?'
                       r'^\};\nusing WorldState=LiveState;\n', text, re.M | re.S)
    if len(match) != 1 or digest(match[0]) != STATE:
        raise ValueError('Changed TU1.5 private effect register file')
    return match[0]


def export(name, entry):
    return f"""
const native_frame_effect_update::Binding native_frame_effect_update::{name}{{
    [] {{
        return !::halo2::native_effect_{name}_detail::reference_mode() &&
               !::halo2::native_effect_{name}_detail::verify_mode();
    }},
    []({SHARED} &s, const native_frame_effect_update::Inputs &input) {{
        native_frame_effect_update::Entry binding(s, input);
        ::halo2::run_{entry}(s);
    }}
}};
"""


def install(canonical, prepared):
    pin = digest(canonical)
    if pin not in (COMBAT, DEATH) or HEADER in prepared:
        raise ValueError('Unsupported or repeated effect update binding')
    original = state(canonical)
    shared = original.split('};\nusing WorldState=')[0].replace(
        'struct LiveState :', 'struct SharedState :').replace(
        'physics_world_runtime_detail::', '::halo2::physics_world_runtime_detail::')
    definition = (Path(__file__).resolve().parents[1] / 'src' / HEADER).read_text()
    if (state(prepared) != original or
            definition.count(shared + '\n    const Inputs *effect_input{};\n'
                             '    const native_frame_mopp_ray::Program *ray_input{};\n};') != 1):
        raise ValueError('Shared effect register implementation differs from its owners')

    dispatcher = re.findall(r'^static void dispatch\(WorldState &s,[^\n]+', prepared, re.M)
    if len(dispatcher) != 1 or not dispatcher[0].endswith('s.required(site,target,tail);}'):
        raise ValueError('Changed TU1.5 required effect route')
    external = ('17c370', '17c5c0', '17a380', '17c140')
    if pin == COMBAT:
        # Keep both the original private type and its independent thread-local
        # replay specialization, with an actual SharedState base subobject.
        alias = (f'struct LiveState : {SHARED} {{\n    using {SHARED}::SharedState;\n}};\n'
                 f'static_assert(sizeof(LiveState)==sizeof({SHARED}));\n')
        if prepared.count(CALLER) != 1:
            raise ValueError('Changed 179CD0 child route')
    else:
        alias = f'using LiveState={SHARED};\n'
        external = ('bcdf0', 'bcfb0', 'bcb70', 'bcd80', '3ddc0', '3eb10', '11e780', '158290')
        for child in ('17c370', '17c5c0', '17a0f0', '17a1a0', '17a380', '17a4a0', '17c330', '11e7b0',
                      '17beb0', '17bd40', '17bb10'):
            if dispatcher[0].count(f'if(target==0x{child}u){{run_{child}(s);return;}}') != 1:
                raise ValueError('Changed local effect route ' + child)
        exports = ''
        for name, entry in (('follow', '17c370'), ('activity', '17c5c0')):
            bridge = ('switch(halo2::native_observed_effect::enter([&]{return halo2::native_effect_' +
                      name + '_detail::bridge<true>(s,[](auto &v){native_frame_misc_reference_' +
                      entry + '(v);},' + ('\n        ' if name == 'activity' else '') +
                      '[](auto &v,std::uint32_t target,std::uint32_t site){dispatch(v,target,site,false);},true);})){')
            if prepared.count('static void run_' + entry + '(WorldState &s) {\n'
                              '    // BEGIN native frame misc ' + entry + '\n    ' + bridge) != 1:
                raise ValueError('Changed prepared effect entry ' + entry)
            exports += export(name, entry)
        # The observed firing adapter can only accept a qualified birth
        # observer. An unobserved World must retain the 17BEB0 parts owner,
        # its two local children and its external 158290 dispatch.
        bridge = '''    // BEGIN native frame misc 17beb0
    if(halo2::native_effect_parts_detail::bridge(s,[](auto &v){native_frame_misc_reference_17beb0(v);},
        [](auto &v,std::uint32_t target,std::uint32_t site){dispatch(v,target,site,false);},
        [](auto &v){run_17bd40(v);},[](auto &v){run_17bb10(v);}))return;
    // END native frame misc 17beb0'''
        if (prepared.count(bridge) != 1 or prepared.count('case 0x17beb0u:run_17beb0(s);break;') != 1):
            raise ValueError('Changed prepared effect parts entry 17BEB0')
        exports += export('parts', '17beb0')
        marker = '} // namespace\nvoid source_run_death_cycle_runtime_tu15('
        if prepared.count(marker) != 1:
            raise ValueError('Ambiguous DeathCycle namespace')
        prepared = prepared.replace(marker, marker.replace('\n', '\n' + exports, 1), 1)
    for child in external:
        if 'target==0x' + child + 'u' in dispatcher[0]:
            raise ValueError('Changed external effect route ' + child)

    # Neither the owner's body nor its original/reference controls change.
    prepared = prepared.replace(original, alias + 'using WorldState=LiveState;\n', 1)
    return f'#include "{HEADER}"\n' + prepared, []
