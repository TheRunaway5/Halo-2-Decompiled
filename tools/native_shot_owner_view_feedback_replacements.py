"""Bind TU1.5's firing view feedback and common angle limits."""

import re

from native_model_marker_lookup_replacements import digest, function
from native_projectile_launch_frame_replacements import CALLBACK
from native_sandbox_dispatch_preservation import RESOLVER_PIN
from native_selected_operand_binding import require_selected_identity


OWNER = 'run_18a300'
INCLUDE = '#include "gameplay/weapons/native_tu15_shot_owner_view_feedback.hpp"\n'
CONTEXT = 'run_189fd0'
CONTEXT_CANONICAL = '096373cb09e0668078d5becafc4a1cdfb3edfad08724f0c215baacfebbc3919d'
CONTEXT_PREPARED = 'ab5fe27f3def44a7197732e1884e1a0ee18ae4de1ab002aa7b7e0a2459ec92be'
CONTEXT_NATIVE = '''static void run_189fd0(WorldState &s) {
    halo2::native_tu15_shot_owner_view_feedback::resolve_context(s,
        [](WorldState &live) { run_cd4a0(live); },
        [](WorldState &live) { run_bbf20(live); });
}'''
NATIVE = '''    halo2::native_tu15_shot_owner_view_feedback::Feedback feedback{
        halo2::native_tu15_weapon_reload::Frame<WorldState>{s},
        [](WorldState &live, std::uint32_t target, std::uint32_t site) {
            if (target == 0xbad60u) run_bad60(live);
            else dispatch(live,target,site,false);
        }};
    if (feedback.apply_horizontal_delta()) goto L18a505;
'''


def label(entry):
    return '^L' + entry + ':'


def pc(entry):
    return rf'^{CALLBACK}\(0x{entry}u\)'


STAGES = (
    (pc('18a300'), pc('18a37b'), '18a300',
     'f46760a891651fce077d5b5e9749dbdc931afd73a04dea0c68ea6c9cc1fdbb03',
     '5fa0e5dda26a0de39d656028bf6201fd57414ffd3c155b58a1d378de6801c729', NATIVE),
    (pc('18a37b'), label('18a3dd'), '18a37b',
     'a52813dbe3ce229a75abf29971d070d008d115279a6e6cc091065f82b998cc96',
     'd47278b72ca64088efb44b7cb994ebbb2d8cd03b2a5fa3facf1e2c6d1dd755b2',
     '    if (!feedback.has_authored_yaw_limits()) goto L18a514;\n'),
    (label('18a3dd'), label('18a505'), '18a3dd',
     '4584a8169a6939c1539e9147a4bde87d2942db2cd746aa4223507b01763dccf7',
     '3a6d5909fd48e6d730a973bd6d9c06d4160d1ac50a460bb8ca251e0d6b8cf73d',
     'L18a3dd:\n    if (feedback.constrain_authored_yaw(native_single_spill, native_fpatan)) goto L18a50f;\n'
     '    goto L18a51c;\n'),
    (label('18a505'), label('18a50f'), '18a505',
     'c442f677d284a76d1e83bd4023a8214cb14fabde6bf8d26d4cbeb492ca5bd744',
     '9bd4785410baee5499f08c5ef8ecd61702119e04d9719929ebe60a9722876734',
     'L18a505:\n    feedback.yaw_period_without_marker();\n    goto L18a51d;\n'),
    (label('18a50f'), label('18a514'), '18a50f',
     'ac58f553a920e406294ce6e3a850d0427d2720bc5809576827f8b0da9885f9fc',
     '72aa1fa7d3175bbd86e5dc909a7641617a377f921e6f7f4f2d262c6537d2d2ed',
     'L18a50f:\n    feedback.reset_vertical_reference();\n    goto L18a51c;\n'),
    (label('18a514'), label('18a51c'), '18a514',
     '2210b1cd4842137d9991cee3b8be02d1a2a66bb5f95d51ebedc6229045a2cf76',
     'c6c9a2bfcc22f09d811369eda8875870c71c931ccbbe978314ce58a6f9e7b30a',
     'L18a514:\n    feedback.default_yaw_period();\n'),
    (label('18a51c'), label('18a51d'), '18a51c',
     '1d745cd9da9e10c2de026e4bfd7c4df1c440461d520949e43ed6b02806aaf530',
     'e2a346be913d754560e75a7c264912409b3213002bdfcac4e5a3ee2cface9bbd',
     'L18a51c:\n    feedback.restore_yaw_marker();\n'),
    (label('18a51d'), pc('18a571'), '18a51d',
     '9fedcfbd9d05d72d3d67d8283f0ebb1ff3490c257481143c52a0acf5cddfad80',
     '7e70f1cafa57f4db80bbcab175eb58507f67e4930402f20f7009b4f1d9d9612d',
     'L18a51d:\n    if (!feedback.wrap_yaw_and_admit_vertical()) goto L18a763;\n'),
    (pc('18a571'), label('18a5af'), '18a571',
     '7398365c8e838a134858ed90c285d855cdd9e3096b1dfb3a02c934c4d84317e8',
     '9d598a23e0590d8d51d789cff34283b4f23dd4aac274f82324c4eb328d07f734',
     '    if (!feedback.has_authored_vertical_limits()) goto L18a6ac;\n'),
    (label('18a5af'), label('18a6ac'), '18a5af',
     'cab0cd66d859eaba58280f3a548738726fbbc3f2277318f39706e50b5c6b7ea2',
     '0e7060c8f946d2a7082bbbc635086c44d80a38b105b350104a35039a2a9ef63a',
     'L18a5af:\n    feedback.constrain_authored_vertical(native_single_spill, native_fsin, native_fcos);\n'),
    (label('18a6ac'), label('18a6c0'), '18a6ac',
     '2406d87b85e415ec6dcf4cd78b6494bb227af6d4c56727d68b21173c97120e52',
     'c9b6f7e28030b02e86d9bff8699d607e8d66d76a1ae225514d91d7182946efcd',
     'L18a6ac:\n    if (!feedback.needs_vertical_accumulation()) goto L18a763;\n'),
    (label('18a6c0'), label('18a763'), '18a6c0',
     '2cac60ab2e68e4cccf86eb0b1df5b34abc82d615398df25703b7508f78ba1876',
     'f2a87372cee66ba4faf9daeb680a86e6be912a4010dd5893e980a53eb1b5ba7e',
     'L18a6c0:\n    feedback.accumulate_vertical_delta(native_single_spill);\n'),
    (label('18a763'), '^throw std::', '18a763',
     '6c6014873ab22e5a275a032df672da2d172a3abf863e76e6b68bea94930fe9d8',
     'bb2b424453e3417ce1fce20cf84188547ea0bdc9d06dbcc0e8f7cd3d95a9e64b',
     'L18a763:\n    feedback.smooth_view_limits_and_finish();\n    return;\n'),
)


def install(canonical, prepared):
    original = function(canonical, OWNER)
    current = function(prepared, OWNER)
    installed = INCLUDE in prepared
    for start, end, entry, original_pin, prepared_pin, native in STAGES:
        pattern = re.compile(start + r'[\s\S]*?(?=' + end + ')', re.M)
        source, = pattern.findall(original)
        require_selected_identity(canonical, source, {RESOLVER_PIN})
        if digest(source) != original_pin:
            raise ValueError(f'Canonical TU1.5 view feedback phase {entry} changed')
        labels = set(re.findall(r'^(L[0-9a-f]+):', source, re.M)) - {'L' + entry}
        outer = original.replace(source, '', 1)
        if any(f'goto {target};' in outer for target in labels):
            raise ValueError(f'TU1.5 view feedback phase {entry} acquired another entry')
        if installed:
            if current.count(native) != 1:
                raise ValueError(f'TU1.5 view feedback phase {entry} is partially installed')
        else:
            span, = pattern.findall(current)
            if digest(span) != prepared_pin or prepared.count(span) != 1:
                raise ValueError(f'Prepared TU1.5 view feedback phase {entry} changed')
            prepared = prepared.replace(span, native, 1)
    if re.search(CALLBACK + r'\(|\bs\.(?:try_)?pop_registers[<(]', function(prepared, OWNER)):
        raise ValueError('TU1.5 view feedback retains literal instructions')
    return (prepared if installed else INCLUDE + prepared), ['18a300']


def install_context(canonical, prepared):
    if digest(function(canonical, CONTEXT)) != CONTEXT_CANONICAL:
        raise ValueError('Canonical TU1.5 seat look context changed')
    current = function(prepared, CONTEXT)
    if current == CONTEXT_NATIVE and prepared.count(INCLUDE) == 1:
        return prepared, ['189fd0']
    if digest(current) != CONTEXT_PREPARED or prepared.count(current) != 1 or INCLUDE in prepared:
        raise ValueError('Prepared TU1.5 seat look context changed')
    return INCLUDE + prepared.replace(current, CONTEXT_NATIVE, 1), ['189fd0']
