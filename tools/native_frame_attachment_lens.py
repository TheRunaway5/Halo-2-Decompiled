"""Bind the prepared attachment caller to the existing lens TU and its real children."""
from hashlib import sha256
import re

CANONICAL = 'aa92d0a705b88ff3288708d70d63dfc881baec8e1c0cf9637716a32877903b7d'
HEADER = ('#include "physics/runtime/native_tu15_frame_attachment_lens.hpp"\n'
          '#include "physics/runtime/native_tu15_frame_marked_submission.hpp"\n')
BINDING = """
const native_frame_attachment::LensChildren native_frame_attachment::submit_lens{
    run_3e9b0,
    [](physics_world_runtime_detail::WorldState &s,const native_frame_attachment::LensInputs &input) {
        run_2db80(s,&input);
    }
};
const native_frame_marked_submission::Binding native_frame_marked_submission::submit{
    [] {
        return !native_effect_attachment_submit_detail::reference_mode() &&
               !native_effect_attachment_submit_detail::verify_mode();
    },
    [](physics_world_runtime_detail::WorldState &s,const native_frame_marked_submission::Inputs &input) {
        run_17c710(s,&input);
    }
};
"""


def install(canonical, prepared):
    if sha256(canonical.encode()).hexdigest() != CANONICAL or any(line in prepared for line in HEADER.splitlines()):
        raise ValueError('TU1.5 attachment lens source changed or already bound')
    # The two generated units have distinct private LiveState subclasses.
    # This lens bank uses none of the unknown-MMX extensions. Borrow the
    # common WorldState directly without a sibling cast or a register copy.
    extensions = ('unordered_compare_and_pop|partial|set_partial|set_mmx|mmx_low_dword|'
                  'unpack_mmx_words|shift_mmx_dwords|emms|partial_known|partial_valid')
    if re.search(r'\.(?:' + extensions + r')\b', prepared):
        raise ValueError('TU1.5 attachment lens requires private state')
    declaration = 'static void run_2db80(WorldState &);'
    definition = 'static void run_2db80(WorldState &s) {'
    bridge = ('if(halo2::native_lens_request_detail::bridge(s,[](auto &v){native_frame_misc_reference_2db80(v);},'
              '[](auto &v){run_2e210(v);},\n        [](auto &v){run_20990(v);},[](auto &v){run_20b20(v);}))return;')
    attachment = ('if(halo2::native_effect_attachment_submit_detail::bridge(s,'
                  '[](auto &v){native_frame_misc_reference_17c710(v);},\n'
                  '        [](auto &v,std::uint32_t target,std::uint32_t site){dispatch(v,target,site,false);},\n'
                  '        [](auto &v,std::uint32_t target){switch(target){case 0x3e9b0u:run_3e9b0(v);break;'
                  'case 0x2db80u:run_2db80(v);break;default:throw std::logic_error("Unbound 17c710 direct child");}}))return;')
    marker = '} // namespace\nvoid source_run_lens_flare_tu15('
    changes = (
        ('using WorldState=LiveState;', 'using WorldState=physics_world_runtime_detail::WorldState;'),
        (declaration, 'static void run_2db80(WorldState &,const native_frame_attachment::LensInputs * = nullptr);'),
        (definition, 'static void run_2db80(WorldState &s,const native_frame_attachment::LensInputs *input) {'),
        (bridge, bridge.replace(';}))return;', ';},input))return;')),
        ('static void run_17c710(WorldState &);',
         'static void run_17c710(WorldState &,const native_frame_marked_submission::Inputs * = nullptr);'),
        ('static void run_17c710(WorldState &s) {',
         'static void run_17c710(WorldState &s,const native_frame_marked_submission::Inputs *input) {'),
        (attachment, attachment.replace('}}))return;', '}},input))return;')),
        (marker, marker.replace('\n', '\n' + BINDING, 1)),
    )
    for before, after in changes:
        if prepared.count(before) != 1 or after == before:
            raise ValueError('TU1.5 attachment lens binding changed: ' + before[:60])
        prepared = prepared.replace(before, after, 1)
    # No new function owner. The same 17C710, 3E9B0 and 2DB80 bodies retain their
    # own reference controls, accounting scopes and local child routes.
    return HEADER + prepared, []
