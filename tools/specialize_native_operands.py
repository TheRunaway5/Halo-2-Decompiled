#!/usr/bin/env python3
"""Fold literal executable operands using the canonical generated mapping.

Only a build-local copy changes. Dynamic/unmapped calls retain the original
checked function, and each replacement is recorded in a bounded receipt. The
original instruction order, state operations and service calls stay intact.
"""
import argparse
from collections import Counter
from functools import wraps
import hashlib
import importlib.util
import json
from pathlib import Path
import re
import sys

HEADER = 'std::uint32_t selected(std::uint32_t p,SourcePhysicsContactImage image)'
MAPPING = re.compile(re.escape(HEADER) +
    r'\{if\(image==SourcePhysicsContactImage::MapPack11\)return p;switch\(p\)\{'
    r'(?P<cases>(?:case 0x[0-9a-f]+u:return 0x[0-9a-f]+u;)+)'
    r'default:throw std::runtime_error\("[^"\n]*"\);}}')
CASE = re.compile(r'case (0x[0-9a-f]+)u:return (0x[0-9a-f]+)u;')
CALL = re.compile(r'\bselected\(\s*(0x[0-9a-f]+)u\s*,\s*'
                  r'([A-Za-z_]\w*(?:\.[A-Za-z_]\w*)*)\s*\)')
INSTRUCTION = re.compile(r'if\(s\.services\.instruction\)\{s\.services\.instruction\((0x[0-9a-f]+u)\);\}')
REGISTER_POP = re.compile(r'^s\.instruction_literal\((0x[0-9a-f]+)u\); s\.set\(([0123567]),s\.pop\(\),4,0\);$', re.M)
NON_CODE = re.compile(r'//[^\n]*|/\*.*?\*/|"(?:\\.|[^"\\])*"|\'(?:\\.|[^\'\\])*\'', re.S)
CURSOR_STATE_HEADERS = ('physics/runtime/physics_contact_runtime_internal.hpp', 'physics/runtime/physics_world_runtime_internal.hpp',
    'physics/vehicles/physics_vehicle_runtime_internal.hpp', 'physics/vehicles/physics_vehicle_motion_internal.hpp',
    'physics/vehicles/physics_vehicle_motion_math_internal.hpp')


def digest(text):
    return hashlib.sha256(text.encode()).hexdigest()


def group_literal_stack_pops(output):
    # Full-line matching retains labels and their independently reachable
    # entries. The +1 source PC check is the encoding for these register POPs.
    service_sites = {0x38846e, 0x21f590, 0x33b595}
    code = NON_CODE.sub(lambda match: ' ' * len(match[0]), output)
    runs = []
    for match in REGISTER_POP.finditer(code):
        pc = int(match[1], 16)
        if pc in service_sites:
            continue
        if runs and runs[-1][-1].end() + 1 == match.start() and int(runs[-1][-1][1], 16) + 1 == pc:
            runs[-1].append(match)
        else:
            runs.append([match])
    parts, start, groups = [], 0, 0
    for run in runs:
        if not 2 <= len(run) <= 5:
            continue
        first, last = run[0], run[-1]
        registers = ','.join(match[2] for match in run)
        # Keep fallback lines outside the canonical grammar so processing a
        # prepared source with other retained callbacks stays idempotent.
        fallback = '\n'.join('    ' + line for line in output[first.start():last.end()].splitlines())
        parts.extend((output[start:first.start()], f'if(!s.try_pop_registers<{registers}>({last[1]}u)){{\n',
                      fallback, '\n}'))
        start = last.end()
        groups += 1
    parts.append(output[start:])
    return ''.join(parts), groups


# Native leaf kernels (src/physics/runtime/native_tu15_matrix_leaves.hpp),
# bound to the exact canonical bodies they replace (state type normalized to
# STATE). A changed or unknown body keeps its translated route.
LEAF_INCLUDE = '#include "physics/runtime/native_tu15_matrix_leaves.hpp"\n'
BROADPHASE_LEAF_INCLUDE = '#include "physics/runtime/native_tu15_broadphase_leaves.hpp"\n'
PORTAL_LEAF_INCLUDE = '#include "physics/runtime/native_tu15_portal_predicate_leaves.hpp"\n'
BOUNDS_LEAF_INCLUDE = '#include "physics/runtime/native_tu15_broadphase_bounds_leaves.hpp"\n'
TEMPORARY_ABI_INCLUDE = '#include "physics/runtime/native_tu15_partition_temporary_abi.hpp"\n'
ARRAY_ABI_INCLUDE = '#include "physics/runtime/native_tu15_array_abi.hpp"\n'
ARRAY_GROWTH_FRAME_INCLUDE = '#include "physics/runtime/native_tu15_array_growth_frame.hpp"\n'
BROADPHASE_REMOVE_INCLUDE = '#include "physics/runtime/native_tu15_broadphase_remove.hpp"\n'
BROADPHASE_REMOVE_PIN = '05e43e089a2d68b9de10cdd71ea033cb1942290cf70a61a3c645332e2ee13b28'
BROADPHASE_ADD_INCLUDE = '#include "physics/runtime/native_tu15_broadphase_add.hpp"\n'
BROADPHASE_INSERT_PIN = 'd6345ef66de6fb1b13280d965e7110b8c306f22ea61c60c06b5935d47afc6c2f'
BROADPHASE_ADDITION_INCLUDE = '#include "physics/runtime/native_tu15_broadphase_add_object.hpp"\n'
BROADPHASE_ADDITION_PIN = 'eefb2790b72700eef45d327ca0048a1efd2ab9bd5b97b1a89842d6979cb26bb3'
POOL_ALLOCATOR_INCLUDE = '#include "physics/runtime/native_tu15_pool_allocator_abi.hpp"\n'
POOL_RELEASE_PIN = '6db190f9f0c502059c3959d31c52f045182f642bb9adbe6e2ae231196408404c'
POOL_ALLOCATION_PIN = '798542b1fe41446e7eccb7618950a624dbff19a9612066611a03c37ce82f479b'
ARRAY_ALLOCATOR_INCLUDE = '#include "physics/runtime/native_tu15_array_allocator_abi.hpp"\n'
ARRAY_ALLOCATOR_ENTRIES = {
    '148a10': ('72002f4da21c2acb36286b36809b9f5dcf92a41bb3a7dcf1cd4c6b424fc69b68','allocate','149da0'),
    '148a70': ('cdef2db04a49c45c541f9aacd44839ec8036a532e87622bdbc75a6319ab7339a','release','149e00'),
}
STACK_ARENA_INCLUDE = '#include "physics/runtime/native_tu15_stack_arena_abi.hpp"\n'
STACK_ARENA_ENTRIES = {
    '2e10a0': ('c1ca294932e90476c71618e9c24faf2c912632c0a9e1ee6c29b7f3a5ddb9076a','allocate'),
    '2e1110': ('d377b74d4008703ea138d1604770181a53cbd262950bdd06223df60d41385afb','release'),
}
MAIN_HEAP_INCLUDE = '#include "physics/runtime/native_tu15_main_heap_abi.hpp"\n'
MAIN_HEAP_ENTRIES = {
    '22e380': ('3ab21efb89135cb4f33b43af186b40ad9dc68d389f2a7f0f6e60951649fa6657','remove_allocation','232c80'),
    '22e420': ('059a0daf55e7e819cbca46b43679e443d77cea578f2df0467ad287c123ba27c8','release','232d20'),
}
MAIN_HEAP_ALLOCATION_INCLUDE = '#include "physics/runtime/native_tu15_main_heap_allocate_abi.hpp"\n'
MAIN_HEAP_ALLOCATION_ENTRIES = {
    '22e1d0': ('f9daae5d1a669d1eaf5d47d741e7852cc31b0eaa8be298fb306bb76db2832730','allocate','232ad0'),
    '22e400': ('666a315b334fe888a6fdf9c53a517e1ae5aaf279fe02c9138aa0bad4c89e2200','allocate_sized','232d00'),
    '22e430': ('601dd12505fe3191bd7a875709276985589476bc516eba97acd3f4f4e9881edd','probe_gap','232d30'),
}
RAW_ALLOCATOR_INCLUDE = '#include "physics/runtime/native_tu15_raw_allocator_abi.hpp"\n'
RAW_ALLOCATOR_ENTRIES = {
    '149bf0': ('03ac6fd16ecb8c3503f31f371e46eb0783b8baae5dde715a209e26bb940ef6ae','allocate'),
    '149c40': ('5d1237c330a03699fde8f3bd593359ebd7e03c8cd3fb3d8b5ef877efd4bf9dba','release'),
    '233160': ('ca120647f371729b1b296b451f436d85262a7c8fa77bc7dc80ec53cf597641f1','allocate_tagged'),
    '2331a0': ('eec890a6d0fde139830e4b0533f52f66c10c5ddc79ae11edba4858b197277539','release_tagged'),
}
INITIALIZED_DEFAULT_HEAP_INCLUDE = '#include "physics/runtime/native_tu15_lazy_heap_abi.hpp"\n'
DEFAULT_HEAP_BODY_PIN = 'f01d35461465d3460d347dfcb6a5cc3c3af7a438957fcbecf99856763183192a'
DEFAULT_HEAP_MILLISECONDS_BODY_PIN = '9f2b6ecda000835ab2eb9499409955c598d17935218bf7f71d4c0b2505065527'
DEFAULT_HEAP_STATISTICS_BODY_PIN = 'def5e6a9ebdb8ccc00d99a20e1a1939d508c2f19c9b66a3e58a8d3dab889b711'
PHYSICAL_PROTECTION_INCLUDE = '#include "platform/native_tu15_physical_protection_abi.hpp"\n'
PHYSICAL_PROTECTION_BODY_PIN = '7cd67a0a558ac54f60875ba8f38cbc0c2bab6027041e29a99b507b86591d8d11'
PHYSICAL_ALLOCATION_INCLUDE = '#include "physics/runtime/native_tu15_physical_allocation_abi.hpp"\n'
PHYSICAL_ALLOCATION_ACTUAL_OWNER_IMAGE = (
    0x12fe00, 267, '657e662d55f1075d718765e8734e70551c3be56663e3df50ab54dfc57676c8d2')
DEFAULT_HEAP_PHYSICAL_ALLOCATION_CALL = (
    'const auto target=0x12fe00u;s.push(0x149984u,0x149989u);dispatch(s,target,0x149984u,false);')
PHYSICAL_CALLBACKS_INCLUDE = '#include "physics/runtime/native_tu15_physical_callbacks_abi.hpp"\n'
PHYSICAL_CALLBACKS_BODY_PIN = '2e340ec144ee93d065435acea9f4e10c0815d3878181235bd5c952e2b1dc04fc'
DEFAULT_HEAP_PHYSICAL_CALLBACK_CALL = (
    'const auto target=0x12ef10u;s.push(0x1499a3u,0x1499a8u);dispatch(s,target,0x1499a3u,false);')
PHYSICAL_CLEANUP_INCLUDE = '#include "physics/runtime/native_tu15_physical_cleanup_abi.hpp"\n'
PHYSICAL_CLEANUP_BODY_PIN = '4caf09a4e0bf0e090473378b8bc81d18f057299cda22c5ff2ad1668077cead1e'
DEFAULT_HEAP_PHYSICAL_CLEANUP_CALL = (
    'const auto target=0x12ef60u;s.push(0x1499a8u,0x1499adu);dispatch(s,target,0x1499a8u,false);')
PHYSICAL_PRESSURE_INCLUDE = '#include "physics/runtime/native_tu15_physical_pressure_abi.hpp"\n'
PHYSICAL_PRESSURE_BODY_PIN = 'a3ae74d19b5c69991268940af39c9948801b91db310150d32c4c5d2fe6a2e23d'
PHYSICAL_PRESSURE_PAGE_COUNT_PIN = '894c52b091e86867c3a90b4da97c1127496d94d8a378fd5e880b9a3a1441ba1e'
DEFAULT_HEAP_PHYSICAL_PRESSURE_CALL = (
    'const auto target=0x12edf0u;s.push(0x1499ceu,0x1499d3u);dispatch(s,target,0x1499ceu,false);')
ALLOCATOR_OWNER_INCLUDE = '#include "physics/runtime/native_tu15_allocator_owner_dispatch.hpp"\n'
ALLOCATOR_OWNER_DISPATCH_PIN = '5901d2c9c67421f4dabe988f833de38ce4a22dd4cb0778fbf19eb0fd0cb55ce0'
# The fresh generator additionally routes the already recovered FA5D0 body.
# Its exact removal must restore the original complete dispatcher. This is
# routing authentication; the seven-instruction FA5D0 owner stays translated.
ALLOCATOR_OWNER_FRESH_DISPATCH_PIN = 'aba69140bdfbfe48111ef3727b7bb22a4891a8daa06770aabcb75183386d5849'
ALLOCATOR_OWNER_FRESH_CASE = 'case 0xfa5d0u:run_fa5d0(s);return;'
ALLOCATOR_OWNER_FRESH_BODY_PIN = 'caa1c7398c487d028f00ed11ed4a20a15937a234e7b424a4ea15406150796346'
# Original TU1.5 bytes for actual owner entries lacking a generated body.
# The independent physical validator authenticates each whole byte sequence.
ALLOCATOR_ACTUAL_OWNER_BYTES = {
    0x232aa0:'8b5424088b01528b542408526a01ff5008c20800',
    0x232ac0:'8b01ff600c',0x2e1030:'e92ba5eeff',
}
TICK_CONVERSION_ACTUAL_OWNER_IMAGES = {
    0x22a5c0:(100,'32d5a2d8e508ef41dc6e366efaf26e8aab00aa9f10156a9c5f4aad550e5a9830'),
    0x32ae70:(170,'8964dcf0d769cb61dd4354feac00491ae8c1b34eb9627a4c5ec2d4350243d395'),
    0x32acd0:(52,'3d0898d998acc8af3ea17032ff56fd1b963c685b072f669c52d4b8267f9d0a78'),
}
PHYSICAL_EPOCH_ACTUAL_OWNER_IMAGES = {
    0x12f040:(122,'ab1d322d207234f005c2eb22e9f29da5aa35e7d0990dc92e0eb03da160d3889c'),
    0x12f0c0:(73,'a60b8f3171bddd5813033c2adbd04502bae86a9b4bb2556372a35162918fd8fb'),
    0x13fd10:(120,'f6eee0fd7c7a53a33a058ab7903d7ef6b713e896f7d570f5f7e5a93012bbea29'),
}
HEAP_STATISTICS_ACTUAL_OWNER_IMAGES = {
    0x232d90:(70,'d9579fbf6bd1d08b706977dd87f3a065889dfc3d9352097e7d2ca9d0e1ecaa30'),
    0x2335f0:(91,'39a5974d742dc0064778ada8cdd2d270f1c21e8d6fcbdf07ec3bcceca0651b4b'),
    0x233650:(94,'95a033e7b45dbc1c4217a76672be01d7ac1bf705ca14fdba49f341169b366cc3'),
}
BSP_SURFACE_2D_ACTUAL_OWNER_IMAGES = {
    0x2a0230:(94,'c362b64b0f3c686f7f63e8e15b269d313d89019acf82bcb33f6c78661f2cfa07'),
}
BSP_SURFACE_POLYGON_ACTUAL_OWNER_IMAGES = {
    0x1e6e80:(303,'bc6e0eca62f0fef7c1384acf728217722636e0fa37827dd294461b2568e890ed'),
}
DATUM_DELETE_ACTUAL_OWNER_IMAGES = {
    0x16e8a0:(146,'23b798b8683109fa7356d9ad3286103f8a10c6b359d4913263b3565af7392996'),
}
STACK_PROBE_ACTUAL_OWNER_IMAGES = {
    0x32a660:(65,'b77ad187f6f3db2a5ae4f8e214b023d7c62ce25a38ce769a993d2a8c81643760'),
}
RESOURCE_BUSY_ACTUAL_OWNER_IMAGES = {
    0x12fcb0:(83,'1df96e347163f4151ccb82bf996d1aea2abae0e06e9c425b1525e2b450b4861a'),
    0x4057f0:(130,'26b21d4d8c3d411324b2a5c9f96dff30ef8103fe860c412947cdd57bf6cd6e8b'),
}
OBJECT_PREDICTION_COPY_ACTUAL_OWNER_IMAGES = {
    0xadcd0:(27,'514e40a41f0f14fb43d196e57373d3444e54db20f032faa895eb6621c1494a2c'),
}
ARRAY_ABI_ENTRIES = {
    '2df710': ({'db5cb2be041e3c5e58e52ad598ab7dd1ec0661ed1d8507123bb0263b4e8861f0',
        '5193583aca1257afd2c4dfb91f2e4c53942a25081221bdccaeb8767e9a5f87cf'}, 'reserve', '2e31e0'),
    '2df780': ({'d6ecec0126c79e4b734918c7642be8218cea4e6b28292d75eca7b28261e61c1b',
        '6bc91e7a2f8a56f78f976cf2b6b69ee860aaab014c3cc5ab2c3b0e42cfecdbfc'}, 'grow', '2e3250'),
    '2e3250': ({'776370c7b81df39130c8d0d8595682fddeea1a2426bb7f544bc2a89d5c431a42'}, 'grow', '2e3250'),
    '2df360': ({'108d18b60e51fa6a6908ce08a1bf9e7b4fb87001b7347c6baf19ee7289481b92',
        '8ad8ca8252bd5ca0a5dbc6c45eb31e8e34ac7d696deb1d735700e8e2ae3585f9'}, 'copy', '2e2e30'),
    '2e2e30': ({'8b7462e723269692792bdc0754da9d9512474204c2eb2335ce34f6f6951d19c3'}, 'copy', '2e2e30'),
}
TEMPORARY_ABI_ENTRIES = {
    '2e7da0': ('4adb3703ae6017c570f5c9070e773390b74d2a037666d64eec5a352a62fed5f2', 'construct', '2eba20'),
    '2e8090': ('d38beefa42c7df62021c16fea3fab90b62ad0ee2d0947897c0abad3315d7ae3e', 'destroy', '2eb850'),
}
LEAVES = {
    # Second digests: the identical bodies with identity-mapped selected()
    # operands (AI frame, scene device, effect particle units).
    '145560': (('3ce39c1046f43fec27fe7f65c35755ca56024dcdae65bdebd4ec4e2377171b62', '6ab5af55d5cce6547098d13f85c4169b2dc1364b50c382161698df28bac38169'), 'kernel_145560', 0x14566e),
    '144cf0': (('c6d3ad70a57319f692018045a3de73c341b85bf996fbd1330fcd7e9afc1fc032', 'a12dcc069c07b58c31058558e0e6ea247781974bd56ca73d0c3872affb17cf58'), 'kernel_144cf0', 0x144e4e),
    '2e44d0': (('9f79312f94c4df9caf23dd8e6c012cefe64749e9f7548b557d7375d8618919f1',
                '8f1da631535132b0d8777a0a859b8a8b2aafb2088ff67ec211595c04c2c09c1f'), 'kernel_2e44d0', 0x2e4540),
    # The World copy uses canonical symbols and can publish selected TU1.5 PCs.
    '2e09e0': ('6a65335e40158ccee2ab6add74c0ed2d8ae4ce30791068a36abf4c293257747f', 'kernel_2e44d0', 0x2e4540),
    '2e46e0': ('198a8866775ff17db3d72b629e04d42e4b9772cddbe9e79257d986711ee667c9', 'kernel_2e46e0', 0x2e4753),
    '2e9df0': ('6d0173a5660575e2d10e605580b31fa4c5eaca12deb0f83607575e41b80dd3f7', 'kernel_2e9df0', 0x2e9ee6),
    '2e6240': ('2f8cc6c161f3f2f220916571455d2f5b57a11488928c48298d61b7c58ea086c0', 'kernel_2e9cf0', 0x2e9de6),
    '2e9fd0': ('19cb3e6987d8e8dab83d61963c5faf298ebf3839676d0a899d99e6079f3eb972', 'kernel_2e9fd0', 0x2ea020),
    '14cea0': (('8f35497269f2009c9b3c3d453e4b606b2d3abc8b09e573544fed5a69ebb628aa', 'f7ef481b3620719039ba8356992ba31ce37a8e980e418542ee0b65c9d74e9c74'), 'kernel_14cea0', 0),
    '243450': (('a0308dda34f7a7f07103c6863266b0ba6a263b9d73f4e6d6f140226a700bb659', 'c966df7ae118b3c92387ceadfb02d3368e01f0189cba0f89e0fa23387063266a'), 'kernel_243450', 0),
    '2ea050': ('b60d187abad84cd9544150fb40183325fa20cbd6e3af70d32e6883d159ded7c2', 'kernel_2ea050', 0x2ea146),
    '2eb0c0': ('46e52cdff199e798899b7fb86f9c83e8ff00c93a0819efc0546fb061d1e2470a', 'kernel_2eb0c0', 0x2ea146),
    # Scene device point/segment distance (SSE + x87 FSQRT/FABS/FSTP); its
    # two exits publish their own final cursor.
    '14dd70': ('9bd118cbb828a5c8926d33d736b5409c12a1f585699fb25fa2b43fc7bf3ec4e6', 'kernel_14dd70', 0),
}


def leaf_body(text, name):
    return re.search(r'static void run_' + name + r'\((\w+) &s\) \{.*?\n\}', text, re.S)


def spatial_owner_bindings(canonical,output):
    # Native spatial owners (PVS closure 1532A0, object sphere query BD080,
    # object tick B8F40/B9090/B9180/BE4A0/10DD10, object tick children
    # BE850/BE610/C0F60/10DD80/C0200/1D5790/1E15D0, cluster distance 131470,
    # collision ray 16C620).
    # Loaded beside this file so callers without tools on sys.path keep working.
    installed=[]
    for marker,name in (('static void run_1532a0(','native_pvs_flood_replacements'),
                        ('static void run_bd080(','native_object_sphere_query_replacements'),
                        ('static void run_b8f40(','native_object_tick_replacements'),
                        ('static void run_be850(','native_object_subtree_replacements'),
                        ('void source_run_physics_live_support_tu15(','native_object_motion_tail_replacements'),
                        ('void source_run_death_cycle_runtime_tu15(','native_object_motion_tail_replacements'),
                        ('void source_run_map_world_support_tu15(','native_object_motion_tail_replacements'),
                        ('static void run_131470(','native_cluster_distance_replacements'),
                        ('void source_run_campaign_environment_tu15(','native_fog_accumulation_replacements'),
                        ('void source_run_campaign_environment_tu15(','native_fog_resolution_replacements'),
                        ('void source_run_campaign_environment_tu15(','native_fog_cluster_finish_replacements'),
                        ('void source_run_campaign_environment_tu15(','native_fog_projected_merge_replacements'),
                        ('void source_run_campaign_environment_tu15(','native_fog_cluster_sky_replacements'),
                        ('void source_run_campaign_environment_tu15(','native_fog_remaining_replacements'),
                        ('void source_run_campaign_environment_tu15(','native_fog_plane_classifier_replacements'),
                        ('void source_run_campaign_environment_tu15(','native_fog_plane_projection_replacements'),
                        ('void source_run_campaign_environment_tu15(','native_fog_plane_output_replacements'),
                        ('void source_run_campaign_environment_tu15(','native_fog_plane_transform_replacements'),
                        ('void source_run_campaign_environment_tu15(','native_fog_plane_call_replacements'),
                        ('void source_run_campaign_environment_tu15(','native_patchy_fog_replacements'),
                        ('static void run_16c620(','native_collision_ray_replacements'),
                        # Device update callbacks 1179C0/10B840 (scene device unit).
                        ('static void run_1179c0(','native_device_update_replacements'),
                        ('static void run_1c58e0(','native_campaign_ai_workspace_replacements'),
                        # Group L live-support leaves: the helper matches each pinned body
                        # in any unit (C9550, 1EC970, 1F7F60, 171010, C1E90, 110350).
                        ('static void run_','native_live_support_leaves_replacements'),
                        ('static void run_305560(State','native_collision_cache_305560_contact_replacements'),
                        ('void source_run_physics_live_support_tu15(','native_object_hierarchy_root_replacements'),
                        ('void source_run_physics_live_support_tu15(','native_collision_pair_2f88d0_replacements'),
                        # Group F frame/gameplay owners: the helper matches each pinned
                        # owner and its unit itself (1306B0, D7230, 1EEE80, ...).
                        ('static void run_','native_frame_misc_replacements'),
                        ('void source_run_lens_flare_tu15(', 'native_frame_attachment_lens'),
                        # Group E effect owners: the helper matches each pinned closure
                        # in its unit itself (20680, C35D0, 176A40).
                        ('static void run_','native_effect_owner_replacements'),
                        ('static void run_d73e0(ObservedDamageState','native_damage_update_entry_replacements'),
                        ('static void run_d73e0(ObservedDamageState','native_damage_update_return_replacements'),
                        ('static void run_d73e0(ObservedDamageState','native_damage_update_sections_replacements'),
                        ('static void run_d73e0(ObservedDamageState','native_damage_descriptor_refresh_replacements'),
                        ('static void run_d73e0(ObservedDamageState','native_damage_due_response_replacements'),
                        ('static void run_d73e0(ObservedDamageState','native_damage_response_amount_replacements'),
                        ('static void run_d73e0(ObservedDamageState','native_damage_response_secondary_replacements'),
                        ('static void run_d73e0(ObservedDamageState','native_damage_update_notification_replacements'),
                        ('static void run_d73e0(ObservedDamageState','native_damage_update_vitality_gate_replacements'),
                        ('static void run_d73e0(ObservedDamageState','native_damage_update_flag_route_replacements'),
                        ('static void run_d73e0(ObservedDamageState','native_damage_update_amounts_replacements'),
                        ('static void run_d73e0(ObservedDamageState','native_damage_update_shield_recovery_replacements'),
                        ('static void run_1778d0(WorldState','native_particle_system_update_replacements'),
                        ('static void run_1778d0(WorldState','native_particle_system_attachment_replacements'),
                        ('static void run_1778d0(WorldState','native_particle_system_selection_replacements'),
                        ('static void run_1778d0(WorldState','native_particle_system_contact_basis_replacements'),
                        ('static void run_1778d0(WorldState','native_particle_system_velocity_basis_replacements'),
                        ('static void run_178240(WorldState','native_particle_drain_counts_replacements'),
                        ('static void run_2c40d0(WorldState','native_particle_physics_shapes_replacements'),
                        ('static void run_250ac0(WorldState','native_particle_transform_basis_replacements'),
                        ('static void run_250ac0(WorldState','native_particle_transform_projection_replacements'),
                        ('static void run_250ac0(WorldState','native_particle_transform_matrix_calls_replacements'),
                        ('static void run_22ad60(WorldState','native_particle_emitter_bound_replacements'),
                        ('static void run_251f70(WorldState','native_particle_update_location_transforms_replacements'),
                        ('static void run_251650(WorldState','native_particle_cleanup_251650_replacements'),
                        ('static void run_20b90(WorldState','native_lens_query_walk_replacements'),
                        ('static void run_2c2d90(WorldState','native_particle_contact_walk_replacements'),
                        ('static void run_2c2d90(WorldState','native_particle_contact_flags_replacements'),
                        ('static void run_2c2d90(WorldState','native_particle_contact_query_replacements'),
                        ('static void run_2c2d90(WorldState','native_particle_contact_response_replacements'),
                        ('static void run_2c2d90(WorldState','native_particle_contact_actions_replacements'),
                        ('static void run_17bb10(WorldState','native_particle_location_update_replacements'),
                        ('static void run_1772c0(WorldState','native_particle_draw_entry_replacements'),
                        ('static void run_174bf0(WorldState','native_particle_observer_lens_replacements'),
                        ('static void run_178110(WorldState','native_particle_location_prepare_replacements'),
                        ('static void run_252480(WorldState','native_particle_velocity_properties_replacements'),
                        ('static void run_252480(WorldState','native_particle_velocity_direction_replacements'),
                        ('static void run_252480(WorldState','native_particle_velocity_angles_replacements'),
                        ('static void run_252480(WorldState','native_particle_velocity_remaining_replacements'),
                        ('static void run_251c80(WorldState','native_particle_observer_lod_replacements'),
                        ('static void run_251c80(WorldState','native_particle_location_emitters_replacements'),
                        ('static void run_251c80(WorldState','native_particle_location_entry_replacements'),
                        ('static void run_250c60(WorldState','native_particle_birth_prefix_replacements'),
                        ('static void run_250c60(WorldState','native_particle_birth_placement_replacements'),
                        ('static void run_250c60(WorldState','native_particle_birth_interface_replacements'),
                        ('static void run_250780(WorldState','native_emitter_transform_replacements'),
                        ('static void run_250780(WorldState','native_emitter_emission_replacements'),
                        ('static void run_250780(WorldState','native_emitter_orientation_replacements'),
                        # Group H physics world leaves (1F5FE0, 2E4550, 303BA0, 2E47B0),
                        # physics world unit only.
                        ('static void run_1f16f0(ObservedWorldState','native_world_leaves_replacements'),
                        ('static void run_2e0ba0(ObservedWorldState','native_world_position_transform_2e4690_replacements'),
                        ('static void run_2ffe20(','native_gsk_contact_pair_frame_replacements'),
                        ('static void run_32e35b(MathState','native_vehicle_x87_dispatch_331ecb_replacements'),
                        ('static void run_3799bc(MathState','native_vehicle_remainder_replacements'),
                        ('static void run_327866(MathState','native_world_float_control_replacements'),
                        ('static void run_327866(ObservedWorldState','native_world_float_control_replacements'),
                        ('static void run_da150(ObservedDamageState','native_frame_update_support'),
                        ('static void run_183c50(MathState','native_frame_update_support'),
                        ('static void run_f1420(VehicleState','native_vehicle_controller_replacements'),
                        ('static void run_f4650(MotionState','native_vehicle_motion_updates'),
                        ('static void run_bd6a0(','native_physics_wake_replacements'),
                        ('static void run_1c8430(VehicleState','native_component_updates_tu15'),
                        ('static void run_313e50(ObservedWorldState','native_component_updates_tu15'),
                        ('static void run_31f1b0(ObservedWorldState','native_world_contact_creation_replacements'),
                        ('static void run_1d2df0(ObservedWorldState','native_world_contact_records_replacements'),
                        ('static void run_2e5bc0(ObservedWorldState','native_world_contact_pair_replacements'),
                        ('static void run_27f6c0(ObservedWorldState','native_world_contact_speed_replacements'),
                        ('static void run_184600(ObservedWorldState','native_world_contact_surface_replacements'),
                        ('static void run_1d2f10(ObservedWorldState','native_world_contact_response_replacements'),
                        ('static void run_27dca0(ObservedWorldState','native_world_shape_dispatch_replacements'),
                        ('static void run_322220(ObservedWorldState','native_world_contact_slots_replacements'),
                        ('static void run_2e42a0(ObservedWorldState','native_world_shape_vectors_replacements'),
                        ('static void run_2e4360(ObservedWorldState','native_world_object_queries_replacements'),
                        ('static void run_27e2d0(ObservedWorldState','native_world_contact_properties_replacements'),
                        ('static void run_31c350(ObservedWorldState','native_world_contact_notification_replacements'),
                        ('void source_run_scene_device_constructor_tu15(','native_world_update_queries_replacements'),
                        ('void source_run_physics_live_support_tu15(','native_world_update_queries_replacements'),
                        ('void source_run_physics_live_support_tu15(','native_live_hull_update_replacements'),
                        ('void source_run_physics_live_support_tu15(','native_live_object_update_replacements'),
                        ('void source_run_physics_live_support_tu15(','native_pose_motion_replacements'),
                        ('void source_run_physics_live_support_tu15(','native_control_vectors_replacements'),
                        ('void source_run_multiplayer_engines_tu15(','native_world_update_queries_replacements'),
                        ('void source_run_death_cycle_runtime_tu15(','native_world_update_queries_replacements'),
                        ('void source_run_death_cycle_runtime_tu15(','native_effect_vectors_replacements'),
                        ('void source_run_scene_device_constructor_tu15(','native_body_updates_tu15'),
                        ('void source_run_physics_live_support_tu15(','native_body_updates_tu15'),
                        ('static void run_bb0c0(VehicleState','native_vehicle_velocity_bc200_replacements'),
                        ('static void run_143580(MotionState','native_vehicle_transforms_replacements'),
                        ('static void run_11eeb0(MotionState','native_frame_backwash_motion'),
                        ('static void run_209a50(MotionState','native_vehicle_motion_prologue_20e350_replacements'),
                        ('static void run_209a50(MotionState','native_vehicle_wheel_offset_20e414_replacements'),
                        ('static void run_209a50(MotionState','native_vehicle_wheel_cross_product_20e481_replacements'),
                        ('static void run_209a50(MotionState','native_vehicle_wheel_force_20e4f4_replacements'),
                        ('static void run_209a50(MotionState','native_vehicle_wheel_response_20e6c3_replacements'),
                        ('static void run_209a50(MotionState','native_vehicle_wheel_output_20e91f_replacements'),
                        ('static void run_209a50(MotionState','native_vehicle_scratch_reset_20ea32_replacements'),
                        ('static void run_209a50(MotionState','native_vehicle_wheel_curve_20e84a_replacements'),
                        ('static void run_209a50(MotionState','native_vehicle_contact_output_20f6e0_replacements'),
                        ('static void run_209a50(MotionState','native_vehicle_contact_projection_20ee92_replacements'),
                        ('static void run_209a50(MotionState','native_vehicle_alternate_tangent_20f09a_replacements'),
                        ('static void run_209a50(MotionState','native_vehicle_contact_query_20f3a8_replacements'),
                        ('static void run_209a50(MotionState','native_vehicle_contact_collection_20ea64_replacements'),
                        ('static void run_209a50(MotionState','native_vehicle_contact_impulse_20ecf7_replacements'),
                        ('static void run_209a50(MotionState','native_vehicle_contact_surface_20f187_replacements'),
                        ('static void run_209a50(MotionState','native_vehicle_contact_weight_20f209_replacements'),
                        ('static void run_209a50(MotionState','native_vehicle_slip_impulse_20f2d7_replacements'),
                        ('static void run_209a50(MotionState','native_vehicle_contact_release_call_20f8f4_replacements'),
                        ('static void run_209a50(MotionState','native_vehicle_contact_select_20f900_replacements'),
                        ('static void run_209a50(MotionState','native_vehicle_contact_force_20f631_replacements'),
                        ('static void run_209a50(MotionState','native_vehicle_motion_return_20fb5b_replacements'),
                        ('static void run_209a50(MotionState','native_vehicle_explicit_calls_replacements'),
                        ('static void run_209a50(MotionState','native_vehicle_contact_filter_20f9a0_replacements'),
                        ('static void run_209a50(MotionState','native_vehicle_descriptor_query_20f9b5_replacements'),
                        ('static void run_209a50(MotionState','native_vehicle_descriptor_result_20f9fd_replacements'),
                        ('static void run_209a50(MotionState','native_vehicle_descriptor_decrement_20fa84_replacements'),
                        ('static void run_1dc940(MotionState','native_vehicle_marker_emission_1e1200_replacements'),
                        ('static void run_b9c20(MotionState','native_vehicle_marker_matrix_bad60_replacements'),
                        ('static void run_3037f0(ObservedWorldState','native_soa_support_world_replacements'),
                        ('static void run_1c6c30(ObservedWorldState','native_collection_filter_world_replacements'),
                        ('static void run_2e5e20(ObservedWorldState','native_world_collision_update_replacements'),
                        ('static void run_2e22b0(ObservedWorldState','native_swept_support_world_replacements'),
                        # Group H 303EE0 contact record append (child 2E3250).
                        ('static void run_300400(ObservedWorldState','native_contact_array_replacements'),
                        # Group H 303C70/303D00 local shape buffers, then the 304350
                        # collection agent that runs them inline (after its children's binders).
                        ('static void run_3001d0(ObservedWorldState','native_local_buffers_replacements'),
                        ('static void run_300870(ObservedWorldState','native_collection_agent_replacements'),
                        # Group H 30CF40 manifold report and 304130 contact weld (304350's children).
                        ('static void run_309450(ObservedWorldState','native_manifold_replacements'),
                        ('static void run_309210(ObservedWorldState','native_contact_cache_update_30cd00_replacements'),
                        # Group H 2F33B0 key sort (2F36F0's child; recursion inline).
                        ('static void run_2ef8f0(ObservedWorldState','native_key_sort_replacements'),
                        # Group H 1F76A0 shape key filter (its jump table and 185AA0 call).
                        ('static void run_1f2db0(ObservedWorldState','native_shape_key_filter_replacements'),
                        # Group H 2F8630 closest point and 2E4FE0 swept pair (2E4550/2E4760 inline).
                        ('static void run_2f4bd0(ObservedWorldState','native_convex_pair_replacements'),
                        ('static void run_305560(ObservedWorldState','native_collision_cache_309060_replacements'),
                        # Havok active-island byte query in World and scene devices.
                        ('static void run_3121a0(ObservedWorldState','native_phantom_island_replacements'),
                        ('static void run_312a90(ObservedWorldState','native_wake_world_frame_replacements'),
                        ('static void run_315fa0(WorldState','native_body_destruction_replacements'),
                        ('static void run_dd970(ObservedWorldState','native_body_destruction_replacements'),
                        ('static void run_315c90(WorldState','native_phantom_island_replacements'),
                        ('static void run_3066e0(ObservedWorldState','native_mopp_quantized_aabb_30a1e0_replacements'),
                        # Group H 1F7C10 BSP child shape (1F76A0 and 1F5FE0 through their bound bodies).
                        ('static void run_1f3320(ObservedWorldState','native_bsp_child_shape_replacements'),
                        # Group H 1F6D10 structure AABB query (1F76A0 through its bound body; 2E4550 inline).
                        ('static void run_1f2420(ObservedWorldState','native_structure_aabb_query_replacements'),
                        # Group H 2F36F0 child agent update (2F33B0 through its bound body; 2E4550 and 30BAD0 inline).
                        ('static void run_2efc30(ObservedWorldState','native_child_agents_replacements'),
                        # Group H E8D80 object flag update (vehicle update unit; its update functions through the dispatch).
                        ('static void run_e7e60(VehicleState','native_object_flag_update_replacements'),
                        ('static void run_b8630(VehicleState','native_vehicle_pose_update_b9770_replacements'),
                        ('static void run_bc910(VehicleState','native_vehicle_component_update_replacements'),
                        ('static void run_1d3580(MotionState','native_vehicle_motion_update_replacements'),
                        ('static void run_f5e40(MotionState','native_frame_vehicle_flight'),
                        # Group H 1D7260 body motion snapshot (child 1D8B20 through the unit's route).
                        ('static void run_1d29a0(ObservedWorldState','native_body_motion_snapshot_replacements')):
        if marker not in canonical:continue
        spec=importlib.util.spec_from_file_location(name,Path(__file__).with_name(name+'.py'))
        helper=importlib.util.module_from_spec(spec);spec.loader.exec_module(helper)
        if name == 'native_frame_misc_replacements':
            output, entries = helper.install(canonical, output, authored_residuals=True, authored_powered=True)
        else:
            output, entries = helper.install(canonical, output)
        if name == 'native_body_motion_snapshot_replacements':
            output, position_entries = helper.install_position_frames(canonical, output)
            entries += position_entries
        installed += entries
    return output,installed


def page_window_bindings(text):
    current=leaf_body(text,'13fe00')
    if not current or 'if(halo2::native_page_window_detail::run(s))return;'not in current[0]:return[]
    # This module is also loaded directly with importlib by test and build
    # callers that do not put tools on sys.path. Resolve its optional sibling
    # against this owning file without changing the caller's import search.
    spec=importlib.util.spec_from_file_location('native_page_window_bindings',Path(__file__).with_name('native_page_window_replacements.py'))
    helper=importlib.util.module_from_spec(spec);spec.loader.exec_module(helper)
    return helper.installed_entries(text)


def page_retire_bindings(text):
    current=leaf_body(text,'140310')
    if not current or 'if(halo2::native_page_retire_detail::run(s,'not in current[0]:return[]
    spec=importlib.util.spec_from_file_location('native_page_retire_bindings',Path(__file__).with_name('native_page_retire_replacements.py'))
    helper=importlib.util.module_from_spec(spec);spec.loader.exec_module(helper)
    return helper.installed_entries(text)


def page_allocate_bindings(text):
    current=leaf_body(text,'13fe50')
    if not current or 'if(halo2::native_page_allocate_detail::run(s,'not in current[0]:return[]
    spec=importlib.util.spec_from_file_location('native_page_allocate_bindings',Path(__file__).with_name('native_page_allocate_replacements.py'))
    helper=importlib.util.module_from_spec(spec);spec.loader.exec_module(helper)
    return helper.installed_entries(text)


def stack_probe_bindings(text):
    if 'if(halo2::native_stack_probe_detail::run(s'not in text:return[]
    spec=importlib.util.spec_from_file_location('native_stack_probe_bindings',Path(__file__).with_name('native_stack_probe_replacements.py'))
    helper=importlib.util.module_from_spec(spec);spec.loader.exec_module(helper)
    return helper.installed_entries(text)


def resource_busy_bindings(text):
    if not any(current and 'if(halo2::native_resource_busy_detail::'in current[0]for current in(leaf_body(text,'12fcb0'),leaf_body(text,'4057f0'))):return[]
    spec=importlib.util.spec_from_file_location('native_resource_busy_bindings',Path(__file__).with_name('native_resource_busy_replacements.py'))
    helper=importlib.util.module_from_spec(spec);spec.loader.exec_module(helper)
    return helper.installed_entries(text)


def halfword_bit_query_helper():
    spec=importlib.util.spec_from_file_location('native_halfword_bit_query_bindings',Path(__file__).with_name('native_halfword_bit_query_replacements.py'))
    helper=importlib.util.module_from_spec(spec);spec.loader.exec_module(helper)
    return helper


def object_node_bindings(text):
    if 'if(halo2::native_object_node_rebuild_detail::bridge(s,'not in text and 'if(halo2::native_object_animation_detail::bridge(s,'not in text:return([],[])
    spec=importlib.util.spec_from_file_location('native_object_node_bindings',Path(__file__).with_name('native_object_node_rebuild_replacements.py'))
    helper=importlib.util.module_from_spec(spec);spec.loader.exec_module(helper)
    installed=helper.installed_entries(text)
    return([entry for entry in installed if entry=='bf0c0'],[entry for entry in installed if entry!='bf0c0'])


def install_halfword_bit_query(text,output):
    original=leaf_body(text,'fa5d0')
    if not original or original[1]!='WorldState':return output,[]
    helper=halfword_bit_query_helper();canonical=helper.canonical_body(original[0])
    # A second specialization may already have the exact cursor primitive.
    # Restore only that emitted statement shape before the whole-body pin.
    canonical=re.sub(r's\.instruction_literal\((0x[0-9a-f]+u)\);',
        r'if(s.services.instruction){s.services.instruction(\1);}',canonical)
    if digest(canonical)!=helper.PIN:raise ValueError('Complete FA5D0 specialization body drift')
    current=leaf_body(output,'fa5d0');body=current[0];start=body.index('{')+1
    if not body[start:].startswith(helper.PREFIX):body=body[:start]+helper.PREFIX+body[start:]
    body=body.replace(helper.ORIGINAL_SHIFT,helper.ORDERED_SHIFT)
    output=output[:current.start()]+body+output[current.end():]
    if helper.INCLUDE not in output:output=helper.INCLUDE+output
    return output,['fa5d0']


def install_leaves(canonical, output):
    installed = []
    for name, (expected, kernel, final_pc) in LEAVES.items():
        original = leaf_body(canonical, name)
        if not original:
            continue
        state = original[1]
        pin = digest(original[0].replace(state + ' &s', 'STATE &s'))
        if pin not in (expected if isinstance(expected, tuple) else (expected,)):
            continue
        if name in ('14cea0', '243450', '145560', '144cf0', '14dd70', '2e44d0', '2e09e0'):
            mapping=MAPPING.search(canonical)
            addresses={int(a,16):int(b,16) for a,b in CASE.findall(mapping['cases'])}
            if any(addresses.get(int(call[1],16))!=int(call[1],16) for call in CALL.finditer(original[0])):
                continue
            if name=='2e09e0' and addresses.get(0x2e09e0)!=0x2e44d0:
                continue
        current = leaf_body(output, name)
        if not current:
            continue
        if name in ('2e44d0', '2e46e0', '2e09e0'):
            # The recovered SSE destination owns dual-NaN payload selection.
            # World selects its 2E09E0 body for TU1.5 2E44D0.
            # Pin it in the translated reference as well as the native kernel;
            # callback removal otherwise lets the compiler swap operands.
            body = current[0].replace('_mm_add_ps(', 'halo2::native_tu15_leaves::ordered_add_ps(')
            body = body.replace('_mm_mul_ps(', 'halo2::native_tu15_leaves::ordered_mul_ps(')
            output = output[:current.start()] + body + output[current.end():]
            current = leaf_body(output, name)
        if name in ('14cea0', '243450'):
            body = current[0].replace('_mm_add_ss(', 'halo2::native_tu15_leaves::ordered_add_ss(')
            body = body.replace('_mm_mul_ss(', 'halo2::native_tu15_leaves::ordered_mul_ss(')
            if name=='14cea0':
                # A read can stop between the arithmetic and the next FLD.
                # Preserve C1 in this authenticated fallback as in the native
                # predicate. For example PC24 FMUL at 14CECB can round up.
                for helper, op, count in (('mul', '*', 5), ('add', '+', 2), ('sub', '-', 2)):
                    operand = f'={helper}(s.fp.st('
                    if body.count(operand) != count:
                        raise ValueError('14CEA0 x87 arithmetic changed')
                    body = body.replace(operand,
                        f"=halo2::native_tu15_leaves::portal_binary<'{op}'>(s.fp.status,s.fp.st(")
                body=body.replace('u(spill(s.fp.st(0)))',
                    'halo2::native_tu15_leaves::portal_spill_word(s.fp.st(0),s.fp.status)')
            output = output[:current.start()] + body + output[current.end():]
            current = leaf_body(output, name)
        if name=='2ea050':
            body=current[0].replace('u(spill(s.fp.st(0)))',
                'halo2::native_tu15_leaves::portal_spill_word(s.fp.st(0),s.fp.status)')
            output=output[:current.start()]+body+output[current.end():]
            current=leaf_body(output,name)
        if name in ('2e44d0','2e46e0','2e09e0','2ea050'):
            body=current[0].replace('vw(s.memory,','halo2::native_tu15_leaves::aligned_vw(s.memory,')
            body=body.replace('v(s.memory,','halo2::native_tu15_leaves::aligned_v(s.memory,')
            output=output[:current.start()]+body+output[current.end():]
            current=leaf_body(output,name)
        # An admission prefix inside the original body, as the normalize
        # bridge: the partitioner owns only hex-named bodies with the
        # canonical trailer, and the original instructions stay intact.
        start = current[0].index('{\n') + 2
        admission='s.selected_observation_pcs && ' if name in ('2e6240', '2e09e0') else ''
        if name=='14dd70':admission='halo2::native_tu15_leaves::x87_room(s,2u) && '
        override = ''
        if name=='2e09e0' or (name=='2e44d0' and pin==LEAVES['2e44d0'][0][1]):
            override = ('    static const bool reference_transform = [] {\n'
                        '        const auto* value = std::getenv("HALO2_REFERENCE_COLLISION_TRANSFORM_COMPOSE");\n'
                        '        return value && *value;\n'
                        '    }();\n')
            admission += '!reference_transform && '
        marker = (f'    // BEGIN native leaf{name}\n' + override +
                  f'    if({admission}halo2::native_tu15_leaves::run(s,[](auto &io,auto &m){{halo2::native_tu15_leaves::{kernel}(io,m);}},\n'
                  f'        [](auto &r){{run_{name}(r);}},0x{final_pc:x}u))return;\n'
                  f'    // END native leaf{name}\n')
        body = current[0][:start] + marker + current[0][start:]
        output = output[:current.start()] + body + output[current.end():]
        installed.append(name)
    if installed:
        output = LEAF_INCLUDE + output
        if any(name in installed for name in ('2e6240', '2e9df0', '2e9fd0')):
            output = BROADPHASE_LEAF_INCLUDE + output
        if any(name in installed for name in ('14cea0', '243450')):
            output = PORTAL_LEAF_INCLUDE + output
        if any(name in installed for name in ('2ea050','2eb0c0')):
            output = BOUNDS_LEAF_INCLUDE + output
    return output, installed


def install_temporary_abi(canonical,output):
    installed=[]
    bindings={0x37a5f8:0x37e0a8,0x487638:0x48c938,0x2e7df1:0x2eba71,
        0x2e80e0:0x2eb8a0,0x2e811a:0x2eb8da}
    mapping={int(a,16):int(b,16) for a,b in CASE.findall(MAPPING.search(canonical)['cases'])}
    for name,(pin,operation,actual) in TEMPORARY_ABI_ENTRIES.items():
        original=leaf_body(canonical,name)
        if not original or original[1]!='ObservedWorldState':
            continue
        if digest(original[0].replace(original[1]+' &s','STATE &s'))!=pin:
            continue
        if any(mapping.get(int(call[1],16))!=bindings.get(int(call[1],16)) for call in CALL.finditer(original[0])):
            continue
        current=leaf_body(output,name)
        start=current[0].index('{\n')+2
        prefix=(f'    if(halo2::native_partition_temporary_detail::{operation}(s,\n'
            '        [](auto &v,std::uint32_t target,std::uint32_t site){dispatch(v,target,site,false);}))return;\n')
        body=current[0][:start]+prefix+current[0][start:]
        output=output[:current.start()]+body+output[current.end():]
        installed.append(actual)
    if installed:output=TEMPORARY_ABI_INCLUDE+output
    return output,installed


def install_array_abi(canonical,output):
    installed=[]
    world_growth_entries=[]
    bindings={0x487638:0x48c938,0x2df72f:0x2e31ff,0x2df745:0x2e3215,
        0x2df768:0x2e3238,0x2df7ae:0x2e327e,0x2df7c0:0x2e3290,0x2df7e3:0x2e32b3}
    mapping={int(a,16):int(b,16) for a,b in CASE.findall(MAPPING.search(canonical)['cases'])}
    for name,(pins,operation,actual) in ARRAY_ABI_ENTRIES.items():
        original=leaf_body(canonical,name)
        if not original or digest(original[0].replace(original[1]+' &s','STATE &s')) not in pins:
            continue
        if any(mapping.get(int(call[1],16))!=bindings.get(int(call[1],16),int(call[1],16)) for call in CALL.finditer(original[0])):
            continue
        actual_pcs='s.selected_observation_pcs' if original[1]=='ObservedWorldState' else ('true' if name.startswith('2e') else 'false')
        if operation=='copy':prefix=f'    if(halo2::native_array_abi_detail::copy(s,{actual_pcs}))return;\n'
        else:
            reserve='true' if operation=='reserve' else 'false'
            call_site='site+0x3ad0u' if name.startswith('2e') else 'site'
            prefix=('    if(halo2::native_array_abi_detail::run(s,\n'
                f'        [](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,{call_site},false);}}, {reserve},{actual_pcs}))return;\n')
        if original[1]=='ObservedWorldState' and name in ('2df780','2df360'):
            if operation=='grow':
                prefix=('    if(halo2::native_tu15_array_growth_frame::grow(s,\n'
                    '        [](auto &v,std::uint32_t target,std::uint32_t site,bool tail){\n'
                    '            dispatch(v,target,v.selected_observation_pcs?site-0x3ad0u:site,tail);\n'
                    '        },s.selected_observation_pcs))return;\n')+prefix
            else:
                prefix=('    if(halo2::native_tu15_array_growth_frame::copy(s,s.selected_observation_pcs))return;\n')+prefix
            world_growth_entries.append(actual)
        current=leaf_body(output,name);start=current[0].index('{\n')+2
        body=current[0][:start]+prefix+current[0][start:]
        output=output[:current.start()]+body+output[current.end():];installed.append(actual)
    if installed:output=ARRAY_ABI_INCLUDE+output
    if world_growth_entries:output=ARRAY_GROWTH_FRAME_INCLUDE+output
    return output,installed,world_growth_entries


def _with_sibling_tools(operation):
    """Support file-based callers of passes whose providers also import siblings."""
    @wraps(operation)
    def run(*args, **kwargs):
        directory = str(Path(__file__).resolve().parent)
        if directory in sys.path:
            return operation(*args, **kwargs)
        # Direct script execution already has this directory. An isolated
        # importlib loader does not. Restore its search path on refusals too.
        sys.path.insert(0, directory)
        try:
            return operation(*args, **kwargs)
        finally:
            sys.path.remove(directory)
    return run


@_with_sibling_tools
def prepare_operands(text, *, install_native_owners=False):
    """Prepare mapped operands and source-owned bridges without the late owner installers.

    The production pass includes spatial owners at their original ordering
    point and groups their adjacent stack pops. File-local consumers can
    replay the source-owned format independently of those installations.
    """
    mopp_aabb_entries=[]
    if 'static void run_305e40(ObservedWorldState &s)' in text:
        from native_mopp_aabb_replacements import installed_entries as mopp_aabb_bindings
        mopp_aabb_entries=mopp_aabb_bindings(text)
    mopp_aabb_canonical_entries=[]
    if 'static void run_305e40(State &s)' in text:
        from native_mopp_aabb_canonical_replacements import installed_entries as canonical_mopp_bindings
        mopp_aabb_canonical_entries=canonical_mopp_bindings(text)
    # Preserve the older complete MOPP owner's authenticated rejection order.
    polygon_support_entries=[]
    if 'halo2::native_polygon_support_detail::bridge(s)' in text or '#include "physics/runtime/native_tu15_polygon_support_frame.hpp"' in text:
        import native_polygon_support_replacements as polygon_support_owner
        from native_polygon_prepared_owners import installed as installed_polygon_owner
        installed_polygon_owner(text,polygon_support_owner,'support')
        polygon_support_entries=['1f6610']
    polygon_feature_entries=[]
    if 'halo2::native_polygon_features_detail::bridge(s)' in text or '#include "physics/runtime/native_tu15_polygon_features_abi.hpp"' in text:
        feature_spec=importlib.util.spec_from_file_location('native_polygon_feature_binding',Path(__file__).with_name('native_polygon_features_replacements.py'))
        feature_helper=importlib.util.module_from_spec(feature_spec);feature_spec.loader.exec_module(feature_helper)
        from native_polygon_prepared_owners import installed as installed_polygon_owner
        installed_polygon_owner(text,feature_helper,'features')
        polygon_feature_entries=['1f6690']
    simplex_triangle_entries=[]
    if 'halo2::native_simplex_triangle_detail::bridge(s)' in text or '#include "physics/runtime/native_tu15_simplex_triangle_source_owner.hpp"' in text:
        triangle_spec=importlib.util.spec_from_file_location('native_simplex_triangle_binding',Path(__file__).with_name('native_simplex_triangle_replacements.py'))
        triangle_helper=importlib.util.module_from_spec(triangle_spec);triangle_spec.loader.exec_module(triangle_helper)
        simplex_triangle_entries=triangle_helper.installed_entries(text)
    simplex_triangle_scene_entries=[]
    if 'halo2::native_simplex_triangle_detail::bridge_actual(s)' in text or '#include "physics/runtime/native_tu15_simplex_triangle_abi.hpp"' in text:
        scene_triangle_spec=importlib.util.spec_from_file_location('native_simplex_triangle_scene_binding',Path(__file__).with_name('native_simplex_triangle_scene_replacements.py'))
        scene_triangle_helper=importlib.util.module_from_spec(scene_triangle_spec);scene_triangle_spec.loader.exec_module(scene_triangle_helper)
        simplex_triangle_scene_entries=scene_triangle_helper.installed_entries(text)
    mapping = MAPPING.search(text)
    if not mapping or text.count(HEADER) != 1:
        raise ValueError('Unsupported canonical native operand mapping')
    pairs = [(int(a, 16), int(b, 16)) for a, b in CASE.findall(mapping['cases'])]
    addresses = dict(pairs)
    if len(addresses) != len(pairs):
        raise ValueError('Duplicate canonical native operand mapping')
    masked = NON_CODE.sub(lambda match: ' ' * len(match[0]), text)
    result, cursor, unknown = [], 0, 0
    counts = Counter()
    for call in CALL.finditer(masked):
        literal = int(call[1], 16)
        if literal not in addresses:
            unknown += 1
            continue
        translated = addresses[literal]
        replacement = (f'0x{literal:x}u' if literal == translated else
                       f'({call[2]}==SourcePhysicsContactImage::MapPack11?'
                       f'0x{literal:x}u:0x{translated:x}u)')
        result.extend((text[cursor:call.start()], replacement))
        cursor = call.end()
        counts[(literal, translated)] += 1
    result.append(text[cursor:])
    output = ''.join(result)
    cursor_calls = 0
    if any(f'#include "{header}"' in text for header in CURSOR_STATE_HEADERS):
        # These canonical states implement/inherit the same cursor contract.
        # Other generated modules keep their existing callback expression.
        masked = NON_CODE.sub(lambda match: ' ' * len(match[0]), output)
        # The two vehicle rate kernels have already decided whether the
        # cursor, observer and backing permit a native call. A refusal must
        # deliver the full callback sequence even with a valid executor.
        rate_fallback = 'vehicle_rate_native_eligible(s,selected,' in masked
        pieces, cursor = [], 0
        for call in INSTRUCTION.finditer(masked):
            if rate_fallback and 0x208d80 <= int(call[1][:-1], 16) < 0x208ed0:
                continue
            pieces.extend((output[cursor:call.start()], f's.instruction_literal({call[1]});'))
            cursor = call.end()
            cursor_calls += 1
        pieces.append(output[cursor:])
        output = ''.join(pieces)
    leaves = []
    if cursor_calls or '#include "physics/runtime/physics_world_runtime_internal.hpp"' in text:
        output, leaves = install_leaves(text, output)
    spatial_entries=[]
    if install_native_owners and (cursor_calls or '#include "physics/runtime/physics_world_runtime_internal.hpp"' in text):
        output,spatial_entries=spatial_owner_bindings(text,output)
    output,temporary_entries=install_temporary_abi(text,output)
    output,array_entries,array_growth_world_entries=install_array_abi(text,output)
    main_heap_entries=[]
    for name,(pin,operation,actual) in MAIN_HEAP_ENTRIES.items():
        original=leaf_body(text,name)
        if not original or digest(original[0].replace(original[1]+' &s','STATE &s'))!=pin:continue
        if not all(addresses.get(int(m[1],16))=={0x22e42a:0x232d2a}.get(int(m[1],16)) for m in CALL.finditer(original[0])):continue
        current=leaf_body(output,name);start=current[0].index('{\n')+2
        prefix=(f'    if(halo2::native_main_heap_detail::{operation}(s'+
            (',\n        [](auto &v,std::uint32_t target,std::uint32_t site){dispatch(v,target,site,false);}' if operation=='release' else '')+'))return;\n')
        body=current[0][:start]+prefix+current[0][start:]
        output=output[:current.start()]+body+output[current.end():];main_heap_entries.append(actual)
    if main_heap_entries:output=MAIN_HEAP_INCLUDE+output
    heap_allocation_entries=[]
    heap_allocation_addresses={0x22e253:0x232b53,0x22e367:0x232c67,0x22e35c:0x232c5c,
        0x22e411:0x232d11,0x22e47b:0x232d7b,0x22e470:0x232d70}
    for name,(pin,operation,actual) in MAIN_HEAP_ALLOCATION_ENTRIES.items():
        original=leaf_body(text,name)
        if not original or digest(original[0].replace(original[1]+' &s','STATE &s'))!=pin:continue
        if not all(addresses.get(int(m[1],16))==heap_allocation_addresses.get(int(m[1],16)) for m in CALL.finditer(original[0])):continue
        current=leaf_body(output,name);start=current[0].index('{\n')+2
        prefix=(f'    if(halo2::native_main_heap_allocation_detail::{operation}(s'+
            (',\n        [](auto &v,std::uint32_t target,std::uint32_t site){dispatch(v,target,site,false);}' if operation!='probe_gap' else '')+'))return;\n')
        body=current[0][:start]+prefix+current[0][start:]
        output=output[:current.start()]+body+output[current.end():];heap_allocation_entries.append(actual)
    if heap_allocation_entries:output=MAIN_HEAP_ALLOCATION_INCLUDE+output
    raw_entries=[]
    for name,(pin,operation) in RAW_ALLOCATOR_ENTRIES.items():
        original=leaf_body(text,name)
        if not original or digest(original[0].replace(original[1]+' &s','STATE &s'))!=pin:continue
        if any(CALL.finditer(original[0])):continue
        current=leaf_body(output,name);start=current[0].index('{\n')+2
        prefix=(f'    if(halo2::native_raw_allocator_detail::{operation}(s,\n'
            '        [](auto &v,std::uint32_t target,std::uint32_t site,bool tail){dispatch(v,target,site,tail);}))return;\n')
        body=current[0][:start]+prefix+current[0][start:]
        output=output[:current.start()]+body+output[current.end():];raw_entries.append(name)
    if raw_entries:output=RAW_ALLOCATOR_INCLUDE+output
    initialized_default_heap_entries = []
    cold_default_heap_without_pages_entries = []
    cold_default_heap_publication_entries = []
    cold_default_heap_first_allocation_entries = []
    cold_default_heap_retry_until_renderer_entries = []
    original_default_heap = leaf_body(text, '149930')
    if original_default_heap and digest(original_default_heap[0].replace(
            original_default_heap[1] + ' &s', 'STATE &s')) == DEFAULT_HEAP_BODY_PIN:
        current = leaf_body(output, '149930')
        start = current[0].index('{\n') + 2
        prefix = '    if(halo2::native_lazy_heap_detail::run_initialized(s))return;\n'
        body = current[0]
        statistics = leaf_body(text, '1cd130')
        if statistics and digest(statistics[0].replace(
                statistics[1] + ' &s', 'STATE &s')) == DEFAULT_HEAP_STATISTICS_BODY_PIN:
            prefix += '    if(halo2::native_lazy_heap_detail::run_without_physical_pages(s))return;\n'
            cold_default_heap_without_pages_entries.append('149930')
            publication = 'L149a55: '
            if body.count(publication) != 1:
                raise ValueError('Authenticated default-heap publication join changed')
            body = body.replace(publication, publication +
                'if(halo2::native_lazy_heap_detail::publish_physical_backing(s))return;\n',1)
            cold_default_heap_publication_entries.append('149a55')
        body = body[:start] + prefix + body[start:]
        output = INITIALIZED_DEFAULT_HEAP_INCLUDE + output[:current.start()] + body + output[current.end():]
        initialized_default_heap_entries.append('149930')
    physical_protection_entries = []
    original_protection = leaf_body(text, '2db4ca')
    if original_protection and digest(original_protection[0].replace(
            original_protection[1] + ' &s', 'STATE &s')) == PHYSICAL_PROTECTION_BODY_PIN:
        current = leaf_body(output, '2db4ca')
        start = current[0].index('{\n') + 2
        prefix = ('    if(halo2::native_physical_protection_detail::run(s,\n'
                  '        [](auto &v,std::uint32_t target,std::uint32_t site,bool tail){dispatch(v,target,site,tail);}))return;\n')
        body = current[0][:start] + prefix + current[0][start:]
        output = PHYSICAL_PROTECTION_INCLUDE + output[:current.start()] + body + output[current.end():]
        physical_protection_entries.append('2db4ca')
    physical_callback_entries = []
    original_callbacks = leaf_body(text, '12ef10')
    if original_callbacks and digest(original_callbacks[0].replace(
            original_callbacks[1] + ' &s', 'STATE &s')) == PHYSICAL_CALLBACKS_BODY_PIN:
        if not all(addresses.get(int(call[1], 16)) == int(call[1], 16)
                   for call in CALL.finditer(original_callbacks[0])):
            raise ValueError('Authenticated physical notification operands remap')
        current = leaf_body(output, '12ef10')
        start = current[0].index('{\n') + 2
        prefix = ('    if(halo2::native_physical_callbacks_detail::run(s,\n'
                  '        [](auto &v,std::uint32_t target,std::uint32_t site,bool tail){dispatch(v,target,site,tail);}))return;\n')
        body = current[0][:start] + prefix + current[0][start:]
        output = output[:current.start()] + body + output[current.end():]
        physical_callback_entries.append('12ef10')
    physical_cleanup_entries = []
    original_cleanup = leaf_body(text, '12ef60')
    if original_cleanup and digest(original_cleanup[0].replace(
            original_cleanup[1] + ' &s', 'STATE &s')) == PHYSICAL_CLEANUP_BODY_PIN:
        if not all(addresses.get(int(call[1], 16)) == int(call[1], 16)
                   for call in CALL.finditer(original_cleanup[0])):
            raise ValueError('Authenticated physical cleanup operands remap')
        current = leaf_body(output, '12ef60')
        start = current[0].index('{\n') + 2
        prefix = ('    if(halo2::native_physical_cleanup_detail::run(s,\n'
                  '        [](auto &v,std::uint32_t target,std::uint32_t site,bool tail){dispatch(v,target,site,tail);}))return;\n')
        body = current[0][:start] + prefix + current[0][start:]
        output = output[:current.start()] + body + output[current.end():]
        physical_cleanup_entries.append('12ef60')
    allocator_owner_entries=[];tick_conversion_entries=[];heap_statistics_entries=[];physical_epoch_entries=[];bsp_surface_2d_entries=[];bsp_polygon_entries=[];datum_delete_entries=[];stack_probe_entries=[];resource_busy_entries=[];object_prediction_copy_entries=[]
    physical_allocation_entries = []
    dispatch_pattern=r'static void dispatch\(WorldState &s,std::uint32_t target,std::uint32_t site,bool tail\)\{[^\n]*\}'
    original_dispatch=re.search(dispatch_pattern,text)
    fresh_dispatch=False
    if original_dispatch and digest(original_dispatch[0])==ALLOCATOR_OWNER_FRESH_DISPATCH_PIN:
        extra=leaf_body(text,'fa5d0')
        fresh_dispatch=(original_dispatch[0].count(ALLOCATOR_OWNER_FRESH_CASE)==1 and
            digest(original_dispatch[0].replace(ALLOCATOR_OWNER_FRESH_CASE,'',1))==ALLOCATOR_OWNER_DISPATCH_PIN and
            extra is not None and digest(halfword_bit_query_helper().canonical_body(extra[0]))==ALLOCATOR_OWNER_FRESH_BODY_PIN)
    if original_dispatch and(digest(original_dispatch[0])==ALLOCATOR_OWNER_DISPATCH_PIN or fresh_dispatch):
        current_dispatch=re.search(dispatch_pattern,output);body=current_dispatch[0]
        fallback='default:s.required(site,target,tail);return;}}'
        if body.count(fallback)!=1:raise ValueError('Authenticated native allocator dispatch fallback changed')
        adapter=('if(halo2::native_allocator_owner_detail::dispatch(s,target,'
            '[](auto &v,std::uint32_t owner,std::uint32_t call_site,bool is_tail){dispatch(v,owner,call_site,is_tail);}))return;')
        body=body.replace(fallback,'default:'+adapter+'s.required(site,target,tail);return;}}')
        output=ALLOCATOR_OWNER_INCLUDE+output[:current_dispatch.start()]+body+output[current_dispatch.end():]
        if initialized_default_heap_entries and physical_protection_entries:
            current = leaf_body(output, '149930')
            anchor = DEFAULT_HEAP_PHYSICAL_ALLOCATION_CALL
            if current[0].count(anchor) != 1:
                raise ValueError('Authenticated default-heap physical allocation call changed')
            native = anchor.replace('dispatch(s,target,0x149984u,false);',
                'if(!halo2::native_physical_allocation_detail::run(s,'
                '[](auto &v,std::uint32_t owner,std::uint32_t pc,bool tail){dispatch(v,owner,pc,tail);}))'
                'dispatch(s,target,0x149984u,false);')
            body = current[0].replace(anchor, native, 1)
            output = PHYSICAL_ALLOCATION_INCLUDE + output[:current.start()] + body + output[current.end():]
            physical_allocation_entries.append(f'{PHYSICAL_ALLOCATION_ACTUAL_OWNER_IMAGE[0]:x}')
        if initialized_default_heap_entries and not original_callbacks:
            current = leaf_body(output, '149930')
            anchor = DEFAULT_HEAP_PHYSICAL_CALLBACK_CALL
            if current[0].count(anchor) != 1:
                raise ValueError('Authenticated default-heap physical notification call changed')
            native = anchor.replace('dispatch(s,target,0x1499a3u,false);',
                'if(!halo2::native_physical_callbacks_detail::run(s,'
                '[](auto &v,std::uint32_t owner,std::uint32_t pc,bool tail){dispatch(v,owner,pc,tail);}))'
                'dispatch(s,target,0x1499a3u,false);')
            body = current[0].replace(anchor, native, 1)
            output = output[:current.start()] + body + output[current.end():]
            physical_callback_entries.append('12ef10')
        if initialized_default_heap_entries and not original_cleanup:
            current = leaf_body(output, '149930')
            anchor = DEFAULT_HEAP_PHYSICAL_CLEANUP_CALL
            if current[0].count(anchor) != 1:
                raise ValueError('Authenticated default-heap physical cleanup call changed')
            native = anchor.replace('dispatch(s,target,0x1499a8u,false);',
                'if(!halo2::native_physical_cleanup_detail::run(s,'
                '[](auto &v,std::uint32_t owner,std::uint32_t pc,bool tail){dispatch(v,owner,pc,tail);}))'
                'dispatch(s,target,0x1499a8u,false);')
            body = current[0].replace(anchor, native, 1)
            output = output[:current.start()] + body + output[current.end():]
            physical_cleanup_entries.append('12ef60')
        allocator_owner_entries=[f'{owner:x}' for owner in ALLOCATOR_ACTUAL_OWNER_BYTES]
        tick_conversion_entries=[f'{owner:x}' for owner in TICK_CONVERSION_ACTUAL_OWNER_IMAGES]
        heap_statistics_entries=[f'{owner:x}' for owner in HEAP_STATISTICS_ACTUAL_OWNER_IMAGES]
        physical_epoch_entries=[f'{owner:x}' for owner in PHYSICAL_EPOCH_ACTUAL_OWNER_IMAGES]
        bsp_surface_2d_entries=[f'{owner:x}' for owner in BSP_SURFACE_2D_ACTUAL_OWNER_IMAGES]
        bsp_polygon_entries=[f'{owner:x}' for owner in BSP_SURFACE_POLYGON_ACTUAL_OWNER_IMAGES]
        datum_delete_entries=[f'{owner:x}' for owner in DATUM_DELETE_ACTUAL_OWNER_IMAGES]
        stack_probe_entries=[f'{owner:x}' for owner in STACK_PROBE_ACTUAL_OWNER_IMAGES]
        resource_busy_entries=[f'{owner:x}' for owner in RESOURCE_BUSY_ACTUAL_OWNER_IMAGES]
        object_prediction_copy_entries=[f'{owner:x}' for owner in OBJECT_PREDICTION_COPY_ACTUAL_OWNER_IMAGES]
    if physical_callback_entries:
        output = PHYSICAL_CALLBACKS_INCLUDE + output
    if physical_cleanup_entries:
        output = PHYSICAL_CLEANUP_INCLUDE + output
    physical_pressure_entries = []
    original_pressure = leaf_body(text, '12edf0')
    if original_pressure and digest(original_pressure[0].replace(
            original_pressure[1] + ' &s', 'STATE &s')) == PHYSICAL_PRESSURE_BODY_PIN:
        page_count = leaf_body(text, '140430')
        if not page_count or digest(page_count[0].replace(
                page_count[1] + ' &s', 'STATE &s')) != PHYSICAL_PRESSURE_PAGE_COUNT_PIN:
            raise ValueError('Authenticated physical pressure page count changed')
        if not all(addresses.get(int(call[1], 16)) == int(call[1], 16)
                   for match in (original_pressure, page_count) for call in CALL.finditer(match[0])):
            raise ValueError('Authenticated physical pressure operands remap')
        current = leaf_body(output, '12edf0')
        start = current[0].index('{\n') + 2
        prefix = ('    if(halo2::native_physical_pressure_detail::run(s,\n'
                  '        [](auto &v,std::uint32_t target,std::uint32_t site,bool tail){dispatch(v,target,site,tail);}))return;\n')
        body = current[0][:start] + prefix + current[0][start:]
        output = output[:current.start()] + body + output[current.end():]
        physical_pressure_entries.append('12edf0')
    if allocator_owner_entries and initialized_default_heap_entries and not original_pressure:
        current = leaf_body(output, '149930')
        anchor = DEFAULT_HEAP_PHYSICAL_PRESSURE_CALL
        if current[0].count(anchor) != 1:
            raise ValueError('Authenticated default-heap physical pressure call changed')
        native = anchor.replace('dispatch(s,target,0x1499ceu,false);',
            'if(!halo2::native_physical_pressure_detail::run(s,'
            '[](auto &v,std::uint32_t owner,std::uint32_t pc,bool tail){dispatch(v,owner,pc,tail);}))'
            'dispatch(s,target,0x1499ceu,false);')
        body = current[0].replace(anchor, native, 1)
        output = output[:current.start()] + body + output[current.end():]
        physical_pressure_entries.append('12edf0')
    if physical_pressure_entries:
        output = PHYSICAL_PRESSURE_INCLUDE + output
    millis = leaf_body(text, '33b590')
    if (cold_default_heap_publication_entries and physical_allocation_entries and
            physical_callback_entries and physical_cleanup_entries and physical_pressure_entries and
            '12f0c0' in physical_epoch_entries and '22a5c0' in tick_conversion_entries and
            millis and digest(millis[0].replace(millis[1] + ' &s', 'STATE &s')) ==
            DEFAULT_HEAP_MILLISECONDS_BODY_PIN):
        current = leaf_body(output, '149930')
        body = current[0]
        first_entry='    if(halo2::native_lazy_heap_detail::run_without_physical_pages(s))return;\n'
        renderer_call='s.instruction_literal(0x149a14u);'
        if body.count(first_entry)!=1 or body.count(renderer_call)!=1:
            raise ValueError('Authenticated default-heap renderer call continuation changed')
        native_entry=(
            '    const auto exit=halo2::native_lazy_heap_detail::run_with_physical_pages(s,\n'
            '        [](auto &v,std::uint32_t target,std::uint32_t site,bool tail){\n'
            '            const auto route=[](auto &w,std::uint32_t owner,std::uint32_t pc,bool jump){dispatch(w,owner,pc,jump);};\n'
            '            switch(target){\n'
            '            case 0x12fe00u: if(halo2::native_physical_allocation_detail::run(v,route))return;break;\n'
            '            case 0x12ef10u: if(halo2::native_physical_callbacks_detail::run(v,route))return;break;\n'
            '            case 0x12ef60u: if(halo2::native_physical_cleanup_detail::run(v,route))return;break;\n'
            '            case 0x12edf0u: if(halo2::native_physical_pressure_detail::run(v,route))return;break;\n'
            '            case 0x33b590u: if(!halo2::native_lazy_heap_detail::read_milliseconds(v))run_33b590(v);return;\n'
            '            }\n'
            '            route(v,target,site,tail);\n'
            '        },halo2::native_lazy_heap_detail::StopAt::renderer_call);\n'
            '    if(exit==halo2::native_lazy_heap_detail::ColdHeapExit::returned)return;\n'
            '    if(exit==halo2::native_lazy_heap_detail::ColdHeapExit::renderer)goto L149a14_native;\n')
        body=body.replace(first_entry,first_entry+native_entry,1).replace(
            renderer_call,'L149a14_native: '+renderer_call,1)
        cold_default_heap_first_allocation_entries.append('149930')
        cold_default_heap_retry_until_renderer_entries.append('149a14')
        output = output[:current.start()] + body + output[current.end():]
    arena_entries=[]
    for name,(pin,operation) in STACK_ARENA_ENTRIES.items():
        original=leaf_body(text,name)
        if not original or digest(original[0].replace(original[1]+' &s','STATE &s'))!=pin:continue
        if not all(addresses.get(int(m[1],16))==int(m[1],16) for m in CALL.finditer(original[0])):continue
        current=leaf_body(output,name);start=current[0].index('{\n')+2
        prefix=(f'    if(halo2::native_stack_arena_detail::{operation}(s,\n'
            '        [](auto &v,std::uint32_t target,std::uint32_t site){dispatch(v,target,site,false);}))return;\n')
        body=current[0][:start]+prefix+current[0][start:]
        output=output[:current.start()]+body+output[current.end():];arena_entries.append(name)
    if arena_entries:output=STACK_ARENA_INCLUDE+output
    allocator_entries=[]
    allocator_bindings={0x480d98:0x486064,0x480d9c:0x486068,0x480da0:0x48606c,0x480da4:0x486070,
        0x148a2f:0x149dbf,0x148a40:0x149dd0,0x1485a0:0x149930,0x148a49:0x149dd9,
        0x148a52:0x149de2,0x148aa5:0x149e35,0x148adb:0x149e6b,0x148aed:0x149e7d,
        0xf0340:0xf0340,0x15030:0x15030}
    for name,(pin,operation,actual) in ARRAY_ALLOCATOR_ENTRIES.items():
        original=leaf_body(text,name)
        if not original or digest(original[0].replace(original[1]+' &s','STATE &s'))!=pin:continue
        if not all(addresses.get(int(m[1],16))==allocator_bindings.get(int(m[1],16)) for m in CALL.finditer(original[0])):continue
        current=leaf_body(output,name);start=current[0].index('{\n')+2
        prefix=(f'    if(halo2::native_array_allocator_detail::{operation}(s,\n'
            '        [](auto &v,std::uint32_t target,std::uint32_t site,bool tail){dispatch(v,target,site,tail);}))return;\n')
        body=current[0][:start]+prefix+current[0][start:]
        output=output[:current.start()]+body+output[current.end():];allocator_entries.append(actual)
    if allocator_entries:output=ARRAY_ALLOCATOR_INCLUDE+output
    pool_entries=[]
    original=leaf_body(text,'22eb20')
    if original and digest(original[0].replace(original[1]+' &s','STATE &s'))==POOL_RELEASE_PIN:
        bindings={0xf0388:0xf0388,0x46927c:0x46e33c,0x22eb83:0x233483}
        if all(addresses.get(int(m[1],16))==bindings.get(int(m[1],16)) for m in CALL.finditer(original[0])):
            current=leaf_body(output,'22eb20');start=current[0].index('{\n')+2
            prefix=('    if(halo2::native_pool_allocator_detail::release(s,\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site){dispatch(v,target,site,false);}))return;\n')
            body=current[0][:start]+prefix+current[0][start:]
            output=POOL_ALLOCATOR_INCLUDE+output[:current.start()]+body+output[current.end():];pool_entries=['233420']
    original=leaf_body(text,'22e950')
    if original and digest(original[0].replace(original[1]+' &s','STATE &s'))==POOL_ALLOCATION_PIN:
        if all(addresses.get(int(m[1],16))==int(m[1],16) for m in CALL.finditer(original[0])):
            current=leaf_body(output,'22e950');start=current[0].index('{\n')+2
            prefix='    if(halo2::native_pool_allocator_detail::allocate(s))return;\n'
            body=current[0][:start]+prefix+current[0][start:]
            output=output[:current.start()]+body+output[current.end():]
            if POOL_ALLOCATOR_INCLUDE not in output:output=POOL_ALLOCATOR_INCLUDE+output
            pool_entries.append('233250')
    addition_entries=[]
    original=leaf_body(text,'2e8a00')
    if original and digest(original[0].replace(original[1]+' &s','STATE &s'))==BROADPHASE_ADDITION_PIN:
        bindings={0x37a6b8:0x37e168,0x418c20:0x41c6a0,0x418c10:0x41c690,0x418c00:0x41c680,
            0x2e8b1e:0x2ec5ce,0x2e8b5b:0x2ec60b,0x2e8b78:0x2ec628,0x2e8b98:0x2ec648,
            0x2e8ba6:0x2ec656,0x2e8bc7:0x2ec677,0x2e8e37:0x2ec8e7,0x2e8e77:0x2ec927,0x2e8ede:0x2ec98e}
        if all(addresses.get(int(m[1],16))==bindings.get(int(m[1],16)) for m in CALL.finditer(original[0])):
            current=leaf_body(output,'2e8a00')
            body=current[0].replace('_mm_add_ps(','halo2::native_tu15_leaves::ordered_add_ps(')
            body=body.replace('_mm_mul_ps(','halo2::native_tu15_leaves::ordered_mul_ps(')
            body=body.replace('vw(s.memory,','halo2::native_tu15_leaves::aligned_vw(s.memory,')
            body=body.replace('v(s.memory,','halo2::native_tu15_leaves::aligned_v(s.memory,')
            output=output[:current.start()]+body+output[current.end():];current=leaf_body(output,'2e8a00');start=current[0].index('{\n')+2
            prefix=('    if(halo2::native_broadphase_add_detail::add_object(s,\n'
                '        [](auto &v){run_2df780(v);},[](auto &v){run_2e7500(v);},[](auto &v){run_2e6240(v);},\n'
                '        [](auto &v){run_2e7da0(v);},[](auto &v){run_2e8090(v);}))return;\n')
            body=current[0][:start]+prefix+current[0][start:]
            output=BROADPHASE_ADDITION_INCLUDE+output[:current.start()]+body+output[current.end():];addition_entries=['2ec4b0']
    insertion_entries=[]
    original=leaf_body(text,'2e7500')
    if original and digest(original[0].replace(original[1]+' &s','STATE &s'))==BROADPHASE_INSERT_PIN:
        if addresses.get(0x2e7527)==0x2eafd7:
            current=leaf_body(output,'2e7500');start=current[0].index('{\n')+2
            prefix=('    if(halo2::native_broadphase_add_detail::insert_edges(s,[](auto &v){run_2df710(v);}))return;\n')
            body=current[0][:start]+prefix+current[0][start:]
            output=BROADPHASE_ADD_INCLUDE+output[:current.start()]+body+output[current.end():];insertion_entries=['2eafb0']
    removal_entries=[]
    original=leaf_body(text,'2ec9b0')
    if original and digest(original[0].replace(original[1]+' &s','STATE &s'))==BROADPHASE_REMOVE_PIN:
        current=leaf_body(output,'2ec9b0')
        aligned=current[0].replace('vw(s.memory,','halo2::native_tu15_leaves::aligned_vw(s.memory,')
        output=output[:current.start()]+aligned+output[current.end():]
        current=leaf_body(output,'2ec9b0');start=current[0].index('{\n')+2
        prefix=('    if(halo2::native_broadphase_remove_detail::run(s,\n'
            '        [](auto &v,std::uint32_t target,std::uint32_t site){dispatch(v,target,site,false);},\n'
            '        [](auto &v){run_2e9fd0(v);},[](auto &v){run_2e9df0(v);}))return;\n')
        body=current[0][:start]+prefix+current[0][start:]
        output=BROADPHASE_REMOVE_INCLUDE+output[:current.start()]+body+output[current.end():]
        removal_entries=['2ec9b0']
    output,halfword_bit_query_entries=install_halfword_bit_query(text,output)
    receipt = dict(schema='native-operand-specialization-v1',
        canonical_sha256=digest(text), specialized_sha256=digest(output),
        mapping_sha256=digest(mapping[0]), folded_calls=sum(counts.values()),
        unmapped_literal_calls=unknown,
        instruction_cursor_calls=cursor_calls,
        native_leaves=leaves,
        native_temporary_abi_entries=temporary_entries,
        native_array_abi_entries=array_entries,
        native_array_growth_world_entries=array_growth_world_entries,
        native_broadphase_removal_entries=removal_entries,
        native_broadphase_insertion_entries=insertion_entries,
        native_broadphase_addition_entries=addition_entries,
        native_pool_allocator_entries=pool_entries,
        native_array_allocator_entries=allocator_entries,
        native_stack_arena_entries=arena_entries,
        native_main_heap_entries=main_heap_entries,
        native_main_heap_allocation_entries=heap_allocation_entries,
        native_raw_allocator_entries=raw_entries,
        native_initialized_default_heap_entries=initialized_default_heap_entries,
        native_cold_default_heap_without_pages_entries=cold_default_heap_without_pages_entries,
        native_cold_default_heap_publication_entries=cold_default_heap_publication_entries,
        native_cold_default_heap_first_allocation_entries=cold_default_heap_first_allocation_entries,
        native_cold_default_heap_retry_until_renderer_entries=cold_default_heap_retry_until_renderer_entries,
        native_physical_protection_entries=physical_protection_entries,
        native_physical_allocation_entries=physical_allocation_entries,
        native_physical_callback_entries=physical_callback_entries,
        native_physical_cleanup_entries=physical_cleanup_entries,
        native_physical_pressure_entries=physical_pressure_entries,
        native_main_heap_statistics_entries=heap_statistics_entries,
        native_halfword_bit_query_entries=halfword_bit_query_entries,
        native_allocator_actual_owner_entries=allocator_owner_entries,
        native_tick_conversion_actual_owner_entries=tick_conversion_entries,
        native_physical_epoch_actual_owner_entries=physical_epoch_entries,
        native_bsp_surface_2d_actual_owner_entries=bsp_surface_2d_entries,
        native_bsp_surface_polygon_actual_owner_entries=bsp_polygon_entries,
        native_datum_delete_actual_owner_entries=datum_delete_entries,
        native_stack_probe_actual_owner_entries=stack_probe_entries,
        native_resource_busy_actual_owner_entries=resource_busy_entries,
        native_object_prediction_copy_actual_owner_entries=object_prediction_copy_entries,
        native_actual_owner_dispatch_variant=('fresh-fa5d0'if fresh_dispatch else'canonical')if allocator_owner_entries else None,
        native_page_window_entries=page_window_bindings(text),
        native_page_retire_entries=page_retire_bindings(text),
        native_page_allocate_entries=page_allocate_bindings(text),
        native_stack_probe_entries=stack_probe_bindings(text),
        native_resource_busy_entries=resource_busy_bindings(text),
        native_mopp_aabb_entries=mopp_aabb_entries,
        native_mopp_aabb_canonical_entries=mopp_aabb_canonical_entries,
        native_polygon_support_entries=polygon_support_entries,
        native_polygon_feature_entries=polygon_feature_entries,
        native_simplex_triangle_entries=simplex_triangle_entries,
        native_simplex_triangle_scene_entries=simplex_triangle_scene_entries,
        bindings=[dict(canonical=a, tu15=b, uses=n) for (a, b), n in sorted(counts.items())])
    if '13de70' in spatial_entries:
        receipt['native_partial_frame_owners'] = {
            '13de70': 'Native authored entry, common cases, kind-2 transition, kind-10 preprocessing and shared clamp; kinds 3/9 and required children retain their own dispatch.'}
        spatial_entries = [entry for entry in spatial_entries if entry != '13de70']
    if 'd8330' in spatial_entries:
        damage_stages = {
            ('d8b58',): 'Return epilogues and notification',
            ('d84dc', 'd8a56'): 'pending-response advance and section depletion',
            ('d8a08', 'd8ae2'): 'depletion gate and notification handoff',
            ('d85cb', 'd85d9'): 'vitality gate and scale handoff',
            ('d84f4',): 'descriptor refresh',
            ('d8571',): 'response flag classification',
            ('d8650',): 'shield refill and armor input preparation',
            ('d86f2',): 'shield recovery and countdown gate',
            ('d842c',): 'due response',
            ('d87ce', 'd87da'): 'secondary response',
            ('d88f9', 'd892e', 'd8945'): 'response amount and notification handoffs',
        }
        installed = set(spatial_entries)
        damage_labels = {label for labels in damage_stages for label in labels}
        has_countdown = 'const auto status=pending_response_step_native_tu15(s,' in text
        if damage_labels <= installed and has_countdown:
            spatial_entries = [entry for entry in spatial_entries if entry not in damage_labels]
        else:
            paths = ['selected damage update entry, descriptor call setup, immunity timer and section selection']
            paths.extend(description for labels, description in damage_stages.items() if installed.issuperset(labels))
            receipt.setdefault('native_partial_frame_owners', {})['d8330'] = 'Native ' + ', '.join(paths) + '.'
            spatial_entries = [entry for entry in spatial_entries if entry != 'd8330' and entry not in damage_labels]
    if '251c80' in spatial_entries:
        parts = ['Native entry and forced LOD publication']
        if '251d00' in spatial_entries:
            parts.append('native observer LOD scan at 251D00')
        if '251e30' in spatial_entries:
            parts.append('native emitter tail at 251E30')
        spatial_entries = [entry for entry in spatial_entries if entry not in ('251d00', '251e30')]
        if len(parts) != 3:
            receipt.setdefault('native_partial_frame_owners', {})['251c80'] = '; '.join(parts) + '.'
            spatial_entries = [entry for entry in spatial_entries if entry != '251c80']
    if '251d00' in spatial_entries:
        receipt.setdefault('native_partial_frame_owners', {})['251c80'] = (
            'Native observer LOD scan at 251D00; translated owner resumes at 251E30.')
        spatial_entries = [entry for entry in spatial_entries if entry != '251d00']
    if '251e30' in spatial_entries:
        partial = receipt.setdefault('native_partial_frame_owners', {})
        partial['251c80'] = (
            'Native observer LOD at 251D00 and emitter tail at 251E30; entry and forced LOD publication remain translated.'
            if '251c80' in partial else
            'Native emitter tail at 251E30; entry and observer LOD remain translated.')
        spatial_entries = [entry for entry in spatial_entries if entry != '251e30']
    if '2508a5' in spatial_entries:
        parts = ['Native orientation and position offsets at 2508A5']
        if '2508a2' in spatial_entries:
            parts.append('native entry and transform publication through 2508A2')
        if '25097b' in spatial_entries:
            parts.append('native emission tail at 25097B')
        spatial_entries = [entry for entry in spatial_entries if entry not in ('2508a2', '2508a5', '25097b')]
        if len(parts) == 3:
            spatial_entries.append('250780')
        else:
            receipt.setdefault('native_partial_frame_owners', {})['250780'] = '; '.join(parts) + '.'
    if '25097b' in spatial_entries:
        receipt.setdefault('native_partial_frame_owners', {})['250780'] = (
            'Native transform publication through 2508A2 and emission tail at 25097B.'
            if '2508a2' in spatial_entries else 'Native emission tail at 25097B.')
        spatial_entries = [entry for entry in spatial_entries if entry not in ('2508a2', '25097b')]
    if '2508a2' in spatial_entries:
        receipt.setdefault('native_partial_frame_owners', {})['250780'] = (
            'Native entry and transform publication through 2508A2. Emitter update resumes at 2508A5 or 25097B.')
        spatial_entries = [entry for entry in spatial_entries if entry != '2508a2']
    if '25113a' in spatial_entries:
        parts = ['native interface selection and return from 25113A']
        if '250e67' in spatial_entries:
            parts.insert(0, 'native particle properties and placement through 251136')
        if '250e64' in spatial_entries:
            parts.insert(0, 'native allocation, linkage and RNG through 250E64')
        spatial_entries = [entry for entry in spatial_entries if entry not in ('250e64', '250e67', '25113a')]
        if len(parts) == 3:
            spatial_entries.append('250c60')
        else:
            receipt.setdefault('native_partial_frame_owners', {})['250c60'] = '; '.join(parts) + '.'
    if '250e67' in spatial_entries:
        receipt.setdefault('native_partial_frame_owners', {})['250c60'] = (
            'Native allocation, linkage and RNG through 250E64, followed by particle properties and placement through '
            '251136. Interface selection and exit remain translated.'
            if '250e64' in spatial_entries else
            'Native particle properties and placement through 251136. Allocation and exit retain their own routes.')
        spatial_entries = [entry for entry in spatial_entries if entry not in ('250e64', '250e67')]
    if '250e64' in spatial_entries:
        receipt.setdefault('native_partial_frame_owners', {})['250c60'] = (
            'Native allocation, linkage and RNG through 250E64. Property evaluation and the exit retain their own routes.')
        spatial_entries = [entry for entry in spatial_entries if entry != '250e64']
    if '131ac0' in spatial_entries:
        fog_stages = ('131c31', '131d38', '131fc7', '1320e5', '132188', '13262b')
        if not all(pc in spatial_entries for pc in fog_stages):
            raise ValueError('Complete 131AC0 requires all authenticated native fog stages')
        spatial_entries = [entry for entry in spatial_entries if entry not in fog_stages]
    elif any(pc in spatial_entries for pc in ('131c31', '131d38', '131fc7', '1320e5', '132188', '13262b')):
        parts = []
        fog_cluster_sky_stages = ('131c31', '1320e5')
        if any(pc in spatial_entries for pc in fog_cluster_sky_stages):
            if not all(pc in spatial_entries for pc in fog_cluster_sky_stages):
                raise ValueError('131AC0 fog cluster sky requires both exact stages')
            parts.append('cluster initialization and sky gate at 131C31 and 1320E5')
        if '131d38' in spatial_entries:
            parts.append('weighted fog accumulation at 131D38')
        if '131fc7' in spatial_entries:
            parts.append('cluster completion at 131FC7, 132084 and 13208C')
        if '132188' in spatial_entries:
            parts.append('projected fog merge at 132188')
        if '13262b' in spatial_entries:
            parts.append('fog resolution and return at 13262B')
        receipt.setdefault('native_partial_frame_owners', {})['131ac0'] = (
            'Native ' + ' and '.join(parts) + '. The earlier prologue and child calls retain their existing routes.')
        spatial_entries = [entry for entry in spatial_entries if entry not in ('131c31', '131d38', '131fc7', '1320e5', '132188', '13262b')]
    if '133b40' in spatial_entries:
        fog_plane_stages = ('133bd4', '133d8f', '134042', '133c2f')
        if not all(stage in spatial_entries for stage in fog_plane_stages):
            raise ValueError('Complete 133B40 requires all authenticated native fog plane stages')
        spatial_entries = [entry for entry in spatial_entries if entry not in fog_plane_stages]
    elif '133bd4' in spatial_entries:
        projection = ', repeated member projection' if '133d8f' in spatial_entries else ''
        output_tail = ', final output merge' if '134042' in spatial_entries else ''
        transform = ', x87 plane transform and plane advance' if '133c2f' in spatial_entries else ''
        receipt.setdefault('native_partial_frame_owners', {})['133b40'] = (
            'Native output initialization, plane classification, geometry arguments' + projection + output_tail + transform +
            '. The original 11F7E0 dispatch stays at 133D8A.')
        spatial_entries = [entry for entry in spatial_entries if entry not in ('133bd4', '133d8f', '134042', '133c2f')]
    if '177b7c' in spatial_entries:
        system_stages = {
            '177983': 'native setup, location walk and drain',
            '177985': 'native attachment selection and fixed contact bases',
            '177a2f': 'native computed contact basis',
            '177b7c': 'native computed velocity basis and final lane',
            '177cd9': 'native attachment preparation and recursive update',
        }
        installed_system_stages = [description for stage, description in system_stages.items()
                                   if stage in spatial_entries]
        spatial_entries = [entry for entry in spatial_entries if entry not in system_stages]
        if len(installed_system_stages) == len(system_stages):
            spatial_entries.append('1778d0')
        else:
            receipt.setdefault('native_partial_frame_owners', {})['1778d0'] = ', '.join(installed_system_stages) + '.'
    if '177a2f' in spatial_entries:
        parts = ['native attachment selection, fixed contact bases and computed contact basis']
        if '177983' in spatial_entries:
            parts.insert(0, 'native setup, location walk and drain')
        if '177cd9' in spatial_entries:
            parts.append('native attachment preparation and recursive update')
        receipt.setdefault('native_partial_frame_owners', {})['1778d0'] = ', '.join(parts) + '.'
        spatial_entries = [entry for entry in spatial_entries if entry not in ('177a2f', '177985', '177cd9', '177983')]
    if '177985' in spatial_entries:
        parts = ['native attachment selection and fixed contact bases']
        if '177983' in spatial_entries:
            parts.insert(0, 'native setup, location walk and drain')
        if '177cd9' in spatial_entries:
            parts.append('native attachment preparation and recursive update')
        receipt.setdefault('native_partial_frame_owners', {})['1778d0'] = ', '.join(parts) + '.'
        spatial_entries = [entry for entry in spatial_entries if entry not in ('177985', '177cd9', '177983')]
    if '177cd9' in spatial_entries:
        receipt.setdefault('native_partial_frame_owners', {})['1778d0'] = (
            'Native setup, location walk, attachment preparation, recursive update and drain. Attachment geometry remains translated.'
            if '177983' in spatial_entries else
            'Native attachment preparation and recursive update from 177CD9. Setup, geometry and drain retain their own routes.')
        spatial_entries = [entry for entry in spatial_entries if entry not in ('177cd9', '177983')]
    if '177983' in spatial_entries:
        receipt.setdefault('native_partial_frame_owners', {})['1778d0'] = (
            'Native system setup, location walk and 177DD7 drain. Attachment placement and recursion remain translated.')
        spatial_entries = [entry for entry in spatial_entries if entry != '177983']
    if '2c2e92' in spatial_entries:
        spatial_entries = [entry for entry in spatial_entries if entry != '2c2e92']
        receipt.setdefault('native_partial_frame_owners', {})['2c2d90'] = (
            'Native contact input setup, live particle walk, eligibility and countdown, continuation and return.')
    if '2c2ee0' in spatial_entries:
        spatial_entries = [entry for entry in spatial_entries if entry != '2c2ee0']
        receipt['native_partial_frame_owners']['2c2d90'] += ' Active particles also use the native input cache and collision flags.'
    if '2c2fd4' in spatial_entries:
        spatial_entries = [entry for entry in spatial_entries if entry != '2c2fd4']
        receipt['native_partial_frame_owners']['2c2d90'] += ' Native sweep inputs, real collision query and result gates.'
    if '2c30b8' in spatial_entries:
        spatial_entries = [entry for entry in spatial_entries if entry != '2c30b8']
        receipt['native_partial_frame_owners']['2c2d90'] += ' Native contact response and impulse.'
    if '2c3248' in spatial_entries:
        spatial_entries = [entry for entry in spatial_entries if entry != '2c3248'] + ['2c2d90']
        receipt['native_partial_frame_owners'].pop('2c2d90', None)
    if '2524cd' in spatial_entries:
        spatial_entries = [entry for entry in spatial_entries if entry != '2524cd']
        receipt.setdefault('native_partial_frame_owners', {})['252480'] = (
            'Native common particle lifetime and rotation setup, velocity normalization and return.')
    if '252628' in spatial_entries:
        spatial_entries = [entry for entry in spatial_entries if entry != '252628']
        receipt['native_partial_frame_owners']['252480'] += ' Native random-vector modes.'
    if '2524d4' in spatial_entries:
        spatial_entries = [entry for entry in spatial_entries if entry != '2524d4']
        receipt['native_partial_frame_owners']['252480'] += ' Native spatial and planar random-bearing modes.'
    if '252480' in spatial_entries:
        receipt['native_partial_frame_owners'].pop('252480', None)
    if spatial_entries:receipt['native_spatial_owners']=spatial_entries
    # Preserve the older owner-specific authenticated rejection order. New
    # object-node receipts follow the existing Page/Stack/Busy validations.
    object_node_entries,object_animation_entries=object_node_bindings(text)
    receipt.update(native_object_node_rebuild_entries=object_node_entries,
        native_object_animation_entries=object_animation_entries)
    # Validate this later owner after all older family guards, preserving their
    # established mutation diagnostics and complete dispatcher pins.
    simplex_face_refine_entries=[]
    if 'halo2::native_simplex_face_refine_owner_detail::bridge(s)' in text or '#include "physics/runtime/native_tu15_simplex_face_refine_source_owner.hpp"' in text:
        refine_spec=importlib.util.spec_from_file_location('native_simplex_face_refine_binding',Path(__file__).with_name('native_simplex_face_refine_replacements.py'))
        refine_helper=importlib.util.module_from_spec(refine_spec);refine_spec.loader.exec_module(refine_helper)
        simplex_face_refine_entries=refine_helper.installed_entries(text)
    receipt['native_simplex_face_refine_entries']=simplex_face_refine_entries
    # The later face-select owner follows all earlier strict guards so their
    # established dispatcher mutation diagnostics remain authoritative.
    simplex_face_select_entries=[]
    if 'halo2::native_simplex_face_select_owner_detail::bridge(s,' in text or '#include "physics/runtime/native_tu15_simplex_face_select_source_owner.hpp"' in text:
        face_select_spec=importlib.util.spec_from_file_location('native_simplex_face_select_binding',Path(__file__).with_name('native_simplex_face_select_replacements.py'))
        face_select_helper=importlib.util.module_from_spec(face_select_spec);face_select_spec.loader.exec_module(face_select_helper)
        simplex_face_select_entries=face_select_helper.installed_entries(text)
    receipt['native_simplex_face_select_entries']=simplex_face_select_entries
    closest_segments_entries=[];closest_segments_scene_entries=[]
    if '#include "physics/runtime/native_tu15_closest_segments_source_owner.hpp"' in text or 'halo2::native_closest_segments_owner_detail::bridge' in text:
        closest_spec=importlib.util.spec_from_file_location('native_closest_segments_binding',Path(__file__).with_name('native_closest_segments_replacements.py'))
        closest_helper=importlib.util.module_from_spec(closest_spec);closest_spec.loader.exec_module(closest_helper)
        closest_owner=closest_helper.BODY.search(text)
        entries=closest_helper.installed_entries(text)
        if closest_owner[1]=='312620':closest_segments_scene_entries=entries
        else:closest_segments_entries=entries
    receipt.update(native_closest_segments_entries=closest_segments_entries,native_closest_segments_scene_entries=closest_segments_scene_entries)
    simplex_paired_entries=[]
    if '#include "physics/runtime/native_tu15_simplex_paired_source_owner.hpp"' in text or 'halo2::native_simplex_paired_owner_detail::bridge' in text:
        paired_spec=importlib.util.spec_from_file_location('native_simplex_paired_binding',Path(__file__).with_name('native_simplex_paired_replacements.py'))
        paired_helper=importlib.util.module_from_spec(paired_spec);paired_spec.loader.exec_module(paired_helper)
        simplex_paired_entries=paired_helper.installed_entries(text)
    receipt['native_simplex_paired_entries']=simplex_paired_entries
    simplex_boundary_entries=[]
    if '#include "physics/runtime/native_tu15_simplex_boundary_source_owner.hpp"' in text or 'halo2::native_simplex_boundary_owner_detail::bridge' in text:
        boundary_spec=importlib.util.spec_from_file_location('native_simplex_boundary_binding',Path(__file__).with_name('native_simplex_boundary_replacements.py'))
        boundary_helper=importlib.util.module_from_spec(boundary_spec);boundary_spec.loader.exec_module(boundary_helper)
        simplex_boundary_entries=boundary_helper.installed_entries(text)
    receipt['native_simplex_boundary_entries']=simplex_boundary_entries
    solver_hull_append_entries=[]
    if any(marker in text for marker in ('#include "physics/runtime/native_tu15_solver_hull_append_source_owner.hpp"', 'native_solver_hull_append_owner_detail')):
        append_spec=importlib.util.spec_from_file_location('native_solver_hull_append_binding',Path(__file__).with_name('native_solver_hull_append_replacements.py'))
        append_helper=importlib.util.module_from_spec(append_spec);append_spec.loader.exec_module(append_helper)
        solver_hull_append_entries=append_helper.installed_entries(text)
    receipt['native_solver_hull_append_entries']=solver_hull_append_entries
    zero_shape_support_entries=[]
    if any(marker in text for marker in ('#include "physics/runtime/native_tu15_zero_shape_support_source_owner.hpp"', 'native_zero_shape_support_owner_detail')):
        zero_support_spec=importlib.util.spec_from_file_location('native_zero_shape_support_binding',Path(__file__).with_name('native_zero_shape_support_replacements.py'))
        zero_support_helper=importlib.util.module_from_spec(zero_support_spec);zero_support_spec.loader.exec_module(zero_support_helper)
        zero_shape_support_entries=zero_support_helper.installed_entries(text)
    receipt['native_zero_shape_support_entries']=zero_shape_support_entries
    box_shape_support_entries=[]
    if any(marker in text for marker in ('#include "physics/runtime/native_tu15_box_shape_support_source_owner.hpp"', 'native_box_shape_support_owner_detail')):
        box_support_spec=importlib.util.spec_from_file_location('native_box_shape_support_binding',Path(__file__).with_name('native_box_shape_support_replacements.py'))
        box_support_helper=importlib.util.module_from_spec(box_support_spec);box_support_spec.loader.exec_module(box_support_helper)
        box_shape_support_entries=box_support_helper.installed_entries(text)
    receipt['native_box_shape_support_entries']=box_shape_support_entries
    packed_rotation_entries=[]
    if '#include "physics/runtime/native_tu15_packed_rotation_source_owner.hpp"' in text or 'halo2::native_packed_rotation_owner_detail::bridge' in text:
        packed_rotation_spec=importlib.util.spec_from_file_location('native_packed_rotation_binding',Path(__file__).with_name('native_packed_rotation_replacements.py'))
        packed_rotation_helper=importlib.util.module_from_spec(packed_rotation_spec);packed_rotation_spec.loader.exec_module(packed_rotation_helper)
        packed_rotation_entries=packed_rotation_helper.installed_entries(text)
    receipt['native_packed_rotation_entries']=packed_rotation_entries
    codec_translation_entries=[]
    if '#include "physics/runtime/native_tu15_codec_translation_source_owner.hpp"' in text or 'halo2::native_codec_translation_owner_detail::bridge' in text:
        codec_translation_spec=importlib.util.spec_from_file_location('native_codec_translation_binding',Path(__file__).with_name('native_codec_translation_replacements.py'))
        codec_translation_helper=importlib.util.module_from_spec(codec_translation_spec);codec_translation_spec.loader.exec_module(codec_translation_helper)
        codec_translation_entries=codec_translation_helper.installed_entries(text)
    receipt['native_codec_translation_entries']=codec_translation_entries
    codec_scale_entries=[]
    if '#include "physics/runtime/native_tu15_codec_scale_source_owner.hpp"' in text or 'halo2::native_codec_scale_owner_detail::bridge' in text:
        codec_scale_spec=importlib.util.spec_from_file_location('native_codec_scale_binding',Path(__file__).with_name('native_codec_scale_replacements.py'))
        codec_scale_helper=importlib.util.module_from_spec(codec_scale_spec);codec_scale_spec.loader.exec_module(codec_scale_helper)
        codec_scale_entries=codec_scale_helper.installed_entries(text)
    receipt['native_codec_scale_entries']=codec_scale_entries
    # Rebind only overlays already authenticated in the input. The helper
    # restores the exact legacy spelling solely to authenticate prepared output.
    if '#include "gameplay/objects/native_tu15_object_body_source_owner.hpp"' in text or 'halo2::native_object_body_owner_detail::bridge' in text:
        format_spec=importlib.util.spec_from_file_location('format_native_object_body_replacements',Path(__file__).with_name('native_object_body_replacements.py'))
        format_helper=importlib.util.module_from_spec(format_spec);format_spec.loader.exec_module(format_helper)
        output=format_helper.retag_specialized(text,output)
    if '#include "gameplay/objects/native_tu15_object_material_lookup_source_owner.hpp"' in text or 'halo2::native_object_material_owner_detail::bridge' in text:
        format_spec=importlib.util.spec_from_file_location('format_native_object_material_lookup_replacements',Path(__file__).with_name('native_object_material_lookup_replacements.py'))
        format_helper=importlib.util.module_from_spec(format_spec);format_spec.loader.exec_module(format_helper)
        output=format_helper.retag_specialized(text,output)
    if '#include "gameplay/objects/native_tu15_object_lookup_copies_source_owner.hpp"' in text or 'halo2::native_object_lookup_copies_detail::bridge' in text:
        format_spec=importlib.util.spec_from_file_location('format_native_object_lookup_copies_replacements',Path(__file__).with_name('native_object_lookup_copies_replacements.py'))
        format_helper=importlib.util.module_from_spec(format_spec);format_spec.loader.exec_module(format_helper)
        output=format_helper.retag_specialized(text,output)
    if '#include "gameplay/objects/native_tu15_object_body_canonical_source_owner.hpp"' in text or 'halo2::native_object_body_canonical_owner_detail::bridge' in text:
        format_spec=importlib.util.spec_from_file_location('format_native_object_lookup_canonical_replacements',Path(__file__).with_name('native_object_lookup_canonical_replacements.py'))
        format_helper=importlib.util.module_from_spec(format_spec);format_spec.loader.exec_module(format_helper)
        output=format_helper.retag_specialized(text,output)
    object_body_entries=[]
    if '#include "gameplay/objects/native_tu15_object_body_source_owner.hpp"' in text or 'halo2::native_object_body_owner_detail::bridge' in text:
        object_body_spec=importlib.util.spec_from_file_location('native_object_body_binding',Path(__file__).with_name('native_object_body_replacements.py'))
        object_body_helper=importlib.util.module_from_spec(object_body_spec);object_body_spec.loader.exec_module(object_body_helper)
        object_body_entries=object_body_helper.installed_entries(output)
    receipt['native_object_body_entries']=object_body_entries
    object_material_lookup_entries=[]
    if '#include "gameplay/objects/native_tu15_object_material_lookup_source_owner.hpp"' in text or 'halo2::native_object_material_owner_detail::bridge' in text:
        material_lookup_spec=importlib.util.spec_from_file_location('native_object_material_lookup_binding',Path(__file__).with_name('native_object_material_lookup_replacements.py'))
        material_lookup_helper=importlib.util.module_from_spec(material_lookup_spec);material_lookup_spec.loader.exec_module(material_lookup_helper)
        object_material_lookup_entries=material_lookup_helper.installed_entries(output)
    receipt['native_object_material_lookup_entries']=object_material_lookup_entries
    lookup_copies_entries=[]
    if '#include "gameplay/objects/native_tu15_object_lookup_copies_source_owner.hpp"' in text or 'halo2::native_object_lookup_copies_detail::bridge' in text:
        lookup_copies_spec=importlib.util.spec_from_file_location('native_object_lookup_copies_binding',Path(__file__).with_name('native_object_lookup_copies_replacements.py'))
        lookup_copies_helper=importlib.util.module_from_spec(lookup_copies_spec);lookup_copies_spec.loader.exec_module(lookup_copies_helper)
        lookup_copies_entries=lookup_copies_helper.installed_entries(output)
    receipt['native_object_lookup_copies_entries']=lookup_copies_entries
    canonical_lookup_entries=[]
    if '#include "gameplay/objects/native_tu15_object_body_canonical_source_owner.hpp"' in text or 'halo2::native_object_body_canonical_owner_detail::bridge' in text:
        canonical_spec=importlib.util.spec_from_file_location('canonical_format_binding',Path(__file__).with_name('native_object_lookup_canonical_replacements.py'))
        canonical_helper=importlib.util.module_from_spec(canonical_spec);canonical_spec.loader.exec_module(canonical_helper)
        canonical_lookup_entries=canonical_helper.installed_entries(output)
    receipt['native_object_lookup_canonical_entries']=canonical_lookup_entries
    solver_hull_support_pair_entries=[]
    if any(marker in text for marker in ('#include "physics/runtime/native_tu15_solver_hull_support_pair_source_owner.hpp"', 'native_solver_hull_support_pair_owner_detail', 'native_support_pair_resume_')):
        support_pair_spec=importlib.util.spec_from_file_location('native_solver_hull_support_pair_binding',Path(__file__).with_name('native_solver_hull_support_pair_replacements.py'))
        support_pair_helper=importlib.util.module_from_spec(support_pair_spec);support_pair_spec.loader.exec_module(support_pair_helper)
        solver_hull_support_pair_entries=support_pair_helper.installed_entries(text)
    receipt['native_solver_hull_support_pair_entries']=solver_hull_support_pair_entries
    solver_hull_edge_entries=[]
    if any(marker in text for marker in ('#include "physics/runtime/native_tu15_solver_hull_edge_source_owner.hpp"', 'native_solver_hull_edge_owner_detail', 'native_hull_edge_resume_')):
        edge_spec=importlib.util.spec_from_file_location('native_solver_hull_edge_binding',Path(__file__).with_name('native_solver_hull_edge_replacements.py'))
        edge_helper=importlib.util.module_from_spec(edge_spec);edge_spec.loader.exec_module(edge_helper)
        edge_helper.installed_entries(text)
        output=edge_helper.rebind_prepared(output)
        solver_hull_edge_entries=edge_helper.installed_entries(output)
    receipt['native_solver_hull_edge_entries']=solver_hull_edge_entries
    solver_hull_initialize_entries=[]
    if any(marker in text for marker in ('#include "physics/runtime/native_tu15_solver_hull_initialize_source_owner.hpp"', 'native_solver_hull_initialize_owner_detail', 'native_hull_initialize_resume_')):
        initialize_spec=importlib.util.spec_from_file_location('native_solver_hull_initialize_binding',Path(__file__).with_name('native_solver_hull_initialize_replacements.py'))
        initialize_helper=importlib.util.module_from_spec(initialize_spec);initialize_spec.loader.exec_module(initialize_helper)
        initialize_helper.installed_entries(text)
        output=initialize_helper.rebind_prepared(output)
        solver_hull_initialize_entries=initialize_helper.installed_entries(output)
    receipt['native_solver_hull_initialize_entries']=solver_hull_initialize_entries
    solver_hull_line_entries=[]
    if any(marker in text for marker in ('#include "physics/runtime/native_tu15_solver_hull_line_source_owner.hpp"', 'native_solver_hull_line_owner_detail', 'native_hull_line_resume_')):
        line_spec=importlib.util.spec_from_file_location('native_solver_hull_line_binding',Path(__file__).with_name('native_solver_hull_line_replacements.py'))
        line_helper=importlib.util.module_from_spec(line_spec);line_spec.loader.exec_module(line_helper)
        line_helper.installed_entries(text)
        output=line_helper.rebind_prepared(output)
        solver_hull_line_entries=line_helper.installed_entries(output)
    receipt['native_solver_hull_line_entries']=solver_hull_line_entries
    solver_hull_sample_entries=[]
    if any(marker in text for marker in ('#include "physics/runtime/native_tu15_solver_hull_sample_source_owner.hpp"', 'native_solver_hull_sample_owner_detail', 'native_hull_sample_resume_')):
        sample_spec=importlib.util.spec_from_file_location('native_solver_hull_sample_binding',Path(__file__).with_name('native_solver_hull_sample_replacements.py'))
        sample_helper=importlib.util.module_from_spec(sample_spec);sample_spec.loader.exec_module(sample_helper)
        sample_helper.installed_entries(text)
        output=sample_helper.rebind_prepared(output)
        solver_hull_sample_entries=sample_helper.installed_entries(output)
    receipt['native_solver_hull_sample_entries']=solver_hull_sample_entries
    solver_hull_minimum_entries=[]
    if any(marker in output for marker in ('#include "physics/runtime/native_tu15_solver_hull_minimum_source_owner.hpp"','native_solver_hull_minimum_owner_detail','native_hull_minimum_resume_')):
        minimum_spec=importlib.util.spec_from_file_location('native_solver_hull_minimum_binding',Path(__file__).with_name('native_solver_hull_minimum_replacements.py'))
        minimum_helper=importlib.util.module_from_spec(minimum_spec);minimum_spec.loader.exec_module(minimum_helper)
        minimum_helper.installed_entries(text)
        output=minimum_helper.rebind_prepared(output)
        solver_hull_minimum_entries=minimum_helper.installed_entries(output)
    receipt['native_solver_hull_minimum_entries']=solver_hull_minimum_entries
    solver_hull_clear_entries=[]
    if any(marker in output for marker in ('#include "physics/runtime/native_tu15_solver_hull_clear_source_owner.hpp"','native_solver_hull_clear_owner_detail','native_hull_clear_resume_')):
        clear_spec=importlib.util.spec_from_file_location('native_solver_hull_clear_binding',Path(__file__).with_name('native_solver_hull_clear_replacements.py'))
        clear_helper=importlib.util.module_from_spec(clear_spec);clear_spec.loader.exec_module(clear_helper)
        clear_helper.installed_entries(text)
        output=clear_helper.rebind_prepared(output)
        solver_hull_clear_entries=clear_helper.installed_entries(output)
    receipt['native_solver_hull_clear_entries']=solver_hull_clear_entries
    solver_hull_clip_entries=[]
    if any(marker in output for marker in ('#include "physics/runtime/native_tu15_solver_hull_clip_source_owner.hpp"','native_solver_hull_clip_owner_detail','native_hull_clip_resume_')):
        clip_spec=importlib.util.spec_from_file_location('native_solver_hull_clip_binding',Path(__file__).with_name('native_solver_hull_clip_replacements.py'))
        clip_helper=importlib.util.module_from_spec(clip_spec);clip_spec.loader.exec_module(clip_helper)
        clip_helper.installed_entries(text)
        output=clip_helper.rebind_prepared(output)
        solver_hull_clip_entries=clip_helper.installed_entries(output)
    receipt['native_solver_hull_clip_entries']=solver_hull_clip_entries
    codec_rotation_interpolation_entries=[]
    if '#include "physics/runtime/native_tu15_codec_rotation_interpolation_source_owner.hpp"' in output or 'halo2::native_codec_rotation_interpolation_owner_detail::bridge' in output:
        interpolation_spec=importlib.util.spec_from_file_location('native_codec_rotation_interpolation_binding',Path(__file__).with_name('native_codec_rotation_interpolation_replacements.py'))
        interpolation_helper=importlib.util.module_from_spec(interpolation_spec);interpolation_spec.loader.exec_module(interpolation_helper)
        interpolation_helper.installed_entries(text)
        output=interpolation_helper.rebind_prepared(output)
        codec_rotation_interpolation_entries=interpolation_helper.installed_entries(output)
    receipt['native_codec_rotation_interpolation_entries']=codec_rotation_interpolation_entries
    object_type_query_entries=[]
    if '#include "gameplay/objects/native_tu15_object_type_query_source_owner.hpp"' in text or 'halo2::native_object_type_query_owner_detail::bridge' in text:
        query_spec=importlib.util.spec_from_file_location('native_object_type_query_binding',Path(__file__).with_name('native_object_type_query_replacements.py'))
        query_helper=importlib.util.module_from_spec(query_spec);query_spec.loader.exec_module(query_helper)
        query_helper.installed_entries(text)
        output=query_helper.retag_specialized(text,output)
        object_type_query_entries=query_helper.installed_entries(output)
    receipt['native_object_type_query_entries']=object_type_query_entries
    arena_world_entries=[]
    if '#include "physics/runtime/native_tu15_arena_world_initialize_owner.hpp"' in text or 'halo2::native_arena_world_initialize_owner_detail::bridge' in text:
        arena_world_spec=importlib.util.spec_from_file_location('native_arena_world_binding',Path(__file__).with_name('native_arena_world_initialize_replacements.py'))
        arena_world_helper=importlib.util.module_from_spec(arena_world_spec);arena_world_spec.loader.exec_module(arena_world_helper)
        arena_world_helper.installed_entries(text)
        output=arena_world_helper.retag_specialized(text,output)
        arena_world_entries=arena_world_helper.installed_entries(output)
    receipt['native_arena_world_initialize_entries']=arena_world_entries
    codec_translation_interpolation_entries=[]
    if '#include "physics/runtime/native_tu15_codec_translation_interpolation_source_owner.hpp"' in text or 'halo2::native_codec_translation_interpolation_owner_detail::bridge' in text:
        translation_interpolation_spec=importlib.util.spec_from_file_location('native_codec_translation_interpolation_binding',Path(__file__).with_name('native_codec_translation_interpolation_replacements.py'))
        translation_interpolation_helper=importlib.util.module_from_spec(translation_interpolation_spec);translation_interpolation_spec.loader.exec_module(translation_interpolation_helper)
        translation_interpolation_helper.installed_entries(text)
        output=translation_interpolation_helper.rebind_prepared(output)
        codec_translation_interpolation_entries=translation_interpolation_helper.installed_entries(output)
    receipt['native_codec_translation_interpolation_entries']=codec_translation_interpolation_entries
    codec_scale_interpolation_entries=[]
    if '#include "physics/runtime/native_tu15_codec_scale_interpolation_source_owner.hpp"' in text or 'halo2::native_codec_scale_interpolation_owner_detail::bridge' in text:
        scale_interpolation_spec=importlib.util.spec_from_file_location('native_codec_scale_interpolation_binding',Path(__file__).with_name('native_codec_scale_interpolation_replacements.py'))
        scale_interpolation_helper=importlib.util.module_from_spec(scale_interpolation_spec);scale_interpolation_spec.loader.exec_module(scale_interpolation_helper)
        scale_interpolation_helper.installed_entries(text)
        output=scale_interpolation_helper.rebind_prepared(output)
        codec_scale_interpolation_entries=scale_interpolation_helper.installed_entries(output)
    receipt['native_codec_scale_interpolation_entries']=codec_scale_interpolation_entries
    codec_copy_entries=[]
    if ('#include "physics/runtime/native_tu15_codec_copy_source_owner.hpp"' in text or
            'native_codec_copy_owner_detail' in text or 'native_codec_copy_resume_' in text):
        copy_spec=importlib.util.spec_from_file_location('native_codec_copy_binding',Path(__file__).with_name('native_codec_copy_replacements.py'))
        copy_helper=importlib.util.module_from_spec(copy_spec);copy_spec.loader.exec_module(copy_helper)
        copy_helper.installed_entries(text)
        output=copy_helper.rebind_prepared(output)
        codec_copy_entries=copy_helper.installed_entries(output)
    receipt['native_codec_copy_entries']=codec_copy_entries
    projectile_query_entries=[]
    if '#include "gameplay/objects/native_tu15_projectile_function_query_source_owner.hpp"' in text or 'halo2::native_projectile_function_query_owner_detail::bridge' in text:
        projectile_spec=importlib.util.spec_from_file_location('native_projectile_function_query_binding',Path(__file__).with_name('native_projectile_function_query_replacements.py'))
        projectile_helper=importlib.util.module_from_spec(projectile_spec);projectile_spec.loader.exec_module(projectile_helper)
        projectile_helper.installed_entries(text)
        output=projectile_helper.retag_specialized(text,output)
        projectile_query_entries=projectile_helper.installed_entries(output)
    receipt['native_projectile_function_query_entries']=projectile_query_entries
    definition_mode_entries=[]
    if any(marker in text for marker in ('native_tu15_object_definition_mode_query_source_owner.hpp',
            'native_object_definition_mode_query_owner_detail','native_object_definition_mode_query_detail')):
        definition_spec=importlib.util.spec_from_file_location('native_object_definition_mode_query_binding',
            Path(__file__).with_name('native_object_definition_mode_query_replacements.py'))
        definition_helper=importlib.util.module_from_spec(definition_spec);definition_spec.loader.exec_module(definition_helper)
        definition_helper.installed_entries(text)
        output=definition_helper.retag_specialized(text,output)
        definition_mode_entries=definition_helper.installed_entries(output)
    receipt['native_object_definition_mode_query_entries']=definition_mode_entries
    table_ratio_entries=[]
    if any(marker in text for marker in ('native_tu15_object_table_ratio_source_owner.hpp',
            'native_object_table_ratio_owner_detail','native_object_table_ratio_detail')):
        table_spec=importlib.util.spec_from_file_location('native_object_table_ratio_binding',
            Path(__file__).with_name('native_object_table_ratio_replacements.py'))
        table_helper=importlib.util.module_from_spec(table_spec);table_spec.loader.exec_module(table_helper)
        table_helper.installed_entries(text)
        output=table_helper.retag_specialized(text,output)
        table_ratio_entries=table_helper.installed_entries(output)
    receipt['native_object_table_ratio_entries']=table_ratio_entries
    map_world_property_entries=[]
    if '#include "gameplay/objects/native_tu15_map_world_property_owners.hpp"' in text or 'halo2::native_map_world_property_owner_detail::bridge_' in text:
        property_spec=importlib.util.spec_from_file_location('native_map_world_property_query_binding',Path(__file__).with_name('native_map_world_property_query_replacements.py'))
        property_helper=importlib.util.module_from_spec(property_spec);property_spec.loader.exec_module(property_helper)
        property_helper.installed_entries(text)
        output=property_helper.retag_specialized(text,output)
        map_world_property_entries=property_helper.installed_entries(output)
    receipt['native_map_world_property_query_entries']=map_world_property_entries
    device_query_entries=[]
    if any(marker in text for marker in ('native_tu15_device_property_query_source_owner.hpp',
            'native_device_property_query_owner_detail','native_device_property_query_detail')):
        device_spec=importlib.util.spec_from_file_location('native_device_property_query_binding',Path(__file__).with_name('native_device_property_query_replacements.py'))
        device_helper=importlib.util.module_from_spec(device_spec);device_spec.loader.exec_module(device_helper)
        device_helper.installed_entries(text)
        output=device_helper.retag_specialized(text,output)
        device_query_entries=device_helper.installed_entries(output)
    receipt['native_device_property_query_entries']=device_query_entries
    vehicle_render_root_entries=[]
    if 'native_tu15_vehicle_render_root_source_owner.hpp' in text or 'native_vehicle_render_root_detail' in text:
        root_spec=importlib.util.spec_from_file_location('native_vehicle_render_root_binding',Path(__file__).with_name('native_vehicle_render_root_replacements.py'))
        root_helper=importlib.util.module_from_spec(root_spec);root_spec.loader.exec_module(root_helper)
        root_helper.installed_entries(text)
        output=root_helper.rebind_prepared(output)
        vehicle_render_root_entries=root_helper.installed_entries(output)
    receipt['native_vehicle_render_root_entries']=vehicle_render_root_entries
    flight_query_entries=[]
    if any(marker in text for marker in ('native_tu15_flight_property_query_source_owner.hpp',
            'native_flight_property_query_owner_detail','native_flight_property_query_detail')):
        flight_spec=importlib.util.spec_from_file_location('native_flight_property_query_binding',
            Path(__file__).with_name('native_flight_property_query_replacements.py'))
        flight_helper=importlib.util.module_from_spec(flight_spec);flight_spec.loader.exec_module(flight_helper)
        flight_helper.installed_entries(text)
        output=flight_helper.retag_specialized(text,output)
        flight_query_entries=flight_helper.installed_entries(output)
    receipt['native_flight_property_query_entries']=flight_query_entries
    record_ratio_entries=[]
    if any(marker in text for marker in ('native_tu15_object_record_ratio_source_owner.hpp',
            'native_object_record_ratio_owner_detail','native_object_record_ratio_detail')):
        record_spec=importlib.util.spec_from_file_location('native_object_record_ratio_binding',
            Path(__file__).with_name('native_object_record_ratio_replacements.py'))
        record_helper=importlib.util.module_from_spec(record_spec);record_spec.loader.exec_module(record_helper)
        record_helper.installed_entries(text)
        output=record_helper.retag_specialized(text,output)
        record_ratio_entries=record_helper.installed_entries(output)
    receipt['native_object_record_ratio_entries']=record_ratio_entries
    ratio_caller_entries=[]
    if any(marker in text for marker in ('native_tu15_object_ratio_caller_source_owner.hpp',
            'native_object_ratio_caller_owner_detail','native_object_ratio_caller_detail')):
        caller_spec=importlib.util.spec_from_file_location('native_object_ratio_caller_binding',
            Path(__file__).with_name('native_object_ratio_caller_replacements.py'))
        caller=importlib.util.module_from_spec(caller_spec)
        caller_spec.loader.exec_module(caller)
        caller.installed_entries(text)
        output=caller.retag_specialized(text,output)
        ratio_caller_entries=caller.installed_entries(output)
    receipt['native_object_ratio_caller_entries']=ratio_caller_entries
    node_function_progress_entries=[]
    if any(marker in text for marker in ('native_tu15_node_function_progress_source_owner.hpp',
            'native_node_function_progress_owner_detail','native_node_function_progress_detail')):
        progress_spec=importlib.util.spec_from_file_location('native_node_function_progress_binding',
            Path(__file__).with_name('native_node_function_progress_replacements.py'))
        progress_helper=importlib.util.module_from_spec(progress_spec);progress_spec.loader.exec_module(progress_helper)
        progress_helper.installed_entries(text)
        output=progress_helper.retag_specialized(text,output)
        node_function_progress_entries=progress_helper.installed_entries(output)
    receipt['native_node_function_progress_entries']=node_function_progress_entries
    object_function_query_entries=[]
    if any(marker in text for marker in ('native_tu15_object_function_query_source_owner.hpp',
            'native_object_function_query_owner_detail','native_object_function_query_detail')):
        query_spec=importlib.util.spec_from_file_location('native_object_function_query_binding',
            Path(__file__).with_name('native_object_function_query_replacements.py'))
        query_helper=importlib.util.module_from_spec(query_spec);query_spec.loader.exec_module(query_helper)
        query_helper.installed_entries(text)
        output=query_helper.retag_specialized(text,output)
        object_function_query_entries=query_helper.installed_entries(output)
    receipt['native_object_function_query_entries']=object_function_query_entries
    object_function_scalar_entries=[]
    if any(marker in text for marker in ('native_tu15_object_function_scalar_source_owner.hpp',
            'native_object_function_scalar_owner_detail','native_object_function_scalar_detail',
            'native_object_function_scalar_ordered_detail')):
        scalar_spec=importlib.util.spec_from_file_location('native_object_function_scalar_binding',
            Path(__file__).with_name('native_object_function_scalar_replacements.py'))
        scalar_helper=importlib.util.module_from_spec(scalar_spec);scalar_spec.loader.exec_module(scalar_helper)
        scalar_helper.installed_entries(text)
        if scalar_helper.authenticate(text)[2]:
            scalar_helper.installed_entries(output)
        else:
            output=scalar_helper.retag_specialized(text,output)
        object_function_scalar_entries=scalar_helper.installed_entries(output)
    receipt['native_object_function_scalar_entries']=object_function_scalar_entries
    death_flight_entries=[]
    if any(marker in text for marker in ('native_tu15_death_cycle_flight_query_source_owner.hpp',
            'native_death_cycle_flight_query_owner_detail')):
        death_flight_spec=importlib.util.spec_from_file_location('native_death_flight_query_binding',
            Path(__file__).with_name('native_death_cycle_flight_query_replacements.py'))
        death_flight_helper=importlib.util.module_from_spec(death_flight_spec);death_flight_spec.loader.exec_module(death_flight_helper)
        death_flight_helper.installed_entries(text)
        output=death_flight_helper.retag_specialized(text,output)
        death_flight_entries=death_flight_helper.installed_entries(output)
    receipt['native_death_cycle_flight_query_entries']=death_flight_entries
    contact_predicate_entries=[]
    if any(marker in text for marker in ('native_tu15_contact_predicate_source_owner.hpp',
            'native_contact_predicate_owner_detail','native_contact_predicate_ordered_detail',
            'NativeContactPredicateResume_')):
        predicate_spec=importlib.util.spec_from_file_location('native_contact_predicate_binding',
            Path(__file__).with_name('native_contact_predicate_replacements.py'))
        predicate=importlib.util.module_from_spec(predicate_spec);predicate_spec.loader.exec_module(predicate)
        predicate.installed_entries(text)
        output=predicate.rebind_prepared(output)
        contact_predicate_entries=predicate.installed_entries(output)
    receipt['native_contact_predicate_entries']=contact_predicate_entries
    node_progress_entries=[]
    if any(marker in text for marker in ('native_tu15_node_progress_query_source_owner.hpp',
            'native_node_progress_query_owner_detail','native_node_progress_query_detail')):
        node_progress_spec=importlib.util.spec_from_file_location('native_node_progress_query_binding',
            Path(__file__).with_name('native_node_progress_query_replacements.py'))
        node_progress=importlib.util.module_from_spec(node_progress_spec);node_progress_spec.loader.exec_module(node_progress)
        node_progress.installed_entries(text)
        output=node_progress.retag_specialized(text,output)
        node_progress_entries=node_progress.installed_entries(output)
    receipt['native_node_progress_query_entries']=node_progress_entries
    vehicle_effect_ratio_entries=[]
    if any(marker in text for marker in ('native_tu15_vehicle_effect_ratio_source_owner.hpp',
            'native_vehicle_effect_ratio_owner_detail','native_vehicle_effect_ratio_ordered_detail')):
        ratio_spec=importlib.util.spec_from_file_location('native_vehicle_effect_ratio_binding',
            Path(__file__).with_name('native_vehicle_effect_ratio_replacements.py'))
        ratio=importlib.util.module_from_spec(ratio_spec);ratio_spec.loader.exec_module(ratio)
        ratio.installed_entries(text)
        output=ratio.rebind_prepared(output)
        vehicle_effect_ratio_entries=ratio.installed_entries(output)
    receipt['native_vehicle_effect_ratio_entries']=vehicle_effect_ratio_entries
    indexed_datum_entries=[]
    if 'native_indexed_datum_gate_owner_detail' in text or 'native_tu15_indexed_datum_gate_source_owner.hpp' in text:
        datum_spec=importlib.util.spec_from_file_location('native_indexed_datum_gate_binding',
            Path(__file__).with_name('native_indexed_datum_gate_replacements.py'))
        indexed_datum=importlib.util.module_from_spec(datum_spec);datum_spec.loader.exec_module(indexed_datum)
        output=indexed_datum.retag_specialized(text,output)
        indexed_datum_entries=indexed_datum.installed_entries(output)
    receipt['native_indexed_datum_gate_entries']=indexed_datum_entries
    particle_type_filter_entries=[]
    if any(marker in text for marker in ('native_tu15_particle_type_filter_source_owner.hpp',
            'native_particle_type_filter_owner_detail','native_particle_type_filter_detail')):
        filter_spec=importlib.util.spec_from_file_location('native_particle_type_filter_binding',
            Path(__file__).with_name('native_particle_type_filter_replacements.py'))
        type_filter=importlib.util.module_from_spec(filter_spec);filter_spec.loader.exec_module(type_filter)
        type_filter.installed_entries(text)
        output=type_filter.retag_specialized(text,output)
        particle_type_filter_entries=type_filter.installed_entries(output)
    receipt['native_particle_type_filter_entries']=particle_type_filter_entries
    particle_envelope_entries=[]
    if any(marker in text for marker in ('native_tu15_particle_envelope_source_owner.hpp',
            'native_particle_envelope_owner_detail','native_particle_envelope_detail')):
        envelope_spec=importlib.util.spec_from_file_location('native_particle_envelope_binding',
            Path(__file__).with_name('native_particle_envelope_replacements.py'))
        envelope=importlib.util.module_from_spec(envelope_spec);envelope_spec.loader.exec_module(envelope)
        envelope.installed_entries(text)
        output=envelope.retag_specialized(text,output)
        particle_envelope_entries=envelope.installed_entries(output)
    receipt['native_particle_envelope_entries']=particle_envelope_entries
    particle_record_entries=[]
    if any(marker in text for marker in ('native_tu15_particle_record_source_owner.hpp',
            'native_particle_record_owner_detail','native_particle_record_detail')):
        record_spec=importlib.util.spec_from_file_location('native_particle_record_binding',
            Path(__file__).with_name('native_particle_record_replacements.py'))
        particle_record=importlib.util.module_from_spec(record_spec);record_spec.loader.exec_module(particle_record)
        particle_record.installed_entries(text)
        output=particle_record.retag_specialized(text,output)
        particle_record_entries=particle_record.installed_entries(output)
    receipt['native_particle_record_entries']=particle_record_entries
    if install_native_owners and cursor_calls and 'void source_run_physics_live_support_tu15(' in text:
        # Each POP is a possible continuation if a provider enables a trace.
        # Install those boundaries before coalescing unrelated register POPs.
        from native_solver_hull_facets_replacements import install as install_hull_facets
        output, facet_entries = install_hull_facets(text, output)
        receipt.setdefault('native_spatial_owners', []).extend(facet_entries)
        from native_solver_hull_owner_replacements import install as install_hull_owner
        output, hull_entries = install_hull_owner(text, output)
        receipt.setdefault('native_spatial_owners', []).extend(hull_entries)
    if install_native_owners and 'void source_run_physics_live_support_tu15(' in text:
        # Replace complete functions before merging adjacent seat epilogue instructions.
        from native_seat_candidate_replacements import install as install_seat_candidates
        output, seat_entries = install_seat_candidates(text, output)
        if seat_entries:
            receipt.setdefault('native_spatial_owners', []).extend(seat_entries)
    grouped_stack_pops=0
    if install_native_owners and cursor_calls and (
            'void source_run_ai_frame_tu15(' in text or 'void source_run_physics_live_support_tu15(' in text):
        output,grouped_stack_pops=group_literal_stack_pops(output)
    receipt['grouped_stack_pops']=grouped_stack_pops
    if not install_native_owners:
        receipt['specialized_sha256']=digest(output)
    return output, receipt


def bind_frame_update_calls(source, output):
    """Bind each child only inside the selected TU1.5 owner's own translation unit."""
    units = (
        ('void source_run_scene_device_constructor_tu15(',
         'f517aae9c1e5581dda02dd7d81509f9f1845e4b49e0f71a90739ca802233f61a', 'SCENE',
         (('10b840', 'native_device_update_detail::bridge_10b840(s,'),
          ('1179c0', 'native_device_update_detail::bridge_1179c0(s,'))),
        ('void source_run_death_cycle_runtime_tu15(',
         'd7539dd9ba2f1f9e13131c1cef6c4779d5e816e416a8029978b84bf74bc4b8fa', 'DEATH',
         (('1030f0', 'native_death_cycle_opening::run(s,run_106760,run_d39d0,run_107080)'),)),
        ('void source_run_damage_delivery_runtime(',
         '05665a3ca85d2dfb3a2643e1f205bb07f4a04f1de54f65559d119a040cff9bc8', 'DAMAGE',
         (('d73e0', 'native_damage_update_entry_detail::bridge(s,native_damage_update_reference_d73e0,'),)),
    )
    for owner, expected, label, routes in units:
        if owner not in source or digest(source) != expected:
            continue
        state = 'ObservedDamageState' if label == 'DAMAGE' else 'WorldState'
        for entry, hook in routes:
            signature = f'static void run_{entry}({state} &s) {{'
            if (output.count(signature) != 1 or output.count(f'case 0x{entry}u:run_{entry}(s);break;') != 1
                    or output.count(hook) != 1 or hook not in output.split(signature, 1)[1].split('\n}', 1)[0]):
                raise ValueError(f'TU1.5 update call {entry} lost its selected private child')
        return (output + f'\n#define HALO2_FRAME_UPDATE_{label} 1\n'
                '#include "physics/runtime/native_tu15_frame_update_entry.hpp"\n')
    return output


@_with_sibling_tools
def specialize(text):
    output, receipt = prepare_operands(text, install_native_owners=True)
    if 'void source_run_ai_frame_tu15(' in text:
        # The path ring adds a caller marker to LiveState. The earlier
        # object-owner checks must authenticate the original State first.
        ring_spec=importlib.util.spec_from_file_location('native_campaign_ai_path_ring_binding',
            Path(__file__).with_name('native_campaign_ai_workspace_replacements.py'))
        ring_helper=importlib.util.module_from_spec(ring_spec);ring_spec.loader.exec_module(ring_helper)
        output,path_ring_entries=ring_helper.install_path_ring(text,output)
        if path_ring_entries:receipt.setdefault('native_spatial_owners',[]).extend(path_ring_entries)
    if 'void source_run_death_cycle_runtime_tu15(' in text:
        from native_death_cycle_opening_replacements import install as install_death_cycle_opening
        output, death_cycle_opening = install_death_cycle_opening(text, output)
        if death_cycle_opening:
            receipt.setdefault('native_partial_frame_owners', {})['1030f0'] = (
                'Native opening resolves the object and tag datums, sets up the original scale and '
                'override queries, and rejoins the retained owner at 1031CB.')
            from native_death_cycle_activity_replacements import install as install_death_cycle_activity
            output, death_cycle_activity = install_death_cycle_activity(text, output)
            if death_cycle_activity:
                receipt['native_partial_frame_owners']['1030f0'] += (
                    ' Native activity flags, tag-entry iteration, and motion dispatch retain the original '
                    '102D50 call and both authored branch tables.')
            from native_death_cycle_transition_replacements import install as install_death_cycle_transition
            output, death_cycle_transition = install_death_cycle_transition(text, output)
            if death_cycle_transition:
                receipt['native_partial_frame_owners']['1030f0'] += (
                    ' Native descriptor and activity transitions retain all six original child calls and rejoin at 1032A7.')
            from native_death_cycle_expiration_replacements import install as install_death_cycle_expiration
            output, death_cycle_expiration = install_death_cycle_expiration(text, output)
            if death_cycle_expiration:
                receipt['native_partial_frame_owners']['1030f0'] += (
                    ' Native motion completion and per-record timer expiration use the original record table.')
            from native_death_cycle_motion_replacements import install as install_death_cycle_motion
            output, death_cycle_motion = install_death_cycle_motion(text, output)
            if death_cycle_motion:
                receipt['native_partial_frame_owners']['1030f0'] += (
                    ' Native motion-result handling retains the original 107610 and 108040 calls.')
            from native_death_cycle_timer_tail_replacements import install as install_death_cycle_timer_tail
            output, death_cycle_timer_tail = install_death_cycle_timer_tail(text, output)
            if death_cycle_timer_tail:
                receipt['native_partial_frame_owners']['1030f0'] += (
                    ' Native timer updates and record advancement retain the original conversion and notification '
                    'calls, loop back-edge, and return.')
            from native_death_cycle_object_timer_replacements import install as install_death_cycle_object_timer
            output, death_cycle_object_timer = install_death_cycle_object_timer(text, output)
            if death_cycle_object_timer:
                receipt['native_partial_frame_owners']['1030f0'] += (
                    ' Native object timer updates retain the original FC8D0, 10A910, and 108A70 calls.')
            from native_death_cycle_timer_notification_replacements import install as install_death_cycle_timer_notification
            output, death_cycle_timer_notification = install_death_cycle_timer_notification(text, output)
            if death_cycle_timer_notification:
                receipt['native_partial_frame_owners']['1030f0'] += (
                    ' Native timer notifications preserve the original threshold and effect calls before 103657.')
            from native_death_cycle_record_route_replacements import install as install_death_cycle_record_route
            output, death_cycle_record_route = install_death_cycle_record_route(text, output)
            if death_cycle_record_route:
                receipt['native_partial_frame_owners']['1030f0'] += (
                    ' Native record handlers preserve four jump-table entries, nine original calls, '
                    'and the shared 104371 continuation.')
            from native_death_cycle_record_blend_replacements import install as install_death_cycle_record_blend
            output, death_cycle_record_blend = install_death_cycle_record_blend(text, output)
            if death_cycle_record_blend:
                receipt['native_partial_frame_owners']['1030f0'] += (
                    ' Native record blend and its two original BC820 calls rejoin at 1044F4.')
            from native_death_cycle_motion_finalize_replacements import install as install_death_cycle_motion_finalize
            output, death_cycle_motion_finalize = install_death_cycle_motion_finalize(text, output)
            if death_cycle_motion_finalize:
                receipt['native_partial_frame_owners']['1030f0'] += (
                    ' Native motion finalization retains five original calls and rejoins at 1040F0.')
            from native_death_cycle_motion_cleanup_replacements import install as install_death_cycle_motion_cleanup
            output, death_cycle_motion_cleanup = install_death_cycle_motion_cleanup(text, output)
            if death_cycle_motion_cleanup:
                receipt['native_partial_frame_owners']['1030f0'] += (
                    ' Native active and pending record cleanup retains both table entries and five original calls.')
            from native_death_cycle_motion_link_replacements import install as install_death_cycle_motion_link
            output, death_cycle_motion_link = install_death_cycle_motion_link(text, output)
            if death_cycle_motion_link:
                receipt['native_partial_frame_owners']['1030f0'] += (
                    ' Native motion linking preserves three table entries, ten original calls, and the shared timer join.')
            from native_death_cycle_record_effects_replacements import install as install_death_cycle_record_effects
            output, death_cycle_record_effects = install_death_cycle_record_effects(text, output)
            if death_cycle_record_effects:
                receipt['native_partial_frame_owners']['1030f0'] += (
                    ' Native record effects retain both authored jump tables, fourteen original calls, and four joins.')
            # Authenticate the shared finalization labels before adding their native predecessors.
            from native_death_cycle_motion_records_10387c_replacements import install as install_death_cycle_motion_records
            output, death_cycle_motion_records = install_death_cycle_motion_records(text, output)
            if death_cycle_motion_records:
                receipt['native_partial_frame_owners']['1030f0'] += (
                    ' Native indexed motion records retain eight original calls and their 103CD3 and 1040F0 joins.')
            if all((death_cycle_transition, death_cycle_object_timer, death_cycle_timer_notification,
                    death_cycle_activity, death_cycle_motion, death_cycle_motion_records,
                    death_cycle_record_effects, death_cycle_motion_finalize, death_cycle_motion_cleanup,
                    death_cycle_motion_link, death_cycle_expiration, death_cycle_record_route,
                    death_cycle_record_blend, death_cycle_timer_tail)):
                receipt['native_partial_frame_owners'].pop('1030f0')
                receipt.setdefault('native_spatial_owners', []).append('1030f0')
    if 'static void run_1f0670(WorldState &);' in text:
        from native_player_finished_1f0670_replacements import install as install_player_finished
        output, player_finished = install_player_finished(text, output)
        if player_finished:
            receipt.setdefault('native_partial_frame_owners', {})['1f0670'] = (
                'Native common frame, authored slot table load, and shared return paths.')
            from native_player_finished_angle_slot_replacements import install as install_angle_slot
            output, angle_slot = install_angle_slot(output)
            if angle_slot:
                receipt['native_partial_frame_owners']['1f0670'] += (
                    ' Native wrapped angle-delta slot and its two result exits.')
            from native_player_finished_weapon_slot_replacements import install as install_weapon_slot
            output, weapon_slot = install_weapon_slot(output)
            if weapon_slot:
                receipt['native_partial_frame_owners']['1f0670'] += (
                    ' Native weapon-status slot with original weapon and HUD calls.')
            from native_player_finished_hot_slots_replacements import install as install_hot_slots
            output, hot_slots = install_hot_slots(output)
            if hot_slots:
                receipt['native_partial_frame_owners']['1f0670'] += (
                    ' Native completion latches and multiplayer player-state predicates with the shared positive exit.')
            from native_player_finished_cold_slots_replacements import install as install_cold_slots
            output, cold_slots = install_cold_slots(output)
            if cold_slots:
                receipt['native_partial_frame_owners'].pop('1f0670')
                receipt.setdefault('native_spatial_owners', []).append('1f0670')
    if 'static void run_30aa70(WorldState &);' in text:
        from native_mopp_ray_traversal_replacements import install_prepared_entry
        output,mopp_ray_entry_owner=install_prepared_entry(text,output)
        if mopp_ray_entry_owner:
            receipt.setdefault('native_partial_frame_owners',{})['30aa70']=(
                'Native prologue, resident empty/jump cases, narrow and wide plane setup and comparison, '
                'axial endpoint order, slab bounds, intervals and delta comparisons, byte scale translations, '
                'packed scale setup, scalar scale completion, decreasing-child resumption, opcode resumption, '
                'axis byte-node setup, shared returns, collector inputs and results, and recursive arguments.')
    if 'static void run_30b890(WorldState &);' in text:
        from native_mopp_ray_traversal_replacements import install_setup_call
        output, mopp_ray_setup_owner = install_setup_call(text, output)
        receipt.setdefault('native_partial_frame_owners', {})['30b890'] = (
            'Native ray setup and return in the ' + mopp_ray_setup_owner +
            ' layout, with the original 30AA70 child and exact provider continuations.')
    if 'static void run_30caa0(WorldState &);' in text:
        from native_contact_cache_update_30cd00_replacements import install_reduction_scan
        output = install_reduction_scan(text, output)
        receipt.setdefault('native_partial_frame_owners', {})['30caa0'] = (
            'Native contact-reduction selection scans, frame setup, and record removal with the original '
            'metric spills, indirect removal call, and provider continuations.')
    if 'static void run_2e8d70(WorldState &);' in text:
        from native_sphere_center_bounds_replacements import install as install_sphere_center_bounds
        output, sphere_leaf_entries = install_sphere_center_bounds(text, output)
        receipt.setdefault('native_sphere_leaf_entries', []).extend(sphere_leaf_entries)
    if 'void source_run_contrail_geometry_tu15(' in text:
        from native_contrail_adjacent_sample_replacements import install as install_adjacent_sample
        from native_contrail_bitmap_selector_replacements import install as install_bitmap_selector
        from native_contrail_effect_launch_replacements import install as install_effect_launch
        from native_contrail_effect_projection_replacements import install as install_effect_projection
        from native_contrail_effect_tagged_lookup_replacements import install as install_effect_tagged_lookup
        from native_contrail_effect_default_vector_replacements import install as install_effect_default_vector
        from native_contrail_effect_authored_vector_replacements import install as install_effect_authored_vector
        from native_contrail_effect_authored_offset_replacements import install as install_effect_authored_offset
        from native_contrail_camera_facing_replacements import install as install_camera_facing
        from native_contrail_object_color_replacements import install as install_object_color
        from native_contrail_object_tint_replacements import install as install_object_tint
        from native_contrail_orientation_setup_replacements import install as install_orientation_setup
        from native_contrail_draw_frame_replacements import install as install_draw_frame
        from native_contrail_planar_facing_replacements import install as install_planar_facing
        from native_contrail_point_sample_replacements import install as install_point_sample
        from native_contrail_point_update_replacements import install as install_point_update
        from native_contrail_transition_curve_replacements import install as install_transition_curve
        from native_contrail_vertex_emission_replacements import install as install_vertex_emission
        from native_contrail_view_fade_replacements import install as install_view_fade
        output=install_vertex_emission(text,output)
        output=install_point_sample(text,output)
        output=install_view_fade(text,output)
        output=install_transition_curve(text,output)
        output=install_point_update(text,output)
        output=install_camera_facing(text,output)
        output=install_adjacent_sample(text,output)
        output=install_object_tint(text,output)
        output=install_orientation_setup(text,output)
        output=install_draw_frame(text,output)
        output=install_planar_facing(text,output)
        output=install_object_color(text,output)
        output=install_bitmap_selector(text,output)
        output=install_effect_launch(text,output)
        output=install_effect_projection(text,output)
        output=install_effect_tagged_lookup(text,output)
        output=install_effect_default_vector(text,output)
        output=install_effect_authored_vector(text,output)
        output=install_effect_authored_offset(text,output)
        receipt.setdefault('native_partial_frame_owners',{})['219e40']=(
            'Native signed admission, authored lookups, vector blending, and all RET8 paths. The genuine 21A2A0 call stays at its original boundary.')
        receipt.setdefault('native_partial_frame_owners',{})['219e00']=(
            'Native tagged lookup, child arguments and RET8. The real 219E40 call stays at its source boundary.')
        receipt.setdefault('native_partial_frame_owners',{})['219330']=(
            'Native effect frame, authored lookup arguments, launch coefficients, weighting, and origin projection. '
            'The projection tail and status return are native. The real lookup and 11E600 calls and allocation continuation retain their source boundaries.')
        receipt.setdefault('native_spatial_owners',[]).extend(('42c40','17f8a0','17f3d0','bcd80','13a070','21a2a0'))
        receipt.setdefault('native_partial_frame_owners',{})['42ce0']=(
            'Native point sampling and adjacent blending, object tint, orientation inputs and all supported strip orientations, '
            'point-pair output, clamped view fade, packed color, chain advance, and draw frame. '
            'The real BCD80 and 42C40 calls and the orientation dispatch stay at their original boundaries.')
    if 'void source_run_physics_live_support_tu15(' in text:
        from native_convex_process_prefix_2f8b60_replacements import install
        output, convex_process = install(text, output)
        if convex_process:
            receipt.setdefault('native_frame_owners', {})['2f8b60'] = (
                'Native cached distance projection, transform and simplex dispatch, contact points, '
                'manifold publication, cache removal and profiling. Optional prefix replay only.')
        from native_moving_shape_frame_replacements import install as install_moving_shape
        output, moving_shape = install_moving_shape(text, output)
        if moving_shape:
            receipt.setdefault('native_frame_owners', {})['2e5320'] = (
                'Moving shape motion threshold, ordered vector update, cache refresh, '
                'live child calls and profiling records.')
        from native_two_bone_solve_replacements import install as install_two_bone_solve
        output, two_bone_entries = install_two_bone_solve(text, output)
        receipt.setdefault('native_spatial_owners', []).extend(two_bone_entries)
        from native_polygon_intersection_replacements import install as install_polygon_intersection
        output, polygon_entries = install_polygon_intersection(text, output)
        receipt.setdefault('native_spatial_owners', []).extend(polygon_entries)
        from native_havok_plane_314a30_replacements import install as install_havok_plane
        output, havok_plane_entries = install_havok_plane(text, output)
        receipt.setdefault('native_spatial_owners', []).extend(havok_plane_entries)
        from native_weapon_animation_selection_replacements import install as install_weapon_animation_selection
        output, weapon_animation_entries = install_weapon_animation_selection(text, output)
        receipt.setdefault('native_spatial_owners', []).extend(weapon_animation_entries)
        from native_bitmap_residency_replacements import install as install_bitmap_residency
        output, bitmap_entries = install_bitmap_residency(text, output)
        receipt.setdefault('native_spatial_owners', []).extend(bitmap_entries)
        from native_physical_result_activity_replacements import install as install_physical_result_activity
        output, activity_entries = install_physical_result_activity(text, output)
        receipt.setdefault('native_spatial_owners', []).extend(activity_entries)
        from native_pose_setup_c85a0_replacements import install as install_pose_setup
        output, pose_setup_entries = install_pose_setup(text, output)
        for entry in pose_setup_entries:
            receipt.setdefault('native_partial_frame_owners', {})[entry] = (
                'Native datum gates, pose spills, first-axis reset and default vector, including the early RET4. '
                'Genuine C6E50 and CDF30 calls remain at their original boundaries.')
        from native_pose_angle_c8930_replacements import install as install_pose_angle
        output, pose_angle_entries = install_pose_angle(text, output)
        for entry in pose_angle_entries:
            receipt.setdefault('native_partial_frame_owners', {})[entry] += (
                ' Native angle conversion and second-axis reset retain the original 32CC0C and CDF30 calls.')
        from native_pose_completion_c8b65_replacements import install as install_pose_completion
        output, pose_completion_entries = install_pose_completion(text, output)
        for entry in pose_completion_entries:
            receipt.setdefault('native_partial_frame_owners', {})[entry] += (
                ' Native output comparison and frame return retain the original BDA50 dispatch.')
        from native_pose_normalization_c8827_replacements import install as install_pose_normalization
        output, pose_normalization_entries = install_pose_normalization(text, output)
        for entry in pose_normalization_entries:
            receipt.setdefault('native_partial_frame_owners', {})[entry] += (
                ' Native pose normalization and angle clamps retain the original 11F7E0 and 122B60 calls.')
        from native_pose_first_axis_c8704_replacements import install as install_pose_first_axis
        from native_pose_second_axis_c89e3_replacements import install as install_pose_second_axis
        output, first_axis_entries = install_pose_first_axis(text, output)
        output, second_axis_entries = install_pose_second_axis(text, output)
        for entry in first_axis_entries:
            if entry in second_axis_entries:
                receipt['native_partial_frame_owners'].pop(entry)
                receipt.setdefault('native_spatial_owners', []).append(entry)
        from native_animation_request_replacements import install as install_animation_request
        output, animation_request_entries = install_animation_request(text, output)
        receipt.setdefault('native_spatial_owners', []).extend(animation_request_entries)
        from native_physical_result_contact_e4dc0_replacements import install as install_contact_transition
        output, contact_entries = install_contact_transition(text, output)
        receipt.setdefault('native_spatial_owners', []).extend(contact_entries)
        from native_physical_result_decay_e51d6_replacements import install as install_physical_result_decay
        output, decay_entries = install_physical_result_decay(text, output)
        receipt.setdefault('native_spatial_owners', []).extend(decay_entries)
        from native_physical_result_classification_e4b81_replacements import install as install_physical_result_classification
        output, classification_entries = install_physical_result_classification(text, output)
        receipt.setdefault('native_spatial_owners', []).extend(classification_entries)
        from native_physical_result_final_branches_replacements import install as install_physical_result_final_branches
        output, final_result_entries = install_physical_result_final_branches(text, output)
        receipt.setdefault('native_spatial_owners', []).extend(final_result_entries)
    if 'void source_run_scene_device_constructor_tu15(' in text:
        from native_audio_portal_selection_seed_replacements import install as install_portal_seed
        output, portal_seed = install_portal_seed(text, output)
        if portal_seed:
            receipt.setdefault('native_partial_frame_owners', {})['190520'] = (
                'Native audio portal selection, gain ordering and output. '
                'Preserves four service boundaries and the observed or interrupted path.')
    if 'void source_run_weapon_hud_tu15(' in text:
        from native_weapon_hud_status_1055f0_replacements import install as install_weapon_hud_status
        from native_weapon_hud_status_reload_1055f0_replacements import install as install_weapon_hud_reload
        output, weapon_status = install_weapon_hud_status(text, output)
        if weapon_status:
            output, weapon_reload = install_weapon_hud_reload(output)
            if weapon_reload:
                receipt.setdefault('native_spatial_owners', []).append('1055f0')
            else:
                receipt.setdefault('native_partial_frame_owners', {})['1055f0'] = (
                    'Native HUD status frame, ordered packet clear, authored magazine queries, and return.')
    # The exact live-support owner pin includes the grouped retained POPs.
    if 'static void run_17e250(WorldState' in text:
        from native_effect_observer_retire_17e250_replacements import install as install_observer_retirement
        output, retirement_entries = install_observer_retirement(text, output)
        if retirement_entries:
            receipt.setdefault('native_spatial_owners', []).extend(retirement_entries)
    if 'void source_run_physics_live_support_tu15(' in text:
        # The new public entries follow the existing correlated entry checks.
        from native_frame_misc_replacements import (
            OBJECT_DAMAGE_LANE_ENTRY, OBJECT_DAMAGE_POST_LANE_PHASES, OBJECT_DAMAGE_SETUP_PHASES,
            install_object_damage_entry,
            install_replication_semaphore_lifetime,
        )
        output, lifetime_entries = install_replication_semaphore_lifetime(text, output)
        receipt.setdefault('native_spatial_owners', []).extend(lifetime_entries)
        from native_shot_owner_view_feedback_replacements import install_context as install_view_context
        output, view_context_entries = install_view_context(text, output)
        receipt['native_spatial_owners'].extend(view_context_entries)
        from native_cluster_object_iterator_replacements import install as install_cluster_object_iterator
        output, cluster_iterator_entries = install_cluster_object_iterator(text, output)
        receipt['native_spatial_owners'].extend(cluster_iterator_entries)
        from native_sniper_firing_leaf_replacements import install_presentation as install_weapon_activity_presentation
        output, activity_presentation = install_weapon_activity_presentation(text, output)
        receipt['native_spatial_owners'].extend(activity_presentation)
        output, damage_continuation = install_object_damage_entry(text, output)
        if damage_continuation:
            from native_live_object_damage_tail_replacements import PHASES as damage_tail_phases, install as install_damage_tail
            output, damage_continuation = install_damage_tail(text, output)
            receipt.setdefault('native_spatial_owners', []).extend((
                'da0d0', *OBJECT_DAMAGE_SETUP_PHASES, OBJECT_DAMAGE_LANE_ENTRY,
                *OBJECT_DAMAGE_POST_LANE_PHASES, *damage_tail_phases))
            receipt['native_object_damage_entry_continuation_sha256'] = damage_continuation
        from native_biped_impulse_mass_replacements import install_live_support as install_attached_mass
        output, attached_mass_preimage = install_attached_mass(text, output)
        if attached_mass_preimage:
            receipt.setdefault('native_partial_frame_owners', {})['1cd8ae'] = (
                'Native different-root impulse scaling from the local Live Support B98DB caller to the real Phantom call.')
            receipt['native_attached_impulse_mass_preimage_sha256'] = attached_mass_preimage
    if 'void source_run_multiplayer_engines_tu15(' in text:
        from native_player_lifetime_replacements import install as install_player_lifetime
        output = install_player_lifetime(text, output)
        from native_frame_multiplayer_tick import install as install_multiplayer_tick, ENTRIES as multiplayer_tick
        output = install_multiplayer_tick(text, output)
        receipt.setdefault('native_spatial_owners', []).extend(multiplayer_tick)
        from native_frame_multiplayer_rules import install as install_multiplayer_rules, ENTRIES as multiplayer_rules
        output = install_multiplayer_rules(text, output)
        receipt['native_spatial_owners'].extend(multiplayer_rules)
        player_tick = leaf_body(text, '1503d0')
        if player_tick and digest(player_tick[0].replace(player_tick[1] + ' &s', 'STATE &s')) == (
                'e22d5be15b0fd799040a52532f79c65dbcdf0f80c55328d690117c9332535890'):
            current = leaf_body(output, '1503d0')
            entry = 'L150732: '
            if current[0].count(entry) != 1 or current[0].count('L150829: ') != 1:
                raise ValueError('Authenticated campaign BSP trigger join changed')
            native = (entry + 'if(halo2::native_campaign_bsp_trigger_detail::scan(s,[](auto &v){'
                      'dispatch(v,0x11eba0u,0x1507deu,false);}))goto L150829;\n')
            body = current[0].replace(entry, native, 1)
            output = ('#include "campaign/native_campaign_bsp_trigger_tu15.hpp"\n' +
                      output[:current.start()] + body + output[current.end():])
            receipt.setdefault('native_partial_frame_owners', {})['1503d0'] = (
                'Native campaign player trigger selection and BSP request, joining at 150829.')
    if 'void source_run_campaign_activation_tu15(' in text:
        original = leaf_body(text, '13a7e0')
        if not original or digest(original[0].replace(original[1] + ' &s', 'STATE &s')) != (
                'd9f9456c3c1c71e97a1624397778ac4bd0dc7cd3a750870514687f51ead94704'):
            raise ValueError('Authenticated campaign map-retirement owner changed')
        current = leaf_body(output, '13a7e0')
        replacement = (
            f'static void run_13a7e0({current[1]} &s) {{\n'
            'halo2::native_campaign_map_retirement_tu15::retire_map(s,[](auto &v,auto owner,auto site){'
            'dispatch(v,owner,site,false);});\n}')
        output = ('#include "campaign/native_campaign_map_retirement_tu15.hpp"\n' +
                  output[:current.start()] + replacement + output[current.end():])
        receipt.setdefault('native_partial_frame_owners', {})['13a7e0'] = (
            'Native map-retirement traversal, local callbacks, spatial pools, flock, script and first-person retirement. '
            'Remaining callbacks use their existing dispatch.')
        original = leaf_body(text, '191df0')
        if not original or digest(original[0].replace(original[1] + ' &s', 'STATE &s')) != (
                '3510f99f1b5073a2a936894ae6982d9edb2b292781e4053c4b7b9460baf85e16'):
            raise ValueError('Authenticated campaign map-load owner changed')
        current = leaf_body(output, '191df0')
        replacement = (
            f'static void run_191df0({current[1]} &s) {{\n'
            'auto call=[](auto &v,auto owner,auto site){\n'
            '    if(site==0x191dfeu || site==0x191e10u || site==0x191e1fu)v.required(site,owner,false);\n'
            '    else dispatch(v,owner,site,false);\n'
            '};\n'
            'halo2::native_campaign_map_load_tu15::MapLoad(s,call).run();\n}')
        output = ('#include "campaign/native_campaign_map_load_tu15.hpp"\n' +
                  output[:current.start()] + replacement + output[current.end():])
        receipt.setdefault('native_partial_frame_owners', {})['191df0'] = (
            'Native map load and readiness publication, with the original placement, roster and BSP frames bound by World. '
            'Other map, impact, presentation and failure-retirement providers retain their original dispatch.')
        reset = 's.push(0x13a7bau,0x13a7bcu);dispatch(s,target,0x13a7bau,false);'
        if output.count(reset) != 1:
            raise ValueError('Authenticated campaign new-map callback changed')
        output = output.replace(reset, 's.push(0x13a7bau,0x13a7bcu);'
                                'if(target==0xd7360u)s.required(0x13a7bau,target,false);'
                                'else dispatch(s,target,0x13a7bau,false);')
    if 'static void run_283450(WorldState' in text or 'static void run_1d8470(WorldState' in text:
        from native_wake_world_frame_replacements import install_relocated_cache_ranges
        output, ranges = install_relocated_cache_ranges(text, output)
        receipt['prepared_cache_reference_ranges'] = ranges
    if 'static void run_17e320(WorldState' in text:
        from native_effect_observer_cleanup_17e320_replacements import install as install_observer_cleanup
        output, cleanup_entries = install_observer_cleanup(text, output)
        if cleanup_entries:
            receipt.setdefault('native_spatial_owners', []).extend(cleanup_entries)
    if 'void source_run_death_cycle_runtime_tu15(' in text:
        from native_effect_observer_unlink_17a4a0_replacements import install as install_observer_unlink
        output, unlink_entries = install_observer_unlink(text, output)
        if unlink_entries:
            receipt.setdefault('native_spatial_owners', []).extend(unlink_entries)
        from native_frame_effect_runtime import install as install_effect_runtime
        output, effect_runtime = install_effect_runtime(text, output)
        receipt.setdefault('native_frame_owners', {}).update(effect_runtime)
    if 'void source_run_physics_live_support_tu15(' in text:
        from native_live_support_curve_17f8a0_replacements import install as install_live_support_curve
        from native_vehicle_function_opening_replacements import install as install_vehicle_function_opening
        from native_projectile_timer_fdf59_replacements import install as install_projectile_timer
        from native_projectile_ricochet_replacements import install as install_projectile_ricochet
        from native_projectile_material_lookup_replacements import install as install_projectile_material_lookup
        from native_projectile_update_boundaries_replacements import install as install_projectile_boundaries
        output, curve_entries = install_live_support_curve(text, output)
        output = install_vehicle_function_opening(text, output)
        receipt.setdefault('native_partial_frame_owners', {})['f9270'] = (
            'Native vehicle and definition lookup, saved frame and first compiled-symbol selector tree. '
            'All value branches continue at their existing entries.')
        from native_vehicle_function_values import install as install_vehicle_function_values
        output, vehicle_values = install_vehicle_function_values(text, output)
        if 'f9270' in vehicle_values:
            receipt['native_partial_frame_owners'].pop('f9270')
        receipt.setdefault('native_frame_owners', {}).update(vehicle_values)
        output, timer_entries = install_projectile_timer(text, output)
        output, ricochet_entries = install_projectile_ricochet(text, output)
        output, material_entries = install_projectile_material_lookup(text, output)
        output, boundary_entries = install_projectile_boundaries(text, output)
        receipt.setdefault('native_spatial_owners', []).extend(
            curve_entries + timer_entries + ricochet_entries + material_entries + boundary_entries)
        from native_projectile_post_collision_replacements import install as install_projectile_post_collision
        output, post_collision_entries = install_projectile_post_collision(text, output)
        from native_projectile_state_transition_replacements import install as install_projectile_state_transition
        output, state_transition_entries = install_projectile_state_transition(text, output)
        receipt.setdefault('native_spatial_owners', []).extend(state_transition_entries)
        from native_projectile_post_collision_update_replacements import install as install_projectile_post_collision_update
        output, post_collision_update_entries = install_projectile_post_collision_update(text, output)
        receipt.setdefault('native_spatial_owners', []).extend(post_collision_update_entries)
        from native_projectile_post_collision_mark_replacements import install as install_projectile_post_collision_mark
        output, post_collision_mark_entries = install_projectile_post_collision_mark(text, output)
        receipt.setdefault('native_spatial_owners', []).extend(post_collision_mark_entries)
        from native_projectile_post_collision_request_replacements import install as install_projectile_post_collision_request
        output, post_collision_request_entries = install_projectile_post_collision_request(text, output)
        receipt.setdefault('native_spatial_owners', []).extend(post_collision_request_entries)
        from native_projectile_post_collision_removal_replacements import install as install_projectile_post_collision_removal
        output, post_collision_removal_entries = install_projectile_post_collision_removal(text, output)
        receipt.setdefault('native_spatial_owners', []).extend(post_collision_removal_entries)
        from native_projectile_vector_rotation_replacements import install as install_projectile_vector_rotation
        output, vector_rotation_entries = install_projectile_vector_rotation(text, output)
        from native_projectile_response_frame_replacements import install as install_projectile_response_frame
        output, response_frame_entries = install_projectile_response_frame(text, output)
        receipt.setdefault('native_spatial_owners', []).extend(response_frame_entries)
        from native_projectile_contact_notification_replacements import install as install_projectile_contact_notification
        output, contact_notification_entries = install_projectile_contact_notification(text, output)
        receipt.setdefault('native_spatial_owners', []).extend(contact_notification_entries)
        from native_projectile_response_selector_replacements import install as install_projectile_response_selector
        output, response_selector_entries = install_projectile_response_selector(text, output)
        from native_projectile_collision_vector_replacements import install as install_projectile_collision_vector
        output, collision_vector_entries = install_projectile_collision_vector(text, output)
        from native_projectile_contact_object_gate_replacements import install as install_projectile_contact_object_gate
        output, contact_object_gate_entries = install_projectile_contact_object_gate(text, output)
        receipt.setdefault('native_spatial_owners', []).extend(contact_object_gate_entries)
        from native_unit_effect_frame_setup_replacements import install as install_unit_effect_frame_setup
        output, unit_effect_frame_setup_entries = install_unit_effect_frame_setup(text, output)
        if unit_effect_frame_setup_entries:
            receipt.setdefault('native_partial_frame_owners', {})['deae0'] = (
                'Native frame setup and original BBE00 handoff, with continuation at DEB90.')
        from native_deae0_vector_source_replacements import install as install_deae0_vector_source
        output, deae0_vector_source_entries = install_deae0_vector_source(text, output)
        from native_deae0_effect_vector_replacements import install as install_deae0_effect_vector
        output, deae0_effect_vector_entries = install_deae0_effect_vector(text, output)
        from native_deae0_effect_mode_replacements import install as install_deae0_effect_mode
        output, deae0_effect_mode_entries = install_deae0_effect_mode(text, output)
        from native_deae0_effect_flag_replacements import install as install_deae0_effect_flag
        output, deae0_effect_flag_entries = install_deae0_effect_flag(text, output)
        receipt.setdefault('native_spatial_owners', []).extend(
            deae0_vector_source_entries + deae0_effect_vector_entries +
            deae0_effect_mode_entries + deae0_effect_flag_entries)
        from native_deae0_difficulty_weight_replacements import install as install_deae0_difficulty_weight
        output, deae0_difficulty_weight_entries = install_deae0_difficulty_weight(text, output)
        receipt.setdefault('native_spatial_owners', []).extend(deae0_difficulty_weight_entries)
        from native_deae0_attachment_source_replacements import install as install_deae0_attachment_source
        output, deae0_attachment_source_entries = install_deae0_attachment_source(text, output)
        receipt.setdefault('native_spatial_owners', []).extend(deae0_attachment_source_entries)
        from native_deae0_effect_blend_replacements import install as install_deae0_effect_blend
        output, deae0_effect_blend_entries = install_deae0_effect_blend(text, output)
        receipt.setdefault('native_spatial_owners', []).extend(deae0_effect_blend_entries)
        from native_deae0_effect_weight_replacements import install as install_deae0_effect_weight
        output, deae0_effect_weight_entries = install_deae0_effect_weight(text, output)
        receipt.setdefault('native_spatial_owners', []).extend(deae0_effect_weight_entries)
        from native_deae0_effect_arguments_replacements import install as install_deae0_effect_arguments
        output, deae0_effect_arguments_entries = install_deae0_effect_arguments(text, output)
        receipt.setdefault('native_spatial_owners', []).extend(deae0_effect_arguments_entries)
        from native_deae0_response_arguments_replacements import install as install_deae0_response_arguments
        output, deae0_response_arguments_entries = install_deae0_response_arguments(text, output)
        receipt.setdefault('native_spatial_owners', []).extend(deae0_response_arguments_entries)
        from native_deae0_effect_dispatch_replacements import install as install_deae0_effect_dispatch
        output, deae0_effect_dispatch_entries = install_deae0_effect_dispatch(text, output)
        receipt.setdefault('native_spatial_owners', []).extend(deae0_effect_dispatch_entries)
        from native_deae0_response_calls_replacements import install as install_deae0_response_calls
        output, deae0_response_calls_entries = install_deae0_response_calls(text, output)
        receipt.setdefault('native_spatial_owners', []).extend(deae0_response_calls_entries)
        from native_deae0_effect_dispatch_arguments_replacements import install as install_deae0_effect_dispatch_arguments
        output, deae0_effect_dispatch_arguments_entries = install_deae0_effect_dispatch_arguments(text, output)
        receipt.setdefault('native_spatial_owners', []).extend(deae0_effect_dispatch_arguments_entries)
        from native_deae0_final_effect_return_replacements import install as install_deae0_final_effect_return
        output, deae0_final_effect_return_entries = install_deae0_final_effect_return(text, output)
        receipt.setdefault('native_spatial_owners', []).extend(deae0_final_effect_return_entries)
        from native_deae0_linked_effect_return_replacements import install as install_deae0_linked_effect_return
        output, deae0_linked_effect_return_entries = install_deae0_linked_effect_return(text, output)
        receipt.setdefault('native_spatial_owners', []).extend(deae0_linked_effect_return_entries)
        from native_deae0_flagged_effect_return_replacements import install as install_deae0_flagged_effect_return
        output, deae0_flagged_effect_return_entries = install_deae0_flagged_effect_return(text, output)
        receipt.setdefault('native_spatial_owners', []).extend(deae0_flagged_effect_return_entries)
        from native_deae0_extended_effect_frame_replacements import install as install_deae0_extended_effect_frame
        output, deae0_extended_effect_frame_entries = install_deae0_extended_effect_frame(text, output)
        receipt.setdefault('native_spatial_owners', []).extend(deae0_extended_effect_frame_entries)
        from native_deae0_final_transform_arguments_replacements import install as install_deae0_final_transform_arguments
        output, deae0_final_transform_arguments_entries = install_deae0_final_transform_arguments(text, output)
        receipt.setdefault('native_spatial_owners', []).extend(deae0_final_transform_arguments_entries)
        from native_deae0_transform_return_replacements import install as install_deae0_transform_return
        output, deae0_transform_return_entries = install_deae0_transform_return(text, output)
        receipt.setdefault('native_spatial_owners', []).extend(deae0_transform_return_entries)
        from native_deae0_root_lookup_replacements import install as install_deae0_root_lookup
        output, deae0_root_lookup_entries = install_deae0_root_lookup(text, output)
        receipt.setdefault('native_spatial_owners', []).extend(deae0_root_lookup_entries)
        from native_deae0_origin_velocity_replacements import install as install_deae0_origin_velocity
        output, deae0_origin_velocity_entries = install_deae0_origin_velocity(text, output)
        receipt.setdefault('native_spatial_owners', []).extend(deae0_origin_velocity_entries)
        from native_deae0_contact_arguments_replacements import install as install_deae0_contact_arguments
        output, deae0_contact_arguments_entries = install_deae0_contact_arguments(text, output)
        receipt.setdefault('native_spatial_owners', []).extend(deae0_contact_arguments_entries)
        from native_deae0_contact_result_replacements import install as install_deae0_contact_result
        output, deae0_contact_result_entries = install_deae0_contact_result(text, output)
        receipt.setdefault('native_spatial_owners', []).extend(deae0_contact_result_entries)
        from native_deae0_distance_arguments_replacements import install as install_deae0_distance_arguments
        output, deae0_distance_arguments_entries = install_deae0_distance_arguments(text, output)
        receipt.setdefault('native_spatial_owners', []).extend(deae0_distance_arguments_entries)
        from native_deae0_effect_distance_call_replacements import install as install_deae0_effect_distance_call
        output, deae0_effect_distance_call_entries = install_deae0_effect_distance_call(text, output)
        receipt.setdefault('native_spatial_owners', []).extend(deae0_effect_distance_call_entries)
        from native_deae0_effect_distance_replacements import install as install_deae0_effect_distance
        output, deae0_effect_distance_entries = install_deae0_effect_distance(text, output)
        receipt.setdefault('native_spatial_owners', []).extend(deae0_effect_distance_entries)
        from native_deae0_attachment_lookup_replacements import install as install_deae0_attachment_lookup
        output, deae0_attachment_lookup_entries = install_deae0_attachment_lookup(text, output)
        receipt.setdefault('native_spatial_owners', []).extend(deae0_attachment_lookup_entries)
        from native_deae0_attachment_scalar_replacements import install as install_deae0_attachment_scalar
        output, deae0_attachment_scalar_entries = install_deae0_attachment_scalar(text, output)
        receipt.setdefault('native_spatial_owners', []).extend(deae0_attachment_scalar_entries)
        from native_deae0_attachment_record_replacements import install as install_deae0_attachment_record
        output, deae0_attachment_record_entries = install_deae0_attachment_record(text, output)
        receipt.setdefault('native_spatial_owners', []).extend(deae0_attachment_record_entries)
        from native_deae0_attachment_delta_replacements import install as install_deae0_attachment_delta
        output, deae0_attachment_delta_entries = install_deae0_attachment_delta(text, output)
        receipt.setdefault('native_spatial_owners', []).extend(deae0_attachment_delta_entries)
        from native_deae0_attachment_orientation_replacements import install as install_deae0_attachment_orientation
        output, deae0_attachment_orientation_entries = install_deae0_attachment_orientation(text, output)
        receipt.setdefault('native_spatial_owners', []).extend(deae0_attachment_orientation_entries)
        from native_deae0_effect_direction_gate_replacements import install as install_deae0_effect_direction_gate
        output, deae0_effect_direction_gate_entries = install_deae0_effect_direction_gate(text, output)
        receipt.setdefault('native_spatial_owners', []).extend(deae0_effect_direction_gate_entries)
        from native_deae0_ray_arguments_replacements import install as install_deae0_ray_arguments
        output, deae0_ray_arguments_entries = install_deae0_ray_arguments(text, output)
        receipt.setdefault('native_spatial_owners', []).extend(deae0_ray_arguments_entries)
        from native_deae0_ray_first_result_replacements import install as install_deae0_ray_first_result
        output, deae0_ray_first_result_entries = install_deae0_ray_first_result(text, output)
        receipt.setdefault('native_spatial_owners', []).extend(deae0_ray_first_result_entries)
        from native_deae0_followup_ray_arguments_replacements import install as install_deae0_followup_ray_arguments
        output, deae0_followup_ray_arguments_entries = install_deae0_followup_ray_arguments(text, output)
        receipt.setdefault('native_spatial_owners', []).extend(deae0_followup_ray_arguments_entries)
        from native_deae0_ray_second_result_replacements import install as install_deae0_ray_second_result
        output, deae0_ray_second_result_entries = install_deae0_ray_second_result(text, output)
        receipt.setdefault('native_spatial_owners', []).extend(deae0_ray_second_result_entries)
        from native_deae0_ray_calls_replacements import install as install_deae0_ray_calls
        output, deae0_ray_call_entries = install_deae0_ray_calls(text, output)
        receipt.setdefault('native_spatial_owners', []).extend(deae0_ray_call_entries)
        from native_deae0_default_effect_frame_replacements import install as install_deae0_default_effect_frame
        output, deae0_default_effect_frame_entries = install_deae0_default_effect_frame(text, output)
        receipt.setdefault('native_spatial_owners', []).extend(deae0_default_effect_frame_entries)
        from native_deae0_effect_scalar_adjustment_replacements import install as install_deae0_effect_scalar_adjustment
        output, deae0_effect_scalar_adjustment_entries = install_deae0_effect_scalar_adjustment(text, output)
        receipt.setdefault('native_spatial_owners', []).extend(deae0_effect_scalar_adjustment_entries)
        from native_effect_knockback_query_e1b40_replacements import install as install_effect_knockback_query_e1b40
        output, effect_knockback_query_e1b40_entries = install_effect_knockback_query_e1b40(text, output)
        receipt.setdefault('native_spatial_owners', []).extend(effect_knockback_query_e1b40_entries)
        from native_deae0_publish_return_replacements import install as install_deae0_publish_return
        output, deae0_publish_return_entries = install_deae0_publish_return(text, output)
        receipt.setdefault('native_spatial_owners', []).extend(deae0_publish_return_entries)
        from native_projectile_impact_vector_gate_replacements import install as install_projectile_impact_vector_gate
        output, impact_vector_gate_entries = install_projectile_impact_vector_gate(text, output)
        receipt.setdefault('native_spatial_owners', []).extend(impact_vector_gate_entries)
        from native_projectile_impact_vectors_replacements import install as install_projectile_impact_vectors
        output, impact_vector_entries = install_projectile_impact_vectors(text, output)
        from native_projectile_impact_vector_rotation_replacements import install as install_projectile_impact_vector_rotation
        output, impact_rotation_entries = install_projectile_impact_vector_rotation(text, output)
        receipt.setdefault('native_spatial_owners', []).extend(impact_rotation_entries)
        receipt.setdefault('native_spatial_owners', []).extend(impact_vector_entries)
        from native_projectile_impact_placement_replacements import install as install_projectile_impact_placement
        output, impact_placement_entries = install_projectile_impact_placement(text, output)
        receipt.setdefault('native_spatial_owners', []).extend(impact_placement_entries)
        from native_projectile_contact_object_scale_replacements import install as install_projectile_contact_object_scale
        output, contact_object_scale_entries = install_projectile_contact_object_scale(text, output)
        receipt.setdefault('native_spatial_owners', []).extend(contact_object_scale_entries)
        from native_projectile_contact_separation_replacements import install as install_projectile_contact_separation
        output, contact_separation_entries = install_projectile_contact_separation(text, output)
        receipt.setdefault('native_spatial_owners', []).extend(contact_separation_entries)
        from native_projectile_collision_step_replacements import install as install_projectile_collision_step
        output, collision_step_entries = install_projectile_collision_step(text, output)
        from native_projectile_hit_response_replacements import install as install_projectile_hit_response
        output, hit_response_entries = install_projectile_hit_response(text, output)
        receipt.setdefault('native_spatial_owners', []).extend(hit_response_entries)
        from native_projectile_impact_context_replacements import install as install_projectile_impact_context
        output, impact_context_entries = install_projectile_impact_context(text, output)
        from native_projectile_incident_vector_replacements import install as install_incident_projectile_vector
        output, incident_vector_entries = install_incident_projectile_vector(text, output)
        from native_projectile_impact_sources_replacements import install as install_projectile_impact_sources
        output, impact_source_entries = install_projectile_impact_sources(text, output)
        receipt.setdefault('native_spatial_owners', []).extend(impact_source_entries)
        from native_projectile_contact_damage_replacements import install as install_projectile_contact_damage
        output, contact_damage_entries = install_projectile_contact_damage(text, output)
        receipt.setdefault('native_spatial_owners', []).extend(contact_damage_entries)
        from native_projectile_contact_material_replacements import install as install_projectile_contact_material
        output, contact_material_entries = install_projectile_contact_material(text, output)
        receipt.setdefault('native_spatial_owners', []).extend(contact_material_entries)
        from native_projectile_impact_effect_replacements import install as install_projectile_impact_effect
        output, impact_effect_entries = install_projectile_impact_effect(text, output)
        receipt.setdefault('native_spatial_owners', []).extend(impact_effect_entries)
        from native_projectile_impact_presentation_replacements import install as install_projectile_impact_presentation
        output, impact_presentation_entries = install_projectile_impact_presentation(text, output)
        receipt.setdefault('native_spatial_owners', []).extend(impact_presentation_entries)
        from native_projectile_contact_angle_replacements import install as install_projectile_contact_angle
        output, contact_angle_entries = install_projectile_contact_angle(text, output)
        receipt.setdefault('native_spatial_owners', []).extend(contact_angle_entries)
        from native_projectile_response_handoff_replacements import install as install_projectile_response_handoff
        output, response_handoff_entries = install_projectile_response_handoff(text, output)
        receipt.setdefault('native_spatial_owners', []).extend(response_handoff_entries)
        from native_projectile_contact_speed_replacements import install as install_projectile_contact_speed
        output, contact_speed_entries = install_projectile_contact_speed(text, output)
        receipt.setdefault('native_spatial_owners', []).extend(contact_speed_entries)
        from native_projectile_effect_packet_replacements import install as install_projectile_effect_packet
        output, effect_packet_entries = install_projectile_effect_packet(text, output)
        receipt.setdefault('native_spatial_owners', []).extend(effect_packet_entries)
        from native_projectile_direct_damage_gate_replacements import install as install_projectile_direct_damage_gate
        output, direct_damage_gate_entries = install_projectile_direct_damage_gate(text, output)
        receipt.setdefault('native_spatial_owners', []).extend(direct_damage_gate_entries)
        from native_projectile_impact_scale_replacements import install as install_projectile_impact_scale
        output, impact_scale_entries = install_projectile_impact_scale(text, output)
        receipt.setdefault('native_spatial_owners', []).extend(impact_scale_entries)
        from native_projectile_motion_variance_replacements import install as install_projectile_motion_variance
        output, motion_variance_entries = install_projectile_motion_variance(text, output)
        receipt.setdefault('native_spatial_owners', []).extend(motion_variance_entries)
        from native_projectile_spread_perturbation_148e20_replacements import install_live as install_live_spread_perturbation
        output, live_spread_entries = install_live_spread_perturbation(text, output)
        receipt.setdefault('native_spatial_owners', []).extend(live_spread_entries)
        from native_projectile_effect_frame_replacements import install as install_projectile_effect_frame
        output, effect_frame_entries = install_projectile_effect_frame(text, output)
        receipt.setdefault('native_spatial_owners', []).extend(effect_frame_entries)
        from native_projectile_direction_basis_replacements import install as install_projectile_direction_basis
        output, direction_basis_entries = install_projectile_direction_basis(text, output)
        receipt.setdefault('native_spatial_owners', []).extend(direction_basis_entries)
        from native_projectile_contact_transform_replacements import install as install_projectile_contact_transform
        output, contact_transform_entries = install_projectile_contact_transform(text, output)
        receipt.setdefault('native_spatial_owners', []).extend(contact_transform_entries)
        from native_projectile_effect_iteration_replacements import install as install_projectile_effect_iteration
        output, effect_iteration_entries = install_projectile_effect_iteration(text, output)
        receipt.setdefault('native_spatial_owners', []).extend(effect_iteration_entries)
        from native_projectile_contact_finalization_replacements import install as install_projectile_contact_finalization
        output, contact_finalization_entries = install_projectile_contact_finalization(text, output)
        receipt.setdefault('native_spatial_owners', []).extend(contact_finalization_entries)
        from native_projectile_follow_up_effects_replacements import install as install_projectile_follow_up_effects
        output, follow_up_effect_entries = install_projectile_follow_up_effects(text, output)
        receipt.setdefault('native_spatial_owners', []).extend(follow_up_effect_entries)
        from native_projectile_ray_query_replacements import install as install_projectile_ray_query
        output, ray_query_entries = install_projectile_ray_query(text, output)
        if ray_query_entries:
            receipt.setdefault('native_partial_frame_owners', {})['101030'] = (
                'Native primary projectile ray packet, request boundary, first-result routing and hit/miss return. '
                'The original nonzero-radius auxiliary ray branch remains active.')
        from native_projectile_collision_query_loop_replacements import install as install_projectile_collision_query_loop
        output, collision_query_loop_entries = install_projectile_collision_query_loop(text, output)
        from native_projectile_travel_distance_replacements import install as install_projectile_travel_distance
        output, travel_distance_entries = install_projectile_travel_distance(text, output)
        from native_projectile_response_vector_gate_replacements import install as install_projectile_response_vector_gate
        output, response_vector_gate_entries = install_projectile_response_vector_gate(text, output)
        from native_projectile_deflection_vector_replacements import install as install_projectile_deflection_vector
        output, deflection_vector_entries = install_projectile_deflection_vector(text, output)
        from native_projectile_deflection_projection_replacements import install as install_projectile_deflection_projection
        output, deflection_projection_entries = install_projectile_deflection_projection(text, output)
        from native_projectile_deflection_basis_replacements import install as install_projectile_deflection_basis
        output, deflection_basis_entries = install_projectile_deflection_basis(text, output)
        receipt.setdefault('native_spatial_owners', []).extend(deflection_basis_entries)
        from native_projectile_deflection_tail_replacements import install as install_projectile_deflection_tail
        output, deflection_tail_entries = install_projectile_deflection_tail(text, output)
        receipt.setdefault('native_spatial_owners', []).extend(deflection_tail_entries)
        receipt.setdefault('native_spatial_owners', []).extend(
            response_vector_gate_entries + deflection_vector_entries + deflection_projection_entries)
        from native_projectile_contact_endpoint_replacements import install as install_projectile_contact_endpoint
        output, contact_endpoint_entries = install_projectile_contact_endpoint(text, output)
        from native_projectile_contact_ray_replacements import install as install_projectile_contact_ray
        output, contact_ray_entries = install_projectile_contact_ray(text, output)
        from native_projectile_quiet_collision_step_replacements import install as install_projectile_quiet_collision_step
        output, collision_step_entries = install_projectile_quiet_collision_step(text, output)
        from native_projectile_contact_result_replacements import install as install_projectile_contact_result
        output, contact_result_entries = install_projectile_contact_result(text, output)
        receipt.setdefault('native_spatial_owners', []).extend(contact_ray_entries + contact_result_entries)
        from native_projectile_contact_motion_replacements import install as install_projectile_contact_motion
        output, contact_motion_entries = install_projectile_contact_motion(text, output)
        from native_projectile_contact_motion_gate_replacements import install as install_projectile_contact_motion_gate
        output, contact_motion_gate_entries = install_projectile_contact_motion_gate(text, output)
        from native_projectile_contact_routes_replacements import install as install_projectile_contact_routes
        output, contact_route_entries = install_projectile_contact_routes(text, output)
        receipt.setdefault('native_spatial_owners', []).extend(contact_route_entries)
        from native_projectile_contact_length_replacements import install as install_projectile_contact_length
        output, contact_length_entries = install_projectile_contact_length(text, output)
        from native_projectile_contact_length_limit_replacements import install as install_projectile_contact_length_limit
        output, contact_length_limit_entries = install_projectile_contact_length_limit(text, output)
        receipt.setdefault('native_spatial_owners', []).extend(contact_length_limit_entries)
        from native_projectile_motion_inputs_replacements import install as install_projectile_motion_inputs
        output, motion_input_entries = install_projectile_motion_inputs(text, output)
        from native_projectile_state_ffa30_replacements import install as install_projectile_state_ffa30
        output, projectile_state_entries = install_projectile_state_ffa30(text, output)
        receipt.setdefault('native_spatial_owners', []).extend(projectile_state_entries)
        from native_projectile_contact_fraction_replacements import install as install_projectile_contact_fraction
        output, contact_fraction_entries = install_projectile_contact_fraction(text, output)
        from native_projectile_contact_fraction_terminal_replacements import install as install_projectile_contact_fraction_terminal
        output, contact_fraction_terminal_entries = install_projectile_contact_fraction_terminal(text, output)
        receipt.setdefault('native_spatial_owners', []).extend(contact_fraction_terminal_entries)
        receipt.setdefault('native_spatial_owners', []).extend(
            post_collision_entries + vector_rotation_entries + response_selector_entries + collision_vector_entries +
            collision_step_entries + impact_context_entries + incident_vector_entries + collision_query_loop_entries + travel_distance_entries +
            contact_endpoint_entries + contact_motion_entries + contact_motion_gate_entries + contact_length_entries +
            motion_input_entries + contact_fraction_entries)
    if any(f'void {name}(' in text for name in (
            'source_run_sandbox_special_tu15', 'source_run_physics_live_support_tu15')):
        from native_placement_request_replacements import install as install_placement_request
        output, placement_request_entries = install_placement_request(text, output)
        receipt.setdefault('native_spatial_owners', []).extend(placement_request_entries)
    if 'void source_run_physics_live_support_tu15(' in text:
        from native_weapon_trigger_input_105500_replacements import install as install_trigger_input
        output, trigger_input_entries = install_trigger_input(text, output)
        receipt.setdefault('native_spatial_owners', []).extend(trigger_input_entries)
    if 'void source_run_physics_live_support_tu15(' in text:
        from native_factory_placement_replacements import install as install_factory_placement
        from native_factory_reservation_replacements import install as install_factory_reservation
        from native_factory_body_placement_replacements import install as install_factory_body_placement
        from native_factory_model_blocks_replacements import install as install_factory_model_blocks
        from native_factory_model_queries_replacements import install as install_factory_model_queries
        from native_factory_completion_replacements import install as install_factory_completion
        from native_projectile_constructor_replacements import install as install_projectile_constructor
        output, factory_placement_entries = install_factory_placement(text, output)
        output, factory_reservation_entries = install_factory_reservation(text, output)
        output = install_factory_body_placement(text, output)
        output = install_factory_model_blocks(text, output)
        output, factory_model_entries = install_factory_model_queries(text, output)
        output = install_factory_completion(text, output)
        output, projectile_constructor_entries = install_projectile_constructor(text, output)
        receipt.setdefault('native_spatial_owners', []).extend(
            factory_placement_entries + factory_reservation_entries + factory_model_entries +
            projectile_constructor_entries + ['b9b70'])
        receipt.setdefault('native_partial_frame_owners', {})['c0910'] = (
            'Function color enable and empty-bank checks run natively, including complete observed early returns.')
    if 'void source_run_physics_live_support_tu15(' in text:
        from native_weapon_reload_replacements import install as install_weapon_reload
        from native_weapon_reserve_sum_replacements import install as install_reserve_sum
        from native_first_person_activity_replacements import install as install_first_person_activity
        from native_weapon_body_activity_replacements import install as install_weapon_body_activity
        from native_weapon_body_activity_replacements import install_channels as install_weapon_body_channels
        from native_weapon_body_activity_replacements import install_playback as install_weapon_animation_playback
        from native_weapon_overlay_query_replacements import install as install_weapon_overlay_query
        output, reload_entries = install_weapon_reload(text, output)
        output, reserve_sum_entries = install_reserve_sum(text, output)
        output, first_person_entries = install_first_person_activity(text, output)
        output, weapon_body_entries = install_weapon_body_activity(text, output)
        output, weapon_body_channel_entries = install_weapon_body_channels(text, output)
        output, weapon_playback_entries = install_weapon_animation_playback(text, output)
        output = install_weapon_overlay_query(text, output)
        from native_frame_update_variants import install as install_frame_update_variants
        output = install_frame_update_variants(text, output)
        from native_frame_update_common import install_live_channels, install_live_math
        output = install_live_math(text, output)
        output = install_live_channels(text, output)
        receipt.setdefault('native_spatial_owners', []).extend(
            reload_entries + reserve_sum_entries + first_person_entries +
            weapon_body_entries + weapon_body_channel_entries + weapon_playback_entries)
        receipt.setdefault('native_spatial_owners', []).extend(('1e3f30', '1e4b70', '1e3320', '33216d', '115af0'))
    if any(f'void {owner}(' in text for owner in (
            'source_run_death_cycle_runtime_tu15', 'source_run_combat_action_tu15',
            'source_run_sandbox_special_tu15')):
        from native_weapon_magazine_tick_replacements import install as install_magazine_tick
        output, magazine_tick_entries = install_magazine_tick(text, output)
        receipt.setdefault('native_spatial_owners', []).extend(magazine_tick_entries)
    if 'void source_run_sandbox_special_tu15(' in text:
        from native_weapon_reserve_spend_replacements import install as install_reserve_spend
        output, reserve_spend_entries = install_reserve_spend(text, output)
        receipt.setdefault('native_spatial_owners', []).extend(reserve_spend_entries)
    if any(f'void {name}(' in text for name in (
            'source_run_sandbox_special_tu15', 'source_run_death_cycle_runtime_tu15')):
        from native_projectile_firing_context_replacements import install as install_projectile_firing_context
        output, context_entries = install_projectile_firing_context(text, output)
        receipt.setdefault('native_spatial_owners', []).extend(context_entries)
    if 'void source_run_sandbox_special_tu15(' in text:
        from native_instant_projectile_launch_replacements import install as install_projectile_launch
        from native_barrel_fire_admission_replacements import install as install_barrel_fire_admission
        from native_shot_publication_replacements import install as install_shot_publication
        from native_projectile_launch_frame_replacements import install as install_projectile_launch_frame
        from native_projectile_launch_frame_replacements import require_native_body as require_native_projectile_launch_body
        from native_projectile_birth_replacements import install as install_projectile_birth
        from native_projectile_pending_shots_replacements import install as install_pending_projectile_shots
        from native_projectile_spawn_velocity_replacements import install as install_projectile_spawn_velocity
        from native_projectile_spread_angle_replacements import install as install_projectile_spread_angle
        from native_projectile_activation_replacements import install as install_projectile_activation
        from native_weapon_fire_observation_replacements import install as install_weapon_fire_observation
        from native_shot_owner_view_feedback_replacements import install as install_shot_owner_view_feedback
        output, launch_entries = install_projectile_launch(text, output)
        output, barrel_gate_entries = install_barrel_fire_admission(text, output)
        output, shot_publication_entries = install_shot_publication(text, output)
        output, projectile_birth_entries = install_projectile_birth(text, output)
        output, projectile_frame_entries = install_projectile_launch_frame(text, output)
        output, pending_projectile_entries = install_pending_projectile_shots(text, output)
        output, projectile_velocity_entries = install_projectile_spawn_velocity(text, output)
        output, projectile_spread_entries = install_projectile_spread_angle(text, output)
        output, projectile_activation_entries = install_projectile_activation(text, output)
        output, weapon_observation_entries = install_weapon_fire_observation(text, output)
        output, view_feedback_entries = install_shot_owner_view_feedback(text, output)
        if projectile_frame_entries and projectile_birth_entries and projectile_velocity_entries:
            require_native_projectile_launch_body(output)
            receipt.setdefault('native_spatial_owners', []).extend((projectile_frame_entries[0], '16d620'))
        receipt.setdefault('native_spatial_owners', []).extend(
            launch_entries + barrel_gate_entries + shot_publication_entries + pending_projectile_entries
            + projectile_spread_entries + projectile_activation_entries + weapon_observation_entries
            + view_feedback_entries)
    if 'void source_run_death_cycle_runtime_tu15(' in text:
        from native_weapon_trigger_release_108040_replacements import install as install_trigger_release
        output, trigger_release_entries = install_trigger_release(text, output)
        receipt.setdefault('native_spatial_owners', []).extend(trigger_release_entries)
    if 'void source_run_sandbox_special_tu15(' in text:
        from native_weapon_trigger_barrel_admission_107610_replacements import install as install_trigger_barrel_admission
        output, trigger_barrel_entries = install_trigger_barrel_admission(text, output)
        receipt.setdefault('native_spatial_owners', []).extend(trigger_barrel_entries)
    if 'void source_run_ai_frame_tu15(' in text:
        from native_surface_reference_11e850_replacements import install_ai as install_surface_reference
        output, surface_reference_entries = install_surface_reference(text, output)
        receipt.setdefault('native_spatial_owners', []).extend(surface_reference_entries)
    live_support = 'void source_run_physics_live_support_tu15(' in text
    if live_support or 'void source_run_death_cycle_runtime_tu15(' in text:
        from native_barrel_recovery_replacements import install as install_barrel_recovery
        output, recovery_entries = install_barrel_recovery(text, output, live_support=live_support)
        receipt.setdefault('native_spatial_owners', []).extend(recovery_entries)
    lens_query = 'void source_run_lens_query_tu15(' in text
    if lens_query or 'void source_run_physics_live_support_tu15(' in text:
        from native_crt_floor_replacements import install as install_crt_floor
        output, crt_floor_entries = install_crt_floor(text, output, lens_query=lens_query)
        receipt.setdefault('native_spatial_owners', []).extend(crt_floor_entries)
    if ('void source_run_death_cycle_runtime_tu15(' in text or
            'void source_run_combat_action_tu15(' in text):
        from native_weapon_owner_107080_replacements import install as install_weapon_owner
        output, weapon_owner_entries = install_weapon_owner(text, output)
        receipt.setdefault('native_spatial_owners', []).extend(weapon_owner_entries)
    if 'void source_run_sandbox_special_tu15(' in text:
        from native_weapon_inventory_slot_107020_replacements import install as install_inventory_slot
        output, inventory_slot_entries = install_inventory_slot(text, output)
        receipt.setdefault('native_spatial_owners', []).extend(inventory_slot_entries)
        from native_projectile_spread_perturbation_148e20_replacements import install as install_spread_perturbation
        output, spread_perturbation_entries = install_spread_perturbation(text, output)
        receipt.setdefault('native_spatial_owners', []).extend(spread_perturbation_entries)
        from native_weapon_target_admission_10b4b0_replacements import install as install_target_admission
        output, target_admission_entries = install_target_admission(text, output)
        receipt.setdefault('native_spatial_owners', []).extend(target_admission_entries)
        from native_projectile_player_aim_entry_1ad7f0_replacements import install as install_player_aim_entry
        output, player_aim_entry = install_player_aim_entry(text, output)
        if player_aim_entry:
            receipt.setdefault('native_partial_frame_owners', {})['1ad7f0'] = (
                'Native player, explicit-shot override, range admission and initial motion and candidate requests.')
        from native_player_possession_cdbb0_replacements import install as install_player_possession
        output, player_possession_entries = install_player_possession(text, output)
        receipt.setdefault('native_spatial_owners', []).extend(player_possession_entries)
        from native_projectile_shooter_observers_replacements import install_eye, install_muzzle, install_root, install_surface
        output, attachment_root = install_root(text, output)
        receipt.setdefault('native_spatial_owners', []).extend(attachment_root)
        output, surface_admission = install_surface(text, output)
        if surface_admission:
            receipt.setdefault('native_partial_frame_owners', {})['10eeb0'] = (
                'Native shooter attachment traversal, surface admission and rejected return. Admitted surface-table traversal remains separate.')
        output, biped_eye = install_eye(text, output)
        if biped_eye:
            receipt.setdefault('native_partial_frame_owners', {})['cd4a0'] = (
                'Native observed unit lookup, biped eye height, eye-move requests and short-displacement return. Seat, marker and rays keep their continuations.')
        output, projectile_muzzle = install_muzzle(text, output)
        receipt.setdefault('native_spatial_owners', []).extend(projectile_muzzle)
    if 'void source_run_physics_live_support_tu15(' in text:
        from native_projectile_shooter_observers_replacements import install_eye
        from native_frame_effect_combat import install_live_channels
        output, channels = install_live_channels(text, output)
        receipt.setdefault('native_frame_owners', {}).update(channels)
        output, live_biped_eye = install_eye(text, output, live_support=True)
        if live_biped_eye:
            receipt.setdefault('native_partial_frame_owners', {})['cd4a0'] = (
                'Native observed biped eye and short-displacement return with original direct LiveSupport children.')
        from native_collision_ray_observed_replacements import install as install_observed_collision_ray, install_contact_tree
        output, observed_collision_ray = install_observed_collision_ray(text, output)
        if observed_collision_ray:
            receipt.setdefault('native_spatial_owners', []).append(observed_collision_ray[0])
            receipt.setdefault('native_partial_frame_owners', {})['16c620'] = (
                'Native observed ray entry, BSP result, cluster-model plane test and hit publication, all cluster-object query entries, instance/object requests, object-shape traversal, cluster cleanup, endpoint, contact clearance and final clearance-fraction return.')
        from native_collision_ray_cluster_plane_replacements import install as install_cluster_plane
        from native_collision_ray_cluster_hit_replacements import install as install_cluster_hit
        from native_collision_ray_cluster_object_entry_replacements import install as install_cluster_object_entry
        output, cluster_plane = install_cluster_plane(text, output)
        output, cluster_hit = install_cluster_hit(text, output)
        output, cluster_object_entry = install_cluster_object_entry(text, output)
        receipt.setdefault('native_spatial_owners', []).extend(cluster_plane)
        receipt.setdefault('native_spatial_owners', []).extend(cluster_hit)
        receipt.setdefault('native_spatial_owners', []).extend(cluster_object_entry)
        from native_collision_ray_object_shape_replacements import install as install_object_shape
        output, object_shape = install_object_shape(text, output)
        receipt.setdefault('native_spatial_owners', []).extend(object_shape)
        from native_collision_ray_cluster_cleanup_replacements import install as install_cluster_cleanup
        output, cluster_cleanup = install_cluster_cleanup(text, output)
        receipt.setdefault('native_spatial_owners', []).extend(cluster_cleanup)
        from native_collision_ray_clearance_fraction_replacements import install as install_clearance_fraction
        output, clearance_fraction = install_clearance_fraction(text, output)
        receipt.setdefault('native_spatial_owners', []).extend(clearance_fraction)
        output, observed_contact_tree = install_contact_tree(text, output)
        if observed_contact_tree:
            receipt.setdefault('native_partial_frame_owners', {})['16bb40'] = (
                'Native observed structure, instance and empty contact tree branches. The object-model tree retains its source continuation.')
        from native_collision_ray_child_observed_replacements import (
            CACHE_CONSTRUCTOR, CODE_RELEASE, COLLECTION_RELEASE, SHAPE_DESTRUCTOR,
            install_filter, install_instances, install_lifetime, install_setup, install_sphere,
        )
        output, bsp_setup = install_setup(text, output)
        output, object_filter = install_filter(text, output)
        output, sphere_bounds = install_sphere(text, output)
        output, observed_instances = install_instances(text, output)
        receipt.setdefault('native_spatial_owners', []).extend(
            bsp_setup + object_filter + sphere_bounds + observed_instances)
        for entry in (SHAPE_DESTRUCTOR, CACHE_CONSTRUCTOR, CODE_RELEASE, COLLECTION_RELEASE):
            output, owned_lifetime = install_lifetime(text, output, entry)
            receipt.setdefault('native_spatial_owners', []).extend(owned_lifetime)
    if 'void source_run_ai_frame_tu15(' in text:
        from native_collision_ray_child_observed_replacements import CODE_REFERENCE, SHAPE_CONSTRUCTOR, install_lifetime
        output, observed_shape_constructor = install_lifetime(text, output, SHAPE_CONSTRUCTOR)
        output, observed_code_reference = install_lifetime(text, output, CODE_REFERENCE)
        receipt.setdefault('native_spatial_owners', []).extend(observed_shape_constructor + observed_code_reference)
        from native_collision_ray_ai_cluster_model_replacements import install as install_ai_cluster_model
        output, ai_cluster_model = install_ai_cluster_model(text, output)
        receipt.setdefault('native_spatial_owners', []).extend(ai_cluster_model)
        from native_collision_ray_ai_cluster_object_entry_replacements import install as install_ai_cluster_object_entry
        output, ai_cluster_object_entry = install_ai_cluster_object_entry(text, output)
        receipt.setdefault('native_spatial_owners', []).extend(ai_cluster_object_entry)
        from native_ai_frame_collision_ray_object_shape_replacements import install as install_ai_object_shape
        output, ai_object_shape = install_ai_object_shape(text, output)
        receipt.setdefault('native_spatial_owners', []).extend(ai_object_shape)
        from native_collision_ray_ai_cluster_iteration_replacements import install as install_ai_cluster_iteration
        output, ai_cluster_iteration = install_ai_cluster_iteration(text, output)
        receipt.setdefault('native_spatial_owners', []).extend(ai_cluster_iteration)
        from native_collision_ray_ai_clearance_fraction_replacements import install as install_ai_clearance_fraction
        output, ai_clearance_fraction = install_ai_clearance_fraction(text, output)
        receipt.setdefault('native_spatial_owners', []).extend(ai_clearance_fraction)
        from native_collision_ray_ai_endpoint_replacements import install as install_ai_endpoint
        output, ai_endpoint = install_ai_endpoint(text, output)
        receipt.setdefault('native_spatial_owners', []).extend(ai_endpoint)
        from native_ai_frame_collision_ray_opening_replacements import install as install_ai_ray_opening
        output, ai_ray_opening = install_ai_ray_opening(text, output)
        if ai_ray_opening:
            receipt.setdefault('native_partial_frame_owners', {})['16c620'] = (
                'Native observed AI ray through the original BSP, cluster, object and clearance paths, with the AI owner preserving its local and required child calls.')
        from native_ai_frame_collision_ray_structure_result_replacements import install as install_ai_structure_result
        output, ai_structure_result = install_ai_structure_result(text, output)
        receipt.setdefault('native_spatial_owners', []).extend(ai_structure_result)
        from native_collision_ray_ai_cluster_selection_replacements import install as install_ai_cluster_selection
        output, ai_cluster_selection = install_ai_cluster_selection(text, output)
        receipt.setdefault('native_spatial_owners', []).extend(ai_cluster_selection)
        from native_ai_frame_collision_ray_object_bounds_replacements import install as install_ai_object_bounds
        output, ai_object_bounds = install_ai_object_bounds(text, output)
        receipt.setdefault('native_spatial_owners', []).extend(ai_object_bounds)
        from native_collision_ray_ai_cluster_query_replacements import install as install_ai_cluster_query
        output, ai_cluster_query = install_ai_cluster_query(text, output)
        receipt.setdefault('native_spatial_owners', []).extend(ai_cluster_query)
    if 'void source_run_combat_action_tu15(' in text:
        from native_frame_effect_combat import install as install_effect_combat
        output, entries = install_effect_combat(text, output)
        receipt.setdefault('native_frame_owners', {}).update(entries)
        from native_frame_backwash_effect import install as install_backwash_effect
        output, entries = install_backwash_effect(text, output)
        receipt.setdefault('native_frame_owners', {}).update(entries)
        from native_frame_backwash_update import install as install_backwash_update
        output, entries = install_backwash_update(text, output)
        receipt.setdefault('native_frame_owners', {}).update(entries)
        from native_frame_backwash_probe import install as install_backwash_probe
        output, entries = install_backwash_probe(text, output)
        receipt.setdefault('native_frame_owners', {}).update(entries)
        from native_frame_waterworks_damage import install as install_waterworks_damage
        output, entries = install_waterworks_damage(text, output)
        receipt.setdefault('native_frame_owners', {}).update(entries)
        from native_effect_record_1eeb00_replacements import install as install_effect_record_1eeb00
        output, effect_record_1eeb00_entries = install_effect_record_1eeb00(text, output)
        receipt.setdefault('native_spatial_owners', []).extend(effect_record_1eeb00_entries)
        from native_combat_action_e82a0_opening_replacements import install as install_e82a0_opening
        output, e82a0_opening_entries = install_e82a0_opening(text, output)
        receipt.setdefault('native_spatial_owners', []).extend(e82a0_opening_entries)
        from native_combat_action_e82a0_effect_attachment_replacements import install as install_e82a0_effect_attachment
        output, e82a0_effect_attachment_entries = install_e82a0_effect_attachment(text, output)
        receipt.setdefault('native_spatial_owners', []).extend(e82a0_effect_attachment_entries)
        from native_combat_action_e82a0_opening_replacements import install_transform as install_e82a0_transform
        output, e82a0_transform_entries = install_e82a0_transform(text, output)
        receipt.setdefault('native_spatial_owners', []).extend(e82a0_transform_entries)
        from native_combat_action_e82a0_effect_delta_replacements import install as install_e82a0_effect_delta
        output, e82a0_effect_delta_entries = install_e82a0_effect_delta(text, output)
        receipt.setdefault('native_spatial_owners', []).extend(e82a0_effect_delta_entries)
        from native_combat_action_e82a0_attachment_orientation_replacements import install as install_e82a0_attachment_orientation
        output, e82a0_attachment_orientation_entries = install_e82a0_attachment_orientation(text, output)
        receipt.setdefault('native_spatial_owners', []).extend(e82a0_attachment_orientation_entries)
        from native_combat_action_e82a0_ray_setup_replacements import install as install_e82a0_ray_setup
        output, e82a0_ray_setup_entries = install_e82a0_ray_setup(text, output)
        receipt.setdefault('native_spatial_owners', []).extend(e82a0_ray_setup_entries)
        from native_combat_action_e82a0_ray_result_replacements import install as install_e82a0_ray_result
        output, e82a0_ray_result_entries = install_e82a0_ray_result(text, output)
        receipt.setdefault('native_spatial_owners', []).extend(e82a0_ray_result_entries)
        from native_combat_action_e82a0_second_ray_replacements import install as install_e82a0_second_ray
        output, e82a0_second_ray_entries = install_e82a0_second_ray(text, output)
        receipt.setdefault('native_spatial_owners', []).extend(e82a0_second_ray_entries)
        from native_combat_action_e82a0_second_ray_result_replacements import install as install_e82a0_second_ray_result
        output, e82a0_second_ray_result_entries = install_e82a0_second_ray_result(text, output)
        receipt.setdefault('native_spatial_owners', []).extend(e82a0_second_ray_result_entries)
        from native_combat_action_e82a0_effect_selector_replacements import install as install_e82a0_effect_selector
        output, e82a0_effect_selector_entries = install_e82a0_effect_selector(text, output)
        receipt.setdefault('native_spatial_owners', []).extend(e82a0_effect_selector_entries)
        from native_combat_action_e82a0_contact_alternate_replacements import install as install_e82a0_contact_alternate
        output, e82a0_contact_alternate_entries = install_e82a0_contact_alternate(text, output)
        receipt.setdefault('native_spatial_owners', []).extend(e82a0_contact_alternate_entries)
        from native_combat_action_e82a0_ray_direction_replacements import install as install_e82a0_ray_direction
        output, e82a0_ray_direction_entries = install_e82a0_ray_direction(text, output)
        receipt.setdefault('native_spatial_owners', []).extend(e82a0_ray_direction_entries)
        from native_combat_action_e82a0_result_publication_replacements import install as install_e82a0_result_publication
        output, e82a0_result_publication_entries = install_e82a0_result_publication(text, output)
        receipt.setdefault('native_spatial_owners', []).extend(e82a0_result_publication_entries)
        from native_combat_action_e82a0_orientation_tail_replacements import install as install_e82a0_orientation_tail
        output, e82a0_orientation_tail_entries = install_e82a0_orientation_tail(text, output)
        receipt.setdefault('native_spatial_owners', []).extend(e82a0_orientation_tail_entries)
        from native_combat_action_1864e0_contact_query_replacements import install as install_contact_query_1864e0
        output, contact_query_1864e0_entries = install_contact_query_1864e0(text, output)
        receipt.setdefault('native_spatial_owners', []).extend(contact_query_1864e0_entries)
        from native_combat_action_1864e0_contact_selection_replacements import install as install_contact_selection_1864e0
        output, contact_selection_1864e0_entries = install_contact_selection_1864e0(text, output)
        receipt.setdefault('native_spatial_owners', []).extend(contact_selection_1864e0_entries)
        from native_combat_action_1864e0_contact_controls_replacements import install as install_contact_controls_1864e0
        output, contact_controls_1864e0_entries = install_contact_controls_1864e0(text, output)
        receipt.setdefault('native_spatial_owners', []).extend(contact_controls_1864e0_entries)
        from native_combat_action_1864e0_mask_call_replacements import install as install_mask_call_1864e0
        output, mask_call_1864e0_entries = install_mask_call_1864e0(text, output)
        receipt.setdefault('native_spatial_owners', []).extend(mask_call_1864e0_entries)
        from native_combat_action_1864e0_shape_dispatch_replacements import install as install_shape_dispatch_1864e0
        output, shape_dispatch_1864e0_entries = install_shape_dispatch_1864e0(text, output)
        receipt.setdefault('native_spatial_owners', []).extend(shape_dispatch_1864e0_entries)
        from native_combat_action_1864e0_agent_call_replacements import install as install_agent_call_1864e0
        output, agent_call_1864e0_entries = install_agent_call_1864e0(text, output)
        receipt.setdefault('native_spatial_owners', []).extend(agent_call_1864e0_entries)
        from native_combat_action_1864e0_pair_cleanup_replacements import install as install_pair_cleanup_1864e0
        output, pair_cleanup_1864e0_entries = install_pair_cleanup_1864e0(text, output)
        receipt.setdefault('native_spatial_owners', []).extend(pair_cleanup_1864e0_entries)
        from native_combat_action_1ce080_fp_mask_replacements import install as install_fp_mask_1ce080
        output, fp_mask_1ce080_entries = install_fp_mask_1ce080(text, output)
        receipt.setdefault('native_spatial_owners', []).extend(fp_mask_1ce080_entries)
        from native_combat_action_predicate_e8900_replacements import install as install_combat_action_predicate
        output, combat_action_predicate_entries = install_combat_action_predicate(text, output)
        receipt.setdefault('native_spatial_owners', []).extend(combat_action_predicate_entries)
        from native_combat_action_melee_admission_e8110_replacements import install as install_melee_admission
        output, melee_admission_entries = install_melee_admission(text, output)
        receipt.setdefault('native_spatial_owners', []).extend(melee_admission_entries)
        from native_combat_action_melee_queries_e8110_replacements import install as install_melee_queries
        output, melee_queries_entries = install_melee_queries(text, output)
        receipt.setdefault('native_spatial_owners', []).extend(melee_queries_entries)
        from native_combat_action_melee_result_e8110_replacements import install as install_melee_result
        output, melee_result_entries = install_melee_result(text, output)
        receipt.setdefault('native_spatial_owners', []).extend(melee_result_entries)
        from native_weapon_range_admission_1adc90_replacements import install as install_range_admission
        output, range_admission = install_range_admission(text, output)
        if range_admission:
            receipt.setdefault('native_partial_frame_owners', {})['1adc90'] = (
                'Native range admission and rejected returns with full observation. Admitted computation retains its existing bridge.')
    if any(f'void {name}(' in text for name in (
            'source_run_combat_action_tu15', 'source_run_physics_live_support_tu15')):
        from native_projectile_linked_effect_102460_replacements import install as install_linked_effect
        output, linked_effect_entries = install_linked_effect(text, output)
        receipt.setdefault('native_spatial_owners', []).extend(linked_effect_entries)
    if 'void source_run_scene_device_constructor_tu15(' in text:
        from native_observed_wake_chain_b9390_replacements import install as install_observed_wake
        output, native_wake_entries = install_observed_wake(text, output)
        receipt.setdefault('native_spatial_owners', []).extend(native_wake_entries)
    if live_support or 'void source_run_death_cycle_runtime_tu15(' in text:
        from native_weapon_action_transition_105200_replacements import install as install_action_transition
        output, action_transition_entries = install_action_transition(text, output, live_support=live_support)
        receipt.setdefault('native_spatial_owners', []).extend(action_transition_entries)
    if 'void source_run_lens_draw_tu15(' in text:
        from native_lens_draw_device_state_replacements import install as install_lens_device_state
        from native_lens_draw_packet_publication_replacements import install as install_lens_packet
        from native_lens_draw_device_setup_replacements import install as install_lens_setup
        from native_lens_draw_device_snapshot_replacements import install as install_lens_snapshot
        from native_lens_draw_packet_return_replacements import install as install_lens_return
        from native_lens_draw_packet_seam_replacements import install as install_lens_seam
        from native_lens_draw_device_growth_replacements import install as install_lens_growth
        from native_lens_draw_zero_state_replacements import install as install_lens_zero
        from native_lens_world_pass_handoff_replacements import install as install_lens_world_pass
        import native_lens_frame_setup as lens_setup
        import native_lens_frame_projection as lens_projection
        import native_lens_frame_device as lens_device
        import native_lens_frame_draw as lens_draw
        import native_lens_frame_texture as lens_texture
        output = install_lens_device_state(text, output)
        output = install_lens_packet(text, output)
        output = install_lens_setup(text, output)
        output = install_lens_snapshot(text, output)
        output = install_lens_return(text, output)
        output = install_lens_seam(text, output)
        output = install_lens_growth(text, output)
        output = install_lens_zero(text, output)
        output = install_lens_world_pass(text, output)
        output = lens_setup.install(text, output)
        output = lens_projection.install(text, output)
        output = lens_device.install(text, output)
        output = lens_draw.install(text, output)
        output = lens_texture.install(text, output)
        partial = {'1fd00': 'Inactive first-person curve and entry to the active curve.',
                   '409b60': 'Device check with original continuation on cold states.',
                   '40d4e0': 'Device check with original continuation on cold states.'}
        receipt.setdefault('native_partial_frame_owners', {}).update(partial)
        entries = ('4044b0', *lens_setup.PINS, *lens_projection.OWNERS, *lens_device.PINS, *lens_draw.PREPARED,
                   *lens_texture.OWNERS)
        receipt.setdefault('native_spatial_owners', []).extend(key for key in entries if key not in partial)
    if live_support:
        from native_biped_marker_selection_replacements import (
            install_live_support as install_attached_marker, install_live_body_setup, install_live_weighted_center,
        )
        output, attached_marker_preimage = install_attached_marker(text, output)
        if attached_marker_preimage:
            receipt.setdefault('native_spatial_owners', []).append('186ad0')
            receipt['native_biped_marker_selection_preimage_sha256'] = attached_marker_preimage
        output, body_setup_preimage = install_live_body_setup(text, output)
        if body_setup_preimage:
            receipt.setdefault('native_partial_frame_owners', {})['e371c'] = (
                'Native marker body and weighted-center setup with both original RNG calls. '
                'The original body-weight loop and bypass continue at E37E0 and E3856.')
            receipt['native_marker_body_setup_preimage_sha256'] = body_setup_preimage
        output, weighted_center_preimages = install_live_weighted_center(text, output)
        if weighted_center_preimages:
            receipt.setdefault('native_partial_frame_owners', {})['e37e9'] = (
                'Native marker body-weight accumulation and displacement preparation through the existing 30BD0 owner. '
                'The original direction threshold and force synthesis continue at E38A7.')
            receipt['native_marker_weighted_center_preimage_sha256'] = weighted_center_preimages
        from native_sniper_firing_leaf_replacements import install_live_normalization
        output = install_live_normalization(text, output)
        receipt.setdefault('native_spatial_owners', []).append('30bd0')
    if 'void source_run_sandbox_special_tu15(' in text:
        from native_sniper_firing_leaf_replacements import install as install_sniper_firing_leaves
        output, sniper_firing_leaves = install_sniper_firing_leaves(text, output)
        receipt.setdefault('native_spatial_owners', []).extend(sniper_firing_leaves)
    if 'void source_run_scene_device_constructor_tu15(' in text:
        from native_body_place_2e58f0_replacements import install as install_body_placement
        output, body_placement_entries = install_body_placement(text, output)
        receipt.setdefault('native_spatial_owners', []).extend(body_placement_entries)
    if live_support:
        from native_object_function_evaluate_replacements import install as install_object_function_evaluate
        output, evaluation_entries = install_object_function_evaluate(text, output)
        receipt.setdefault('native_spatial_owners', []).extend(evaluation_entries)
    if 'static void run_22c660(ObservedWorldState &s) {' in text:
        from native_world_object_bitmap_scan_replacements import install as install_world_object_bitmap_scan
        output, world_bitmap_entries = install_world_object_bitmap_scan(text, output)
        for entry in world_bitmap_entries:
            receipt.setdefault('native_partial_frame_owners', {})[entry] = (
                'Native TU1.5 World object bitmap scan, next-index reentry and RET4. '
                'The retained object-row and distance path continues at 230FA7.')
    if 'static void run_22c660(ObservedWorldState &s) {' in text:
        from native_world_object_row_vector_replacements import install as install_world_object_row_vector
        output, world_object_row_entries = install_world_object_row_vector(text, output)
        for entry in world_object_row_entries:
            receipt.setdefault('native_partial_frame_owners', {})[entry] = (
                'Native TU1.5 World object row, handle validation and XYZ displacement. '
                'Preserves the bitmap return paths and indexed distance dispatch at 231004.')
    if 'static void run_22c660(ObservedWorldState &s) {' in text:
        from native_world_object_distance_replacements import install as install_world_object_distance
        output, world_object_distance_entries = install_world_object_distance(text, output)
        if world_object_distance_entries:
            receipt['native_partial_frame_owners'].pop('230f60')
            receipt['native_partial_frame_owners'].pop('230fa7')
            receipt.setdefault('native_spatial_owners', []).append('230f60')
    if 'static void run_309860(ObservedWorldState &s) {' in text:
        from native_gsk_closest_points_replacements import install as install_gsk_closest_points
        output, gsk_closest_points_entries = install_gsk_closest_points(text, output)
        receipt.setdefault('native_spatial_owners', []).extend(gsk_closest_points_entries)
    if 'static void run_2e1430(ObservedWorldState &s) {' in text:
        from native_gsk_dispatch_flag_replacements import install as install_gsk_dispatch_flag
        output, gsk_dispatch_flag_entries = install_gsk_dispatch_flag(text, output)
        receipt.setdefault('native_spatial_owners', []).extend(gsk_dispatch_flag_entries)
    if 'static void run_1f26b0(ObservedWorldState &s) {' in text:
        from native_world_shape_key_compaction_replacements import install as install_world_shape_key_compaction
        output, world_shape_key_compaction_entries = install_world_shape_key_compaction(text, output)
        receipt.setdefault('native_spatial_owners', []).extend(world_shape_key_compaction_entries)
    if 'static void run_27de20(ObservedWorldState &s) {' in text:
        from native_world_shape_properties_replacements import install as install_world_shape_properties
        output, world_shape_properties_entries = install_world_shape_properties(text, output)
        for entry in world_shape_properties_entries:
            receipt.setdefault('native_frame_owners', {})[entry] = (
                'Native TU1.5 World shape property scans (keys 0x2001/0x2002) and contact material creation '
                'through 281B6D, preserving the World child calls.')
    if 'static void run_148360(ObservedWorldState &s) {' in text:
        from native_frame_world_command import install as install_world_command
        output, entries = install_world_command(text, output)
        receipt.setdefault('native_frame_owners', {}).update(entries)
        from native_frame_world_queries import install as install_world_queries
        output, entries = install_world_queries(text, output)
        receipt.setdefault('native_frame_owners', {}).update(entries)
    if ('static void run_27f190(ObservedWorldState &s) {' in text or
            'void source_run_map_world_support_tu15(' in text):
        from native_frame_world_update import install as install_world_update
        output, entries = install_world_update(text, output)
        receipt.setdefault('native_frame_owners', {}).update(entries)
    if 'void source_run_map_world_support_tu15(' in text:
        from native_frame_map_support import install as install_map_support
        output, entries = install_map_support(text, output)
        receipt.setdefault('native_frame_owners', {}).update(entries)
        from native_frame_object_sound import install as install_object_sound
        output, receipt['native_object_sound_relation'] = install_object_sound(text, output)
    if 'static void run_379070(ObservedWorldState &s) {' in text:
        from native_frame_world_contacts import install as install_world_contacts
        output, entries = install_world_contacts(text, output)
        receipt.setdefault('native_frame_owners', {}).update(entries)
        from native_frame_world_factory import install as install_world_factory
        output, entries = install_world_factory(text, output)
        receipt.setdefault('native_frame_owners', {}).update(entries)
        from native_frame_world_setup import install as install_world_setup
        output, entries = install_world_setup(text, output)
        receipt.setdefault('native_frame_owners', {}).update(entries)
        from native_frame_world_heap import install as install_world_heap
        output, entries = install_world_heap(text, output)
        receipt.setdefault('native_frame_owners', {}).update(entries)
        from native_frame_world_observed import install as install_world_observed
        output, entries = install_world_observed(text, output)
        receipt.setdefault('native_frame_owners', {}).update(entries)
    if 'static void run_32cc0c(WorldState &s) {' in text:
        from native_frame_misc_replacements import install_ftol2
        output, entries = install_ftol2(text, output, literal=True)
        if entries:
            receipt['native_ftol2_entries'] = entries
    if ('void source_run_damage_delivery_runtime(' in text or
            'void source_run_combat_action_tu15(' in text):
        from native_frame_object_fields import install as install_object_fields
        output, entries = install_object_fields(text, output)
        receipt.setdefault('native_frame_owners', {}).update(entries)
    if 'void source_run_damage_delivery_runtime(' in text:
        from native_frame_damage_delivery import install as install_damage_delivery
        output, entries = install_damage_delivery(text, output)
        receipt.setdefault('native_frame_owners', {}).update(entries)
    if any(f'void source_run_{prefix}_tu15(' in text for prefix in
           ('scene_device_constructor', 'multiplayer_engines', 'sandbox_special')):
        from native_frame_scene_callbacks import install as install_scene_callbacks
        output, entries = install_scene_callbacks(text, output)
        receipt.setdefault('native_frame_owners', {}).update(entries)
    if 'void source_run_death_cycle_runtime_tu15(' in text:
        from native_frame_death_bodies import install as install_death_bodies
        output, entries = install_death_bodies(text, output)
        receipt.setdefault('native_frame_owners', {}).update(entries)
    model_render = 'void source_run_model_render_tu15(' in text
    if model_render or 'void source_run_combat_action_tu15(' in text:
        import native_model_bitmap_instructions as bitmap
        output, entries = bitmap.install(text, output)
        for entry in entries:
            receipt.setdefault('native_frame_owners', {})[entry] = 'TU1.5 model bitmap lookup and mip dimensions'
        if entries:
            import native_model_lightmap_hits as hits
            output, hit_entries = hits.install(text, output)
            for entry in hit_entries:
                receipt.setdefault('native_frame_owners', {})[entry] = 'TU1.5 lightmap surface hit'
        if model_render and entries:
            routed = bitmap.separate_bitmap_observer(text, output)
            if routed != output:
                receipt['native_model_bitmap_observation'] = 'D459D through D563E'
                output = routed
    if (model_render or 'void source_run_lens_draw_tu15(' in text or
            'void source_run_combat_action_tu15(' in text or
            'void source_run_physics_live_support_tu15(' in text or
            'void source_run_shadow_frame_tu15(' in text):
        import native_model_lightmap_queries as lightmap
        output, entries = lightmap.install(text, output)
        for entry in entries:
            receipt.setdefault('native_frame_owners', {})[entry] = 'TU1.5 lightmap probe and resource query'
    if ('void source_run_shadow_frame_tu15(' in text or
            'void source_run_effect_particle_draw_tu15(' in text):
        import native_render_records as records
        output, entries = records.install(text, output)
        for entry in entries:
            receipt.setdefault('native_frame_owners', {})[entry] = 'TU1.5 render records and decorator producer'
    if 'void source_run_shadow_frame_tu15(' in text:
        import native_shadow_frame_table as shadow_table
        output = shadow_table.install(text, output)
        for entry in shadow_table.OWNERS:
            receipt.setdefault('native_frame_owners', {})[entry] = 'TU1.5 frame shadow table'
        from native_frame_shadow_culling import install as install_shadow_culling
        output, entries = install_shadow_culling(text, output)
        receipt.setdefault('native_frame_owners', {}).update(entries)
    if model_render and 'static void run_bc200(WorldState &s) {' in text:
        from native_frame_object_sound import install as install_object_sound
        output, receipt['native_object_sound_channel'] = install_object_sound(text, output)
    if 'void source_run_contrail_geometry_tu15(' in text:
        import native_frame_contrail as contrail
        output = contrail.install(text, output)
        receipt.setdefault('native_frame_owners', {}).update(contrail.OWNERS)
        for entry in contrail.OWNERS:
            receipt['native_partial_frame_owners'].pop(entry)
        receipt['native_partial_frame_owners'].update(contrail.PARTIAL)
    if ('void source_run_scene_device_constructor_tu15(' in text or
            'void source_run_shadow_frame_tu15(' in text):
        import native_frame_volume_submission as volumes
        output, owners = volumes.install(text, output)
        receipt.setdefault('native_frame_owners', {}).update(owners)
    if 'void source_run_sandbox_special_tu15(' in text:
        import native_frame_sandbox_aim as firing
        output, owners = firing.install(text, output)
        receipt.setdefault('native_frame_owners', {}).update(owners)
        receipt['native_partial_frame_owners'].pop('1ad7f0')
        from native_frame_waterworks_damage import install as install_waterworks_damage
        output, entries = install_waterworks_damage(text, output)
        receipt.setdefault('native_frame_owners', {}).update(entries)
    # Keep these bindings in the shared preparation stage. Object lookup
    # providers and the accounting replay also call specialize() directly.
    for module in (
            'source_multiplayer_engines_tu15_generated.cpp',
            'death_cycle_runtime_tu15_generated.cpp',
            'source_combat_action_tu15_generated.cpp',
            'source_effect_particle_draw_tu15_generated.cpp',
            'source_scene_device_constructor_tu15_generated.cpp',
            'source_map_world_support_tu15_generated.cpp',
    ):
        if 'void source_run_' + module.removeprefix('source_').removesuffix('_generated.cpp') + '(' in text:
            from native_frame_map_routes import install as install_map_routes
            output, entries = install_map_routes(module, text, output)
            receipt.setdefault('native_frame_owners', {}).update(entries)
            break
    if ('void source_run_combat_action_tu15(' in text or
            'void source_run_death_cycle_runtime_tu15(' in text):
        from native_frame_effect_update import install as install_effect_update
        output, _ = install_effect_update(text, output)
    output = bind_frame_update_calls(text, output)
    receipt['specialized_sha256']=digest(output)
    return output, receipt


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--source', type=Path, required=True)
    parser.add_argument('--output', type=Path, required=True)
    parser.add_argument('--bind-combat-native-entries', action='store_true')
    parser.add_argument('--bind-live-support-native-entries', '--bind-live-support-slot-kinds', action='store_true')
    parser.add_argument('--bind-stock-hostility-children', action='store_true')
    parser.add_argument('--bind-arena-crc32-table', action='store_true')
    parser.add_argument('--bind-tu15-crc32-initializer', action='store_true')
    parser.add_argument('--bind-tu15-crc32-external-parent', action='store_true')
    parser.add_argument('--emit-tu15-crc32-test-reference', action='store_true')
    parser.add_argument('--bind-file-seek', action='store_true')
    parser.add_argument('--bind-cache-language', action='store_true')
    parser.add_argument('--bind-map-world-crt', action='store_true')
    parser.add_argument('--bind-bounded-bytes', action='store_true')
    parser.add_argument('--bind-reverse-byte-search', action='store_true')
    parser.add_argument('--bind-full-stack-probe', action='store_true')
    parser.add_argument('--bind-actor-behavior-crt-entries', action='store_true')
    parser.add_argument('--bind-crt-pow', action='store_true')
    parser.add_argument('--bind-vehicle-magnification', action='store_true')
    parser.add_argument('--bind-mappack-related-object', action='store_true')
    parser.add_argument('--bind-crt-allocation', action='store_true')
    parser.add_argument('--bind-bsp-contact-visit', action='store_true')
    parser.add_argument('--bind-mappack-segment-sphere', action='store_true')
    parser.add_argument('--bind-object-heap-pressure', action='store_true')
    parser.add_argument('--bind-legacy-crt-bounded-bytes', action='store_true')
    parser.add_argument('--without-operand-specialization', action='store_true')
    args = parser.parse_args()
    if args.source.resolve() == args.output.resolve():
        parser.error('Specialized operands must use a separate build-local output')
    if args.bind_mappack_related_object and not args.without_operand_specialization:
        parser.error('The MapPack11 linked object binding requires its raw compiler input')
    if args.emit_tu15_crc32_test_reference and not args.bind_tu15_crc32_initializer:
        parser.error('The CRC reference requires the TU1.5 initializer binding')
    source = args.source.read_text()
    if args.without_operand_specialization:
        output, receipt = source, {'canonical_sha256': digest(source), 'specialized_sha256': digest(source)}
        if 'static void run_32cc0c(WorldState &s) {' in source:
            from native_frame_misc_replacements import install_ftol2
            output, entries = install_ftol2(source, output, literal=False)
            if entries:
                receipt['native_ftol2_entries'] = entries
                receipt['specialized_sha256'] = digest(output)
    else:
        output, receipt = specialize(source)
    if any(f'void {owner}(' in source for owner in (
            'source_run_physics_world_runtime', 'source_run_physics_contact_runtime',
            'source_run_physics_vehicle_motion_runtime')):
        from native_convex_extents_replacements import install as install_convex_extents
        output, entries = install_convex_extents(source, output, literal=not args.without_operand_specialization)
        receipt['native_convex_extent_entries'] = entries
        receipt['specialized_sha256'] = digest(output)
    if 'void source_run_physics_world_runtime(' in source:
        from native_observed_body_property_replacements import install as install_body_property
        output, entries = install_body_property(source, output, literal=not args.without_operand_specialization)
        receipt['native_observed_body_property_entries'] = entries
        from native_observed_world_manager_grid_replacements import install as install_world_grid
        output, entries = install_world_grid(source, output, literal=not args.without_operand_specialization)
        receipt['native_observed_world_manager_grid_entries'] = entries
        receipt['specialized_sha256'] = digest(output)
    if args.bind_combat_native_entries:
        from native_frame_misc_replacements import install_combat_native_entries, install_crt_quick_sort
        output, entries = install_combat_native_entries(source, output, literal=not args.without_operand_specialization)
        receipt['native_combat_entries'] = entries
        output, entries = install_crt_quick_sort(source, output, 'source_run_combat_action_tu15',
                                                 literal=not args.without_operand_specialization)
        receipt['native_crt_quick_sort_entries'] = entries
        from native_observed_weapon_slot_replacements import install_removal as install_weapon_removal
        output, entries = install_weapon_removal(source, output,
            literal=not args.without_operand_specialization, combat_action=True)
        receipt['native_observed_weapon_removal_entries'] = entries
        receipt.get('native_partial_frame_owners', {}).pop('1adc90', None)
        receipt['specialized_sha256'] = digest(output)
    if args.bind_live_support_native_entries:
        from native_frame_misc_replacements import install_live_support_native_entries
        output, entries = install_live_support_native_entries(source, output, literal=not args.without_operand_specialization)
        receipt['native_live_support_entries'] = entries
        from native_frame_vehicle_command import install as install_vehicle_command
        output, entries = install_vehicle_command(source, output)
        receipt.setdefault('native_frame_owners', {}).update(entries)
        from native_frame_object_contact import install as install_object_contact
        output, entries = install_object_contact(source, output)
        receipt.setdefault('native_frame_owners', {}).update(entries)
        if not args.without_operand_specialization:
            # FFA60 shares the existing native contact phase helpers. Keep
            # the unspecialized source's independent stack fault semantics.
            from native_frame_impact import install as install_contact_response
            output, entries = install_contact_response(source, output)
            receipt.setdefault('native_frame_owners', {}).update(entries)
        if args.without_operand_specialization:
            from native_crt_floor_replacements import install as install_crt_floor
            output, controls = install_crt_floor(source, output, lens_query=False, literal=False)
            receipt.setdefault('native_spatial_owners', []).extend(controls)
        receipt['specialized_sha256'] = digest(output)
    if args.bind_stock_hostility_children:
        from native_frame_misc_replacements import install_multiplayer_crt, install_stock_hostility_children
        output, entries = install_stock_hostility_children(source, output, literal=not args.without_operand_specialization)
        receipt['native_stock_hostility_children'] = entries
        if 'void source_run_multiplayer_engines_tu15(' in source:
            output, entries = install_multiplayer_crt(source, output, literal=not args.without_operand_specialization)
            receipt['native_multiplayer_crt_entries'] = entries
            from native_frame_world_command import install as install_world_command
            output, entries = install_world_command(source, output)
            receipt.setdefault('native_frame_owners', {}).update(entries)
        if args.without_operand_specialization and 'void source_run_lens_query_tu15(' in source:
            from native_crt_floor_replacements import install as install_crt_floor
            output, controls = install_crt_floor(source, output, lens_query=True, literal=False)
            receipt.setdefault('native_spatial_owners', []).extend(controls)
        receipt['specialized_sha256'] = digest(output)
    if args.bind_cache_language:
        from native_frame_misc_replacements import install_cache_language
        output, entries = install_cache_language(source, output, literal=not args.without_operand_specialization)
        receipt['native_cache_language_entries'] = entries
        receipt['specialized_sha256'] = digest(output)
    if args.bind_file_seek:
        from native_frame_misc_replacements import install_file_seek
        output, entries = install_file_seek(source, output, literal=not args.without_operand_specialization)
        receipt['native_file_seek_entries'] = entries
        receipt['specialized_sha256'] = digest(output)
    if args.bind_arena_crc32_table:
        from native_frame_misc_replacements import install_arena_crc32_table
        output, entries = install_arena_crc32_table(source, output, literal=not args.without_operand_specialization)
        receipt['native_arena_crc32_entries'] = entries
        receipt['specialized_sha256'] = digest(output)
    if args.bind_tu15_crc32_initializer:
        from native_crc32_initializer_replacements import install as install_crc32_initializer
        output, entries = install_crc32_initializer(source, output, literal=not args.without_operand_specialization,
                                                    test_reference=args.emit_tu15_crc32_test_reference)
        receipt['native_tu15_crc32_initializer_entries'] = entries
        receipt['specialized_sha256'] = digest(output)
    if args.bind_tu15_crc32_external_parent:
        from native_crc32_initializer_replacements import install_external_parents
        output, entries = install_external_parents(source, output, literal=not args.without_operand_specialization)
        receipt['native_tu15_crc32_external_parent_entries'] = entries
        receipt['specialized_sha256'] = digest(output)
    if args.bind_map_world_crt:
        from native_frame_misc_replacements import install_map_world_crt
        output, entries = install_map_world_crt(source, output, literal=not args.without_operand_specialization)
        receipt['native_map_world_crt_entries'] = entries
        receipt['specialized_sha256'] = digest(output)
    if args.bind_map_world_crt or args.bind_live_support_native_entries:
        from native_bsp_surface_distance_replacements import install as install_surface_distance
        output, entries = install_surface_distance(source, output, literal=not args.without_operand_specialization)
        receipt['native_bsp_surface_distance_entries'] = entries
        from native_frame_move_contacts import install as install_move_contacts
        output, entries = install_move_contacts(source, output)
        receipt.setdefault('native_frame_owners', {}).update(entries)
        receipt['specialized_sha256'] = digest(output)
    if args.bind_bounded_bytes or args.bind_live_support_native_entries:
        from native_frame_misc_replacements import install_bounded_bytes
        output, entries = install_bounded_bytes(source, output, literal=not args.without_operand_specialization)
        receipt['native_bounded_byte_entries'] = entries
        from native_virtual_alloc_wrapper_replacements import install as install_virtual_alloc
        output, entries = install_virtual_alloc(source, output, literal=not args.without_operand_specialization)
        if entries:
            receipt['native_virtual_alloc_entries'] = entries
        receipt['specialized_sha256'] = digest(output)
        if 'void source_run_level_handles_new_map_tu15(' in source:
            from native_frame_misc_replacements import install_crt_quick_sort
            output, entries = install_crt_quick_sort(source, output, 'source_run_level_handles_new_map_tu15',
                                                     literal=not args.without_operand_specialization)
            receipt['native_crt_quick_sort_entries'] = entries
            receipt['specialized_sha256'] = digest(output)
    if args.bind_reverse_byte_search:
        from native_frame_misc_replacements import install_reverse_byte_search
        output, entries = install_reverse_byte_search(source, output, literal=not args.without_operand_specialization)
        receipt['native_reverse_byte_search_entries'] = entries
        receipt['specialized_sha256'] = digest(output)
    if args.bind_actor_behavior_crt_entries:
        from native_frame_misc_replacements import install_actor_behavior_crt_entries
        output, entries = install_actor_behavior_crt_entries(source, output, literal=not args.without_operand_specialization)
        receipt['native_actor_behavior_crt_entries'] = entries
        receipt['specialized_sha256'] = digest(output)
    if args.bind_full_stack_probe:
        from native_stack_probe_replacements import install_full_stack_probe
        output, entries = install_full_stack_probe(source, output, literal=not args.without_operand_specialization)
        receipt['native_full_stack_probe_entries'] = entries
        receipt['specialized_sha256'] = digest(output)
    if args.bind_vehicle_magnification:
        from native_frame_misc_replacements import install_vehicle_magnification
        output, entries = install_vehicle_magnification(source, output, literal=not args.without_operand_specialization)
        receipt['native_vehicle_director_entries'] = entries
        receipt['specialized_sha256'] = digest(output)
    if args.bind_mappack_related_object:
        from native_frame_misc_replacements import install_mappack_related_object
        output, entry = install_mappack_related_object(source)
        receipt['native_mappack_related_object'] = entry
        receipt['specialized_sha256'] = digest(output)
    if args.bind_crt_allocation:
        from native_crt_allocation_replacements import install as install_crt_allocation
        output, entries = install_crt_allocation(source, output, specialized=not args.without_operand_specialization)
        receipt['native_crt_allocation_entries'] = entries
        if 'void source_run_physics_world_runtime_selected_observations(' in source:
            from native_world_constant_query_replacements import install as install_constant_queries
            output, entries = install_constant_queries(source, output, specialized=not args.without_operand_specialization)
            receipt['native_world_constant_queries'] = entries
            from native_object_heap_pressure_replacements import install as install_heap_pressure
            output, entries = install_heap_pressure(source, output, specialized=not args.without_operand_specialization)
            receipt['native_object_heap_pressure_entries'] = entries
        receipt['specialized_sha256'] = digest(output)
    if args.bind_object_heap_pressure:
        from native_object_heap_pressure_replacements import install as install_heap_pressure
        output, entries = install_heap_pressure(source, output, specialized=not args.without_operand_specialization)
        receipt['native_object_heap_pressure_entries'] = entries
        receipt['specialized_sha256'] = digest(output)
    if args.bind_legacy_crt_bounded_bytes:
        from native_crt_bounded_bytes_legacy_replacements import install as install_legacy_bytes
        output, entry = install_legacy_bytes(source, output, owner='pool',
                                             specialized=not args.without_operand_specialization)
        receipt['native_bounded_bytes_entries'] = {entry['entry']: entry}
        receipt['specialized_sha256'] = digest(output)
    datum_owner = ('source_run_physics_pool_startup_runtime' if args.bind_legacy_crt_bounded_bytes else
                   'source_run_effect_particle_frame_tu15' if args.bind_tu15_crc32_external_parent and
                   'void source_run_effect_particle_frame_tu15(' in source else None)
    if datum_owner:
        from native_observed_partition_removal_replacements import install_datum_copy
        output, entries = install_datum_copy(source, output, datum_owner,
                                             specialized=not args.without_operand_specialization)
        receipt['native_observed_datum_delete_entries'] = entries
        receipt['specialized_sha256'] = digest(output)
    if args.bind_crt_pow or args.bind_live_support_native_entries:
        from native_crt_pow_replacements import install as install_crt_pow
        output, entries = install_crt_pow(source, output, literal=not args.without_operand_specialization)
        receipt['native_crt_pow_entries'] = entries
        receipt['specialized_sha256'] = digest(output)
    if args.bind_live_support_native_entries:
        from native_crt_parser_emission_replacements import install as install_crt_parser_emission
        output, entry = install_crt_parser_emission(source, output, literal=not args.without_operand_specialization,
                                                     native_entries=receipt['native_live_support_entries'])
        receipt['native_live_support_entries']['32d258'] = entry
        receipt['specialized_sha256'] = digest(output)
    color_owner = ('physics_live_support' if args.bind_live_support_native_entries else
                   'lens_draw' if 'void source_run_lens_draw_tu15(' in source else None)
    if color_owner:
        from native_model_color_production import install as install_color
        output, entries = install_color(source, output, owner=color_owner,
                                        literal=not args.without_operand_specialization)
        receipt['native_model_color_entries'] = entries
        receipt['specialized_sha256'] = digest(output)
    if args.bind_bsp_contact_visit:
        from native_bsp_contact_visit_replacements import install as install_bsp_contact_visit
        from native_bsp_contact_query_replacements import install as install_bsp_contact_query
        from native_bsp_sphere_tree_replacements import install as install_bsp_sphere_tree
        output, entries = install_bsp_contact_visit(source, output, literal=not args.without_operand_specialization)
        receipt['native_bsp_contact_visit_entries'] = entries
        output, entries = install_bsp_sphere_tree(source, output, entries, literal=not args.without_operand_specialization)
        receipt['native_bsp_sphere_tree_entries'] = entries
        output, entries = install_bsp_contact_query(source, output, entries, literal=not args.without_operand_specialization)
        receipt['native_bsp_contact_query_entries'] = entries
        receipt['specialized_sha256'] = digest(output)
    if args.bind_mappack_segment_sphere:
        if not args.without_operand_specialization:
            parser.error('The MapPack11 SegmentCollision sphere binding requires a raw operand input')
        from native_mappack_segment_sphere_replacements import install as install_mappack_segment_sphere
        output, entries = install_mappack_segment_sphere(source, output)
        receipt['native_mappack_segment_sphere_entries'] = entries
        receipt['specialized_sha256'] = digest(output)
    if args.bind_live_support_native_entries or args.bind_mappack_related_object:
        from native_observed_partition_removal_replacements import install as install_observed_partition_removal
        output, entries = install_observed_partition_removal(source, output, literal=not args.without_operand_specialization)
        receipt['native_observed_partition_removal_entries'] = entries
        receipt['specialized_sha256'] = digest(output)
    if args.bind_live_support_native_entries:
        from native_observed_attachment_refresh_replacements import install as install_observed_attachment_refresh
        output, entries = install_observed_attachment_refresh(source, output,
                                                               literal=not args.without_operand_specialization)
        receipt['native_observed_attachment_refresh_entries'] = entries
        from native_observed_light_reconnect_replacements import install as install_observed_light_reconnect
        output, entries = install_observed_light_reconnect(source, output,
                                                           literal=not args.without_operand_specialization)
        receipt['native_observed_light_reconnect_entries'] = entries
        from native_observed_point_transform_replacements import install as install_observed_point_transform
        output, entries = install_observed_point_transform(source, output, 'source_run_physics_live_support_tu15',
                                                           literal=not args.without_operand_specialization)
        receipt['native_observed_point_transform_entries'] = entries
        from native_observed_object_root_location_replacements import install as install_observed_root_location
        output, entries = install_observed_root_location(source, output, 'source_run_physics_live_support_tu15',
                                                          literal=not args.without_operand_specialization)
        receipt['native_observed_root_location_entries'] = entries
        from native_observed_location_from_point_replacements import install_live as install_observed_location
        output, entries = install_observed_location(source, output, literal=not args.without_operand_specialization)
        receipt['native_observed_location_from_point_entries'] = entries
        from native_observed_bsp_point_leaf_replacements import install as install_point_leaf
        output, entries = install_point_leaf(source, output, 'source_run_physics_live_support_tu15',
                                             literal=not args.without_operand_specialization)
        receipt['native_observed_bsp_point_leaf_entries'] = entries
        from native_tu15_segment_sphere_replacements import install as install_segment_sphere
        output, entries = install_segment_sphere(source, output, 'source_run_physics_live_support_tu15',
                                                  literal=not args.without_operand_specialization)
        receipt['native_tu15_segment_sphere_entries'] = entries
        receipt['specialized_sha256'] = digest(output)
    if args.bind_map_world_crt or args.bind_live_support_native_entries:
        from native_bsp_polygon_clip_replacements import install as install_polygon_clip
        output, entries = install_polygon_clip(source, output, literal=not args.without_operand_specialization)
        receipt['native_bsp_polygon_clip_entries'] = entries
        receipt['specialized_sha256'] = digest(output)
    if args.bind_map_world_crt or args.bind_live_support_native_entries:
        from native_bsp_surface_unproject_replacements import install as install_surface_unproject
        output, entries = install_surface_unproject(source, output, literal=not args.without_operand_specialization)
        receipt['native_bsp_surface_unproject_entries'] = entries
        receipt['specialized_sha256'] = digest(output)
    if args.bind_map_world_crt or args.bind_live_support_native_entries:
        from native_bsp_surface_scan_replacements import install as install_surface_scan
        output, entries = install_surface_scan(source, output, literal=not args.without_operand_specialization)
        receipt['native_bsp_surface_scan_entries'] = entries
        from native_bsp_projected_transform_replacements import install as install_projected_transform
        output, entries = install_projected_transform(source, output, literal=not args.without_operand_specialization)
        receipt['native_bsp_projected_transform_entries'] = entries
        from native_bsp_packed_normal_replacements import install as install_packed_normal
        output, entries = install_packed_normal(source, output, literal=not args.without_operand_specialization)
        receipt['native_bsp_packed_normal_entries'] = entries
        from native_bsp_contact_chain_replacements import install as install_contact_chain
        output, entries = install_contact_chain(source, output, literal=not args.without_operand_specialization)
        receipt['native_bsp_contact_chain_entries'] = entries
        from native_tu15_normalized_direction_angle_replacements import install as install_direction_angle
        output, entries = install_direction_angle(source, output, literal=not args.without_operand_specialization)
        receipt['native_normalized_direction_angle_entries'] = entries
        receipt['specialized_sha256'] = digest(output)
    if args.bind_live_support_native_entries:
        from native_bsp_oriented_plane_replacements import install as install_oriented_plane
        output, entries = install_oriented_plane(source, output, 'source_run_physics_live_support_tu15',
                                                 literal=not args.without_operand_specialization)
        receipt['native_bsp_oriented_plane_entries'] = entries
        from native_scenery_lightmap_lookup_replacements import install as install_scenery_lightmap_lookup
        output, entries = install_scenery_lightmap_lookup(source, output, literal=not args.without_operand_specialization)
        receipt['native_scenery_lightmap_lookup_entries'] = entries
        from native_observed_inline_sphere_bounds_replacements import install as install_inline_sphere_bounds
        output, entries = install_inline_sphere_bounds(source, output, literal=not args.without_operand_specialization)
        receipt['native_observed_inline_sphere_bounds_entries'] = entries
        from native_observed_havok_record_reset_replacements import install as install_havok_record_reset
        output, entries = install_havok_record_reset(source, output, literal=not args.without_operand_specialization)
        receipt['native_observed_havok_record_reset_entries'] = entries
        from native_observed_weapon_slot_replacements import install as install_weapon_slot
        output, entries = install_weapon_slot(source, output, literal=not args.without_operand_specialization)
        receipt['native_observed_weapon_slot_entries'] = entries
        from native_observed_physics_disconnect_replacements import install as install_physics_disconnect
        output, entries = install_physics_disconnect(source, output, literal=not args.without_operand_specialization)
        receipt['native_observed_physics_disconnect_entries'] = entries
        from native_tu15_spatial_marker_filter_replacements import install as install_spatial_marker_filter
        output, entries = install_spatial_marker_filter(source, output, literal=not args.without_operand_specialization)
        receipt['native_spatial_marker_filter_entries'] = entries
        from native_tu15_projectile_spin_replacements import install as install_projectile_spin
        output, entries = install_projectile_spin(source, output, literal=not args.without_operand_specialization)
        receipt['native_projectile_spin_entries'] = entries
        from native_tu15_contact_material_groups_replacements import install as install_contact_material_groups
        output, entries = install_contact_material_groups(source, output, literal=not args.without_operand_specialization)
        receipt['native_contact_material_groups_entries'] = entries
        from native_bsp_contact_orientation_blend_replacements import install as install_contact_orientation_blend
        output, entries = install_contact_orientation_blend(source, output, literal=not args.without_operand_specialization)
        receipt['native_contact_orientation_blend_entries'] = entries
        receipt['specialized_sha256'] = digest(output)
    if 'void source_run_shadow_frame_tu15(' in source:
        from native_object_hierarchy_root_replacements import install_sibling
        output, entries = install_sibling(source, output, 'source_run_shadow_frame_tu15',
                                         literal=not args.without_operand_specialization)
        receipt['native_observed_hierarchy_entries'] = entries
        receipt['specialized_sha256'] = digest(output)
    for axis_owner in ('source_run_physics_live_support_tu15', 'source_run_shadow_frame_tu15',
                       'source_run_death_object_phase_bodies_1_1'):
        if f'void {axis_owner}(' in source:
            from native_tu15_dominant_axis_replacements import install as install_axis
            output, entries = install_axis(source, output, axis_owner,
                                           literal=not args.without_operand_specialization)
            receipt['native_dominant_axis_entries'] = entries
            receipt['specialized_sha256'] = digest(output)
    if 'void source_run_physics_live_support_tu15(' in source:
        # Query, predicate and marker owners all authenticate the original
        # public entry. Check its final switch and the four new wrappers as
        # a group before installing the public FP restoration scope.
        import native_seat_candidate_replacements as seats
        if seats.INCLUDE in output:
            output = seats.scope_entry(source, output)
            receipt['native_live_support_fp_scope'] = True
            receipt['specialized_sha256'] = digest(output)
        if args.bind_live_support_native_entries and not args.without_operand_specialization:
            from native_projectile_ray_query_replacements import bind_prepared_primary
            output = bind_prepared_primary(source, output)
            receipt['specialized_sha256'] = digest(output)
    if args.bind_map_world_crt or args.bind_live_support_native_entries:
        # Surface and orientation binders above authenticate the literal
        # decal callers before the shared LiveSupport/map bridges are added.
        from native_frame_decals import install as install_decals
        output, entries = install_decals(source, output)
        receipt.setdefault('native_frame_owners', {}).update(entries)
        receipt['specialized_sha256'] = digest(output)
    if args.bind_live_support_native_entries and not args.without_operand_specialization:
        from native_frame_update_callbacks import install as install_update_callbacks
        output, entries = install_update_callbacks(source, output)
        receipt.setdefault('native_frame_owners', {}).update(entries)
        from native_frame_update_bodies import install as install_update_bodies
        output, entries = install_update_bodies(source, output)
        receipt.setdefault('native_frame_owners', {}).update(entries)
        from native_frame_backwash_live import install as install_backwash_live
        output, entries = install_backwash_live(source, output)
        receipt.setdefault('native_frame_owners', {}).update(entries)
        receipt['specialized_sha256'] = digest(output)
    args.output.parent.mkdir(parents=True, exist_ok=True)
    # A binder update can rerun specialization for many independent units.
    # Keep their compiled objects reusable when their generated bytes agree.
    receipt_path = args.output.with_suffix('.operands.json')
    for path, content in ((args.output, output), (receipt_path, json.dumps(receipt, indent=2) + '\n')):
        if not path.is_file() or path.read_text() != content:
            path.write_text(content)
    print(json.dumps({key: value for key, value in receipt.items() if key != 'bindings'}))


if __name__ == '__main__':
    main()
