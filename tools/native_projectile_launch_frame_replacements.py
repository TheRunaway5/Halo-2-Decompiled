"""Bind initiation of the TU1.5 pending-barrel projectile launch."""

import re

from native_model_marker_lookup_replacements import digest, function
from native_sandbox_dispatch_preservation import RESOLVER_PIN
from native_selected_operand_binding import require_selected_identity


INCLUDE = '#include "gameplay/weapons/native_tu15_projectile_launch_frame.hpp"\n'
OWNER = 'run_109220'
CALLBACK = r'(?:s\.instruction_literal|if\(s\.services\.instruction\)\{s\.services\.instruction)'
OPENING = re.compile(rf'^{CALLBACK}\(0x109220u\)[\s\S]*?(?=^L10938f:)', re.M)
CANONICAL = '7ef1985c31c8f3f0669a93c43f8eafd0ba4b086b0532e3df6b1c96d07023f281'
PREPARED = '0803f2e496a770c399fabb410be2d4df52636cf4b695d4c88727b73279e85be1'
NATIVE = '''    halo2::native_tu15_projectile_launch_frame::LaunchFrame launch_frame{s,
        [](WorldState &value, std::uint32_t target, std::uint32_t site) {
            switch (target) {
            case 0x106be0u: run_106be0(value); return;
            case 0x106760u: run_106760(value); return;
            case 0xd39d0u: run_d39d0(value); return;
            case 0xbad60u: run_bad60(value); return;
            case 0xb9960u: run_b9960(value); return;
            case 0xca770u: run_ca770(value); return;
            case 0x10eeb0u: run_10eeb0(value); return;
            case 0xcd4a0u: run_cd4a0(value); return;
            case 0xbcf70u: run_bcf70(value); return;
            case 0x16d620u: run_16d620(value); return;
            case 0x10b4b0u: run_10b4b0(value); return;
            case 0x10b3d0u: run_10b3d0(value); return;
            case 0x1ad7f0u: run_1ad7f0(value); return;
            case 0x206090u: run_206090(value); return;
            case 0x15f6e0u: run_15f6e0(value); return;
            case 0x148e20u: run_148e20(value); return;
            case 0x10a680u: run_10a680(value); return;
            case 0xbac30u: run_bac30(value); return;
            case 0x145070u: run_145070(value); return;
            case 0xbc330u: run_bc330(value); return;
            case 0xd91d0u: run_d91d0(value); return;
            case 0xb1f80u: run_b1f80(value); return;
            default: dispatch(value,target,site,false); return;
            }
        }};
    launch_frame.enter();
'''
MUZZLES = re.compile(r'^L10938f:[\s\S]*?(?=^L1094bb:)', re.M)
MUZZLES_NATIVE = 'L10938f:\n    launch_frame.select_muzzle_set();\n'
REPORTING = re.compile(r'^L1094bb:[\s\S]*?(?=^L109527:)', re.M)
LOOP = re.compile(r'^L109527:[\s\S]*?(?=^L109550:)', re.M)
ADMISSION = re.compile(r'^L109550:[\s\S]*?(?=^L1095c5:)', re.M)
TRANSFORM = re.compile(rf'^L1095c5:[\s\S]*?(?=^{CALLBACK}\(0x109626u\))', re.M)
SHOOTER = re.compile(rf'^{CALLBACK}\(0x109626u\)[\s\S]*?(?=^L10973d:)', re.M)
SHOOTER_MOTION = re.compile(r'^L10973d:[\s\S]*?(?=^L1097d2:)', re.M)
MUZZLE_POSITION = re.compile(r'^L1097d2:[\s\S]*?(?=^L109878:)', re.M)
PLAYER_AIM = re.compile(r'^L109878:[\s\S]*?(?=^L109960:)', re.M)
NON_PLAYER_AIM = re.compile(r'^L109960:[\s\S]*?(?=^L109a07:)', re.M)
UNOWNED_BARREL = re.compile(r'^L109a07:[\s\S]*?(?=^L109a0b:)', re.M)
AIM_DIRECTION = re.compile(r'^L109a0b:[\s\S]*?(?=^L109a1d:)', re.M)
MUZZLE_VELOCITY_GATE = re.compile(rf'^L109a1d:[\s\S]*?(?=^{CALLBACK}\(0x109a3cu\))', re.M)
MUZZLE_VELOCITY = re.compile(rf'^{CALLBACK}\(0x109a3cu\)[\s\S]*?(?=^L109ce2:)', re.M)
SELECT_PROJECTILE = re.compile(r'^L109ce2:[\s\S]*?(?=^L109d30:)', re.M)
PROJECTILE = re.compile(r'^L109d30:[\s\S]*?(?=^L109d90:)', re.M)
PLACEMENT = re.compile(r'^L109d90:[\s\S]*?(?=^L109e5c:)', re.M)
SPREAD_PARAMETERS = re.compile(r'^L109e5c:[\s\S]*?(?=^L109f28:)', re.M)
SPREAD = re.compile(r'^L109f28:[\s\S]*?(?=^L109f84:)', re.M)
SPREAD_AXIS = re.compile(r'^L109f84:[\s\S]*?(?=^L10a114:)', re.M)
SPREAD_ROTATION = re.compile(
    rf'^L10a114:[\s\S]*?(?=^{CALLBACK}\(0x10a13bu\)|^ +halo2::native_projectile_spawn_velocity::prepare)', re.M)
ATTACHMENT = re.compile(rf'^{CALLBACK}\(0x10a39au\)[\s\S]*?(?=^L10a49a:)', re.M)
BARREL_RESTORE = re.compile(r'^L10a49a:[\s\S]*?(?=^L10a49e:)', re.M)
PROJECTILE_ADVANCE = re.compile(r'^L10a49e:[\s\S]*?(?=^L10a4b2:)', re.M)
EFFECT_GATE = re.compile(rf'^L10a4b2:[\s\S]*?(?=^{CALLBACK}\(0x10a4d5u\))', re.M)
BARREL_EFFECT = re.compile(rf'^{CALLBACK}\(0x10a4d5u\)[\s\S]*?(?=^L10a61e:)', re.M)
MUZZLE_ADVANCE = re.compile(r'^L10a61e:[\s\S]*?(?=^L10a63a:)', re.M)
FINISH = re.compile(r'^L10a63a:[\s\S]*?(?=^throw std::)', re.M)
CONTACT_OWNER = 'run_16d620'
CONTACT_CANONICAL = 'b9e8d32e75e2b3b8d7fc65bcc126d9d1f2d4af050cf1f2d88453b901b58ae4a5'
CONTACT_PREPARED = '5ada9e0ae5e4d2281a8d9dc4958a7b1f8a96182af72cd764869116a0ea015d08'
CONTACT_NATIVE = '''static void run_16d620(WorldState &s) {
    halo2::native_tu15_projectile_launch_frame::LaunchFrame{s,
        [](WorldState &value, std::uint32_t target, std::uint32_t site) {
            if (target == 0x30bd0u) run_30bd0(value);
            else dispatch(value,target,site,false);
        }}.adjust_muzzle_for_contact();
}'''
STAGES = (
    ('109220', OPENING, CANONICAL, PREPARED, NATIVE),
    ('10938f', MUZZLES, '78b887de44a539a884ac939bc7c45eb66046a5915916b35d2f22bdd33a0bcf9f',
     '6b56d992c5f60ff65745e1fdd32d450dd9875f1c225bb758286294fee09be89d', MUZZLES_NATIVE),
    ('1094bb', REPORTING, '5fe01edcde691d785410e07bada7afe36d8b260ab91379203c75f72efd01ff28',
     '44719278a2fa3f1a2c50a97b42ea8fe477a6e86871fe7bbd7a1273a1ac827df9',
     'L1094bb:\n    launch_frame.update_source_reporting();\n'),
    ('109527', LOOP, '4eb275d749940679f9de34761d4e075b247213fffafd22468ba0770a495ee600',
     '5944b6bb876463ee9d62a9ea8fbe14168672fa8c25bf5c5ae36a71a354e3c132',
     'L109527:\n    if (!launch_frame.begin_muzzle_loop()) goto L10a63a;\n'),
    ('109550', ADMISSION, 'e264ff1bf0cd68cce0199e39741c5aaa0a64b7687b1b3413a25761d94f4423b5',
     '2e8a4561241d948dae38e590236fde4a17f0e9a452f3ee69ed139106ef5d23bd',
     'L109550:\n    if (!launch_frame.admit_muzzle()) goto L10a61e;\n'),
    ('1095c5', TRANSFORM, 'b07104c8912ae6fc6755cabdedf26671320c5f96e1bab5104ca1927a64880387',
     '3d07d5931940c9d14b18ac9f297de6f119e62f730f8f4cbb07dd43a49c39ec69',
     'L1095c5:\n    if (!launch_frame.read_muzzle_transform()) goto L109a07;\n'),
    ('109626', SHOOTER, '93437e77db645605bebced592ccb084ae386f41255fc213266988b3c8cb4781a',
     '379bfd0cf44ef9cecc1d957a8757a9ddf93410fc485992dec0acfdbc44aa1758',
     '    if (!launch_frame.bind_shooter()) goto L109a07;\n'),
    ('10973d', SHOOTER_MOTION, 'f4e8338c320feefbea048a6ae31ebc5346ed0b5471b3e3d3e6966d52c92bef73',
     '6d0728c87f34e52597b72bf10f489b3037596f8573bfee90546f3377a763ee73',
     'L10973d:\n    launch_frame.capture_shooter_motion();\n'),
    ('1097d2', MUZZLE_POSITION, '40e58d83fcba528e3499500482f8c9d8587cc1851a6202b9eaf4f1ab1d90359b',
     'e5b5f19de2cea6123f87f383af765b49c8e21797dba27e7fc07c2c947acfe95e',
     'L1097d2:\n    launch_frame.align_muzzle_position();\n'),
    ('109878', PLAYER_AIM, 'f07d96d5f50828beb21ccb6bcb3fd9996b68657530a915574a9be0e16a929e18',
     '81b34b33148f19044036f4a4833c25656156bd5bce59d3daeb482da4e55c2fed',
     '''L109878: {
    const auto route = launch_frame.prepare_player_aim();
    if (route == decltype(launch_frame)::AimRoute::computed) goto L109a0b;
    if (route == decltype(launch_frame)::AimRoute::selected) goto L109a1d;
}
'''),
    ('109960', NON_PLAYER_AIM, 'a06ceda48786db80c3c3be14d9605f4fafb9868593dbb556ac91ef9bc1c3469f',
     'f22231c57de31a14155cd4eee93bcb9cd1ad6875a648ba84dd347c74583dd270',
     '''L109960: {
    const auto route = launch_frame.prepare_non_player_aim();
    if (route == decltype(launch_frame)::AimRoute::computed) goto L109a0b;
    if (route == decltype(launch_frame)::AimRoute::skipped) goto L10a61e;
    goto L109a1d;
}
'''),
    ('109a07', UNOWNED_BARREL, 'a35c3171475e68f981aac22200491715f8d4371611130e65e6a61fd2bccc9418',
     'a5bb24d017cc4aa8b78257ede2b14563aa2d4bd51d55f3316775603bdfdec19f',
     'L109a07:\n    launch_frame.reload_unowned_barrel();\n'),
    ('109a0b', AIM_DIRECTION, 'b5a1516e263565164d22760898cb7d4d41d578695a9b9b8fb54904dadd5f0287',
     '2548b4980cf7f51e4eb2d8392e9d355b276bfc9cc029e9f889b0af1755888b6c',
     'L109a0b:\n    launch_frame.reload_aim_direction();\n'),
    ('109a1d', MUZZLE_VELOCITY_GATE, '66c11bf249240756fe2f912fbfa806f822c9a7494efea606b4334f0e15202156',
     'ac0f5ff85090a157249e273ae832d3e87e3223629be3298a32a4441fd129077b',
     'L109a1d:\n    if (!launch_frame.needs_muzzle_velocity_adjustment()) goto L109ce2;\n'),
    ('109a3c', MUZZLE_VELOCITY, 'f72f15bcb3790d545dac2f0b149af158e45cf305cd259b2ad4aaa0d09dd32711',
     '1073f7e6e436fbd3286f85730e0b55afaadf66a8049ff2b881747085ebbf12ab',
     '    launch_frame.adjust_muzzle_velocity(native_single_spill, native_fsin, native_fcos);\n'),
    ('109ce2', SELECT_PROJECTILE, '430ab9957e4b124c8809ec2237d5e1400f61baccb5c8f0218ef7e273e9e81b5f',
     'fc3c37f91d2db3005f13f940ec3710bacdb98337e869b0208b87c2ecab860858',
     'L109ce2:\n    launch_frame.select_projectile_tag();\n'),
    ('109d30', PROJECTILE, '7f2bcab219b900209a4611e93c8f651ab1a02ea725edb8b811ff6e736ddec826',
     '9c09ff55599195dfd5689af217b51037145fb29dad282b0a27261a2a050177ae',
     'L109d30:\n    if (!launch_frame.admit_projectile_definition()) goto L10a4b2;\n'),
    ('109d90', PLACEMENT, 'a4239aad6cf4e8f033a059a7704b3e400c9a1d1085d64e3f25854e55ec00fdf4',
     '385d5e799fb30e84c19eccc34c3b3eb26ce68e0c074e4e660168999745039de7',
     'L109d90:\n    launch_frame.prepare_placement_request();\n'),
    ('109e5c', SPREAD_PARAMETERS, 'd45cd053c6e91c4b5e120c18e8dace9a4b2e9b7fb15b14ea424b4a83e30bf624',
     '820c3f6610d90c8ebaa0c309d679e0deaccd14373663e1287637191cccbf1b10',
     'L109e5c:\n    launch_frame.prepare_spread_parameters();\n'),
    ('109f28', SPREAD, '0d362ae10858e3bcc9a8ddb2ac1f1741ba7a2533c4f0da8eabf4047bbab5d09e',
     '8632f3ac4f5285828b5e44f9ca8686d36ae7a27b6fa8156b0cd1bc4382b3a256',
     'L109f28:\n    launch_frame.apply_muzzle_spread();\n'),
    ('109f84', SPREAD_AXIS, '49df2d0e649a7d93fa1ce616de5517fd661f699ee2e013e4f9efc3de24376b88',
     '61fac487d8cfec4b478e4841d60e7cc9092d52e9fedc5385075f80c298d8a59f',
     'L109f84:\n    launch_frame.build_spread_axis(native_single_spill);\n'),
    ('10a114', SPREAD_ROTATION, 'd64721d0888d7cba47504a1715fa72c85447606c21dd9de597e3e151fa29402f',
     'b07853a57e474ae4608afee90f539f5e1dea7d9432f0d542553bb62fbfe560e9',
     'L10a114:\n    launch_frame.rotate_spread_axis();\n'),
    ('10a39a', ATTACHMENT, 'c34ab701a5f9fecef627762118fe29178ec80c59b6eee7d65624325cce97bee6',
     'f3874b6bf6404e6eb2aedb2cdf666b42eba21a91a1949aed49c918c93907d43b',
     '    launch_frame.synchronize_attachment();\n'),
    ('10a49a', BARREL_RESTORE, '67b10cf62336cdb6bc8f10203879bdb91264a6b4005b9455cdfc1ad65182b5b6',
     '8f9d608c5fa5f708e34a6a7d80647dde843bdc20dd8a2b8cbd4ed4d397f206c0',
     'L10a49a:\n    launch_frame.restore_runtime_barrel();\n'),
    ('10a49e', PROJECTILE_ADVANCE, '628ff36aed36c4adae6f16d552c9d66104decc407498fd86fe34054290bd1d64',
     '80d72d15613156493da2a7e3679255ac58e5f80eb29ef8aab0e4af3edda40e47',
     'L10a49e:\n    if (launch_frame.advance_projectile()) goto L109d90;\n'),
    ('10a4b2', EFFECT_GATE, '0e5f4ccd5bb24b9037129e84521edaebaf7a4d8ec7ffdd884ef810ea06ffd9bb',
     '4283ead42db333af27dd44ce4c512d77c57bd2900999170f671fc7a3e5b3fa86',
     'L10a4b2:\n    if (!launch_frame.has_barrel_effect()) goto L10a61e;\n'),
    ('10a4d5', BARREL_EFFECT, '11f2953b99c8e902d3048b3f20fa2fa6eafb6079ae3dbb3dac99b3085bed028e',
     '818791c5c2047a8351cf82bd7920c99e6a15fdd0fa818202a7e96125603d2e8c',
     '    launch_frame.publish_barrel_effect();\n'),
    ('10a61e', MUZZLE_ADVANCE, '7d44c05fff8587d6aeb4a005eef2b9aa28ace1cfbdf4dc77b7205f02cb2309ae',
     '5bb9f81f2cdc47cb097a9e821333fbc143a6713a34f4cbb18a3593ae28d0927b',
     'L10a61e:\n    if (launch_frame.advance_muzzle()) goto L109550;\n'),
    ('10a63a', FINISH, '339526896867037418a5c986c9d0df05f4ee460cae6e795dbd4c0941d78c0f21',
     'e48a53cf548f65f46528ba0042fad5f955c12b41543938790fedcb2d34ccbd6e',
     'L10a63a:\n    launch_frame.finish();\n    return;\n'),
)


def install(canonical, output):
    original = function(canonical, OWNER)
    current = function(output, OWNER)
    contact_source = function(canonical, CONTACT_OWNER)
    contact = function(output, CONTACT_OWNER)
    require_selected_identity(canonical, contact_source, {RESOLVER_PIN})
    if digest(contact_source) != CONTACT_CANONICAL:
        raise ValueError('Canonical TU1.5 muzzle contact owner changed')
    active = (output.count(INCLUDE) == 1 and
              all(current.count(native) == 1 for _, _, _, _, native in STAGES)
              and contact == CONTACT_NATIVE)
    entries = []
    for entry, pattern, canonical_pin, prepared_pin, native in STAGES:
        source, = pattern.findall(original)
        require_selected_identity(canonical, source, {RESOLVER_PIN})
        if digest(source) != canonical_pin:
            raise ValueError(f'Canonical TU1.5 projectile launch stage {entry} changed')
        outer = original.replace(source, '', 1)
        interior = set(re.findall(r'^(L[0-9a-f]+):', source, re.M)) - {'L' + entry}
        if any(f'goto {label};' in outer for label in interior):
            raise ValueError(f'TU1.5 projectile launch stage {entry} acquired another entry')
        entries.append(entry)
        if active:
            continue
        prepared, = pattern.findall(current)
        if digest(prepared) != prepared_pin or output.count(prepared) != 1 or INCLUDE in output:
            raise ValueError(f'Prepared TU1.5 projectile launch stage {entry} changed')
        output = output.replace(prepared, native, 1)
    if not active:
        if digest(contact) != CONTACT_PREPARED or output.count(contact) != 1:
            raise ValueError('Prepared TU1.5 muzzle contact owner changed')
        output = output.replace(contact, CONTACT_NATIVE, 1)
    return (output if active else INCLUDE + output), entries


def require_native_body(output):
    owner = function(output, OWNER)
    if re.search(CALLBACK + r'\(|\bs\.pop_registers\(', owner):
        raise ValueError('TU1.5 projectile launch still contains literal instructions')
