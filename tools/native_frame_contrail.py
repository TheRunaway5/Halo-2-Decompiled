"""Bind the TU1.5 contrail's private strip and launch continuations."""
import re

from native_model_marker_lookup_replacements import digest, function
from native_selected_operand_binding import require_selected_identity

HEADER = '#include "rendering/effects/native_tu15_frame_contrail.hpp"\n'
PUBLIC = 'source_run_contrail_geometry_tu15'
RESOLVER = '283936ee7575d531ee3e666a0c5bb449187e823128408bb05c793cc9c7a7752b'
PINS = {
    '42ce0': ('5b34a24a966c120865deb8624f13075ca7c3959b6803689285c9c39d2cf923af',
              '7ad292376b368ff3f3c66acc47bb12bb586c46180a652c987464170f7b5daebc'),
    '219330': ('25091c6e3f307d7fdb218f8759778e251d6121122e929fb47510c433e463aa59',
               '448029292c39f3e212a5142ef4f9b56b0bac44b94d43e58640fc0b5d27c4c77a'),
    '219e00': ('6e88331498dd28671b32e86bed231a71fa51cbe927ab695d74996ae595108fb2',
               'a7f00aa9053dc03d52e1afdfb2167d49a79b68982ad3e2502c34d8883189a078'),
    '42c40': ('39b98dc0928f8705995d001b00bff6c084dc2711f223a8b223623802de78208a',
              'a273375b7e0cf36501210c8c91f7d75acf8fb32ad2fba04f4c9f33cc79fd715f'),
    'bcd80': ('2734784434864e488284d940adfb5b86b2f45627209d1ea8dde74107f7ca4cd3',
              'cc09fc74d329f9b3c9de5c43d28d5aacaec2b51ef3e3877ee1e49bf9064a1b25'),
    '219e40': ('3e449b3757a1fc555778da0a949c64e210b98bd76aeeeae9bb68f0bfa57f3295',
               'de59634719803265cf308efd9e049a6e659ee271879056ac332e26713283673c'),
}
OWNERS = {
    '42ce0': 'TU1.5 strip generation with private orientation, light and fade calls',
    '219e00': 'TU1.5 tagged effect vector lookup with authored and default continuations',
}
PARTIAL = {
    '219330': ('TU1.5 launch, vector lookup, projection, required BSP query and status. '
               'The separate allocation loop retains its original instructions.')
}


def wrap(label, condition, code):
    before = 'L_native_contrail_' + label + ': ' + code
    after = ('L_native_contrail_' + label + ':\n'
             f'    if (!halo2::native_frame_contrail::{condition}) {{\n'
             f'        {code}\n    }}')
    return before, after


def lookup(kind, site, resume, entry, next_op):
    label = f'L_native_contrail_effect_{kind}_lookup:'
    call = f's.instruction_literal(0x{site}u); s.push(0x{site}u,0x{resume}u);run_{entry}(s);'
    step = f's.instruction_literal(0x{resume}u); {next_op}'
    return f'{label} {call}\n{step}', f'''{label}
    {{
        using namespace halo2::native_frame_contrail;
        switch (Effect{{s}}.lookup<Lookup::{kind}>(run_{entry})) {{
        case Resume::retained: break;
        case Resume::launch: goto L2193dd;
        case Resume::after_direct: goto L_native_effect_resume_direct;
        case Resume::after_tagged: goto L_native_effect_resume_tagged;
        }}
    }}
    {call}
L_native_effect_resume_{kind}: {step}'''


FACING = 'L_native_contrail_orientation_dispatch:'
TAGGED = 'static void run_219e00(WorldState &s) {\n'
PATCHES = {
    '42ce0': (
        (FACING, FACING + '''
    {
        using namespace halo2::native_frame_contrail;
        switch (Strip{s}.facing()) {
        case Facing::retained: break;
        case Facing::vertical: goto L430ce;
        case Facing::horizontal: goto L431c8;
        case Facing::camera: goto L432bd;
        case Facing::close: goto L436df;
        }
    }
   '''),
        wrap('object_color', 'Strip{s}.color()',
             's.instruction_literal(0x4303du); s.push(0x4303du,0x43042u);run_bcd80(s);'),
        wrap('view_fade', 'Strip{s}.fade(run_42c40)',
             's.instruction_literal(0x43573u); s.push(0x43573u,0x43578u);run_42c40(s);'),
    ),
    '219e00': (
        (TAGGED, TAGGED + '    if (halo2::native_frame_contrail::Effect{s}.standalone()) return;\n'),
        wrap('effect_lookup_call', 'Effect{s}.tagged_child(run_219e40)',
             's.instruction_literal(0x219e32u); s.push(0x219e32u,0x219e37u);run_219e40(s);'),
    ),
    '219330': (
        lookup('direct', '2193c0', '2193c5', '219e40', 'goto L2193dd;'),
        lookup('tagged', '2193d6', '2193db', '219e00', 's.set(3,s.reg(0,1,0),1,0);'),
        wrap('effect_projection_call', 'Effect{s}.locate()',
             's.instruction_literal(0x219884u); {const auto target=0x11e600u;'
             's.push(0x219884u,0x219889u);dispatch(s,target,0x219884u,false);}'),
    ),
}


def install(canonical, prepared):
    dispatch = ('4a1c3b4fca2b26d2fb93a2521aa2ae5ec61de44e7f79dc3b2e39c3ec4d835a26',
                '92df2964d9f5fde00a66a0f0f75e786adb6555f910f1bd5481cf45cdecc53740')
    for text, routing in zip((canonical, prepared), dispatch, strict=True):
        branch = re.findall(r'std::uint32_t canonical_branch\(.+\}\}', text)
        live = re.findall(r'struct LiveState : physics_world_runtime_detail::WorldState \{.*?using WorldState=LiveState;', text, re.S)
        if (len(branch) != 1 or digest(branch[0]) != '1dfb0405dee7d468654cb7533170170d0c6508e617879210fd36a9bd6e1c29a3'
                or len(live) != 1 or digest(live[0]) != '086a7e9e0eaa7ac687afb8b8094118d1211250698a0911a0beac4447b116ec46'
                or digest(function(text, PUBLIC)) != 'd55a56a6fbd73850623179c0ec69ab6b349780d293958dae8db7e1d92dad89b3'
                or digest(function(text, 'dispatch')) != routing):
            raise ValueError('Changed TU1.5 contrail dispatch')
    if prepared.count(HEADER) > 1:
        raise ValueError('Duplicate TU1.5 contrail binding')
    installed = HEADER in prepared
    for entry, (before, after) in PINS.items():
        owner = 'run_' + entry
        original = function(canonical, owner)
        if digest(original) != before:
            raise ValueError('Changed canonical TU1.5 contrail at ' + entry)
        require_selected_identity(canonical, original, {RESOLVER})
        current = function(prepared, owner)
        result = current
        for raw, bound in PATCHES.get(entry, ()):
            old, new = (bound, raw) if installed else (raw, bound)
            if result.count(old) != 1:
                raise ValueError('Changed TU1.5 contrail continuation at ' + entry)
            result = result.replace(old, new, 1)
        if digest(result if installed else current) != after:
            raise ValueError('Changed prepared TU1.5 contrail at ' + entry)
        if not installed:
            prepared = prepared.replace(current, result, 1)
    return prepared if installed else HEADER + prepared
