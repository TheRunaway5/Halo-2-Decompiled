"""Bind the eight actual-address TU1.5 CRC table and update copies."""

import re

from native_frame_misc_replacements import admitted, body, digest, markers, reference as replay_reference


PROVIDERS = (
    'source_run_recorded_animation_tu15', 'source_run_campaign_cinematic_tu15',
    'source_run_final_startup_storage_tu15', 'source_run_lens_draw_tu15',
    'source_run_render_object_startup_tu15', 'source_run_renderer_tail_storage_tu15',
    'source_run_map_world_support_tu15', 'source_run_ui_script_startup_tu15',
)
ENTRY = '166ae0'
PREPARED = 'f62d2f240de8f4f60671be9f83c290ef91623db7f5cc3c07213a73d6c23634a2'
INCLUDE = '#include "rendering/renderer/native_tu15_crc32_table_init.hpp"\n'
PARENT = '166a80'
PARENT_PREPARED = 'ad4347adadaa958e9f1375a5b7046e250bec4467c5a34a05f742ee24a8b87e6d'
PARENT_INCLUDE = '#include "physics/runtime/native_tu15_arena_crc32_update.hpp"\n'
EXTERNAL_PARENTS = {
    'source_run_physics_live_support_tu15': (
        '2076dbac8c44b77376c7af5f3d0d71953978cf2f8fdd1f037a40349125aef358', '1f4700', '1f472f', '1f4734'),
    'source_run_effect_particle_frame_tu15': (
        'fc4951ec618ffe24a0781f701aae66b341c8460a8b510b493e1b1ae5a18cc244', '22c440', '22c46f', '22c474'),
}
EXTERNAL_PREPARED = '53e88e83effb67be577bccb063186f87c9514cf2638b79f197e403f2da3a7e66'


def install_external_parents(canonical, output, *, literal):
    provider, = [name for name in EXTERNAL_PARENTS if f'void {name}(' in canonical]
    pin, caller, call_site, resume = EXTERNAL_PARENTS[provider]
    original = body(canonical, PARENT, complete_cfg=True)
    current = body(output, PARENT, complete_cfg=True)
    if (not original or digest(original) != pin or not current or
            digest(current) != (EXTERNAL_PREPARED if literal else pin) or not admitted(canonical, PARENT)):
        raise ValueError(f'{provider} original or prepared external CRC updater changed')

    for source in (canonical, output):
        parent = body(source, PARENT, complete_cfg=True)
        outer = body(source, caller, complete_cfg=True)
        public = re.search(rf'^void {provider}\(.*?^}}', source, re.M | re.S)
        dispatch = re.search(r'^static void dispatch\(WorldState &s,[^\n]+', source, re.M)
        call_push = rf's\.push\(0x{call_site}u,(?:selected\()?0x{resume}u(?:,s\.image\))?\);run_166a80\(s\);'
        if (not dispatch or '166ae0' in dispatch[0] or 's.required(site,target,tail);' not in dispatch[0] or
                body(source, ENTRY) or parent[0].count('dispatch(s,target,0x166a96u,false);') != 1 or
                not outer or len(re.findall(call_push, outer[0])) != 1 or not public or
                'constexpr auto image=SourcePhysicsContactImage::TitleUpdate15;' not in public[0] or
                public[0].count(f'case 0x{caller}u:run_{caller}(s);break;') != 1 or
                public[0].count('case 0x166a80u:run_166a80(s);break;') != 1):
            raise ValueError(f'{provider} external CRC initializer route changed')

    tag = 'true' if literal else 'false'
    wrapper = f'''static void run_166a80(WorldState &s) {{
    halo2::native_arena_crc32_update::run_required_tu15<{tag}>(s);
}}'''
    output = output[:current.start()] + wrapper + output[current.end():]
    if literal:
        begin, end, _, _ = markers(PARENT)
        if output.count(begin) != 1 or output.count(end) != 1:
            raise ValueError(f'{provider} historical external CRC reference markers changed')
        first = output.index(begin)
        last = output.index(end, first) + len(end)
        output = output[:first] + output[last:]
    return PARENT_INCLUDE + output, {
        PARENT: dict(image='TitleUpdate15', original_body_sha256=pin, observation_sites=29,
                     literal_callbacks=literal, outer_caller=caller, outer_call_site=call_site,
                     required_child='166ae0', required_child_site='166a96', required_child_resume='166a9b'),
    }


def install(canonical, output, *, literal, test_reference=False):
    provider, = [name for name in PROVIDERS if f'void {name}(' in canonical]
    original = body(canonical, ENTRY, complete_cfg=True)
    current = body(output, ENTRY, complete_cfg=True)
    parent_original = body(canonical, PARENT, complete_cfg=True)
    parent_current = body(output, PARENT, complete_cfg=True)
    if not all((original, current, parent_original, parent_current,
                admitted(canonical, ENTRY), admitted(canonical, PARENT))):
        raise ValueError('Expected the original TU1.5 CRC initializer and local updater')
    if digest(current) != (PREPARED if literal else digest(original)):
        raise ValueError(f'{provider} prepared CRC initializer changed')
    if digest(parent_current) != (PARENT_PREPARED if literal else digest(parent_original)):
        raise ValueError(f'{provider} prepared CRC updater changed')
    for text in (canonical, output):
        caller = body(text, '166a80', complete_cfg=True)
        public = re.search(rf'^void {provider}\(.*?^}}', text, re.M | re.S)
        if (not caller or caller[0].count('run_166ae0(s);') != 1 or not public or
                'constexpr auto image=SourcePhysicsContactImage::TitleUpdate15;' not in public[0] or
                public[0].count('case 0x166ae0u:run_166ae0(s);break;') != 1 or
                public[0].count('case 0x166a80u:run_166a80(s);break;') != 1):
            raise ValueError(f'{provider} original local or public CRC route changed')

    reference = original[0].replace('run_166ae0(', 'native_crc32_table_original_166ae0(', 1)
    tag = 'true' if literal else 'false'
    reference_route = '''
    namespace crc = halo2::native_crc32_table_init_detail;
    if (crc::reference_mode()) { native_crc32_table_original_166ae0(s); return; }
    if (crc::verify_mode() && crc::bridge(s, native_crc32_table_original_166ae0)) return;
''' if test_reference else ''
    wrapper = f'''static void run_166ae0(WorldState &s) {{
{reference_route}
    halo2::native_crc32_table_init_detail::run<{tag}>(s);
}}'''
    if test_reference:
        wrapper = reference + '\n' + wrapper
    output = output[:current.start()] + wrapper + output[current.end():]
    parent_reference = parent_original[0].replace('run_166a80(', 'native_crc32_update_original_166a80(', 1)
    parent_reference_route = '''
    namespace crc = halo2::native_crc32_update_detail;
    if (crc::reference_mode()) { native_crc32_update_original_166a80(s); return; }
    if (crc::verify_mode() && crc::bridge(s, native_frame_misc_reference_166a80, run_166ae0)) return;
''' if test_reference else ''
    parent_wrapper = f'''static void run_166a80(WorldState &s) {{
{parent_reference_route}
    halo2::native_arena_crc32_update::run<{tag}, 0x13e0u>(s, run_166ae0);
}}'''
    diagnostic_include = '#include "rendering/renderer/native_tu15_crc32_update.hpp"\n'
    if test_reference:
        declaration = 'static void run_166ae0(WorldState &);'
        assert output.count(declaration) == 1
        parent_wrapper = replay_reference(PARENT, parent_original) + parent_reference + '\n' + parent_wrapper
    output = output[:parent_current.start()] + parent_wrapper + output[parent_current.end():]
    if literal:
        for entry in (ENTRY, PARENT):
            begin, end, _, _ = markers(entry)
            if output.count(begin) != 1 or output.count(end) != 1:
                raise ValueError(f'{provider} historical CRC reference {entry} markers changed')
            first = output.index(begin)
            last = output.index(end, first) + len(end)
            output = output[:first] + output[last:]
    if INCLUDE not in output:
        output = INCLUDE + output
    parent_wrapper_include = diagnostic_include if test_reference and diagnostic_include not in output else ''
    return PARENT_INCLUDE + parent_wrapper_include + output, {
        entry: dict(image='TitleUpdate15', original_body_sha256=digest(source), observation_sites=sites,
                    literal_callbacks=literal, test_reference_emitted=test_reference)
        for entry, source, sites in ((ENTRY, original, 23), (PARENT, parent_original, 29))
    }
