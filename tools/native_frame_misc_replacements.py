"""Bind the native TU1.5 frame/gameplay owners of group F
(docs/native_replacement/FRAME_MISC_OWNERS.md).

Each owner is installed only into the build-local specialized copy of its
own unit, and only when the complete canonical body matches its pin (state
type normalized), every direct child body the closure enters is present and
every dispatched child keeps its dispatch route. The verification reference
is the unmodified canonical body with only its child calls routed to the
replay (native_object_tick_detail::replay). A changed body keeps its
translated route.
"""
import hashlib
import importlib.util
from pathlib import Path
import re

DETAIL = 'halo2::native_object_tick_detail'
FIRST_BODY = re.compile(r'^static void run_[0-9a-f]+\(WorldState &s\) \{$', re.M)
DIRECT = re.compile(r'\brun_([0-9a-f]+)\(s\)')
DISPATCH = re.compile(r'\bdispatch\(s,(target|0x[0-9a-f]+u|selected\(0x[0-9a-f]+u,s\.image\)|r\(s\.memory,\([^;]+?\),4\)),0x[0-9a-f]+u,(?:false|true)\)')
REQUIRED = re.compile(r'\bs\.required\(0x[0-9a-f]+u,(0u|0x[0-9a-f]+u),(?:false|true)\)')
# name -> owner record. 'unit' is a line only the owning unit carries;
# 'direct' children must have bodies in the unit, 'dispatched' must not.
OWNERS = {
    '2aa6d0': dict(
        pin='0af2f3072ecef8f34ee94573098ad383fc55613f9d1106573696d57532c91fb5',
        unit='#include "halo2/source_campaign_runtime_tu15.hpp"',
        include='#include "campaign/scripting/native_tu15_script_offset_rebase.hpp"\n',
        bridge='halo2::native_script_offset_rebase_detail::bridge(s,[](auto &v){{{reference}(v);}},'
               '[](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})',
        direct=(), dispatched=('16ea60',)),
    '1306b0': dict(
        pin='09a0ee065558df4dbc6c7faea11296532b0b495142bc2544fff9e0cd884323ce',
        unit='#include "halo2/source_geometry_cache_frame_tu15.hpp"',
        include='#include "physics/runtime/native_tu15_geometry_cache_count.hpp"\n',
        bridge='halo2::native_geometry_cache_count_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    'd7230': dict(
        pin='54490f7355105549c798f207a9c169806c9c020f585b65155bfaefa3f0f635b0',
        unit='#include "halo2/source_model_render_tu15.hpp"',
        include='#include "physics/runtime/native_tu15_attachment_update.hpp"\n',
        bridge=('halo2::native_attachment_update_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})'),
        direct=(), dispatched=()),
    '1eee80': dict(
        pin='7d42f55d4aee93243d593357dbd7c9634f6d5db016c73ce668f37020f655cc52',
        unit='#include "halo2/source_multiplayer_engines_tu15.hpp"',
        include='#include "physics/runtime/native_tu15_engine_player_update.hpp"\n',
        bridge=('halo2::native_engine_player_update_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}},\n'
                '        [](std::uint32_t p,SourcePhysicsContactImage image){{return canonical_branch(p,image);}},\n'
                '        [](auto &v){{run_1efd60(v);}},[](auto &v){{run_1f0670(v);}},[](auto &v){{run_1f1030(v);}})'),
        direct=('1efd60', '1f0670', '1f1030'), dispatched=()),
    '41970': dict(
        pin='f1195d21e27893a26a86fe8b2312296de78385feffe5d2ca467ccef727bf6ef8',
        unit='#include "halo2/source_model_render_tu15.hpp"',
        include='#include "physics/runtime/native_tu15_attachment_schedule.hpp"\n',
        bridge=('halo2::native_attachment_schedule_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})'),
        direct=(), dispatched=()),
    '133a70': dict(
        pin='666f7adec7a376e969303b6258e8f063d91ea9a979bb58d32161d82f0c375b88',
        unit='#include "halo2/source_campaign_environment_tu15.hpp"',
        include='#include "physics/runtime/native_tu15_environment_palette.hpp"\n',
        bridge='halo2::native_environment_palette_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '153ba0': dict(
        pin='42aefdb2ede564565e3d5e7fd3b54a227a98530f6d93f00efea62f6ef2c41a0c',
        unit='#include "halo2/source_combat_action_tu15.hpp"',
        include='#include "physics/runtime/native_tu15_player_action.hpp"\n',
        bridge=('halo2::native_player_action_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](std::uint32_t p,SourcePhysicsContactImage image){{return canonical_branch(p,image);}},\n'
                '        [](auto &v){{run_bd080(v);}},[](auto &v){{run_1540d0(v);}},[](auto &v){{run_153f20(v);}},\n'
                '        [](auto &v){{run_154270(v);}},[](auto &v){{run_1541b0(v);}})'),
        direct=('bd080', '1540d0', '153f20', '154270', '1541b0'), dispatched=()),
    'bd460': dict(
        pin='209045307c9adc8c920b40a6a14f51b5b96f0238142a14a3a2a7a27441c3356e',
        unit='#include "halo2/source_combat_action_tu15.hpp"',
        include='#include "physics/runtime/native_tu15_cluster_objects.hpp"\n',
        bridge='halo2::native_cluster_objects_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '14d200': dict(
        pin='88763e8c68ddd158b34176b63f9b04b805c4956fbce0664dbcdf1619be1a1052',
        unit='#include "halo2/source_combat_action_tu15.hpp"',
        include='#include "physics/runtime/native_tu15_aim_clusters.hpp"\n',
        bridge='halo2::native_aim_clusters_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '1ae2b0': dict(
        pin='d448985e30cf69721b7d13b2d49c73308b02e5cc02d53a18e442b99335076b16',
        unit='#include "halo2/source_combat_action_tu15.hpp"',
        include='#include "physics/runtime/native_tu15_aim_targets.hpp"\n',
        bridge=('halo2::native_aim_targets_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v){{run_1ae500(v);}},[](auto &v){{run_1ae7f0(v);}},[](auto &v){{run_1ae2b0(v);}})'),
        direct=('1ae500', '1ae7f0'), dispatched=()),
    '1ae090': dict(
        pin='044a0bbfb1e6a2fab4e4eeac72a2deca26bca09ece4dcb0a1440b5e668a28f1f',
        unit='#include "halo2/source_combat_action_tu15.hpp"',
        include='#include "physics/runtime/native_tu15_aim_search.hpp"\n',
        bridge=('halo2::native_aim_search_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}},\n'
                '        [](auto &v){{run_14d200(v);}},[](auto &v){{run_bd460(v);}},[](auto &v){{run_16ea60(v);}},\n'
                '        [](auto &v){{run_1ae2b0(v);}})'),
        direct=('14d200', 'bd460', '16ea60', '1ae2b0'), dispatched=('32a660',)),
    '3d7e0': dict(
        pin='b79e7a38c1e0c85a08ae43750bf4ea710d489259c147f3981c69c31b5959cdc5',
        unit='#include "halo2/source_shadow_frame_tu15.hpp"',
        include='#include "rendering/shadows/native_tu15_shadow_fade.hpp"\n',
        bridge=('halo2::native_shadow_fade_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v){{run_30c40(v);}},[](auto &v){{run_4bae0(v);}},[](auto &v){{run_bcfb0(v);}},\n'
                '        [](auto &v){{run_3d7e0(v);}})'),
        direct=('30c40', '4bae0', 'bcfb0'), dispatched=()),
    '16b240': dict(
        pin='891c3d2a1789d449c035411398f7e02747fb936058fce726c4af93d6cd9e037f',
        unit='#include "halo2/source_sandbox_special_tu15.hpp"',
        include='#include "gameplay/objects/native_tu15_node_gather.hpp"\n',
        bridge=('halo2::native_node_gather_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})'),
        direct=(), dispatched=('145560',)),
    '170730': dict(
        pin='fd38dfa15e4bf2d2b962f1f9626c9b0e65a124630aaab94538b5d5e6d82f336c',
        unit='void source_run_physics_live_support_tu15(',
        include='#include "physics/runtime/native_tu15_node_hierarchy.hpp"\n',
        bridge=('halo2::native_node_hierarchy_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v){{run_145560(v);}},[](auto &v){{run_170730(v);}})'),
        direct=('145560',), dispatched=()),
    '1d2f10': dict(
        pin='8615ea67bcdc97e1a3b8645839009ab8f131925e725d1b50013a921c7b229253',
        unit='void source_run_physics_live_support_tu15(',
        include='#include "physics/runtime/native_tu15_partition_insert.hpp"\n',
        bridge=('halo2::native_partition_insert_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v){{run_14d080(v);}},[](auto &v){{run_14d0e0(v);}},[](auto &v){{run_16e6a0(v);}})'),
        direct=('14d080', '14d0e0', '16e6a0'), dispatched=()),
    '157fe0': dict(
        pin='26f8e18d8e91cfa6d85edc5e474d5d4615f4827d6c8f100f50a50a09768dd8e3',
        unit='#include "halo2/source_vehicle_director_tu15.hpp"',
        include='#include "gameplay/vehicles/native_tu15_player_directors.hpp"\n',
        bridge=('halo2::native_player_directors_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}},\n'
                '        [](auto &v){{run_158790(v);}},[](auto &v){{run_171ff0(v);}})'),
        direct=('158790', '171ff0'), dispatched=('1588b0',)),
    'e9530': dict(
        pin='c3a1334f4adf0991372a921f3779a09e5bba192d037bd985d7ab6087b9d5240e',
        unit='void source_run_physics_live_support_tu15(',
        include='#include "physics/runtime/native_tu15_object_flag_bit.hpp"\n',
        bridge='halo2::native_object_flag_bit_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '10e1f0': dict(
        pin='e480741d779be5b0cc80e6d3bd06261a76517d604fe018c43a3519064bb28d01',
        unit='void source_run_physics_live_support_tu15(',
        include='#include "physics/runtime/native_tu15_object_type_callbacks.hpp"\n',
        bridge=('halo2::native_object_type_callbacks_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})'),
        direct=(), dispatched=()),
    '125790': dict(
        pin='377489ca067fe590d1e80fe765a01f2d78b7f47f2a150310f56ad1f940d33e4e',
        unit='void source_run_physics_live_support_tu15(',
        include='#include "physics/runtime/native_tu15_tag_iterator.hpp"\n',
        bridge=('halo2::native_tag_iterator_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})'),
        direct=(), dispatched=('125810',)),
    '1e1390': dict(
        pin='2a48feebe427498c0b51b6c90e6c409f5e97819150ab0d1f734fdbbc4e46a5ed',
        unit='void source_run_physics_live_support_tu15(',
        include='#include "physics/runtime/native_tu15_node_chain.hpp"\n',
        bridge=('halo2::native_node_chain_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}},\n'
                '        [](auto &v){{run_145560(v);}},[](auto &v){{run_122be0(v);}},[](auto &v){{run_170730(v);}})'),
        direct=('145560', '122be0', '170730'), dispatched=('144090',)),
    '116060': dict(
        pin='780f443b578d6e34409281920769ee0522a6c7b73208e3f7bf58c44d14fe36fc',
        unit='void source_run_physics_live_support_tu15(',
        include='#include "physics/runtime/native_tu15_marker_chains.hpp"\n',
        bridge=('halo2::native_marker_chains_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v){{run_1d4140(v);}},[](auto &v){{run_1e5250(v);}},[](auto &v){{run_1e51d0(v);}},\n'
                '        [](auto &v){{run_bad60(v);}},[](auto &v){{run_1e1390(v);}})'),
        direct=('1d4140', '1e5250', '1e51d0', 'bad60', '1e1390'), dispatched=()),
    'aa200': dict(
        pin=('ac5a27dde8fd84104755cece87372afaae57ec1023cc96e62940a3f615369bee',
             '339499051be0fb3e4ca29d26dcd50eba18dd98cb1ac1e176daaf02a958fc561e',
             '19849730e2547cf642c4c4a26b8c460c29b5e04c7053b4575559f62bdfc9d486'),
        unit=('void source_run_physics_live_support_tu15(', '#include "halo2/death_cycle_runtime_tu15.hpp"', '#include "halo2/source_ai_frame_tu15.hpp"'),
        include='#include "physics/runtime/native_tu15_tolerance_checks.hpp"\n',
        bridge='halo2::native_tolerance_checks_detail::bridge_unit_length(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    'aa270': dict(
        pin=('83c7f22c5fd34e8ac336995689a6cfa464b6b5eabd45b88d6a5f01bbcdbd32a8',
             '6218ca4627ac52804907c91f89b8194a883f6a49757ee78414e52ef326e54644',
             '2944ea17d36c98658b8d06b7b488e3fb324bf0b751ce6ee3e2591286adbc9194'),
        unit=('void source_run_physics_live_support_tu15(', '#include "halo2/death_cycle_runtime_tu15.hpp"', '#include "halo2/source_ai_frame_tu15.hpp"'),
        include='#include "physics/runtime/native_tu15_tolerance_checks.hpp"\n',
        bridge='halo2::native_tolerance_checks_detail::bridge_near(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    'b9390': dict(
        pin='50c08ffa11019c8366df7ed02d46781729eac509472631c22940e2d47e2eed1f',
        unit=('#include "halo2/source_scene_device_constructor_tu15.hpp"', '#include "halo2/source_ai_actor_tu15.hpp"',
              '#include "halo2/source_ai_frame_tu15.hpp"'),
        include='#include "gameplay/objects/native_tu15_wake_chain.hpp"\n',
        bridge='halo2::native_wake_chain_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '1751b0': dict(
        pin='e91fd81757594e8c0f12dfb7629c52ccfc86a965820f673849c1d61ea159ddad',
        unit='void source_run_physics_live_support_tu15(',
        include='#include "physics/runtime/native_tu15_world_bounds.hpp"\n',
        bridge='halo2::native_world_bounds_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    'e65a0': dict(
        pin='7eca5c7fce66639bba2446dd6a19f48cea0ae73658f6ebc261f5b65ea7501d77',
        unit='void source_run_physics_live_support_tu15(',
        include='#include "physics/runtime/native_tu15_unit_ready.hpp"\n',
        bridge='halo2::native_unit_ready_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '106230': dict(
        pin='36e640516f991bb5a1a569498604cd1b9a61da9f01ea75549a811e71beb088d4',
        unit='void source_run_physics_live_support_tu15(',
        include='#include "physics/runtime/native_tu15_slot_kinds.hpp"\n',
        bridge='halo2::native_slot_kinds_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '1d9f50': dict(
        pin='55120dc828a790f066e80711e1e792be5138a4b722f80f707e50d5fd5b4c8c65',
        unit='void source_run_physics_live_support_tu15(',
        include='#include "physics/runtime/native_tu15_entry_kind.hpp"\n',
        bridge=('halo2::native_entry_kind_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})'),
        direct=(), dispatched=()),
    '144cb0': dict(
        pin='43be1bacd3fe4ec4203e8822d46ec6c823dd5ac43e1018944b50dd6312728083',
        unit='#include "halo2/source_sandbox_special_tu15.hpp"',
        include='#include "physics/runtime/native_tu15_matrix_reset.hpp"\n',
        bridge=('halo2::native_matrix_reset_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})'),
        direct=(), dispatched=('144910',)),
    'bac30': dict(
        pin=('2f3f45e6ae89be9b6a635862ac04b478c618ebd9116357117ac62276dcf063c5',
             '769a1be935b81c6c9a5c732eb9ef47fe70e39ff08f70f373a0364db6437f8e46'),
        unit=('void source_run_physics_live_support_tu15(', '#include "halo2/source_sandbox_special_tu15.hpp"'),
        include='#include "physics/runtime/native_tu15_node_matrices.hpp"\n',
        bridge='halo2::native_node_matrices_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    'b9460': dict(
        pin='31307b523eef7419b0369ec53a02128fca703a0aef3b44169a11bdb0dab1bae5',
        unit='void source_run_physics_live_support_tu15(',
        include='#include "physics/runtime/native_tu15_object_motion_update.hpp"\n',
        bridge=('halo2::native_object_motion_update_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v){{run_ba7e0(v);}},[](auto &v){{run_b7e50(v);}},\n'
                '        [](auto &v){{run_1cd620(v);}},[](auto &v){{run_ba630(v);}})'),
        direct=('ba7e0', 'b7e50', '1cd620', 'ba630'), dispatched=()),
    '10dfa0': dict(
        pin=('b25e8ca933f98d493b44d25d0c2545aa77b662380387208ec7ba8ef0976ed86b',
             '4c6a257f0a47e476aac532d4e351a58a82d134ff405e161f46a20fb7377db659'),
        unit=('void source_run_physics_live_support_tu15(', '#include "halo2/source_combat_action_tu15.hpp"'),
        include='#include "physics/runtime/native_tu15_object_type_notification.hpp"\n',
        bridge=('halo2::native_object_type_notification_detail::bridge(s,[](auto &v){{{reference}(v);}},'
                '[](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})'),
        direct=(), dispatched=()),
    '10e340': dict(
        pin=('5fd76825a04213d40a5747f42b7a48d1989b5d4c6ae2fbca426ab992f69fa687',
             '409ebc9670b189043b6aa22794850fa6cfd61f4eb85459c7b03e1f8ad00b9f5e'),
        unit=('void source_run_physics_live_support_tu15(', '#include "halo2/death_cycle_runtime_tu15.hpp"'),
        include='#include "physics/runtime/native_tu15_object_type_events.hpp"\n',
        bridge=('halo2::native_object_type_events_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})'),
        direct=(), dispatched=()),
    'be7e0': dict(
        pin='fcf7198485fdacf60891eb2116964e4dfe6d1dda7815e6c393aef352ad936138',
        unit='#include "halo2/source_scene_device_constructor_tu15.hpp"',
        include='#include "gameplay/objects/native_tu15_wake_children.hpp"\n',
        bridge=('halo2::native_wake_children_detail::bridge_children(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v){{run_b9390(v);}},[](auto &v){{run_be7e0(v);}})'),
        direct=('b9390', 'be7e0'), dispatched=()),
    'bda50': dict(
        pin='493f45fa501084317ecc04558b8575321fae1c6a3eaf37e46d1ccc96ab2f8a96',
        unit='#include "halo2/source_scene_device_constructor_tu15.hpp"',
        include='#include "gameplay/objects/native_tu15_wake_tree.hpp"\n',
        bridge=('halo2::native_wake_tree_detail::bridge_wake(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v){{run_bcfb0(v);}},[](auto &v){{run_b9390(v);}},[](auto &v){{run_be7e0(v);}})'),
        direct=('bcfb0', 'b9390', 'be7e0'), dispatched=()),
    '1ce810': dict(
        pin=('6fe05cd089151bf0e6a97caa320133ab6d410af1cd1ebabfc117e3c70d53788b',
             '27ab45fa9e4bdb079bb693f153851980ed72128595604c074d3191547faa800b'),
        unit=('void source_run_physics_live_support_tu15(', '#include "halo2/source_ai_actor_tu15.hpp"'),
        include='#include "gameplay/units/native_tu15_animation_clamp.hpp"\n',
        bridge=('halo2::native_animation_clamp_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v){{run_1e3150(v);}},[](auto &v){{run_1cec60(v);}})'),
        direct=('1e3150', '1cec60'), dispatched=()),
    '145b70': dict(
        pin='943da3f610d98eb99483ff7bbc75b82cccb549447393d016556cc89871ece6aa',
        unit='#include "halo2/death_cycle_runtime_tu15.hpp"',
        include='#include "gameplay/units/native_tu15_rotate_vector.hpp"\n',
        bridge='halo2::native_rotate_vector_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '130d20': dict(
        pin=('82c832bee4f52280d3dd0614e6b39f9aa0d6960a4fa7584be0faf9baebc3705d',
             'cbef59797604698119fbe6eccad4427c47f1e179d9ca48c2eff829f717f3048f',
             'bd6a32e505a5008cf72a19f3c1d28f926e4e384942ca9adf361568124d092d88'),
        unit=('void source_run_physics_live_support_tu15(', '#include "halo2/source_geometry_cache_frame_tu15.hpp"',
              '#include "halo2/source_model_render_tu15.hpp"', '#include "halo2/source_map_world_support_tu15.hpp"',
              '#include "halo2/source_shadow_frame_tu15.hpp"'),
        include='#include "rendering/native_tu15_cache_entry.hpp"\n',
        bridge=(
            'halo2::native_cache_entry_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v){{run_22a790(v);}})',
            'halo2::native_cache_entry_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v){{run_22a790(v);}})',
            ('halo2::native_cache_entry_detail::bridge(s,[](auto &v){{{reference}(v);}},'
             '[](auto &v){{dispatch(v,0x22a790u,0x130d92u,false);}})')),
        direct=(('22a790',), ('22a790',), ()), dispatched=((), (), ('22a790',))),
    'e0500': dict(
        pin='12b9de69ead77b762b4edf39085c5b658effc69bd3b6f2345fec315f31ffd098',
        unit='void source_run_physics_live_support_tu15(',
        include='#include "physics/runtime/native_tu15_unit_motion.hpp"\n',
        bridge='halo2::native_unit_motion_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v){{run_e65a0(v);}})',
        direct=('e65a0',), dispatched=()),
    'c0700': dict(
        pin='f65f4822ab692da003586311beb20460d2e3691059d7df1734d018f4ea5ee420',
        unit='#include "halo2/source_shadow_frame_tu15.hpp"',
        include='#include "rendering/shadows/native_tu15_function_scale.hpp"\n',
        bridge=('halo2::native_function_scale_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})'),
        direct=(), dispatched=('bcb70',)),
    '1eedb0': dict(
        pin='a3349f389585db7785924eddc7548fefdf0bb2ff9c8b50426f29849bd7345f4e',
        unit='void source_run_physics_live_support_tu15(',
        include='#include "gameplay/players/native_tu15_player_input.hpp"\n',
        bridge='halo2::native_player_input_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v){{run_1f0f90(v);}})',
        direct=('1f0f90',), dispatched=()),
    '18bbc0': dict(
        pin='0534df030f946a51ac7503adc6f165948415b0e0c400083862dc7d9b203a80b0',
        unit='#include "halo2/source_effect_particle_frame_tu15.hpp"',
        include='#include "rendering/effects/native_tu15_packed_color.hpp"\n',
        bridge='halo2::native_packed_color_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    'c93d0': dict(
        pin=('7828d60494a0ec1124c4390e8439e683eb2ab7e4e4da56ec52c20beb08594e48',
             '1307428902db3733e2ce55ec8b01cdd423231faa65794784a5ffb945cc8236f7'),
        unit=('void source_run_physics_live_support_tu15(', '#include "halo2/source_ai_frame_tu15.hpp"'),
        include='#include "campaign/ai/native_tu15_state_reset.hpp"\n',
        bridge='halo2::native_state_reset_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    'c92c0': dict(
        pin=('87d76d3778cd774cebb55ebd74f5e8c9c818a6cbf349d7d12b95dd692f7dc0eb',
             '45aac1ad426e46daca4b0563f646a9bc930711db650772222e4ed297726ca376'),
        unit=('void source_run_physics_live_support_tu15(', '#include "halo2/source_ai_frame_tu15.hpp"'),
        include='#include "campaign/ai/native_tu15_state_apply.hpp"\n',
        bridge='halo2::native_state_apply_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '1e1620': dict(
        pin=('53687cf4c618def902e112025560bf799282f511276cc82941ab192e851b6318',
             'd91a892ecd1afbbee69eb5012a1fafcbac281141cd4de5cf14cfddc2f8a30e27'),
        unit=('void source_run_physics_live_support_tu15(', '#include "halo2/source_ai_frame_tu15.hpp"'),
        include='#include "physics/runtime/native_tu15_transition_fraction.hpp"\n',
        # 1E1920 is a direct child in live support and dispatched in the AI
        # frame; both units' dispatch reaches it.
        bridge=('halo2::native_transition_fraction_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}},\n'
                '        [](auto &v){{run_110fc0(v);}})'),
        direct=('110fc0',), dispatched=()),
    '11fa50': dict(
        # The AI frame copy spills through native_single_spill (C1 kept) and
        # stays translated until its own adapter variant exists.
        pin='123f997668a2ba1ffe55d036ede8b7ab13a130935d27e615f2d7a818e6917d2d',
        unit='void source_run_physics_live_support_tu15(',
        include='#include "physics/runtime/native_tu15_perpendicular.hpp"\n',
        bridge='halo2::native_perpendicular_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    'dfd20': dict(
        pin='2d6531560bd6d04cbd59e91d375f8627996941988eba757e2c7afbafab86987f',
        unit='void source_run_physics_live_support_tu15(',
        include='#include "physics/runtime/native_tu15_unit_speed_scale.hpp"\n',
        bridge='halo2::native_unit_speed_scale_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v){{run_2647e0(v);}})',
        direct=('2647e0',), dispatched=()),
    '110fc0': dict(
        pin=('a0816815dc827b371c0aef4cd99a19d455251175d44367806cf07433c9b965b5',
             '9848b0d8d40d710de8a469c08dc4333edd665540c985299b73ff35b899483d55'),
        unit=('void source_run_physics_live_support_tu15(', '#include "halo2/source_ai_frame_tu15.hpp"'),
        include='#include "physics/runtime/native_tu15_smoothstep.hpp"\n',
        bridge='halo2::native_smoothstep_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '1e1920': dict(
        pin='b46b7fc84480f421726bee12d1ebdd484f4a37e582d43246895ea40faa45b410',
        unit='void source_run_physics_live_support_tu15(',
        include='#include "physics/runtime/native_tu15_smootherstep.hpp"\n',
        bridge='halo2::native_smootherstep_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '1a8f10': dict(
        pin='9b1df173f951f6d414cfc437660ca931358888043579cd4128098d3072626329',
        unit='#include "halo2/source_ctf_player_iterator_tu15.hpp"',
        include='#include "physics/runtime/native_tu15_linked_iterator.hpp"\n',
        bridge=('halo2::native_linked_iterator_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})'),
        direct=(), dispatched=('16ea60',)),
    '175300': dict(
        pin='535cc4d3ca9e62a08e377b09b0dd0049f2a53013f20419bc16dbf8aab9563718',
        unit='void source_run_physics_live_support_tu15(',
        include='#include "physics/runtime/native_tu15_placement_check.hpp"\n',
        bridge=('halo2::native_placement_check_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target){{switch(target){{case 0xb1720u:run_b1720(v);return;'
                'case 0x1751b0u:run_1751b0(v);return;case 0xb16c0u:run_b16c0(v);return;'
                'case 0x175280u:run_175280(v);return;case 0x175240u:run_175240(v);return;'
                'default:run_1752c0(v);return;}}}})'),
        direct=('b1720', '1751b0', 'b16c0', '175280', '175240', '1752c0'), dispatched=()),
    '175280': dict(
        pin='6ae7fd7d01cff6e6ddd8c58c7176f25929567d4d3d625444ea1b1740be0e58fd',
        unit='void source_run_physics_live_support_tu15(',
        include='#include "physics/runtime/native_tu15_scalar_range.hpp"\n',
        bridge='halo2::native_scalar_range_detail::bridge<0>(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '175240': dict(
        pin='185edc5329e1662ba3cf2bf52302fcc9e3901b95dae9b3c48d29794822ef29fd',
        unit='void source_run_physics_live_support_tu15(',
        include='#include "physics/runtime/native_tu15_scalar_range.hpp"\n',
        bridge='halo2::native_scalar_range_detail::bridge<1>(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '1752c0': dict(
        pin='435f028fb09e101decd99281066400c1d554146dfc503dcbac4f28a178c381cb',
        unit='void source_run_physics_live_support_tu15(',
        include='#include "physics/runtime/native_tu15_scalar_range.hpp"\n',
        bridge='halo2::native_scalar_range_detail::bridge<2>(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    'b16c0': dict(
        pin='7cf65a4ccab2ed88923b4ba60938e0aea9921120bf93cbb40a32435f0fc9136f',
        unit='void source_run_physics_live_support_tu15(',
        include='#include "physics/runtime/native_tu15_finite_vector.hpp"\n',
        bridge='halo2::native_finite_vector_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '17c5c0': dict(
        # The copies differ only in which children are direct; every unit's
        # dispatch reaches its own bodies, so all four go through it.
        pin=('998d30693c176dc6e89865d848a6dddeda6599c8808203e2aabe0bc1715de4bd',
             '1a3262a5bdf8e734ebb9bade3075fb8ce0c10dc8eece030be0c9a12856502173'),
        unit=('void source_run_physics_live_support_tu15(', '#include "halo2/death_cycle_runtime_tu15.hpp"'),
        include='#include "gameplay/units/native_tu15_effect_activity.hpp"\n',
        bridge=('halo2::native_effect_activity_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})'),
        direct=(), dispatched=()),
    '1ae500': dict(
        pin='fbbdea4de3c83892a32f25d0043ef8df2829dc3511f60d04feaae69bdb470ff5',
        unit='#include "halo2/source_combat_action_tu15.hpp"',
        include='#include "gameplay/units/native_tu15_action_target_check.hpp"\n',
        bridge=('halo2::native_action_target_check_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v){{run_1ae5e0(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})'),
        direct=('1ae5e0',), dispatched=('1e7810',)),
    '212c70': dict(
        pin=('0aafcaf62336f8ac38cc3c078987cfcfeda40b97384ab49897092cd12a8bfcae',
             'e67ecbce587fed74ed5df738faed4a0ded6f5e46a2e6bedb300d16791186a539'),
        unit=('void source_run_physics_live_support_tu15(', '#include "halo2/source_map_world_support_tu15.hpp"'),
        include='#include "rendering/models/native_tu15_object_model_view.hpp"\n',
        bridge=('halo2::native_object_model_view_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})'),
        direct=(), dispatched=('bc190',)),
    '30c40': dict(
        pin='0975141def20874ba72dc0b441b03060edab46b70b048e3caa06d651490bbd15',
        unit='#include "halo2/source_shadow_frame_tu15.hpp"',
        include='#include "rendering/shadows/native_tu15_object_origin.hpp"\n',
        bridge='halo2::native_object_origin_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '11e060': dict(
        pin='f92ef191ead14f90a4e2e3370a17a9a25702022505162718adc9702e4dfc112d',
        unit='void source_run_physics_live_support_tu15(',
        include='#include "physics/runtime/native_tu15_kind_entry.hpp"\n',
        bridge='halo2::native_kind_entry_detail::bridge(s,[](auto &v){{{reference}(v);}},[](std::uint32_t p,auto image){{return canonical_branch(p,image);}})',
        direct=(), dispatched=()),
    'd2330': dict(
        pin='87225c5b1875cd5a01dc1ec3ae13a1306b85fb3767e849b86d104570df6d37b3',
        unit='#include "halo2/source_weapon_hud_tu15.hpp"',
        include='#include "gameplay/weapons/native_tu15_flagged_slot.hpp"\n',
        bridge='halo2::native_flagged_slot_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '105950': dict(
        pin='a48e49e89a7c908df54689755e2d6f556c1883a184494dce134fb75334fffc1f',
        unit='void source_run_physics_live_support_tu15(',
        include='#include "physics/runtime/native_tu15_active_entry.hpp"\n',
        bridge='halo2::native_active_entry_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '10dde0': dict(
        pin='fcb0fb5e188d6c27a0cc3ca9a5217a5dfa8a311a26beca22dbbc24ad1da40698',
        unit='void source_run_physics_live_support_tu15(',
        include='#include "physics/runtime/native_tu15_object_type_query_chain.hpp"\n',
        bridge=('halo2::native_object_type_query_chain_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})'),
        direct=(), dispatched=()),
    '10b0f0': dict(
        pin='590f70aae30b741772af19d6af2071da6eecd1db5195645c3448e7d0cf1a9f35',
        unit='void source_run_physics_live_support_tu15(',
        include='#include "physics/runtime/native_tu15_linked_object_query.hpp"\n',
        bridge='halo2::native_linked_object_query_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v){{run_15c7f0(v);}})',
        direct=('15c7f0',), dispatched=()),
    '1d3f90': dict(
        pin='d605f23ad2ad86e96f7fc75dd6e1a3ad48b073cad3d23325abd2e4b35ce72322',
        unit='#include "halo2/source_sandbox_special_tu15.hpp"',
        include='#include "gameplay/objects/native_tu15_record_iterator_start.hpp"\n',
        bridge=('halo2::native_record_iterator_start_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})'),
        direct=(), dispatched=('1e5250',)),
    '16e290': dict(
        pin='c08d5f41f937bd572c46d98012a69604756530f1646392822d26959cb9c73284',
        unit='void source_run_physics_live_support_tu15(',
        include='#include "physics/runtime/native_tu15_object_state_bits.hpp"\n',
        bridge='halo2::native_object_state_bits_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    'b8d90': dict(
        pin='2601ba08d2da9d6f63661bf6592c50c3644d2fea55a9ee931d93966642c23e48',
        unit='void source_run_physics_live_support_tu15(',
        include='#include "physics/runtime/native_tu15_object_cluster_test.hpp"\n',
        bridge='halo2::native_object_cluster_test_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v){{run_10dde0(v);}})',
        direct=('10dde0',), dispatched=()),
    'bbff0': dict(
        pin=('76ede9135d9fad1df5c86de95e4ef3fa8e66f0596fffbf606d4fe974b11998d3',
             'f2637d214d95b5e494573a577a7dda0a6b4770bc6e269f3483e2a49454517180'),
        unit=('void source_run_physics_live_support_tu15(', '#include "halo2/source_ai_frame_tu15.hpp"'),
        include='#include "physics/runtime/native_tu15_object_axes.hpp"\n',
        bridge='halo2::native_object_axes_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    'caaa0': dict(
        pin='aa54b96f3d51c8d3487953649b82498b23e25f511f7af088ecc70ad6799d0d3b',
        unit='void source_run_physics_live_support_tu15(',
        include='#include "gameplay/units/native_tu15_unit_free.hpp"\n',
        bridge=('halo2::native_unit_free_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v){{run_e9530(v);}},[](auto &v){{run_105950(v);}})'),
        direct=('e9530', '105950'), dispatched=()),
    '14fbc0': dict(
        pin='7d7e36de209174e951d1b756fe23789a44e38787b62731ab2888a926e5714ab7',
        unit='void source_run_physics_live_support_tu15(',
        include='#include "physics/runtime/native_tu15_record_sanity.hpp"\n',
        bridge='halo2::native_record_sanity_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    'ce230': dict(
        pin=('a3ca26ba1d139b7396eaf4ebc4c0af35c0fbafe83ca8fab7fb9f9ab40b292a59',
             'b6a08887cf850315238154e664c5b36b50f33c7723ed093257730745e3e96b89'),
        unit=('void source_run_physics_live_support_tu15(', '#include "halo2/source_ai_frame_tu15.hpp"'),
        include='#include "physics/runtime/native_tu15_slot_handle.hpp"\n',
        bridge='halo2::native_slot_handle_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    'cfb40': dict(
        pin=('01b0b813493d976a38ba3667602a1faa7be116bed32378d1b97468f38a58550b',
             '9b60e5decc0d138e461d2f5286fc783e7bf33bda212f6254bfa08520e49abd31'),
        unit=('void source_run_physics_live_support_tu15(', '#include "halo2/source_ai_actor_tu15.hpp"'),
        include='#include "physics/runtime/native_tu15_both_slots.hpp"\n',
        bridge='halo2::native_both_slots_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '13f620': dict(
        pin='9c531d4ae268cc54c15075b5f5411017aeb964c54b1806a0bbc331a9384c716e',
        unit='#include "halo2/source_sandbox_special_tu15.hpp"',
        include='#include "physics/runtime/native_tu15_game_hold.hpp"\n',
        bridge='halo2::native_game_hold_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '11e780': dict(
        pin='a66f8e4d5711423384ff167b36ece8ff8eb40f71fbbb267ee3b965a810a4bb91',
        unit='void source_run_physics_live_support_tu15(',
        include='#include "physics/runtime/native_tu15_cluster_visible.hpp"\n',
        bridge='halo2::native_cluster_visible_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    'e3310': dict(
        pin=('58096b526ef7eafa7e0a5480a4a9bdd5d310e7710e16501c1f256f7ebaec2b77',
             '0768512f428e2bedade71593108c4a0d15f4d9c8bf58f8c2302f9a2c6a6dc912'),
        unit=('void source_run_physics_live_support_tu15(', '#include "halo2/source_ai_frame_tu15.hpp"'),
        include='#include "physics/runtime/native_tu15_unit_override.hpp"\n',
        bridge='halo2::native_unit_override_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '15dd10': dict(
        pin=('fb54b62b8bf0ccd19f1ca896d43620345e8c959e183aa789f58b806325127789',
             '1722a761e4917e4b2368a29b6953988f301aee54abb6b2bc9d36450f7f43d1d5'),
        unit=('void source_run_physics_live_support_tu15(', '#include "halo2/death_cycle_runtime_tu15.hpp"'),
        include='#include "physics/runtime/native_tu15_session_variant.hpp"\n',
        bridge='halo2::native_session_variant_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    'bc330': dict(
        pin=('7909ea7170d1296c0d55e4e5734c594ec62f1ea31f7c970f4b19eac54694ee83',
             '767ce3a56a34c1d5bd1520256102a4c6ebda04f7a084c036f60709296265ed28'),
        unit=('void source_run_physics_live_support_tu15(', '#include "halo2/source_sandbox_special_tu15.hpp"'),
        include='#include "physics/runtime/native_tu15_root_words.hpp"\n',
        bridge='halo2::native_root_words_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    'bbd50': dict(
        pin='2fe79dc741f6219336d9bb5a907d6565326465c46876dd192800b9c9e3194e8d',
        unit='void source_run_physics_live_support_tu15(',
        include='#include "physics/runtime/native_tu15_root_flag.hpp"\n',
        bridge='halo2::native_root_flag_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '15c7f0': dict(
        pin='689c4391dbaa07282e3926eec6c4b6880c910dabdfdf10df5f08d8648ff970f5',
        unit='void source_run_physics_live_support_tu15(',
        include='#include "physics/runtime/native_tu15_team_query.hpp"\n',
        bridge='halo2::native_team_query_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    'df820': dict(
        pin='2cc672fc0d2b38a16b394f2520bd0ca7633c0657379bf4f59cebf20917b7197c',
        unit='void source_run_physics_live_support_tu15(',
        include='#include "physics/runtime/native_tu15_code_class.hpp"\n',
        bridge='halo2::native_code_class_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '111d10': dict(
        pin=('8359d0de88f39372e9a75670ad01db1e5db8cc6de31acc6fd0f3b666cc859e1a',
             '62bdf94f2c0da1c3114d5a7b895d2e1187d73fd11515c5523b13bf3baaee23f7'),
        unit=('void source_run_physics_live_support_tu15(', '#include "halo2/source_ai_frame_tu15.hpp"'),
        include='#include "gameplay/units/native_tu15_animation_words.hpp"\n',
        bridge='halo2::native_animation_words_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    'c5250': dict(
        pin='a5ab064c3878ea8c6e080dc6b873a597de4e1db6415867dd2152a5d799d4b246',
        unit='void source_run_physics_live_support_tu15(',
        include='#include "physics/runtime/native_tu15_partition_unlink.hpp"\n',
        bridge='halo2::native_partition_unlink_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v){{run_1d30f0(v);}})',
        direct=('1d30f0',), dispatched=()),
    '17c330': dict(
        # The copies differ only in whether BBD10 is direct; every unit's
        # dispatch reaches its own body, so both go through it.
        pin=('26e05176cf8f8ed1fc23461c52ec3885c60634a826fbdaa7871003bfb9e65533',
             '12e73e01bac18b5623d7a1054b58a2c9ce3a6b6a862042c8306154ec84473a91'),
        unit=('void source_run_physics_live_support_tu15(', '#include "halo2/death_cycle_runtime_tu15.hpp"'),
        include='#include "physics/runtime/native_tu15_header_unanswered.hpp"\n',
        bridge=('halo2::native_header_unanswered_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})'),
        direct=(), dispatched=()),
    'c9590': dict(
        pin=('4682619583dcc035991b02f9d46ae1771773c6ec8b721ebdc3aa7be7adad39d1',
             'ed4ec0c6079150e2b1fc5208aa4998cbffe00c7c7d43b8a7be0c2c30e0c41b78'),
        unit=('void source_run_physics_live_support_tu15(', '#include "halo2/source_ai_frame_tu15.hpp"'),
        include='#include "physics/runtime/native_tu15_special_animation.hpp"\n',
        bridge='halo2::native_special_animation_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v){{run_c9550(v);}})',
        direct=('c9550',), dispatched=()),
    '1e5d60': dict(
        pin='c52b4264e4c2ea70b53bf130139a8f09331773face9f7c485c4c207c52ddb83f',
        unit='void source_run_physics_live_support_tu15(',
        include='#include "physics/runtime/native_tu15_entry_refresh.hpp"\n',
        bridge='halo2::native_entry_refresh_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v){{run_126200(v);}})',
        direct=('126200',), dispatched=()),
    'd2b00': dict(
        pin='2f6686677e8fb74ef982291a16d4f562fe929536fa36519f2faf0ea492edb707',
        unit='void source_run_physics_live_support_tu15(',
        include='#include "gameplay/objects/native_tu15_unit_chain.hpp"\n',
        bridge='halo2::native_unit_chain_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '1062a0': dict(
        pin='b74392fccce51f304eed0c001c633a75c38ef1ab6e1326e51baea3a722114a02',
        unit='#include "halo2/source_combat_action_tu15.hpp"',
        include='#include "gameplay/units/native_tu15_entry_kind.hpp"\n',
        bridge='halo2::native_entry_kind_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    'ba910': dict(
        pin='e5610e162d78c000da4b78eff1ec2c2ad18d2d293cd6c904753710f80605b39d',
        unit='void source_run_physics_live_support_tu15(',
        include='#include "gameplay/objects/native_tu15_object_summary.hpp"\n',
        bridge='halo2::native_object_summary_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v){{run_16e290(v);}})',
        direct=('16e290',), dispatched=()),
    '1cd620': dict(
        pin='96c7693313f3ad268c7424de8cdfbc585cdf567b1a8cb5f500b40c679141d62e',
        unit='void source_run_physics_live_support_tu15(',
        include='#include "physics/runtime/native_tu15_cluster_notify.hpp"\n',
        bridge='halo2::native_cluster_notify_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v){{run_1dc270(v);}})',
        direct=('1dc270',), dispatched=()),
    '11e600': dict(
        pin='ae6296f7d151e9be5c1872e99220af43c3652065d7eb742945592d1cca331c9a',
        unit='void source_run_physics_live_support_tu15(',
        include='#include "physics/runtime/native_tu15_point_location.hpp"\n',
        bridge='halo2::native_point_location_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v){{run_14cdb0(v);}})',
        direct=('14cdb0',), dispatched=()),
    '152e00': dict(
        pin='8677baff676d43a3cc0c1856cdaf9423b52f7123154a18130075c0d0ec9ea4d0',
        unit='void source_run_physics_live_support_tu15(',
        include='#include "gameplay/units/native_tu15_player_biped.hpp"\n',
        bridge='halo2::native_player_biped_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v){{run_e65a0(v);}})',
        direct=('e65a0',), dispatched=()),
    '106040': dict(
        pin='0d9ca517f00cd9800816cf81c1d97c491737b7a1a283d9af9217378a654afc40',
        unit='void source_run_physics_live_support_tu15(',
        include='#include "gameplay/objects/native_tu15_inactive_choice.hpp"\n',
        bridge='halo2::native_inactive_choice_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v){{run_105950(v);}})',
        direct=('105950',), dispatched=()),
    '115ff0': dict(
        pin='3f44cddccdbe5b899d2c70114e90c53fb9f67e8ac2727fc55aa49e2f68c84db1',
        unit='void source_run_physics_live_support_tu15(',
        include='#include "gameplay/objects/native_tu15_timer_sweep.hpp"\n',
        bridge='halo2::native_timer_sweep_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v){{run_1e15d0(v);}})',
        direct=('1e15d0',), dispatched=()),
    '1e15d0': dict(
        pin='9dcfc8b473af87a7df592e58efb0792f9f3cb2c9e03cd1cfb3f0389e98a5128c',
        unit='void source_run_physics_live_support_tu15(',
        include='#include "physics/runtime/native_tu15_byte_timer.hpp"\n',
        bridge='halo2::native_byte_timer_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '1cee60': dict(
        pin='9ba9d9c7fd79cb8adf70d0ac6dcb03c0ebe7d1df107b5ae98204dc42ef396eaa',
        unit='void source_run_physics_live_support_tu15(',
        include='#include "physics/runtime/native_tu15_indexed_tag.hpp"\n',
        bridge='halo2::native_indexed_tag_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    'c6e50': dict(
        pin='13bba64b9e60714213c05430df5a57d5e1bc3f745b84742a7e74f881946e9583',
        unit='void source_run_physics_live_support_tu15(',
        include='#include "gameplay/units/native_tu15_uncontrolled_unit.hpp"\n',
        bridge='halo2::native_uncontrolled_unit_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v){{run_c6dd0(v);}})',
        direct=('c6dd0',), dispatched=()),
    '15b470': dict(
        pin=('eea417835ab34ca8f5688520464d0b52b38de9297fd1122bb8cecd3df538c1ee',
             '59cd8a39f514abf8e4718e7f1a13026ac0e6d10f91058901be30530b1185ff03'),
        unit=('void source_run_physics_live_support_tu15(', '#include "halo2/death_cycle_runtime_tu15.hpp"'),
        include='#include "gameplay/units/native_tu15_player_live.hpp"\n',
        bridge='halo2::native_player_live_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v){{run_160570(v);}})',
        direct=('160570',), dispatched=()),
    '1f0f90': dict(
        pin='dbf7948970c5ac3ec8c119950c5028a821c9d334be8ed36ce525906fbe48a28d',
        unit='void source_run_physics_live_support_tu15(',
        include='#include "gameplay/objects/native_tu15_repeat_tracker.hpp"\n',
        bridge='halo2::native_repeat_tracker_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '17e100': dict(
        pin='1aa727b2b95e1fca95c6d9bbe20eee62a208f6c4ed9348d526b796a251bd800c',
        unit='#include "halo2/death_cycle_runtime_tu15.hpp"',
        include='#include "gameplay/units/native_tu15_role_check.hpp"\n',
        bridge='halo2::native_role_check_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '161560': dict(
        pin='dec476a391f37aef8af45489a44fe9a20e95d76a110160dcf8b88561e7380240',
        unit='#include "halo2/source_multiplayer_engines_tu15.hpp"',
        include='#include "gameplay/multiplayer/native_tu15_team_admission.hpp"\n',
        bridge='halo2::native_team_admission_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '1059c0': dict(
        pin='cc7e5513fe3d8f78ad985e551c6af04f72ad6c0d9c798dd78470f43ac5fa33c5',
        unit='void source_run_physics_live_support_tu15(',
        include='#include "gameplay/units/native_tu15_seat_sum.hpp"\n',
        bridge='halo2::native_seat_sum_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v){{run_10b0f0(v);}})',
        direct=('10b0f0',), dispatched=()),
    '172200': dict(
        pin=('afb62d4e3fb88cd5fbe83baa94624458dd5355adb9aa6da92aa813689da9aa1d',
             '58513751545f3b7dc97a599ceba24d417999a27c9507d5fee849c6fd24164e15'),
        unit=('void source_run_physics_live_support_tu15(', '#include "halo2/source_combat_action_tu15.hpp"'),
        include='#include "gameplay/objects/native_tu15_indexed_record.hpp"\n',
        bridge='halo2::native_indexed_record_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    'bcf70': dict(
        pin=('1879504173b3055505cf6c831c73d8a2d628f70a1ce803c91a816fe66166f47a',
             'd0f2953f417e69821d45a56b7294f2088ee56aa9c3088cdf2f4c2a945231b801',
             'd0f2953f417e69821d45a56b7294f2088ee56aa9c3088cdf2f4c2a945231b801'),
        unit=('void source_run_physics_live_support_tu15(', '#include "halo2/source_ai_frame_tu15.hpp"', '#include "halo2/source_sandbox_special_tu15.hpp"'),
        include='#include "gameplay/objects/native_tu15_attachment_root.hpp"\n',
        bridge='halo2::native_attachment_root_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '111f00': dict(
        pin='67e45fdfbe26edf57ed708d5fee8f875d03ee7be59896b2c4d20bbd6cab189eb',
        unit='void source_run_physics_live_support_tu15(',
        include='#include "gameplay/objects/native_tu15_ready_slot.hpp"\n',
        bridge='halo2::native_ready_slot_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '144210': dict(
        pin='82ea961f596d1da33e1eca50bb4c78bb78f28b2182736e7800e8d96ba8b08eb5',
        unit='void source_run_physics_live_support_tu15(',
        include='#include "gameplay/objects/native_tu15_orientation_frame.hpp"\n',
        bridge='halo2::native_orientation_frame_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '1452f0': dict(
        pin='8f5f42cb10f2214bf032e28792350efa470befe467ec765a5f0fba654097bcc5',
        unit='void source_run_physics_live_support_tu15(',
        include='#include "gameplay/objects/native_tu15_frame_projection.hpp"\n',
        bridge='halo2::native_frame_projection_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    'ba7e0': dict(
        pin='41693fa487fb730c562cdcc3bd38af1a6f1f6818a4d786524e7188b8fc54276e',
        unit='void source_run_physics_live_support_tu15(',
        include='#include "physics/runtime/native_tu15_object_disconnect.hpp"\n',
        bridge='halo2::native_object_disconnect_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v){{run_c0f60(v);}},[](auto &v){{run_1d30f0(v);}})',
        direct=('c0f60', '1d30f0'), dispatched=()),
    'b92c0': dict(
        # The copies differ only in whether 1CC3F0 is direct; every unit's
        # dispatch reaches its own body, so both go through it.
        pin=('85ffc6c7e4d05b74abff39cfbe4cbb72ef849d76789f5f28f7fd9e6769812292',
             'ff92361a9ef9d737db7ca88a95a66a6d6a791f6249f52d2242489a740e168f1d'),
        unit=('void source_run_physics_live_support_tu15(', '#include "halo2/source_ai_frame_tu15.hpp"'),
        include='#include "physics/runtime/native_tu15_object_activate.hpp"\n',
        bridge=('halo2::native_object_activate_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})'),
        direct=(), dispatched=()),
    'd3a80': dict(
        pin='afa11228691a8b4ccbb7de6d306eec0ce6d03b763f57f1afc0003253856fe0a7',
        unit='void source_run_physics_live_support_tu15(',
        include='#include "gameplay/units/native_tu15_seat_pair.hpp"\n',
        bridge='halo2::native_seat_pair_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v){{run_106710(v);}},[](auto &v){{run_e8e10(v);}})',
        direct=('106710', 'e8e10'), dispatched=()),
    '31edf0': dict(
        pin='41fd447a1f142a873656c7e1b649c9ba96cbd65e6e147c73eb8d535c487e6792',
        unit='void source_run_physics_live_support_tu15(',
        include='#include "physics/runtime/native_tu15_six.hpp"\n',
        bridge='halo2::native_six_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '33210c': dict(
        pin=('a42a346234b0c3a4de5a9fe9be82642f6428bcf8d59033c0950b9a7f816536bd',
             'c883243c93bd40c17a0c1f1f1e0ac54e4fc042f2acf2e6bdea14d87bd5c3ef36'),
        unit=('void source_run_physics_live_support_tu15(', '#include "halo2/source_ai_frame_tu15.hpp"'),
        include='#include "physics/runtime/native_tu15_double_exponent.hpp"\n',
        bridge='halo2::native_double_exponent_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '161530': dict(
        pin=('b256d62c3c2e01fdf6d55973a79bd301dedc20ffb7cd63d586dfb809b93cab19',
             '9db0633dc6f47a7d7e437def67cc58ec6030bdad4bd12d3866d4563475b5435e'),
        unit=('void source_run_physics_live_support_tu15(', '#include "halo2/source_sandbox_special_tu15.hpp"'),
        include='#include "physics/runtime/native_tu15_variant_option.hpp"\n',
        bridge='halo2::native_variant_option_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '1d4140': dict(
        pin='1789d3ac96a71a02a9aae9c8384d2643e9db99b92e93e120a351005b2accaab9',
        unit='void source_run_physics_live_support_tu15(',
        include='#include "physics/runtime/native_tu15_definition_word.hpp"\n',
        bridge='halo2::native_definition_word_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '116480': dict(
        pin=('a44c3cdadbe923066f730fee641d4c13ab19136f4fbed6fb8fa8c8416f795eda',
             '672f7fb6b9d8133d6fcb17e6a75ee10bf9c067341b6224abf5e4445f033b2cab'),
        unit=('void source_run_physics_live_support_tu15(', '#include "halo2/source_ai_frame_tu15.hpp"'),
        include='#include "physics/runtime/native_tu15_block_ready.hpp"\n',
        bridge='halo2::native_block_ready_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    'e32c0': dict(
        pin='815b361c93f7a32048c906a4ae2836ddb7d8da88462149505c23f1d5baaaf205',
        unit='void source_run_physics_live_support_tu15(',
        include='#include "physics/runtime/native_tu15_tick_seconds.hpp"\n',
        bridge='halo2::native_tick_seconds_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    'cb440': dict(
        pin='60aace1f5316be44509d535233ecce42fa0743265296fe17e9aef1ac6652dcee',
        unit='void source_run_physics_live_support_tu15(',
        include='#include "gameplay/objects/native_tu15_child_unit.hpp"\n',
        bridge='halo2::native_child_unit_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '140ec0': dict(
        pin='7f5a4ae2911cb95b59ebdfb8cd4381360d6259fc94859981bc95493e98f6515d',
        unit='void source_run_physics_live_support_tu15(',
        include='#include "physics/runtime/native_tu15_bit_union.hpp"\n',
        bridge='halo2::native_bit_union_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '105fd0': dict(
        pin='2587a5396cfe9303bbf7ace858648284778f81eda5b8a5e249701acfb66bdc69',
        unit='void source_run_physics_live_support_tu15(',
        include='#include "gameplay/units/native_tu15_charge_gate.hpp"\n',
        bridge='halo2::native_charge_gate_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    'c8c20': dict(
        pin='d968de36a016709216ba58c28e8bf1bde6599da2bcb19d7c5f4cbc5f7acdc24c',
        unit='void source_run_physics_live_support_tu15(',
        include='#include "gameplay/units/native_tu15_unit_countdowns.hpp"\n',
        bridge=('halo2::native_unit_countdowns_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v){{run_1d1f30(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})'),
        direct=('1d1f30',), dispatched=('d2500',)),
    '113c70': dict(
        pin='490b7f70e7debb59ee499a37a48d17adb00547b5dfd67872c4f650fdb4eb98e6',
        unit='void source_run_physics_live_support_tu15(',
        include='#include "gameplay/units/native_tu15_animation_mask.hpp"\n',
        bridge='halo2::native_animation_mask_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v){{run_1e3150(v);}})',
        direct=('1e3150',), dispatched=()),
    '1e5160': dict(
        pin='9fadad726e9f037fe5dafd69dba56086082929489d765216e89d18d458222115',
        unit='void source_run_physics_live_support_tu15(',
        include='#include "physics/runtime/native_tu15_record_cursor.hpp"\n',
        bridge='halo2::native_record_cursor_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v){{run_1e5c80(v);}})',
        direct=('1e5c80',), dispatched=()),
    '1e5a70': dict(
        pin=('377e6f1753ac5e855f976450d6a0a22ae9bcfac74693954afcfaa4124d2ca3af',
             '993340532fcf94fa1c57a9063af889f2da274e95706e86c0d7090f791491794f'),
        unit=('void source_run_physics_live_support_tu15(', '#include "halo2/source_ai_frame_tu15.hpp"'),
        include='#include "gameplay/units/native_tu15_animation_entry.hpp"\n',
        bridge='halo2::native_animation_entry_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v){{run_1262f0(v);}})',
        direct=('1262f0',), dispatched=()),
    '1e5df0': dict(
        pin=('97c5bb44b63c2d89b65432084170931403103676fe735fefc8f828bc64fcec54',
             '714edabb0c09173628fb4c416c6978e76c79779a17d043e4def037f2f9fa1670'),
        unit=('void source_run_physics_live_support_tu15(', '#include "halo2/source_ai_frame_tu15.hpp"'),
        include='#include "gameplay/units/native_tu15_animation_record.hpp"\n',
        bridge='halo2::native_animation_record_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v){{run_1e3150(v);}},[](auto &v){{run_1e5a70(v);}})',
        direct=('1e3150', '1e5a70'), dispatched=()),
    '1cf070': dict(
        pin='bd66187df0ea4de9713330243d5b09139257e8fbfbfc303643a2033343ada6dd',
        unit='void source_run_physics_live_support_tu15(',
        include='#include "gameplay/units/native_tu15_reference_pose.hpp"\n',
        bridge='halo2::native_reference_pose_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v){{run_1e5df0(v);}},[](auto &v){{run_212d40(v);}})',
        direct=('1e5df0', '212d40'), dispatched=()),
    '1cefb0': dict(
        pin='05b649561cb8c47222f5794b766678ad958beec0f3ed05b38299bd9f685f1a3a',
        unit='void source_run_physics_live_support_tu15(',
        include='#include "gameplay/units/native_tu15_scaled_pose.hpp"\n',
        bridge='halo2::native_scaled_pose_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v){{run_1cf070(v);}})',
        direct=('1cf070',), dispatched=()),
    '1d4e50': dict(
        pin=('319ddb80da2abe94071070b0cfed954fe59f292afb5a73359eb7205a720abcbc',
             '8e7ae73575019ca4c9d4b318211f8b61f2fffa9ac183fa2b8dff4a59147f6665'),
        unit=('void source_run_physics_live_support_tu15(', '#include "halo2/source_ai_actor_tu15.hpp"'),
        include='#include "gameplay/units/native_tu15_channel_reset.hpp"\n',
        bridge='halo2::native_channel_reset_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '1fa110': dict(
        pin='18712fbd3cda8d9c9e0d808e22e39e5ca1647473f1dc66860c47de5e54f6d5a9',
        unit='void source_run_physics_live_support_tu15(',
        include='#include "gameplay/objects/native_tu15_root_notice.hpp"\n',
        bridge=('halo2::native_root_notice_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})'),
        direct=(), dispatched=('184ec0',)),
    'bbf20': dict(
        pin='72daf87fee0ab25317a71a2da61ef1c70fb55a8a3bc7f271512679b676fbec03',
        unit='void source_run_physics_live_support_tu15(',
        include='#include "gameplay/objects/native_tu15_root_point.hpp"\n',
        bridge='halo2::native_root_point_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v){{run_bbe00(v);}})',
        direct=('bbe00',), dispatched=()),
    '1e5f20': dict(
        pin=('bf56b0fb46a44121f087792ce78cbd1c8942c67fda35123cd0e182db9172ed44',
             '5693ecd513e7dc8470039a33cbec94eae958a15f2fdddb564e5ccdaaf3b2f768',
             '5693ecd513e7dc8470039a33cbec94eae958a15f2fdddb564e5ccdaaf3b2f768'),
        unit=('void source_run_physics_live_support_tu15(', '#include "halo2/source_ai_frame_tu15.hpp"', '#include "halo2/source_ai_actor_tu15.hpp"'),
        include='#include "gameplay/units/native_tu15_animation_fallbacks.hpp"\n',
        bridge='halo2::native_animation_fallbacks_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v){{run_1e5e40(v);}})',
        direct=('1e5e40',), dispatched=()),
    '102910': dict(
        pin='a65189968721ef4aa5c4cf75c076397c783feb24cd60495ff32fabdd15e97cdb',
        unit='void source_run_physics_live_support_tu15(',
        include='#include "gameplay/objects/native_tu15_flagged_objects.hpp"\n',
        bridge=('halo2::native_flagged_objects_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})'),
        direct=(), dispatched=('bcee0', '102980')),
    '1e7810': dict(
        # The copies differ only in whether 160A60 is direct; every unit's
        # dispatch reaches its own body, so both go through it.
        pin=('618c712c0b5a231291006b32807c43723215fbe7cff066eedb4d9b0f65c14022',
             '8186ea1b82b04bea0f9bb27e18e715160d7d6229413c6c2be65afc3e3ad32156'),
        unit=('void source_run_physics_live_support_tu15(', '#include "halo2/source_ai_frame_tu15.hpp"'),
        include='#include "gameplay/multiplayer/native_tu15_team_hostility.hpp"\n',
        bridge=('halo2::native_team_hostility_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v){{run_c1e90(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})'),
        direct=('c1e90',), dispatched=()),
    '212d40': dict(
        pin='e14eb5551d1e5c07903692e4dda5ed0d0bdce7eaff43de376044fd0191abb398',
        unit='void source_run_physics_live_support_tu15(',
        include='#include "gameplay/units/native_tu15_pose_sample.hpp"\n',
        bridge='halo2::native_pose_sample_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '1e5e40': dict(
        pin=('cfd2b65d71d7453db5bc848d86428a0fecedc5e6a31d92ac07121ab834a1164a',
             '9c7a75bdf06ae6bb42006360018e478b0b6e0d4ffb33f89bd8b79ba790dfb59d'),
        unit=('void source_run_physics_live_support_tu15(', '#include "halo2/source_ai_frame_tu15.hpp"', '#include "halo2/source_ai_actor_tu15.hpp"'),
        include='#include "gameplay/units/native_tu15_animation_select.hpp"\n',
        bridge=('halo2::native_animation_select_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v){{run_1e5810(v);}},\n'
                '        [](auto &v){{run_126200(v);}})'),
        direct=('1e5810', '126200'), dispatched=()),
    '1521b0': dict(
        pin='437da0b1ba64a42e5af09ff419ac3558c359af3d3d1d54e06c6a3248aef91e4a',
        unit='void source_run_physics_live_support_tu15(',
        include='#include "gameplay/players/native_tu15_input_edges.hpp"\n',
        bridge='halo2::native_input_edges_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '152d60': dict(
        pin='ca9a7fb49060d90535adf45eddce8977189de8431105593f8091c7ae3d798d77',
        unit='void source_run_physics_live_support_tu15(',
        include='#include "gameplay/units/native_tu15_flat_axes.hpp"\n',
        bridge='halo2::native_flat_axes_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v){{run_30bd0(v);}})',
        direct=('30bd0',), dispatched=()),
    '2a0100': dict(
        # The live support copy passes the second key through the MCC class
        # symbol scope; the AI copies pass it as it is: a bridge per pin.
        pin=('870c47a6ae03315785475869234f7523495c1294c09755a2c015422fce5e203f',
             'c4c09d913c3630c0da22e58c5bcc9ce8e71c183fa503fb7bd8468bec0600b761'),
        unit=('void source_run_physics_live_support_tu15(', '#include "halo2/source_ai_frame_tu15.hpp"', '#include "halo2/source_ai_actor_tu15.hpp"'),
        include='#include "gameplay/units/native_tu15_animation_wildcard.hpp"\n',
        bridge=('halo2::native_animation_wildcard_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v){{run_1e5810(v);}},\n'
                '        [](auto &v,std::uint32_t key){{return source_weapon_animation_scoped_class_symbol_tu15(v.memory,key);}})',
                'halo2::native_animation_wildcard_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v){{run_1e5810(v);}},\n'
                '        [](auto &,std::uint32_t key){{return key;}})'),
        direct=('1e5810',), dispatched=()),
    'c8cf0': dict(
        pin='98623f0785386cd4527875f6c40d5dc1901c51eae3ee1e367f585dae9362afae',
        unit='void source_run_physics_live_support_tu15(',
        include='#include "gameplay/units/native_tu15_unit_camouflage.hpp"\n',
        bridge=('halo2::native_unit_camouflage_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v){{run_c1e90(v);}},\n'
                '        [](auto &v){{run_b7e50(v);}})'),
        direct=('c1e90', 'b7e50'), dispatched=()),
    '2db80': dict(
        pin='8afe9c3b701e70ce45d51a21f1a4efbcb5815669c5a681bf28234c239fec9084',
        unit='#include "halo2/source_lens_flare_tu15.hpp"',
        include='#include "rendering/effects/native_tu15_lens_request.hpp"\n',
        bridge=('halo2::native_lens_request_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v){{run_2e210(v);}},\n'
                '        [](auto &v){{run_20990(v);}},[](auto &v){{run_20b20(v);}})'),
        direct=('2e210', '20990', '20b20'), dispatched=()),
    '1be90': dict(
        pin='55e7ab34f13bd70478187a1efb334b92b3363bfa42887995bbecfa0abf3cb58d',
        unit='#include "halo2/source_shadow_frame_tu15.hpp"',
        include='#include "rendering/shadows/native_tu15_pixel_scales.hpp"\n',
        bridge='halo2::native_pixel_scales_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '1d3930': dict(
        pin='1682c9ad3a96f4a5d5f90fe3805f94f73ad3552035cd150441df609e26af36c7',
        unit='void source_run_physics_live_support_tu15(',
        include='#include "gameplay/objects/native_tu15_model_switch.hpp"\n',
        bridge='halo2::native_model_switch_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '1dc610': dict(
        pin='da2febaa31648447262e43b108d6287a49b7e8dcc1077dc67e06a5f7249b714c',
        unit='void source_run_physics_live_support_tu15(',
        include='#include "gameplay/objects/native_tu15_record_frame.hpp"\n',
        bridge=('halo2::native_record_frame_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}},[](auto &v){{run_1dc680(v);}})'),
        direct=('1dc680',), dispatched=('1d8b90', 'bc190')),
    'bc190': dict(
        pin='66413ec08faaa324709843f6cf45272eb7be2fb78c400ead310fb1662f1be3fc',
        unit='#include "halo2/source_scene_device_constructor_tu15.hpp"',
        include='#include "gameplay/objects/native_tu15_object_frame.hpp"\n',
        bridge='halo2::native_object_frame_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v){{run_144bf0(v);}},[](auto &v){{run_145560(v);}})',
        direct=('144bf0', '145560'), dispatched=()),
    '10c5d0': dict(
        # 10C5D0 marks each child by calling itself: the child enters this
        # bridge again.
        pin='37a62ec4d1b7a19cc9c9a54aabb82c19273dcef7707b3ee10b1030e898a9bf1a',
        unit='#include "halo2/source_scene_device_constructor_tu15.hpp"',
        include='#include "gameplay/objects/native_tu15_device_tree.hpp"\n',
        bridge='halo2::native_device_tree_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v){{run_b9390(v);}},[](auto &v){{run_10c5d0(v);}})',
        direct=('b9390', '10c5d0'), dispatched=()),
    'dfe30': dict(
        pin='082f5f6fd0777bc932476261f6479abbebcd00dc2b2e9b49bc4b4433a2c48b77',
        unit='void source_run_physics_live_support_tu15(',
        include='#include "gameplay/objects/native_tu15_object_rate.hpp"\n',
        bridge=('halo2::native_object_rate_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v){{run_dfd20(v);}},\n'
                '        [](auto &v){{run_e65a0(v);}},[](auto &v){{run_e3310(v);}})'),
        direct=('dfd20', 'e65a0', 'e3310'), dispatched=()),
    '189f20': dict(
        pin='1501c42828c41975974ea13e5ae7b3576b4147e81e26d37719dc4cacc2cd57b3',
        unit='#include "halo2/source_vehicle_director_tu15.hpp"',
        include='#include "gameplay/vehicles/native_tu15_director_value.hpp"\n',
        bridge='halo2::native_director_value_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v){{run_cad60(v);}})',
        direct=('cad60',), dispatched=()),
    '158450': dict(
        pin='419d343ba0ef3a6043bdf24dcd62f61b7d4948f550ad1494db1f5170e019c447',
        unit='#include "halo2/source_vehicle_director_tu15.hpp"',
        include='#include "gameplay/vehicles/native_tu15_seat_camera_mode.hpp"\n',
        bridge=('halo2::native_seat_camera_mode_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}},[](auto &v){{run_158900(v);}})'),
        direct=('158900',), dispatched=('158340',)),
    '1e5a50': dict(
        pin='920f14d54c49a44f110c73fe63e1a5799f6ffd4ff8d0ef03f20e5d30e3cab77a',
        unit='#include "halo2/source_sandbox_special_tu15.hpp"',
        include='#include "gameplay/native_tu15_reference_clear.hpp"\n',
        bridge='halo2::native_small_queries_detail::reference_clear::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '335b0': dict(
        pin='be384e382f61f971b0c059a674360a720c4b1f6d662e80d902acda820b523e96',
        unit='#include "halo2/source_shadow_frame_tu15.hpp"',
        include='#include "gameplay/native_tu15_shadow_option.hpp"\n',
        bridge='halo2::native_small_queries_detail::shadow_option::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '150990': dict(
        pin='9e314bd5a0b0b907d9572729e736f4cb0331572f570a8b3ed18e331e7eb72ab2',
        unit=('#include "halo2/source_combat_action_tu15.hpp"', '#include "halo2/source_sandbox_special_tu15.hpp"'),
        include='#include "gameplay/native_tu15_seat_player.hpp"\n',
        bridge='halo2::native_small_queries_detail::seat_player::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '25bc70': dict(
        pin='3b96199ca10f5c7226d3005114d03914ddf49fa7e66a3843c4756631893e7320',
        unit='#include "halo2/source_multiplayer_engines_tu15.hpp"',
        include='#include "gameplay/native_tu15_word_change.hpp"\n',
        bridge='halo2::native_small_queries_detail::word_change::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '226b0': dict(
        pin='e1dcf87a833a6927e995734ee0e28b06a351b1a4ef06f669af6fdf1919c29e2c',
        unit='#include "halo2/source_shadow_frame_tu15.hpp"',
        include='#include "gameplay/native_tu15_cluster_match.hpp"\n',
        bridge='halo2::native_small_queries_detail::cluster_match::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '25bcc0': dict(
        pin='2c8cbc477d1ca0e5dcff412588694fd7250dfd51cbbf050c62fb1d9f4d582463',
        unit='#include "halo2/source_multiplayer_engines_tu15.hpp"',
        include='#include "gameplay/multiplayer/native_tu15_option_flag.hpp"\n',
        bridge='halo2::native_engine_queries_detail::option_flag::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '18a240': dict(
        pin='735786bcb7c4a1d8981fadae8bf4dcce9074711016942cf95cca8b3a4768fc61',
        unit='#include "halo2/source_multiplayer_engines_tu15.hpp"',
        include='#include "gameplay/multiplayer/native_tu15_director_player.hpp"\n',
        bridge='halo2::native_engine_queries_detail::director_player::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    'd2b60': dict(
        pin='3d61eeb53bc779ec3ca7a8cea08d7eaaef17a7f32fe508de0556c9c08ee72b47',
        unit='void source_run_physics_live_support_tu15(',
        include='#include "gameplay/objects/native_tu15_carrier.hpp"\n',
        bridge='halo2::native_carrier_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '171ff0': dict(
        pin='851932a5c40fe91ef25d3438f7b0629e740b4fceb2b285c5fe63308eb717078b',
        unit='#include "halo2/source_vehicle_director_tu15.hpp"',
        include='#include "gameplay/vehicles/native_tu15_director_bind.hpp"\n',
        bridge=('halo2::native_director_bind_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})'),
        direct=(), dispatched=('175380',)),
    '20700': dict(
        pin='6e63157eafd10e603bdc847bfc7d894bb73cbe2bdb1771eafe3f456faa79cdb3',
        unit='#include "halo2/source_lens_flare_tu15.hpp"',
        include='#include "rendering/effects/native_tu15_lens_broadcast.hpp"\n',
        bridge='halo2::native_lens_broadcast_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v){{run_20e30(v);}})',
        direct=('20e30',), dispatched=()),
    '1d9f10': dict(
        pin=('b37f49303b44733a0884706cd83a3821e072a3b9a39729e9c2e7e1fe3a0de3ae',
             '22f5bc0de7965469f682b27792902ee041e5e04ec6ffdb033a964dbbc47073d6'),
        unit=('#include "halo2/death_cycle_runtime_tu15.hpp"', 'void source_run_physics_live_support_tu15('),
        include='#include "gameplay/objects/native_tu15_item_notice.hpp"\n',
        bridge=('halo2::native_item_notice_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})'),
        direct=(), dispatched=('315cb0',)),
    '43980': dict(
        pin='cd2b3969fb50643b926ee5f8281e8a80a355da1751f1b0c903e5fa252060bc1c',
        unit='#include "halo2/source_combat_action_tu15.hpp"',
        include='#include "gameplay/native_tu15_stamp_advance.hpp"\n',
        bridge='halo2::native_stamps_detail::stamp_advance::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v){{run_13fd10(v);}},[](auto &v){{run_12f040(v);}})',
        direct=('13fd10', '12f040'), dispatched=()),
    '12f0c0': dict(
        pin='77cbd3e259341a653878ecf66906d9de61583ed49be4de0bd254604c6039960e',
        unit='#include "halo2/source_combat_action_tu15.hpp"',
        include='#include "gameplay/native_tu15_stamp_framed.hpp"\n',
        bridge='halo2::native_stamps_detail::stamp_framed::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v){{run_13fd10(v);}},[](auto &v){{run_12f040(v);}})',
        direct=('13fd10', '12f040'), dispatched=()),
    '118760': dict(
        pin='e853978f61380184a7f69e80f15f2919af7418d190f25331ea39eb10c818f411',
        unit='#include "halo2/death_cycle_runtime_tu15.hpp"',
        include='#include "gameplay/native_tu15_datum_visit.hpp"\n',
        bridge=('halo2::native_datum_visit_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})'),
        direct=(), dispatched=('47860',)),
    '1d6430': dict(
        pin=('36394fa3a4ccec292a5daa358c29b71ed00c5953f823ed3b1dd4bb4323d9899b',
             '3107410cea43f88185721fe20d797696ff4326f450b5ffe79333a1ce077fa721'),
        unit=('void source_run_physics_live_support_tu15(', '#include "halo2/source_ai_frame_tu15.hpp"', '#include "halo2/source_ai_actor_tu15.hpp"'),
        include='#include "gameplay/units/native_tu15_tagged_play.hpp"\n',
        bridge='halo2::native_tagged_play_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v){{run_1d45a0(v);}},[](auto &v){{run_1e5fb0(v);}})',
        direct=('1d45a0', '1e5fb0'), dispatched=()),
    '304c50': dict(
        pin='a415fcedc34ca039bbe2b3ae0e4c11435c6bb9ea92dd170c601f75cfd38aeae1',
        unit='void source_run_physics_live_support_tu15(',
        include='#include "physics/runtime/native_tu15_record_view.hpp"\n',
        bridge='halo2::native_record_view_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v){{run_2f4990(v);}})',
        direct=('2f4990',), dispatched=()),
    '1f33c0': dict(
        pin='e14dd1d8e428881c36fc1b8bef4483142fca7f5e344b0d849d4036cc0d677f30',
        unit='void source_run_physics_live_support_tu15(',
        include='#include "physics/runtime/native_tu15_page_scan.hpp"\n',
        bridge=('halo2::native_page_scan_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})'),
        direct=(), dispatched=('1f3460',)),
    '1582f0': dict(
        pin='f0a89badaf50ddb7b232c9ab388fb8223dff05bbaf29b2b866d5130da95a7645',
        unit='#include "halo2/source_combat_action_tu15.hpp"',
        include='#include "gameplay/units/native_tu15_mode_action.hpp"\n',
        bridge=('halo2::native_mode_action_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}},[](auto &v){{run_244f80(v);}},[](auto &v){{run_245d10(v);}})'),
        direct=('244f80', '245d10'), dispatched=('158340',)),
    '243510': dict(
        pin='ba39070d97a615ecfc65e23ea425208d607cac34070873190ede76fcbcd2ba12',
        unit=('#include "halo2/pstencil/native_light_portal_tu15.hpp"', 'void source_run_physics_live_support_tu15('),
        include='#include "physics/runtime/native_tu15_polygon_inside.hpp"\n',
        bridge='halo2::native_polygon_inside_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    'c5170': dict(
        pin='21627799c852cc060faa7978e11325c172b4163c4bb18ff6614a2b25c2e9a93e',
        unit='#include "halo2/pstencil/native_light_portal_tu15.hpp"',
        include='#include "pstencil/native_tu15_light_admits.hpp"\n',
        bridge='halo2::native_light_admits_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '31500': dict(
        pin='08205d954289c735534fbc698e4949256bfcf5a22bee47d930117fd8d9bfacf0',
        unit='#include "halo2/pstencil/native_light_portal_tu15.hpp"',
        include='#include "pstencil/native_tu15_light_gate.hpp"\n',
        bridge=('halo2::native_light_gate_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})'),
        direct=(), dispatched=('3e9b0',)),
    '10db40': dict(
        # The hook functions are reached through the unit's dispatch by address.
        pin='8455549202b0626dee1a1a73cd758800557d0c6bde04565630335a3d90d14844',
        unit='void source_run_physics_live_support_tu15(',
        include='#include "gameplay/objects/native_tu15_type_hooks.hpp"\n',
        bridge=('halo2::native_type_hooks_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})'),
        direct=(), dispatched=()),
    '16e7f0': dict(
        # 16E860 is direct in the UI copy and through the dispatch in the
        # campaign copy: a bridge per pin.
        pin=('4a273827b185f2e3b9b68eef72bd1ea466c536f6e383c6081740a179c3783414',
             'e4e98921734bb94a31a2bfe32e70e7610234d9aa572bcd10ffe8058d68b62972'),
        unit=('#include "halo2/source_ui_script_startup_tu15.hpp"', '#include "halo2/source_campaign_runtime_tu15.hpp"'),
        include='#include "gameplay/native_tu15_datum_claim.hpp"\n',
        bridge=('halo2::native_datum_claim_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v){{run_16e860(v);}})',
                'halo2::native_datum_claim_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v){{dispatch(v,0x16e860u,0x16e83au,false);}})'),
        direct=(), dispatched=()),
    '2e3250': dict(
        # The allocator's functions are reached through the unit's dispatch by address.
        pin='776370c7b81df39130c8d0d8595682fddeea1a2426bb7f544bc2a89d5c431a42',
        unit='#include "halo2/source_scene_device_constructor_tu15.hpp"',
        include='#include "rendering/renderer/native_tu15_array_grow.hpp"\n',
        bridge=('halo2::native_array_grow_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}},[](auto &v){{run_2e2e30(v);}})'),
        direct=('2e2e30',), dispatched=()),
    '2e9750': dict(
        pin=('4250c2c455eda136af2335ec66fea417b20a47e4f62b0860ce703d5ede3b2edc',
             'fba4dd605fde6f7fdd298630cde1896d4863a1e6b124fc4333997bae12b615b9'),
        unit=('#include "halo2/death_cycle_runtime_tu15.hpp"', '#include "halo2/source_ai_frame_tu15.hpp"', 'void source_run_physics_live_support_tu15('),
        include='#include "physics/runtime/native_tu15_aligned_query.hpp"\n',
        bridge='halo2::native_aligned_query_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v){{run_2e96a0(v);}},[](auto &v){{run_30b890(v);}})',
        direct=('2e96a0', '30b890'), dispatched=()),
    '158340': dict(
        # 111CD0 and C9550 are direct in the live support copy and through the
        # dispatch in the campaign camera and map world copies: a bridge per pin.
        pin=('c4bf268a1e3f5fac92dcabf2007dd939731b176d0ae1c5a0041142a432de1b11',
             '85ef90e86d1ceb347592c550a4cf7ef5cea273d27841ecc62894e8cd100abada',
             '546f036d7f45f24a4065ace5fe300f3c40f29b131b57c40cb7b93577ad5c67ba'),
        unit=('void source_run_physics_live_support_tu15(', '#include "halo2/source_campaign_camera_tu15.hpp"',
              '#include "halo2/source_map_world_support_tu15.hpp"'),
        include='#include "gameplay/units/native_tu15_seat_mode.hpp"\n',
        bridge=('halo2::native_seat_mode_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}},\n'
                '        [](auto &v){{run_111cd0(v);}},[](auto &v){{run_c9550(v);}})',
                'halo2::native_seat_mode_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}},\n'
                '        [](auto &v){{dispatch(v,0x111cd0u,0x158387u,false);}},[](auto &v){{dispatch(v,0xc9550u,0x1583ecu,false);}})',
                'halo2::native_seat_mode_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}},\n'
                '        [](auto &v){{dispatch(v,0x111cd0u,0x158387u,false);}},[](auto &v){{dispatch(v,0xc9550u,0x1583ecu,false);}})'),
        direct=(), dispatched=('bcdf0',)),
    '1d9080': dict(
        pin='8ddadb2bb98180b9a6b2426d6312145aa7409eabfb23c582621536dc79009727',
        unit='#include "halo2/source_scene_device_constructor_tu15.hpp"',
        include='#include "rendering/renderer/native_tu15_item_light_place.hpp"\n',
        bridge=('halo2::native_item_light_detail::item_light_place::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v){{run_315c90(v);}},\n'
                '        [](auto &v){{run_315cb0(v);}},[](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})'),
        direct=('315c90', '315cb0'), dispatched=()),
    '1d9100': dict(
        pin='da737feb3b611a6476138b1d88a6ebe92638093dbf22381c899c1d4db003f1cd',
        unit='#include "halo2/source_scene_device_constructor_tu15.hpp"',
        include='#include "rendering/renderer/native_tu15_item_light_aim.hpp"\n',
        bridge=('halo2::native_item_light_detail::item_light_aim::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v){{run_315c90(v);}},\n'
                '        [](auto &v){{run_315cb0(v);}},[](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})'),
        direct=('315c90', '315cb0'), dispatched=()),
    '3d2b0': dict(
        pin=('1902c419805d69dded14b66a0607cf4c07dcb4eea0db865c4f717ee82445059b',
             '1902c419805d69dded14b66a0607cf4c07dcb4eea0db865c4f717ee82445059b'),
        unit=('#include "halo2/source_texture_camera_producer_tu15.hpp"', '#include "halo2/source_first_person_light_pose_tu15.hpp"'),
        include='#include "gameplay/animation/native_tu15_first_person_unit.hpp"\n',
        bridge=('halo2::native_first_person_unit_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})'),
        direct=(), dispatched=('bcdf0', '158290', '168ded')),
    '1e5360': dict(
        pin=('446b713a7a5a0400e3e8130c5c31f56c978b49741fa599737daf9c19f71c42df',
             '47005d5875487b48d237729061044ae8ad8d8c70405a28a4ca70a16a398e69ef'),
        unit=('void source_run_ai_frame_tu15(', 'void source_run_physics_live_support_tu15('),
        include='#include "campaign/ai/native_tu15_element_search.hpp"\n',
        bridge='halo2::native_element_search_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v){{run_1e5c80(v);}})',
        direct=('1e5c80',), dispatched=()),
    '168d76': dict(
        pin='ba5b9bb3f7ed71219e4ade05e702fc5dead54af13d19c4e020be2afe4c48f470',
        unit='#include "halo2/source_sandbox_special_tu15.hpp"',
        include='#include "gameplay/objects/native_tu15_model_record.hpp"\n',
        bridge=('halo2::native_model_record_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v){{run_16b240(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})'),
        direct=('16b240',), dispatched=('145560',)),
    '168ded': dict(
        pin='9ae52d7bd14cff355eb965bd92beb5befdf581b682d215a5487cce103102dc23',
        unit='#include "halo2/source_sandbox_special_tu15.hpp"',
        include='#include "gameplay/objects/native_tu15_first_person_model_preparation.hpp"\n',
        bridge=('halo2::native_first_person_model_preparation::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})'),
        direct=('bac30', '168d76', '16b4e8'), dispatched=('144bf0', '144090', '145560', '11e060')),
    '244f80': dict(
        pin='99d7a3e3d5bcb5a5c49fd5eef1da0c49c44d1fca6ad5f0a88b69121229cae108',
        unit='#include "halo2/source_combat_action_tu15.hpp"',
        include='#include "gameplay/units/native_tu15_unit_view.hpp"\n',
        bridge=('halo2::native_unit_view_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})'),
        direct=(), dispatched=('cd4a0', 'bcdf0', 'bad60')),
    '158790': dict(
        pin='dc95461cf5d04a92e81a14eb7e0e0b764ff8b6dd55df70b1921f3613e1585ce1',
        unit='#include "halo2/source_vehicle_director_tu15.hpp"',
        include='#include "gameplay/vehicles/native_tu15_seat_camera_death.hpp"\n',
        bridge=('halo2::native_seat_camera_death_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v){{run_158450(v);}},\n'
                '        [](auto &v){{run_246cf0(v);}},[](auto &v){{run_158900(v);}})'),
        direct=('158450', '246cf0', '158900'), dispatched=()),
    '161610': dict(
        pin='95e50aee4bd3a03f60a30e074d477e84c57280423931c6db0cb042217f2dec8b',
        unit='#include "halo2/source_multiplayer_engines_tu15.hpp"',
        include='#include "gameplay/multiplayer/native_tu15_seat_status.hpp"\n',
        bridge='halo2::native_seat_status_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v){{run_1618b0(v);}})',
        direct=('1618b0',), dispatched=()),
    '13da89': dict(
        pin='0cda52c5f2f46157b16652563c43124bb0b2f71f3239af718b7859eee4ed02ec',
        unit='#include "halo2/source_weapon_hud_tu15.hpp"',
        include='#include "gameplay/weapons/native_tu15_weapon_hud_state.hpp"\n',
        bridge='halo2::native_weapon_hud_state_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v){{run_1055f0(v);}})',
        direct=('1055f0',), dispatched=()),
    '1540d0': dict(
        pin='da1ca43b8f6f585a6977bded5c97e7eea756bbd50bfdcd9337d37b0b54fc9545',
        unit='#include "halo2/source_combat_action_tu15.hpp"',
        include='#include "gameplay/units/native_tu15_biped_action.hpp"\n',
        bridge=('halo2::native_biped_action_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v){{run_e8110(v);}},\n'
                '        [](auto &v){{run_e79c0(v);}},[](auto &v){{run_153e10(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})'),
        direct=('e8110', 'e79c0', '153e10'), dispatched=('1e7810',)),
    '15b620': dict(
        pin='c5fd8b235e24d205bbf460819340e3c6c0fae52bc35bbe3c35a9696a7b9c1b86',
        unit='#include "halo2/source_multiplayer_engines_tu15.hpp"',
        include='#include "gameplay/multiplayer/native_tu15_team_count.hpp"\n',
        bridge=('halo2::native_team_count_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})'),
        direct=(), dispatched=('15b470',)),
    '1ae5e0': dict(
        pin='c2097aa3e62d803e462a3314d569bd6936c8142cc89943dafb453a50cc95cd74',
        unit='#include "halo2/source_combat_action_tu15.hpp"',
        include='#include "gameplay/units/native_tu15_action_target_defer.hpp"\n',
        bridge='halo2::native_action_target_defer_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v){{run_1ae500(v);}},[](auto &v){{run_1ae6f0(v);}})',
        direct=('1ae500', '1ae6f0'), dispatched=()),
    '15b2d0': dict(
        pin='3c00732bd7c7ee6b85639dac34a686d9d48c9edc149153ccaf43a0d4665add7f',
        unit='void source_run_physics_live_support_tu15(',
        include='#include "gameplay/players/native_tu15_player_factor.hpp"\n',
        bridge=('halo2::native_player_factor_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](std::uint32_t p,SourcePhysicsContactImage image){{return canonical_branch(p,image);}})'),
        direct=(), dispatched=()),
    '154d00': dict(
        pin='4d277d5da267ea0d49b206174bcbde72e40da0e9bfdf92a7a47a74205629c1fd',
        unit='#include "halo2/source_multiplayer_engines_tu15.hpp"',
        include='#include "gameplay/players/native_tu15_player_timers.hpp"\n',
        bridge=('halo2::native_player_timers_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})'),
        direct=(), dispatched=('d3340',)),
    '13e670': dict(
        pin=('2635cbb9a1bd32e5db139644c9936ba5f75e6509dff5fa4a48f596067eb4880a',
             'e32af0851eb8fc3b0b328c50dc5b8a5e42fc9824168ebc3ab0b4c54416dd4de6'),
        unit=('#include "halo2/source_lens_draw_tu15.hpp"', 'void source_run_physics_live_support_tu15('),
        include='#include "rendering/effects/native_tu15_curve_value.hpp"\n',
        bridge='halo2::native_curve_value_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v){{run_13de70(v);}})',
        direct=('13de70',), dispatched=()),
    'c9010': dict(
        pin='6c086de170bb4a482396664f3c6e0de53dddb6c078420cedf8b968ebcac31f11',
        unit='void source_run_physics_live_support_tu15(',
        include='#include "gameplay/units/native_tu15_unit_actions.hpp"\n',
        bridge=('halo2::native_unit_actions_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target){{switch(target){{case 0xc6e90u:run_c6e90(v);break;case 0xc7dd0u:run_c7dd0(v);break;case 0xc85a0u:run_c85a0(v);break;case 0xc8390u:run_c8390(v);break;case 0xc8c20u:run_c8c20(v);break;case 0x117340u:run_117340(v);break;case 0xc8e70u:run_c8e70(v);break;case 0xc8cf0u:run_c8cf0(v);break;case 0xc7580u:run_c7580(v);break;}}}})'),
        direct=('c6e90', 'c7dd0', 'c85a0', 'c8390', 'c8c20', '117340', 'c8e70', 'c8cf0', 'c7580'), dispatched=()),
    '11ef70': dict(
        pin='75ff6b158aaf9140d7141f5411dc5b33e46a2397ba9d710e0a1795cdaa8277a5',
        unit='void source_run_physics_live_support_tu15(',
        include='#include "physics/runtime/native_tu15_tag_fixups.hpp"\n',
        bridge=('halo2::native_tag_fixups_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target){{switch(target){{case 0x125790u:run_125790(v);break;case 0x1caf40u:run_1caf40(v);break;case 0x21a580u:run_21a580(v);break;case 0x20d810u:run_20d810(v);break;case 0x11f060u:run_11f060(v);break;case 0x165b30u:run_165b30(v);break;case 0x1f2c70u:dispatch(v,target,0x11f02cu,false);break;}}}})'),
        direct=('125790', '1caf40', '21a580', '20d810', '11f060', '165b30'), dispatched=('1f2c70',)),
    '1262f0': dict(
        # 16E8A0 is direct in the AI frame copy, 16E770 and 1260C0 in the live
        # support copy; the others go through the dispatch: steps per pin.
        pin=('85831e46f50a4807a44e2a1039b0fd85e3fa843ebf00a5070072761ada0d33e0',
             'f29ed216048e1ab04ee6176ecd3a238b3853fab857cfe556b04e4e2a779e993a'),
        unit=('void source_run_ai_frame_tu15(', 'void source_run_physics_live_support_tu15('),
        include='#include "gameplay/animation/native_tu15_resource_acquire.hpp"\n',
        bridge=('halo2::native_resource_acquire_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
        '        [](auto &v,std::uint32_t target,std::uint32_t site){{switch(target){{case 0x126190u:run_126190(v);break;case 0x16e8a0u:run_16e8a0(v);break;case 0x1262b0u:run_1262b0(v);break;default:dispatch(v,target,site,false);break;}}}})',
                'halo2::native_resource_acquire_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
        '        [](auto &v,std::uint32_t target,std::uint32_t site){{switch(target){{case 0x126190u:run_126190(v);break;case 0x16e770u:run_16e770(v);break;case 0x1260c0u:run_1260c0(v);break;case 0x1262b0u:run_1262b0(v);break;default:dispatch(v,target,site,false);break;}}}})'),
        direct=(), dispatched=()),
    '1ae6f0': dict(
        pin='55628dd92763585c2c42862d0691e46a432080cb521a76ef94109f3fa7802b40',
        unit='#include "halo2/source_combat_action_tu15.hpp"',
        include='#include "gameplay/units/native_tu15_rider_check.hpp"\n',
        bridge=('halo2::native_rider_check_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})'),
        direct=(), dispatched=('d2b00', '1e7810')),
    '1dc680': dict(
        pin='f2a1fbf9acfa2bfeefbe83dae51ac89d1e3319feddec2d344ad22a47b090812e',
        unit='void source_run_physics_live_support_tu15(',
        include='#include "gameplay/objects/native_tu15_record_place.hpp"\n',
        bridge='halo2::native_record_place_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v){{run_e32c0(v);}},[](auto &v){{run_145560(v);}})',
        direct=('e32c0', '145560'), dispatched=()),
    'b95d0': dict(
        # B9460 and BA570 are direct in the live support copy and through the
        # dispatch in the death cycle copy: steps per pin.
        pin=('7ef654cd54d5fa20c345c7415e79db8de822b20083ce825786b3edf5a8a888f0',
             '4a31eec245187a249a2951d06107c8121e52fd756cd7fd0f25bb8eb36ee9c461'),
        unit=('#include "halo2/death_cycle_runtime_tu15.hpp"', 'void source_run_physics_live_support_tu15('),
        include='#include "gameplay/objects/native_tu15_object_placement.hpp"\n',
        bridge=('halo2::native_object_placement_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
        '        [](auto &v,std::uint32_t target,std::uint32_t site){{switch(target){{case 0x10e340u:run_10e340(v);break;default:dispatch(v,target,site,false);break;}}}})',
                'halo2::native_object_placement_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
        '        [](auto &v,std::uint32_t target,std::uint32_t site){{switch(target){{case 0x10e340u:run_10e340(v);break;case 0xb9460u:run_b9460(v);break;case 0xba570u:run_ba570(v);break;default:dispatch(v,target,site,false);break;}}}})'),
        direct=(), dispatched=()),
    '1157d0': dict(
        pin='238e9f3df315f25fa64617457ac72e8b4c8d89162580657fc2ad4e2fc35959de',
        unit='void source_run_physics_live_support_tu15(',
        include='#include "gameplay/units/native_tu15_unit_animation_update.hpp"\n',
        bridge=('halo2::native_unit_animation_update_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target){{switch(target){{case 0x113b70u:run_113b70(v);break;case 0x1139d0u:run_1139d0(v);break;case 0xcfb40u:run_cfb40(v);break;case 0x1e14f0u:run_1e14f0(v);break;case 0x116340u:run_116340(v);break;case 0xce230u:run_ce230(v);break;case 0x116280u:run_116280(v);break;}}}})'),
        direct=('113b70', '1139d0', 'cfb40', '1e14f0', '116340', 'ce230', '116280'), dispatched=()),
    '116280': dict(
        pin='fdf193e945d9f3c12d1bbc85b78d0f31db6200377494f2d89b9d41fe2a70555b',
        unit='void source_run_physics_live_support_tu15(',
        include='#include "gameplay/units/native_tu15_keyed_marker_pose.hpp"\n',
        bridge='halo2::native_keyed_marker_pose_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v){{run_1e1620(v);}},[](auto &v){{run_116060(v);}})',
        direct=('1e1620', '116060'), dispatched=()),
    '153360': dict(
        pin='bed5098ecd3e506f75bfdd23d657d4dd84335d1bd0162b949781b977a618d84f',
        unit='#include "halo2/source_multiplayer_engines_tu15.hpp"',
        include='#include "gameplay/multiplayer/native_tu15_player_unit_search.hpp"\n',
        bridge=('halo2::native_player_unit_search_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v){{run_1538b0(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})'),
        direct=('1538b0',), dispatched=('bd080',)),
    '2e2e30': dict(
        pin='8b7462e723269692792bdc0754da9d9512474204c2eb2335ce34f6f6951d19c3',
        unit='#include "halo2/source_scene_device_constructor_tu15.hpp"',
        include='#include "rendering/renderer/native_tu15_memory_copy.hpp"\n',
        bridge='halo2::native_memory_copy_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '1edda0': dict(
        pin='392ff8ba200c3d5a2298f4c470e162628003e762d5515aae98f8a235524ecfb3',
        unit='void source_run_physics_live_support_tu15(',
        include='#include "physics/runtime/native_tu15_state_dispatch.hpp"\n',
        bridge=('halo2::native_state_dispatch_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](std::uint32_t p,SourcePhysicsContactImage image){{return canonical_branch(p,image);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site){{switch(target){{case 0x1f9720u:run_1f9720(v);break;default:dispatch(v,target,site,false);break;}}}})'),
        direct=('1f9720',), dispatched=('202ce0', '1f5230')),
    '1ceb70': dict(
        pin='7ac6c16b58360df0f1adbb923311cf9b7637cdaffde543f16986e829b3dae304',
        unit='void source_run_physics_live_support_tu15(',
        include='#include "physics/runtime/native_tu15_countdown_step.hpp"\n',
        bridge='halo2::native_countdown_step_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v){{run_1ce950(v);}})',
        direct=('1ce950',), dispatched=()),
    'c3960': dict(
        pin=('6c36c871548628355ba35c6a00827313651fb8b52df988e93b8a0185d75dedfc',
             '6c36c871548628355ba35c6a00827313651fb8b52df988e93b8a0185d75dedfc',
             '6c36c871548628355ba35c6a00827313651fb8b52df988e93b8a0185d75dedfc',
             '6c36c871548628355ba35c6a00827313651fb8b52df988e93b8a0185d75dedfc'),
        unit=('#include "halo2/pstencil/native_light_shape_tu15.hpp"', '#include "halo2/death_cycle_runtime_tu15.hpp"',
              '#include "halo2/source_shadow_frame_tu15.hpp"', '#include "halo2/source_map_world_support_tu15.hpp"'),
        include='#include "pstencil/native_tu15_shape_copy.hpp"\n',
        bridge='halo2::native_shape_copy_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '140cf0': dict(
        pin=('0a366a310ffd6c6e2e91a2c7b65b00278d6f68d44e3801268a2aab1f17192856',
             '0a366a310ffd6c6e2e91a2c7b65b00278d6f68d44e3801268a2aab1f17192856',
             '7c5da7b0a78a0f706b85f1feb991be9efaff4db97b58be309e3518763adde66b',
             '0a366a310ffd6c6e2e91a2c7b65b00278d6f68d44e3801268a2aab1f17192856'),
        unit=('#include "halo2/source_renderer_transparent_storage_tu15.hpp"',
              '#include "halo2/source_scene_device_constructor_tu15.hpp"',
              '#include "halo2/source_effect_particle_draw_tu15.hpp"',
              '#include "halo2/source_final_startup_storage_tu15.hpp"'),
        include='#include "rendering/renderer/native_tu15_pool_reset.hpp"\n',
        bridge='halo2::native_pool_reset_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    'c3a20': dict(
        # C39B0 goes through the dispatch in the death cycle copy: steps per pin.
        pin=('a42c8d2073278e5563e68d46afecb9c31a398a809020a5d76eb48e3129d2b1bf',
             'cecd4a24ba3826c6b084f6586f37d3da7c8651168a1e50a6b76530d9e8364731',
             'a42c8d2073278e5563e68d46afecb9c31a398a809020a5d76eb48e3129d2b1bf'),
        unit=('#include "halo2/pstencil/native_light_shape_tu15.hpp"',
              '#include "halo2/death_cycle_runtime_tu15.hpp"',
              '#include "halo2/source_map_world_support_tu15.hpp"'),
        include='#include "pstencil/native_tu15_light_shape_source.hpp"\n',
        bridge=('halo2::native_light_shape_source_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
        '        [](auto &v,std::uint32_t target,std::uint32_t site){{switch(target){{case 0xc3960u:run_c3960(v);break;case 0xc39b0u:run_c39b0(v);break;default:dispatch(v,target,site,false);break;}}}})',
                'halo2::native_light_shape_source_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
        '        [](auto &v,std::uint32_t target,std::uint32_t site){{switch(target){{case 0xc3960u:run_c3960(v);break;default:dispatch(v,target,site,false);break;}}}})',
                'halo2::native_light_shape_source_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
        '        [](auto &v,std::uint32_t target,std::uint32_t site){{switch(target){{case 0xc3960u:run_c3960(v);break;case 0xc39b0u:run_c39b0(v);break;default:dispatch(v,target,site,false);break;}}}})'),
        direct=(), dispatched=()),
    'be2b0': dict(
        pin='dcc626e012982d48718630cacf871dbc28df02b5a8ec18ea9a10730232022876',
        unit='void source_run_physics_live_support_tu15(',
        include='#include "gameplay/objects/native_tu15_object_allocate.hpp"\n',
        bridge=('halo2::native_object_allocate_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v){{run_16e6a0(v);}},\n'
                '        [](auto &v){{run_1910a0(v);}},[](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})'),
        direct=('16e6a0', '1910a0'), dispatched=('16e8a0',)),
    '15cab0': dict(
        pin='74a78330f0e7019f79cc70b8552cb252c2a5f763141762d6e79df5bf5622148f',
        unit='void source_run_physics_live_support_tu15(',
        include='#include "gameplay/multiplayer/native_tu15_kind_slot.hpp"\n',
        bridge='halo2::native_kind_slot_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '118120': dict(
        pin='e615e584868fe1b7d0cf6bbed8bb3000ccd4ec49b6a1944f5d9cf1ad8a1d1339',
        unit='#include "halo2/source_scene_device_constructor_tu15.hpp"',
        include='#include "rendering/native_tu15_cluster_pairs.hpp"\n',
        bridge='halo2::native_cluster_pairs_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '1718c0': dict(
        pin='01a24bdbf72f76ab7d842a2ffd7a562acd221072415dfa789a72a651549610e2',
        unit='void source_run_physics_live_support_tu15(',
        include='#include "audio/native_tu15_sound_readiness.hpp"\n',
        bridge='halo2::native_sound_readiness_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v){{run_21f260(v);}})',
        direct=('21f260',), dispatched=()),
    '4b150': dict(
        pin='fce2fa8c9ec5bb3e0b49bd85c93634e18aa0ccb0d429fa5d11ed0099efba819e',
        unit='#include "halo2/source_shadow_frame_tu15.hpp"',
        include='#include "rendering/shadows/native_tu15_record_sort.hpp"\n',
        bridge='halo2::native_record_sort_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    'c3820': dict(
        # C3A20 and C3AB0 are direct in the map world support copy, dispatched in the light portal's: steps per pin.
        pin=('2b69ba5d9a4242ab380822eccb418e93e4f4e4c96f0940dad6302aa0ef7fcc5f',
             'eb9152c377efc2714d0eeac5619c098fe57d052095835c58420dff195c994b38'),
        unit=('#include "halo2/source_map_world_support_tu15.hpp"',
              '#include "halo2/pstencil/native_light_portal_tu15.hpp"'),
        include='#include "pstencil/native_tu15_light_record.hpp"\n',
        bridge=('halo2::native_light_record_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
        '        [](auto &v,std::uint32_t target,std::uint32_t site){{switch(target){{case 0xc3a20u:run_c3a20(v);break;case 0xc3ab0u:run_c3ab0(v);break;default:dispatch(v,target,site,false);break;}}}})',
                'halo2::native_light_record_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
        '        [](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})'),
        direct=(), dispatched=()),
    '15b740': dict(
        pin='343e793a38536b1432dddcd11735bea8925afbf4c6f11058d94945df29732ef5',
        unit='#include "halo2/source_multiplayer_engines_tu15.hpp"',
        include='#include "gameplay/multiplayer/native_tu15_round_end.hpp"\n',
        bridge=('halo2::native_round_end_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v){{run_15b4d0(v);}},[](auto &v){{run_15b620(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})'),
        direct=('15b4d0', '15b620'), dispatched=('161530',)),
    '1617a0': dict(
        pin='9409fc131d2a5578f7284d48d10389f7465e3ecab0522c473f439bb8dea8bc52',
        unit='void source_run_physics_live_support_tu15(',
        include='#include "gameplay/multiplayer/native_tu15_player_exclusion.hpp"\n',
        bridge=('halo2::native_player_exclusion_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v){{run_1a8e50(v);}},\n'
                '        [](auto &v){{run_1601b0(v);}},[](auto &v){{run_160360(v);}})'),
        direct=('1a8e50', '1601b0', '160360'), dispatched=()),
    '1a6830': dict(
        pin='2280d6906d28c9f6a0674972fd77ff778b5a1e3c161753687645813641593563',
        unit='#include "halo2/source_teleporter_tu15.hpp"',
        include='#include "gameplay/world/native_tu15_teleporter_update.hpp"\n',
        bridge=('halo2::native_teleporter_update_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}},[](auto &v){{run_1a6930(v);}},[](auto &v){{run_1a6a40(v);}})'),
        direct=('1a6930', '1a6a40'), dispatched=('1a8f10',)),
    'e53e0': dict(
        pin='3322da8c9ffe9ac1d1214e979e4bb1e128d828873b86a7fa3c2bc9dcdafc1215',
        unit='void source_run_physics_live_support_tu15(',
        include='#include "gameplay/units/native_tu15_motion_names.hpp"\n',
        bridge=('halo2::native_motion_names_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v){{run_1d3bd0(v);}},\n'
                '        [](std::uint32_t p,SourcePhysicsContactImage image){{return canonical_branch(p,image);}})'),
        direct=('1d3bd0',), dispatched=()),
    'e52d0': dict(
        pin='2b91d1357fe0c2afdad049b9d83a6acc9c1da29ee376972c8d6f573e73e9dd28',
        unit='void source_run_physics_live_support_tu15(',
        include='#include "gameplay/units/native_tu15_biped_recovery.hpp"\n',
        bridge=('halo2::native_biped_recovery_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v){{run_e7e80(v);}},\n'
                '        [](auto &v){{run_111b10(v);}},[](auto &v){{run_c1a70(v);}},[](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})'),
        direct=('e7e80', '111b10', 'c1a70'), dispatched=('2031f0',)),
    '113b70': dict(
        pin='8c1da75a4b49ccb1f6fbdc334550b806219d0801e65375c0baa6a0d46ddc12a9',
        unit='void source_run_physics_live_support_tu15(',
        include='#include "gameplay/units/native_tu15_seated_blend.hpp"\n',
        bridge='halo2::native_seated_blend_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v){{run_c9550(v);}},[](auto &v){{run_113c70(v);}})',
        direct=('c9550', '113c70'), dispatched=()),
    '14fdc0': dict(
        pin='56e484d9fdca157b43516021dcd6bd1c79baed382a75078bac4a6fd978725e3a',
        unit='void source_run_physics_live_support_tu15(',
        include='#include "gameplay/players/native_tu15_player_activation.hpp"\n',
        bridge=('halo2::native_player_activation_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v){{run_69ad0(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}},[](auto &v){{run_b7e50(v);}})'),
        direct=('69ad0', 'b7e50'), dispatched=()),
    '17cd10': dict(
        pin=('0b7e47c1beee53a3ae430663b7de69e1a1dcc85cf47557fc050189660543e82f',
             '0b7e47c1beee53a3ae430663b7de69e1a1dcc85cf47557fc050189660543e82f'),
        unit=('#include "halo2/source_shadow_frame_tu15.hpp"', '#include "halo2/source_lens_flare_tu15.hpp"'),
        include='#include "rendering/effects/native_tu15_effect_part_places.hpp"\n',
        bridge='halo2::native_effect_part_places_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})',
        direct=(), dispatched=('17dd50', '145560', '159690')),
    '1ce950': dict(
        pin='1685cb49d88a1f4376ac493acf0c7a4018e2329f9148b19c721080029e4b3141',
        unit='void source_run_physics_live_support_tu15(',
        include='#include "gameplay/animation/native_tu15_channel_advance.hpp"\n',
        bridge=('halo2::native_channel_advance_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v){{run_1cee60(v);}},\n'
                '        [](auto &v){{run_1e3150(v);}},[](auto &v){{run_1cf700(v);}},[](auto &v){{run_1d3660(v);}},[](auto &v){{run_b8780(v);}},\n'
                '        [](auto &v){{run_1ce810(v);}})'),
        direct=('1cee60', '1e3150', '1cf700', '1d3660', 'b8780', '1ce810'), dispatched=()),
    'ba630': dict(
        pin='8b90ee3b8326ddf7762c648332e676dc24f09808cc24d78e06fcaa4c731e3103',
        unit='void source_run_physics_live_support_tu15(',
        include='#include "gameplay/objects/native_tu15_object_connect.hpp"\n',
        bridge=('halo2::native_object_connect_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target){{switch(target){{case 0x11e600u:run_11e600(v);break;case 0xba910u:run_ba910(v);break;case 0x1d2f10u:run_1d2f10(v);break;case 0xc0f60u:run_c0f60(v);break;case 0xb8d90u:run_b8d90(v);break;case 0xb92c0u:run_b92c0(v);break;case 0xb1870u:run_b1870(v);break;case 0xba570u:run_ba570(v);break;case 0xb9330u:run_b9330(v);break;case 0x1cc290u:run_1cc290(v);break;default:throw std::logic_error("Unbound object connect child");}}}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})'),
        direct=('11e600', 'ba910', '1d2f10', 'c0f60', 'b8d90', 'b92c0', 'b1870', 'ba570', 'b9330', '1cc290'), dispatched=('1496f0', '282c10')),
    '1cec60': dict(
        pin=('8448626164e10b27f0a1b5114a188680bb43a1e29523fe4cf8c8d3e9989bf97c',
             '64d0434e065aa53da50c5799c3363c0418982495ea90afa812831685ebd9f408'),
        unit=('void source_run_physics_live_support_tu15(', '#include "halo2/source_ai_actor_tu15.hpp"'),
        include='#include "gameplay/animation/native_tu15_event_window.hpp"\n',
        bridge='halo2::native_event_window_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v){{run_1e3150(v);}})',
        direct=('1e3150',), dispatched=()),
    '2e4350': dict(
        pin='c64f02c7d022d170042aee0098b3ee2a948a098737764e7a1d8e6072eab8177d',
        unit='void source_run_physics_live_support_tu15(',
        include='#include "physics/runtime/native_tu15_rotation_quaternion.hpp"\n',
        bridge='halo2::native_rotation_quaternion_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '1ee3d0': dict(
        pin='f50361699048fd2a8450558ed8e39d9f1485db81638afed457226a95691f9c9b',
        unit='void source_run_physics_live_support_tu15(',
        include='#include "physics/runtime/native_tu15_unit_motion_parameters.hpp"\n',
        bridge='halo2::native_unit_motion_parameters_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    'e05d0': dict(
        pin='52e5abc53009c5b0bb7fa499bfcd40f81efa0523b005203c0c838fbcb81b1343',
        unit='void source_run_physics_live_support_tu15(',
        include='#include "gameplay/units/native_tu15_camera_basis.hpp"\n',
        bridge='halo2::native_camera_basis_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    'e06e0': dict(
        pin='65bbabdc7aaa2535385cd3356e31fef98b8227391e8f4faa68b3b415d0eb4154',
        unit='void source_run_physics_live_support_tu15(',
        include='#include "gameplay/units/native_tu15_aim_offset.hpp"\n',
        bridge=('halo2::native_aim_offset_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v){{run_111f00(v);}},\n'
                '        [](auto &v){{run_bad60(v);}},[](auto &v){{run_cdf30(v);}},[](auto &v){{run_e05d0(v);}})'),
        direct=('111f00', 'bad60', 'cdf30', 'e05d0'), dispatched=()),
    '1cf700': dict(
        pin='28670bbb1c747388edcac7fe060e7422e3dbf7f43bcab7ae18e074951dd465ef',
        unit='void source_run_physics_live_support_tu15(',
        include='#include "gameplay/animation/native_tu15_channel_events.hpp"\n',
        bridge='halo2::native_channel_events_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})',
        direct=(), dispatched=()),
    '15b4d0': dict(
        pin='6f8aeeac74f16d01e14bb6a6f872ff1f2bcf43ae031fbd0441c73ce4c9c56f6c',
        unit='#include "halo2/source_multiplayer_engines_tu15.hpp"',
        include='#include "gameplay/multiplayer/native_tu15_side_count.hpp"\n',
        bridge='halo2::native_side_count_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '1459b0': dict(
        pin='6d0126d2ec3e4b70d695a3ba966f1458851c3efbbf3ee575431feeb464015edc',
        unit=('#include "halo2/source_scene_device_constructor_tu15.hpp"',
              '#include "halo2/source_effect_particle_frame_tu15.hpp"'),
        include='#include "rendering/renderer/native_tu15_rotation_product.hpp"\n',
        bridge='halo2::native_rotation_product_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '15be80': dict(
        pin='bdb17a595fd28fb426726eed55a1d50f27f1b061578b80cbe29cf643f557136a',
        unit='#include "halo2/source_multiplayer_engines_tu15.hpp"',
        include='#include "gameplay/multiplayer/native_tu15_score_lead.hpp"\n',
        bridge='halo2::native_score_lead_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})',
        direct=(), dispatched=('15b210', '1648e0', '1a8e50')),
    '1181f0': dict(
        pin='b259c80c51095ee0c24737ace809ccf9b385d799dece79d382086c296faedfe5',
        unit='#include "halo2/source_scene_device_constructor_tu15.hpp"',
        include='#include "rendering/renderer/native_tu15_object_lights.hpp"\n',
        bridge=('halo2::native_object_lights_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}},\n'
                '        [](auto &v){{run_1d9080(v);}},[](auto &v){{run_1d9100(v);}},[](auto &v){{run_1d9190(v);}})'),
        direct=('1d9080', '1d9100', '1d9190'), dispatched=('212c70', '1d8ed0')),
    'c8e70': dict(
        pin='9b61819481dc4910e63532b4309913f58f475ea8eff2cf864c87078487da865d',
        unit='void source_run_physics_live_support_tu15(',
        include='#include "gameplay/objects/native_tu15_object_team.hpp"\n',
        bridge='halo2::native_object_team_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v){{run_d2b60(v);}},[](auto &v){{run_d2bd0(v);}})',
        direct=('d2b60', 'd2bd0'), dispatched=()),
    'c8390': dict(
        pin='eb7d9caa8229b4e97f69e182e6a36f73f521146010040cef9095943b0f06c717',
        unit='void source_run_physics_live_support_tu15(',
        include='#include "gameplay/units/native_tu15_channel_fades.hpp"\n',
        bridge='halo2::native_channel_fades_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v){{run_d3150(v);}},[](auto &v){{run_d05a0(v);}},[](auto &v){{run_e8e10(v);}})',
        direct=('d3150', 'd05a0', 'e8e10'), dispatched=()),
    'd35c0': dict(
        pin='893ebbf9d266fceed16cfe32fb210fcfac2b00d7f68d49f0cf08fa44c11aa0e9',
        unit='void source_run_physics_live_support_tu15(',
        include='#include "gameplay/units/native_tu15_seat_transform.hpp"\n',
        bridge='halo2::native_seat_transform_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v){{run_bad60(v);}},[](auto &v){{run_bbe00(v);}})',
        direct=('bad60', 'bbe00'), dispatched=()),
    '1601b0': dict(
        pin='d602d1e3e9c45f8c222dfc104a7b76748c524c8adacf72597e7bffae4bd3b63b',
        unit='void source_run_physics_live_support_tu15(',
        include='#include "gameplay/players/native_tu15_respawn_wait.hpp"\n',
        bridge='halo2::native_respawn_wait_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v){{run_1a8e50(v);}},[](auto &v){{run_160570(v);}})',
        direct=('1a8e50', '160570'), dispatched=()),
    '160360': dict(
        pin='91824f61471f47195dcc51ae8948b1a0dd7071125339e16d1ee119b725af1028',
        unit='void source_run_physics_live_support_tu15(',
        include='#include "gameplay/players/native_tu15_team_respawn_wait.hpp"\n',
        bridge='halo2::native_team_respawn_wait_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v){{run_1a8e50(v);}},[](auto &v){{run_160570(v);}},[](auto &v){{run_1601b0(v);}},[](auto &v){{run_164890(v);}})',
        direct=('1a8e50', '160570', '1601b0', '164890'), dispatched=()),
    '160570': dict(
        pin=('2beda2d6975389ed4f96aaa13563a44417cb16c675193650ebb7ae424e383dd8',
             'be8caab3037bca992ba2e79dffbb810f91b432a5389aa9c774aa1a39170eb205'),
        unit=('void source_run_physics_live_support_tu15(', '#include "halo2/death_cycle_runtime_tu15.hpp"'),
        include='#include "gameplay/players/native_tu15_lives_spent.hpp"\n',
        bridge='halo2::native_lives_spent_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '164890': dict(
        pin='eb56ce3f78c1b8be0a138be61f90244642bf519153f88285b79745f9f683ac0c',
        unit='void source_run_physics_live_support_tu15(',
        include='#include "gameplay/multiplayer/native_tu15_team_active.hpp"\n',
        bridge='halo2::native_team_active_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '1d5970': dict(
        pin='69bbf45761f2a307164468fe1e55513d25fa4df9f5f486662869baf2963b532a',
        unit='void source_run_physics_live_support_tu15(',
        include='#include "gameplay/units/native_tu15_pose_blend.hpp"\n',
        bridge='halo2::native_pose_blend_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v){{run_1cefb0(v);}},[](auto &v){{run_1d61b0(v);}})',
        direct=('1cefb0', '1d61b0'), dispatched=()),
    'cdcf0': dict(
        pin='18c4063c2de6c48d9469db6d27fc7b59ac2b0dd8dcddbc8075c02c73a1028ac4',
        unit='void source_run_physics_live_support_tu15(',
        include='#include "gameplay/units/native_tu15_seated_vector.hpp"\n',
        bridge='halo2::native_seated_vector_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v){{run_bbff0(v);}},[](auto &v){{run_30bd0(v);}},[](auto &v){{run_144210(v);}})',
        direct=('bbff0', '30bd0', '144210'), dispatched=()),
    '69ad0': dict(
        pin='7201facc3db257c06834d8bbb542fcab3c9e7f2f4a637f7a15c582feac802d91',
        unit='void source_run_physics_live_support_tu15(',
        include='#include "runtime/native_tu15_machine_address.hpp"\n',
        bridge='halo2::native_machine_address_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v){{run_6c3f0(v);}})',
        direct=('6c3f0',), dispatched=()),
    '1afa90': dict(
        pin='dc12822b25148c84c54daf039cb754cf4f861953a8469bcb6e28e2741145c21a',
        unit=('#include "halo2/source_ai_actor_tu15.hpp"', '#include "halo2/source_final_startup_storage_tu15.hpp"'),
        include='#include "campaign/ai/native_tu15_list_slots.hpp"\n',
        bridge=('halo2::native_list_slots_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](std::uint32_t p,SourcePhysicsContactImage image){{return canonical_branch(p,image);}})'),
        direct=(), dispatched=()),
    'e71a0': dict(
        pin='4b5918ba40a135ad0b91974bd4b0294c6a05e8eaa8b98e96ee10df0cfd3d72c4',
        unit='void source_run_physics_live_support_tu15(',
        include='#include "gameplay/units/native_tu15_unit_reaction.hpp"\n',
        bridge='halo2::native_unit_reaction_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v){{run_e72e0(v);}})',
        direct=('e72e0',), dispatched=()),
    '144910': dict(
        pin='5096f893f3b7786ed96ff56d1c08046e41956b4c133b735c5a83ddeefd10c06c',
        unit=('#include "halo2/source_ai_frame_tu15.hpp"', '#include "halo2/source_scene_device_constructor_tu15.hpp"'),
        include='#include "rendering/renderer/native_tu15_quaternion_matrix.hpp"\n',
        bridge='halo2::native_quaternion_matrix_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '1d45a0': dict(
        pin=('e834d2b09be373459554dc50740a148bd25072cd12042da6b4f239433d395cc7',
             'a36ad46402474b897dc218822afb06479131a39f49e1cf744d629dbf74483e5e'),
        unit=('void source_run_physics_live_support_tu15(', '#include "halo2/source_ai_actor_tu15.hpp"', '#include "halo2/source_ai_frame_tu15.hpp"'),
        include='#include "gameplay/animation/native_tu15_animation_names.hpp"\n',
        bridge='halo2::native_animation_names_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v){{run_1e5810(v);}})',
        direct=('1e5810',), dispatched=()),
    '191130': dict(
        pin='f4c75d386281425e19b6e023068fbad818ae92525f208eb376b004c07a1937ac',
        unit='void source_run_physics_live_support_tu15(',
        include='#include "runtime/native_tu15_pool_resize.hpp"\n',
        bridge='halo2::native_pool_resize_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v){{run_33b590(v);}},[](auto &v){{run_1910a0(v);}},[](auto &v){{run_191220(v);}})',
        direct=('33b590', '1910a0', '191220'), dispatched=()),
    'be3b0': dict(
        pin='5e7b5dbea847e2aebf400488d5c0c476d64245758caa5d31acd426c7ab7fc2f8',
        unit='void source_run_physics_live_support_tu15(',
        include='#include "gameplay/objects/native_tu15_object_extension.hpp"\n',
        bridge='halo2::native_object_extension_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v){{run_191130(v);}})',
        direct=('191130',), dispatched=()),
    '175380': dict(
        pin='23bf03d1803a0c25455382efe2fa02255d1e6fe454e8f0442af05472417c6c3d',
        unit='void source_run_physics_live_support_tu15(',
        include='#include "physics/runtime/native_tu15_placement_repair.hpp"\n',
        bridge='halo2::native_placement_repair_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v){{run_175300(v);}},[](auto &v){{run_b1720(v);}},[](auto &v){{run_b16c0(v);}},[](auto &v){{run_1722c0(v);}})',
        direct=('175300', 'b1720', 'b16c0', '1722c0'), dispatched=()),
    '1af970': dict(
        pin='7f069fdbdc7bd85bc33513a1983f9bc5ab8f7d47bfb82f934bbafed7564bde96',
        unit=('#include "halo2/source_ai_actor_tu15.hpp"', '#include "halo2/source_final_startup_storage_tu15.hpp"'),
        include='#include "campaign/ai/native_tu15_behavior_tables.hpp"\n',
        bridge='halo2::native_behavior_tables_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v){{run_1afa90(v);}})',
        direct=('1afa90',), dispatched=()),
    '1d39c0': dict(
        pin='f7facb5899756d42017ee71caa126e6a527d31b515fe74499bcb5a5b0f2856b9',
        unit='void source_run_physics_live_support_tu15(',
        include='#include "gameplay/animation/native_tu15_animation_step.hpp"\n',
        bridge=('halo2::native_animation_step_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v){{run_1ceb70(v);}},\n'
                '        [](auto &v){{run_1e3150(v);}},[](auto &v){{run_1d38a0(v);}},[](auto &v){{run_1d3930(v);}},[](auto &v){{run_1ce950(v);}})'),
        direct=('1ceb70', '1e3150', '1d38a0', '1d3930', '1ce950'), dispatched=()),
    '111b10': dict(
        pin=('44044a4d7a926c56bdac85aca960e7449c05b24df36e67ba1803b09d7dde2457',
             '93e66ffc95b8edaf82439ee8b9f946fff4b3fcce415742868f7fdc3cd52e4a6a'),
        unit=('void source_run_physics_live_support_tu15(', '#include "halo2/source_ai_actor_tu15.hpp"'),
        include='#include "gameplay/units/native_tu15_animation_change.hpp"\n',
        bridge=('halo2::native_animation_change_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v){{run_1d5320(v);}},\n'
                '        [](auto &v){{run_115e20(v);}},[](auto &v){{run_1d4350(v);}},[](auto &v){{run_115e90(v);}},[](auto &v){{run_bc380(v);}},\n'
                '        [](auto &v){{run_115af0(v);}})'),
        direct=('1d5320', '115e20', '1d4350', '115e90', 'bc380', '115af0'), dispatched=()),
    '16bda0': dict(
        pin='8de2fa088687ea14920df59993727d98943151541823fdef9735dc30094a322c',
        unit='void source_run_physics_live_support_tu15(',
        include='#include "physics/runtime/native_tu15_point_blocked.hpp"\n',
        bridge=('halo2::native_point_blocked_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v){{run_14cdb0(v);}},\n'
                '        [](auto &v){{run_16bbc0(v);}},[](auto &v){{run_16e360(v);}},[](auto &v){{run_ba970(v);}},[](auto &v){{run_16bc80(v);}},\n'
                '        [](auto &v){{run_ba9e0(v);}})'),
        direct=('14cdb0', '16bbc0', '16e360', 'ba970', '16bc80', 'ba9e0'), dispatched=()),
    '16bbc0': dict(
        pin=('d7a5696ba17196924dd8a4cd87223a85dd6bfcd56524d9d68d4f00722137b842',
             '8febc517ab421d9bcd59fa8f674a686904d8cbefff7d71ec2327a98631ff4cc9'),
        unit=('void source_run_physics_live_support_tu15(', '#include "halo2/death_cycle_runtime_tu15.hpp"'),
        include='#include "physics/runtime/native_tu15_instance_blocks.hpp"\n',
        bridge='halo2::native_instance_blocks_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v){{run_16b810(v);}},[](auto &v){{run_145200(v);}},[](auto &v){{run_14cdb0(v);}})',
        direct=('16b810', '145200', '14cdb0'), dispatched=()),
    '1cebd0': dict(
        pin='8281dd4e4bbb796077fd61aa04a11a7fc9a3476124e6c608d4d68c299008d9e8',
        unit='#include "halo2/source_scene_device_constructor_tu15.hpp"',
        include='#include "gameplay/animation/native_tu15_channel_seek.hpp"\n',
        bridge='halo2::native_channel_seek_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})',
        direct=(), dispatched=('1e3150', '1ce950')),
    '185820': dict(
        pin='7845be5d2957555fa9b01dea4acde4a83089dfcca1e786b0315dcc1b5f82810e',
        unit='void source_run_physics_live_support_tu15(',
        include='#include "physics/runtime/native_tu15_ray_hit_accept.hpp"\n',
        bridge='halo2::native_ray_hit_accept_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v){{run_186c10(v);}},[](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})',
        direct=('186c10',), dispatched=('1d7530',)),
    '13b610': dict(
        pin='12d05e6fa2fa36f8183be5b57fe68957da1aff3e299adb7df2016e8c5890873c',
        unit='void source_run_physics_live_support_tu15(',
        include='#include "rendering/renderer/native_tu15_cluster_visibility.hpp"\n',
        bridge='halo2::native_cluster_visibility_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v){{run_1532a0(v);}},[](auto &v){{run_140ec0(v);}},[](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})',
        direct=('1532a0', '140ec0'), dispatched=('16fd40',)),
    '16e510': dict(
        pin='d9326e6c89fc9b5702dbc6d2b55148c350856be28f5a473b2b00eccb162fb5ef',
        unit='#include "halo2/source_campaign_runtime_tu15.hpp"',
        include='#include "runtime/native_tu15_data_array_restore.hpp"\n',
        bridge='halo2::native_data_array_restore_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})',
        direct=(), dispatched=('32a4e0',)),
    '13dc44': dict(
        pin='f2780f3a23e44c3721cbe7253ba6192ab30ee67f23cee68a4c3edb503cad8399',
        unit='#include "halo2/source_weapon_hud_tu15.hpp"',
        include='#include "gameplay/weapons/native_tu15_hud_weapon_flags.hpp"\n',
        bridge='halo2::native_hud_weapon_flags_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v){{run_10b3d0(v);}},[](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})',
        direct=('10b3d0',), dispatched=('bcdf0', '1e7810')),
    '1d8b90': dict(
        pin='4d229e9c0aa7f4f1f548f134dea6cd043e55ecc4eedeb55ed23a1e93a8a8383a',
        unit='#include "halo2/source_scene_device_constructor_tu15.hpp"',
        include='#include "rendering/renderer/native_tu15_body_matrix.hpp"\n',
        bridge='halo2::native_body_matrix_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v){{run_2e4650(v);}})',
        direct=('2e4650',), dispatched=()),
    '1d9190': dict(
        pin='afca38051ddf86ee1852367385c33ec6929cd3825458f0c3393e946efeee698a',
        unit='#include "halo2/source_scene_device_constructor_tu15.hpp"',
        include='#include "rendering/renderer/native_tu15_body_place.hpp"\n',
        bridge='halo2::native_body_place_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v){{run_2e4650(v);}},[](auto &v){{run_2e58f0(v);}},[](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})',
        direct=('2e4650', '2e58f0'), dispatched=('2e4470', '2e4350')),
    '2e9140': dict(
        pin='a5d50744274aacc02a8580a39defe1fb466f85e0758803b8890b5704438f80e1',
        unit='void source_run_physics_live_support_tu15(',
        include='#include "physics/runtime/native_tu15_shape_ray_hit.hpp"\n',
        bridge='halo2::native_shape_ray_hit_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})',
        direct=(), dispatched=()),
    '315190': dict(
        pin='b302393d9ef3b0eb0c875da140476482956275b1141c880d5e0d40d164af4e94',
        unit='void source_run_physics_live_support_tu15(',
        include='#include "physics/runtime/native_tu15_body_list_ray.hpp"\n',
        bridge='halo2::native_body_list_ray_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})',
        direct=(), dispatched=()),
    '2f20f0': dict(
        pin='61cfa5329d29fa16454d9e287284c64797faedbe3c75ae1a6d6e523db5ef9dc6',
        unit='#include "halo2/source_map_world_support_tu15.hpp"',
        include='#include "physics/runtime/native_tu15_child_agents.hpp"\n',
        bridge='halo2::native_child_agents_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})',
        direct=(), dispatched=('2e8fc0', '2e8cf0', '2e12a0')),
    '1ddea0': dict(
        pin='b6f661f27b404585da04f3c97e6cf917df7b9885e438837835c746de502500aa',
        unit='void source_run_physics_live_support_tu15(',
        include='#include "physics/runtime/native_tu15_rigid_body_build.hpp"\n',
        bridge='halo2::native_rigid_body_build_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v){{run_1de170(v);}},[](auto &v){{run_1dec80(v);}},[](auto &v){{run_1df380(v);}},[](auto &v){{run_1df5b0(v);}},[](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})',
        direct=('1de170', '1dec80', '1df380', '1df5b0'), dispatched=('283450',)),
    '168ca1': dict(
        pin='9242405f09a81c6b3919476a066cc1fbd1567613d6e5f74b6cf1254c4fdc4fdd',
        unit='#include "halo2/source_sandbox_special_tu15.hpp"',
        include='#include "gameplay/players/native_tu15_player_weapon_sync.hpp"\n',
        bridge='halo2::native_player_weapon_sync_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v){{run_150990(v);}},[](auto &v){{v.required(0x168d55u,0x169c46u,false);}},[](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})',
        direct=('150990',), dispatched=('16b16a', 'ce230', '16ad45')),
    '164ef0': dict(
        pin='f3ee5136a759b323cc50d2dde73e1fa657186ecac42bacc9cbc646c9e32d5b76',
        unit='#include "halo2/source_multiplayer_engines_tu15.hpp"',
        include='#include "gameplay/multiplayer/native_tu15_round_timer.hpp"\n',
        bridge='halo2::native_round_timer_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})',
        direct=(), dispatched=('b1e80', '1a8740')),
    '164750': dict(
        pin='451206dd86e5e490e2dca826c4af32a574a2bb1daded3e564ce96f474eebc566',
        unit='#include "halo2/source_multiplayer_engines_tu15.hpp"',
        include='#include "gameplay/multiplayer/native_tu15_players_facing.hpp"\n',
        bridge='halo2::native_players_facing_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})',
        direct=(), dispatched=('bbe00', '1a8f10', '11f7e0')),
    '17bd40': dict(
        pin='c19cef60195474385ca7b4f649f080da8db51cc1df213f1d0a75b33a6c665413',
        unit='#include "halo2/death_cycle_runtime_tu15.hpp"',
        include='#include "gameplay/units/native_tu15_effect_element.hpp"\n',
        bridge='halo2::native_effect_element_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v){{run_17e100(v);}},[](auto &v){{run_17dce0(v);}},[](auto &v){{run_17aeb0(v);}},[](auto &v){{run_176e70(v);}},[](auto &v){{run_177f10(v);}},[](auto &v){{run_17bb10(v);}},[](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})',
        direct=('17e100', '17dce0', '17aeb0', '176e70', '177f10', '17bb10'), dispatched=('158290',)),
    '13b6f0': dict(
        pin='2b5347ba1311dc1afa7d28adc254e708307df7a37d44efa2f7995769d5e5a7a0',
        unit='void source_run_physics_live_support_tu15(',
        include='#include "rendering/renderer/native_tu15_cluster_visibility_update.hpp"\n',
        bridge='halo2::native_cluster_visibility_update_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v){{run_13b610(v);}},[](auto &v){{run_1d1e00(v);}},[](auto &v){{run_140ec0(v);}},[](auto &v){{run_13b590(v);}},[](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})',
        direct=('13b610', '1d1e00', '140ec0', '13b590'), dispatched=()),
    '154270': dict(
        pin='90b0e52adadb64dd2f836ecb8939702c67d28c8dcc7265250a87632c61003245',
        unit='#include "halo2/source_combat_action_tu15.hpp"',
        include='#include "gameplay/units/native_tu15_object_reach.hpp"\n',
        bridge='halo2::native_object_reach_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v){{run_153e10(v);}},[](auto &v){{run_c6920(v);}},[](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})',
        direct=('153e10', 'c6920'), dispatched=('cfc90',)),
    '15e870': dict(
        pin='ba6494a81900768af122f4fbc2643e717d957f1fd94ab94819af7a0d4885da35',
        unit='#include "halo2/source_multiplayer_engines_tu15.hpp"',
        include='#include "gameplay/multiplayer/native_tu15_round_countdown.hpp"\n',
        bridge='halo2::native_round_countdown_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v){{run_164ef0(v);}},[](auto &v){{run_15dd50(v);}},[](auto &v){{v.required(0x15e9dfu,0x15ddc0u,false);}},[](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})',
        direct=('164ef0', '15dd50'), dispatched=('b1a10', '1a87a0')),
    'e79c0': dict(
        pin='3886cc0bdbd063ed4401b12d1f8dc038148237a982271a2e64df13a93649eca9',
        unit='#include "halo2/source_combat_action_tu15.hpp"',
        include='#include "gameplay/units/native_tu15_weapon_trade.hpp"\n',
        bridge='halo2::native_weapon_trade_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v){{run_cd440(v);}},[](auto &v){{run_cdcc0(v);}},[](auto &v){{run_11b560(v);}},[](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})',
        direct=('cd440', 'cdcc0', '11b560'), dispatched=('30bd0', 'cfc90')),
    '1ae7f0': dict(
        pin='acc4068d10b4ad5009ada53484e9d96d38a1f04a640175145d413d0dafd2eb8e',
        unit='#include "halo2/source_combat_action_tu15.hpp"',
        include='#include "gameplay/units/native_tu15_action_candidates.hpp"\n',
        bridge='halo2::native_action_candidates_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v){{run_1aea30(v);}},[](auto &v){{run_1aece0(v);}},[](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})',
        direct=('1aea30', '1aece0'), dispatched=('bad60',)),
    '1adc90': dict(
        pin='e29f882e4b1abb0edc3ccfb2011ee862fc07939c7925df333b8d813806bd1664',
        unit='#include "halo2/source_combat_action_tu15.hpp"',
        include='#include "gameplay/units/native_tu15_weapon_ranges.hpp"\n',
        bridge='halo2::native_weapon_ranges_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v){{run_106160(v);}},[](auto &v){{run_1062a0(v);}},[](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})',
        direct=('106160', '1062a0'), dispatched=('106230',)),
    '1770c0': dict(
        pin='bb4f77bb2e3802c0066ae58acfd0d13734855aa79b1445644ee1933a004dbdba',
        unit='#include "halo2/source_effect_particle_draw_tu15.hpp"',
        include='#include "rendering/effects/native_tu15_effect_elements_draw.hpp"\n',
        bridge='halo2::native_effect_elements_draw_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v){{run_17de60(v);}},[](auto &v){{run_1772c0(v);}},[](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})',
        direct=('17de60', '1772c0'), dispatched=('16ea60', '178070', '3eb10', '158290')),
    '245060': dict(
        pin='34392aedcc1bedf8a0c5d34de249ea5f486634e9a52a852da9e208b59df0b5e8',
        unit='#include "halo2/source_vehicle_director_tu15.hpp"',
        include='#include "gameplay/vehicles/native_tu15_director_aim.hpp"\n',
        bridge='halo2::native_director_aim_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})',
        direct=(), dispatched=('11fa50', 'cd4a0', 'bc200', 'bcdf0', 'bad60', 'bbe00', '144bf0', '175380')),
    'c7dd0': dict(
        pin='28943d59857a772aedf2698b322ab43baa7ae7497dbdb3c8ee0f072f2d905f46',
        unit='void source_run_physics_live_support_tu15(',
        include='#include "gameplay/units/native_tu15_unit_weapon_controls.hpp"\n',
        bridge='halo2::native_unit_weapon_controls_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v,std::uint32_t target){{switch(target){{case 0xe8e10u:run_e8e10(v);break;case 0x116480u:run_116480(v);break;case 0x113190u:run_113190(v);break;case 0xce3a0u:run_ce3a0(v);break;case 0xcaaa0u:run_caaa0(v);break;case 0x105500u:run_105500(v);break;case 0xd3a80u:run_d3a80(v);break;default:throw std::logic_error("Unbound unit weapon controls child");}}}},[](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})',
        direct=('e8e10', '116480', '113190', 'ce3a0', 'caaa0', '105500', 'd3a80'), dispatched=('1164d0', '116400', '116440', '18c000')),
    '113190': dict(
        pin=('1131a28fb1602c3817705fcc836861eadb79cfcc20736b9e61854d088fb55ad4', '72c9336bdbf42b07df6725ea45bd859431d51ad84f090c2347a82c3dc8854af8'),
        unit=('void source_run_physics_live_support_tu15(', '#include "halo2/source_ai_frame_tu15.hpp"'),
        include='#include "gameplay/units/native_tu15_animation_busy.hpp"\n',
        bridge='halo2::native_animation_busy_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v){{run_c9590(v);}})',
        direct=('c9590',), dispatched=()),
    '1f8710': dict(
        pin='80a25c6ccaee30c49ec46d8bb87137dd770814a00403777ec9b1c82e24cfcb9d',
        unit='void source_run_physics_live_support_tu15(',
        include='#include "physics/runtime/native_tu15_platform_carry.hpp"\n',
        bridge='halo2::native_platform_carry_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v,std::uint32_t target){{switch(target){{case 0x1fa110u:run_1fa110(v);break;case 0x1fa1a0u:run_1fa1a0(v);break;case 0x1f8b30u:run_1f8b30(v);break;default:throw std::logic_error("Unbound platform carry child");}}}})',
        direct=('1fa110', '1fa1a0', '1f8b30'), dispatched=()),
    '1618b0': dict(
        pin='1264b1bcb3697235c7e031fbc6b8246ed98e979f763f2bcef0500cf94b2e54c8',
        unit='#include "halo2/source_multiplayer_engines_tu15.hpp"',
        include='#include "gameplay/multiplayer/native_tu15_respawn_status.hpp"\n',
        bridge='halo2::native_respawn_status_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v,std::uint32_t target){{if(target!=0x15be80u)throw std::logic_error("Unbound respawn status child");run_15be80(v);}},[](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})',
        direct=('15be80',), dispatched=('160570',)),
    '17c370': dict(
        pin=('c47474912a00447de3324272014901b69396a265deb7b0c57ba94261aabaf59c', 'd7493907fa7c4e978c8a11c528a33521fdaacd5ebae84700d2679ad16c8da003'),
        unit=('void source_run_physics_live_support_tu15(', '#include "halo2/death_cycle_runtime_tu15.hpp"'),
        include='#include "gameplay/units/native_tu15_effect_follow.hpp"\n',
        bridge='halo2::native_effect_follow_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})',
        direct=(), dispatched=()),
    'cd4a0': dict(
        pin=('e318a21af0a147fcd558af448fb786d7db53e09c916921bfc608f1e62c2fbca9', 'aef9ce4ce0265b71f51da61f8c46c02c7c4a7233b5d45309a2e3e9a8bd6d0264', 'a432ffbefbc3c18de98006c7c28c8ca7da081f78afada0c6da6b23153c48403f'),
        unit=('void source_run_physics_live_support_tu15(', '#include "halo2/source_ai_frame_tu15.hpp"', '#include "halo2/source_sandbox_special_tu15.hpp"'),
        include=('#include "gameplay/units/native_tu15_unit_camera_position.hpp"\n'
                 '#include "physics/runtime/native_tu15_frame_camera_aim.hpp"\n'),
        bridge=(
            'halo2::native_unit_camera_position_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
            '        halo2::native_frame_camera_aim::Route{{\n'
            '            [](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}},\n'
            '            [](auto &v){{run_b1720(v);}},[](auto &v){{run_32ccd8(v);}},\n'
            '            [](auto &v){{run_17f8a0(v);}},[](auto &v){{run_e05d0(v);}}}})',
            'halo2::native_unit_camera_position_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})',
            'halo2::native_unit_camera_position_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
            '        halo2::native_frame_camera_aim::Forwarded{{[](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}}}})'),
        direct=(('e18d0', 'b1720', '32ccd8', '17f8a0', 'e05d0'), (), ()), dispatched=()),
    '17ead0': dict(
        pin='80ef6fca25f8719a1525823f798747fd71e0e57b9d8e0af113f8e630d0e1b36b',
        unit='#include "halo2/source_contrail_geometry_tu15.hpp"',
        include='#include "rendering/effects/native_tu15_contrails_update.hpp"\n',
        bridge='halo2::native_contrails_update_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v,std::uint32_t target){{if(target!=0x17f3d0u)throw std::logic_error("Unbound contrails update child");run_17f3d0(v);}},[](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})',
        direct=('17f3d0',), dispatched=('16ea60', 'bcb70', '17ef70', '17eed0', '17ee10', '17f710', '16e8a0')),
    '14d790': dict(
        pin=('ad0f981f736f4e00865410020e6a947c14e3eb8575d2fb32a3455102c8f521d2', '40693a428aa47cb054967b1ed33b68874fce345390e02cb8ec97523896a47152'),
        unit=('void source_run_physics_live_support_tu15(', '#include "halo2/source_map_world_support_tu15.hpp"', '#include "halo2/source_model_render_tu15.hpp"', '#include "halo2/source_combat_action_tu15.hpp"'),
        include='#include "physics/runtime/native_tu15_point_surface.hpp"\n',
        bridge='halo2::native_point_surface_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})',
        direct=(), dispatched=()),
    '1de8e0': dict(
        pin='18394007604f209650774e5e47a42d62c47a1af94f0add2e79fb503ac9be3b25',
        unit='void source_run_physics_live_support_tu15(',
        include='#include "physics/runtime/native_tu15_group_flood.hpp"\n',
        bridge='halo2::native_group_flood_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v,std::uint32_t target){{if(target==0xdda90u)run_dda90(v);else if(target==0xdda10u)run_dda10(v);else run_1de8e0(v);}})',
        direct=('dda90', 'dda10', '1de8e0'), dispatched=()),
    '1538b0': dict(
        pin='9709e35a615ff776497974281e00e53385959911df828f06e6d0872413c6eafd',
        unit='#include "halo2/source_multiplayer_engines_tu15.hpp"',
        include='#include "gameplay/units/native_tu15_item_pickup.hpp"\n',
        bridge='halo2::native_item_pickup_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v,std::uint32_t target){{switch(target){{case 0x104d30u:run_104d30(v);break;case 0x197e9du:run_197e9d(v);break;case 0xcf080u:run_cf080(v);break;case 0x197e11u:run_197e11(v);break;case 0x161320u:run_161320(v);break;case 0xcf060u:run_cf060(v);break;case 0x13b360u:run_13b360(v);break;default:run_153850(v);break;}}}},[](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})',
        direct=('104d30', '197e9d', 'cf080', '197e11', '161320', 'cf060', '13b360', '153850'),
        dispatched=('c6920', 'bcdf0', '1549d0', 'cfc90', 'b3140', 'e8e50')),
    '1700e0': dict(
        pin='60104963fe3780a1a4ffb1116e2d410f67087d8e86b41f25d00784239a5f0b43',
        unit='void source_run_physics_live_support_tu15(',
        include='#include "physics/runtime/native_tu15_permutation_choice.hpp"\n',
        bridge='halo2::native_permutation_choice_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v,std::uint32_t target){{if(target==0x170930u)run_170930(v);else run_170b40(v);}})',
        direct=('170930', '170b40'), dispatched=()),
    '14d410': dict(
        pin=('3dac428fbb1027e4d60ae9b3862c7e72b28011574d20b037f950f5b7103cf2b7', '3e56ff0f4007f18a7c4b5b1768ebde97966c8b3f5104b5df013a3e560566b403'),
        unit=('void source_run_physics_live_support_tu15(', '#include "halo2/source_model_render_tu15.hpp"', '#include "halo2/source_combat_action_tu15.hpp"'),
        include='#include "physics/runtime/native_tu15_object_point_surface.hpp"\n',
        bridge='halo2::native_object_point_surface_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})',
        direct=(), dispatched=()),
    '1115d0': dict(
        pin='4f97bea12c27e069a06b4e713c631d924b25bc231bbf2147d516322d971271fb',
        unit='void source_run_physics_live_support_tu15(',
        include='#include "physics/runtime/native_tu15_unit_state_change.hpp"\n',
        bridge='halo2::native_unit_state_change_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v,std::uint32_t target){{if(target==0x111d10u)run_111d10(v);else run_1d6430(v);}})',
        direct=('111d10', '1d6430'), dispatched=()),
    '1adf60': dict(
        pin='aef9b0753a14a15a7eb12aa48d0eb5fff29e3b67dbb9ea5c65fd102e14a9e791',
        unit='#include "halo2/source_combat_action_tu15.hpp"',
        include='#include "physics/runtime/native_tu15_aim_choice.hpp"\n',
        bridge='halo2::native_aim_choice_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v,std::uint32_t target){{if(target==0x1ae090u)run_1ae090(v);else if(target==0x32b560u)run_32b560(v);else run_1af3e0(v);}},[](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})',
        direct=('1ae090', '32b560', '1af3e0'), dispatched=('32a660', '14cdb0')),
    '1139d0': dict(
        pin='34cca14f44f52fc0c442908db00696f30ed785ccccbcba21e6a6f1d0e9e46f29',
        unit='void source_run_physics_live_support_tu15(',
        include='#include "gameplay/units/native_tu15_unit_aim_enabled.hpp"\n',
        bridge='halo2::native_unit_aim_enabled_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v,std::uint32_t target){{if(target==0xc9550u)run_c9550(v);else run_113c70(v);}})',
        direct=('c9550', '113c70'), dispatched=()),
    '15d890': dict(
        pin='0c014c91309c66b46211f4952e4cbd1869318b7ba649a5a9629a7f4576a9015d',
        unit='#include "halo2/source_multiplayer_engines_tu15.hpp"',
        include='#include "gameplay/multiplayer/native_tu15_item_points.hpp"\n',
        bridge='halo2::native_item_points_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v,std::uint32_t target){{if(target==0x15ba10u)run_15ba10(v);else if(target==0x15d670u)run_15d670(v);else run_161ae0(v);}},[](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})',
        direct=('15ba10', '15d670', '161ae0'), dispatched=('15cab0', '15d4f0', 'd9110')),
    'd2bd0': dict(
        pin='1ec0d98e5d8fc2c8f4b5dd1a92df6e8ce3877feb1407452b3669cd11951855ea',
        unit='void source_run_physics_live_support_tu15(',
        include='#include "physics/runtime/native_tu15_rider_iterator.hpp"\n',
        bridge='halo2::native_rider_iterator_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '4a7b0': dict(
        pin='e6ec12a15c7a4ecf23a389ffee5669c9691773691c6cc2b2cbe0ecc713ff85b3',
        unit='#include "halo2/source_shadow_frame_tu15.hpp"',
        include='#include "rendering/shadows/native_tu15_shadow_record_merge.hpp"\n',
        bridge='halo2::native_shadow_record_merge_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '4ac20': dict(
        pin='99d8112f9aa2877cb88c13a7460476e8bfbe658b567c404967ef7eafc1e5a4cf',
        unit='#include "halo2/source_shadow_frame_tu15.hpp"',
        include='#include "rendering/shadows/native_tu15_shadow_schedule.hpp"\n',
        bridge='halo2::native_shadow_schedule_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v,std::uint32_t){{run_4b150(v);}})',
        direct=('4b150',), dispatched=()),
    '1efd60': dict(
        pin='35f9b1ba810328a527757499d335ffcd5c05f24de3629a64fcadaa0f2508c49d',
        unit='#include "halo2/source_multiplayer_engines_tu15.hpp"',
        include='#include "gameplay/multiplayer/native_tu15_action_allowed.hpp"\n',
        bridge='halo2::native_action_allowed_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v,std::uint32_t target){{switch(target){{case 0x1f1160u:run_1f1160(v);break;case 0x1efd10u:run_1efd10(v);break;case 0x1efcc0u:run_1efcc0(v);break;case 0x1ac79bu:run_1ac79b(v);break;case 0x1ac595u:run_1ac595(v);break;case 0xcad40u:run_cad40(v);break;case 0x165a50u:run_165a50(v);break;case 0x536e0u:run_536e0(v);break;case 0x1060a0u:run_1060a0(v);break;default:run_1060e0(v);break;}}}},[](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})',
        direct=('1f1160', '1efd10', '1efcc0', '1ac79b', '1ac595', 'cad40', '165a50', '536e0', '1060a0', '1060e0'),
        dispatched=('13f620', 'ce230', 'd2ad0', 'd2b00', '161530', 'bcdf0', '1055f0', '105fd0')),
    '1ddbf0': dict(
        pin='1b0c6e7fc6752649e9e523e3f6a63e5d8d5c9546774fd2d2b5b9aa0b06883ecc',
        unit='void source_run_physics_live_support_tu15(',
        include='#include "physics/runtime/native_tu15_physics_groups.hpp"\n',
        bridge='halo2::native_physics_groups_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v,std::uint32_t target){{switch(target){{case 0x212c70u:run_212c70(v);break;case 0x184920u:run_184920(v);break;case 0x1ddea0u:run_1ddea0(v);break;case 0x1d8330u:run_1d8330(v);break;default:run_1ded80(v);break;}}}},[](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})',
        direct=('212c70', '184920', '1ddea0', '1d8330', '1ded80'),
        dispatched=('32a660', '2e31e0')),
    '106160': dict(
        pin=('a3ef2da841f89cb635e0e36d1f1384cd03d5745b0f9a8b166174eba9f13d3375',
             'aeb6c8c7d52807e381af27b2738151dfffbe349630d288ee016f0b4aaf227f9d'),
        unit=('#include "halo2/source_vehicle_director_tu15.hpp"',
              '#include "halo2/source_combat_action_tu15.hpp"'),
        include='#include "gameplay/vehicles/native_tu15_weapon_magnification.hpp"\n',
        bridge=(
            'halo2::native_weapon_magnification_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v){{run_37cde8(v);}})',
            'halo2::native_weapon_magnification_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v){{dispatch(v,0x37cde8u,0x10620du,false);}})'),
        direct=(('37cde8',), ()), dispatched=((), ('37cde8',))),
    'cad60': dict(
        pin='0f563fc25d6f2ba8ac54be5c2a78653a2197a3b3f97e85752671fac06a9aeb0a',
        unit='#include "halo2/source_vehicle_director_tu15.hpp"',
        include='#include "gameplay/vehicles/native_tu15_zoom_factor.hpp"\n',
        bridge='halo2::native_zoom_factor_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v){{run_106160(v);}},[](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})',
        direct=('106160',), dispatched=('106040',)),
    '145560': dict(
        pin=('6ab5af55d5cce6547098d13f85c4169b2dc1364b50c382161698df28bac38169',
             '3ce39c1046f43fec27fe7f65c35755ca56024dcdae65bdebd4ec4e2377171b62'),
        unit=('#include "halo2/source_scene_device_constructor_tu15.hpp"',
              'void source_run_physics_live_support_tu15(',
              '#include "halo2/source_ai_frame_tu15.hpp"',
              '#include "halo2/source_effect_particle_frame_tu15.hpp"'),
        include='#include "rendering/renderer/native_tu15_transform_product.hpp"\n',
        bridge='halo2::native_transform_product_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '1e1010': dict(
        pin='e4a5880ae1825864f3b618ca77c4ed6376784b699391d5f6d3db899320ba12e8',
        unit=('#include "halo2/source_scene_device_constructor_tu15.hpp"',
              '#include "halo2/source_map_world_support_tu15.hpp"'),
        include='#include "rendering/renderer/native_tu15_vector_normalize.hpp"\n',
        bridge='halo2::native_vector_normalize_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '13de70': dict(
        pin=('2a4e7ff7446cc6e03d11146f2a8284591ca8fedfed3e2e05eddaa30aa2e7fb53',
             '30b54323490595e92005ba74229fe44029732c6c3b6c3be7e4bf9397a0f69343'),
        unit=('void source_run_physics_live_support_tu15(',
              '#include "halo2/source_lens_draw_tu15.hpp"'),
        include='#include "core/native_tu15_authored_function_bridge.hpp"\n',
        bridge=('halo2::native_authored_function_detail::bridge(s,'
                '[](auto &v){{return {reference}(v);}},'
                '[](std::uint32_t target,auto image){{return canonical_branch(target,image);}})'),
        direct=('17f8a0', '17f790'), dispatched=('13e9a0', '37cde8'),
        continuations=('13dee5', '13df3f', '13e035', '13e0ed', '13e146', '13e2a2')),
    '24ffe0': dict(
        pin='d7a7db231757a5b1b53cd64e94ab7f961a0b96e8925a7c84eabe7de084fbaf32',
        unit=('#include "halo2/source_effect_particle_frame_tu15.hpp"',
              '#include "halo2/death_cycle_runtime_tu15.hpp"',
              '#include "halo2/source_combat_action_tu15.hpp"'),
        include='#include "rendering/effects/native_tu15_particle_property.hpp"\n',
        bridge=('halo2::native_particle_property_detail::bridge(s,[](auto &v){{{reference}(v);}},'
                '[](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})'),
        direct=(), dispatched=('13de70',)),
    '2e56a0': dict(
        pin='1ea0b38005d365cc7c2651dbe8034b374cf85186eef1e2c2414e2692f96a325b',
        unit='#include "halo2/source_scene_device_constructor_tu15.hpp"',
        include='#include "rendering/renderer/native_tu15_quaternion_relative_product.hpp"\n',
        bridge=('halo2::native_quaternion_relative_product_detail::bridge(s,[](auto &v){{{reference}(v);}},'
                '[](long double value,std::uint16_t &status){{return native_single_spill(value,status);}})'),
        direct=(), dispatched=()),
    '1e14f0': dict(
        pin=('2a1d7ae16c8c3729457e31eb07c23462fc021febcc32289123b3685d8def415f',
             'effba6d94cdc77560a54d9ef63cccbf9adb6daa54f2c7a3780b5f74a0f52a34b'),
        unit=('#include "halo2/source_ai_actor_tu15.hpp"',
              '#include "halo2/source_ai_frame_tu15.hpp"',
              'void source_run_physics_live_support_tu15('),
        include='#include "gameplay/units/native_tu15_animation_fade_start.hpp"\n',
        bridge='halo2::native_animation_fade_start_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '19ae70': dict(
        pin='24e6d20d3b1bae777542f1978ae5fa2a2d9da86c3098fc006e8f4896285cc373',
        unit='#include "halo2/source_player_departure_tu15.hpp"',
        include='#include "gameplay/units/native_tu15_departure_remap.hpp"\n',
        bridge='halo2::native_departure_remap_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v){{run_32a660(v);}},[](auto &v){{run_19dd10(v);}})',
        direct=('32a660', '19dd10'), dispatched=()),
    '1ce8d0': dict(
        pin='3a44e9316afdca256ca9565edf550e41e155a8e6f6f2416d05484c5ce20c5000',
        unit='#include "halo2/source_scene_device_constructor_tu15.hpp"',
        include='#include "gameplay/units/native_tu15_animation_fraction.hpp"\n',
        bridge='halo2::native_animation_fraction_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v,std::uint32_t target,std::uint32_t site,bool tail){{dispatch(v,target,site,tail);}})',
        direct=(), dispatched=('1e3150', '1ce810')),
    'bd8b0': dict(
        pin=('301fafb17dd346261724c3d7396b98122b0ed1c8b96f1a86eba92c863ff32323',
             'a440e1b70b424cd6e4aca83899d13c81ffa4c8cc6cfa733f056d355e08cc58b9'),
        unit=('void source_run_physics_live_support_tu15(',
              '#include "halo2/source_combat_action_tu15.hpp"'),
        include='#include "physics/runtime/native_tu15_object_type_broadcast.hpp"\n',
        bridge=('halo2::native_object_type_broadcast_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}},\n'
                '        [](auto &v){{run_10dfa0(v);}})'),
        direct=('10dfa0',), dispatched=('bcee0',)),
    '4efa0': dict(
        pin='972bb2060727e2a50f809bdf9d5005a309aab5ac0461369a4d07cad53bd64979',
        unit=('#include "halo2/source_effect_particle_frame_tu15.hpp"',
              '#include "halo2/source_combat_action_tu15.hpp"'),
        include='#include "rendering/effects/native_tu15_vector3_normalize.hpp"\n',
        bridge=('halo2::native_vector3_normalize_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](long double value,std::uint16_t &status){{return native_single_spill(value,status);}})'),
        direct=(), dispatched=()),
    '307b50': dict(
        pin='c552b8a086e0ba82f2d99059eba4a2ea76af3a6cb02cd3ce955839241f99cee7',
        unit='void source_run_physics_live_support_tu15(',
        include='#include "physics/runtime/native_tu15_plane_slab_raycast.hpp"\n',
        bridge='halo2::native_plane_slab_raycast_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '20fbb0': dict(
        pin='66bb98c30fbcc708273576919c1747227cb58814d433942c0cdca0f8723fd04f',
        unit='void source_run_physics_live_support_tu15(',
        include='#include "physics/runtime/native_tu15_havok_contact_effect.hpp"\n',
        bridge=('halo2::native_havok_contact_effect_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}},\n'
                '        [](auto &v){{run_230e40(v);}})'),
        direct=('230e40',), dispatched=('1dd710', '230f60', '20fcb0', '1dd7b0', '22cea0', '20d940')),
    '185670': dict(
        pin='7d418769d9cb29a5c793ee65761160b0b4940c73b15c58d594277a6398b7f5d4',
        unit='void source_run_physics_live_support_tu15(',
        include='#include "physics/runtime/native_tu15_havok_swept_sphere_cast.hpp"\n',
        bridge=('halo2::native_havok_swept_sphere_cast_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}},\n'
                '        [](auto &v){{run_315190(v);}})'),
        direct=('315190',), dispatched=('32b3d6', '32b3c5')),
    'd05a0': dict(
        pin='d755ec071a0fb4678c25ec4cf1ec87fffa1dda6aa107f81798fdcc745331b2a7',
        unit='void source_run_physics_live_support_tu15(',
        include='#include "physics/runtime/native_tu15_unit_acceleration_update.hpp"\n',
        bridge=('halo2::native_unit_acceleration_update_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v){{run_e65a0(v);}},[](auto &v){{run_d35c0(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})'),
        direct=('e65a0', 'd35c0'), dispatched=('13b360',)),
    'e18d0': dict(
        pin=('d4d081370d8875cf9f0b578f0990ab1ac6e2d5c0e1406b95a9bbceb27ec02498',
             '3c36e2fed44620351d785c42f8379b02994362fe14673384a424b7b9f4dc4215'),
        unit=('void source_run_physics_live_support_tu15(',
              '#include "halo2/source_ai_frame_tu15.hpp"'),
        include='#include "physics/runtime/native_tu15_unit_aim_correction.hpp"\n',
        bridge=(
            'halo2::native_unit_aim_correction_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
            '        [](auto &v){{run_b1720(v);}},[](auto &v){{run_32ccd8(v);}},[](auto &v){{run_17f8a0(v);}},\n'
            '        [](auto &v){{run_e05d0(v);}},\n'
            '        [](long double value,std::uint16_t &){{return halo2::physics_step_detail::u(halo2::physics_step_detail::spill(value));}},false)',
            'halo2::native_unit_aim_correction_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
            '        [](auto &v){{run_b1720(v);}},[](auto &v){{run_32ccd8(v);}},[](auto &v){{run_17f8a0(v);}},\n'
            '        [](auto &v){{dispatch(v,0xe05d0u,0xe19e2u,false);}},\n'
            '        [](long double value,std::uint16_t &status){{return native_single_spill(value,status);}},true)'),
        direct=(('b1720', '32ccd8', '17f8a0', 'e05d0'), ('b1720', '32ccd8', '17f8a0')),
        dispatched=((), ('e05d0',))),
    '16b4e8': dict(
        pin='e8697e97f8edcacb70c736815f30873c62c82d13801588b4482cd881b9f4287a',
        unit='#include "halo2/source_sandbox_special_tu15.hpp"',
        include='#include "gameplay/objects/native_tu15_sandbox_object_attachment.hpp"\n',
        bridge=('halo2::native_sandbox_object_attachment_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}},\n'
                '        [](auto &v,std::uint32_t target){{switch(target){{case 0x144cb0u:run_144cb0(v);break;case 0x1d3f90u:run_1d3f90(v);break;case 0x1e11b0u:run_1e11b0(v);break;case 0x1e5a50u:run_1e5a50(v);break;default:throw std::logic_error("Unbound 16b4e8 direct child");}}}},\n'
                '        [](long double value,std::uint16_t &status){{return native_single_spill(value,status);}})'),
        direct=('144cb0', '1d3f90', '1e11b0', '1e5a50'),
        dispatched=('11e060', '145560', '1e1390', '1e1620', 'b87b0', 'cfb40')),
    'cdf30': dict(
        pin=('880fe8e840d6f63e565b0c24d79fc5f04d70bd659b31a13537283ab14c9cb168',
             'f4ba78b30c4a18278c28aa22a7094c70226b97f7e842caba9cc3448a93e438b0'),
        unit=('void source_run_physics_live_support_tu15(',
              '#include "halo2/source_ai_frame_tu15.hpp"'),
        include=('#include "physics/runtime/native_tu15_unit_facing_clamp.hpp"\n'
                 '#include "physics/runtime/native_tu15_frame_facing_basis.hpp"\n'),
        bridge=(
            'halo2::native_unit_facing_clamp_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
            '        [](auto &v,std::uint32_t target,std::uint32_t site){{switch(target){{case 0xbbff0u:run_bbff0(v);break;case 0x30bd0u:run_30bd0(v);break;case 0x11f9c0u:run_11f9c0(v);break;\n'
            '            default:if(!halo2::native_frame_facing_basis::invoke(v,target,site))dispatch(v,target,site,false);break;}}}},\n'
            '        [](long double value,std::uint16_t &){{return halo2::physics_step_detail::u(halo2::physics_step_detail::spill(value));}},false)',
            'halo2::native_unit_facing_clamp_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
            '        [](auto &v,std::uint32_t target,std::uint32_t site){{switch(target){{case 0xbbff0u:run_bbff0(v);break;case 0x30bd0u:run_30bd0(v);break;case 0x144bf0u:run_144bf0(v);break;default:dispatch(v,target,site,false);break;}}}},\n'
            '        [](long double value,std::uint16_t &status){{return native_single_spill(value,status);}},true)'),
        direct=(('bbff0', '30bd0', '11f9c0'), ('bbff0', '30bd0', '144bf0')),
        dispatched=(('144bf0',), ('11f9c0',))),
    '185190': dict(
        pin='522be5bc56fe772a8890f7a6b9fbbcfe8cf40d2ea06d5474be63c8ad1070e470',
        unit='void source_run_physics_live_support_tu15(',
        include='#include "physics/runtime/native_tu15_physics_capsule_sweep.hpp"\n',
        bridge=('halo2::native_physics_capsule_sweep_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}},\n'
                '        [](auto &v,std::uint32_t target){{switch(target){{case 0x14ce30u:run_14ce30(v);break;case 0x184c50u:run_184c50(v);break;case 0x186c10u:run_186c10(v);break;default:throw std::logic_error("Unbound 185190 direct child");}}}})'),
        direct=('14ce30', '184c50', '186c10'),
        dispatched=('185a00', '1d7530', '1d75b0', '1f66d0')),
    'f8bd0': dict(
        pin='360d779967c5d460fb8858959a86aeb87dd14c0bf84082fc4344f5a24653c146',
        unit='void source_run_physics_live_support_tu15(',
        include='#include "physics/runtime/native_tu15_vehicle_suspension_update.hpp"\n',
        bridge=('halo2::native_vehicle_suspension_update_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}},\n'
                '        [](auto &v,std::uint32_t target){{switch(target){{case 0x121e30u:run_121e30(v);break;case 0x16bda0u:run_16bda0(v);break;case 0x185670u:run_185670(v);break;case 0x18be50u:run_18be50(v);break;case 0x1e5160u:run_1e5160(v);break;case 0xbad60u:run_bad60(v);break;default:throw std::logic_error("Unbound f8bd0 direct child");}}}})'),
        direct=('121e30', '16bda0', '185670', '18be50', '1e5160', 'bad60'),
        dispatched=('bda50',)),
    '1ede60': dict(
        pin='5c8275440627d981d2580842538a468aad76f20f6baa4483df3b3e068c3c74c8',
        unit='void source_run_physics_live_support_tu15(',
        include='#include "physics/runtime/native_tu15_character_physics_input.hpp"\n',
        bridge=('halo2::native_character_physics_input_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target){{if(target==0x1d5970u)run_1d5970(v);else throw std::logic_error("Unbound 1ede60 direct child");}})'),
        direct=('1d5970',),
        dispatched=()),
    '1f9c80': dict(
        pin='38f3c6c2092f360ee2fcf8624f16bb09245f4d8a3ddbf6e4aacf3b36d6793608',
        unit='void source_run_physics_live_support_tu15(',
        include='#include "physics/runtime/native_tu15_character_ground_contact.hpp"\n',
        bridge=('halo2::native_character_ground_contact_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}},\n'
                '        [](auto &v,std::uint32_t target){{switch(target){{case 0x122b60u:run_122b60(v);break;case 0x1fa510u:run_1fa510(v);break;default:throw std::logic_error("Unbound 1f9c80 direct child");}}}})'),
        direct=('122b60', '1fa510'),
        dispatched=('1d9ec0', '1fa0b0')),
    'bec50': dict(
        pin='c33a359d00efd32c31bc1f825204c9d31db9f55f65b5d043eea36e27584f0889',
        unit='void source_run_physics_live_support_tu15(',
        include='#include "gameplay/objects/native_tu15_object_function_input_eval.hpp"\n',
        bridge=('halo2::native_object_function_input_eval_detail::bridge(s,[&](auto &v){{halo2::SourceEffectCompiledSymbolsTu15 compiled_symbols_lease{{v.memory,s.memory}};{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target){{switch(target){{case 0x15b2d0u:run_15b2d0(v);break;case 0xbac00u:run_bac00(v);break;case 0xbe9a0u:run_be9a0(v);break;case 0xbeaa0u:run_beaa0(v);break;case 0xbeb00u:run_beb00(v);break;case 0xbeb40u:run_beb40(v);break;case 0xbeb90u:run_beb90(v);break;case 0xbebe0u:run_bebe0(v);break;case 0xc1f90u:run_c1f90(v);break;case 0xc3910u:run_c3910(v);break;default:throw std::logic_error("Unbound bec50 direct child");}}}},\n'
                '        [](const auto &m,std::uint32_t pc,std::uint32_t orig){{return source_object_function_compiled_symbol_tu15(m,pc,orig);}})'),
        direct=('15b2d0', 'bac00', 'be9a0', 'beaa0', 'beb00', 'beb40', 'beb90', 'bebe0', 'c1f90', 'c3910'),
        dispatched=()),
    '1fa510': dict(
        pin='0e6fb08ae949fc82f5807b30f94a16629c416e27085937f0b36831e15b3c2a7d',
        unit='void source_run_physics_live_support_tu15(',
        include='#include "physics/runtime/native_tu15_character_surface_slide.hpp"\n',
        bridge=('halo2::native_character_surface_slide_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target){{switch(target){{case 0x10f080u:run_10f080(v);break;case 0x1fb120u:run_1fb120(v);break;case 0x1fad40u:run_1fad40(v);break;default:throw std::logic_error("Unbound 1fa510 direct child");}}}})'),
        direct=('10f080', '1fb120', '1fad40'),
        dispatched=()),
    '17c710': dict(
        pin='394c5cfaab6d7d29ac52a2680e2bee592b2822ac5cc5c0463bfc1573aff0c904',
        unit='#include "halo2/source_lens_flare_tu15.hpp"',
        include='#include "rendering/effects/native_tu15_effect_attachment_submit.hpp"\n',
        bridge=('halo2::native_effect_attachment_submit_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}},\n'
                '        [](auto &v,std::uint32_t target){{switch(target){{case 0x3e9b0u:run_3e9b0(v);break;case 0x2db80u:run_2db80(v);break;default:throw std::logic_error("Unbound 17c710 direct child");}}}})'),
        direct=('3e9b0', '2db80'),
        dispatched=('158290', '17dce0', '17dd50', '17f8a0', '42840', 'c6120')),
    '1d46a0': dict(
        pin=('602d20bae40355b1f48a38d81afd7f8c05d9c2237d7ed9fe06c5f1d948f09a4e',
             '300f6aa1cfb18f586141579fa6cd366077f5414774800bc3689b55688c31a771',
             'd7b7055b642ef7c711074f8b9d3445b6a0b9edfc3448424ec544c73c473c3fa6'),
        unit=('void source_run_physics_live_support_tu15(',
              '#include "halo2/source_ai_frame_tu15.hpp"',
              '#include "halo2/source_ai_actor_tu15.hpp"'),
        include='#include "gameplay/animation/native_tu15_animation_mode_resolve.hpp"\n',
        bridge=(('halo2::native_animation_mode_resolve_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                 '        [](auto &v,std::uint32_t,std::uint32_t){{run_1e33d0(v);}},\n'
                 '        [](auto &v,std::uint32_t target){{switch(target){{case 0x1d45a0u:run_1d45a0(v);break;case 0x1e3420u:run_1e3420(v);break;case 0x1e5810u:run_1e5810(v);break;case 0x126200u:run_126200(v);break;default:throw std::logic_error("Unbound 1d46a0 direct child");}}}})'),
                ('halo2::native_animation_mode_resolve_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                 '        [](auto &v,std::uint32_t,std::uint32_t){{run_1e33d0(v);}},\n'
                 '        [](auto &v,std::uint32_t target){{switch(target){{case 0x1d45a0u:run_1d45a0(v);break;case 0x1e3420u:run_1e3420(v);break;case 0x1e5810u:run_1e5810(v);break;case 0x126200u:run_126200(v);break;default:throw std::logic_error("Unbound 1d46a0 direct child");}}}})'),
                ('halo2::native_animation_mode_resolve_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                 '        [](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}},\n'
                 '        [](auto &v,std::uint32_t target){{switch(target){{case 0x1d45a0u:run_1d45a0(v);break;case 0x1e3420u:run_1e3420(v);break;case 0x1e5810u:run_1e5810(v);break;case 0x126200u:run_126200(v);break;default:throw std::logic_error("Unbound 1d46a0 direct child");}}}})')),
        direct=(('1d45a0', '1e3420', '1e33d0', '1e5810', '126200'),
                ('1d45a0', '1e3420', '1e33d0', '1e5810', '126200'),
                ('1d45a0', '1e3420', '1e5810', '126200')),
        dispatched=((), (), ('1e33d0',))),
    '30a020': dict(
        pin='ad133f8cd9301d17e9aa61ad1d76cd8d06a04198997b30ddc8bda055eacc708c',
        unit='void source_run_physics_live_support_tu15(',
        include='#include "physics/runtime/native_tu15_mopp_oriented_aabb_query.hpp"\n',
        bridge=('halo2::native_mopp_oriented_aabb_query_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})'),
        direct=(),
        dispatched=('309940',)),
    '2b9f0': dict(
        pin='9427ed633f9e8aefbc3060b3817fb90fc7afa86e528c15c2a164feee1e7bdfa6',
        unit='#include "halo2/source_texture_camera_producer_tu15.hpp"',
        include='#include "rendering/world/native_tu15_texture_camera_submit.hpp"\n',
        bridge=('halo2::native_texture_camera_submit_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}},\n'
                '        [](auto &v,std::uint32_t site){{v.required(site,0x2fd70u,false);}},\n'
                '        [](auto &v,std::uint32_t target){{switch(target){{case 0x3d2b0u:run_3d2b0(v);break;case 0x3ea50u:run_3ea50(v);break;case 0x13c00u:run_13c00(v);break;default:throw std::logic_error("Unbound 2b9f0 direct child");}}}})'),
        direct=('3d2b0', '3ea50', '13c00'),
        dispatched=('c35d0', '132b0', '1be90', '158b70', '2c390', '3fd60', '2b970', '13660', '15350', '15660', '1977ab', '40880', '14a62e')),
    'df880': dict(
        pin='e357f5349a743c0b88ebd573010e77e4e0c42b8e5fe917dda7eec2e317e6f9a4',
        unit='void source_run_physics_live_support_tu15(',
        include='#include "gameplay/units/native_tu15_unit_activity_update.hpp"\n',
        bridge=('halo2::native_unit_activity_update_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}},\n'
                '        [](auto &v,std::uint32_t target){{switch(target){{'
                'case 0xbcf70u:run_bcf70(v);break;case 0xe52d0u:run_e52d0(v);break;case 0xe7e80u:run_e7e80(v);break;'
                'case 0xe58d0u:run_e58d0(v);break;case 0xe5c50u:run_e5c50(v);break;case 0x1494f0u:run_1494f0(v);break;'
                'case 0xe8e10u:run_e8e10(v);break;case 0x30bd0u:run_30bd0(v);break;case 0xdf820u:run_df820(v);break;'
                'case 0xe2720u:run_e2720(v);break;case 0xdeae0u:run_deae0(v);break;case 0x1edda0u:run_1edda0(v);break;'
                'case 0xe4a40u:run_e4a40(v);break;case 0xe3440u:run_e3440(v);break;case 0xe61e0u:run_e61e0(v);break;'
                'case 0xe65a0u:run_e65a0(v);break;case 0xe6620u:run_e6620(v);break;case 0xe69a0u:run_e69a0(v);break;'
                'case 0xe6b30u:run_e6b30(v);break;case 0xe71a0u:run_e71a0(v);break;case 0xe06e0u:run_e06e0(v);break;'
                'case 0xb7e50u:run_b7e50(v);break;case 0x113d30u:run_113d30(v);break;'
                'default:throw std::logic_error("Unbound df880 direct child");}}}})'),
        direct=('bcf70', 'e52d0', 'e7e80', 'e58d0', 'e5c50', '1494f0', 'e8e10', '30bd0', 'df820', 'e2720', 'deae0',
                '1edda0', 'e4a40', 'e3440', 'e61e0', 'e65a0', 'e6620', 'e69a0', 'e6b30', 'e71a0', 'e06e0', 'b7e50', '113d30'),
        dispatched=('116520', 'bda50', 'e8d80')),
    '135ea0': dict(
        pin='def85094278df796545199dc04efafbcf2c7df61d1c132aa24b8c70190f854a5',
        unit='#include "halo2/source_shadow_frame_tu15.hpp"',
        include='#include "rendering/shadows/native_tu15_shadow_cluster_light_submit.hpp"\n',
        bridge=('halo2::native_shadow_cluster_light_submit_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target){{switch(target){{case 0x135e00u:run_135e00(v);break;case 0x2cbd0u:run_2cbd0(v);break;default:throw std::logic_error("Unbound 135ea0 direct child");}}}})'),
        direct=('135e00', '2cbd0'),
        dispatched=()),
    'e6b30': dict(
        pin='960e63812fcf445ff12a9f6e69012819b8dce18dff253ffa612b2340a449c62d',
        unit='void source_run_physics_live_support_tu15(',
        include='#include "gameplay/units/native_tu15_unit_airborne_scream.hpp"\n',
        bridge=('halo2::native_unit_airborne_scream_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target){{switch(target){{case 0xbc200u:run_bc200(v);break;case 0xe72e0u:run_e72e0(v);break;default:throw std::logic_error("Unbound e6b30 direct child");}}}})'),
        direct=('bc200', 'e72e0'),
        dispatched=()),
    'e69a0': dict(
        pin='81ab06448f0dc20f46f4360a8ab31be2756284a24dd09e6eaacecffc5d28f127',
        unit='void source_run_physics_live_support_tu15(',
        include='#include "gameplay/units/native_tu15_unit_ping_state_update.hpp"\n',
        bridge=('halo2::native_unit_ping_state_update_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}},\n'
                '        [](auto &v,std::uint32_t target){{if(target==0xe72e0u)run_e72e0(v);else throw std::logic_error("Unbound e69a0 direct child");}})'),
        direct=('e72e0',),
        dispatched=('111a20',)),
    'e5c50': dict(
        pin='477c9f7b931324f8a75b560756bbf26bb911e73594c41440a8ab68afb9113f64',
        unit='void source_run_physics_live_support_tu15(',
        include='#include "gameplay/units/native_tu15_unit_falling_damage_update.hpp"\n',
        bridge=('halo2::native_unit_falling_damage_update_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}},\n'
                '        [](auto &v,std::uint32_t target){{switch(target){{'
                'case 0xbc200u:run_bc200(v);break;case 0xdfe30u:run_dfe30(v);break;case 0x10eeb0u:run_10eeb0(v);break;'
                'case 0xd8bb0u:run_d8bb0(v);break;case 0xda0d0u:run_da0d0(v);break;case 0xb1870u:run_b1870(v);break;'
                'case 0xba570u:run_ba570(v);break;'
                'default:throw std::logic_error("Unbound e5c50 direct child");}}}})'),
        direct=('bc200', 'dfe30', '10eeb0', 'd8bb0', 'da0d0', 'b1870', 'ba570'),
        dispatched=('158690', 'd8c20')),
    'e61e0': dict(
        pin='d10ef641a6c2370c220ddbf2beecbf61ade2541198094a3d0b88ed4ae2f8d8e2',
        unit='void source_run_physics_live_support_tu15(',
        include='#include "gameplay/units/native_tu15_unit_airborne_anim_update.hpp"\n',
        bridge=('halo2::native_unit_airborne_anim_update_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}},\n'
                '        [](auto &v,std::uint32_t target){{switch(target){{'
                'case 0xe65a0u:run_e65a0(v);break;case 0xc1a70u:run_c1a70(v);break;case 0xbc380u:run_bc380(v);break;'
                'case 0x111b10u:run_111b10(v);break;case 0xe5e60u:run_e5e60(v);break;case 0x1edda0u:run_1edda0(v);break;'
                'default:throw std::logic_error("Unbound e61e0 direct child");}}}})'),
        direct=('e65a0', 'c1a70', 'bc380', '111b10', 'e5e60', '1edda0'),
        dispatched=('111a20',)),
    '14fec0': dict(
        pin='cbd8594c586b33e4f66e788150794b0d4e6224990ffc73852bd5efb99b502ae4',
        unit='void source_run_physics_live_support_tu15(',
        include='#include "gameplay/multiplayer/native_tu15_player_spawn_and_control_update.hpp"\n',
        bridge=('halo2::native_player_spawn_and_control_update_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target){{switch(target){{'
                'case 0x14fdc0u:run_14fdc0(v);break;case 0x160780u:run_160780(v);break;case 0x151bf0u:run_151bf0(v);break;'
                'case 0x151da0u:run_151da0(v);break;case 0x1617a0u:run_1617a0(v);break;case 0x13b300u:run_13b300(v);break;'
                'case 0x13b380u:run_13b380(v);break;case 0x14f8a0u:run_14f8a0(v);break;case 0x14f8f0u:run_14f8f0(v);break;'
                'case 0x14fbc0u:run_14fbc0(v);break;case 0x166a40u:run_166a40(v);break;case 0x14fb60u:run_14fb60(v);break;'
                'case 0x1521b0u:run_1521b0(v);break;case 0x1eedb0u:run_1eedb0(v);break;case 0x1522e0u:run_1522e0(v);break;'
                'case 0x153070u:run_153070(v);break;case 0x153210u:run_153210(v);break;case 0x1656d0u:run_1656d0(v);break;'
                'case 0x22c3f0u:run_22c3f0(v);break;case 0x22c3a0u:run_22c3a0(v);break;case 0xb3630u:run_b3630(v);break;'
                'case 0x165780u:run_165780(v);break;'
                'default:throw std::logic_error("Unbound 14fec0 direct child");}}}})'),
        direct=('14fdc0', '160780', '151bf0', '151da0', '1617a0', '13b300', '13b380', '14f8a0',
                '14f8f0', '14fbc0', '166a40', '14fb60', '1521b0', '1eedb0', '1522e0', '153070',
                '153210', '1656d0', '22c3f0', '22c3a0', 'b3630', '165780'),
        dispatched=()),
    'e58d0': dict(
        pin='b8f8f465fcf419ea7d901de63d55dc84c1728603d985b541e0ad8427de4ad409',
        unit='void source_run_physics_live_support_tu15(',
        include='#include "gameplay/units/native_tu15_unit_vehicle_airborne_alert.hpp"\n',
        bridge=('halo2::native_unit_vehicle_airborne_alert_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}},\n'
                '        [](auto &v,std::uint32_t target){{switch(target){{'
                'case 0xbbe00u:run_bbe00(v);break;case 0x16c620u:run_16c620(v);break;'
                'case 0x30bd0u:run_30bd0(v);break;case 0x203aa0u:run_203aa0(v);break;'
                'default:throw std::logic_error("Unbound e58d0 direct child");}}}})'),
        direct=('bbe00', '16c620', '30bd0', '203aa0'),
        dispatched=('e04b0', '24570')),
    'c3750': dict(
        pin='040690778183690abba8e7a574904355d756bef1e406b16694df8167f7a55103',
        unit='void source_run_physics_live_support_tu15(',
        include='#include "physics/runtime/native_tu15_object_partition_detach.hpp"\n',
        bridge=('halo2::native_object_partition_detach_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v){{run_1d30f0(v);}},\n'
                '        [](auto &v){{v.required(0xc3810u,0xc4d30u,false);}})'),
        direct=('1d30f0',), dispatched=()),
    '31f40': dict(
        pin='3a78b0f60c1b2fffee7b0388632769b71b696e91eda8b55b852ecf3eda013f46',
        unit='#include "halo2/source_shadow_frame_tu15.hpp"',
        include='#include "rendering/shadows/native_tu15_shadow_caster_extents.hpp"\n',
        bridge=('halo2::native_shadow_caster_extents_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v){{run_31f40(v);}})'),
        direct=(), dispatched=()),
    '136030': dict(
        pin='ecdde14a1ad37b5bd04057624279bd374b2682f485763496dbe2d8ee6cb17408',
        unit='#include "halo2/source_shadow_frame_tu15.hpp"',
        include='#include "rendering/shadows/native_tu15_shadow_instanced_geometry_submit.hpp"\n',
        bridge=('halo2::native_shadow_instanced_geometry_submit_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target){{switch(target){{'
                'case 0x135e00u:run_135e00(v);break;case 0x32cc0cu:run_32cc0c(v);break;'
                'case 0x2cbd0u:run_2cbd0(v);break;'
                'default:throw std::logic_error("Unbound 136030 direct child");}}}})'),
        direct=('135e00', '32cc0c', '2cbd0'), dispatched=()),
    '20a0b0': dict(
        pin='2a65c81ee16f46e1bce473aa633c11311038c10099d786c9698b474b0fa6b220',
        unit='#include "halo2/source_ai_frame_tu15.hpp"',
        include='#include "campaign/ai/native_tu15_ai_prop_flagged_sweep.hpp"\n',
        bridge=('halo2::native_ai_prop_flagged_sweep_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v){{run_20b620(v);}})'),
        direct=('20b620',), dispatched=()),
    '20a630': dict(
        pin='1574754284a8e7fc380bfd301a3d1194962caea8506e9f8e43a956a096c70dd0',
        unit='#include "halo2/source_ai_frame_tu15.hpp"',
        include='#include "campaign/ai/native_tu15_ai_clump_periodic_sweep_a.hpp"\n',
        bridge=('halo2::native_ai_clump_periodic_sweep_a_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v){{run_20a6e0(v);}})'),
        direct=('20a6e0',), dispatched=()),
    '20a780': dict(
        pin='f471f084005a0b23395d27b1f6713f2735a2b5cda84bc566d1912381d63598ae',
        unit='#include "halo2/source_ai_frame_tu15.hpp"',
        include='#include "campaign/ai/native_tu15_ai_clump_periodic_sweep_b.hpp"\n',
        bridge=('halo2::native_ai_clump_periodic_sweep_b_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v){{run_20a830(v);}})'),
        direct=('20a830',), dispatched=()),
    '209f40': dict(
        pin='ff6d0e887ef16592b7dda8ceb1d420192f9a5b7c54ddb56b0bd46059055ded50',
        unit='#include "halo2/source_ai_frame_tu15.hpp"',
        include='#include "campaign/ai/native_tu15_ai_prop_tick_update.hpp"\n',
        bridge=('halo2::native_ai_prop_tick_update_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target){{switch(target){{'
                'case 0x20a0b0u:run_20a0b0(v);break;case 0x20a160u:run_20a160(v);break;'
                'case 0x20a630u:run_20a630(v);break;case 0x20a780u:run_20a780(v);break;'
                'case 0x20a9e0u:run_20a9e0(v);break;case 0x20b620u:run_20b620(v);break;'
                'default:throw std::logic_error("Unbound 209f40 direct child");}}}})'),
        direct=('20a0b0', '20a160', '20a630', '20a780', '20a9e0', '20b620'), dispatched=()),
    '20a6e0': dict(
        pin='b30a6eb262f045cfacb14a25670851a39f8d23af57e56ed4835cd59e0eb512ba',
        unit='#include "halo2/source_ai_frame_tu15.hpp"',
        include='#include "campaign/ai/native_tu15_ai_clump_active_flag_propagate.hpp"\n',
        bridge=('halo2::native_ai_clump_active_flag_propagate_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v){{run_20a6e0(v);}})'),
        direct=(), dispatched=()),
    '20a5d0': dict(
        pin='b4acc4d9e405ce7fb6e92cab48d9e61b6ae26126e4cd2e340387978cef5e8681',
        unit='#include "halo2/source_ai_frame_tu15.hpp"',
        include='#include "campaign/ai/native_tu15_ai_prop_actor_check.hpp"\n',
        bridge=('halo2::native_ai_prop_actor_check_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v){{run_1e9560(v);}})'),
        direct=('1e9560',), dispatched=()),
    '20a830': dict(
        pin='00fe3c22b2f763fc3107a4383c370d476b282f5ab7ab66d8d052849fa93a05d3',
        unit='#include "halo2/source_ai_frame_tu15.hpp"',
        include='#include "campaign/ai/native_tu15_ai_clump_stats_rollup.hpp"\n',
        bridge=('halo2::native_ai_clump_stats_rollup_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v){{run_20a830(v);}})'),
        direct=(), dispatched=()),
    '17f8a0': dict(
        pin=('59b8cf4961ef7496f8d089925fdaf7c84b0d59e87716395cdfdd58d322d5cfc1',
             'bc70bba3a525c86478c8fdf2cf8435ca8d82f322927401ff6451dd6e148b8b95'),
        unit=('#include "halo2/source_ai_frame_tu15.hpp"',
              '#include "halo2/source_sandbox_special_tu15.hpp"',
              '#include "halo2/source_lens_draw_tu15.hpp"'),
        include='#include "rendering/effects/native_tu15_curve_table_sample.hpp"\n',
        bridge=(
            'halo2::native_curve_table_sample_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v){{run_37dc0a(v);}})',
            ('halo2::native_curve_table_sample_detail::bridge(s,[](auto &v){{{reference}(v);}},'
             '[](auto &v){{dispatch(v,0x37dc0au,0x17f8e9u,false);}})')),
        direct=(('37dc0a',), ()), dispatched=((), ('37dc0a',))),
    '20b620': dict(
        pin='4f5f4cf71a16106659fbe0e08c97b27ede366637f5e2eba389d50d3d86bd921a',
        unit='#include "halo2/source_ai_frame_tu15.hpp"',
        include='#include "campaign/ai/native_tu15_ai_prop_actor_rollup.hpp"\n',
        bridge=('halo2::native_ai_prop_actor_rollup_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target){{if(target==0x1ea090u)run_1ea090(v);'
                'else if(target==0x1e7880u)run_1e7880(v);'
                'else throw std::logic_error("Unbound 20b620 direct child");}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site,bool tail){{dispatch(v,target,site,tail);}})'),
        direct=('1ea090', '1e7880'), dispatched=('20c710',)),
    '20a9e0': dict(
        pin='5b9298753e3080a26a461a5914284d283c9f79fbe640b6388bbb3f74d7e3d4ff',
        unit='#include "halo2/source_ai_frame_tu15.hpp"',
        include='#include "campaign/ai/native_tu15_ai_clump_prop_timers.hpp"\n',
        bridge=('halo2::native_ai_clump_prop_timers_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target){{if(target==0x20acc0u)run_20acc0(v);'
                'else if(target==0x20aea0u)run_20aea0(v);'
                'else throw std::logic_error("Unbound 20a9e0 direct child");}})'),
        direct=('20acc0', '20aea0'), dispatched=()),
    '20acc0': dict(
        pin='5437cee7eaa0a2b29a9c42a0ca2c63195000bb34d9c825ec0b79cf0fd909c86b',
        unit='#include "halo2/source_ai_frame_tu15.hpp"',
        include='#include "campaign/ai/native_tu15_ai_clump_order_update.hpp"\n',
        bridge=('halo2::native_ai_clump_order_update_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target){{switch(target){{'
                'case 0x20acc0u:run_20acc0(v);break;case 0x29a9e0u:run_29a9e0(v);break;'
                'case 0x20aea0u:run_20aea0(v);break;case 0x213d30u:run_213d30(v);break;'
                'default:throw std::logic_error("Unbound 20acc0 direct child");}}}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})'),
        direct=('29a9e0', '20aea0', '213d30'), dispatched=('211690', '20b0f0')),
    '1d30f0': dict(
        pin='f974465cf9476e0cfdbd0851a2440ae4857ba4c5ee7155012361945d8cae52cf',
        unit='void source_run_physics_live_support_tu15(',
        include='#include "physics/runtime/native_tu15_partition_removal.hpp"\n',
        bridge=('halo2::native_partition_removal_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})'),
        direct=(), dispatched=('16e8a0',)),
    '1e5250': dict(
        pin='01d907bb828cfae4478a92e8e80c65d893614cbfc33566ae888254169cdba5f4',
        unit='void source_run_physics_live_support_tu15(',
        include='#include "physics/runtime/native_tu15_record_iterator.hpp"\n',
        bridge=('halo2::native_record_iterator_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](std::uint32_t p,SourcePhysicsContactImage image){{return canonical_branch(p,image);}},\n'
                '        [](auto &v){{run_1e5810(v);}})'),
        direct=('1e5810',), dispatched=()),
    '333f0': dict(
        pin='121cbdff8ad5cce34e3ce789b77b289ef66b665acbc394547ca1ee1835bfc697',
        unit='#include "halo2/source_shadow_frame_tu15.hpp"',
        include='#include "rendering/shadows/native_tu15_shadow_casters.hpp"\n',
        bridge=('halo2::native_shadow_casters_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v){{run_3d7e0(v);}},[](auto &v){{run_3e9b0(v);}},[](auto &v){{run_4a7b0(v);}},\n'
                '        [](auto &v){{run_4ac20(v);}})'),
        direct=('3d7e0', '3e9b0', '4a7b0', '4ac20'), dispatched=()),
    '165860': dict(
        pin='be11df8f85a98fbf84857e5fb2d83e60c0c15a9a9b9f8cfa9e779ac705449856',
        unit='#include "halo2/source_multiplayer_engines_tu15.hpp"',
        include='#include "gameplay/multiplayer/native_tu15_player_marks.hpp"\n',
        bridge=('halo2::native_player_marks_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}},\n'
                '        [](auto &v){{run_53780(v);}})'),
        direct=('53780',), dispatched=('1a8e50',)),
    '15c4e0': dict(
        pin='453d30af9e9d04844148d691b1c1a28a68a77d560406a4735cde81787b706dfe',
        unit='#include "halo2/source_multiplayer_engines_tu15.hpp"',
        include='#include "gameplay/multiplayer/native_tu15_object_cleanup.hpp"\n',
        bridge=('halo2::native_object_cleanup_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}},\n'
                '        [](auto &v){{run_164750(v);}})'),
        direct=('164750',), dispatched=('bcee0', '105fd0', 'bbbc0', 'ba570')),
    '3f3e0': dict(
        pin='02b921d8fb33661a45bd7c7c042d9ea669b9f5cdea68764b6985361e8a91d6b7',
        unit='#include "halo2/source_effect_particle_frame_tu15.hpp"',
        include='#include "rendering/effects/native_tu15_index_marks.hpp"\n',
        bridge='halo2::native_index_marks_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    'bcfe0': dict(
        pin='ed961b699980ef9cd448600e2ff8e872903bdba60a7c0909394b00389f5b2d0b',
        unit='void source_run_physics_live_support_tu15(',
        include='#include "physics/runtime/native_tu15_object_ancestry.hpp"\n',
        bridge='halo2::native_object_ancestry_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '17fb60': dict(
        pin='ea1020b6e6575513b9d94cb53909607ff5d534e02ec502c15890d4359bf72598',
        unit='#include "halo2/source_combat_action_tu15.hpp"',
        include='#include "gameplay/units/native_tu15_record_fade.hpp"\n',
        bridge='halo2::native_record_fade_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v){{run_140310(v);}},[](auto &v){{run_32cc0c(v);}})',
        direct=('140310', '32cc0c'), dispatched=()),
    '17faf0': dict(
        pin='cbe8d5896ac39ffd1df55b69828f83fc89a92a262febae1aafe579e19172a2f1',
        unit='#include "halo2/source_combat_action_tu15.hpp"',
        include='#include "gameplay/units/native_tu15_chain_byte.hpp"\n',
        bridge='halo2::native_chain_byte_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v){{run_17fb60(v);}})',
        direct=('17fb60',), dispatched=()),
    '180520': dict(
        pin='a072f1e6dd02350cceaa5be9ce059bd14795bdc81a56ce29d62dad3c2d0b6d27',
        unit='#include "halo2/source_combat_action_tu15.hpp"',
        include='#include "gameplay/units/native_tu15_record_walk.hpp"\n',
        bridge=('halo2::native_record_walk_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v){{run_43980(v);}},[](auto &v){{run_17faf0(v);}})'),
        direct=('43980', '17faf0'), dispatched=()),
    '144bf0': dict(
        pin='244fbf0745b9bf9473779613c51c4ded38f292861e31bd47c627af10ba257364',
        unit=('#include "halo2/source_ai_frame_tu15.hpp"', '#include "halo2/source_scene_device_constructor_tu15.hpp"'),
        include='#include "physics/runtime/native_tu15_basis_matrix.hpp"\n',
        bridge='halo2::native_basis_matrix_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '179a40': dict(
        pin=('883875254a957e7acfc08cbe3c124f2787e6528078482e8a5ea86dfa6d82769f',
             '2ffb1173298e4039a70a2ef5fb4d66597b87f013d7d148843d54062b3a5240f2'),
        unit=('#include "halo2/source_shadow_frame_tu15.hpp"', '#include "halo2/source_lens_flare_tu15.hpp"'),
        include='#include "rendering/shadows/native_tu15_marked_records.hpp"\n',
        bridge=('halo2::native_marked_records_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}},\n'
                '        [](auto &v){{run_17cd10(v);}})'),
        direct=('17cd10',), dispatched=()),
    '17beb0': dict(
        pin='f1b1faf8f3c8b44f3d3a30dd52e534b4a293f56781399927b9373909b8c8b04f',
        unit='#include "halo2/death_cycle_runtime_tu15.hpp"',
        include='#include "gameplay/units/native_tu15_effect_parts.hpp"\n',
        bridge=('halo2::native_effect_parts_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}},\n'
                '        [](auto &v){{run_17bd40(v);}},[](auto &v){{run_17bb10(v);}})'),
        direct=('17bd40', '17bb10'), dispatched=('158290',)),
    '1a8e50': dict(
        pin=('d9f6d8db27b5e0b8cfa3495f92b24118211859303288616bcb05fcd70998e427',
             'f85f8d3c3fb3a565356737e4e87fe2a541a9387c533760e97a0c5fb4bdc11216'),
        unit=('void source_run_physics_live_support_tu15(', '#include "halo2/death_cycle_runtime_tu15.hpp"'),
        include='#include "physics/runtime/native_tu15_filtered_iterator.hpp"\n',
        bridge=('halo2::native_filtered_iterator_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})'),
        direct=(), dispatched=()),
    '1902e0': dict(
        pin=('bd12ffd0f7ce364066c0ba32607a92c6fdab67812cba38caa6d9032f8c924ad5',
             '346b2949c5320b69094f6a46b49ef750f0d77cce607d5b23012604a2c6660ea9'),
        unit=('void source_run_physics_live_support_tu15(', '#include "halo2/source_map_world_support_tu15.hpp"'),
        include='#include "physics/runtime/native_tu15_player_relation.hpp"\n',
        bridge=(
            'halo2::native_player_relation_detail::route(s,[](auto &v){{{reference}(v);}},\n'
            '        [](auto &v,std::uint32_t target,std::uint32_t){{\n'
            '            if(target==0x158290u)run_158290(v);\n'
            '            else if(target==0xbcfe0u)run_bcfe0(v);\n'
            '            else throw std::logic_error("Unknown TU1.5 player relation child");\n'
            '        }})',
            'halo2::native_player_relation_detail::route<true>(s,[](auto &v){{{reference}(v);}},\n'
            '        [](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})'),
        direct=(('158290', 'bcfe0'), ()), dispatched=((), ('158290', 'bcfe0')),
        selected_identity=True, continuations=('190329', '190363', '190370')),
    'b1720': dict(
        pin=('8d581f59035b5a72960f34609aa0d5c58c32d0adaf9b8a934724b5c1a5d75a7d',
             '8840a42109da383911309942dda52ee3ee506d83c8cd735fa8c9772a1376b5db'),
        unit=('void source_run_physics_live_support_tu15(', '#include "halo2/source_ai_frame_tu15.hpp"'),
        include='#include "physics/runtime/native_tu15_unit_vector_check.hpp"\n',
        bridge=('halo2::native_unit_vector_check_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v){{run_aa200(v);}},[](auto &v){{run_aa270(v);}})'),
        direct=('aa200', 'aa270'), dispatched=()),
    '131610': dict(
        pin='70daa4bb9b4d19f1985efeef65b2f22d32a213b9cd7eaf4388e9374571b0449c',
        unit='#include "halo2/source_campaign_environment_tu15.hpp"',
        include='#include "physics/runtime/native_tu15_fog_mixers.hpp"\n',
        bridge='halo2::native_fog_mixers_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v){{run_137ac0(v);}})',
        direct=('137ac0',), dispatched=()),
    '20cff0': dict(
        pin='9283b952c7557d522be4f2835582409ff0b03e104025b6fcd57ac48395bceaba',
        unit=('#include "halo2/source_ai_frame_tu15.hpp"', '#include "halo2/source_ai_actor_tu15.hpp"'),
        include='#include "campaign/ai/native_tu15_ai_prop_actor_iter_init.hpp"\n',
        bridge='halo2::native_ai_prop_actor_iter_init_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '1ea090': dict(
        pin='910298127e0504b204ce3d0be1e575be434c6d6e93a425f3130eb0c094723a69',
        unit='#include "halo2/source_ai_frame_tu15.hpp"',
        include='#include "campaign/ai/native_tu15_ai_actor_active_combat_check.hpp"\n',
        bridge='halo2::native_ai_actor_active_combat_check_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v){{run_1afbd0(v);}})',
        direct=('1afbd0',), dispatched=()),
    '1e7880': dict(
        pin='f4fbffc68a452c746ce6b46d17b86872cd8fce284cf934a15ff3473f1b3b0c4e',
        unit='#include "halo2/source_ai_frame_tu15.hpp"',
        include='#include "campaign/ai/native_tu15_ai_teams_friendly_check.hpp"\n',
        bridge=('halo2::native_ai_teams_friendly_check_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v){{run_c1e90(v);}},[](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})'),
        direct=('c1e90',), dispatched=('160a60',)),
    '1e9460': dict(
        pin=('f3f0580136044b9c747d3d6fdb173b87b1b483c9da7f0b10cf5d287a6b8c8b21',
             '3f39cacae9f0ab36ef5e475e228a9cde9d3206f68482834361e4f58e1f83c1d2',
             '45d307f1e33589b5f5f06db314587822ac6efa2cb9026079bc23c21afdec1105'),
        unit=('#include "halo2/source_ai_frame_tu15.hpp"',
              '#include "halo2/source_ai_actor_tu15.hpp"',
              'void source_run_physics_live_support_tu15('),
        include='#include "campaign/ai/native_tu15_ai_actor_set_active.hpp"\n',
        bridge=(
            'halo2::native_ai_actor_set_active_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v){{run_1e96a0(v);}},[](auto &v){{dispatch(v,selected(0x272520u,v.image),0x1e94b8u,false);}})',
            'halo2::native_ai_actor_set_active_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v){{run_1e96a0(v);}},[](auto &v){{run_272520(v);}})',
            'halo2::native_ai_actor_set_active_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v){{run_1e96a0(v);}},[](auto &v){{dispatch(v,0x272520u,0x1e94b8u,false);}})',
        ),
        direct=(('1e96a0',), ('1e96a0', '272520'), ('1e96a0',)),
        dispatched=(('272520',), (), ('272520',))),
    '20beb0': dict(
        pin='f206ed81dd2a3da4312f90f9f1300c613132e250a787ef2fc9f013473fd4df61',
        unit='#include "halo2/source_ai_frame_tu15.hpp"',
        include='#include "campaign/ai/native_tu15_ai_prop_activate.hpp"\n',
        bridge=('halo2::native_ai_prop_activate_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target){{if(target==0x20cff0u)run_20cff0(v);else run_1e9460(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})'),
        direct=('1e9460', '20cff0'), dispatched=('20c190', '20c220')),
    '20aea0': dict(
        pin='ee8cbef7abee14d06b1dfe09a011f2910675e012c112ff44579e8beddb13f303',
        unit='#include "halo2/source_ai_frame_tu15.hpp"',
        include='#include "campaign/ai/native_tu15_ai_prop_order_update.hpp"\n',
        bridge=('halo2::native_ai_prop_order_update_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target){{if(target==0x20cff0u)run_20cff0(v);else if(target==0x29a9e0u)run_29a9e0(v);else run_29ab30(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})'),
        direct=('20cff0', '29a9e0', '29ab30'), dispatched=('1ec820', '203b60', '20b150')),
    '20a160': dict(
        pin='d5763ed1af9e77f07ea2b3123b92ce602ed7a5ca517764ab661b5d7f7f936b7e',
        unit='#include "halo2/source_ai_frame_tu15.hpp"',
        include='#include "campaign/ai/native_tu15_ai_prop_activation_sweep.hpp"\n',
        bridge=('halo2::native_ai_prop_activation_sweep_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target){{switch(target){{case 0x20a5d0u:run_20a5d0(v);break;case 0x20d180u:run_20d180(v);break;case 0x20d2d0u:run_20d2d0(v);break;case 0x20beb0u:run_20beb0(v);break;case 0x1e96a0u:run_1e96a0(v);break;case 0x1e9560u:run_1e9560(v);break;case 0x218b20u:run_218b20(v);break;default:run_1e9460(v);break;}}}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})'),
        direct=('1e9460', '1e9560', '1e96a0', '20a5d0', '20beb0', '20d180', '20d2d0', '218b20'),
        dispatched=('11e600', '20bf80')),
    '1e96a0': dict(
        pin=('4a4fd8b48d00f7d9d56bace42631b8e513510ef1854f2567e11e42d5154e5a61',
             '29554014369a3cef24c1257da3989865e901bd72e4ff0d1bc5b1162eebb2d618',
             '9cf3b760a9b771ec8653b6d1e1876d971f273a2e0c5b43e0f8753991c795e76b'),
        unit=('#include "halo2/source_ai_frame_tu15.hpp"',
              '#include "halo2/source_ai_actor_tu15.hpp"',
              'void source_run_physics_live_support_tu15('),
        include='#include "campaign/ai/native_tu15_ai_actor_can_activate.hpp"\n',
        bridge=(
            'halo2::native_ai_actor_can_activate_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v){{run_bcfb0(v);}})',
            'halo2::native_ai_actor_can_activate_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v){{dispatch(v,selected(0xbcfb0u,v.image),0x1e96c3u,false);}})',
            'halo2::native_ai_actor_can_activate_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v){{dispatch(v,0xbcfb0u,0x1e96c3u,false);}})',
        ),
        direct=(('bcfb0',), (), ()),
        dispatched=((), ('bcfb0',), ('bcfb0',))),
    '1e9560': dict(
        pin='af362ccab32894a8b709b2abae63bea37d9c98dfa94ef408e583dd33a8abac2e',
        unit='#include "halo2/source_ai_frame_tu15.hpp"',
        include='#include "campaign/ai/native_tu15_ai_actor_cluster_visible.hpp"\n',
        bridge='halo2::native_ai_actor_cluster_visible_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v){{run_1e96a0(v);}},[](auto &v){{run_bcfb0(v);}})',
        direct=('1e96a0', 'bcfb0'), dispatched=()),
    '29a9e0': dict(
        pin='f0157b610cc2f725afff06a4ef4ae55f8c2fd10219746b206b1c5077495feb3d',
        unit='#include "halo2/source_ai_frame_tu15.hpp"',
        include='#include "campaign/ai/native_tu15_ai_order_transition_eval.hpp"\n',
        bridge='halo2::native_ai_order_transition_eval_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v){{run_29aaa0(v);}})',
        direct=('29aaa0',), dispatched=()),
    '29ab30': dict(
        pin='6a57989fcf91f71fb1de7a29c719b8f0c3124eac84564030f079bced423e3737',
        unit='#include "halo2/source_ai_frame_tu15.hpp"',
        include='#include "campaign/ai/native_tu15_ai_trigger_condition_eval.hpp"\n',
        bridge=('halo2::native_ai_trigger_condition_eval_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v){{run_29ac70(v);}},[](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})'),
        direct=('29ac70',), dispatched=('29afd0',)),
    '213d30': dict(
        pin=('72b6011d4b959a512d6bf57c8714274b1a3d0530c5334009c54f3b765ac239d6',
             'ac1fc3a37f4655500c3d577357d6bb11b400114d995981ac1ea32ea528e06df5'),
        unit=('#include "halo2/source_ai_frame_tu15.hpp"',
              'void source_run_physics_live_support_tu15('),
        include='#include "campaign/ai/native_tu15_ai_dialogue_event_dispatch.hpp"\n',
        bridge='halo2::native_ai_dialogue_event_dispatch_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v){{run_214ea0(v);}},[](auto &v){{run_217370(v);}},[](auto &v){{run_215390(v);}})',
        direct=('214ea0', '215390', '217370'), dispatched=()),
    '20d180': dict(
        pin='4c9b9eb1fd89006285e8ec4c84455a3220e77b91deae7033cabb6bc856f76ac0',
        unit=('#include "halo2/source_ai_frame_tu15.hpp"',
              '#include "halo2/source_campaign_runtime_tu15.hpp"'),
        include='#include "campaign/ai/native_tu15_ai_prop_zone_iter_init.hpp"\n',
        bridge='halo2::native_ai_prop_zone_iter_init_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '20d2d0': dict(
        pin='980f2c648001bb50310f511e8ac32c577a6a5627ef0f65bc86b015d35c11357f',
        unit=('#include "halo2/source_ai_frame_tu15.hpp"',
              '#include "halo2/source_campaign_runtime_tu15.hpp"'),
        include='#include "campaign/ai/native_tu15_ai_prop_zone_iter_next.hpp"\n',
        bridge='halo2::native_ai_prop_zone_iter_next_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '49790': dict(
        pin='b83d328a174cc9a123992774acdd76684fcceb18864307b4048b377b9107dc6e',
        unit='#include "halo2/pstencil/native_light_constants_tu15.hpp"',
        include='#include "pstencil/native_tu15_light_constants_pack.hpp"\n',
        bridge='halo2::native_light_constants_pack_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '2cbd0': dict(
        pin='3322989e412c79708feecf6739a59da520f0907a4777e90a481066bf42118ca4',
        unit='#include "halo2/source_shadow_frame_tu15.hpp"',
        include='#include "rendering/shadows/native_tu15_render_visibility_batch_submit.hpp"\n',
        bridge=('halo2::native_render_visibility_batch_submit_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target){{switch(target){{case 0x16ac0u:run_16ac0(v);break;case 0x44930u:run_44930(v);break;case 0x2cfe0u:run_2cfe0(v);break;case 0x449d0u:run_449d0(v);break;default:run_135dc0(v);break;}}}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})'),
        direct=('135dc0', '16ac0', '2cfe0', '44930', '449d0'), dispatched=('30270',)),
    'c39b0': dict(
        pin=('8b1c281e63cc3c00d517d22445f28bfb239a1d939b4417642a0a5b5012dc66fb',
             '8b1c281e63cc3c00d517d22445f28bfb239a1d939b4417642a0a5b5012dc66fb'),
        unit=('#include "halo2/pstencil/native_light_shape_tu15.hpp"',
              '#include "halo2/source_map_world_support_tu15.hpp"'),
        include='#include "pstencil/native_tu15_entry_shape_copy.hpp"\n',
        bridge='halo2::native_entry_shape_copy_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '166c30': dict(
        pin='eb0cbb1bb9043933e7dab0cee30f7c120c5e74a973110da49385c364245424cf',
        unit='#include "halo2/source_shadow_array_swap_tu15.hpp"',
        include='#include "rendering/shadows/native_tu15_shadow_array_swap.hpp"\n',
        bridge='halo2::native_shadow_array_swap_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '31b30': dict(
        pin='be44f08d8ef6fd284fbd8b83ab288aa047b60c5c8c3553af152682a34dabd466',
        unit='#include "halo2/source_first_person_light_pose_tu15.hpp"',
        include='#include "rendering/effects/native_tu15_orthogonalize_vector3d.hpp"\n',
        bridge=('halo2::native_orthogonalize_vector3d_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site,bool tail){{dispatch(v,target,site,tail);}})'),
        direct=(), dispatched=('30bd0',)),
    '10b3d0': dict(
        pin=('c21b12e6bf92fa2874c761e10a89edf50a224a2da5f79a4b645c72026b68591f',
             'ff4e638bf86057df452e0c4e45e809a6439acb88ccdfb84250e76e80a4a14175'),
        unit=('#include "halo2/source_weapon_hud_tu15.hpp"',
              '#include "halo2/source_sandbox_special_tu15.hpp"'),
        include='#include "gameplay/weapons/native_tu15_weapon_hud_active_check.hpp"\n',
        bridge=('halo2::native_weapon_hud_active_check_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})',
                'halo2::native_weapon_hud_active_check_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site){{switch(target){{case 0xbcdf0u:run_bcdf0(v);break;default:dispatch(v,target,site,false);break;}}}})'),
        direct=(), dispatched=()),
    '166c90': dict(
        pin='885c97b95c38d914332404c20760d821cc95460890d5892d25b878f6acf73d07',
        unit='#include "halo2/source_shadow_frame_tu15.hpp"',
        include='#include "rendering/shadows/native_tu15_render_frustum_build.hpp"\n',
        bridge=('halo2::native_render_frustum_build_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target){{switch(target){{case 0x1454d0u:run_1454d0(v);break;case 0x122130u:run_122130(v);break;default:run_30bd0(v);break;}}}})'),
        direct=('122130', '1454d0', '30bd0'), dispatched=()),
    'bd790': dict(
        pin='07155ddd44f227e76a9e24936f7e2a8c8301c5fc4f2e0014205fd8851d9ad73a',
        unit='#include "halo2/source_object_name_lookup_tu15.hpp"',
        include='#include "gameplay/objects/native_tu15_object_name_lookup.hpp"\n',
        bridge='halo2::native_object_name_lookup_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '30e10': dict(
        pin='26d03e07787126ab392e32cf13632fabfdf927e2ad721f72733a6e247671db6b',
        unit='#include "halo2/source_cinematic_shadow_control_tu15.hpp"',
        include='#include "campaign/native_tu15_cinematic_shadow_control.hpp"\n',
        bridge='halo2::native_cinematic_shadow_control_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    'fce50': dict(
        pin='e46377e3197d786fe46b4867e6df440fee4ac459be5cef7d903928033b696609',
        unit='#include "halo2/source_ctf_flag_position_tu15.hpp"',
        include='#include "gameplay/multiplayer/native_tu15_ctf_flag_position.hpp"\n',
        bridge=('halo2::native_ctf_flag_position_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site,bool tail){{dispatch(v,target,site,tail);}})'),
        direct=(), dispatched=('bad60', 'bbe00')),
    'b3350': dict(
        pin='94d0599da9db5281d6d91623ffe220861ad2b28a7e022fc77999798877e791eb',
        unit='#include "halo2/source_vehicle_evasion_tu15.hpp"',
        include='#include "gameplay/vehicles/native_tu15_vehicle_evasion.hpp"\n',
        bridge=('halo2::native_vehicle_evasion_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site,bool tail){{dispatch(v,target,site,tail);}})'),
        direct=(), dispatched=('b18b0', 'b1900', 'b8050')),
    '10fa30': dict(
        pin=('225e54c55664cf1dc8e25dc72d1d4e6b972e28241787b6a639c3653505e97be4',
             '225e54c55664cf1dc8e25dc72d1d4e6b972e28241787b6a639c3653505e97be4'),
        unit=('#include "halo2/source_aux_object_state_tu15.hpp"',
              '#include "halo2/source_object_functions_tu15.hpp"'),
        include='#include "gameplay/objects/native_tu15_aux_object_state.hpp"\n',
        bridge=('halo2::native_aux_object_state_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site,bool tail){{dispatch(v,target,site,tail);}})'),
        direct=(), dispatched=('166a80',)),
    '219080': dict(
        pin=('7d65d65535fef0479dadebf4eeac46618e7ed6a8673363f1bc25a06409219805',
             '7ee677ed863ce7542421ec3b1c954e513ccc69f14da47ec9987e0e06f474db4d',
             '7ee677ed863ce7542421ec3b1c954e513ccc69f14da47ec9987e0e06f474db4d'),
        unit=('#include "halo2/source_collision_instance_storage_tu15.hpp"',
              '#include "halo2/source_final_startup_storage_tu15.hpp"',
              '#include "halo2/source_map_world_support_tu15.hpp"'),
        include='#include "physics/collision/native_tu15_collision_instance_storage.hpp"\n',
        bridge=('halo2::native_collision_instance_storage_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})',
                'halo2::native_collision_instance_storage_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site){{switch(target){{case 0x166a80u:run_166a80(v);break;default:dispatch(v,target,site,false);break;}}}})',
                'halo2::native_collision_instance_storage_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site){{switch(target){{case 0x166a80u:run_166a80(v);break;default:dispatch(v,target,site,false);break;}}}})'),
        direct=(), dispatched=()),
    '272200': dict(
        pin='93ee45c098908123efc523f7047ce40cfd9adf03156def6db97e0b2e17160855',
        unit='#include "halo2/source_ai_actor_contact_selector_tu15.hpp"',
        include='#include "campaign/ai/native_tu15_ai_actor_contact_selector.hpp"\n',
        bridge=('halo2::native_ai_actor_contact_selector_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site,bool tail){{dispatch(v,target,site,tail);}})'),
        direct=(), dispatched=('267410',)),
    '1296e0': dict(
        pin='c0e34c0c2fbbd0f46006310e672a11d25fe3a8d36458aed0bf36f44997cdcdb7',
        unit='#include "halo2/source_sound_cache_query_tu15.hpp"',
        include='#include "audio/native_tu15_sound_cache_query.hpp"\n',
        bridge='halo2::native_sound_cache_query_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '18b4c0': dict(
        pin='7ea57303a48c41404fe0dbae12e1a60fd05838330ca710370b2260a6b5671785',
        unit='#include "halo2/source_object_material_tu15.hpp"',
        include='#include "gameplay/objects/native_tu15_object_material_lookup.hpp"\n',
        bridge=('halo2::native_object_material_lookup_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v){{run_bcdf0(v);}})'),
        direct=('bcdf0',), dispatched=()),
    '1c7f0': dict(
        pin='d124134376a7f044112c6592d66d778acfad6d6864637bc07160f14ebc5d6a85',
        unit='#include "halo2/source_renderer_pool_tu15.hpp"',
        include='#include "rendering/renderer/native_tu15_renderer_pool_init.hpp"\n',
        bridge=('halo2::native_renderer_pool_init_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site,bool tail){{dispatch(v,target,site,tail);}})'),
        direct=(), dispatched=('13fc50',)),
    '127d70': dict(
        pin='63624285a5d0d4a7aa701aebd7f2d5143911231e236e07605a1ab7cd06652901',
        unit='#include "halo2/source_sound_random_scalar_tu15.hpp"',
        include='#include "audio/native_tu15_sound_random_scalar.hpp"\n',
        bridge='halo2::native_sound_random_scalar_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '127e00': dict(
        pin='2817d1ebf675cb55c5d24a722153b4574911b5985f16189ce917e2793d1c9b8c',
        unit='#include "halo2/source_sound_random_short_tu15.hpp"',
        include='#include "audio/native_tu15_sound_random_short.hpp"\n',
        bridge='halo2::native_sound_random_short_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    'c3430': dict(
        pin='d87476032b646677e6c2bb521dcf5454761d457488b19dca1a69a8a3999b6e37',
        unit='#include "halo2/pstencil/native_light_update_tu15.hpp"',
        include='#include "pstencil/native_tu15_light_pool_update.hpp"\n',
        bridge=('halo2::native_light_pool_update_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site,bool tail){{dispatch(v,target,site,tail);}})'),
        direct=(), dispatched=('16ea60', 'c2cb0', '1d30f0', 'c4d30', 'c5290')),
    '44c80': dict(
        pin='7edc45b85423647d04b40bad13b18b4aa091c160828e8ef131779c04f453f991',
        unit='#include "halo2/source_transparent_collection_tu15.hpp"',
        include='#include "rendering/native_tu15_transparent_collection.hpp"\n',
        bridge=('halo2::native_transparent_collection_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site,bool tail){{dispatch(v,target,site,tail);}})'),
        direct=(), dispatched=('45cd0', '41030')),
    '423b0': dict(
        pin='8506549b8a3142b91a87691c8b3e9bd7e962c93df682c80d74fb5314395ddfff',
        unit='#include "halo2/source_transparent_group_tu15.hpp"',
        include='#include "rendering/native_tu15_transparent_group.hpp"\n',
        bridge=('halo2::native_transparent_group_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site,bool tail){{dispatch(v,target,site,tail);}})'),
        direct=(), dispatched=('352d0', '44c80', '14ba0', '14b40', '15660', '15350', '44540', '445c0', '44360')),
    '387a1a': dict(
        pin='0c2aa857a5b9f4323057363f73164430fd30365d799a54baec776276cdaab9a5',
        unit='#include "halo2/source_sound_ac97_page_release_tu15.hpp"',
        include='#include "audio/native_tu15_sound_ac97_page_release.hpp"\n',
        bridge=('halo2::native_sound_ac97_page_release_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site,bool tail){{dispatch(v,target,site,tail);}})'),
        direct=(), dispatched=()),
    '21f960': dict(
        pin='cdb8ccfb2e7fd1eecc44f9fc70a13e365127e6f4a7d63e93749f5873a228fd50',
        unit='#include "halo2/source_sound_range_selection_tu15.hpp"',
        include='#include "audio/native_tu15_sound_range_selection.hpp"\n',
        bridge='halo2::native_sound_range_selection_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '228220': dict(
        pin=('f633022a203fa96a69e5ae4a484db1532f23630e957e00d49adfac02070659d7',
             '67b31552f27715379c0cb63e6a589124dc721c7e504e2de8978164d6b4035a8e'),
        unit=('#include "halo2/source_sound_scalar_tu15.hpp"',
              '#include "halo2/source_loop_combined_publication_tu15.hpp"',
              '#include "halo2/source_sound_gain_tu15.hpp"',
              '#include "halo2/source_map_world_support_tu15.hpp"'),
        include='#include "audio/native_tu15_sound_class_lookup.hpp"\n',
        bridge='halo2::native_sound_class_lookup_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '127b20': dict(
        pin='08c8560d471e31618c21ab53b6d5fad57bbec94434283fd0476e5049e23222ab',
        unit='#include "halo2/source_sound_scalar_tu15.hpp"',
        include='#include "audio/native_tu15_sound_scalar_query.hpp"\n',
        bridge=('halo2::native_sound_scalar_query_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v){{run_228220(v);}})'),
        direct=('228220',), dispatched=()),
    '129470': dict(
        pin=('29edc9835f63b8bd6a621585e687c3a495287588cd5dbce6f9c5e460569e22e6',
             '29edc9835f63b8bd6a621585e687c3a495287588cd5dbce6f9c5e460569e22e6'),
        unit=('#include "halo2/source_sound_binding_tu15.hpp"',
              '#include "halo2/source_multiplayer_engines_tu15.hpp"'),
        include='#include "audio/native_tu15_sound_channel_unbind.hpp"\n',
        bridge='halo2::native_sound_channel_unbind_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '12b1c0': dict(
        pin='c3bede3e7c628a339efdd116a534b667250dae27195d930820959aa0e5cd58c2',
        unit='#include "halo2/source_sound_binding_tu15.hpp"',
        include='#include "audio/native_tu15_sound_channel_rebind.hpp"\n',
        bridge=('halo2::native_sound_channel_rebind_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v){{run_129470(v);}})'),
        direct=('129470',), dispatched=()),
    '1ecc80': dict(
        pin='fe813c57d680d80bc0332a7914cd45d8d0c5c869d71a64af5ccdbeffe7b4da86',
        unit='#include "halo2/source_campaign_ai_placement_settings_tu15.hpp"',
        include='#include "campaign/ai/native_tu15_character_placement_lookup.hpp"\n',
        bridge='halo2::native_character_placement_lookup_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '20b980': dict(
        pin='e491ffcf8e2b8a3b95ced3dd5ddcf9fc7848673824bdbb983582702f2bd716ab',
        unit='#include "halo2/source_campaign_ai_placement_settings_tu15.hpp"',
        include='#include "campaign/ai/native_tu15_ai_placement_settings.hpp"\n',
        bridge=('halo2::native_ai_placement_settings_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](std::uint32_t p,SourcePhysicsContactImage image){{return canonical_branch(p,image);}},\n'
                '        [](auto &v){{run_1ecc80(v);}})'),
        direct=('1ecc80',), dispatched=()),
    '324e60': dict(
        pin='8dce48c91b32a05ecfa7f2e50343e67eaffb8f1ad629b13d8e858bc91d17c764',
        unit='#include "halo2/source_body_impulse_tu15.hpp"',
        include='#include "physics/native_tu15_body_linear_impulse.hpp"\n',
        bridge='halo2::native_body_linear_impulse_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '324f80': dict(
        pin=('63c60737df669dac7d94ad140d3b3f5c44b8ffb537da506049df53105affee59',
             '142405a490d20e668e254b40d398a5090ee85b0b122c3c04f745d1cddfe7cd8d'),
        unit=('#include "halo2/source_body_impulse_tu15.hpp"',
              'void source_run_physics_live_support_tu15(',
              '#include "halo2/source_combat_action_tu15.hpp"'),
        include='#include "physics/native_tu15_body_point_impulse.hpp"\n',
        bridge='halo2::native_body_point_impulse_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '179700': dict(
        pin=('1cf99652fae7434b6440730f1b1c0f88e51d2989caacb81a5a21d5f7b87bdc03',
             'dd5223e73aa3b60c7e144b6c8e0360e0218e4eb07674dc0a13607c2e05227cb7'),
        unit=('#include "halo2/source_script_effect_tu15.hpp"',
              '#include "halo2/death_cycle_runtime_tu15.hpp"'),
        include='#include "campaign/scripting/native_tu15_effect_spawn_on_marker.hpp"\n',
        bridge=('halo2::native_effect_spawn_on_marker_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site){{if(target==0x1791c0u)run_1791c0(v);else dispatch(v,target,site,false);}})',
                'halo2::native_effect_spawn_on_marker_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site){{if(target==0x178e30u)run_178e30(v);else dispatch(v,target,site,false);}})'),
        direct=(('1791c0',), ('178e30',)),
        dispatched=(('bad60', '178e30'), ('bad60', '1791c0'))),
    '2aa360': dict(
        pin='7c8b1fbcc07a55b37d6ed3dcbfcb96e4070f395a53e16507cd24bbe8cb59c76a',
        unit='#include "halo2/source_script_effect_tu15.hpp"',
        include='#include "campaign/scripting/native_tu15_script_effect_spawn.hpp"\n',
        bridge=('halo2::native_script_effect_spawn_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site,bool tail){{dispatch(v,target,site,tail);}},\n'
                '        [](auto &v){{run_179700(v);}})'),
        direct=('179700',), dispatched=('bad60',)),
    '16af0': dict(
        pin=('3244abe043f107ff6cc985dfa340e69668bfa810e7c200a58719d4e2acd14734',
             '70a3a680e1e80f9d8f62e18fa613645f5d74d824cbcfadada4666ca6b1c93dca'),
        unit=('#include "halo2/source_renderer_state_tu15.hpp"',
              '#include "halo2/source_effect_particle_draw_tu15.hpp"'),
        include='#include "rendering/renderer/native_tu15_renderer_state_reset.hpp"\n',
        bridge=('halo2::native_renderer_state_reset_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site,bool tail){{dispatch(v,target,site,tail);}})'),
        direct=(), dispatched=('188e0',)),
    '1c190': dict(
        pin='2de0801bef5fc3a8b43ec44fa7ed0d94584c45d63146684c95dc8144d8646279',
        unit='#include "halo2/source_renderer_state_tu15.hpp"',
        include='#include "rendering/renderer/native_tu15_renderer_dither_init.hpp"\n',
        bridge='halo2::native_renderer_dither_init_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '8fdb0': dict(
        pin='f3ec7820f0a28d21c68e28d1ae0c501272332c428585e90b8964e5c4a985772d',
        unit=('#include "halo2/source_receiver_request_tu15.hpp"',
              '#include "halo2/source_ai_frame_tu15.hpp"'),
        include='#include "gameplay/units/native_tu15_receiver_noop_stub.hpp"\n',
        bridge='halo2::native_receiver_noop_stub_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '48e30': dict(
        pin='521db3ed16c402cc4df1ea6f4b93c4937b9777b36afca176e49a086d8e670955',
        unit='#include "halo2/source_receiver_request_tu15.hpp"',
        include='#include "gameplay/units/native_tu15_receiver_request_dispatch.hpp"\n',
        bridge=('halo2::native_receiver_request_dispatch_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site,bool tail){{dispatch(v,target,site,tail);}})'),
        direct=(), dispatched=('16af0',)),
    '47860': dict(
        pin='093651700699b1402ee0bbddf2875a288f5507cf49ad7121a2e80fe06195bc62',
        unit='#include "halo2/source_receiver_request_tu15.hpp"',
        include='#include "gameplay/units/native_tu15_receiver_request_enqueue.hpp"\n',
        bridge=('halo2::native_receiver_request_enqueue_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site,bool tail){{dispatch(v,target,site,tail);}})'),
        direct=(), dispatched=('1e2b0',)),
    '19da10': dict(
        pin='a801e216248e03034214c1574544ed90c1034c3d08c5373a66e46356773aba1f',
        unit='#include "halo2/source_result_recording_support_tu15.hpp"',
        include='#include "gameplay/multiplayer/native_tu15_player_result_compare.hpp"\n',
        bridge='halo2::native_player_result_compare_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '19da60': dict(
        pin='d114ebad29a8a538294a119c0245ec29daddb23e1ce9bfc2bc37d9122e48a0ee',
        unit='#include "halo2/source_result_recording_support_tu15.hpp"',
        include='#include "gameplay/multiplayer/native_tu15_team_result_compare.hpp"\n',
        bridge='halo2::native_team_result_compare_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '878c0': dict(
        pin='c27935193f64af730165e4891bc70a8bc310795c1bac2362556aa46c4067139c',
        unit='#include "halo2/source_result_recording_support_tu15.hpp"',
        include='#include "gameplay/multiplayer/native_tu15_session_host_match.hpp"\n',
        bridge=('halo2::native_session_host_match_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site,bool tail){{dispatch(v,target,site,tail);}})'),
        direct=(), dispatched=('877c0',)),
    '1263c0': dict(
        pin=('e1dc6eaad4c6dca4025370151c9a3b66848b023f73cb860d645a9722ccea1425',
             '477e24a21374d20eddd11c58022e520f8dd50d1934f82648448cf9d59d95aedc'),
        unit=('#include "halo2/source_resource_cache_pressure_tu15.hpp"',
              'void source_run_physics_live_support_tu15('),
        include='#include "assets/native_tu15_resource_cache_evictable.hpp"\n',
        bridge='halo2::native_resource_cache_evictable_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '126400': dict(
        pin='549bbc09da61d6c312c8d2ceda59f34a11e854c30ce13cd84bcc65562f0f0a89',
        unit=('#include "halo2/source_resource_cache_pressure_tu15.hpp"',
              '#include "halo2/source_scene_device_constructor_tu15.hpp"'),
        include='#include "assets/native_tu15_resource_cache_evict.hpp"\n',
        bridge=('halo2::native_resource_cache_evict_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site,bool tail){{dispatch(v,target,site,tail);}})'),
        direct=(), dispatched=('1236a0', '16e8a0', '2dbf74')),
    '125fb0': dict(
        pin='08390398c4420c098376dcaee261696bacce18bda86e549734c50f69ac82d6bc',
        unit=('#include "halo2/source_resource_cache_pressure_tu15.hpp"',
              '#include "halo2/source_scene_device_constructor_tu15.hpp"'),
        include='#include "assets/native_tu15_resource_cache_pressure.hpp"\n',
        bridge=('halo2::native_resource_cache_pressure_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site,bool tail){{dispatch(v,target,site,tail);}})'),
        direct=(), dispatched=('13fd10', '13fe50')),
    '105420': dict(
        pin='de6b719f221bd61e71cba4c87cc67062c8868aa38ac3699625e69cae8e6234e5',
        unit='#include "halo2/source_unit_animation_cancel_tu15.hpp"',
        include='#include "gameplay/units/native_tu15_unit_action_cancel_check.hpp"\n',
        bridge=('halo2::native_unit_action_cancel_check_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site,bool tail){{dispatch(v,target,site,tail);}})'),
        direct=(), dispatched=('10a980',)),
    '116790': dict(
        pin='60fad370b1a376c3246da91273076b0433ab5eeed5080fa924a89a75326aed0c',
        unit='#include "halo2/source_unit_animation_cancel_tu15.hpp"',
        include='#include "gameplay/units/native_tu15_unit_animation_cancel.hpp"\n',
        bridge=('halo2::native_unit_animation_cancel_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site,bool tail){{dispatch(v,target,site,tail);}})'),
        direct=(), dispatched=('111b10', '111d10', 'bc380')),
    '217310': dict(
        pin=('6f91d042980ac9a4e8307299bc7d74e2af4fadcdd5dceded2f1eb2027e3b4018',
             '5290b694055854a54b4aba47bd96734d8ad44e74ca67534317f6dfc46ecc14cb',
             '2d32d89a8c2adcd116272889a4655fa274b8d4058e8f413c97e530c36b0e3238'),
        unit=('#include "halo2/source_dialogue_admission_tu15.hpp"',
              '#include "halo2/source_ai_frame_tu15.hpp"',
              'void source_run_physics_live_support_tu15('),
        include='#include "campaign/ai/native_tu15_dialogue_team_hostile.hpp"\n',
        bridge=('halo2::native_dialogue_team_hostile_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site,bool tail){{dispatch(v,target,site,tail);}})',
                'halo2::native_dialogue_team_hostile_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site,bool tail){{if(target==0xc1e90u)run_c1e90(v);else dispatch(v,target,site,tail);}})',
                'halo2::native_dialogue_team_hostile_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site,bool tail){{if(target==0xc1e90u)run_c1e90(v);else if(target==0x160a60u)run_160a60(v);else dispatch(v,target,site,tail);}})'),
        direct=((), ('c1e90',), ('160a60', 'c1e90')),
        dispatched=(('160a60', 'c1e90'), ('160a60',), ())),
    '217470': dict(
        pin='5ed93d47110c9eca05fc728a56a0e9ea5ec7b080181e30707de709cd70b4df0c',
        unit=('#include "halo2/source_dialogue_admission_tu15.hpp"',
              '#include "halo2/source_ai_frame_tu15.hpp"'),
        include='#include "campaign/ai/native_tu15_dialogue_admission_weight.hpp"\n',
        bridge=('halo2::native_dialogue_admission_weight_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v){{run_217310(v);}})'),
        direct=('217310',), dispatched=()),
    'e89b0': dict(
        pin='1e8b0dd85bd364e000548202f86b6cdef2b0f2a757744f929a03b7fd6026bb8d',
        unit='#include "halo2/source_damage_receiver_tu15.hpp"',
        include='#include "gameplay/objects/native_tu15_damage_receiver_register.hpp"\n',
        bridge=('halo2::native_damage_receiver_register_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site,bool tail){{dispatch(v,target,site,tail);}},\n'
                '        [](auto &v){{run_1e9290(v);}})'),
        direct=('1e9290',), dispatched=('bbe00',)),
    '1e9290': dict(
        pin='2862769fa4b9bd991336330327bdbbf0b1fd7e3f269e93307891a51c390ab618',
        unit='#include "halo2/source_damage_receiver_tu15.hpp"',
        include='#include "gameplay/objects/native_tu15_damage_receiver_create.hpp"\n',
        bridge=('halo2::native_damage_receiver_create_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site,bool tail){{dispatch(v,target,site,tail);}})'),
        direct=(), dispatched=('10eeb0', '1e8b00', '1e9460', '209120', '299ef0', 'e7e30')),
    'c29f0': dict(
        pin='a067ff5f352958ce1c5932b803cbed5ef358adb17e08e82e06f21bd630ab1fee',
        unit=('#include "halo2/pstencil/native_scenario_lights_tu15.hpp"',
              '#include "halo2/source_multiplayer_engines_tu15.hpp"'),
        include='#include "pstencil/native_tu15_scenario_lights_spawn.hpp"\n',
        bridge=('halo2::native_scenario_lights_spawn_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v){{run_c2550(v);}})'),
        direct=('c2550',), dispatched=()),
    'c2550': dict(
        pin='0d289b6e3348d9b6acb2ad318a0d024482c8b17b61256900953adaacd487ec25',
        unit=('#include "halo2/pstencil/native_scenario_lights_tu15.hpp"',
              '#include "halo2/source_multiplayer_engines_tu15.hpp"'),
        include='#include "pstencil/native_tu15_scenario_light_create.hpp"\n',
        bridge=('halo2::native_scenario_light_create_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site,bool tail){{dispatch(v,target,site,tail);}})'),
        direct=(), dispatched=('1447e0', '16e6a0', '30bd0', 'c2cb0', 'c3a20')),
    '1f5620': dict(
        pin='845a91f5a423e67b70cf2362a56269ac7695b83dc8b1a081c30c1842934d2166',
        unit='#include "halo2/source_damage_feedback_tu15.hpp"',
        include='#include "gameplay/units/native_tu15_unit_damage_detach.hpp"\n',
        bridge=('halo2::native_unit_damage_detach_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site,bool tail){{dispatch(v,target,site,tail);}})'),
        direct=(), dispatched=('10eeb0', '1cd6a0', '1d9f10', 'b9390', 'b9770', 'ba8c0', 'bbbc0', 'bda50')),
    'e3e20': dict(
        pin='9c8d530a181a3e1e0b8e6f22873a0cc307acf1812a083cdf1db45979b275a4ac',
        unit='#include "halo2/source_damage_feedback_tu15.hpp"',
        include='#include "gameplay/units/native_tu15_unit_damage_feedback.hpp"\n',
        bridge=('halo2::native_unit_damage_feedback_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site,bool tail){{dispatch(v,target,site,tail);}})'),
        direct=(), dispatched=('111b10', '1cc310', '30bd0', 'b95d0', 'bbbc0', 'bc200', 'bc380', 'c1a70', 'c7940', 'e1b40')),
    '387bb5': dict(
        pin='b26531a9e9fab17f86b69879202031bae5aa9f377688f5f9211944f6d28783a5',
        unit=('#include "halo2/source_sound_dma_storage_tu15.hpp"',
              '#include "halo2/source_sound_sdk_tu15.hpp"'),
        include='#include "audio/native_tu15_sound_dma_counter_init.hpp"\n',
        bridge='halo2::native_sound_dma_counter_init_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '3879cb': dict(
        pin='b7140df0ddaffef3756aa7a1d5b9ef0e9512d839560e91af9ea7978f0a261b97',
        unit='#include "halo2/source_sound_dma_storage_tu15.hpp"',
        include='#include "audio/native_tu15_sound_dma_alloc.hpp"\n',
        bridge=('halo2::native_sound_dma_alloc_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site,bool tail){{dispatch(v,target,site,tail);}})'),
        direct=(), dispatched=()),
    '38e71c': dict(
        pin='382f1727908334efb1dc19d94eae91161a4b03d85f6b4eb62c50e94a19404dca',
        unit='#include "halo2/source_sound_dma_storage_tu15.hpp"',
        include='#include "audio/native_tu15_sound_dma_descriptor_alloc.hpp"\n',
        bridge=('halo2::native_sound_dma_descriptor_alloc_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site,bool tail){{dispatch(v,target,site,tail);}},\n'
                '        [](auto &v){{run_3879cb(v);}})'),
        direct=('3879cb',), dispatched=()),
    '33b3ac': dict(
        pin=('8f21a2e9f3b3016c85d0b4a6ec4ecf2804d5a233c2dc74de2008c2e304df727d',
             '3d60ad2c2ce55f6e37798535764f323427ea4aaea145767193e6cda504f7778c',
             '4d924870e467f122027a49b3f076d8668d1f20fea757a795d0188fe851919dd2'),
        unit=('#include "halo2/source_renderer_transparent_storage_tu15.hpp"',
              '#include "halo2/source_startup_sound_storage_tu15.hpp"',
              '#include "halo2/source_sandbox_special_tu15.hpp"',
              '#include "halo2/source_final_startup_storage_tu15.hpp"',
              '#include "halo2/source_render_object_startup_tu15.hpp"',
              '#include "halo2/source_renderer_debug_storage_tu15.hpp"',
              '#include "halo2/source_ui_script_startup_tu15.hpp"',
              'void source_run_physics_live_support_tu15('),
        include='#include "rendering/renderer/native_tu15_virtual_alloc_wrapper.hpp"\n',
        bridge=('halo2::native_virtual_alloc_wrapper_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site,bool tail){{dispatch(v,target,site,tail);}})'),
        direct=((), (), ('2dbc84',)),
        dispatched=(('2dbc84',), ('2dbc84',), ())),
    '11f3f0': dict(
        pin=('ba0b185453f958731b1c7f5512be352237880004e9ec7d6bf4e309d20b2b6b87',
             '07bf49df45783767a2547b6f8e2b9389c0b7302771f7cd948a2d454885889ac7'),
        unit=('#include "halo2/source_renderer_transparent_storage_tu15.hpp"',
              '#include "halo2/source_startup_sound_storage_tu15.hpp"',
              '#include "halo2/source_final_startup_storage_tu15.hpp"',
              '#include "halo2/source_ui_script_startup_tu15.hpp"'),
        include='#include "rendering/renderer/native_tu15_virtual_alloc_topdown.hpp"\n',
        bridge=('halo2::native_virtual_alloc_topdown_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site,bool tail){{dispatch(v,target,site,tail);}},\n'
                '        [](auto &v){{run_33b3ac(v);}})'),
        direct=('33b3ac',), dispatched=('2dbc2e',)),
    '140c80': dict(
        pin=('9eaea3d5a2e3803f76e8885ae739791db12a7da0c84114f3d3fda27159461e38',
             '998a6373185d58e972d5ab2a96b1b95c2497e6d4c2d6ae85cdb5171bcdc18bd5',
             'c85e5bfefa90548e1b728311e559966846bc1453af9b47ec202da24f913efe36'),
        unit=('#include "halo2/source_renderer_transparent_storage_tu15.hpp"',
              '#include "halo2/source_final_startup_storage_tu15.hpp"',
              '#include "halo2/source_effect_particle_draw_tu15.hpp"',
              '#include "halo2/source_scene_device_constructor_tu15.hpp"'),
        include='#include "rendering/renderer/native_tu15_hash_table_alloc.hpp"\n',
        bridge=(('halo2::native_hash_table_alloc_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                 '        [](auto &v,std::uint32_t target,std::uint32_t site,bool tail){{dispatch(v,target,site,tail);}},\n'
                 '        [](auto &v){{run_32a4e0(v);}},[](auto &v){{run_140cf0(v);}})'),
                ('halo2::native_hash_table_alloc_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                 '        [](auto &v,std::uint32_t target,std::uint32_t site,bool tail){{dispatch(v,target,site,tail);}},\n'
                 '        [](auto &v){{dispatch(v,0x32a4e0u,0x140ca9u,false);}},[](auto &v){{run_140cf0(v);}})'),
                ('halo2::native_hash_table_alloc_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                 '        [](auto &v,std::uint32_t target,std::uint32_t site,bool tail){{dispatch(v,target,site,tail);}},\n'
                 '        [](auto &v){{dispatch(v,0x32a4e0u,0x140ca9u,false);}},[](auto &v){{run_140cf0(v);}})')),
        direct=(('140cf0', '32a4e0'), ('140cf0',), ('140cf0',)),
        dispatched=((), ('32a4e0',), ('32a4e0',))),
    '1e0f0': dict(
        pin=('e76f3e1b0e08725a75d531c37b0ade3282794b308414bd6cfd5ff852fb96fe6c',
             '7afca95ddf3482afff7160c93257115fe0f6e7bf14fb47993fcfc34d56be08e3'),
        unit=('#include "halo2/source_renderer_transparent_storage_tu15.hpp"',
              '#include "halo2/source_effect_particle_draw_tu15.hpp"'),
        include='#include "rendering/renderer/native_tu15_transparent_storage_init.hpp"\n',
        bridge=(('halo2::native_transparent_storage_init_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                 '        [](auto &v,std::uint32_t target,std::uint32_t site,bool tail){{dispatch(v,target,site,tail);}},\n'
                 '        [](auto &v,std::uint32_t){{run_33b3ac(v);}},[](auto &v){{run_140c80(v);}})'),
                ('halo2::native_transparent_storage_init_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                 '        [](auto &v,std::uint32_t target,std::uint32_t site,bool tail){{dispatch(v,target,site,tail);}},\n'
                 '        [](auto &v,std::uint32_t site){{dispatch(v,0x33b3acu,site,false);}},[](auto &v){{run_140c80(v);}})')),
        direct=(('140c80', '33b3ac'), ('140c80',)),
        dispatched=(('2dbc2e',), ('2dbc2e', '33b3ac'))),
    '21f3b0': dict(
        pin='683f66052dd46328c446ed13464fc2c308f94ef751c15fb7992a40b7d5b3e8c9',
        unit='#include "halo2/source_sound_chunk_readiness_tu15.hpp"',
        include='#include "audio/native_tu15_sound_chunk_busy.hpp"\n',
        bridge='halo2::native_sound_chunk_busy_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '1293f0': dict(
        pin='fad57201825bb56124d9b46991bb0576c1dfdb65edc9cb2d5222e6df544ae62d',
        unit='#include "halo2/source_sound_chunk_readiness_tu15.hpp"',
        include='#include "audio/native_tu15_sound_channel_chunk_pin.hpp"\n',
        bridge=('halo2::native_sound_channel_chunk_pin_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v){{run_21f260(v);}})'),
        direct=('21f260',), dispatched=()),
    '128970': dict(
        pin='926231c083b9c1596020532534c6c3913f28719fb7ce168878b63eadb9c2e920',
        unit='#include "halo2/source_sound_chunk_readiness_tu15.hpp"',
        include='#include "audio/native_tu15_sound_channel_chunk_ready.hpp"\n',
        bridge=('halo2::native_sound_channel_chunk_ready_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v){{run_21f260(v);}},[](auto &v){{run_1293f0(v);}})'),
        direct=('1293f0', '21f260'), dispatched=()),
    '21f260': dict(
        pin=('e09c1654e87a0d0d70f424115235f4f91f16be5537081206be0b161634dac623',
             '978689e27c008ddb45aed16916d5f2864d5a186780b902de813c55869821b874'),
        unit=('#include "halo2/source_sound_chunk_readiness_tu15.hpp"',
              'void source_run_physics_live_support_tu15('),
        include='#include "audio/native_tu15_sound_chunk_ensure_ready.hpp"\n',
        bridge=(('halo2::native_sound_chunk_ensure_ready_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                 '        [](auto &v){{dispatch(v,0x21f420u,0x21f2a3u,false);}},[](auto &v){{dispatch(v,0x2dbf74u,0x21f300u,false);}})'),
                ('halo2::native_sound_chunk_ensure_ready_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                 '        [](auto &v){{run_21f420(v);}},[](auto &v){{run_2dbf74(v);}})')),
        direct=((), ('21f420', '2dbf74')),
        dispatched=(('21f420', '2dbf74'), ())),
    'c2a80': dict(
        pin='bc8b68259b3bf9e2ddb30c739220084a75c7083fc867526bc9f251d877bf281d',
        unit='#include "halo2/source_effect_light_view_tu15.hpp"',
        include='#include "rendering/effects/native_tu15_effect_light_fade.hpp"\n',
        bridge=('halo2::native_effect_light_fade_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](long double value,std::uint16_t &status){{return native_single_spill(value,status);}})'),
        direct=(), dispatched=()),
    'c3300': dict(
        pin='2176815d63ceaea1f00951317b502ad1db5b614f67484ce96bfb4b10465c9977',
        unit='#include "halo2/source_effect_light_view_tu15.hpp"',
        include='#include "rendering/effects/native_tu15_effect_light_view_update.hpp"\n',
        bridge=('halo2::native_effect_light_view_update_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v){{run_c2a80(v);}})'),
        direct=('c2a80',), dispatched=()),
    'c35d0': dict(
        pin='69d9d3c4640a5d09d414b33d438f069a765afd9ab8d50768af25323b5e1708c5',
        unit='#include "halo2/source_effect_light_view_tu15.hpp"',
        include='#include "rendering/effects/native_tu15_effect_lights_update_all.hpp"\n',
        bridge=('halo2::native_effect_lights_update_all_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v){{run_16ea60(v);}},[](auto &v){{run_c3300(v);}})'),
        direct=('16ea60', 'c3300'), dispatched=()),
    '22c100': dict(
        pin='7f0024806e1a381fa3e7cc78019587a4855579796e552fb8340133eba9d7fb92',
        unit='#include "halo2/source_startup_state_tu15.hpp"',
        include='#include "platform/native_tu15_startup_state_init.hpp"\n',
        bridge='halo2::native_startup_state_init_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '1e7710': dict(
        pin='973b2a8f32d05dcf6150b14ed73652e4f06e02e99280beac0c9e7ff6bc4c7436',
        unit='#include "halo2/source_state_context_startup_tu15.hpp"',
        include='#include "platform/native_tu15_state_context_startup.hpp"\n',
        bridge=('halo2::native_state_context_startup_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site,bool tail){{dispatch(v,target,site,tail);}})'),
        direct=(), dispatched=('166a80',)),
    '2b27b0': dict(
        pin='2bf01d529b19e95a0feec7f69aa3fe5d90af412da9d5e1f623d4df6f19ab1829',
        unit=('#include "halo2/source_workshop_camera_start_tu15.hpp"',
              '#include "halo2/source_workshop_script_builtins_tu15.hpp"'),
        include='#include "campaign/scripting/native_tu15_workshop_camera_start.hpp"\n',
        bridge=('halo2::native_workshop_camera_start_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site,bool tail){{dispatch(v,target,site,tail);}})'),
        direct=(), dispatched=('16edd0', '211da0', '212010')),
    '377460': dict(
        pin='f45ebd0ecbd12f77664fefa1155c1ffa923d60b3a93c184596481b9ea5dd8bf8',
        unit='#include "halo2/source_bink_memory_startup_tu15.hpp"',
        include='#include "platform/media/native_tu15_bink_memory_handlers.hpp"\n',
        bridge='halo2::native_bink_memory_handlers_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '3ec900': dict(
        pin='e761ebd5fd345aa228b10bdd51d236031c30bba53c453ac4f8c92702583c8e11',
        unit='#include "halo2/source_bink_memory_startup_tu15.hpp"',
        include='#include "platform/media/native_tu15_bink_memory_thunk.hpp"\n',
        bridge=('halo2::native_bink_memory_thunk_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v){{run_377460(v);}})'),
        direct=('377460',), dispatched=()),
    '1589d0': dict(
        pin='5e7798ab669e40ba5a5871318e289abf9536932cc28b1515d78edafd799d37c2',
        unit='#include "halo2/source_bink_memory_startup_tu15.hpp"',
        include='#include "platform/media/native_tu15_bink_memory_startup.hpp"\n',
        bridge=('halo2::native_bink_memory_startup_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v){{run_3ec900(v);}})'),
        direct=('3ec900',), dispatched=()),
    '1a5410': dict(
        pin='ca876ea3894f698d99aefe990eccd7e44d3393076e3c3c3157026c89ac9b730a',
        unit='#include "halo2/source_level_handles_startup_tu15.hpp"',
        include='#include "campaign/native_tu15_level_handles_startup.hpp"\n',
        bridge=('halo2::native_level_handles_startup_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site,bool tail){{dispatch(v,target,site,tail);}})'),
        direct=(), dispatched=('16e450',)),
    '2b2d80': dict(
        pin='ceca3d9920e0fde5741d4b07316cfb073d40dc1ce388ef240ca6d4e095a40b5a',
        unit='#include "halo2/source_workshop_unit_controls_tu15.hpp"',
        include='#include "campaign/scripting/native_tu15_workshop_unit_controls_reset.hpp"\n',
        bridge=('halo2::native_workshop_unit_controls_reset_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site,bool tail){{dispatch(v,target,site,tail);}})'),
        direct=(), dispatched=('211da0',)),
    '2b2da0': dict(
        pin='d71c1e138c14cf65cd70725fa85ce49768604a7bef5201937f3ef84d47dc4d7b',
        unit='#include "halo2/source_workshop_unit_controls_tu15.hpp"',
        include='#include "campaign/scripting/native_tu15_workshop_unit_controls_active.hpp"\n',
        bridge=('halo2::native_workshop_unit_controls_active_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site,bool tail){{dispatch(v,target,site,tail);}})'),
        direct=(), dispatched=('211da0',)),
    '2ad5b0': dict(
        pin='8196299373d964e95fa8e6e96532e5031f524d41e37f9434c58e1726bedeaa13',
        unit='#include "halo2/source_workshop_unit_controls_tu15.hpp"',
        include='#include "campaign/scripting/native_tu15_workshop_unit_impervious.hpp"\n',
        bridge=('halo2::native_workshop_unit_impervious_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site,bool tail){{dispatch(v,target,site,tail);}})'),
        direct=(), dispatched=('211da0', '212010')),
    '38e75b': dict(
        pin='405f6878e9736e199b8b772121fcd7c91c0930ae6444d123d067764b2caabdf7',
        unit='#include "halo2/source_sound_configuration_tu15.hpp"',
        include='#include "audio/native_tu15_sound_apu_fifo_config.hpp"\n',
        bridge='halo2::native_sound_apu_fifo_config_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '388a1d': dict(
        pin='11bc5783dbe02d6495382088391642c5af4985b66c3f5bad2836d02f01623865',
        unit='#include "halo2/source_sound_configuration_tu15.hpp"',
        include='#include "audio/native_tu15_sound_config_reset.hpp"\n',
        bridge=('halo2::native_sound_config_reset_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site,bool tail){{dispatch(v,target,site,tail);}},\n'
                '        [](auto &v){{run_38e75b(v);}})'),
        direct=('38e75b',), dispatched=('38e2e0', '38e606', '38efea', '38f0aa')),
    '38e8c9': dict(
        pin='dc763b3ff978bb29ddf43eeb1b79227e8f3ac1796e14d5ced11e9015f8ce24c5',
        unit='#include "halo2/source_sound_configuration_tu15.hpp"',
        include='#include "audio/native_tu15_sound_apu_hw_init.hpp"\n',
        bridge=('halo2::native_sound_apu_hw_init_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site,bool tail){{dispatch(v,target,site,tail);}},\n'
                '        [](auto &v){{run_38e75b(v);}})'),
        direct=('38e75b',), dispatched=('38e574', '38e5ab', '38e606')),
    '380df0': dict(
        pin='174bf65e608c0c2bfca35ad7e2f8cb5d0a28579d2b5a1b5deb8eccd3a456672b',
        unit='#include "halo2/source_unit_cinematic_tu15.hpp"',
        include='#include "campaign/native_tu15_unit_cinematic_scale_init.hpp"\n',
        bridge='halo2::native_unit_cinematic_scale_init_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '111080': dict(
        pin='6e2b03bd8d80c9c75d45013fa3e694a00b1385dcb25a145558d43fb544496b7e',
        unit='#include "halo2/source_unit_cinematic_tu15.hpp"',
        include='#include "campaign/native_tu15_unit_emotion_set_by_name.hpp"\n',
        bridge=('halo2::native_unit_emotion_set_by_name_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v){{run_1110d0(v);}})'),
        direct=('1110d0',), dispatched=()),
    '1110d0': dict(
        pin=('0f5489f5aa16c5429f424e7515b61d2134600a6000a30804f104b9995bcf0b39',
             'e845d41480c0ffc00e36c7669f36c80e0b780d33cce2377b3906ffefda279afb'),
        unit=('#include "halo2/source_unit_cinematic_tu15.hpp"',
              'void source_run_physics_live_support_tu15('),
        include='#include "campaign/native_tu15_unit_emotion_set.hpp"\n',
        bridge='halo2::native_unit_emotion_set_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '1118c0': dict(
        pin=('0b2df65387e6854d7208f3068d01083562e0e019a23746dab85ee2178e750003',
             '43e20905d8b837676b60cad82a8feed27127c6f567ab0dfffd9e1ae4f1cb676c'),
        unit=('#include "halo2/source_unit_cinematic_tu15.hpp"',
              '#include "halo2/source_ai_actor_tu15.hpp"'),
        include='#include "campaign/native_tu15_unit_cinematic_graph_sync.hpp"\n',
        bridge=(('halo2::native_unit_cinematic_graph_sync_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                 '        [](auto &v,std::uint32_t target,std::uint32_t site,bool tail){{dispatch(v,target,site,tail);}},\n'
                 '        [](auto &v){{run_111940(v);}})'),
                ('halo2::native_unit_cinematic_graph_sync_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                 '        [](auto &v,std::uint32_t target,std::uint32_t site,bool tail){{dispatch(v,target,site,tail);}},\n'
                 '        [](auto &v){{dispatch(v,0x111940u,0x11192fu,false);}})')),
        direct=(('111940',), ()),
        dispatched=(('1d3380',), ('1d3380', '111940'))),
    '111940': dict(
        pin=('531a26c64579357cdee1a4107fecb7484b0f75ac313b38319d2f26642e37b8ea',
             '463728bbe23006f4935eea76f7551b0a37e1a283acc68200167d73cccfb8f7e3',
             'cd9e265a16c94d53bfb14eafb5ca8e82c2ecaecb13eb9e5ab2e66b923e1ec9f0'),
        unit=('#include "halo2/source_unit_cinematic_tu15.hpp"',
              'void source_run_ai_frame_tu15(',
              'void source_run_physics_live_support_tu15('),
        include='#include "campaign/native_tu15_unit_cinematic_reset.hpp"\n',
        bridge=(('halo2::native_unit_cinematic_reset_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                 '        [](auto &v){{dispatch(v,0x111720u,0x11196au,false);}},\n'
                 '        [](auto &v,std::uint32_t site){{dispatch(v,0x1708f0u,site,false);}},\n'
                 '        [](auto &v){{dispatch(v,0x111000u,0x1119f4u,false);}},\n'
                 '        [](auto &v){{dispatch(v,0x1102a0u,0x1119fbu,false);}},\n'
                 '        [](auto &v){{dispatch(v,0x115f50u,0x111a02u,false);}})'),
                ('halo2::native_unit_cinematic_reset_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                 '        [](auto &v){{run_111720(v);}},\n'
                 '        [](auto &v,std::uint32_t){{run_1708f0(v);}},\n'
                 '        [](auto &v){{run_111000(v);}},\n'
                 '        [](auto &v){{run_1102a0(v);}},\n'
                 '        [](auto &v){{run_115f50(v);}})'),
                ('halo2::native_unit_cinematic_reset_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                 '        [](auto &v){{run_111720(v);}},\n'
                 '        [](auto &v,std::uint32_t){{run_1708f0(v);}},\n'
                 '        [](auto &v){{run_111000(v);}},\n'
                 '        [](auto &v){{run_1102a0(v);}},\n'
                 '        [](auto &v){{run_115f50(v);}})')),
        direct=((), ('111720', '1708f0', '111000', '1102a0', '115f50'),
                ('111720', '1708f0', '111000', '1102a0', '115f50')),
        dispatched=(('111720', '1708f0', '111000', '1102a0', '115f50'), (), ())),
    '13ecc0': dict(
        pin='ea146fee00a5a5d313318f64aaff797ac3cd67775d26a91c37f0ec2a43e5678a',
        unit='#include "halo2/source_workshop_titles_tu15.hpp"',
        include='#include "campaign/native_tu15_cinematic_title_activate.hpp"\n',
        bridge=('halo2::native_cinematic_title_activate_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](long double x,std::uint16_t &st){{return integer_spill(x,st);}})'),
        direct=(), dispatched=()),
    '13f160': dict(
        pin='90a39ea1587649c80cb1ff4ad3aa663e965220bfad5c1be269b11b3c61314fdc',
        unit='#include "halo2/source_workshop_titles_tu15.hpp"',
        include='#include "campaign/native_tu15_cinematic_titles_update.hpp"\n',
        bridge='halo2::native_cinematic_titles_update_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '2b3620': dict(
        pin='eb5e672226b468fe26eb4fa9e69c4b47bb155e9387831c429a6524754a59f2dc',
        unit='#include "halo2/source_workshop_titles_tu15.hpp"',
        include='#include "campaign/native_tu15_workshop_title_delayed.hpp"\n',
        bridge=('halo2::native_workshop_title_delayed_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site,bool tail){{dispatch(v,target,site,tail);}},\n'
                '        [](auto &v){{run_13ecc0(v);}})'),
        direct=('13ecc0',), dispatched=('212010', '211da0')),
    '11f440': dict(
        pin='9f9148bcab145c065570898dfbfb7b6200ac10ca799f8424604f2c6a7ca0950b',
        unit=('#include "halo2/source_cache_startup_tu15.hpp"',
              '#include "halo2/source_combat_action_tu15.hpp"',
              '#include "halo2/source_map_world_support_tu15.hpp"'),
        include='#include "assets/native_tu15_xbox_language_map.hpp"\n',
        bridge='halo2::native_xbox_language_map_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '2e101c': dict(
        pin='e0eb34998c894f894f53d98c0fe7f4631cd05ba489e9866cdcac8fc8f7e1a0dd',
        unit=('#include "halo2/source_cache_startup_tu15.hpp"',
              '#include "halo2/source_sound_sdk_tu15.hpp"'),
        include='#include "assets/native_tu15_nv_setting_thunk.hpp"\n',
        bridge=('halo2::native_nv_setting_thunk_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site,bool tail){{dispatch(v,target,site,tail);}})'),
        direct=(), dispatched=()),
    '33a4a6': dict(
        pin='ba2ded23c2a8a89c4697af22d6822cc1ca0ee40d32466c07652ab9c8d140ef55',
        unit='#include "halo2/source_cache_startup_tu15.hpp"',
        include='#include "assets/native_tu15_xbox_get_language.hpp"\n',
        bridge=('halo2::native_xbox_get_language_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v){{run_2e101c(v);}})'),
        direct=('2e101c',), dispatched=()),
    '1392b0': dict(
        pin='943a9da49e1ea3a2e975ecf4c4ce38e969dd6d2ebb7f7a3c6464b0da9f96b2c7',
        unit='#include "halo2/source_cache_startup_tu15.hpp"',
        include='#include "assets/native_tu15_cache_file_create.hpp"\n',
        bridge=('halo2::native_cache_file_create_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site,bool tail){{dispatch(v,target,site,tail);}})'),
        direct=(), dispatched=('139fa0', '2dc640', '2dbe2a', '33bb15', '2dbc2e', '2dbc56')),
    '21ce50': dict(
        pin='5ed25b1df458ad307e08ab412c06640cb7e091149b948b0dcfcafe3ec7114c2b',
        unit='#include "halo2/source_cache_startup_tu15.hpp"',
        include='#include "assets/native_tu15_cache_dir_ensure.hpp"\n',
        bridge=('halo2::native_cache_dir_ensure_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site,bool tail){{dispatch(v,target,site,tail);}},\n'
                '        [](auto &v){{run_1392b0(v);}})'),
        direct=('1392b0',), dispatched=('139e00', '1393d0')),
    '21c0a0': dict(
        pin='dd4ba8cb5576d4e9affa82c178ee827fc42f4e5c755b3f7b906f82251d8c9e57',
        unit='#include "halo2/source_cache_startup_tu15.hpp"',
        include='#include "assets/native_tu15_cache_startup_init.hpp"\n',
        bridge=('halo2::native_cache_startup_init_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v){{run_21ce50(v);}},\n'
                '        [](auto &v){{run_33a4a6(v);}},\n'
                '        [](auto &v){{run_11f440(v);}})'),
        direct=('21ce50', '33a4a6', '11f440'), dispatched=()),
    '166ae0': dict(
        pin=('24a52d12e109fb82553a233708cf04c881223ed85f73cab53f5d1a7315d448eb',
             '9c63022c18ebe562acbdaf8d50b50390085f820f42eeef328f7eb5f09f9d6835'),
        unit=('#include "halo2/source_renderer_tail_storage_tu15.hpp"',
              '#include "halo2/source_recorded_animation_tu15.hpp"',
              '#include "halo2/source_campaign_cinematic_tu15.hpp"',
              '#include "halo2/source_final_startup_storage_tu15.hpp"',
              '#include "halo2/source_lens_draw_tu15.hpp"',
              '#include "halo2/source_render_object_startup_tu15.hpp"',
              '#include "halo2/source_map_world_support_tu15.hpp"',
              '#include "halo2/source_ui_script_startup_tu15.hpp"'),
        include='#include "rendering/renderer/native_tu15_crc32_table_init.hpp"\n',
        bridge='halo2::native_crc32_table_init_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '166a80': dict(
        pin=('04342f6cf4e03e25d67e94642c8042eef9efd957ed21250bc75e536798368f81',
             '705f8c2c8384fcc4851a0f98f58cd739ea6b315cb6cad11e1a8bfd708aa46015',
             '2076dbac8c44b77376c7af5f3d0d71953978cf2f8fdd1f037a40349125aef358',
             'fc4951ec618ffe24a0781f701aae66b341c8460a8b510b493e1b1ae5a18cc244'),
        unit=('#include "halo2/source_renderer_tail_storage_tu15.hpp"',
              '#include "halo2/source_recorded_animation_tu15.hpp"',
              '#include "halo2/source_campaign_cinematic_tu15.hpp"',
              '#include "halo2/source_final_startup_storage_tu15.hpp"',
              '#include "halo2/source_lens_draw_tu15.hpp"',
              '#include "halo2/source_render_object_startup_tu15.hpp"',
              '#include "halo2/source_map_world_support_tu15.hpp"',
              '#include "halo2/source_ui_script_startup_tu15.hpp"',
              'void source_run_physics_live_support_tu15(',
              '#include "halo2/source_effect_particle_frame_tu15.hpp"'),
        include='#include "rendering/renderer/native_tu15_crc32_update.hpp"\n',
        bridge=(('halo2::native_crc32_update_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                 '        [](auto &v){{run_166ae0(v);}})'),
                ('halo2::native_crc32_update_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                 '        [](auto &v){{run_166ae0(v);}})'),
                ('halo2::native_crc32_update_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                 '        [](auto &v){{dispatch(v,0x166ae0u,0x166a96u,false);}})'),
                ('halo2::native_crc32_update_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                 '        [](auto &v){{dispatch(v,0x166ae0u,0x166a96u,false);}})')),
        direct=(('166ae0',), ('166ae0',), (), ()),
        dispatched=((), (), ('166ae0',), ('166ae0',))),
    '20e90': dict(
        pin='6320b37ab4eca2c963e4ec52b5040e13a64adb4fd8cfee6737b679653265bb63',
        unit='#include "halo2/source_renderer_tail_storage_tu15.hpp"',
        include='#include "rendering/renderer/native_tu15_renderer_tail_state_init.hpp"\n',
        bridge=('halo2::native_renderer_tail_state_init_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v){{run_166a80(v);}})'),
        direct=('166a80',), dispatched=()),
    '1fb90': dict(
        pin='4ffbffca391316c9cfb4fc41175596d614caf68d676dd2020452355cbd32ecd4',
        unit='#include "halo2/source_renderer_tail_storage_tu15.hpp"',
        include='#include "rendering/renderer/native_tu15_renderer_bloom_state_init.hpp"\n',
        bridge=('halo2::native_renderer_bloom_state_init_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v){{run_166a80(v);}})'),
        direct=('166a80',), dispatched=()),
    '12822': dict(
        pin='15f377c2bf6164e0c24a1a5698f36f8ca7719d27c71fd3db97c0f38f31fcd584',
        unit='#include "halo2/source_renderer_tail_storage_tu15.hpp"',
        include='#include "rendering/renderer/native_tu15_renderer_tail_storage_init.hpp"\n',
        bridge=('halo2::native_renderer_tail_storage_init_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v){{run_20e30(v);}},\n'
                '        [](auto &v){{run_166a80(v);}},\n'
                '        [](auto &v){{run_20e90(v);}})'),
        direct=('20e30', '166a80', '20e90'), dispatched=()),
    '21feb0': dict(
        pin='6e895f21a360e12d8329da7de48b9ca2934703ae24f0802e81ab63bb002a8a54',
        unit='#include "halo2/source_sound_properties_tu15.hpp"',
        include='#include "audio/native_tu15_sound_def_extra_info.hpp"\n',
        bridge='halo2::native_sound_def_extra_info_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '1974b0': dict(
        pin=('ea3af53913d3c8615d62ec6ba4f78042292a50dc5b0345e6754faa821ab756eb',
             'dbdb4893464c3c826bce8ec2ad3e06d48a5288519e13dff453b1a3f97fa7b4f7'),
        unit=('#include "halo2/source_sound_properties_tu15.hpp"',
              '#include "halo2/source_combat_action_tu15.hpp"'),
        include='#include "audio/native_tu15_sound_property_id_map.hpp"\n',
        bridge='halo2::native_sound_property_id_map_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '18ff60': dict(
        pin='e068b66b1bba9368483cde778e4e0ab86a4699225c07041d193074de83501043',
        unit=('#include "halo2/source_sound_properties_tu15.hpp"',
              'void source_run_physics_live_support_tu15('),
        include='#include "audio/native_tu15_sound_tag_extra_info.hpp"\n',
        bridge='halo2::native_sound_tag_extra_info_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '18fe80': dict(
        pin=('70632cd4f16e2de9dbc77d6d6e5871d8eb42e6357f87a98ac8f459a824ed7337',
             '1ce37515b3f86e630cbc38397dcbf6b31adcd807ddb8f29a0e7817b7aa050dbb'),
        unit=('#include "halo2/source_sound_properties_tu15.hpp"',
              'void source_run_physics_live_support_tu15('),
        include='#include "audio/native_tu15_sound_source_extra_info.hpp"\n',
        bridge=(('halo2::native_sound_source_extra_info_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                 '        [](auto &v){{run_21feb0(v);}})'),
                ('halo2::native_sound_source_extra_info_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                 '        [](auto &v){{dispatch(v,0x21feb0u,0x18ff57u,true);}})')),
        direct=(('21feb0',), ()),
        dispatched=((), ('21feb0',))),
    '2290c0': dict(
        pin='e38502219018a77ceea7916296c4ad20d60af896315353b35b3b2397880c3975',
        unit='#include "halo2/source_sound_properties_tu15.hpp"',
        include='#include "audio/native_tu15_sound_channel_properties.hpp"\n',
        bridge=('halo2::native_sound_channel_properties_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v){{run_18fe80(v);}},\n'
                '        [](auto &v){{run_18ff60(v);}},\n'
                '        [](auto &v){{run_1974b0(v);}})'),
        direct=('18fe80', '18ff60', '1974b0'), dispatched=()),
    'e7790': dict(
        pin='bd788be757f73db59f9a18d56a0855ce0d81690f504a4a88e3c4b2d017012a4e',
        unit=('#include "halo2/source_physics_deactivation_tu15.hpp"',
              '#include "halo2/death_cycle_runtime_tu15.hpp"'),
        include='#include "physics/native_tu15_biped_active_mode_guard.hpp"\n',
        bridge=('halo2::native_biped_active_mode_guard_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site,bool tail){{dispatch(v,target,site,tail);}})'),
        direct=(), dispatched=('e65a0',)),
    'f20c0': dict(
        pin='a57eeffaf8cf1fb048e2deaeae388898a49404f141eabd37e49f264e5e19810a',
        unit='#include "halo2/source_physics_deactivation_tu15.hpp"',
        include='#include "physics/native_tu15_vehicle_active_controls_check.hpp"\n',
        bridge='halo2::native_vehicle_active_controls_check_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '1d9b70': dict(
        pin='103804b32138a517b32c29c990d54ebf48bb321fd0dde3b4b7bd9acc2e885428',
        unit='#include "halo2/source_physics_deactivation_tu15.hpp"',
        include='#include "physics/native_tu15_physics_deactivation_check.hpp"\n',
        bridge=('halo2::native_physics_deactivation_check_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v){{run_1d9bc0(v);}},\n'
                '        [](auto &v){{run_31e690(v);}})'),
        direct=('1d9bc0', '31e690'), dispatched=()),
    '1d9bc0': dict(
        pin=('8213ecb843c8b167be870ac17f70d58fd53a40c49655793b3974c66e6d26469b',
             'd4bd2e2414abd7eb98d2c19c74d9f0fe212b435a852c944ca76d0c2f424c73c1'),
        unit=('#include "halo2/source_physics_deactivation_tu15.hpp"',
              '#include "halo2/death_cycle_runtime_tu15.hpp"'),
        include='#include "physics/native_tu15_physics_deactivation_override.hpp"\n',
        bridge=(('halo2::native_physics_deactivation_override_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                 '        [](auto &v){{run_f20c0(v);}},\n'
                 '        [](auto &v){{run_e7790(v);}})'),
                ('halo2::native_physics_deactivation_override_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                 '        [](auto &v){{dispatch(v,0xf20c0u,0x1d9c34u,false);}},\n'
                 '        [](auto &v){{run_e7790(v);}})')),
        direct=(('f20c0', 'e7790'), ('e7790',)),
        dispatched=((), ('f20c0',))),
    '31e690': dict(
        pin='c54bf35150d5df3a93d57ecccf7be722310e1a7b989306e5e21602090c4a02d9',
        unit=('#include "halo2/source_physics_deactivation_tu15.hpp"',
              '#include "halo2/death_cycle_runtime_tu15.hpp"'),
        include='#include "physics/native_tu15_havok_high_freq_deactivate.hpp"\n',
        bridge='halo2::native_havok_high_freq_deactivate_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    # Round 16: 24 owners (37 copies across 12 units; 6 entire units -> 100% native)
    '25940': dict(
        pin='d093a6e0a602340edbaef7d887fb880d736f3d4ca334cd0d7942c4ed209a5191',
        unit=('#include "halo2/source_particle_target_tu15.hpp"',
              '#include "halo2/source_texture_camera_producer_tu15.hpp"'),
        include='#include "rendering/effects/native_tu15_render_target_active_id.hpp"\n',
        bridge='halo2::native_render_target_active_id_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '1dcd0': dict(
        pin='a69757adda647052ad56c3164c68281731c540626e745d52edee388e7fc78752',
        unit='#include "halo2/source_particle_target_tu15.hpp"',
        include='#include "rendering/effects/native_tu15_render_target_surface_first.hpp"\n',
        bridge='halo2::native_render_target_surface_first_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '1dd00': dict(
        pin='2f55c678ada86f20b17c75c2345023cde04fef8bf06d4a21b57353414e743861',
        unit='#include "halo2/source_particle_target_tu15.hpp"',
        include='#include "rendering/effects/native_tu15_render_target_surface_at.hpp"\n',
        bridge='halo2::native_render_target_surface_at_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '1cd10': dict(
        pin='466635062cec88076d70339f1f0f1cbff6a7324ebf04cff529135f8d0181a798',
        unit='#include "halo2/source_particle_target_tu15.hpp"',
        include='#include "rendering/effects/native_tu15_render_target_bind.hpp"\n',
        bridge=('halo2::native_render_target_bind_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site,bool tail){{dispatch(v,target,site,tail);}})'),
        direct=(), dispatched=('401c10', '401950')),
    '14ba0': dict(
        pin='dda5b713ba74645379d452ca9a306a08f5aa022fbf0f477ae742ddddad4f4064',
        unit='#include "halo2/source_particle_target_tu15.hpp"',
        include='#include "rendering/effects/native_tu15_render_target_select.hpp"\n',
        bridge=('halo2::native_render_target_select_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](std::uint32_t p,SourcePhysicsContactImage image){{return canonical_branch(p,image);}},\n'
                '        [](auto &v){{run_1dcd0(v);}},[](auto &v){{run_1dd00(v);}},\n'
                '        [](auto &v){{run_1cd10(v);}},[](auto &v){{run_25940(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site,bool tail){{dispatch(v,target,site,tail);}})'),
        direct=('1dcd0', '1dd00', '1cd10', '25940'), dispatched=('407c00', '32cc0c', '4021e0')),
    '169d0': dict(
        pin='694eb840b189bdaea16a4f4c52b42b20981cf813e6da87dda77ce6a8633d5468',
        unit='#include "halo2/source_renderer_request_tu15.hpp"',
        include='#include "rendering/renderer/native_tu15_renderer_display_defaults.hpp"\n',
        bridge='halo2::native_renderer_display_defaults_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '16a10': dict(
        pin='c1b5f4d89a426f30eb0a0651c42589b20c5e7f87e8c925e5f676191a4556f969',
        unit='#include "halo2/source_renderer_request_tu15.hpp"',
        include='#include "rendering/renderer/native_tu15_renderer_display_bounds.hpp"\n',
        bridge='halo2::native_renderer_display_bounds_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '128a0': dict(
        pin='e3c8d2df702cf96c50aa9ab0bd2ae273ca51e2db0c8f3c77eeb9d4e47922434c',
        unit='#include "halo2/source_renderer_request_tu15.hpp"',
        include='#include "rendering/renderer/native_tu15_renderer_device_request.hpp"\n',
        bridge=('halo2::native_renderer_device_request_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site,bool tail){{dispatch(v,target,site,tail);}})'),
        direct=(), dispatched=('3ff320', '4018a0')),
    '12560': dict(
        pin='5f00dc61b1a726389e476711fb26d442e5feafac788aad4326c9be995789089f',
        unit='#include "halo2/source_renderer_request_tu15.hpp"',
        include='#include "rendering/renderer/native_tu15_renderer_startup_init.hpp"\n',
        bridge=('halo2::native_renderer_startup_init_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v){{run_169d0(v);}},[](auto &v){{run_16a10(v);}},\n'
                '        [](auto &v){{run_128a0(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site,bool tail){{dispatch(v,target,site,tail);}})'),
        direct=('169d0', '16a10', '128a0'),
        dispatched=('16af0', '1c190', '1c7f0', '1d3d0', '4025b0', '400ef0', '3ff5d0', '3ffdd0', '3ffa90',
                    '3ffe00', '1d640', '145e0', '14830', '1d750', '1d0c0', '1e0f0', '1efd0', '1fb90',
                    '1303c0', '12ebe0', '20e30', '166a80', '20e90')),
    '383d70': dict(
        pin='4f67e7d41fb35d69aee6ebbea6920ef45f043a244bc94a11016b45aae4696447',
        unit=('#include "halo2/source_sound_codec_events_tu15.hpp"',
              '#include "halo2/source_sound_frontend_dpc_tu15.hpp"',
              '#include "halo2/source_sound_frontend_events_tu15.hpp"',
              '#include "halo2/source_sound_hardware_storage_tu15.hpp"',
              '#include "halo2/source_sound_reset_tu15.hpp"',
              '#include "halo2/source_sound_timed_notifications_tu15.hpp"'),
        include='#include "audio/native_tu15_sound_irql_raise.hpp"\n',
        bridge=('halo2::native_sound_irql_raise_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site,bool tail){{dispatch(v,target,site,tail);}})'),
        direct=(), dispatched=()),
    '383d92': dict(
        pin='8734dccc5aa1ae2a807fe2566cc3d8e124724a34989d37b0e08eaab68b357f22',
        unit=('#include "halo2/source_sound_codec_events_tu15.hpp"',
              '#include "halo2/source_sound_frontend_dpc_tu15.hpp"',
              '#include "halo2/source_sound_frontend_events_tu15.hpp"',
              '#include "halo2/source_sound_hardware_storage_tu15.hpp"',
              '#include "halo2/source_sound_reset_tu15.hpp"',
              '#include "halo2/source_sound_timed_notifications_tu15.hpp"'),
        include='#include "audio/native_tu15_sound_irql_lower.hpp"\n',
        bridge=('halo2::native_sound_irql_lower_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site,bool tail){{dispatch(v,target,site,tail);}})'),
        direct=(), dispatched=()),
    '38f1f4': dict(
        pin='2a39bc474c73c0ae7eababa4fe7ca05919f05242b939a174669cf1e5afb7e86b',
        unit='#include "halo2/source_sound_codec_events_tu15.hpp"',
        include='#include "audio/native_tu15_sound_codec_channel_complete.hpp"\n',
        bridge=('halo2::native_sound_codec_channel_complete_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site,bool tail){{dispatch(v,target,site,tail);}})'),
        direct=(), dispatched=('38edf4', '38f05c')),
    '38f24b': dict(
        pin='06dcb5c1317444f275ce979852608a735bf33b05a4ae17c921568d498ab5e87a',
        unit='#include "halo2/source_sound_codec_events_tu15.hpp"',
        include='#include "audio/native_tu15_sound_codec_isr.hpp"\n',
        bridge=('halo2::native_sound_codec_isr_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v){{run_38f1f4(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site,bool tail){{dispatch(v,target,site,tail);}})'),
        direct=('38f1f4',), dispatched=()),
    '38f378': dict(
        pin='57bf55207f81b6dbda949fe4c87f1b1ff83d729b56da7bb4015bb66c09567580',
        unit='#include "halo2/source_sound_codec_events_tu15.hpp"',
        include='#include "audio/native_tu15_sound_codec_isr_wrapper.hpp"\n',
        bridge=('halo2::native_sound_codec_isr_wrapper_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v){{run_38f24b(v);}})'),
        direct=('38f24b',), dispatched=()),
    '38f3d4': dict(
        pin=('8b0c4788f23ca1f5ce1b13d47892b2c2fb06bd4c36f4c08317f6fb9a74a35eb9',
             'b4fbdb16f1835645afe2ecb4e9ea1e9b2e80d08a05e4220b4ab289a06268db5c'),
        unit=('#include "halo2/source_sound_codec_events_tu15.hpp"',
              '#include "halo2/source_sound_reset_tu15.hpp"'),
        include='#include "audio/native_tu15_sound_codec_shutdown.hpp"\n',
        bridge=(('halo2::native_sound_codec_shutdown_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                 '        [](auto &v){{run_383d70(v);}},[](auto &v){{run_383d92(v);}},\n'
                 '        [](auto &v){{dispatch(v,0x38f395u,0x38f42cu,false);}},\n'
                 '        [](auto &v,std::uint32_t target,std::uint32_t site,bool tail){{dispatch(v,target,site,tail);}})'),
                ('halo2::native_sound_codec_shutdown_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                 '        [](auto &v){{run_383d70(v);}},[](auto &v){{run_383d92(v);}},\n'
                 '        [](auto &v){{run_38f395(v);}},\n'
                 '        [](auto &v,std::uint32_t target,std::uint32_t site,bool tail){{dispatch(v,target,site,tail);}})')),
        direct=(('383d70', '383d92'), ('383d70', '383d92', '38f395')),
        dispatched=(('38f395',), ())),
    '38f443': dict(
        pin='39430c57d1f64e1f7dd6fe27e58035155279c0aec9d1325edf2c45cc042da713',
        unit='#include "halo2/source_sound_codec_events_tu15.hpp"',
        include='#include "audio/native_tu15_sound_codec_shutdown_thunk.hpp"\n',
        bridge=('halo2::native_sound_codec_shutdown_thunk_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v){{run_38f3d4(v);}})'),
        direct=('38f3d4',), dispatched=()),
    '38f53e': dict(
        pin='0ee31182ff7c56033581b86515cf4f936b3f2895ef1a94eb7786507e54177355',
        unit='#include "halo2/source_sound_hardware_storage_tu15.hpp"',
        include='#include "audio/native_tu15_sound_apu_scratch_size.hpp"\n',
        bridge='halo2::native_sound_apu_scratch_size_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '38a57d': dict(
        pin='e44befefb0361c290026b00729f2930d0faa2767ead8b1fd2a11726c667a6eba',
        unit='#include "halo2/source_sound_hardware_storage_tu15.hpp"',
        include='#include "audio/native_tu15_sound_allocator_init.hpp"\n',
        bridge='halo2::native_sound_allocator_init_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '38a313': dict(
        pin='94553238dcfc3f9ff519f9683035a03ecf8a89b64bd9b125d03586ec72e35c0c',
        unit='#include "halo2/source_sound_hardware_storage_tu15.hpp"',
        include='#include "audio/native_tu15_sound_allocator_free_link.hpp"\n',
        bridge='halo2::native_sound_allocator_free_link_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '38a603': dict(
        pin='fa0f0457ad84afe02f3859dad73f164d68a5f6a4ee5b50deb7bc5f1fdc55d0a5',
        unit='#include "halo2/source_sound_hardware_storage_tu15.hpp"',
        include='#include "audio/native_tu15_sound_allocator_add_block.hpp"\n',
        bridge=('halo2::native_sound_allocator_add_block_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v){{run_383d70(v);}},[](auto &v){{run_38a313(v);}},[](auto &v){{run_383d92(v);}})'),
        direct=('383d70', '38a313', '383d92'), dispatched=()),
    '38e996': dict(
        pin='8ef6a6509abd06955af75da4c7e6e63691231432873a774deeab75a471fef7cd',
        unit='#include "halo2/source_sound_hardware_storage_tu15.hpp"',
        include='#include "audio/native_tu15_sound_hardware_regions_init.hpp"\n',
        bridge=('halo2::native_sound_hardware_regions_init_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v){{run_38f53e(v);}},[](auto &v){{run_38a57d(v);}},[](auto &v){{run_38a603(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site,bool tail){{dispatch(v,target,site,tail);}})'),
        direct=('38f53e', '38a57d', '38a603'), dispatched=('38524f', '387a32', '38e71c')),
    '12db00': dict(
        pin='68d209bf5556a94ed85141b26c6c76aeecb3696144fa144bd79cea484c092efa',
        unit=('#include "halo2/source_loop_combined_routing_tu15.hpp"',
              '#include "halo2/source_campaign_audio_tu15.hpp"'),
        include='#include "audio/native_tu15_sound_range_normalize.hpp"\n',
        bridge='halo2::native_sound_range_normalize_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '2b9450': dict(
        pin='cc4e975f94607bd3d66c3a2d1b59ee93892fb12cec884887366a728af0117b38',
        unit='#include "halo2/source_loop_combined_routing_tu15.hpp"',
        include='#include "audio/native_tu15_loop_combined_routing.hpp"\n',
        bridge=('halo2::native_loop_combined_routing_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v){{run_12db00(v);}})'),
        direct=('12db00',), dispatched=()),
    '1055f0': dict(
        pin='ba0f56146176f8e51cb7095da0506966c01a1612d55b8016a56ec734e9df0d70',
        unit='#include "halo2/source_weapon_hud_tu15.hpp"',
        include='#include "gameplay/weapons/native_tu15_weapon_hud_snapshot.hpp"\n',
        bridge=('halo2::native_weapon_hud_snapshot_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site,bool tail){{dispatch(v,target,site,tail);}})'),
        direct=(), dispatched=('1059c0', '10b330', 'bcdf0', 'bad60')),
    '1d640': dict(
        pin='7dd9ea14da29eeccbce4ea3ce634255219c6c979ac070b2eefd8f4be813adf0b',
        unit='#include "halo2/source_renderer_resource_storage_tu15.hpp"',
        include='#include "rendering/renderer/native_tu15_renderer_resource_storage_init.hpp"\n',
        bridge='halo2::native_renderer_resource_storage_init_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '1fcb0': dict(
        pin='76b8e06b7a479b9a0b9256d0177d898be7c61cfd3df44d62c646e2c4899c2051',
        unit='#include "halo2/source_campaign_screen_tu15.hpp"',
        include='#include "campaign/native_tu15_campaign_screen_clear.hpp"\n',
        bridge='halo2::native_campaign_screen_clear_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '1fce0': dict(
        pin='612cc584938da52969ceeea94a169219490844acd7c8ebe77cf0e52695f6de86',
        unit='#include "halo2/source_campaign_screen_tu15.hpp"',
        include='#include "campaign/native_tu15_campaign_screen_flag_reset.hpp"\n',
        bridge='halo2::native_campaign_screen_flag_reset_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '32a4e0': dict(
        pin=('fce0132962550111e65bcf194f7309640f1ade805dc21ed3d5ec3a268ecbc149',
             '600597ef82f70f99f45f9a714b73f6aeac897a55393e2c7eb3d3a7211273f971'),
        unit=('#include "halo2/source_renderer_transparent_storage_tu15.hpp"',
              '#include "halo2/source_startup_sound_storage_tu15.hpp"',
              '#include "halo2/source_recorded_animation_tu15.hpp"',
              '#include "halo2/source_final_startup_storage_tu15.hpp"',
              '#include "halo2/source_render_object_startup_tu15.hpp"',
              '#include "halo2/source_renderer_debug_storage_tu15.hpp"',
              'void source_run_level_handles_new_map_tu15(',
              'void source_run_physics_live_support_tu15(',
              '#include "halo2/source_ui_script_startup_tu15.hpp"'),
        include='#include "platform/native_tu15_crt_strncpy.hpp"\n',
        bridge='halo2::native_crt_strncpy_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '1af490': dict(
        pin='14fe2689be8dd63f9ace02f9cbbb9f8a19c82d21a6d6543ba9effc5808f7c82e',
        unit='#include "halo2/source_targeting_input_tu15.hpp"',
        include='#include "gameplay/units/native_tu15_biped_targeting_velocity.hpp"\n',
        bridge=('halo2::native_biped_targeting_velocity_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site,bool tail){{dispatch(v,target,site,tail);}})'),
        direct=(), dispatched=('10eeb0', '1d8cd0', 'bbe00', 'bc200', 'bcdf0', 'e65a0')),
    '1ad4f0': dict(
        pin='7f677c1a73c220dc9a4cb421ddb8579377840c3069bbf128cb8e86de5fcb1526',
        unit='#include "halo2/source_targeting_input_tu15.hpp"',
        include='#include "gameplay/units/native_tu15_targeting_input_update.hpp"\n',
        bridge=('halo2::native_targeting_input_update_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site,bool tail){{dispatch(v,target,site,tail);}},\n'
                '        [](auto &v){{run_1af490(v);}})'),
        direct=('1af490',), dispatched=('158290', '1adc90', '1adf60', 'bcf70', 'cdbb0', 'cdcf0')),
    '2531e0': dict(
        pin='073bea0b11289a94ea3ad8723f91b251216387e3df31965024196140accbae74',
        unit='#include "halo2/source_sound_listener_selection_tu15.hpp"',
        include='#include "audio/native_tu15_bsp_cluster_acoustic_entry.hpp"\n',
        bridge='halo2::native_bsp_cluster_acoustic_entry_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '253070': dict(
        pin=('2cdc18a1fbd3e5fbad86e21bc27920269904ed4a353a4f01cd49ae11a6cf4a4b',
             'b92d423e2d9f9802e851d9213d4bdb2f2f71747389bad7a6a0baff4cb61248df'),
        unit=('#include "halo2/source_sound_listener_selection_tu15.hpp"',
              '#include "halo2/source_object_loop_audio_tu15.hpp"',
              'void source_run_physics_live_support_tu15('),
        include='#include "audio/native_tu15_bsp_cluster_acoustic_distance.hpp"\n',
        bridge=(('halo2::native_bsp_cluster_acoustic_distance_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                 '        [](auto &v){{run_2531e0(v);}})'),
                ('halo2::native_bsp_cluster_acoustic_distance_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                 '        [](auto &v){{dispatch(v,0x2531e0u,0x25310au,false);}})')),
        direct=(('2531e0',), ()),
        dispatched=((), ('2531e0',))),
    '2287b0': dict(
        pin='aead1b3bf04cd993202a6a8eca239cb9546a596ef849f25946657813c0f69e51',
        unit='#include "halo2/source_sound_listener_selection_tu15.hpp"',
        include='#include "audio/native_tu15_sound_listener_audible_check.hpp"\n',
        bridge=('halo2::native_sound_listener_audible_check_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v){{run_253070(v);}})'),
        direct=('253070',), dispatched=()),
    '12a930': dict(
        pin='a230d439b7e628f76d06cc0ad1a734bd4ab5b4bc21cde209cfd43d9090261c19',
        unit='#include "halo2/source_sound_listener_selection_tu15.hpp"',
        include='#include "audio/native_tu15_sound_listener_squared_distance.hpp"\n',
        bridge='halo2::native_sound_listener_squared_distance_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '12a810': dict(
        pin='27589f561f43543efd2c412ba275678ee529b27f48f8c2834b47ad43af29afb5',
        unit='#include "halo2/source_sound_listener_selection_tu15.hpp"',
        include='#include "audio/native_tu15_sound_listener_select_closest.hpp"\n',
        bridge=('halo2::native_sound_listener_select_closest_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v){{run_12a930(v);}},[](auto &v){{run_2287b0(v);}})'),
        direct=('12a930', '2287b0'), dispatched=()),
    '21f780': dict(
        pin='90a4528031a5f670f0c6be5415680cd6c19461099caac6d58122d508f373adf4',
        unit=('#include "halo2/source_sound_gain_tu15.hpp"',
              '#include "halo2/source_loop_combined_publication_tu15.hpp"'),
        include='#include "audio/native_tu15_sound_class_primary_gain.hpp"\n',
        bridge='halo2::native_sound_class_primary_gain_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '21f7f0': dict(
        pin='ec44e44e31eee0acdf79f82c24a1ec7a8e62fb2cb9962cb143ea7b4521ca441f',
        unit=('#include "halo2/source_sound_gain_tu15.hpp"',
              '#include "halo2/source_loop_combined_publication_tu15.hpp"'),
        include='#include "audio/native_tu15_sound_class_secondary_gain.hpp"\n',
        bridge='halo2::native_sound_class_secondary_gain_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '129b20': dict(
        pin='e0f347d848c4baa4afda357e71500984fc6d678856aab77d0ef31bef96936e79',
        unit=('#include "halo2/source_sound_gain_tu15.hpp"',
              '#include "halo2/source_loop_combined_publication_tu15.hpp"'),
        include='#include "audio/native_tu15_sound_class_ducking_gain.hpp"\n',
        bridge=('halo2::native_sound_class_ducking_gain_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v){{run_228220(v);}})'),
        direct=('228220',), dispatched=()),
    '220000': dict(
        pin='705da42254c452ff8f7faae3c4e7de4d125dcb6ee38ddf8309d62328272988a5',
        unit=('#include "halo2/source_sound_gain_tu15.hpp"',
              '#include "halo2/source_loop_combined_publication_tu15.hpp"'),
        include='#include "audio/native_tu15_sound_db_to_linear.hpp"\n',
        bridge='halo2::native_sound_db_to_linear_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '220200': dict(
        pin=('8d99fa27e7a2422bef59f2df18bc474260035fea529924446a5db00211f936a5',
             'd5a06cf2ab937318191a8b445083968aa07d4285731132cb0e38f684a4c20219'),
        unit=('#include "halo2/source_sound_gain_tu15.hpp"',
              '#include "halo2/source_loop_combined_publication_tu15.hpp"',
              'void source_run_scene_device_constructor_tu15('),
        include='#include "audio/native_tu15_sound_linear_to_db.hpp"\n',
        bridge='halo2::native_sound_linear_to_db_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '127cf0': dict(
        pin='8ae9a2e3413c4042d459caf446061ae1a46f0d02ff957cfda498cc60c227a087',
        unit=('#include "halo2/source_sound_gain_tu15.hpp"',
              '#include "halo2/source_loop_combined_publication_tu15.hpp"'),
        include='#include "audio/native_tu15_sound_class_gain_blend.hpp"\n',
        bridge=('halo2::native_sound_class_gain_blend_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v){{run_21f7f0(v);}},[](auto &v){{run_21f780(v);}},\n'
                '        [](auto &v){{run_220000(v);}},[](auto &v){{run_220200(v);}},[](auto &v){{run_129b20(v);}})'),
        direct=('129b20', '21f780', '21f7f0', '220000', '220200'), dispatched=()),
    '2216d0': dict(
        pin='e4e7cc1464d2626784eafcf33989170af905d1d13767e4d404c91743e741521f',
        unit='#include "halo2/source_loop_combined_publication_tu15.hpp"',
        include='#include "audio/native_tu15_loop_combined_publication.hpp"\n',
        bridge=('halo2::native_loop_combined_publication_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v){{run_220200(v);}},[](auto &v){{run_127cf0(v);}})'),
        direct=('127cf0', '220200'), dispatched=()),
    '134ad0': dict(
        pin='0e0bf61e547c8cb94c40098780b5fde7bc482cc1e8f053d81e79e391ef91fb60',
        unit=('#include "halo2/source_campaign_dof_recipe_tu15.hpp"',
              '#include "halo2/source_loading_program_tu15.hpp"'),
        include='#include "campaign/native_tu15_float_to_argb_alpha.hpp"\n',
        bridge='halo2::native_float_to_argb_alpha_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '20f10': dict(
        pin='c766ffc4bd0bad82f033c679c70f81c591747f82f07a9b64d7d53f528aa16a5b',
        unit='#include "halo2/source_campaign_dof_recipe_tu15.hpp"',
        include='#include "campaign/native_tu15_campaign_dof_shader_apply.hpp"\n',
        bridge=('halo2::native_campaign_dof_shader_apply_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site,bool tail){{dispatch(v,target,site,tail);}})'),
        direct=(), dispatched=('1349e0', '4044b0')),
    '21180': dict(
        pin='6e073000f612da1e6f89e01ed1b55ed2e138493fb0eec2e818219ac89f32aa5e',
        unit='#include "halo2/source_campaign_dof_recipe_tu15.hpp"',
        include='#include "campaign/native_tu15_campaign_dof_blur_passes.hpp"\n',
        bridge=('halo2::native_campaign_dof_blur_passes_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site,bool tail){{dispatch(v,target,site,tail);}},\n'
                '        [](auto &v){{run_20f10(v);}})'),
        direct=('20f10',), dispatched=('14f40', '34a80', '35190')),
    '140e80': dict(
        pin=('559a71df67342780de5b987f6be8719bcfda8c12550f5e627749c47ca9a48804',
             '6afd9612b789af970f27e9f91fe94cb4270cd49d9c0fe517856faf6f8a417765'),
        unit=('#include "halo2/source_renderer_debug_storage_tu15.hpp"',
              '#include "halo2/source_lens_draw_tu15.hpp"',
              'void source_run_physics_live_support_tu15('),
        include='#include "rendering/renderer/native_tu15_floor_log2_u32.hpp"\n',
        bridge='halo2::native_floor_log2_u32_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '359d0': dict(
        pin=('72853655b8a05619bc95403b4b899ecb09553457be0d7d950009467c066be378',
             '71ea1e1c719db833ec81615ccd7dc939ba33ade635ae345cf316b1c0c265596e'),
        unit=('#include "halo2/source_renderer_debug_storage_tu15.hpp"',
              '#include "halo2/source_lens_draw_tu15.hpp"',
              'void source_run_physics_live_support_tu15('),
        include='#include "rendering/renderer/native_tu15_bitmap_mipmap_count.hpp"\n',
        bridge=('halo2::native_bitmap_mipmap_count_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v){{run_140e80(v);}})'),
        direct=('140e80',), dispatched=()),
    '1383c0': dict(
        pin='eefee005ccc7a3d68b9ef5375c851fce15c331fe41023ff8759c11ca4e54f801',
        unit='#include "halo2/source_renderer_debug_storage_tu15.hpp"',
        include='#include "rendering/renderer/native_tu15_bitmap_data_allocate.hpp"\n',
        bridge=('halo2::native_bitmap_data_allocate_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site,bool tail){{dispatch(v,target,site,tail);}},\n'
                '        [](auto &v){{run_33b3ac(v);}})'),
        direct=('33b3ac',), dispatched=('138f70', '2dbc2e')),
    '1cfe0': dict(
        pin='a86a7a53364bab80ca7a73920451534dd8c4f1ab95bf59e89d732d1f114b0340',
        unit='#include "halo2/source_renderer_debug_storage_tu15.hpp"',
        include='#include "rendering/renderer/native_tu15_bitmap_surface_create.hpp"\n',
        bridge=('halo2::native_bitmap_surface_create_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site,bool tail){{dispatch(v,target,site,tail);}},\n'
                '        [](auto &v){{run_359d0(v);}})'),
        direct=('359d0',), dispatched=('158d0', '15990', '15a40')),
    '1efd0': dict(
        pin='6cc26c9a830546d6e25201499a29e96f5c601c69d37654f4ef72aad65b2ebbef',
        unit='#include "halo2/source_renderer_debug_storage_tu15.hpp"',
        include='#include "rendering/renderer/native_tu15_renderer_debug_storage_init.hpp"\n',
        bridge=('halo2::native_renderer_debug_storage_init_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v){{run_1383c0(v);}},[](auto &v){{run_1cfe0(v);}})'),
        direct=('1383c0', '1cfe0'), dispatched=()),
    '38e53d': dict(
        pin='2c70ab25d3d1b3d6625310b8ed9ed8340a6fa84f12ed51f297b9ef458e6104e7',
        unit='#include "halo2/source_sound_reset_tu15.hpp"',
        include='#include "audio/native_tu15_sound_apu_gp_enable.hpp"\n',
        bridge=('halo2::native_sound_apu_gp_enable_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v){{run_383d70(v);}},[](auto &v){{run_383d92(v);}})'),
        direct=('383d70', '383d92'), dispatched=()),
    '38e574': dict(
        pin='07f355b7dee9676a862779167b8d6e8def724e7be24e9423c1f425bd437235a1',
        unit=('#include "halo2/source_sound_reset_tu15.hpp"',
              '#include "halo2/source_sound_frontend_dpc_tu15.hpp"'),
        include='#include "audio/native_tu15_sound_apu_ep_enable.hpp"\n',
        bridge=('halo2::native_sound_apu_ep_enable_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v){{run_383d70(v);}},[](auto &v){{run_383d92(v);}})'),
        direct=('383d70', '383d92'), dispatched=()),
    '38e5ab': dict(
        pin='0fb29d88dfc2b8081be221b32f8329ca5198a41926c77a597cdc2afe12033398',
        unit=('#include "halo2/source_sound_reset_tu15.hpp"',
              '#include "halo2/source_sound_frontend_events_tu15.hpp"'),
        include='#include "audio/native_tu15_sound_apu_vp_mode.hpp"\n',
        bridge=('halo2::native_sound_apu_vp_mode_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v){{run_383d70(v);}},[](auto &v){{run_383d92(v);}})'),
        direct=('383d70', '383d92'), dispatched=()),
    '38e606': dict(
        pin='1594e5373b204fdd5fb2f42611d05693b5f79527daf58d8e5e0b82d301d3943e',
        unit='#include "halo2/source_sound_reset_tu15.hpp"',
        include='#include "audio/native_tu15_sound_apu_gp_mode.hpp"\n',
        bridge=('halo2::native_sound_apu_gp_mode_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v){{run_383d70(v);}},[](auto &v){{run_383d92(v);}})'),
        direct=('383d70', '383d92'), dispatched=()),
    '38eb16': dict(
        pin='8de0fe6354ae096174bfe7ad68c3a909303f1f423c927ba8df4e36f9c4cb23ad',
        unit='#include "halo2/source_sound_reset_tu15.hpp"',
        include='#include "audio/native_tu15_sound_apu_dsp_idle_wait.hpp"\n',
        bridge=('halo2::native_sound_apu_dsp_idle_wait_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v){{run_383d70(v);}},[](auto &v){{run_383d92(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site,bool tail){{dispatch(v,target,site,tail);}})'),
        direct=('383d70', '383d92'), dispatched=('3894e7', '38a9c4')),
    '38ec0e': dict(
        pin='993fb0034c2ad8e0fd4885e32efe1ac81794d170e4e556d70dfc7fb917cc9c91',
        unit='#include "halo2/source_sound_reset_tu15.hpp"',
        include='#include "audio/native_tu15_sound_apu_hardware_reset.hpp"\n',
        bridge=('halo2::native_sound_apu_hardware_reset_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v){{run_38eb16(v);}},[](auto &v){{run_38e53d(v);}},[](auto &v){{run_38e574(v);}},\n'
                '        [](auto &v){{run_38e5ab(v);}},[](auto &v){{run_38e606(v);}},[](auto &v){{run_38f3d4(v);}})'),
        direct=('38e53d', '38e574', '38e5ab', '38e606', '38eb16', '38f3d4'), dispatched=()),
    '38f395': dict(
        pin=('c9bb80cc04fb0c6635774a6a5621578dd041b6385c4f09976dcb9aa00fc02226',
             '147e0bd211f91b9651809a74cc738a74710f35d7f9d26ca0b48e66d26f8b7942'),
        unit=('#include "halo2/source_sound_reset_tu15.hpp"',
              '#include "halo2/source_sound_ac97_retire_tu15.hpp"'),
        include='#include "audio/native_tu15_sound_channel_slot_teardown.hpp"\n',
        bridge=(('halo2::native_sound_channel_slot_teardown_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                 '        [](auto &v){{run_383d70(v);}},[](auto &v){{dispatch(v,0x38f1a6u,0x38f3b8u,false);}},\n'
                 '        [](auto &v){{dispatch(v,0x387a9au,0x38f3beu,false);}},[](auto &v){{run_383d92(v);}})'),
                ('halo2::native_sound_channel_slot_teardown_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                 '        [](auto &v){{dispatch(v,0x383d70u,0x38f3a5u,false);}},[](auto &v){{run_38f1a6(v);}},\n'
                 '        [](auto &v){{run_387a9a(v);}},[](auto &v){{dispatch(v,0x383d92u,0x38f3c9u,false);}})')),
        direct=(('383d70', '383d92'), ('387a9a', '38f1a6')),
        dispatched=(('387a9a', '38f1a6'), ('383d70', '383d92'))),
    '246e90': dict(
        pin='7424280bb89b95cc98d8985cac24331ed33dd9fa92cc7cff55bf6daf34985b31',
        unit=('#include "halo2/source_unit_view_reset_tu15.hpp"',
              '#include "halo2/source_vehicle_director_tu15.hpp"'),
        include='#include "gameplay/units/native_tu15_observer_has_teammate.hpp"\n',
        bridge='halo2::native_observer_has_teammate_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '246f30': dict(
        pin='a82c5d9edf850eee5e8263fc05d8e001f6faf4dca1cb4c23634de4cd0eac9eec',
        unit=('#include "halo2/source_unit_view_reset_tu15.hpp"',
              '#include "halo2/source_vehicle_director_tu15.hpp"'),
        include='#include "gameplay/units/native_tu15_observer_next_player.hpp"\n',
        bridge='halo2::native_observer_next_player_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '247090': dict(
        pin='f58ec196d49a1358798ec8063482a6f14805cb95ac2e770b2f9ca31d54dab898',
        unit=('#include "halo2/source_unit_view_reset_tu15.hpp"',
              '#include "halo2/source_vehicle_director_tu15.hpp"'),
        include='#include "gameplay/units/native_tu15_observer_cycle_target.hpp"\n',
        bridge=('halo2::native_observer_cycle_target_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v){{run_246e90(v);}},[](auto &v){{run_246f30(v);}})'),
        direct=('246e90', '246f30'), dispatched=()),
    '246cf0': dict(
        pin='34f1933da1351aad5ccded4f33c779defdb825f8c7b7e0e239755dc4e7659f5c',
        unit=('#include "halo2/source_unit_view_reset_tu15.hpp"',
              '#include "halo2/source_vehicle_director_tu15.hpp"'),
        include='#include "gameplay/units/native_tu15_observer_view_reset.hpp"\n',
        bridge=('halo2::native_observer_view_reset_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v){{run_247090(v);}})'),
        direct=('247090',), dispatched=()),
    '158690': dict(
        pin='c6c1accde98fd553bbc92c0e5c3b838168085c243e92393a76c9b89f762782e2',
        unit='#include "halo2/source_unit_view_reset_tu15.hpp"',
        include='#include "gameplay/units/native_tu15_unit_view_reset.hpp"\n',
        bridge=('halo2::native_unit_view_reset_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v){{run_bcdf0(v);}},[](auto &v){{run_246cf0(v);}})'),
        direct=('246cf0', 'bcdf0'), dispatched=()),
    '2db4ca': dict(
        pin=('7b317a637d43a870fcd7ad694e5cad3ca3e860246fc6ae079ca9826b588541dc',
             '7cd67a0a558ac54f60875ba8f38cbc0c2bab6027041e29a99b507b86591d8d11'),
        unit=('#include "halo2/source_renderer_target_storage_tu15.hpp"',
              '#include "halo2/source_startup_sound_storage_tu15.hpp"',
              'void source_run_physics_live_support_tu15('),
        include='#include "rendering/renderer/native_tu15_mm_set_address_protect_guard.hpp"\n',
        bridge=('halo2::native_mm_set_address_protect_guard_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site,bool tail){{dispatch(v,target,site,tail);}})'),
        direct=(), dispatched=()),
    '1d6d0': dict(
        pin='4bb2c8181f681a3c19f4f35f097ab2404f6591f19c88afeb693a161e0a4fd926',
        unit='#include "halo2/source_renderer_target_storage_tu15.hpp"',
        include='#include "rendering/renderer/native_tu15_d3d_surface_format_pack.hpp"\n',
        bridge='halo2::native_d3d_surface_format_pack_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '1daf0': dict(
        pin='6e083bab9a8d655530de2aadad0c38cbcbccbfadd1ef2021dfc074aa25e3392d',
        unit='#include "halo2/source_renderer_target_storage_tu15.hpp"',
        include='#include "rendering/renderer/native_tu15_render_target_backing_alloc.hpp"\n',
        bridge=('halo2::native_render_target_backing_alloc_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v){{run_2db4ca(v);}},[](auto &v){{run_1df00(v);}})'),
        direct=('1df00', '2db4ca'), dispatched=()),
    '1df00': dict(
        pin='be3ddce62bf6ee71d3d01f9282af222c9f324118bc71df69309842aa41f18137',
        unit='#include "halo2/source_renderer_target_storage_tu15.hpp"',
        include='#include "rendering/renderer/native_tu15_render_target_slot_configure.hpp"\n',
        bridge=('halo2::native_render_target_slot_configure_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v){{run_1d6d0(v);}})'),
        direct=('1d6d0',), dispatched=()),
    '1d750': dict(
        pin='59c7b6481584029a67c28cfba6f5cb60789063961a640c69049c19b83b447a17',
        unit='#include "halo2/source_renderer_target_storage_tu15.hpp"',
        include='#include "rendering/renderer/native_tu15_renderer_target_storage_init.hpp"\n',
        bridge=('halo2::native_renderer_target_storage_init_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v){{run_1daf0(v);}},[](auto &v){{run_1df00(v);}})'),
        direct=('1daf0', '1df00'), dispatched=()),
    '38ed90': dict(
        pin=('8c15bdeffb5fd6a6adf8d457889a5d5e87f22e384625370808be16750527f2cd',
             '59811c9f94652fb83ea3bdbdb3b96c2ca8f5e620e2ef36c92d34ea4932128338'),
        unit=('#include "halo2/source_sound_codec_initialization_tu15.hpp"',
              '#include "halo2/source_sound_ac97_output_tu15.hpp"'),
        include='#include "audio/native_tu15_sound_ac97_codec_write.hpp"\n',
        bridge=(('halo2::native_sound_ac97_codec_write_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                 '        [](auto &v){{dispatch(v,0x38ecffu,0x38ed90u,false);}},\n'
                 '        [](auto &v,std::uint32_t site,std::uint32_t addr,unsigned n,std::uint64_t val){{codec_action_write(v.memory,v.observe,site,addr,n,val);}})'),
                ('halo2::native_sound_ac97_codec_write_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                 '        [](auto &v){{run_38ecff(v);}},\n'
                 '        [](auto &v,std::uint32_t site,std::uint32_t addr,unsigned n,std::uint64_t val){{w(v.memory,v.observe,site,addr,n,val);}})')),
        direct=((), ('38ecff',)),
        dispatched=(('38ecff',), ())),
    '38edad': dict(
        pin='dbf2186ffd087f87965a8842d293e67aacc4c3204f88dc45cf654b08720cdc70',
        unit=('#include "halo2/source_sound_codec_initialization_tu15.hpp"',
              '#include "halo2/source_sound_ac97_output_tu15.hpp"'),
        include='#include "audio/native_tu15_sound_ac97_codec_reset.hpp"\n',
        bridge=('halo2::native_sound_ac97_codec_reset_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v){{run_38ed90(v);}})'),
        direct=('38ed90',), dispatched=()),
    '38e484': dict(
        pin=('0f520909355a87e82436c2d94aaee3ce87c10c47f15062b0651a5205f237f220',
             '30ffc827c953f1240e834079fc781405377b0f54fbd1b0e63477f11b71b51771'),
        unit=('#include "halo2/source_sound_codec_initialization_tu15.hpp"',
              '#include "halo2/source_sound_ac97_output_tu15.hpp"'),
        include='#include "audio/native_tu15_sound_ac97_pipeline_init.hpp"\n',
        bridge=(('halo2::native_sound_ac97_pipeline_init_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                 '        [](auto &v){{run_38f45f(v);}},\n'
                 '        [](auto &v,std::uint32_t site){{dispatch(v,0x38eef1u,site,false);}},\n'
                 '        [](auto &v,std::uint32_t site){{dispatch(v,0x38f104u,site,false);}},\n'
                 '        [](auto &v,std::uint32_t site){{dispatch(v,0x38ef59u,site,false);}},\n'
                 '        [](auto &v,std::uint32_t site){{dispatch(v,0x38ee84u,site,false);}})'),
                ('halo2::native_sound_ac97_pipeline_init_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                 '        [](auto &v){{run_38f45f(v);}},\n'
                 '        [](auto &v,std::uint32_t){{run_38eef1(v);}},\n'
                 '        [](auto &v,std::uint32_t){{run_38f104(v);}},\n'
                 '        [](auto &v,std::uint32_t){{run_38ef59(v);}},\n'
                 '        [](auto &v,std::uint32_t){{run_38ee84(v);}})')),
        direct=(('38f45f',), ('38ee84', '38eef1', '38ef59', '38f104', '38f45f')),
        dispatched=(('38ee84', '38eef1', '38ef59', '38f104'), ())),
    '38f45f': dict(
        pin=('06217fbdb4c07c0b416c17d7b36d47ac9a51d232b85376607a2da1fdcaafb75a',
             'df6bf5e47a7bce7685ffc78a67e3fd1b314ead5cc96bb550397cede860b7bcd8'),
        unit=('#include "halo2/source_sound_codec_initialization_tu15.hpp"',
              '#include "halo2/source_sound_ac97_output_tu15.hpp"'),
        include='#include "audio/native_tu15_sound_ac97_device_init.hpp"\n',
        bridge=(('halo2::native_sound_ac97_device_init_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                 '        [](auto &v){{dispatch(v,0x38ed2cu,0x38f46cu,false);}},\n'
                 '        [](auto &v){{run_38edad(v);}},[](auto &v){{run_38ed90(v);}},\n'
                 '        [](auto &v,std::uint32_t target,std::uint32_t site,bool tail){{dispatch(v,target,site,tail);}},\n'
                 '        [](auto &v,std::uint32_t site,std::uint32_t addr,unsigned n,std::uint64_t val){{codec_action_write(v.memory,v.observe,site,addr,n,val);}})'),
                ('halo2::native_sound_ac97_device_init_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                 '        [](auto &v){{run_38ed2c(v);}},\n'
                 '        [](auto &v){{run_38edad(v);}},[](auto &v){{run_38ed90(v);}},\n'
                 '        [](auto &v,std::uint32_t target,std::uint32_t site,bool tail){{dispatch(v,target,site,tail);}},\n'
                 '        [](auto &v,std::uint32_t site,std::uint32_t addr,unsigned n,std::uint64_t val){{w(v.memory,v.observe,site,addr,n,val);}})')),
        direct=(('38ed90', '38edad'), ('38ed2c', '38ed90', '38edad')),
        dispatched=(('38ed2c',), ())),
    # Round 19: source_vehicle_director (4 -> 100%), source_recorded_animation (5 -> 100%),
    # source_constraint_instance (6 -> 100%), source_havok_static_lifetime (7 -> 100%),
    # source_sound_pio_storage (2 -> 100%).
    '382360': dict(
        pin='2b019865671a4a037b0dc0595e542de094411d7ba0dd24384a0b18c47aa8c5cf',
        unit='#include "halo2/source_vehicle_director_tu15.hpp"',
        include='#include "gameplay/vehicles/native_tu15_vehicle_director_default_yaw.hpp"\n',
        bridge='halo2::native_vehicle_director_default_yaw_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '382380': dict(
        pin='31cca0dc2e890ca2fbc4ee50144c232768d19648057034b02c394c87d1795257',
        unit='#include "halo2/source_vehicle_director_tu15.hpp"',
        include='#include "gameplay/vehicles/native_tu15_vehicle_director_default_pitch.hpp"\n',
        bridge='halo2::native_vehicle_director_default_pitch_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '158900': dict(
        pin='ea6fa496327d4a8eedba1bf6f39f81d34542cdae74312a0f6fab4c92f995b812',
        unit=('#include "halo2/source_vehicle_director_tu15.hpp"',
              '#include "halo2/source_campaign_camera_tu15.hpp"'),
        include='#include "gameplay/vehicles/native_tu15_camera_mode_apply.hpp"\n',
        bridge='halo2::native_camera_mode_apply_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '247020': dict(
        pin='5f39f6670a0a8079eeaf874ee27a632dc13c34d24a665a4e81ef3263edf5dc79',
        unit='#include "halo2/source_vehicle_director_tu15.hpp"',
        include='#include "gameplay/vehicles/native_tu15_observer_find_first_unit.hpp"\n',
        bridge='halo2::native_observer_find_first_unit_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v){{run_bcee0(v);}})',
        direct=('bcee0',), dispatched=()),
    '127210': dict(
        pin=('fab540d65154f311743c819f6b2eaa4a86a5ad5e3a11a5496aa1f6436f6ee218',
             '3a246135c1a5aa21e7f879c3c3e4a03b38f5da4125aef856e9934e2dee13fe50'),
        unit=('#include "halo2/source_recorded_animation_tu15.hpp"',
              '#include "halo2/source_final_startup_storage_tu15.hpp"',
              '#include "halo2/source_render_object_startup_tu15.hpp"',
              '#include "halo2/source_ui_script_startup_tu15.hpp"'),
        include='#include "campaign/scripting/native_tu15_game_state_alloc_aligned.hpp"\n',
        bridge='halo2::native_game_state_alloc_aligned_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v){{run_166a80(v);}})',
        direct=('166a80',), dispatched=()),
    '2035b0': dict(
        pin=('d0759a95db1f8c8a7446cbbab684212018c9031bf726abd5786c3f1fa0cefa7e',
             'febddeb42525963c508c4997f7b6982b35e2b3fc1db87716ff4398fa3e600426'),
        unit=('#include "halo2/source_recorded_animation_tu15.hpp"',
              '#include "halo2/source_ui_script_startup_tu15.hpp"'),
        include='#include "campaign/scripting/native_tu15_recorded_animations_initialize.hpp"\n',
        bridge=('halo2::native_recorded_animations_initialize_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}},\n'
                '        [](auto &v){{run_16e450(v);}})'),
        direct=('16e450',), dispatched=()),
    '2035f0': dict(
        pin='588893a554a02350f3debb51fd10c59227af9c700c194a9f053ca9a12ce3b909',
        unit='#include "halo2/source_recorded_animation_tu15.hpp"',
        include='#include "campaign/scripting/native_tu15_recorded_animations_reset_for_map.hpp"\n',
        bridge='halo2::native_recorded_animations_reset_for_map_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v){{run_16e600(v);}})',
        direct=('16e600',), dispatched=()),
    '203610': dict(
        pin='94f63ecbbebd4ca570d2804047eda6d2da65fc241da17535cb6e5a2a91639a54',
        unit='#include "halo2/source_recorded_animation_tu15.hpp"',
        include='#include "campaign/scripting/native_tu15_recorded_animations_dispose_from_map.hpp"\n',
        bridge='halo2::native_recorded_animations_dispose_from_map_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '2039b0': dict(
        pin='b33b5508494a640bf4fde63acb9fcbbe287ad9dcee44767af5bba143e054212f',
        unit=('#include "halo2/source_recorded_animation_tu15.hpp"',
              '#include "halo2/source_ai_actor_tu15.hpp"'),
        include='#include "campaign/scripting/native_tu15_unit_has_recorded_animation.hpp"\n',
        bridge='halo2::native_unit_has_recorded_animation_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '2f1da0': dict(
        pin='21275815fee44dc47bb8a39b2eb41f7c0a1d3098b93b0d72f21b5691b4c264d5',
        unit='#include "halo2/source_constraint_instance_tu15.hpp"',
        include='#include "physics/native_tu15_havok_copy_vec6.hpp"\n',
        bridge='halo2::native_havok_copy_vec6_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '2fbb10': dict(
        pin='bf0354828b802c2246ae3a9c9babac60ccf3e9ce70d158eeec13d9765e6c1385',
        unit=('#include "halo2/source_constraint_instance_tu15.hpp"',
              '#include "halo2/source_scene_device_constructor_tu15.hpp"'),
        include='#include "physics/native_tu15_havok_constraint_instance_destroy.hpp"\n',
        bridge=('halo2::native_havok_constraint_instance_destroy_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})'),
        direct=(), dispatched=()),
    '2fbb70': dict(
        pin='86117d51630765ef029cf55603fc7d2a500baab1dcd46a4fa393750918ad767b',
        unit='#include "halo2/source_constraint_instance_tu15.hpp"',
        include='#include "physics/native_tu15_havok_constraint_instance_alloc.hpp"\n',
        bridge=('halo2::native_havok_constraint_instance_alloc_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})'),
        direct=(), dispatched=()),
    '2fc570': dict(
        pin='26dca59138119c5abebcd775b0190563908761aa871d4ee5da328df17e57bd7c',
        unit='#include "halo2/source_constraint_instance_tu15.hpp"',
        include='#include "physics/native_tu15_havok_ragdoll_motor_apply.hpp"\n',
        bridge=('halo2::native_havok_ragdoll_motor_apply_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})'),
        direct=(), dispatched=('2fc3e0',)),
    '2fc630': dict(
        pin='46289b03ffcfee3f1880ea042ec47d9a899e401d0fed62c59dae295e79aa1dc7',
        unit='#include "halo2/source_constraint_instance_tu15.hpp"',
        include='#include "physics/native_tu15_havok_powered_chain_apply.hpp"\n',
        bridge='halo2::native_havok_powered_chain_apply_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v){{run_2fbec0(v);}})',
        direct=('2fbec0',), dispatched=()),
    '2fc7f0': dict(
        pin='19cb9d1119255c69044060c44f45532efc34259d5c3256b8f57dd79059ca4f8f',
        unit='#include "halo2/source_constraint_instance_tu15.hpp"',
        include='#include "physics/native_tu15_havok_jacobian_negate_rows.hpp"\n',
        bridge='halo2::native_havok_jacobian_negate_rows_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v){{run_2fbba0(v);}})',
        direct=('2fbba0',), dispatched=()),
    '315d10': dict(
        pin='5e77f8cf630c29598fd5d6fa8e7d7db80f9a2d91524b8c725bbdb7e83de8895a',
        unit=('#include "halo2/source_havok_static_lifetime_tu15.hpp"',
              '#include "halo2/source_map_world_support_tu15.hpp"'),
        include='#include "physics/native_tu15_havok_body_detach_constraint.hpp"\n',
        bridge=('halo2::native_havok_body_detach_constraint_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site,bool tail){{dispatch(v,target,site,tail);}})'),
        direct=(), dispatched=('316dc0',)),
    '31f660': dict(
        pin=('1a12ab5dcb23fd1863a444d2c21a333ce8921f0dff13b7e3d9a0756557ae60d5',
             '71ab27d0fbddd4d298317888c139c0ead302db48fad265013f245712d47af76b'),
        unit=('#include "halo2/source_havok_static_lifetime_tu15.hpp"',
              '#include "halo2/source_conveyor_tu15.hpp"'),
        include='#include "physics/native_tu15_havok_action_group_destroy.hpp"\n',
        bridge=(('halo2::native_havok_action_group_destroy_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                 '        [](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}},\n'
                 '        [](auto &v){{run_325af0(v);}})'),
                ('halo2::native_havok_action_group_destroy_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                 '        [](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}},\n'
                 '        [](auto &v){{dispatch(v,0x325af0u,0x31f700u,false);}})')),
        direct=(('325af0',), ()),
        dispatched=((), ('325af0',))),
    '31f810': dict(
        pin='9a3ce53a6497ee24872bbb213588341578958153b1ce7567e50212f74d34b258',
        unit=('#include "halo2/source_havok_static_lifetime_tu15.hpp"',
              '#include "halo2/source_conveyor_tu15.hpp"'),
        include='#include "physics/native_tu15_havok_action_group_dtor_thunk.hpp"\n',
        bridge='halo2::native_havok_action_group_dtor_thunk_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v){{run_31f660(v);}})',
        direct=('31f660',), dispatched=()),
    '325af0': dict(
        pin='8d759083d4db6fe0702d865ca78fdc224827f47dd17fb079885e6f0cb8eadf27',
        unit='#include "halo2/source_havok_static_lifetime_tu15.hpp"',
        include='#include "physics/native_tu15_havok_binary_action_destroy.hpp"\n',
        bridge=('halo2::native_havok_binary_action_destroy_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}},\n'
                '        [](auto &v){{run_315d10(v);}},[](auto &v){{run_283450(v);}})'),
        direct=('283450', '315d10'), dispatched=('b4150',)),
    '383bf0': dict(
        pin='38d861387b63140a7ac1c7eccf86d285388bebb669e88dd369e1fb10d7926be8',
        unit=('#include "halo2/source_havok_static_lifetime_tu15.hpp"',
              '#include "halo2/source_conveyor_tu15.hpp"'),
        include='#include "physics/native_tu15_havok_static_group_dtor_a.hpp"\n',
        bridge='halo2::native_havok_static_group_dtor_a_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v){{run_31f660(v);}})',
        direct=('31f660',), dispatched=()),
    '383c00': dict(
        pin='7dc52ef02392edf42cb508c2822218aad19c4a452197387eeccef792025f8ae4',
        unit=('#include "halo2/source_havok_static_lifetime_tu15.hpp"',
              '#include "halo2/source_conveyor_tu15.hpp"'),
        include='#include "physics/native_tu15_havok_static_group_dtor_b.hpp"\n',
        bridge='halo2::native_havok_static_group_dtor_b_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v){{run_31f810(v);}})',
        direct=('31f810',), dispatched=()),
    '383c10': dict(
        pin='8f1acc5dbd175e71071afe7c9835baf58a6bda7342f86e14b7bdeadc39063ecb',
        unit=('#include "halo2/source_havok_static_lifetime_tu15.hpp"',
              '#include "halo2/source_conveyor_tu15.hpp"'),
        include='#include "physics/native_tu15_havok_static_group_dtor_c.hpp"\n',
        bridge='halo2::native_havok_static_group_dtor_c_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v){{run_31f810(v);}})',
        direct=('31f810',), dispatched=()),
    '38e0ce': dict(
        pin='cdda4afd39df37b094d8465074b0c466f294df29a7320ad0ad3d42bac38f827b',
        unit='#include "halo2/source_sound_pio_storage_tu15.hpp"',
        include='#include "audio/native_tu15_sound_apu_pio_storage_init.hpp"\n',
        bridge=('halo2::native_sound_apu_pio_storage_init_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t pc,std::uint32_t addr,std::uint32_t val){{pio_action(v,pc,addr,val);}})'),
        direct=(), dispatched=()),
    '38e159': dict(
        pin='35d441f50d093d1332a109b9181487c766ba8b67e9952e57a9406db236f12e8e',
        unit='#include "halo2/source_sound_pio_storage_tu15.hpp"',
        include='#include "audio/native_tu15_sound_apu_pio_mixbin_tail.hpp"\n',
        bridge=('halo2::native_sound_apu_pio_mixbin_tail_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t pc,std::uint32_t addr,std::uint32_t val){{pio_action(v,pc,addr,val);}})'),
        direct=(), dispatched=()),
    # Round 19 extension: source_sound_ac97_retire (7 -> 100%)
    '383e0a': dict(
        pin='ac616f56704be66ade8dadd3bf0ba72af420a7621c2171aed5d350240ed8d012',
        unit='#include "halo2/source_sound_ac97_retire_tu15.hpp"',
        include='#include "audio/native_tu15_sound_com_ref_release.hpp"\n',
        bridge=('halo2::native_sound_com_ref_release_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})'),
        direct=(), dispatched=()),
    '387a9a': dict(
        pin='bb2263b8fad93ef72decaaeb084e6d974bd00752206efc641ded5af17a105596',
        unit='#include "halo2/source_sound_ac97_retire_tu15.hpp"',
        include='#include "audio/native_tu15_sound_pool_block_free.hpp"\n',
        bridge=('halo2::native_sound_pool_block_free_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}},\n'
                '        [](auto &v){{run_38a8a4(v);}})'),
        direct=('38a8a4',), dispatched=('3879b3',)),
    '38a768': dict(
        pin='cade078a71fd000fa9b6ef6bfd3733529dbbff0c956c8e0279f4a9e3b94d6bd3',
        unit='#include "halo2/source_sound_ac97_retire_tu15.hpp"',
        include='#include "audio/native_tu15_sound_slab_block_coalesce.hpp"\n',
        bridge=('halo2::native_sound_slab_block_coalesce_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})'),
        direct=(), dispatched=('383d40',)),
    '38a8a4': dict(
        pin='80c33158dc40d34d42457d8f3f05694b7ed5a9081668bbffb33651db73c26925',
        unit='#include "halo2/source_sound_ac97_retire_tu15.hpp"',
        include='#include "audio/native_tu15_sound_slab_block_free.hpp"\n',
        bridge=('halo2::native_sound_slab_block_free_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}},\n'
                '        [](auto &v){{run_38a768(v);}})'),
        direct=('38a768',), dispatched=('383d70', '383d92')),
    '38edc5': dict(
        pin='76838707572b9e10470e53a8a4b6282ad171f604094fa179164689eb46523772',
        unit='#include "halo2/source_sound_ac97_retire_tu15.hpp"',
        include='#include "audio/native_tu15_sound_ac97_channel_dma_stop.hpp"\n',
        bridge=('halo2::native_sound_ac97_channel_dma_stop_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}},\n'
                '        [](auto &v,std::uint32_t site,std::uint32_t addr,unsigned n,std::uint64_t val){{cold_start_stop_action(v.memory,v.observe,site,addr,n,val);}})'),
        direct=(), dispatched=('383d70', '383d92')),
    '38f05c': dict(
        pin='f69b45af9b0cf65e87d3012d94909af58fc83f613a60a0764e2619d872e82975',
        unit='#include "halo2/source_sound_ac97_retire_tu15.hpp"',
        include='#include "audio/native_tu15_sound_ac97_channel_reset.hpp"\n',
        bridge=('halo2::native_sound_ac97_channel_reset_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}},\n'
                '        [](auto &v){{run_38edc5(v);}})'),
        direct=('38edc5',), dispatched=('383d70', '383d92', '38edf4', '38efea')),
    '38f1a6': dict(
        pin='24287d582229a0afa4158edb8252dcaad384da26985be93847988534f1d3f356',
        unit='#include "halo2/source_sound_ac97_retire_tu15.hpp"',
        include='#include "audio/native_tu15_sound_ac97_channel_release.hpp"\n',
        bridge=('halo2::native_sound_ac97_channel_release_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}},\n'
                '        [](auto &v){{run_38f05c(v);}})'),
        direct=('38f05c',), dispatched=('383d70', '383d92', '387a1a')),
    # Round 20: source_campaign_cinematic (9 -> 100%)
    'bdf70': dict(
        pin='ab3a996355571381750128b3435aeeb27001c6ba32924f862c259dacb8dc2d94',
        unit='#include "halo2/source_campaign_cinematic_tu15.hpp"',
        include='#include "campaign/native_tu15_object_set_cinematic_flag.hpp"\n',
        bridge='halo2::native_object_set_cinematic_flag_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '126850': dict(
        pin=('ba8ed87984aba4bb6d2dcf35c4c8e80f6c2a9c0458fc82af822b77411d7e7a48',
             'ea66ffa024021afa57a4db95f7b51d4efd03ff4accb0568b8309e3d073d4a508'),
        unit=('#include "halo2/source_campaign_cinematic_tu15.hpp"',
              'void source_run_physics_live_support_tu15(',
              '#include "halo2/source_ui_script_startup_tu15.hpp"'),
        include='#include "campaign/native_tu15_game_state_alloc_reg_aligned.hpp"\n',
        bridge='halo2::native_game_state_alloc_reg_aligned_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v){{run_166a80(v);}})',
        direct=('166a80',), dispatched=()),
    '13e9e0': dict(
        pin=('a5fa07284bbd2f68b96811730cc389fd698dcbb04082175f744cfc8d57d9f260',
             '84d50945adb95467e097edaf47fe2ab2084a23b02b2206be5725323d93d41368'),
        unit=('#include "halo2/source_campaign_cinematic_tu15.hpp"',
              '#include "halo2/source_ui_script_startup_tu15.hpp"'),
        include='#include "campaign/native_tu15_cinematic_globals_initialize.hpp"\n',
        bridge='halo2::native_cinematic_globals_initialize_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v){{run_166a80(v);}})',
        direct=('166a80',), dispatched=()),
    'fd190': dict(
        pin='a57c5a26f5ec64640e3fd39a57f514a05d28246f5dfbb9e8bddbfdc7494cd6d9',
        unit='#include "halo2/source_campaign_cinematic_tu15.hpp"',
        include='#include "campaign/native_tu15_cinematic_clear_projectiles.hpp"\n',
        bridge=('halo2::native_cinematic_clear_projectiles_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})'),
        direct=(), dispatched=('ba570', 'bcee0')),
    '13ea40': dict(
        pin='474f843f1b7f73923ea0ccaf494d9bd7e900f5e176fc70f257806276c127c1c0',
        unit='#include "halo2/source_campaign_cinematic_tu15.hpp"',
        include='#include "campaign/native_tu15_cinematic_globals_reset_for_map.hpp"\n',
        bridge='halo2::native_cinematic_globals_reset_for_map_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '13ead0': dict(
        pin='b1e275d69c1856c99c225c35ea1085b57ddea2d128b0d1375fb129e11edc410f',
        unit='#include "halo2/source_campaign_cinematic_tu15.hpp"',
        include='#include "campaign/native_tu15_cinematic_start_state_apply.hpp"\n',
        bridge='halo2::native_cinematic_start_state_apply_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v){{run_fd190(v);}})',
        direct=('fd190',), dispatched=()),
    '10f510': dict(
        pin='4033990a66a43c985c9d14c4fddb4ee6d04402176b7d0763bf511b70aed51f2e',
        unit='#include "halo2/source_campaign_cinematic_tu15.hpp"',
        include='#include "campaign/native_tu15_object_animation_remaining_ticks.hpp"\n',
        bridge=('halo2::native_object_animation_remaining_ticks_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})'),
        direct=(), dispatched=('b8780',)),
    '10ffd0': dict(
        pin='a7cd0caaded310f9f646e8c4e3a22478d7488a56e6ad2019bbeea802f8cae4b3',
        unit='#include "halo2/source_campaign_cinematic_tu15.hpp"',
        include='#include "campaign/native_tu15_object_attach_validated.hpp"\n',
        bridge=('halo2::native_object_attach_validated_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})'),
        direct=(), dispatched=('baf10',)),
    '13f560': dict(
        pin='d75630482267b2472fcaa5ce8442896cb32bc57152a778460bc9f7db6f8ffd78',
        unit='#include "halo2/source_campaign_cinematic_tu15.hpp"',
        include='#include "campaign/native_tu15_cinematic_stop_state_reset.hpp"\n',
        bridge='halo2::native_cinematic_stop_state_reset_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    # Round 20: source_object_sound (6 -> 100%)
    '117560': dict(
        pin='1d56f38cdeed4c2ddd34c2fa83cb14f1f0e13c83fa5ce2f5ffa789ec152e5599',
        unit='#include "halo2/source_object_sound_tu15.hpp"',
        include='#include "gameplay/objects/native_tu15_object_looping_sound_stop.hpp"\n',
        bridge='halo2::native_object_looping_sound_stop_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v){{run_218190(v);}})',
        direct=('218190',), dispatched=()),
    '18c000': dict(
        pin='14fe8843e3fa6bdce24a4ead4938046b54f8f43c6b02bc085b1b2d2e9daa3ffe',
        unit='#include "halo2/source_object_sound_tu15.hpp"',
        include='#include "gameplay/objects/native_tu15_object_sound_emit_impulse.hpp"\n',
        bridge=('halo2::native_object_sound_emit_impulse_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}},\n'
                '        [](auto &v){{run_18c1f0(v);}})'),
        direct=('18c1f0',), dispatched=('18bbc0', 'bad60', 'bc330')),
    '18c1f0': dict(
        pin='42d298c6f7e9769bfda9070fc47562e2ad8a99f9e559ea065655e673978b8c52',
        unit='#include "halo2/source_object_sound_tu15.hpp"',
        include='#include "gameplay/objects/native_tu15_object_sound_spatial_dispatch.hpp"\n',
        bridge=('halo2::native_object_sound_spatial_dispatch_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})'),
        direct=(), dispatched=('18c090', '18c130', '18c3e0', '1902e0')),
    '218070': dict(
        pin=('c03c4293c6b190bd1d2172e8647c126aa78657af8134d0b89a4ec85d00baf0bd',
             'd4b19d05a3d7833e20c067726499ae9d190477d18cb75fd78bba3a39109b80a3'),
        unit=('#include "halo2/source_object_sound_tu15.hpp"',
              '#include "halo2/source_ai_frame_tu15.hpp"'),
        include='#include "gameplay/objects/native_tu15_looping_sound_mark_chain.hpp"\n',
        bridge='halo2::native_looping_sound_mark_chain_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '2180f0': dict(
        pin=('8144d537a62319a17d27e324aa75f39bc4e3409fe6eef49e2049b6aa5bfe3b8c',
             'e2992f920c1a1405e7cadf377ddfdbe2ccc799cedab13a34f41e66a7c456ea8b'),
        unit=('#include "halo2/source_object_sound_tu15.hpp"',
              '#include "halo2/source_ai_frame_tu15.hpp"'),
        include='#include "gameplay/objects/native_tu15_looping_sound_prune_chain.hpp"\n',
        bridge=(('halo2::native_looping_sound_prune_chain_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                 '        [](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})'),
                ('halo2::native_looping_sound_prune_chain_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                 '        [](auto &v,std::uint32_t,std::uint32_t){{run_16e8a0(v);}})')),
        direct=((), ('16e8a0',)),
        dispatched=(('16e8a0',), ())),
    '218190': dict(
        pin='abd5cb626356eb6a91acab0fcc56ea81f2146a61d46f896f9406d9630b93f6ae',
        unit='#include "halo2/source_object_sound_tu15.hpp"',
        include='#include "gameplay/objects/native_tu15_object_looping_sound_detach.hpp"\n',
        bridge=('halo2::native_object_looping_sound_detach_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}},\n'
                '        [](auto &v){{run_218070(v);}},[](auto &v){{run_2180f0(v);}})'),
        direct=('218070', '2180f0'), dispatched=('215840', '217310')),
    # Round 20: source_vehicle_occupancy (7 -> 100%)
    '83050': dict(
        pin='e27547d939c3e11b45f55483b5aeb2c0612b0edb145be5de01bc39beab2bde5e',
        unit='#include "halo2/source_vehicle_occupancy_tu15.hpp"',
        include='#include "gameplay/vehicles/native_tu15_bsp_wind_sample_lookup.hpp"\n',
        bridge='halo2::native_bsp_wind_sample_lookup_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    'b2dc0': dict(
        pin='dcc2cb70f06ecd9f2a00a85a8b44fc29ca59e4907f651c8d995e218c99348d48',
        unit='#include "halo2/source_vehicle_occupancy_tu15.hpp"',
        include='#include "gameplay/vehicles/native_tu15_unit_seat_exit_net_event.hpp"\n',
        bridge=('halo2::native_unit_seat_exit_net_event_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})'),
        direct=(), dispatched=('b8050',)),
    'd3470': dict(
        pin='5682bc4a30762fe3c08792b93c494cb6ca3ba7aa0af8efc4f9be0fe5a0e78e16',
        unit='#include "halo2/source_vehicle_occupancy_tu15.hpp"',
        include='#include "gameplay/vehicles/native_tu15_unit_boarding_eject_occupant.hpp"\n',
        bridge=('halo2::native_unit_boarding_eject_occupant_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})'),
        direct=(), dispatched=('cb440', 'cecf0', 'e8e50')),
    'ed500': dict(
        pin='e00b9f57ae11bbebe578cc8baa9c4a70b82e36ee585899106c24f2218dce5535',
        unit='#include "halo2/source_vehicle_occupancy_tu15.hpp"',
        include='#include "gameplay/vehicles/native_tu15_vehicle_seat_entry_allowed.hpp"\n',
        bridge=('halo2::native_vehicle_seat_entry_allowed_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})'),
        direct=(), dispatched=('1e7810', 'bcdf0', 'd2b00', 'e9530')),
    '154c70': dict(
        pin='add23284f9c9ec490179b6d6d8b32fb09c746e0aa2356f79d5234d0bf3cdc323',
        unit='#include "halo2/source_vehicle_occupancy_tu15.hpp"',
        include='#include "gameplay/vehicles/native_tu15_player_vehicle_exit_timer.hpp"\n',
        bridge=('halo2::native_player_vehicle_exit_timer_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})'),
        direct=(), dispatched=('b7e50',)),
    '19b180': dict(
        pin='3cc6385e6628fb6ce3eeadce45387d8aed0cca295526775be9a2aeba964e0f18',
        unit='#include "halo2/source_vehicle_occupancy_tu15.hpp"',
        include='#include "gameplay/vehicles/native_tu15_vehicle_seat_alert_sweep.hpp"\n',
        bridge=('halo2::native_vehicle_seat_alert_sweep_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})'),
        direct=(), dispatched=('1648e0',)),
    '1aa2b0': dict(
        pin='02d05bd40de1c4bbb783954592191b5a958267d50365b3d1b5f9a5b632effb20',
        unit='#include "halo2/source_vehicle_occupancy_tu15.hpp"',
        include='#include "gameplay/vehicles/native_tu15_scenario_up_vector_lookup.hpp"\n',
        bridge='halo2::native_scenario_up_vector_lookup_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    # Round 21: source_object_functions (9 -> 100%), source_sound_permutation (8 -> 100%),
    # source_campaign_ai_conditions (5 -> 100%), source_lens_flare (5 -> 100%)
    '10fa80': dict(
        pin='d4a5340d259e7b9e4ad0bc9d25fc451c61180f8d19b2ef94765f5cdb3df8c68f',
        unit='#include "halo2/source_object_functions_tu15.hpp"',
        include='#include "gameplay/objects/native_tu15_object_function_globals_dispose.hpp"\n',
        bridge='halo2::native_object_function_globals_dispose_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '10fa90': dict(
        pin='79a3f3c49804beaf3f43b243b8d691a860c7753fbe2b95aa38ba7384b7c3f6fb',
        unit='#include "halo2/source_object_functions_tu15.hpp"',
        include='#include "gameplay/objects/native_tu15_object_function_globals_reset.hpp"\n',
        bridge='halo2::native_object_function_globals_reset_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '10fb60': dict(
        pin='1133455d9408bdf1947eebb85dc852977ed6f6989a576ae3d4543d7093b67597',
        unit='#include "halo2/source_object_functions_tu15.hpp"',
        include='#include "gameplay/objects/native_tu15_object_function_globals_deactivate.hpp"\n',
        bridge='halo2::native_object_function_globals_deactivate_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '10fb70': dict(
        pin=('6e63cb4b06bf7e4ac22d1f8cf4bc2622322497bbad58c5936e5375c05418ca1e',
             '2b42824495dc7e6566cc3ffef51d2c78c3e1afabdb5f9a1d7f0a5af9ecc4b14c'),
        unit=('#include "halo2/source_object_functions_tu15.hpp"',
              'void source_run_physics_live_support_tu15('),
        include='#include "gameplay/objects/native_tu15_object_function_override_query.hpp"\n',
        bridge='halo2::native_object_function_override_query_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '10fc30': dict(
        pin='2591a7f65b6f1c5f0a4dbbdd1d4414f459c1c1dbac4a4d8459b76ddd4b9d2213',
        unit='#include "halo2/source_object_functions_tu15.hpp"',
        include='#include "gameplay/objects/native_tu15_object_function_override_set.hpp"\n',
        bridge=('halo2::native_object_function_override_set_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v){{run_10fb70(v);}})'),
        direct=('10fb70',), dispatched=()),
    '10fd50': dict(
        pin='e9fd6486ea39cd1d85f8bf45582645573965197bc2a81b1b0acb2bde4595c9c0',
        unit='#include "halo2/source_object_functions_tu15.hpp"',
        include='#include "gameplay/objects/native_tu15_object_function_override_clear.hpp"\n',
        bridge='halo2::native_object_function_override_clear_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '170030': dict(
        pin='9e11651c9f989eba051f98ae6ea60b9a845c2c64532779e672f0e852ab94184a',
        unit='#include "halo2/source_object_functions_tu15.hpp"',
        include='#include "gameplay/objects/native_tu15_model_find_region_index.hpp"\n',
        bridge='halo2::native_model_find_region_index_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '170080': dict(
        pin='f8222559f59c4707e81fe72e6fa02b0cf3b9d58418376a400b879317fd9cae92',
        unit='#include "halo2/source_object_functions_tu15.hpp"',
        include='#include "gameplay/objects/native_tu15_model_find_permutation_index.hpp"\n',
        bridge='halo2::native_model_find_permutation_index_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    'bc440': dict(
        pin='89b5d9871cb30c2adf851de30e5d64f8899a3a1bdbd4f2ab8dea69bbd1eb14fc',
        unit='#include "halo2/source_object_functions_tu15.hpp"',
        include='#include "gameplay/objects/native_tu15_object_set_region_permutation.hpp"\n',
        bridge=('halo2::native_object_set_region_permutation_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}},\n'
                '        [](auto &v){{run_170030(v);}},[](auto &v){{run_170080(v);}})'),
        direct=('170030', '170080'), dispatched=('1ce340', '17e060', '1ce0e0')),
    '21fcc0': dict(
        pin='f0f9973ed91fb0cad2e91b03cccc0fc87cce6c1d388ef9b2e6fbc6209e6d2da3',
        unit='#include "halo2/source_sound_permutation_tu15.hpp"',
        include='#include "audio/native_tu15_sound_perm_set_last_played.hpp"\n',
        bridge='halo2::native_sound_perm_set_last_played_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '21fd20': dict(
        pin='ccfd5c23a9b590d31ab44bdef3c48cc70b1b1d7747699cd4edeff733d803afd2',
        unit='#include "halo2/source_sound_permutation_tu15.hpp"',
        include='#include "audio/native_tu15_sound_perm_set_next_played.hpp"\n',
        bridge='halo2::native_sound_perm_set_next_played_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '21fd80': dict(
        pin='85055f62933ddd17dcf37982e9eeb73efc32011476de4fb3e9f62e99d5b021e1',
        unit='#include "halo2/source_sound_permutation_tu15.hpp"',
        include='#include "audio/native_tu15_sound_perm_get_last_played.hpp"\n',
        bridge='halo2::native_sound_perm_get_last_played_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '21fde0': dict(
        pin='4f5b80e61795db2962fb00bd657c6430f2f0e266c758ee696c0ff86a67c6f45f',
        unit='#include "halo2/source_sound_permutation_tu15.hpp"',
        include='#include "audio/native_tu15_sound_perm_get_next_played.hpp"\n',
        bridge='halo2::native_sound_perm_get_next_played_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '21fed0': dict(
        pin='a3a7c309ff752e20952d36faddc6f261bf88943ea5a769222d8855be59c5eaf8',
        unit='#include "halo2/source_sound_permutation_tu15.hpp"',
        include='#include "audio/native_tu15_sound_perm_read_played_mask.hpp"\n',
        bridge='halo2::native_sound_perm_read_played_mask_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '21ff70': dict(
        pin='dfa254b45f98af0ed42668698df9b9d3d51b68591753fbd6956320ca86ddc4c8',
        unit='#include "halo2/source_sound_permutation_tu15.hpp"',
        include='#include "audio/native_tu15_sound_perm_write_played_mask.hpp"\n',
        bridge='halo2::native_sound_perm_write_played_mask_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '21fa80': dict(
        pin='d384abe4917123f5fbf5ba780d7d1b2b136b49b567ca8ca8da45da47828bd4c9',
        unit='#include "halo2/source_sound_permutation_tu15.hpp"',
        include='#include "audio/native_tu15_sound_perm_choose_next.hpp"\n',
        bridge=('halo2::native_sound_perm_choose_next_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target){{switch(target){{'
                'case 0x21fde0u:run_21fde0(v);break;case 0x21fd20u:run_21fd20(v);break;'
                'case 0x21fcc0u:run_21fcc0(v);break;case 0x21fed0u:run_21fed0(v);break;'
                'case 0x21fd80u:run_21fd80(v);break;case 0x21fb20u:run_21fb20(v);break;'
                'case 0x21ff70u:run_21ff70(v);break;}}}})'),
        direct=('21fb20', '21fcc0', '21fd20', '21fd80', '21fde0', '21fed0', '21ff70'), dispatched=()),
    '21fb20': dict(
        pin=('a560d3dda6503a34766072df8371022ef89837d001f68d52556dc56ca9a57590',
             '1cd791be2b8b5eb03270b7aa4ef20ae5bf54c8772b1647f27cafb4b909664cd7'),
        unit=('#include "halo2/source_sound_permutation_tu15.hpp"',
              '#include "halo2/source_ai_frame_tu15.hpp"'),
        include='#include "audio/native_tu15_sound_perm_select_weighted.hpp"\n',
        bridge='halo2::native_sound_perm_select_weighted_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '203b60': dict(
        pin='9453e6e901e8f8e814f1cfe5a08ccce0394a75ef122f8b553c12c197cdec4915',
        unit='#include "halo2/source_campaign_ai_conditions_tu15.hpp"',
        include='#include "campaign/ai/native_tu15_ai_squad_dialogue_gate.hpp"\n',
        bridge=('halo2::native_ai_squad_dialogue_gate_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})'),
        direct=(), dispatched=('c1e90', '160a60', '213d30')),
    '20b500': dict(
        pin='b90866d485f09fdafbb5099a8166705a47f212df305202df97ba53adb657f4ff',
        unit='#include "halo2/source_campaign_ai_conditions_tu15.hpp"',
        include='#include "campaign/ai/native_tu15_ai_actors_all_flag227.hpp"\n',
        bridge='halo2::native_ai_actors_all_flag227_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '20b570': dict(
        pin='ff4282cbbd096e6e12b4ab9488ebd0da65c3af70777963baef04ed2c95f46c07',
        unit='#include "halo2/source_campaign_ai_conditions_tu15.hpp"',
        include='#include "campaign/ai/native_tu15_ai_actors_all_have_target.hpp"\n',
        bridge='halo2::native_ai_actors_all_have_target_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '2802f0': dict(
        pin='d2284c327e7d9c5dced19a185d61376273be4346ac6dc3c5177328b6ee847142',
        unit='#include "halo2/source_campaign_ai_conditions_tu15.hpp"',
        include='#include "campaign/ai/native_tu15_ai_group_within_player_distance.hpp"\n',
        bridge=('halo2::native_ai_group_within_player_distance_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})'),
        direct=(), dispatched=('27caa0', '27cb30')),
    '29afd0': dict(
        pin='c73fceea704226ec84bffe25838800641b33e785829f5cc19940f09430ddae6b',
        unit='#include "halo2/source_campaign_ai_conditions_tu15.hpp"',
        include='#include "campaign/ai/native_tu15_ai_condition_evaluate.hpp"\n',
        bridge=('halo2::native_ai_condition_evaluate_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}},\n'
                '        [](auto &v){{run_20b500(v);}},[](auto &v){{run_20b570(v);}},[](auto &v){{run_2802f0(v);}})'),
        direct=('20b500', '20b570', '2802f0'),
        dispatched=('29ac70', '211750', '29b380', '20d070', '20d0d0', '1494f0', '22cb90')),
    '134a50': dict(
        pin='490830ca78e63b5090093216488026f324e4b0a812190b7406220677216d1984',
        unit='#include "halo2/source_lens_flare_tu15.hpp"',
        include='#include "rendering/effects/native_tu15_color_argb_pack_float.hpp"\n',
        bridge='halo2::native_color_argb_pack_float_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '20b20': dict(
        pin='cab0d6f034a7ed98545e17ccf7b54f09e557dd421b6006a6025642b6c1d8bf56',
        unit='#include "halo2/source_lens_flare_tu15.hpp"',
        include='#include "rendering/effects/native_tu15_rasterizer_occlusion_link_parent.hpp"\n',
        bridge='halo2::native_rasterizer_occlusion_link_parent_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '20990': dict(
        pin='2461b245685ef787bd2159e944b1552de41f1ac71362ab95c1a1809cb956881f',
        unit='#include "halo2/source_lens_flare_tu15.hpp"',
        include='#include "rendering/effects/native_tu15_rasterizer_occlusion_query_allocate.hpp"\n',
        bridge=('halo2::native_rasterizer_occlusion_query_allocate_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v){{run_20e30(v);}})'),
        direct=('20e30',), dispatched=()),
    '2e210': dict(
        pin='ccd1d2d8f35b96e29f1dcd7ee067a99eac259fce72f23c2f91eaf237926abc72',
        unit='#include "halo2/source_lens_flare_tu15.hpp"',
        include='#include "rendering/effects/native_tu15_lens_flare_entry_pack.hpp"\n',
        bridge=('halo2::native_lens_flare_entry_pack_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v){{run_32cc0c(v);}},[](auto &v){{run_134a50(v);}})'),
        direct=('134a50', '32cc0c'), dispatched=()),
    '179b40': dict(
        pin='d1897ed44df600f3b28a3633f1e5cccf013d8f2144648616c13977772fef38f5',
        unit='#include "halo2/source_lens_flare_tu15.hpp"',
        include='#include "rendering/effects/native_tu15_lens_flare_sync_attached_effects.hpp"\n',
        bridge=('halo2::native_lens_flare_sync_attached_effects_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}},\n'
                '        [](auto &v){{run_17c710(v);}},[](auto &v){{run_17cd10(v);}})'),
        direct=('17c710', '17cd10'), dispatched=('16ea60', '1772c0')),
    # Round 22: physics_early_initializer (2 -> 100%), physics_renderer_storage (3 -> 100%),
    # physics_pool_startup (9 -> 100%), source_conveyor (10 -> 100%),
    # plus vehicle_look (2/3) and vehicle_director (2/3 + scene_device_constructor)
    '1f15b0': dict(
        pin='07794c53f54adfe461cd4a7845d9699db90ac4afa8218b36b67feae290237f78',
        unit='#include "halo2/physics_early_initializer_runtime.hpp"',
        include='#include "physics/native_tu15_early_sound_pool_allocate.hpp"\n',
        bridge=('halo2::native_early_sound_pool_allocate_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})'),
        direct=(), dispatched=('1656a0',)),
    '1c5f00': dict(
        pin='3f9ab0c63b53a94877b36b9230d66a47b42e9a9ba9c3d419e6f787d2f0122d06',
        unit='#include "halo2/physics_early_initializer_runtime.hpp"',
        include='#include "physics/native_tu15_early_subsystem_pools_initialize.hpp"\n',
        bridge=('halo2::native_early_subsystem_pools_initialize_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}},\n'
                '        [](auto &v){{run_1f15b0(v);}})'),
        direct=('1f15b0',), dispatched=('1482a0', '1482f0', '1656a0', '1d2620', '2284c0')),
    '165740': dict(
        pin='b58e59d6f479c7ceda3c9763d7de7eedc8f21d6f8d26de7d50016779c5dd48a3',
        unit='#include "halo2/physics_renderer_storage_runtime.hpp"',
        include='#include "physics/native_tu15_renderer_bucket_table_allocate.hpp"\n',
        bridge=('halo2::native_renderer_bucket_table_allocate_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})'),
        direct=(), dispatched=('32684b',)),
    '1360f0': dict(
        pin='4ebe8e570d337a12dafa7fad2c1d5dcf33a7fabeccbf8987834c95ef48cde29a',
        unit='#include "halo2/physics_renderer_storage_runtime.hpp"',
        include='#include "physics/native_tu15_renderer_storage_pool_initialize.hpp"\n',
        bridge=('halo2::native_renderer_storage_pool_initialize_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}},\n'
                '        [](auto &v){{run_165740(v);}})'),
        direct=('165740',), dispatched=('32684b',)),
    '133760': dict(
        pin='8590fce71f7c8aeecf74527204f5c842fc7b8c3ce426f5b9540a59b2f9b11309',
        unit='#include "halo2/physics_renderer_storage_runtime.hpp"',
        include='#include "physics/native_tu15_renderer_storage_globals_initialize.hpp"\n',
        bridge=('halo2::native_renderer_storage_globals_initialize_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}},\n'
                '        [](auto &v){{run_1360f0(v);}})'),
        direct=('1360f0',), dispatched=('2d817e', '33785c')),
    '16d210': dict(
        pin='8b246c5492b24de214ec09513da79f8efe9ba87ebf3476a884da7ed29b3b39f2',
        unit='#include "halo2/physics_pool_startup_runtime.hpp"',
        include='#include "physics/native_tu15_datum_array_mark_valid_and_clear.hpp"\n',
        bridge=('halo2::native_datum_array_mark_valid_and_clear_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v){{run_16d220(v);}})'),
        direct=('16d220',), dispatched=()),
    '16d560': dict(
        pin='2978859880f976526972f39d80b242bfaf23fef1d2acab7a8220c9af4950227b',
        unit='#include "halo2/physics_pool_startup_runtime.hpp"',
        include='#include "physics/native_tu15_datum_array_try_get.hpp"\n',
        bridge='halo2::native_datum_array_try_get_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '33785c': dict(
        pin='799739da86492d424e9c793186cb6daa4ba012a6aa29cba9c374751968a394cc',
        unit='#include "halo2/physics_pool_startup_runtime.hpp"',
        include='#include "physics/native_tu15_win32_virtual_alloc_thunk.hpp"\n',
        bridge=('halo2::native_win32_virtual_alloc_thunk_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})'),
        direct=(), dispatched=('2d81d4',)),
    '33788a': dict(
        pin='d7162bf2b6217b01f2eb866fd2859c61357cadc85f884d0124077d510ae37c41',
        unit='#include "halo2/physics_pool_startup_runtime.hpp"',
        include='#include "physics/native_tu15_win32_virtual_free_thunk.hpp"\n',
        bridge=('halo2::native_win32_virtual_free_thunk_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})'),
        direct=(), dispatched=('2d81d4',)),
    '11e150': dict(
        pin='cd62a52b1d289b9bedf2365dfc45d30ba637a5ce384f697bd8702b8da2075027',
        unit='#include "halo2/physics_pool_startup_runtime.hpp"',
        include='#include "physics/native_tu15_virtual_alloc_checked.hpp"\n',
        bridge=('halo2::native_virtual_alloc_checked_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}},\n'
                '        [](auto &v){{run_33785c(v);}})'),
        direct=('33785c',), dispatched=('2d817e',)),
    '11e180': dict(
        pin='d2a59ee2c8cc008b621c9ae1082d544f02f464855ad65d53885aa942d7d0e14f',
        unit='#include "halo2/physics_pool_startup_runtime.hpp"',
        include='#include "physics/native_tu15_virtual_free_checked.hpp"\n',
        bridge=('halo2::native_virtual_free_checked_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}},\n'
                '        [](auto &v){{run_33788a(v);}})'),
        direct=('33788a',), dispatched=('2d817e',)),
    '1d2620': dict(
        pin='01af458ff1ac09fbd8e18c4ba31875e44bce4baba3814436f3669615e90d4dcf',
        unit='#include "halo2/physics_pool_startup_runtime.hpp"',
        include='#include "physics/native_tu15_sound_voices_pool_allocate.hpp"\n',
        bridge=('halo2::native_sound_voices_pool_allocate_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}},\n'
                '        [](auto &v){{run_16d070(v);}})'),
        direct=('16d070',), dispatched=()),
    '2284c0': dict(
        pin='ea7aedc674ecbea4d00e716b0051cc2218b56095e1d992b573be9e53b06ae714',
        unit='#include "halo2/physics_pool_startup_runtime.hpp"',
        include='#include "physics/native_tu15_sound_channels_pools_allocate.hpp"\n',
        bridge=('halo2::native_sound_channels_pools_allocate_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}},\n'
                '        [](auto &v){{run_16d070(v);}})'),
        direct=('16d070',), dispatched=()),
    '228540': dict(
        pin='5c3c614676c337a4cdc395d2c41e2bf0bf9ede2a94d8c85c40183a42850c250a',
        unit='#include "halo2/physics_pool_startup_runtime.hpp"',
        include='#include "physics/native_tu15_sound_channels_pools_dispose.hpp"\n',
        bridge=('halo2::native_sound_channels_pools_dispose_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})'),
        direct=(), dispatched=()),
    '325e90': dict(
        pin='08f49c4563f95615563aafcefaaa4db3ec16b8bc0753f2e0e42bcc3b676ab0f1',
        unit='#include "halo2/source_conveyor_tu15.hpp"',
        include='#include "rendering/world/native_tu15_havok_conveyor_mem_requirements_base.hpp"\n',
        bridge='halo2::native_havok_conveyor_mem_requirements_base_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '31f720': dict(
        pin='d85657059a048b342009a46e7604ee87574992f64485620ee9083ef543ed1298',
        unit='#include "halo2/source_conveyor_tu15.hpp"',
        include='#include "rendering/world/native_tu15_havok_conveyor_surface_ctor_a.hpp"\n',
        bridge=('halo2::native_havok_conveyor_surface_ctor_a_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})'),
        direct=(), dispatched=('326100',)),
    '31f740': dict(
        pin='32ac094fc6f443e296194b806e1359ff75141f6345e4c5bfb0af1cbc08a15828',
        unit='#include "halo2/source_conveyor_tu15.hpp"',
        include='#include "rendering/world/native_tu15_havok_conveyor_mem_requirements_a.hpp"\n',
        bridge=('halo2::native_havok_conveyor_mem_requirements_a_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v){{run_325e90(v);}})'),
        direct=('325e90',), dispatched=()),
    '31f820': dict(
        pin='5c19fb368731295279b94a7f0ff78a3e2d065727ea1b06d91b4d1ee945884353',
        unit='#include "halo2/source_conveyor_tu15.hpp"',
        include='#include "rendering/world/native_tu15_havok_conveyor_surface_ctor_b.hpp"\n',
        bridge=('halo2::native_havok_conveyor_surface_ctor_b_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})'),
        direct=(), dispatched=('326100',)),
    '31f840': dict(
        pin='655e3781f3b7746eb8dd4aa6b5c9fcfb4755e49ae107de3c56cf7ce810f59ffd',
        unit='#include "halo2/source_conveyor_tu15.hpp"',
        include='#include "rendering/world/native_tu15_havok_conveyor_mem_requirements_b.hpp"\n',
        bridge=('halo2::native_havok_conveyor_mem_requirements_b_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v){{run_325e90(v);}})'),
        direct=('325e90',), dispatched=()),
    '383420': dict(
        pin='051f3925773f19fb844cff6bf04179b2c751a992213f1a791ae36e178e5a4fe9',
        unit='#include "halo2/source_conveyor_tu15.hpp"',
        include='#include "rendering/world/native_tu15_conveyor_static_init_a.hpp"\n',
        bridge=('halo2::native_conveyor_static_init_a_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}},\n'
                '        [](auto &v){{run_31f820(v);}})'),
        direct=('31f820',), dispatched=('32b0b4',)),
    '383440': dict(
        pin='9749cdae3640f3aff8f3c1b58c85a1a848d51e8eefde019730704f2c5a0e2a8c',
        unit='#include "halo2/source_conveyor_tu15.hpp"',
        include='#include "rendering/world/native_tu15_conveyor_static_init_b.hpp"\n',
        bridge=('halo2::native_conveyor_static_init_b_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}},\n'
                '        [](auto &v){{run_31f720(v);}})'),
        direct=('31f720',), dispatched=('32b0b4',)),
    '383460': dict(
        pin='090cc1789c19838af889168e17c4d7e276ed5b583732bc73ad3b68bb2cf58a40',
        unit='#include "halo2/source_conveyor_tu15.hpp"',
        include='#include "rendering/world/native_tu15_conveyor_static_init_c.hpp"\n',
        bridge=('halo2::native_conveyor_static_init_c_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})'),
        direct=(), dispatched=('326100', '32b0b4')),
    '1e1170': dict(
        pin='92a676f59ca309339077e307dd7a4af910c707a40274871a5e7e154836200cf2',
        unit='#include "halo2/source_conveyor_tu15.hpp"',
        include='#include "rendering/world/native_tu15_havok_conveyor_contact_dispatch.hpp"\n',
        bridge=('halo2::native_havok_conveyor_contact_dispatch_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})'),
        direct=(), dispatched=('315c90', '315cb0')),
    '355d0': dict(
        pin='22aae9c64b5896bcdf9ee2e4d4dc2dfc048c11b797adcf451ceb20211f1683ee',
        unit='#include "halo2/source_conveyor_tu15.hpp"',
        include='#include "rendering/world/native_tu15_shader_conveyor_uv_velocity.hpp"\n',
        bridge=('halo2::native_shader_conveyor_uv_velocity_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})'),
        direct=(), dispatched=('13de70',)),
    '11f7e0': dict(
        pin='f393f21f4dfab385f87b721e68c7dd6dbd8ddf60a96c15c67e4f9170c3c17611',
        unit='#include "halo2/source_vehicle_look_tu15.hpp"',
        include='#include "gameplay/vehicles/native_tu15_vector3d_angle_between.hpp"\n',
        bridge=('halo2::native_vector3d_angle_between_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})'),
        direct=(), dispatched=('32ccd8',)),
    '18a2a0': dict(
        pin='bcbe3eeb6e7b18f9c8e1cba99660795740b9977999e2d9cf9eca26ed523adf1f',
        unit='#include "halo2/source_vehicle_look_tu15.hpp"',
        include='#include "gameplay/vehicles/native_tu15_player_control_set_facing_angles.hpp"\n',
        bridge='halo2::native_player_control_set_facing_angles_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '37cde8': dict(
        pin=('ee361c48fa1fc8abc3b6fdd263ec3d64d6f36ac9eed9c887278ed95e28421659',
             '620095a74eff6a7e1be49ec8729b4eec8eba2b685a61e0c85207f4fcfe89e314',
             'e73c66e8fd0f54b1933e2b484673245930a58cc2a8913a4774841f2c4a1c647c',
             '3f15b23f3d347a65e9cdbbcf339fcc427299d7c154a7fd91c47a2185736e02ea'),
        unit=('#include "halo2/source_vehicle_director_tu15.hpp"',
              '#include "halo2/source_scene_device_constructor_tu15.hpp"',
              '#include "halo2/source_campaign_dof_recipe_tu15.hpp"',
              '#include "halo2/source_ai_frame_tu15.hpp"'),
        include='#include "gameplay/vehicles/native_tu15_crt_x87_pow_thunk.hpp"\n',
        bridge=(
            'halo2::native_crt_x87_pow_thunk_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
            '        [](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})',
            'halo2::native_crt_x87_pow_thunk_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
            '        [](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})',
            'halo2::native_crt_x87_pow_thunk_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
            '        [](auto &v,std::uint32_t target,std::uint32_t site){{if(target==0x37ce0cu)run_37ce0c(v);else dispatch(v,target,site,false);}})',
            'halo2::native_crt_x87_pow_thunk_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
            '        [](auto &v,std::uint32_t target,std::uint32_t site){{if(target==0x37ce0cu)run_37ce0c(v);else dispatch(v,target,site,false);}})',
        ),
        direct=((), (), ('37ce0c',), ('37ce0c',)),
        dispatched=(('37ce0c',), ('37ce0c',), (), ())),
    '245400': dict(
        pin='73ec11d7ccd629e2da7ac602d81df8ff4578bb9a3efc3944dc527b380048013b',
        unit='#include "halo2/source_vehicle_director_tu15.hpp"',
        include='#include "gameplay/vehicles/native_tu15_vehicle_director_update_camera_fov.hpp"\n',
        bridge=('halo2::native_vehicle_director_update_camera_fov_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}},\n'
                '        [](auto &v){{run_245060(v);}},[](auto &v){{run_189f20(v);}})'),
        direct=('189f20', '245060'), dispatched=('cdcf0',)),
    # Round 23 (preflighted, awaiting validation): source_static_registration (9/9 -> 100%)
    # plus shared copies of 88470 & 6a8e0 in source_scene_device_constructor
    '85e70': dict(
        pin='0d8535a8da030cc8a828ea68bcee1fc5cdd4bd54dd4b75b0d39c0ae00e6c8d95',
        unit='#include "halo2/source_static_registration_tu15.hpp"',
        include='#include "platform/native_tu15_static_registration_vtable_populate.hpp"\n',
        bridge='halo2::native_static_registration_vtable_populate_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '158240': dict(
        pin='f9c973f61460bdb73eaf673ffa3412cf249a55bb10cb80f2a0f6c47b9ce1000c',
        unit='#include "halo2/source_static_registration_tu15.hpp"',
        include='#include "platform/native_tu15_director_camera_slot_reset.hpp"\n',
        bridge='halo2::native_director_camera_slot_reset_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '6c190': dict(
        pin='b715cf6ceb8534400a3a0d630e3ba24cc6dd5ae46888f33aa8f9bd139c04e9c4',
        unit='#include "halo2/source_static_registration_tu15.hpp"',
        include='#include "platform/native_tu15_session_peer_transport_release.hpp"\n',
        bridge=('halo2::native_session_peer_transport_release_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})'),
        direct=(), dispatched=('130030',)),
    '88470': dict(
        pin='3945cbe6d425488721a1c579dcdf41152ab2e9110be54dc43cd8b57a37653a06',
        unit=('#include "halo2/source_static_registration_tu15.hpp"',
              '#include "halo2/source_scene_device_constructor_tu15.hpp"'),
        include='#include "platform/native_tu15_observer_channel_initialize.hpp"\n',
        bridge=('halo2::native_observer_channel_initialize_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})'),
        direct=(), dispatched=('14fb60',)),
    '69220': dict(
        pin='776e384ab2089031ea006225505bf7e101444f80c6d4ef7180eac10dfc86cc98',
        unit='#include "halo2/source_static_registration_tu15.hpp"',
        include='#include "platform/native_tu15_network_subsystem_tables_initialize.hpp"\n',
        bridge=('halo2::native_network_subsystem_tables_initialize_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v){{run_85e70(v);}})'),
        direct=('85e70',), dispatched=()),
    '6c1c0': dict(
        pin='fe2275c867768ca51e439ede22fedae3e696a889988474f0e2ede8ecb50398b6',
        unit='#include "halo2/source_static_registration_tu15.hpp"',
        include='#include "platform/native_tu15_session_channel_list_drain.hpp"\n',
        bridge=('halo2::native_session_channel_list_drain_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})'),
        direct=(), dispatched=()),
    '6a8e0': dict(
        pin=('b91d53ec1ec11943f9aeb7d87fd4849b973045f5d9e95862c2ceca5ec60847fc',
             'e52fcb13a1db1a041c4aa6c23f9b09f6f4077b1dd328619c75ff5b5842cce9e3'),
        unit=('#include "halo2/source_static_registration_tu15.hpp"',
              '#include "halo2/source_scene_device_constructor_tu15.hpp"'),
        include='#include "platform/native_tu15_session_peer_observer_attach.hpp"\n',
        bridge=(
            ('halo2::native_session_peer_observer_attach_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
             '        [](auto &v){{run_158240(v);}},[](auto &v){{run_88470(v);}})'),
            ('halo2::native_session_peer_observer_attach_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
             '        [](auto &v){{dispatch(v,0x158240u,0x6a954u,false);}},[](auto &v){{run_88470(v);}})')),
        direct=(('158240', '88470'), ('88470',)),
        dispatched=((), ('158240',))),
    '6c830': dict(
        pin='2ed5126142a55eb29bb3b46a3f736da28027a0d48170fba486cec37dbaae15a8',
        unit='#include "halo2/source_static_registration_tu15.hpp"',
        include='#include "platform/native_tu15_session_lifecycle_state_set.hpp"\n',
        bridge=('halo2::native_session_lifecycle_state_set_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}},\n'
                '        [](auto &v){{run_6c1c0(v);}},[](auto &v){{run_6c190(v);}})'),
        direct=('6c190', '6c1c0'), dispatched=('33b590',)),
    '69ff0': dict(
        pin='ac42925314d5c0302b4594680fbc10051978bf9cde41190df268953259a0a25f',
        unit='#include "halo2/source_static_registration_tu15.hpp"',
        include='#include "platform/native_tu15_session_lifecycle_initialize.hpp"\n',
        bridge=('halo2::native_session_lifecycle_initialize_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}},\n'
                '        [](auto &v){{run_6c1c0(v);}},[](auto &v){{run_6c830(v);}})'),
        direct=('6c1c0', '6c830'), dispatched=('33b590', '8d1d0', '8de40')),
    # Round 23b (preflighted, awaiting validation): source_campaign_ai_object_decisions (8/8 -> 100%)
    '2753c0': dict(
        pin='5eba1cb91e2bbaf472df53de5499bf6178d57503cda88f5c6b8292e085cf5815',
        unit='#include "halo2/source_campaign_ai_object_decisions_tu15.hpp"',
        include='#include "campaign/ai/native_tu15_ai_prop_distance_sign_test.hpp"\n',
        bridge='halo2::native_ai_prop_distance_sign_test_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '274450': dict(
        pin='2cee1ee3fdd0c9fc21dafaa997a037dec0df4e05743b20ad68bb901be02b4f5b',
        unit='#include "halo2/source_campaign_ai_object_decisions_tu15.hpp"',
        include='#include "campaign/ai/native_tu15_ai_clump_prop_register.hpp"\n',
        bridge=('halo2::native_ai_clump_prop_register_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}},\n'
                '        [](auto &v){{run_274490(v);}})'),
        direct=('274490',), dispatched=('273b70',)),
    '274490': dict(
        pin='74413c34eb7444511f530270f0a7a988d19f1b707f731a92716460ed688320ad',
        unit='#include "halo2/source_campaign_ai_object_decisions_tu15.hpp"',
        include='#include "campaign/ai/native_tu15_ai_prop_allocate_and_initialize.hpp"\n',
        bridge=('halo2::native_ai_prop_allocate_and_initialize_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})'),
        direct=(), dispatched=('274200', '274020')),
    '1fb3c0': dict(
        pin='2f689287c81fe8525f97f186deff5a7f0ad82fef20f6219888c173611e76816d',
        unit='#include "halo2/source_campaign_ai_object_decisions_tu15.hpp"',
        include='#include "campaign/ai/native_tu15_ai_actor_behavior_step_advance.hpp"\n',
        bridge=('halo2::native_ai_actor_behavior_step_advance_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})'),
        direct=(), dispatched=('1fb2a0', '200a40')),
    '26eef0': dict(
        pin='6d1354276e9fa0120ec16761a0e8b51179b18dc45b432fc1085365c4146ab9de',
        unit='#include "halo2/source_campaign_ai_object_decisions_tu15.hpp"',
        include='#include "campaign/ai/native_tu15_ai_object_find_active_prop_flag.hpp"\n',
        bridge='halo2::native_ai_object_find_active_prop_flag_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '274e30': dict(
        pin='fba11748377d0c27dacd726099dbbf2a4f8cdcc7819d8de9fe92769d3c08fab1',
        unit='#include "halo2/source_campaign_ai_object_decisions_tu15.hpp"',
        include='#include "campaign/ai/native_tu15_ai_clump_find_prop_for_object.hpp"\n',
        bridge='halo2::native_ai_clump_find_prop_for_object_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '265620': dict(
        pin='a9d77ec0f81f5c15a8764502163f6bcb84984418755bcda2c465eca4adb6806f',
        unit='#include "halo2/source_campaign_ai_object_decisions_tu15.hpp"',
        include='#include "campaign/ai/native_tu15_ai_actor_prop_consider_activate.hpp"\n',
        bridge=('halo2::native_ai_actor_prop_consider_activate_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})'),
        direct=(), dispatched=('213d30', '1ecd00', '25980')),
    '26efa0': dict(
        pin='779d715665ea2339270253133f53099405cd0128cb611bba256c8e1bda49e37f',
        unit='#include "halo2/source_campaign_ai_object_decisions_tu15.hpp"',
        include='#include "campaign/ai/native_tu15_ai_actor_evaluate_object_prop.hpp"\n',
        bridge=('halo2::native_ai_actor_evaluate_object_prop_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}},\n'
                '        [](auto &v){{run_26eef0(v);}},[](auto &v){{run_265620(v);}})'),
        direct=('26eef0', '265620'), dispatched=('1e7810',)),
    # Round 24: source_unit_speech_tu15_generated.cpp (9 owners)
    'd3300': dict(
        pin='763ce51a9f9db5d64027b7d29871b8ecd2845f4719b86849b5d113054662b72b',
        unit='#include "halo2/source_unit_speech_tu15.hpp"',
        include='#include "campaign/ai/native_tu15_unit_speech_clear_matching_lipsync.hpp"\n',
        bridge='halo2::native_unit_speech_clear_matching_lipsync_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '110520': dict(
        pin='f57d0c5bf205ae04ffe13951aa43e92bc01b40e112cbd2f860072db929a9669b',
        unit='#include "halo2/source_unit_speech_tu15.hpp"',
        include='#include "campaign/ai/native_tu15_unit_speech_lipsync_eval.hpp"\n',
        bridge='halo2::native_unit_speech_lipsync_eval_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '110b60': dict(
        pin='54f61068cfc0f5e42f1ec7eb047439b43bb6551b96b032295ad4234d7e3530b7',
        unit='#include "halo2/source_unit_speech_tu15.hpp"',
        include='#include "campaign/ai/native_tu15_unit_speech_lipsync_apply.hpp"\n',
        bridge=('halo2::native_unit_speech_lipsync_apply_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}},\n'
                '        [](auto &v){{run_110520(v);}})'),
        direct=('110520',), dispatched=('11e010',)),
    '18f510': dict(
        pin=('7c51409c0f6bc62c8630667acb8fb3b4c8e2b2f5b3aded4190a9fe17b2aed4a6',
             'e8430e00b17ef25368811072e012e407262967e37c31eb9a4e86b0b63fa9f14c'),
        unit=('#include "halo2/source_unit_speech_tu15.hpp"',
              '#include "halo2/source_object_loop_audio_tu15.hpp"'),
        include='#include "campaign/ai/native_tu15_unit_speech_update_mouth_and_lipsync.hpp"\n',
        bridge=('halo2::native_unit_speech_update_mouth_and_lipsync_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}},\n'
                '        [](auto &v){{run_21f860(v);}},[](auto &v){{run_18f7a0(v);}},[](auto &v){{run_18f810(v);}})',
                'halo2::native_unit_speech_update_mouth_and_lipsync_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}},\n'
                '        [](auto &v){{dispatch(v,0x21f860u,0x18f5c6u,false);}},'
                '[](auto &v){{dispatch(v,0x18f7a0u,0x18f5cfu,false);}},'
                '[](auto &v){{dispatch(v,0x18f810u,0x18f5eeu,false);}})'),
        direct=(('21f860', '18f7a0', '18f810'), ()),
        dispatched=(('228220', '130980'), ('228220', '130980', '21f860', '18f7a0', '18f810'))),
    '18f7a0': dict(
        pin='4fa9262314f7d1300db0cba4a8111f33e6bc4b30472e61b5c644df0d6096d462',
        unit='#include "halo2/source_unit_speech_tu15.hpp"',
        include='#include "campaign/ai/native_tu15_unit_speech_mouth_aperture_step.hpp"\n',
        bridge=('halo2::native_unit_speech_mouth_aperture_step_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})'),
        direct=(), dispatched=('bcdf0',)),
    '18f810': dict(
        pin='9e484995f3faf94334d4619171e34a2cc414b69378858ebcb65254a266499589',
        unit='#include "halo2/source_unit_speech_tu15.hpp"',
        include='#include "campaign/ai/native_tu15_unit_speech_lipsync_dispatch.hpp"\n',
        bridge=('halo2::native_unit_speech_lipsync_dispatch_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}},\n'
                '        [](auto &v){{run_110b60(v);}})'),
        direct=('110b60',), dispatched=('bcdf0',)),
    '1d4400': dict(
        pin='ce243881d7ac7b2eddd1dd1f080711ae1bb6b6269b55b95737314189dae1330f',
        unit='#include "halo2/source_unit_speech_tu15.hpp"',
        include='#include "campaign/ai/native_tu15_unit_speech_sound_variant_resolve.hpp"\n',
        bridge=('halo2::native_unit_speech_sound_variant_resolve_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})'),
        direct=(), dispatched=('1e3f30',)),
    '21f860': dict(
        pin='55998ce55a91ece2182c72a77f0b4345610e077fe9e09ef7e8dfeae545e2288c',
        unit='#include "halo2/source_unit_speech_tu15.hpp"',
        include='#include "campaign/ai/native_tu15_sound_perm_mouth_sample_read.hpp"\n',
        bridge='halo2::native_sound_perm_mouth_sample_read_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '380dd0': dict(
        pin='1598947df890e797be01d1cc8840bda5fc5b8dfd2fae351b180b2a03867a4ed2',
        unit='#include "halo2/source_unit_speech_tu15.hpp"',
        include='#include "campaign/ai/native_tu15_unit_lipsync_weight_scale_init.hpp"\n',
        bridge='halo2::native_unit_lipsync_weight_scale_init_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    # Round 24: source_teleporter_tu15_generated.cpp (9 owners)
    'b2cd0': dict(
        pin='e5d3e012aced420ceb08f01e174f0c1aeaad66474cfb8ea55a8688202cb88fa6',
        unit='#include "halo2/source_teleporter_tu15.hpp"',
        include='#include "gameplay/world/native_tu15_teleporter_blocked_notify.hpp"\n',
        bridge=('halo2::native_teleporter_blocked_notify_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})'),
        direct=(), dispatched=('b8180',)),
    '11ef30': dict(
        pin='a5f32b1861161f1aca0e9bf8c796f775724bc062d6974f4ae0a0a3ab41246193',
        unit='#include "halo2/source_teleporter_tu15.hpp"',
        include='#include "gameplay/world/native_tu15_netgame_flag_pose_query.hpp"\n',
        bridge='halo2::native_netgame_flag_pose_query_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '1a6530': dict(
        pin='c0b526ed5e2396d1bfb21d3d123851af9993098a4b7224669952cf303d5017bc',
        unit='#include "halo2/source_teleporter_tu15.hpp"',
        include='#include "gameplay/world/native_tu15_teleporter_blocked_hud_message.hpp"\n',
        bridge=('halo2::native_teleporter_blocked_hud_message_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})'),
        direct=(), dispatched=('32a8ed', '1a9d90', '25aaf1')),
    '1a66b0': dict(
        pin='08937cc36a53ade85c5192355f4738c73c1f17d436af56b90f298f3c9cc55f5b',
        unit='#include "halo2/source_teleporter_tu15.hpp"',
        include='#include "gameplay/world/native_tu15_teleporter_exit_probe.hpp"\n',
        bridge=('halo2::native_teleporter_exit_probe_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}},\n'
                '        [](auto &v){{run_24f200(v);}})'),
        direct=('24f200',), dispatched=('32a660', 'e1b40', '16d2a0', 'b1a40')),
    '1a6930': dict(
        pin='088adcff7152e21bfde88c915fc88184d16375766d517749a5438bcb8e48911d',
        unit='#include "halo2/source_teleporter_tu15.hpp"',
        include='#include "gameplay/world/native_tu15_teleporter_entrance_mark.hpp"\n',
        bridge=('halo2::native_teleporter_entrance_mark_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})'),
        direct=(), dispatched=('1a8f10', 'bbe00')),
    '1a6a40': dict(
        pin='56d37a7b13f695220ebc4a8d3c5b1aaa38c0e31af1fb157dec6f393870457986',
        unit='#include "halo2/source_teleporter_tu15.hpp"',
        include='#include "gameplay/world/native_tu15_teleporter_pair_tick.hpp"\n',
        bridge=('halo2::native_teleporter_pair_tick_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}},\n'
                '        [](auto &v){{run_1a66b0(v);}},[](auto &v){{run_11ef30(v);}},'
                '[](auto &v){{run_1a6530(v);}},[](auto &v){{run_b2cd0(v);}})'),
        direct=('1a66b0', '11ef30', '1a6530', 'b2cd0'),
        dispatched=('1a8f10', 'bbe00', '1a87a0', '30bd0', 'bba80', 'b95d0', '18a2a0')),
    '24eee0': dict(
        pin='e0d63388cec5e549417d40d9f03e9094c43d2d9e77cbd8dc3dcf94e1605b1463',
        unit='#include "halo2/source_teleporter_tu15.hpp"',
        include='#include "gameplay/world/native_tu15_point_in_capsule_test.hpp"\n',
        bridge=('halo2::native_point_in_capsule_test_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})'),
        direct=(), dispatched=('30bd0',)),
    '24f090': dict(
        pin='8e5fc858ce61f7ca6f8c628bc123734368ea12d81daa62c2698036792e0481c0',
        unit='#include "halo2/source_teleporter_tu15.hpp"',
        include='#include "gameplay/world/native_tu15_point_in_prism_test.hpp"\n',
        bridge='halo2::native_point_in_prism_test_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '24f200': dict(
        pin='cd04edce5a4a00eeb0ea558deb9683bc01177156f9d3a0144871c912484f79bb',
        unit='#include "halo2/source_teleporter_tu15.hpp"',
        include='#include "gameplay/world/native_tu15_point_in_shapes_query.hpp"\n',
        bridge=('halo2::native_point_in_shapes_query_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v){{run_24eee0(v);}},[](auto &v){{run_24f090(v);}})'),
        direct=('24eee0', '24f090'), dispatched=()),
    # Round 24: source_cloth_tu15_generated.cpp (7 owners)
    '119060': dict(
        pin='8e5dd759668428ecbe591fc64ea83c583a0252128f65f99ac1d686febc791ec5',
        unit='#include "halo2/source_cloth_tu15.hpp"',
        include='#include "physics/native_tu15_cloth_instance_create.hpp"\n',
        bridge=('halo2::native_cloth_instance_create_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}},\n'
                '        [](auto &v){{run_119ac0(v);}})'),
        direct=('119ac0',), dispatched=('16e6a0', '16e8a0')),
    '1190d0': dict(
        pin='4718ca805efb3773ccd6b667d4825cf6936c05e6802696c72b2736b8efe4c95e',
        unit='#include "halo2/source_cloth_tu15.hpp"',
        include='#include "physics/native_tu15_cloth_instance_delete.hpp"\n',
        bridge=('halo2::native_cloth_instance_delete_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})'),
        direct=(), dispatched=('16e8a0',)),
    '119880': dict(
        pin='c86b39b605a18c0ccdb69efae221ea7c8c6b35b8c9730039e5e8b52fe4818c86',
        unit='#include "halo2/source_cloth_tu15.hpp"',
        include='#include "physics/native_tu15_cloth_bind_attachments.hpp"\n',
        bridge=('halo2::native_cloth_bind_attachments_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})'),
        direct=(), dispatched=('bad60', '32b0c6', '32cc0c')),
    '119ac0': dict(
        pin='7dc6bd352a2ab6cb6add8de40fc5420aaa309998190e1f16cb6b028ac7815076',
        unit='#include "halo2/source_cloth_tu15.hpp"',
        include='#include "physics/native_tu15_cloth_instance_init.hpp"\n',
        bridge=('halo2::native_cloth_instance_init_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v){{run_119880(v);}},[](auto &v){{run_119e70(v);}})'),
        direct=('119880', '119e70'), dispatched=()),
    '119e70': dict(
        pin='9eeffc0c1e9c84136572679f11103063c5ba82a3e76d756668a18e3a95e460f4',
        unit='#include "halo2/source_cloth_tu15.hpp"',
        include='#include "physics/native_tu15_cloth_relax_constraints.hpp"\n',
        bridge=('halo2::native_cloth_relax_constraints_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v){{run_11a160(v);}},[](auto &v){{run_11ab10(v);}})'),
        direct=('11a160', '11ab10'), dispatched=()),
    '11a160': dict(
        pin='0acef2d550bf3dff40b5d078bee251e5e550e8822d7cd6c02c49313afbbf7fb6',
        unit='#include "halo2/source_cloth_tu15.hpp"',
        include='#include "physics/native_tu15_cloth_attachment_sync.hpp"\n',
        bridge=('halo2::native_cloth_attachment_sync_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})'),
        direct=(), dispatched=('bc200', 'bad60')),
    '11ab10': dict(
        pin='7e1b8386afb4ff5429f6c3c0f8b85eb65b0ad8a6193fb2f0f7a12620a35f09e7',
        unit='#include "halo2/source_cloth_tu15.hpp"',
        include='#include "physics/native_tu15_cloth_state_reset.hpp"\n',
        bridge=('halo2::native_cloth_state_reset_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v){{run_11a160(v);}})'),
        direct=('11a160',), dispatched=()),
    # Round 24: source_vehicle_auxiliary_tu15_generated.cpp (7 owners)
    'f85c0': dict(
        pin='341c1cbcd1088bff7718900dd9bdfb80a74e9692f7fc936eba62cfe77f72b8cb',
        unit='#include "halo2/source_vehicle_auxiliary_tu15.hpp"',
        include='#include "gameplay/vehicles/native_tu15_vehicle_ground_effect_emit.hpp"\n',
        bridge=('halo2::native_vehicle_ground_effect_emit_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})'),
        direct=(), dispatched=('bad60', '148e20', '16c620', '122b60', '179230', '178e30')),
    '1da710': dict(
        pin='cf3a33b8838fe7ea73e86c163606bbcfd375593d7297092049e5a7ae0314c5f0',
        unit='#include "halo2/source_vehicle_auxiliary_tu15.hpp"',
        include='#include "gameplay/vehicles/native_tu15_vehicle_aux_flag_dispatch.hpp"\n',
        bridge=('halo2::native_vehicle_aux_flag_dispatch_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})'),
        direct=(), dispatched=('1cc310',)),
    '288e70': dict(
        pin='2ebe0ca2d25929f5af788790eebb505474432391d12150c7bc11d58c1c94c7f7',
        unit=('#include "halo2/source_vehicle_auxiliary_tu15.hpp"',
              '#include "halo2/source_animation_composition_tu15.hpp"'),
        include='#include "gameplay/vehicles/native_tu15_anim_channel_blend_pass.hpp"\n',
        bridge=('halo2::native_anim_channel_blend_pass_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})'),
        direct=(), dispatched=()),
    '305140': dict(
        pin='b96980e288465975bf3d3d19816ef32e91ba12030ae45bdf29f0ba492ce89be1',
        unit='#include "halo2/source_vehicle_auxiliary_tu15.hpp"',
        include='#include "gameplay/vehicles/native_tu15_havok_aux_object_create.hpp"\n',
        bridge=('halo2::native_havok_aux_object_create_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})'),
        direct=(), dispatched=('2f3620',)),
    '30bae0': dict(
        pin='94b1733fd151995a965afef57cab20078c50731b5dcf083b18b07f6377f5b464',
        unit='#include "halo2/source_vehicle_auxiliary_tu15.hpp"',
        include='#include "gameplay/vehicles/native_tu15_havok_aux_singleton_ctor.hpp"\n',
        bridge='halo2::native_havok_aux_singleton_ctor_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '383130': dict(
        pin='74be6dcf9d505a4b42b7a6501c16f6e114323619a68acc6005eda8aa994cb78d',
        unit='#include "halo2/source_vehicle_auxiliary_tu15.hpp"',
        include='#include "gameplay/vehicles/native_tu15_havok_aux_static_init.hpp"\n',
        bridge=('halo2::native_havok_aux_static_init_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}},\n'
                '        [](auto &v){{run_30bae0(v);}})'),
        direct=('30bae0',), dispatched=('32b0b4',)),
    '383b30': dict(
        pin='208647ca71d9fe86c433cb78b9d6b6409cea63f03fea6dcca85879a4162d978b',
        unit='#include "halo2/source_vehicle_auxiliary_tu15.hpp"',
        include='#include "gameplay/vehicles/native_tu15_havok_aux_static_dtor.hpp"\n',
        bridge=('halo2::native_havok_aux_static_dtor_detail::bridge(s,[](auto &v){{{reference}(v);}},\n'
                '        [](auto &v){{dispatch(v,0x2f7a10u,0x383b35u,true);}})'),
        direct=(), dispatched=('2f7a10',)),
    '149e96': dict(
        pin='1d9db03536cd41ac050197b7abe0334eaef0b231c7af812ba0d9fd5f1bb5520f',
        unit='#include "halo2/source_input_collection_tu15.hpp"',
        include='#include "input/native_tu15_input_device_binding_active.hpp"\n',
        bridge='halo2::native_input_device_binding_active_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '193ed6': dict(
        pin='b20c84ec55200e8fa3e9843d8ab50021db64e7c2d89426de8d475650d6c0c94f',
        unit='#include "halo2/source_input_collection_tu15.hpp"',
        include='#include "input/native_tu15_input_controller_slot_clamp.hpp"\n',
        bridge='halo2::native_input_controller_slot_clamp_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '23bc5b': dict(
        pin='a91cf9ada3c9748a7ffa1b3d38eef8ff999816fc715dd4b4b111d2e5927b3c6c',
        unit='#include "halo2/source_input_collection_tu15.hpp"',
        include='#include "input/native_tu15_input_device_button_pressed.hpp"\n',
        bridge='halo2::native_input_device_button_pressed_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    'cae40': dict(
        pin='5ae232901bf1c4519c34179a1dbc4c631e88434c07b48a84ebcfb02ca5d1ddb3',
        unit='#include "halo2/source_input_collection_tu15.hpp"',
        include='#include "input/native_tu15_unit_zoom_level_step.hpp"\n',
        bridge='halo2::native_unit_zoom_level_step_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v){{dispatch(v,0x1060e0u,0xcaeb8u,true);}})',
        direct=(), dispatched=('1060e0',)),
    '21ef20': dict(
        pin='e081044e5911ed19f767c9f01de22cb0f3dc8ac4849b729f6001763f70f484ba',
        unit='#include "halo2/source_input_collection_tu15.hpp"',
        include='#include "input/native_tu15_controller_seat_allows_look_invert.hpp"\n',
        bridge='halo2::native_controller_seat_allows_look_invert_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '14bb3c': dict(
        pin='d675d1c4e44d58685bcb0192b02fed64802beca2ecdb9efa562fe115fd3db161',
        unit='#include "halo2/source_input_collection_tu15.hpp"',
        include='#include "input/native_tu15_input_controller_action_pressed.hpp"\n',
        bridge='halo2::native_input_controller_action_pressed_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v){{run_193ed6(v);}},[](auto &v){{run_149e96(v);}},[](auto &v){{run_23bc5b(v);}})',
        direct=('193ed6', '149e96', '23bc5b'), dispatched=()),
    '193a4c': dict(
        pin='df4737353cfef4dd2b2bbd1dd981b184ab3a299fc5ad1cf9a4d70842bc4eae66',
        unit='#include "halo2/source_input_collection_tu15.hpp"',
        include='#include "input/native_tu15_input_controller_profile_build.hpp"\n',
        bridge='halo2::native_input_controller_profile_build_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})',
        direct=(), dispatched=('21ee30',)),
    '383d40': dict(
        pin='302601141be4727e5d68cc275c8cf29e2de591189691e5b2926ffbc958bad12f',
        unit=('#include "halo2/source_sound_frontend_events_tu15.hpp"', '#include "halo2/source_sound_frontend_dpc_tu15.hpp"', '#include "halo2/source_sound_sdk_tu15.hpp"', '#include "halo2/source_sound_timed_notifications_tu15.hpp"'),
        include='#include "audio/native_tu15_sound_dlist_unlink.hpp"\n',
        bridge='halo2::native_sound_dlist_unlink_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '38c5ca': dict(
        pin='3afda21ce79a7006eafc9656414f2e3f4a1ad89c1410d6b2a9b81b274f0b2184',
        unit='#include "halo2/source_sound_frontend_events_tu15.hpp"',
        include='#include "audio/native_tu15_sound_voice_flags_mask16.hpp"\n',
        bridge='halo2::native_sound_voice_flags_mask16_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '38a9c4': dict(
        pin='19fe37c6cd57baaa29a6379f181f07548b196e84b2a04e3a49416ec96ed8cade',
        unit='#include "halo2/source_sound_frontend_events_tu15.hpp"',
        include='#include "audio/native_tu15_sound_sg_buffer_reset_flags.hpp"\n',
        bridge='halo2::native_sound_sg_buffer_reset_flags_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '38bb54': dict(
        pin='c24afdb8810bd621d8f70c216b275a1b60fc4d4152c4a8a661b48a43d754e30c',
        unit='#include "halo2/source_sound_frontend_events_tu15.hpp"',
        include='#include "audio/native_tu15_sound_sg_buffer_bind_range.hpp"\n',
        bridge='halo2::native_sound_sg_buffer_bind_range_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v){{run_38a9c4(v);}})',
        direct=('38a9c4',), dispatched=()),
    '38bb72': dict(
        pin='6c30c149037ccbf5847c5a824ad2896a41eea0cffe988a3de216a3c999f01c12',
        unit='#include "halo2/source_sound_frontend_events_tu15.hpp"',
        include='#include "audio/native_tu15_sound_sg_buffer_bind_voice.hpp"\n',
        bridge='halo2::native_sound_sg_buffer_bind_voice_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v){{run_38bb54(v);}})',
        direct=('38bb54',), dispatched=()),
    '389132': dict(
        pin='eebf20ffcd5b910f50cee7e1bf117a5cbc30b3699c86345016a09ee5f4cdaf08',
        unit='#include "halo2/source_sound_frontend_events_tu15.hpp"',
        include='#include "audio/native_tu15_sound_frontend_event_dispatch.hpp"\n',
        bridge='halo2::native_sound_frontend_event_dispatch_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v){{run_388b72(v);}})',
        direct=('388b72',), dispatched=()),
    '38936c': dict(
        pin='a7926c13a8e614557ab3c08a89e93531acb62c4fc6ac9b6daea0c654fb04e9dd',
        unit='#include "halo2/source_sound_frontend_events_tu15.hpp"',
        include='#include "audio/native_tu15_sound_frontend_isr_entry.hpp"\n',
        bridge='halo2::native_sound_frontend_isr_entry_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v){{run_3892d0(v);}})',
        direct=('3892d0',), dispatched=()),
    '388b72': dict(
        pin='01f96b3e2b6ac40aeabdd5531f9af416d794eab59649c9a2957fd9bad7d35d92',
        unit='#include "halo2/source_sound_frontend_events_tu15.hpp"',
        include='#include "audio/native_tu15_sound_frontend_voice_complete.hpp"\n',
        bridge='halo2::native_sound_frontend_voice_complete_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v){{run_38afc1(v);}})',
        direct=('38afc1',), dispatched=()),
    '3891b3': dict(
        pin='a6408cd5be4ef4b089ae7ba723a9f8a7b942150b5321b0680b7d80e86c541149',
        unit='#include "halo2/source_sound_frontend_events_tu15.hpp"',
        include='#include "audio/native_tu15_sound_frontend_poll_notify.hpp"\n',
        bridge='halo2::native_sound_frontend_poll_notify_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v){{run_389132(v);}},[](auto &v){{run_38e5ab(v);}})',
        direct=('389132', '38e5ab'), dispatched=()),
    '3892d0': dict(
        pin='0f0cff7cca7e884886161867257db818d8314c68704bb7badd509a1fda23d50d',
        unit='#include "halo2/source_sound_frontend_events_tu15.hpp"',
        include='#include "audio/native_tu15_sound_frontend_isr_service.hpp"\n',
        bridge='halo2::native_sound_frontend_isr_service_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}},[](auto &v){{run_3891b3(v);}})',
        direct=('3891b3',), dispatched=('388a1d',)),
    '38afc1': dict(
        pin='0e77a96060f31022e9a152b38aa52f03a496a73b6caff8a9d17991d45635db04',
        unit='#include "halo2/source_sound_frontend_events_tu15.hpp"',
        include='#include "audio/native_tu15_sound_frontend_voice_retire.hpp"\n',
        bridge='halo2::native_sound_frontend_voice_retire_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}},[](auto &v){{run_383d40(v);}},[](auto &v){{run_38c5ca(v);}})',
        direct=('383d40', '38c5ca'), dispatched=()),
    '13b2e0': dict(
        pin='dbfd4686ff816215d69afd21a2c2c2c8312d2bb974acbae6a88a5c23117a91aa',
        unit='#include "halo2/source_geometry_cache_frame_tu15.hpp"',
        include='#include "rendering/native_tu15_game_options_flag_1120_query.hpp"\n',
        bridge='halo2::native_game_options_flag_1120_query_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '13b320': dict(
        pin='228dc4fa686f6c7f69b3fd75c4d3de51e6f4ba384f6785a87fc72ee7818b1ea0',
        unit='#include "halo2/source_geometry_cache_frame_tu15.hpp"',
        include='#include "rendering/native_tu15_game_options_difficulty_in_range.hpp"\n',
        bridge='halo2::native_game_options_difficulty_in_range_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '13fd10': dict(
        pin=('ef9440d10aa738996fa4616e4f170b20af6559cbc1f21b3f2cf6792c2d317df6', '665c67276d983dad7bb830ceb569f66a535017b5781feeb549b15fb619300918'),
        unit=('#include "halo2/source_geometry_cache_frame_tu15.hpp"', '#include "halo2/source_combat_action_tu15.hpp"'),
        include='#include "rendering/native_tu15_cache_table_rebase_ages.hpp"\n',
        bridge='halo2::native_cache_table_rebase_ages_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '140430': dict(
        pin=('7be0991c9b90a4cc1527740a8ab8a4e296b24d8edb49ed9b843ed70f0a26652f', '894c52b091e86867c3a90b4da97c1127496d94d8a378fd5e880b9a3a1441ba1e'),
        unit=('#include "halo2/source_geometry_cache_frame_tu15.hpp"', '#include "halo2/source_combat_action_tu15.hpp"'),
        include='#include "rendering/native_tu15_cache_table_reclaimable_bytes.hpp"\n',
        bridge='halo2::native_cache_table_reclaimable_bytes_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})',
        direct=(), dispatched=()),
    '22a810': dict(
        pin='48c22cfa187490be4d0fe1f5f7e186e8700d1869895badc509928f09d7455d3e',
        unit='#include "halo2/source_geometry_cache_frame_tu15.hpp"',
        include='#include "rendering/native_tu15_geom_cache_release_vertex_buffers.hpp"\n',
        bridge='halo2::native_geom_cache_release_vertex_buffers_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})',
        direct=(), dispatched=('404e30',)),
    '130720': dict(
        pin='93e585e4bd25eb4e2e55e5f3f332b0534a8c7427a2d481082185a6866f209414',
        unit='#include "halo2/source_geometry_cache_frame_tu15.hpp"',
        include='#include "rendering/native_tu15_geom_cache_drain_pending_loads.hpp"\n',
        bridge='halo2::native_geom_cache_drain_pending_loads_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}},[](auto &v){{run_1306b0(v);}})',
        direct=('1306b0',), dispatched=('16ea60', '130980', '16e8a0')),
    '130890': dict(
        pin='3da7e43fc717dc35bade7274ef7e6d7bb1dee52f7426d9179ff57e400815c9d5',
        unit='#include "halo2/source_geometry_cache_frame_tu15.hpp"',
        include='#include "rendering/native_tu15_geom_cache_frame_advance.hpp"\n',
        bridge='halo2::native_geom_cache_frame_advance_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v){{run_13fd10(v);}},[](auto &v){{run_130720(v);}},[](auto &v){{run_130f90(v);}})',
        direct=('13fd10', '130720', '130f90'), dispatched=()),
    '130bd0': dict(
        pin='5e7b40fd51cc9e2c0da660f88a2c1d646eb5386a5c1db4484e72b0fd2e095da8',
        unit='#include "halo2/source_geometry_cache_frame_tu15.hpp"',
        include='#include "rendering/native_tu15_geom_cache_flush_all.hpp"\n',
        bridge='halo2::native_geom_cache_flush_all_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})',
        direct=(), dispatched=('404d10', '13fd90', '16ea60', '16e8a0')),
    '130da0': dict(
        pin='49e36986a63222a64a480d0f5415573c982c51648d6ccf4996bed9b8c0885052',
        unit='#include "halo2/source_geometry_cache_frame_tu15.hpp"',
        include='#include "rendering/native_tu15_geom_cache_evict_block.hpp"\n',
        bridge='halo2::native_geom_cache_evict_block_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}},[](auto &v){{run_130d20(v);}},[](auto &v){{run_22a810(v);}})',
        direct=('130d20', '22a810'), dispatched=('2e0478', '2e0342', '16e8a0')),
    '130f90': dict(
        pin='8c1b721eb15ca89ec2c0664b324bf5049dcc789eab1eefd577495dc298777c92',
        unit='#include "halo2/source_geometry_cache_frame_tu15.hpp"',
        include='#include "rendering/native_tu15_geom_cache_pressure_flush.hpp"\n',
        bridge='halo2::native_geom_cache_pressure_flush_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}},[](auto &v){{run_13b2e0(v);}},[](auto &v){{run_13b320(v);}},[](auto &v){{run_140430(v);}},[](auto &v){{run_130bd0(v);}})',
        direct=('13b2e0', '13b320', '140430', '130bd0'), dispatched=('33b590', '25acb2', '1a9d90', '25aaf1')),
    '2e4d60': dict(
        pin='cf03e50b713da68880efffd37847dacf16a1b988d25a05edf5e59f95f5174799',
        unit='#include "halo2/source_player_departure_tu15.hpp"',
        include='#include "gameplay/units/native_tu15_departure_noop_ret4.hpp"\n',
        bridge='halo2::native_departure_noop_ret4_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '14ead0': dict(
        pin='b145441c82af9cbb9f152a2e06e57a533a4245d3ac78efdfba509a0fb6dad8f9',
        unit='#include "halo2/source_player_departure_tu15.hpp"',
        include='#include "gameplay/units/native_tu15_player_departure_notify_and_sync.hpp"\n',
        bridge='halo2::native_player_departure_notify_and_sync_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}},[](auto &v){{run_15a950(v);}})',
        direct=('15a950',), dispatched=('14ebe0', '6a8e0')),
    '19dbf0': dict(
        pin='1f732ef9daa1091d38059797501f275cc95bf0263d88cc36f9b7321e53ae8562',
        unit='#include "halo2/source_player_departure_tu15.hpp"',
        include='#include "gameplay/units/native_tu15_departure_machine_slot_allocate.hpp"\n',
        bridge='halo2::native_departure_machine_slot_allocate_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '19dc50': dict(
        pin='4bf9f203ecedd5f4110a7418d7a298ead6ea3888cd79a5725357a210ec97d868',
        unit='#include "halo2/source_player_departure_tu15.hpp"',
        include='#include "gameplay/units/native_tu15_departure_machine_slot_find.hpp"\n',
        bridge='halo2::native_departure_machine_slot_find_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '19dd10': dict(
        pin='ef73205d2036a8e1511ad59f13ce7e55d56def863228f5e03e19b4111d972e9a',
        unit='#include "halo2/source_player_departure_tu15.hpp"',
        include='#include "gameplay/units/native_tu15_departure_roster_machine_assign.hpp"\n',
        bridge='halo2::native_departure_roster_machine_assign_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v){{run_19dc50(v);}},[](auto &v){{run_19dbf0(v);}})',
        direct=('19dc50', '19dbf0'), dispatched=()),
    '6a9a0': dict(
        pin='16d2ddca734854be7add3e0cd2fae3a3176ddb9ca26c78504dbb063b8554a570',
        unit='#include "halo2/source_player_departure_tu15.hpp"',
        include='#include "gameplay/units/native_tu15_net_session_clear_player_mask.hpp"\n',
        bridge='halo2::native_net_session_clear_player_mask_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v){{run_6a890(v);}})',
        direct=('6a890',), dispatched=()),
    '88c50': dict(
        pin='d3ec115c238ad9a964a0068fa468d34baa42f16fbf2596c015475bd6019ba19c',
        unit='#include "halo2/source_player_departure_tu15.hpp"',
        include='#include "gameplay/units/native_tu15_player_departure_match_and_remove.hpp"\n',
        bridge='halo2::native_player_departure_match_and_remove_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v){{run_155920(v);}})',
        direct=('155920',), dispatched=()),
    '15a860': dict(
        pin='a5de26a2497206e379c08c494af189f09ed7701b2aa03921aad9a05556979844',
        unit='#include "halo2/source_player_departure_tu15.hpp"',
        include='#include "gameplay/units/native_tu15_game_engine_player_left_notify.hpp"\n',
        bridge='halo2::native_game_engine_player_left_notify_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}},[](auto &v){{run_19ae70(v);}})',
        direct=('19ae70',), dispatched=('15abc0', '1a8740', 'b7e50')),
    '15a950': dict(
        pin='60191b7fb9172fd72e16a16a1b46d2a49fd28c64a063bb9fb2c24827637508a6',
        unit='#include "halo2/source_player_departure_tu15.hpp"',
        include='#include "gameplay/units/native_tu15_game_engine_player_joined_notify.hpp"\n',
        bridge='halo2::native_game_engine_player_joined_notify_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}},[](auto &v){{run_19ae70(v);}})',
        direct=('19ae70',), dispatched=('15abc0', 'b1e80', '1a8740')),
    '155920': dict(
        pin='4ed137396939d6c1d6579c78193383bd4a03823a608c4278c350333942bf61ed',
        unit='#include "halo2/source_player_departure_tu15.hpp"',
        include='#include "gameplay/units/native_tu15_player_departure_teardown.hpp"\n',
        bridge='halo2::native_player_departure_teardown_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}},[](auto &v){{run_6a9a0(v);}},[](auto &v){{run_15a860(v);}})',
        direct=('6a9a0', '15a860'), dispatched=('b9390', 'bcee0', '14f620', '18a0c0', '16b16a')),
    '2c33a0': dict(
        pin='853e1787d71849cba9e1ad4da5f12038d1f9c51686c9d666b828e8a431c3f8b1',
        unit='#include "halo2/source_particle_swarm_tu15.hpp"',
        include='#include "rendering/effects/native_tu15_particle_swarm_find_nearest_neighbor.hpp"\n',
        bridge='halo2::native_particle_swarm_find_nearest_neighbor_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '2c3480': dict(
        pin='c589302789436976b9125706790e1c3a8e3a16739b65851330f951788c975852',
        unit='#include "halo2/source_particle_swarm_tu15.hpp"',
        include='#include "rendering/effects/native_tu15_particle_swarm_apply_cohesion_separation.hpp"\n',
        bridge='halo2::native_particle_swarm_apply_cohesion_separation_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '2c35e0': dict(
        pin='9779622c99dcd79919708603e4911fff48cfe5177dbc512dfc600a630c067b54',
        unit='#include "halo2/source_particle_swarm_tu15.hpp"',
        include='#include "rendering/effects/native_tu15_particle_swarm_apply_alignment.hpp"\n',
        bridge='halo2::native_particle_swarm_apply_alignment_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '2c3730': dict(
        pin='bcd3b24c31ac1cdb557cf13c7b7d770ed11456d780666038c1e0cdc53a58b6cf',
        unit='#include "halo2/source_particle_swarm_tu15.hpp"',
        include='#include "rendering/effects/native_tu15_particle_swarm_apply_collision_avoidance.hpp"\n',
        bridge='halo2::native_particle_swarm_apply_collision_avoidance_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})',
        direct=(), dispatched=('16c620',)),
    '2c3840': dict(
        pin='47041d86f8d3cb771791e5d41331e45d387cacd1f67f3e2eb94d0c53d188bbbf',
        unit='#include "halo2/source_particle_swarm_tu15.hpp"',
        include='#include "rendering/effects/native_tu15_particle_swarm_step_flocking.hpp"\n',
        bridge='halo2::native_particle_swarm_step_flocking_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}},[](auto &v){{run_2c33a0(v);}},[](auto &v){{run_2c3480(v);}},[](auto &v){{run_2c35e0(v);}},[](auto &v){{run_2c3730(v);}})',
        direct=('2c33a0', '2c3480', '2c35e0', '2c3730'), dispatched=('176a40', '24ffe0')),
    '12eb50': dict(
        pin='dade211957cf89c7b5d90650cbe42b615c24827063af034cf1d5364ca04373f0',
        unit='#include "halo2/source_sound_startup_tu15.hpp"',
        include='#include "audio/native_tu15_sound_startup_alloc_mix_state.hpp"\n',
        bridge='halo2::native_sound_startup_alloc_mix_state_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})',
        direct=(), dispatched=('166a80',)),
    '1972c0': dict(
        pin='134bfa2cbb90a91c5e94218cca4151afff3a4b43b150595977c9ef8e71e270e9',
        unit='#include "halo2/source_sound_startup_tu15.hpp"',
        include='#include "audio/native_tu15_sound_startup_load_dsp_image.hpp"\n',
        bridge='halo2::native_sound_startup_load_dsp_image_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})',
        direct=(), dispatched=('11f3f0',)),
    '1973e0': dict(
        pin='fd4c70f0ee0a6d4567a40f117cdd92ad965fcbbcf74a49063d2e9678c96a4a1c',
        unit='#include "halo2/source_sound_startup_tu15.hpp"',
        include='#include "audio/native_tu15_sound_startup_bind_dsp_mixbins.hpp"\n',
        bridge='halo2::native_sound_startup_bind_dsp_mixbins_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}},[](auto &v){{run_2275a0(v);}})',
        direct=('2275a0',), dispatched=()),
    '2254f0': dict(
        pin='bbd6c1f025304f7c63ccb563c6b79a39a3d9cc37763227c713e47775f24c6e0f',
        unit='#include "halo2/source_sound_startup_tu15.hpp"',
        include='#include "audio/native_tu15_sound_startup_shutdown_hardware.hpp"\n',
        bridge='halo2::native_sound_startup_shutdown_hardware_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})',
        direct=(), dispatched=()),
    '2275a0': dict(
        pin='4a6a54692d41b5161a873806ce9eb7119b8a3247cba49e5b8c13d3fb38f8c4b8',
        unit='#include "halo2/source_sound_startup_tu15.hpp"',
        include='#include "audio/native_tu15_sound_startup_alloc_mixbin_stream.hpp"\n',
        bridge='halo2::native_sound_startup_alloc_mixbin_stream_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})',
        direct=(), dispatched=('166a80',)),
    '227ea0': dict(
        pin='a62fca2ea81ae28ac60efbf746f7d6bc7c2224b453e5b2d2f3ec79d89f334f7b',
        unit='#include "halo2/source_sound_startup_tu15.hpp"',
        include='#include "audio/native_tu15_sound_startup_alloc_silence_buffer.hpp"\n',
        bridge='halo2::native_sound_startup_alloc_silence_buffer_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})',
        direct=(), dispatched=('11f3f0',)),
    '224ec0': dict(
        pin='eeac46507ec508ed931250c3b660d58d0a506d41ad1e0ec74655435e430039bb',
        unit='#include "halo2/source_sound_startup_tu15.hpp"',
        include='#include "audio/native_tu15_sound_startup_initialize_hardware.hpp"\n',
        bridge='halo2::native_sound_startup_initialize_hardware_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}},[](auto &v){{run_1972c0(v);}},[](auto &v){{run_12eb50(v);}},[](auto &v){{run_1973e0(v);}},[](auto &v){{run_227ea0(v);}},[](auto &v){{run_2254f0(v);}})',
        direct=('1972c0', '12eb50', '1973e0', '227ea0', '2254f0'), dispatched=()),
    '1a6000': dict(
        pin='43798e5e045f22d8371fccb567dd86e208b9f4d8cbc5110334bda8b51552d299',
        unit='#include "halo2/source_level_handles_new_map_tu15.hpp"',
        include='#include "campaign/native_tu15_level_handles_cmp_gt_int32.hpp"\n',
        bridge='halo2::native_level_handles_cmp_gt_int32_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '1a59d0': dict(
        pin='6b9b4468b8c5f814405c0b583b9f38b67c666490cacde7f39390c0ca5cfa9d2b',
        unit='#include "halo2/source_level_handles_new_map_tu15.hpp"',
        include='#include "campaign/native_tu15_level_handles_new_map_init.hpp"\n',
        bridge='halo2::native_level_handles_new_map_init_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v){{run_16e600(v);}},[](auto &v){{run_1a5960(v);}},[](auto &v){{run_1a5f10(v);}},[](auto &v){{run_1a6020(v);}})',
        direct=('16e600', '1a5960', '1a5f10', '1a6020'), dispatched=()),
    '1a5960': dict(
        pin='e1eea9a03526825ff1c6ffde8708f06a08b14a09ccdb2fd62aef3ddc4480f895',
        unit='#include "halo2/source_level_handles_new_map_tu15.hpp"',
        include='#include "campaign/native_tu15_level_handles_scan_coop_flags.hpp"\n',
        bridge='halo2::native_level_handles_scan_coop_flags_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})',
        direct=(), dispatched=('115dc0',)),
    '140bc0': dict(
        pin=('9e7ba258493c91cafa86cf28efb07d1caa0b61af7d8550fa3465fe34d4a345ae', '5151339153752e5969b6791bbee022dbcc628d2df6326732367aa57d63c64de7'),
        unit=('#include "halo2/source_level_handles_new_map_tu15.hpp"', '#include "halo2/source_ai_frame_tu15.hpp"', '#include "halo2/source_shadow_frame_tu15.hpp"'),
        include='#include "campaign/native_tu15_level_handles_selection_sort4.hpp"\n',
        bridge='halo2::native_level_handles_selection_sort4_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})',
        direct=(), dispatched=()),
    '140910': dict(
        pin=('a2386c1168f688d7fd7babb95b25ee1a9b64b9a110ca14ae12e071e5bcc16ff1', '817c5c119ced2d6284a7d1e7b33c384c08046afc61ba7868a787e3334ac4eeb1'),
        unit=('#include "halo2/source_level_handles_new_map_tu15.hpp"', '#include "halo2/source_ai_frame_tu15.hpp"', '#include "halo2/source_shadow_frame_tu15.hpp"'),
        include='#include "campaign/native_tu15_level_handles_quicksort4.hpp"\n',
        bridge='halo2::native_level_handles_quicksort4_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}},[](auto &v){{run_140bc0(v);}})',
        direct=('140bc0',), dispatched=()),
    '1a5f10': dict(
        pin='aa6ef2783884e67bbc5ca29d63d7a467e31345ed7a543c715fbfa0925f88b24e',
        unit='#include "halo2/source_level_handles_new_map_tu15.hpp"',
        include='#include "campaign/native_tu15_level_handles_populate_filtered.hpp"\n',
        bridge='halo2::native_level_handles_populate_filtered_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v){{run_140910(v);}},[](auto &v){{run_16e600(v);}},[](auto &v){{run_16e6a0(v);}})',
        direct=('140910', '16e600', '16e6a0'), dispatched=()),
    '1a6020': dict(
        pin='0961caabfb7cc9aca257b84d8b02ec640aa5ef2c980102726399fd11f902b95f',
        unit='#include "halo2/source_level_handles_new_map_tu15.hpp"',
        include='#include "campaign/native_tu15_level_handles_populate_campaign.hpp"\n',
        bridge='halo2::native_level_handles_populate_campaign_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v){{run_32b560(v);}},[](auto &v){{run_16e600(v);}},[](auto &v){{run_16e6a0(v);}},[](auto &v){{run_140910(v);}},[](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})',
        direct=('32b560', '16e600', '16e6a0', '140910'), dispatched=('140850',)),
    '32b560': dict(
        pin=('92fe255564c1fedfbb20cf994906e897e02fa3e87991904194a2e5fb59ba69c5', '32f1614c395238392669779c392d815ff7f121758e76b0299c3a3b3dadd09926'),
        unit=('#include "halo2/source_level_handles_new_map_tu15.hpp"', '#include "halo2/source_ai_frame_tu15.hpp"'),
        include='#include "campaign/native_tu15_crt_qsort.hpp"\n',
        bridge='halo2::native_crt_qsort_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})',
        direct=(), dispatched=('32b4f0',)),
    '11f5e0': dict(
        pin='6a60cec7277f4a234e6cfbec94ef017b76627b14007a7740b89b4e3c95a2909c',
        unit='#include "halo2/source_startup_sound_storage_tu15.hpp"',
        include='#include "audio/native_tu15_startup_sound_alloc_datum_table.hpp"\n',
        bridge='halo2::native_startup_sound_alloc_datum_table_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})',
        direct=(), dispatched=('166a80', '16e450')),
    '127ee0': dict(
        pin='c5b2ee9c96a5c1b4db03726c5561ca1ac62b4b60831930f2594879b750e27b7a',
        unit='#include "halo2/source_startup_sound_storage_tu15.hpp"',
        include='#include "audio/native_tu15_startup_sound_initialize_storage.hpp"\n',
        bridge='halo2::native_startup_sound_initialize_storage_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v){{run_21efe0(v);}},[](auto &v){{run_11f5e0(v);}},[](auto &v){{run_220550(v);}},[](auto &v){{run_220ad0(v);}},[](auto &v){{run_223ea0(v);}},[](auto &v){{run_2247b0(v);}},[](auto &v){{run_12dad0(v);}},[](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})',
        direct=('21efe0', '11f5e0', '220550', '220ad0', '223ea0', '2247b0', '12dad0'), dispatched=('166a80', '16e600', '224ec0')),
    '12dad0': dict(
        pin='72467c0076ae18ecd92f5abe0227d8be9fec0473daeaf0caf5b20917ff4a15f5',
        unit='#include "halo2/source_startup_sound_storage_tu15.hpp"',
        include='#include "audio/native_tu15_startup_sound_fill_bitmap.hpp"\n',
        bridge='halo2::native_startup_sound_fill_bitmap_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '1563a0': dict(
        pin='b87218bccdc9829d9ba15036644aca59d46dc375717091d8f616664d1096a507',
        unit=('#include "halo2/source_startup_sound_storage_tu15.hpp"', '#include "halo2/source_sandbox_special_tu15.hpp"', '#include "halo2/source_combat_action_tu15.hpp"'),
        include='#include "audio/native_tu15_startup_sound_alloc_ambient_state.hpp"\n',
        bridge='halo2::native_startup_sound_alloc_ambient_state_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})',
        direct=(), dispatched=('166a80',)),
    '18b5c0': dict(
        pin='a89ab5bdd4eaa1bb8dfe5496f318783046affcd3a607ef75c8bfc1f1be0f6e38',
        unit='#include "halo2/source_startup_sound_storage_tu15.hpp"',
        include='#include "audio/native_tu15_startup_sound_alloc_dialog_storage.hpp"\n',
        bridge='halo2::native_startup_sound_alloc_dialog_storage_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})',
        direct=(), dispatched=('16e450', '166a80')),
    '2131b0': dict(
        pin='9254fd35901f6b1ae6fcb48b286e221e601180a08c620cdb2d0363548b509abe',
        unit=('#include "halo2/source_startup_sound_storage_tu15.hpp"', '#include "halo2/source_sandbox_special_tu15.hpp"'),
        include='#include "audio/native_tu15_startup_sound_alloc_streaming_buffers.hpp"\n',
        bridge='halo2::native_startup_sound_alloc_streaming_buffers_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v){{run_33b3ac(v);}},[](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})',
        direct=('33b3ac',), dispatched=('166a80', '2dbc2e')),
    '21efe0': dict(
        pin='c0797d938a200dc5a7fb2f1ff8176ec25903cb038abad2a3037ea3f77341347a',
        unit='#include "halo2/source_startup_sound_storage_tu15.hpp"',
        include='#include "audio/native_tu15_startup_sound_alloc_cache_storage.hpp"\n',
        bridge='halo2::native_startup_sound_alloc_cache_storage_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v){{run_2db4ca(v);}},[](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})',
        direct=('2db4ca',), dispatched=('16e450', '13fc50')),
    '220550': dict(
        pin='732865cced342d266458ad2d65ffe498f3bed436a08434cf0f2cfd3042cf680b',
        unit='#include "halo2/source_startup_sound_storage_tu15.hpp"',
        include='#include "audio/native_tu15_startup_sound_alloc_channel_storage.hpp"\n',
        bridge='halo2::native_startup_sound_alloc_channel_storage_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v){{run_11f5e0(v);}},[](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})',
        direct=('11f5e0',), dispatched=('166a80', '16e600', '32bbae', '32c075', '33b590')),
    '220ad0': dict(
        pin='6fb08a94b9d1bcbde0294e271d03b9979ef90ac99f2ff041275eed07cc8894df',
        unit='#include "halo2/source_startup_sound_storage_tu15.hpp"',
        include='#include "audio/native_tu15_startup_sound_alloc_looping_table.hpp"\n',
        bridge='halo2::native_startup_sound_alloc_looping_table_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v){{run_11f5e0(v);}},[](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})',
        direct=('11f5e0',), dispatched=('16e600',)),
    '223ea0': dict(
        pin='7ff347ba5965671c53ed9293fbad34d8c13c5201edbfc28d78e4b2fd931cae53',
        unit='#include "halo2/source_startup_sound_storage_tu15.hpp"',
        include='#include "audio/native_tu15_startup_sound_alloc_tracker_table.hpp"\n',
        bridge='halo2::native_startup_sound_alloc_tracker_table_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v){{run_11f5e0(v);}},[](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})',
        direct=('11f5e0',), dispatched=('16e600',)),
    '2247b0': dict(
        pin='8b9eae919e79f34bfdb0cf4000a314417b1744431ccb64cf62147fc61f00314b',
        unit='#include "halo2/source_startup_sound_storage_tu15.hpp"',
        include='#include "audio/native_tu15_startup_sound_alloc_platform_table.hpp"\n',
        bridge='halo2::native_startup_sound_alloc_platform_table_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v){{run_11f5e0(v);}},[](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})',
        direct=('11f5e0',), dispatched=('16e600',)),
    '2293e0': dict(
        pin='379174d1d57ed434ac34d982f0ad5cdd9c03fce8cf0f548fd857c924820818ac',
        unit=('#include "halo2/source_startup_sound_storage_tu15.hpp"', '#include "halo2/source_sandbox_special_tu15.hpp"', '#include "halo2/source_combat_action_tu15.hpp"'),
        include='#include "audio/native_tu15_startup_sound_alloc_dsp_state.hpp"\n',
        bridge='halo2::native_startup_sound_alloc_dsp_state_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})',
        direct=(), dispatched=('166a80',)),
    '22c440': dict(
        pin=('4ad9cc636671d281b92e043d43f1cb0a14f16a9ce34993a1ce0170a2e41685f1', 'f8c1856972086afcbe30891fd716f82ec60d9e42d4494ab7d412890db7b885a0'),
        unit=('#include "halo2/source_startup_sound_storage_tu15.hpp"',
              '#include "halo2/source_effect_particle_frame_tu15.hpp"'),
        include='#include "audio/native_tu15_startup_sound_alloc_voice_pool.hpp"\n',
        bridge=(
            'halo2::native_startup_sound_alloc_voice_pool_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})',
            'halo2::native_startup_sound_alloc_voice_pool_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v,std::uint32_t target,std::uint32_t){{if(target==0x166a80u)run_166a80(v);}})',
        ),
        direct=((), ('166a80',)), dispatched=(('166a80',), ())),
    '53840': dict(
        pin='90944fd863349d5255c1099b849f71b71fd1537fbb36319447a27b615310d56e',
        unit='#include "halo2/source_profile_binding_tu15.hpp"',
        include='#include "input/native_tu15_profile_binding_dispatch_slot_update.hpp"\n',
        bridge='halo2::native_profile_binding_dispatch_slot_update_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v){{run_55e30(v);}})',
        direct=('55e30',), dispatched=()),
    '54fb0': dict(
        pin='6e829a4c5908b12648fd88db61523c0e4f4adad543c38d82a4e7a54249eaf73e',
        unit='#include "halo2/source_profile_binding_tu15.hpp"',
        include='#include "input/native_tu15_profile_binding_set_slot_value.hpp"\n',
        bridge='halo2::native_profile_binding_set_slot_value_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '55e30': dict(
        pin='7f2bf13fc6d3119314bebde33de7a6a93eb9150d56367ef0ca1a9298fc435093',
        unit='#include "halo2/source_profile_binding_tu15.hpp"',
        include='#include "input/native_tu15_profile_binding_apply_slot_update.hpp"\n',
        bridge='halo2::native_profile_binding_apply_slot_update_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v){{run_33ce8d(v);}})',
        direct=('33ce8d',), dispatched=()),
    '65690': dict(
        pin='b9ccd865e50d3ce4f03e3439f5509ba982ec68d5ad5cb042ad34cae81a7d3eae',
        unit='#include "halo2/source_profile_binding_tu15.hpp"',
        include='#include "input/native_tu15_profile_binding_alloc_cache_slot.hpp"\n',
        bridge='halo2::native_profile_binding_alloc_cache_slot_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v){{run_14df40(v);}})',
        direct=('14df40',), dispatched=()),
    '65850': dict(
        pin='96c2c77385c3c758fbc72090d91ea8e81f2e949389c0d16607dd33e1a309de75',
        unit='#include "halo2/source_profile_binding_tu15.hpp"',
        include='#include "input/native_tu15_profile_binding_read_cache_slot.hpp"\n',
        bridge='halo2::native_profile_binding_read_cache_slot_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '142650': dict(
        pin='115b3ed1b779f8c4bab2589cb758a090456ee1a72897a73dbfd065d24099d16d',
        unit='#include "halo2/source_profile_binding_tu15.hpp"',
        include='#include "input/native_tu15_profile_binding_format_wide_string.hpp"\n',
        bridge='halo2::native_profile_binding_format_wide_string_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})',
        direct=(), dispatched=('32bff9',)),
    '14ae25': dict(
        pin='3e607bde2d0290df13cda8f09ddb6ac9c3302a53a19c39e3a04f9de3ad18392b',
        unit='#include "halo2/source_profile_binding_tu15.hpp"',
        include='#include "input/native_tu15_profile_binding_resolve_ui_globals_tag.hpp"\n',
        bridge='halo2::native_profile_binding_resolve_ui_globals_tag_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '14ae8d': dict(
        pin='df4972a92adb070b866938d44167ad277db6dbcb34b461f264b176226cc45874',
        unit='#include "halo2/source_profile_binding_tu15.hpp"',
        include='#include "input/native_tu15_profile_binding_resolve_ui_strings_tag.hpp"\n',
        bridge='halo2::native_profile_binding_resolve_ui_strings_tag_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v){{run_14ae25(v);}})',
        direct=('14ae25',), dispatched=()),
    '14df40': dict(
        pin='c9cfa45916c2e1cdefac7b3f073b18ac45955ac8f83a3a288c55a70bebb59a3b',
        unit='#include "halo2/source_profile_binding_tu15.hpp"',
        include='#include "input/native_tu15_profile_binding_build_machine_xuid.hpp"\n',
        bridge='halo2::native_profile_binding_build_machine_xuid_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '156320': dict(
        pin='8294e9fb834266e5b320b0fe8c1a8a90f0e2254392a2874fb9b0a3e7d07eb746',
        unit='#include "halo2/source_profile_binding_tu15.hpp"',
        include='#include "input/native_tu15_profile_binding_init_controller_profile.hpp"\n',
        bridge='halo2::native_profile_binding_init_controller_profile_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '192931': dict(
        pin='1a55ed1feae3dd3964ec36159c0df081d188e4381d5dbeddc45b40e68e364e60',
        unit='#include "halo2/source_profile_binding_tu15.hpp"',
        include='#include "input/native_tu15_profile_binding_bind_user_profile.hpp"\n',
        bridge='halo2::native_profile_binding_bind_user_profile_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v){{run_14df40(v);}},[](auto &v){{run_65690(v);}},[](auto &v){{run_21dcb0(v);}},[](auto &v){{run_193cd1(v);}},[](auto &v){{run_53840(v);}},[](auto &v){{run_54fb0(v);}},[](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})',
        direct=('14df40', '65690', '21dcb0', '193cd1', '53840', '54fb0'), dispatched=('193a4c',)),
    '192b91': dict(
        pin='4871e7d1d49d19e660d7f106baaeaf40e1dd72e9ff811c3d34e7cf00ec991d18',
        unit='#include "halo2/source_profile_binding_tu15.hpp"',
        include='#include "input/native_tu15_profile_binding_query_user_rank.hpp"\n',
        bridge='halo2::native_profile_binding_query_user_rank_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '193cd1': dict(
        pin='1ac9c856da38399346da5161a7a0ca50b4d1e8ddfd3ff77026385ba6839cc4c2',
        unit='#include "halo2/source_profile_binding_tu15.hpp"',
        include='#include "input/native_tu15_profile_binding_refresh_display_name.hpp"\n',
        bridge='halo2::native_profile_binding_refresh_display_name_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v){{run_23cbf2(v);}},[](auto &v){{run_142650(v);}},[](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})',
        direct=('23cbf2', '142650'), dispatched=('1425a0', '192cb7')),
    '1aa360': dict(
        pin='4aadcb11f92be3b00b648afdce4f30e3b63cf1e41aab7a5ca116701339fa705a',
        unit='#include "halo2/source_profile_binding_tu15.hpp"',
        include='#include "input/native_tu15_profile_binding_init_player_settings.hpp"\n',
        bridge='halo2::native_profile_binding_init_player_settings_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '21dcb0': dict(
        pin='58499aba2a4aa1f73c946e113e8a2e09eb5d4e8a2cc9d77ca0fab0ca7404912e',
        unit='#include "halo2/source_profile_binding_tu15.hpp"',
        include='#include "input/native_tu15_profile_binding_remove_active_user.hpp"\n',
        bridge='halo2::native_profile_binding_remove_active_user_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '23cbf2': dict(
        pin='2ff0331f87f5b38a696dd54149bd2a6180e427c3f647b112344bcfdd63d67f40',
        unit='#include "halo2/source_profile_binding_tu15.hpp"',
        include='#include "input/native_tu15_profile_binding_lookup_localized_string.hpp"\n',
        bridge='halo2::native_profile_binding_lookup_localized_string_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v){{run_14ae8d(v);}},[](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})',
        direct=('14ae8d',), dispatched=('1a9d90',)),
    '33c971': dict(
        pin='843ec5a9a3ea9437530e0701dbf3cfe9fae8c764891914720832373d4fbabd6a',
        unit='#include "halo2/source_profile_binding_tu15.hpp"',
        include='#include "input/native_tu15_profile_binding_vtable_invoke.hpp"\n',
        bridge='halo2::native_profile_binding_vtable_invoke_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})',
        direct=(), dispatched=()),
    '33ce8d': dict(
        pin='269240fd34197bc9a7e690dca736c8c88ce1f07edf3dd35fcdf338f27561531c',
        unit='#include "halo2/source_profile_binding_tu15.hpp"',
        include='#include "input/native_tu15_profile_binding_vtable_invoke_thunk.hpp"\n',
        bridge='halo2::native_profile_binding_vtable_invoke_thunk_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v){{run_33c971(v);}})',
        direct=('33c971',), dispatched=()),
    '64fd0': dict(
        pin='1eaf2534706d8c12ab7812a60d9b8d217cd117df5233b3c95883b5e8821f2273',
        unit='#include "halo2/source_campaign_completion_tu15.hpp"',
        include='#include "campaign/native_tu15_campaign_completion_check_session_level.hpp"\n',
        bridge='halo2::native_campaign_completion_check_session_level_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site) {{ dispatch(v, target, site, false); }})',
        direct=(), dispatched=('5c450',)),
    '12e490': dict(
        pin='67c525cc4927aa4e7facbf9f0b412e797d1d262e8e5adb4b29be520714378dd9',
        unit='#include "halo2/source_campaign_completion_tu15.hpp"',
        include='#include "campaign/native_tu15_campaign_completion_show_credits.hpp"\n',
        bridge='halo2::native_campaign_completion_show_credits_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site) {{ dispatch(v, target, site, false); }})',
        direct=(), dispatched=('1a9d90', '25aaf1', '25acb2')),
    '13b3c0': dict(
        pin='5471ffb4b2637d5555e07a61b7a17504bd6308f1fd104b9b2beb8eeaff97a7ba',
        unit='#include "halo2/source_campaign_completion_tu15.hpp"',
        include='#include "campaign/native_tu15_campaign_completion_finish_level.hpp"\n',
        bridge='halo2::native_campaign_completion_finish_level_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v) {{ run_193257(v); }}, [](auto &v) {{ run_12e490(v); }}, [](auto &v) {{ run_191750(v); }}, [](auto &v) {{ run_13b4a0(v); }})',
        direct=('12e490', '13b4a0', '191750', '193257'), dispatched=()),
    '13b4a0': dict(
        pin='c5b043d899fef043808e859eec81c3efb61506b522feae56eae4924898a6b042',
        unit='#include "halo2/source_campaign_completion_tu15.hpp"',
        include='#include "campaign/native_tu15_campaign_completion_begin_mp_end.hpp"\n',
        bridge='halo2::native_campaign_completion_begin_mp_end_detail::bridge(s, [](auto &v) {{ {reference}(v); }})',
        direct=(), dispatched=()),
    '154f80': dict(
        pin='2ba73e830045cbf1c8823977ce9c3c25442e437f448aa14c2bc0eb33ab19d960',
        unit='#include "halo2/source_campaign_completion_tu15.hpp"',
        include='#include "campaign/native_tu15_campaign_completion_pack_players.hpp"\n',
        bridge='halo2::native_campaign_completion_pack_players_detail::bridge(s, [](auto &v) {{ {reference}(v); }})',
        direct=(), dispatched=()),
    '155190': dict(
        pin='7289d167920fd22b558769c3fa574f622015d6b90dd457be5dfe00109aa4e6ba',
        unit='#include "halo2/source_campaign_completion_tu15.hpp"',
        include='#include "campaign/native_tu15_campaign_completion_snapshot_weapons.hpp"\n',
        bridge='halo2::native_campaign_completion_snapshot_weapons_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site) {{ dispatch(v, target, site, false); }})',
        direct=(), dispatched=('1550b0', 'ce340')),
    '191580': dict(
        pin='fb6de7813cca4d7482b57dac9f64bc2b22a564dca382be703828c1b4d7cbc392',
        unit='#include "halo2/source_campaign_completion_tu15.hpp"',
        include='#include "campaign/native_tu15_campaign_completion_commit_next_map.hpp"\n',
        bridge='halo2::native_campaign_completion_commit_next_map_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site, bool tail) {{ dispatch(v, target, site, tail); }})',
        direct=(), dispatched=('33b590',)),
    '191750': dict(
        pin='5622a4de56a85819f5825eba2d7bbab09915c22ba00bf4edd56a689c919c31a9',
        unit='#include "halo2/source_campaign_completion_tu15.hpp"',
        include='#include "campaign/native_tu15_campaign_completion_advance_level.hpp"\n',
        bridge='halo2::native_campaign_completion_advance_level_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site) {{ dispatch(v, target, site, false); }}, [](auto &v) {{ run_154f80(v); }}, [](auto &v) {{ run_155190(v); }}, [](auto &v) {{ run_64fd0(v); }}, [](auto &v) {{ run_191580(v); }}, [](auto &v) {{ run_191fb0(v); }})',
        direct=('154f80', '155190', '191580', '191fb0', '64fd0'), dispatched=('1a5ab0', '1a5c80', '1acde0', '32a4e0', '32a660', '32bbae', '32c075', '33b590', '55640', '9b820')),
    '191fb0': dict(
        pin='02f501ae00df0cdeadd75c5a84907849529766d342de17f75ddd7410f7f28647',
        unit='#include "halo2/source_campaign_completion_tu15.hpp"',
        include='#include "campaign/native_tu15_campaign_completion_return_to_ui.hpp"\n',
        bridge='halo2::native_campaign_completion_return_to_ui_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site) {{ dispatch(v, target, site, false); }}, [](auto &v) {{ run_191580(v); }})',
        direct=('191580',), dispatched=('13abf0', '13b120', '14af00', '32a4e0', '32a660')),
    '192a41': dict(
        pin='3ccdbfe0e7320be64bf718f44191510fe931c96b60ec38731207313fd8e3d3d0',
        unit='#include "halo2/source_campaign_completion_tu15.hpp"',
        include='#include "campaign/native_tu15_campaign_completion_load_profile.hpp"\n',
        bridge='halo2::native_campaign_completion_load_profile_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site) {{ dispatch(v, target, site, false); }})',
        direct=(), dispatched=('19236a',)),
    '192ac1': dict(
        pin='ec2e533a60072595e20311618594eeaa1f883996a7d8d685959db4a85ef2a2ea',
        unit='#include "halo2/source_campaign_completion_tu15.hpp"',
        include='#include "campaign/native_tu15_campaign_completion_save_profile.hpp"\n',
        bridge='halo2::native_campaign_completion_save_profile_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site, bool tail) {{ dispatch(v, target, site, tail); }})',
        direct=(), dispatched=('13b2e0', '192931')),
    '193257': dict(
        pin='19e44b3262cefa30eab04b147a6adc214c0443e4059d0bf1968d3729eef4934b',
        unit='#include "halo2/source_campaign_completion_tu15.hpp"',
        include='#include "campaign/native_tu15_campaign_completion_record_difficulty.hpp"\n',
        bridge='halo2::native_campaign_completion_record_difficulty_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v) {{ run_192a41(v); }}, [](auto &v) {{ run_192ac1(v); }})',
        direct=('192a41', '192ac1'), dispatched=()),
    '32c0a0': dict(
        pin='03bd9e3cd76465fddcc2d76b9604475d5a70b281d08f036bcd68b7b8e9d95fc6',
        unit='#include "halo2/source_campaign_completion_tu15.hpp"',
        include='#include "campaign/native_tu15_crt_strrchr.hpp"\n',
        bridge='halo2::native_crt_strrchr_detail::bridge(s, [](auto &v) {{ {reference}(v); }})',
        direct=(), dispatched=()),
    '16780': dict(
        pin=('4496f6add96780be83a2d1f5d871f4b96230500e9e9359abff51c31ded89a2fb', 'f99b8adac37527aa20327caa739a0ea4935fd4ccd5c5858da815655581e4fea5'),
        unit=('#include "halo2/source_render_object_startup_tu15.hpp"', '#include "halo2/native_weapon_effect_dispatch_tu15.hpp"', '#include "halo2/source_gameplay_fade_phase_tu15.hpp"', '#include "halo2/source_model_render_tu15.hpp"'),
        include='#include "rendering/renderer/native_tu15_render_object_init_category_masks.hpp"\n',
        bridge='halo2::native_render_object_init_category_masks_detail::bridge(s, [](auto &v) {{ {reference}(v); }})',
        direct=(), dispatched=()),
    '2b480': dict(
        pin=('702871728609ad40d5363eb8f9adcbc636e230d308488e458996c630e803faf1', 'c111d162f9ea8aab42fc90e9b16bcf3286ee0a418f75eb6c18aff5ce77fa0e9e'),
        unit=('#include "halo2/source_render_object_startup_tu15.hpp"', '#include "halo2/native_weapon_effect_dispatch_tu15.hpp"'),
        include='#include "rendering/renderer/native_tu15_render_object_init_state.hpp"\n',
        bridge='halo2::native_render_object_init_state_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site) {{ dispatch(v, target, site, false); }})',
        direct=(('166a80', '16780', '3b890', '3d260'), ('16780', '3b890', '3d260')), dispatched=((), ('166a80',))),
    '3b890': dict(
        pin=('80a6f97bbe2b83f3aa0c3a47e365a50e05c68b51896e7ae85596fdbdaa23415e', 'c9f3aff0f0c8dc7e504a397d1387781af893776ea1b0032ab04c40ced866e809', 'cf0d989c8e515eba697b5e487bd3473d1b5ca3b2573e122d2f430d24c97ee806'),
        unit=('#include "halo2/source_render_object_startup_tu15.hpp"', '#include "halo2/native_weapon_effect_dispatch_tu15.hpp"', '#include "halo2/source_gameplay_fade_phase_tu15.hpp"', '#include "halo2/source_model_render_tu15.hpp"'),
        include='#include "rendering/renderer/native_tu15_render_object_alloc_pools.hpp"\n',
        bridge='halo2::native_render_object_alloc_pools_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site) {{ dispatch(v, target, site, false); }})',
        direct=(('33b3ac',), (), ('2dbc2e', '33b3ac')), dispatched=(('2dbc2e',), ('2dbc2e', '33b3ac'), ())),
    '3d260': dict(
        pin=('43ab237e43b7f41228f622cf82b7d3aa6ff7c0be9e91016611b9f78055622f6b', '70251986767f46e7113746090f3ce3c32a2e56b3ef8501fadd55079c75b44f26', '9e8ddcf1655498b406fe96ef6ca6271362e05fe98de42ffd94b5f3689c48710a'),
        unit=('#include "halo2/source_render_object_startup_tu15.hpp"', '#include "halo2/native_weapon_effect_dispatch_tu15.hpp"', '#include "halo2/source_gameplay_fade_phase_tu15.hpp"', '#include "halo2/source_model_render_tu15.hpp"'),
        include='#include "rendering/renderer/native_tu15_render_object_alloc_cluster_table.hpp"\n',
        bridge='halo2::native_render_object_alloc_cluster_table_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site) {{ dispatch(v, target, site, false); }})',
        direct=(('16e450',), (), ('16e450',)), dispatched=((), ('16e450',), ())),
    '43880': dict(
        pin=('a09dd8c56f546133a85daa9c2c169999dfc03b5206f4cb0d891282142e43c88d', '469801ca3a0545c33b96c549c2e56c8365af686e8ee29e619b0527432149166e', '0bfa20bc670a4d2559f0baed608d9a813f12881fd24c33a6eb71f219bb153298', 'cc2bb213a419d1ddd1b83afe7fca54a201b160422527b903a9b29e0611e4ace2'),
        unit=('#include "halo2/source_render_object_startup_tu15.hpp"', '#include "halo2/native_weapon_effect_dispatch_tu15.hpp"', '#include "halo2/source_gameplay_fade_phase_tu15.hpp"'),
        include='#include "rendering/renderer/native_tu15_render_object_alloc_cache_buffers.hpp"\n',
        bridge='halo2::native_render_object_alloc_cache_buffers_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site) {{ dispatch(v, target, site, false); }})',
        direct=(('13fc50', '166a80', '33b3ac'), (), ('13fc50', '166a80', '2dbc2e', '33b3ac'), ('166a80',)), dispatched=(('2dbc2e',), ('13fc50', '166a80', '2dbc2e', '33b3ac'), (), ('13fc50', '2dbc2e', '33b3ac'))),
    '13fc50': dict(
        pin=('479c2645a6ef9e38618ae725ca19eb5e67a0eb3179509503773918e6bf5e4dfd', '6eb8a81117a63f0386f258d557f143f8e080b26d1a323bafa2e50dac61eb2154'),
        unit=('#include "halo2/source_render_object_startup_tu15.hpp"', '#include "halo2/source_gameplay_fade_phase_tu15.hpp"'),
        include='#include "rendering/renderer/native_tu15_render_object_init_lru_cache.hpp"\n',
        bridge='halo2::native_render_object_init_lru_cache_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site) {{ dispatch(v, target, site, false); }})',
        direct=('16e450', '16e600', '32a4e0'), dispatched=()),
    '157e10': dict(
        pin=('e0fc858db81daa1d27c789061c818516f1342e97f4ced32c4a9e3e19c8af9a0c', '59583199537c851f531a74258f269965c846c44202f4068c79263e18429baff7'),
        unit=('#include "halo2/source_render_object_startup_tu15.hpp"', '#include "halo2/native_weapon_effect_dispatch_tu15.hpp"'),
        include='#include "rendering/renderer/native_tu15_render_object_init_visibility_state.hpp"\n',
        bridge='halo2::native_render_object_init_visibility_state_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site) {{ dispatch(v, target, site, false); }})',
        direct=(('166a80',), ()), dispatched=((), ('166a80',))),
    '171e10': dict(
        pin='974fee3e8ec3111da557d646eedb0bef2595e937d14bb78dfa25410abf41fcf1',
        unit='#include "halo2/source_render_object_startup_tu15.hpp"',
        include='#include "rendering/renderer/native_tu15_render_object_init_lights_globals.hpp"\n',
        bridge='halo2::native_render_object_init_lights_globals_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site) {{ dispatch(v, target, site, false); }})',
        direct=('166a80',), dispatched=()),
    '176c80': dict(
        pin=('db03626e84ad50da41a60fc35fedb942532c4ab1f9c19f4c85ded5d0778059dc', '4300150efb155a0a11fa3510a37729f6f9b60c0da943cc457a003b854a162dec'),
        unit=('#include "halo2/source_render_object_startup_tu15.hpp"', '#include "halo2/source_gameplay_fade_phase_tu15.hpp"'),
        include='#include "rendering/renderer/native_tu15_render_object_alloc_effect_tables.hpp"\n',
        bridge='halo2::native_render_object_alloc_effect_tables_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site) {{ dispatch(v, target, site, false); }})',
        direct=('16e450',), dispatched=()),
    '1789f0': dict(
        pin=('1b4da62e1d49481e2e5a53052e2e6d79649a35d5f3d76b190dfbdd2be8b9bc96', 'd9945cae857f13be3a12b26c0e2d6eb8cc972ae0d81aaa305d229d6422da5ff9'),
        unit=('#include "halo2/source_render_object_startup_tu15.hpp"', '#include "halo2/source_gameplay_fade_phase_tu15.hpp"'),
        include='#include "rendering/renderer/native_tu15_render_object_alloc_particle_tables.hpp"\n',
        bridge='halo2::native_render_object_alloc_particle_tables_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site) {{ dispatch(v, target, site, false); }}, [](auto &v) {{ run_176c80(v); }})',
        direct=('16e450', '176c80'), dispatched=()),
    '17e640': dict(
        pin=('f8e590807e6b27a93ebe909bc09263a67f41f6d9552d48d84c07d0a0a26de181', 'ba2e874778ae07f2e7524fc5e11ddf6e1d0f66f5bb5d124ca804f5891c06b1ef'),
        unit=('#include "halo2/source_render_object_startup_tu15.hpp"', '#include "halo2/source_gameplay_fade_phase_tu15.hpp"'),
        include='#include "rendering/renderer/native_tu15_render_object_alloc_decal_tables.hpp"\n',
        bridge='halo2::native_render_object_alloc_decal_tables_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site) {{ dispatch(v, target, site, false); }})',
        direct=('16e450',), dispatched=()),
    '1800b0': dict(
        pin=('a42c246cddc6d24f42870d05dfa2b748ace151449e8ee60fde233fe1ccef5a70', '0a859359fe5bbb363969d0948123c88ddc6b9c5a6e448bf2d23d697b9ff1575d', 'af90ee9aa087caa729eb4500799073a2842a57c8c4ec4562bc288563b9238d45', '4451f2c3c01ba0bf15786abff919c214e3ca99fac70c0a8a4f46aaa0ea7b406d'),
        unit=('#include "halo2/source_render_object_startup_tu15.hpp"', '#include "halo2/native_weapon_effect_dispatch_tu15.hpp"', '#include "halo2/source_gameplay_fade_phase_tu15.hpp"'),
        include='#include "rendering/renderer/native_tu15_render_object_alloc_widget_tables.hpp"\n',
        bridge='halo2::native_render_object_alloc_widget_tables_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site) {{ dispatch(v, target, site, false); }})',
        direct=(('166a80', '16e450', '43880'), ('43880',), ('166a80', '16e450', '43880'), ('166a80', '43880')), dispatched=((), ('166a80', '16e450'), (), ('16e450',))),
    '186cb0': dict(
        pin=('74380cb59ae95a2eacaef0365e55f898405019fe19c0b5bd0944456a355301b7', '0923d07248634b08f65c30375fcd683babeaee6d4df99c40b540ebf14d059440', '90f4bc7f33ed43e6244871814531927efd3b1d0b5e24b880ca2b9ea9b3a320c3'),
        unit=('#include "halo2/source_render_object_startup_tu15.hpp"', '#include "halo2/native_weapon_effect_dispatch_tu15.hpp"', '#include "halo2/source_gameplay_fade_phase_tu15.hpp"'),
        include='#include "rendering/renderer/native_tu15_render_object_init_frame_globals.hpp"\n',
        bridge='halo2::native_render_object_init_frame_globals_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site) {{ dispatch(v, target, site, false); }})',
        direct=(('166a80',), (), ('166a80',)), dispatched=((), ('166a80',), ())),
    '228260': dict(
        pin='6f22e97ae2e93c015ef3412ade87330b57582cb1a654739f329ca4c3b88c5512',
        unit='#include "halo2/source_render_object_startup_tu15.hpp"',
        include='#include "rendering/renderer/native_tu15_render_object_init_weather_globals.hpp"\n',
        bridge='halo2::native_render_object_init_weather_globals_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site) {{ dispatch(v, target, site, false); }})',
        direct=('166a80',), dispatched=()),
    '31d400': dict(
        pin='0bc09fc0e41d64adc8f01787f53e3386c26309dd63edfb4a17df70e5a2a34267',
        unit=('#include "halo2/source_render_object_startup_tu15.hpp"', '#include "halo2/source_final_startup_storage_tu15.hpp"', '#include "halo2/source_ui_script_startup_tu15.hpp"'),
        include='#include "rendering/renderer/native_tu15_render_object_noop_callback.hpp"\n',
        bridge='halo2::native_render_object_noop_callback_detail::bridge(s, [](auto &v) {{ {reference}(v); }})',
        direct=(), dispatched=()),
    'be130': dict(
        pin='7e29448e826e8d398569d483a1b37506bf216d6985db74e67b27d3d35804553e',
        unit='#include "halo2/source_workshop_script_builtins_tu15.hpp"',
        include='#include "campaign/scripting/native_tu15_workshop_script_object_set_flag_20.hpp"\n',
        bridge='halo2::native_workshop_script_object_set_flag_20_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site) {{ dispatch(v, target, site, false); }})',
        direct=(), dispatched=('baba0',)),
    '11db00': dict(
        pin='8aad5f07a0b87ba403ec1c52a6fedb8206dadce8fcda1d74f8b5ae544cd4b1d3',
        unit='#include "halo2/source_workshop_script_builtins_tu15.hpp"',
        include='#include "campaign/scripting/native_tu15_workshop_script_unit_set_flag_12.hpp"\n',
        bridge='halo2::native_workshop_script_unit_set_flag_12_detail::bridge(s, [](auto &v) {{ {reference}(v); }})',
        direct=(), dispatched=()),
    '128a20': dict(
        pin='0bf6ef697d4120bf980039a4c703962245d3a18df40843db3ccc9b16ff864074',
        unit='#include "halo2/source_workshop_script_builtins_tu15.hpp"',
        include='#include "campaign/scripting/native_tu15_workshop_script_sound_scenery_apply.hpp"\n',
        bridge='halo2::native_workshop_script_sound_scenery_apply_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site) {{ dispatch(v, target, site, false); }})',
        direct=(), dispatched=('21f260',)),
    '18d1d0': dict(
        pin='9aa28d0f8043744e85a9533fd35da43afe26fb1398f32b9827c6594cb42c7d86',
        unit='#include "halo2/source_workshop_script_builtins_tu15.hpp"',
        include='#include "campaign/scripting/native_tu15_workshop_script_sound_group_apply.hpp"\n',
        bridge='halo2::native_workshop_script_sound_group_apply_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v) {{ run_128a20(v); }})',
        direct=('128a20',), dispatched=()),
    '20d070': dict(
        pin=('83b7dd5ecad80db79dcfd4611082f5f418a257ffedfc2e33d04a78d828b1ebc2', '7bd1b2e522d764510357993e6faaabdc9167d90b319be780236c7118ae11e1fb'),
        unit=('#include "halo2/source_workshop_script_builtins_tu15.hpp"', '#include "halo2/source_campaign_runtime_tu15.hpp"'),
        include='#include "campaign/scripting/native_tu15_workshop_script_ai_squad_iter_init.hpp"\n',
        bridge='halo2::native_workshop_script_ai_squad_iter_init_detail::bridge(s, [](auto &v) {{ {reference}(v); }})',
        direct=(), dispatched=()),
    '20d0d0': dict(
        pin=('2a29c4ad0f6a343a15d5726c491db8feecd39855357415e510b4f5d0e6eb6345', 'c166d9982ef666dbae085adc979f5cd409f9d34e21e10fb1645db8d379e33085'),
        unit=('#include "halo2/source_workshop_script_builtins_tu15.hpp"', '#include "halo2/source_campaign_runtime_tu15.hpp"'),
        include='#include "campaign/scripting/native_tu15_workshop_script_ai_squad_iter_next.hpp"\n',
        bridge='halo2::native_workshop_script_ai_squad_iter_next_detail::bridge(s, [](auto &v) {{ {reference}(v); }})',
        direct=(), dispatched=()),
    '27ca60': dict(
        pin='0e8e6e23532f1eba4ff662e74e2beadcf0d3457627da638831424dd5f39226b5',
        unit='#include "halo2/source_workshop_script_builtins_tu15.hpp"',
        include='#include "campaign/scripting/native_tu15_workshop_script_ai_ref_iter_init.hpp"\n',
        bridge='halo2::native_workshop_script_ai_ref_iter_init_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v) {{ run_20d070(v); }})',
        direct=('20d070',), dispatched=()),
    '27f760': dict(
        pin='ee77a1edaf4ed5cc9c929a3a757d15780d3b6437bd4743dafe238cea2864bd78',
        unit='#include "halo2/source_workshop_script_builtins_tu15.hpp"',
        include='#include "campaign/scripting/native_tu15_workshop_script_ai_set_blind_flag.hpp"\n',
        bridge='halo2::native_workshop_script_ai_set_blind_flag_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v) {{ run_27ca60(v); }}, [](auto &v) {{ run_20d0d0(v); }})',
        direct=('20d0d0', '27ca60'), dispatched=()),
    '2abca0': dict(
        pin='342218e49b72e623349d80f0f1d45b899d3b5d8355ba98d6ecc0bd19253bf588',
        unit='#include "halo2/source_workshop_script_builtins_tu15.hpp"',
        include='#include "campaign/scripting/native_tu15_workshop_script_eval_object_set_flag_40.hpp"\n',
        bridge='halo2::native_workshop_script_eval_object_set_flag_40_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site) {{ dispatch(v, target, site, false); }})',
        direct=(), dispatched=('211da0', '212010')),
    '2abea0': dict(
        pin='170c1e2b3d0c995261429c5852bf4084656c7cdc5664f0bfa038a8f837b12ca7',
        unit='#include "halo2/source_workshop_script_builtins_tu15.hpp"',
        include='#include "campaign/scripting/native_tu15_workshop_script_eval_object_set_flag_20.hpp"\n',
        bridge='halo2::native_workshop_script_eval_object_set_flag_20_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site) {{ dispatch(v, target, site, false); }}, [](auto &v) {{ run_be130(v); }})',
        direct=('be130',), dispatched=('211da0', '212010')),
    '2accf0': dict(
        pin='31eaf59b50e600ffc6366322cb62182af501ca9623e38eeb36564b4c61de3945',
        unit='#include "halo2/source_workshop_script_builtins_tu15.hpp"',
        include='#include "campaign/scripting/native_tu15_workshop_script_eval_unit_custom_anim.hpp"\n',
        bridge='halo2::native_workshop_script_eval_unit_custom_anim_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site) {{ dispatch(v, target, site, false); }})',
        direct=(), dispatched=('10f710', '211da0', '212010')),
    '2ad6e0': dict(
        pin='36f2489706b1a934f29c1b44dcf38147e31d4e20fc4cda5f92209e3375f644ae',
        unit='#include "halo2/source_workshop_script_builtins_tu15.hpp"',
        include='#include "campaign/scripting/native_tu15_workshop_script_eval_unit_set_flag_12.hpp"\n',
        bridge='halo2::native_workshop_script_eval_unit_set_flag_12_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site) {{ dispatch(v, target, site, false); }}, [](auto &v) {{ run_11db00(v); }})',
        direct=('11db00',), dispatched=('211da0', '212010')),
    '2af4c0': dict(
        pin='44a9dce7dc5fea432dcc2c4d40bd0fc3cf38588ce14b63ad47aa5df703ae3e84',
        unit='#include "halo2/source_workshop_script_builtins_tu15.hpp"',
        include='#include "campaign/scripting/native_tu15_workshop_script_eval_ai_set_blind.hpp"\n',
        bridge='halo2::native_workshop_script_eval_ai_set_blind_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site) {{ dispatch(v, target, site, false); }}, [](auto &v) {{ run_27f760(v); }})',
        direct=('27f760',), dispatched=('211da0', '212010')),
    '2b3e10': dict(
        pin='e8b84044fd354d4bba7ca66688dc0bf1e6226ebf30ce256f09dcf61b43b06b04',
        unit='#include "halo2/source_workshop_script_builtins_tu15.hpp"',
        include='#include "campaign/scripting/native_tu15_workshop_script_eval_sound_group.hpp"\n',
        bridge='halo2::native_workshop_script_eval_sound_group_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site) {{ dispatch(v, target, site, false); }}, [](auto &v) {{ run_18d1d0(v); }})',
        direct=('18d1d0',), dispatched=('211da0', '212010')),
    '2b63c0': dict(
        pin='11a9302b97990cdad25e2d0f3b166c5a99b5fa10eb761a80454de39b9abd7c3a',
        unit='#include "halo2/source_workshop_script_builtins_tu15.hpp"',
        include='#include "campaign/scripting/native_tu15_workshop_script_eval_set_render_param_04.hpp"\n',
        bridge='halo2::native_workshop_script_eval_set_render_param_04_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site) {{ dispatch(v, target, site, false); }})',
        direct=(), dispatched=('211da0', '212010')),
    '2b64b0': dict(
        pin='f1eeb03d6fdb8b1e1f57356ecae8c610a6e7c34adf1f70fcb83f32d86df824cc',
        unit='#include "halo2/source_workshop_script_builtins_tu15.hpp"',
        include='#include "campaign/scripting/native_tu15_workshop_script_eval_set_render_param_10.hpp"\n',
        bridge='halo2::native_workshop_script_eval_set_render_param_10_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site) {{ dispatch(v, target, site, false); }})',
        direct=(), dispatched=('211da0', '212010')),
    '2b6550': dict(
        pin='446351748dc4113a5ffeeb8d8ee1a313cd0e420cf17c0dc483713e33342836e2',
        unit='#include "halo2/source_workshop_script_builtins_tu15.hpp"',
        include='#include "campaign/scripting/native_tu15_workshop_script_eval_set_render_param_18.hpp"\n',
        bridge='halo2::native_workshop_script_eval_set_render_param_18_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site) {{ dispatch(v, target, site, false); }})',
        direct=(), dispatched=('211da0', '212010')),
    '38851e': dict(
        pin='d2290bbc3c19098847dc12acf583ac6b136fd8c473eef1f011ba8fb83e44be16',
        unit='#include "halo2/source_sound_ac97_output_tu15.hpp"',
        include='#include "audio/native_tu15_sound_ac97_write_dsp_memory.hpp"\n',
        bridge='halo2::native_sound_ac97_write_dsp_memory_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site) {{ dispatch(v, target, site, false); }})',
        direct=(), dispatched=('38de07',)),
    '38a687': dict(
        pin='68cce9094e1553950e6467161d88a4cfd8bfe92ad482f0d640d8bd332c15e080',
        unit='#include "halo2/source_sound_ac97_output_tu15.hpp"',
        include='#include "audio/native_tu15_sound_ac97_alloc_scratch_block.hpp"\n',
        bridge='halo2::native_sound_ac97_alloc_scratch_block_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site) {{ dispatch(v, target, site, false); }})',
        direct=(), dispatched=('383d70', '383d92', '38a313')),
    '38e2e0': dict(
        pin='edb3da083472560b7b0c0e38510d2285191e4528e98bfe0d9b192bea477bfa4e',
        unit='#include "halo2/source_sound_ac97_output_tu15.hpp"',
        include='#include "audio/native_tu15_sound_ac97_init_dsp_engine.hpp"\n',
        bridge='halo2::native_sound_ac97_init_dsp_engine_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site) {{ dispatch(v, target, site, false); }}, [](auto &v) {{ run_38f5e2(v); }}, [](auto &v) {{ run_38f6f4(v); }}, [](auto &v) {{ run_38f66a(v); }}, [](auto &v) {{ run_38f692(v); }}, [](auto &v) {{ run_38851e(v); }}, [](auto &v) {{ run_38f5ef(v); }})',
        direct=('38851e', '38f5e2', '38f5ef', '38f66a', '38f692', '38f6f4'), dispatched=('387a32',)),
    '38ecff': dict(
        pin='87e61f2ce11ba1af5dbf745d355eec0db30c6de1b8c9fe3935629b3fdd735a53',
        unit='#include "halo2/source_sound_ac97_output_tu15.hpp"',
        include='#include "audio/native_tu15_sound_ac97_wait_codec_ready.hpp"\n',
        bridge='halo2::native_sound_ac97_wait_codec_ready_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site) {{ dispatch(v, target, site, false); }})',
        direct=(), dispatched=()),
    '38ed2c': dict(
        pin='47d569abdd57e98b45f4d376840c06505785566055e0e93d8d1471a208e5e412',
        unit='#include "halo2/source_sound_ac97_output_tu15.hpp"',
        include='#include "audio/native_tu15_sound_ac97_cold_reset_codec.hpp"\n',
        bridge='halo2::native_sound_ac97_cold_reset_codec_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site) {{ dispatch(v, target, site, false); }})',
        direct=(), dispatched=()),
    '38edf4': dict(
        pin='65903b653c8f12f6b9d61b9d20e5d69e28426b8d939bb16e74ebfda9768008e7',
        unit='#include "halo2/source_sound_ac97_output_tu15.hpp"',
        include='#include "audio/native_tu15_sound_ac97_set_channel_indices.hpp"\n',
        bridge='halo2::native_sound_ac97_set_channel_indices_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site) {{ dispatch(v, target, site, false); }})',
        direct=(), dispatched=('383d70', '383d92')),
    '38ee84': dict(
        pin='e09b5773286dc4f5cf67dfffca22fad3e553aed720753164ff4786ca76c4c2db',
        unit='#include "halo2/source_sound_ac97_output_tu15.hpp"',
        include='#include "audio/native_tu15_sound_ac97_set_channel_mode.hpp"\n',
        bridge='halo2::native_sound_ac97_set_channel_mode_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site) {{ dispatch(v, target, site, false); }})',
        direct=(), dispatched=('383d70', '383d92')),
    '38eeb5': dict(
        pin='dda6ad9829343bf6fbfabaa84edc3c0a4f7bc2a602663e599e6b6aaec5058fb6',
        unit='#include "halo2/source_sound_ac97_output_tu15.hpp"',
        include='#include "audio/native_tu15_sound_ac97_adjust_channel_buffer_length.hpp"\n',
        bridge='halo2::native_sound_ac97_adjust_channel_buffer_length_detail::bridge(s, [](auto &v) {{ {reference}(v); }})',
        direct=(), dispatched=()),
    '38eef1': dict(
        pin='94f565f1c085919f7252ab9529376dfc9d6376afef2bca304375126da8140125',
        unit='#include "halo2/source_sound_ac97_output_tu15.hpp"',
        include='#include "audio/native_tu15_sound_ac97_create_channel.hpp"\n',
        bridge='halo2::native_sound_ac97_create_channel_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site) {{ dispatch(v, target, site, false); }})',
        direct=(), dispatched=('383d70', '383d92', '387a32')),
    '38ef59': dict(
        pin='7524f4c1d901e4c59ff8b4cc8b8d371c6cbf5226d483a18f29efcfb7476a6187',
        unit='#include "halo2/source_sound_ac97_output_tu15.hpp"',
        include='#include "audio/native_tu15_sound_ac97_queue_buffer_packet.hpp"\n',
        bridge='halo2::native_sound_ac97_queue_buffer_packet_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site) {{ dispatch(v, target, site, false); }}, [](auto &v) {{ run_38edf4(v); }})',
        direct=('38edf4',), dispatched=('383d70', '383d92')),
    '38efea': dict(
        pin='d1544b1ef27ba58745e5eaca51ae24e9de76e9c0c41757a603b89099b5d16a8a',
        unit='#include "halo2/source_sound_ac97_output_tu15.hpp"',
        include='#include "audio/native_tu15_sound_ac97_reset_channel_dma.hpp"\n',
        bridge='halo2::native_sound_ac97_reset_channel_dma_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site) {{ dispatch(v, target, site, false); }}, [](auto &v) {{ run_38edf4(v); }})',
        direct=('38edf4',), dispatched=('383d70', '383d92')),
    '38f0aa': dict(
        pin='5527ef6e5e4d0486debf3e14716a55488902dedd26edf94c99fe7f49750dde1a',
        unit='#include "halo2/source_sound_ac97_output_tu15.hpp"',
        include='#include "audio/native_tu15_sound_ac97_start_channel_dma.hpp"\n',
        bridge='halo2::native_sound_ac97_start_channel_dma_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site) {{ dispatch(v, target, site, false); }}, [](auto &v) {{ run_38efea(v); }}, [](auto &v) {{ run_38eeb5(v); }})',
        direct=('38eeb5', '38efea'), dispatched=('383d70', '383d92')),
    '38f104': dict(
        pin='e4c5dbe37cdcca9a001ae66ef47660a19027ddd69710b6e5cdde7d16d790ee06',
        unit='#include "halo2/source_sound_ac97_output_tu15.hpp"',
        include='#include "audio/native_tu15_sound_ac97_init_channel.hpp"\n',
        bridge='halo2::native_sound_ac97_init_channel_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site) {{ dispatch(v, target, site, false); }}, [](auto &v) {{ run_38efea(v); }})',
        direct=('38efea',), dispatched=('383d70', '383d92', '3879cb')),
    '38f5e2': dict(
        pin='28a72d56813fe4b68a74105f2ce8df3b740a6810d07a7b3c3862e0e45f87e860',
        unit='#include "halo2/source_sound_ac97_output_tu15.hpp"',
        include='#include "audio/native_tu15_sound_ac97_init_dsp_manager.hpp"\n',
        bridge='halo2::native_sound_ac97_init_dsp_manager_detail::bridge(s, [](auto &v) {{ {reference}(v); }})',
        direct=(), dispatched=()),
    '38f5ef': dict(
        pin='bca1c64c7f7e006d52f9cd29daaec689abfb9045f87378f128f7946d771743a8',
        unit='#include "halo2/source_sound_ac97_output_tu15.hpp"',
        include='#include "audio/native_tu15_sound_ac97_get_dsp_state.hpp"\n',
        bridge='halo2::native_sound_ac97_get_dsp_state_detail::bridge(s, [](auto &v) {{ {reference}(v); }})',
        direct=(), dispatched=()),
    '38f66a': dict(
        pin='1901e2e8d21474e7c9073f980787fb0aa52d88784a748ab58432918644d98f08',
        unit='#include "halo2/source_sound_ac97_output_tu15.hpp"',
        include='#include "audio/native_tu15_sound_ac97_set_dsp_mix_buffer.hpp"\n',
        bridge='halo2::native_sound_ac97_set_dsp_mix_buffer_detail::bridge(s, [](auto &v) {{ {reference}(v); }})',
        direct=(), dispatched=()),
    '38f692': dict(
        pin='9368d541776460c8b4c41b07b10d3034e2f97a793967d0d92c7c65033f751f5d',
        unit='#include "halo2/source_sound_ac97_output_tu15.hpp"',
        include='#include "audio/native_tu15_sound_ac97_set_dsp_scratch_buffer.hpp"\n',
        bridge='halo2::native_sound_ac97_set_dsp_scratch_buffer_detail::bridge(s, [](auto &v) {{ {reference}(v); }})',
        direct=(), dispatched=()),
    '38f6f4': dict(
        pin='b8565dba3fe54bbfd8f16a1e15d0e811246a9da04e2c2c936705ff8574bc5050',
        unit='#include "halo2/source_sound_ac97_output_tu15.hpp"',
        include='#include "audio/native_tu15_sound_ac97_load_dsp_image.hpp"\n',
        bridge='halo2::native_sound_ac97_load_dsp_image_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site) {{ dispatch(v, target, site, false); }})',
        direct=(), dispatched=('387a32', '38dd0c', '38dd54', '38de59', '38f544', '38f5f3')),

    # Round 28: texture_camera_producer (14), final_startup_storage (17+10), sound_dsp_image (19), ctf_activation (20)
    '13c00': {'pin': 'aee1cc0930765821c71781067c20c68c6bdaf50fe177dc998d0cfd6c17f94d2c', 'unit': '#include "halo2/source_texture_camera_producer_tu15.hpp"', 'include': '#include "rendering/world/native_tu15_texture_camera_pop_frame.hpp"\n', 'bridge': 'halo2::native_texture_camera_pop_frame_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site, bool tail) {{ dispatch(v, target, site, tail); }})', 'direct': (), 'dispatched': ('132b0', '4040a0')},
    '255c0': {'pin': '12f6c7f5ad527a63e242ab46c02371991523e57197b932c38fd12e8675a3d1d4', 'unit': '#include "halo2/source_texture_camera_producer_tu15.hpp"', 'include': '#include "rendering/world/native_tu15_texture_camera_reset_state.hpp"\n', 'bridge': 'halo2::native_texture_camera_reset_state_detail::bridge(s, [](auto &v) {{ {reference}(v); }})', 'direct': (), 'dispatched': ()},
    '255e0': {'pin': 'e16dee1b9ecea2216c81008c2e76173693a38ca7e45f53388cccdeb6586ebc43', 'unit': '#include "halo2/source_texture_camera_producer_tu15.hpp"', 'include': '#include "rendering/world/native_tu15_texture_camera_set_object.hpp"\n', 'bridge': 'halo2::native_texture_camera_set_object_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site, bool tail) {{ dispatch(v, target, site, tail); }})', 'direct': (), 'dispatched': ('32a4e0',)},
    '256d0': {'pin': 'a4d9ab84112f78e6525877638aa44a62d3265c7925ac68969f68cf4a8bbca48b', 'unit': '#include "halo2/source_texture_camera_producer_tu15.hpp"', 'include': '#include "rendering/world/native_tu15_texture_camera_resolve_marker.hpp"\n', 'bridge': 'halo2::native_texture_camera_resolve_marker_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v) {{ run_255c0(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site, bool tail) {{ dispatch(v, target, site, tail); }})', 'direct': ('255c0',), 'dispatched': ('bac30', 'bad60', 'bcdf0')},
    '25800': {'pin': '63d46786afe2da8735b1862d34ff5acbe8273cff713d587aa51927d04863db4e', 'unit': '#include "halo2/source_texture_camera_producer_tu15.hpp"', 'include': '#include "rendering/world/native_tu15_texture_camera_render_view.hpp"\n', 'bridge': 'halo2::native_texture_camera_render_view_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v) {{ run_256d0(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site, bool tail) {{ dispatch(v, target, site, tail); }})', 'direct': ('256d0',), 'dispatched': ('352d0',)},
    '2b770': {'pin': '13ddcae59e1535035f7fbf4d0357eeec88cc4263c7fdf5750fea9682c83a453c', 'unit': '#include "halo2/source_texture_camera_producer_tu15.hpp"', 'include': '#include "rendering/world/native_tu15_texture_camera_submit_window.hpp"\n', 'bridge': 'halo2::native_texture_camera_submit_window_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v) {{ run_2b9f0(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site, bool tail) {{ dispatch(v, target, site, tail); }})', 'direct': ('2b9f0',), 'dispatched': ('1310f0', '14de90', '156e40')},
    '3ea50': {'pin': '3d027d3f7c1d34e9699b46859534658998bbd6ac7197d3030545f6e5d7e5ae5c', 'unit': '#include "halo2/source_texture_camera_producer_tu15.hpp"', 'include': '#include "rendering/world/native_tu15_texture_camera_bind_water_geometry.hpp"\n', 'bridge': 'halo2::native_texture_camera_bind_water_geometry_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site, bool tail) {{ dispatch(v, target, site, tail); }})', 'direct': (), 'dispatched': ('1707a0', '170820', '32a660')},
    '14aa8c': {'pin': '51a3485da87a9b7fc040826470a2c4e2b01fed8b4563020d4dabff1f1125dcf5', 'unit': '#include "halo2/source_texture_camera_producer_tu15.hpp"', 'include': '#include "rendering/world/native_tu15_texture_camera_active_screen_id.hpp"\n', 'bridge': 'halo2::native_texture_camera_active_screen_id_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v) {{ run_23590b(v); }})', 'direct': ('23590b',), 'dispatched': ()},
    '14cd61': {'pin': 'e0bae952204c5e72c13e65472f3a3243c1db1a97bd3f3242d197f60cf0bc63ed', 'unit': '#include "halo2/source_texture_camera_producer_tu15.hpp"', 'include': '#include "rendering/world/native_tu15_texture_camera_screen_blocks_viewport.hpp"\n', 'bridge': 'halo2::native_texture_camera_screen_blocks_viewport_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v) {{ run_14aa8c(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site, bool tail) {{ dispatch(v, target, site, tail); }})', 'direct': ('14aa8c',), 'dispatched': ('13b2e0',)},
    '14cd8d': {'pin': '738899697f4f02ba0ed55c7aed99db989256e60d72031f34571059059ad055d6', 'unit': '#include "halo2/source_texture_camera_producer_tu15.hpp"', 'include': '#include "rendering/world/native_tu15_texture_camera_viewport_override_ready.hpp"\n', 'bridge': 'halo2::native_texture_camera_viewport_override_ready_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v) {{ run_14cd61(v); }})', 'direct': ('14cd61',), 'dispatched': ()},
    '229a90': {'pin': '5b35d9f11a3f5066767c7002e94c5cc56a0e451d2c9ac28944dd518dfeab54bb', 'unit': '#include "halo2/source_texture_camera_producer_tu15.hpp"', 'include': '#include "rendering/world/native_tu15_texture_camera_build_render_camera.hpp"\n', 'bridge': 'halo2::native_texture_camera_build_render_camera_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v) {{ run_14cd8d(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site, bool tail) {{ dispatch(v, target, site, tail); }})', 'direct': ('14cd8d',), 'dispatched': ('3f440',)},
    '23590b': {'pin': '49e92fa5b26b3e0c9eb5d1111969a2cfe085b157855e41b9925509d65ba822d7', 'unit': '#include "halo2/source_texture_camera_producer_tu15.hpp"', 'include': '#include "rendering/world/native_tu15_texture_camera_find_top_screen.hpp"\n', 'bridge': 'halo2::native_texture_camera_find_top_screen_detail::bridge(s, [](auto &v) {{ {reference}(v); }})', 'direct': (), 'dispatched': ()},
    '2acc20': {'pin': '419abc5471dd34833751588ee6f471c72976796ce88d81d9f8237f32efa093c5', 'unit': '#include "halo2/source_texture_camera_producer_tu15.hpp"', 'include': '#include "rendering/world/native_tu15_texture_camera_script_attach.hpp"\n', 'bridge': 'halo2::native_texture_camera_script_attach_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v) {{ run_255e0(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site, bool tail) {{ dispatch(v, target, site, tail); }})', 'direct': ('255e0',), 'dispatched': ('211da0', '212010')},
    '2acc70': {'pin': 'cba71e19e83c49b367fdf62c9cc4218288807dbede75c9b80149c1b270bc63db', 'unit': '#include "halo2/source_texture_camera_producer_tu15.hpp"', 'include': '#include "rendering/world/native_tu15_texture_camera_script_detach.hpp"\n', 'bridge': 'halo2::native_texture_camera_script_detach_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site, bool tail) {{ dispatch(v, target, site, tail); }})', 'direct': (), 'dispatched': ('211da0',)},
    '137870': {'pin': ('e2b689ba4acd663bbc23ac6672defa9ae87297f4bce69db0b9f27895d6da5c6e', 'c971eb4a9951ed2876e7d3c56606691b7c18393e8963d470d0ffbbc7b188f627'), 'unit': ('#include "halo2/source_final_startup_storage_tu15.hpp"', '#include "halo2/source_campaign_environment_tu15.hpp"'), 'include': '#include "platform/native_tu15_final_startup_alloc_weather.hpp"\n', 'bridge': ('halo2::native_final_startup_alloc_weather_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site) {{ if (target == 0x166a80u) {{ run_166a80(v); return; }} dispatch(v, target, site, false); }})', 'halo2::native_final_startup_alloc_weather_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site) {{ dispatch(v, target, site, false); }})'), 'direct': (('166a80',), ()), 'dispatched': ((), ('166a80',))},
    '149630': {'pin': '9f319b46ec1f6b11b164d6fa633bea160a521aa4a6d3c0bd2e9e3167dc247c66', 'unit': '#include "halo2/source_final_startup_storage_tu15.hpp"', 'include': '#include "platform/native_tu15_final_startup_alloc_pool_memory.hpp"\n', 'bridge': 'halo2::native_final_startup_alloc_pool_memory_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site) {{ if (target == 0x33b3acu) {{ run_33b3ac(v); return; }} dispatch(v, target, site, false); }})', 'direct': ('33b3ac',), 'dispatched': ('2dbc2e',)},
    '149680': {'pin': 'acd6a3c9642ae8247caec02d35d7125fc29851324a5ab5b9a922789d4fa64ec7', 'unit': ('#include "halo2/source_final_startup_storage_tu15.hpp"', '#include "halo2/native_campaign_ai_movement_resume_tu15.hpp"'), 'include': '#include "platform/native_tu15_final_startup_init_pool_allocator.hpp"\n', 'bridge': 'halo2::native_final_startup_init_pool_allocator_detail::bridge(s, [](auto &v) {{ {reference}(v); }})', 'direct': (), 'dispatched': ()},
    '1cb130': {'pin': '4f15d48c45bd35cefb638f094426a72765c5fb25f9052c9719c599e316608b78', 'unit': '#include "halo2/source_final_startup_storage_tu15.hpp"', 'include': '#include "platform/native_tu15_final_startup_init_core_storage.hpp"\n', 'bridge': 'halo2::native_final_startup_init_core_storage_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site) {{ if (target == 0x149630u) {{ run_149630(v); return; }} if (target == 0x149680u) {{ run_149680(v); return; }} if (target == 0x166a80u) {{ run_166a80(v); return; }} if (target == 0x1d6ee0u) {{ run_1d6ee0(v); return; }} if (target == 0x1f5ea0u) {{ run_1f5ea0(v); return; }} if (target == 0x22cdc0u) {{ run_22cdc0(v); return; }} dispatch(v, target, site, false); }})', 'direct': ('149630', '149680', '166a80', '1d6ee0', '1f5ea0', '22cdc0'), 'dispatched': ()},
    '1cfa40': {'pin': ('3d9677dadf1058e4f72f821d0bcdfef1ae411a10ec0c999664ccac97dc2ff4e8', '0fcbd38bfeaa157a9d701dfa7678a8346f49811ca6c4c788e57400cc2a2d11b0'), 'unit': ('#include "halo2/source_final_startup_storage_tu15.hpp"', '#include "halo2/source_weapon_animation_query_symbols_tu15.hpp"'), 'include': '#include "platform/native_tu15_final_startup_init_ai_storage.hpp"\n', 'bridge': ('halo2::native_final_startup_init_ai_storage_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site) {{ if (target == 0x166a80u) {{ run_166a80(v); return; }} if (target == 0x16e450u) {{ run_16e450(v); return; }} if (target == 0x1af970u) {{ run_1af970(v); return; }} if (target == 0x1d0250u) {{ run_1d0250(v); return; }} if (target == 0x1e7d90u) {{ run_1e7d90(v); return; }} if (target == 0x208bf0u) {{ run_208bf0(v); return; }} if (target == 0x213c00u) {{ run_213c00(v); return; }} if (target == 0x261a10u) {{ run_261a10(v); return; }} if (target == 0x265e80u) {{ run_265e80(v); return; }} if (target == 0x297640u) {{ run_297640(v); return; }} if (target == 0x29be40u) {{ run_29be40(v); return; }} dispatch(v, target, site, false); }})', 'halo2::native_final_startup_init_ai_storage_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site) {{ if (target == 0x1af970u) {{ run_1af970(v); return; }} if (target == 0x208bf0u) {{ run_208bf0(v); return; }} if (target == 0x213c00u) {{ run_213c00(v); return; }} if (target == 0x261a10u) {{ run_261a10(v); return; }} if (target == 0x265e80u) {{ run_265e80(v); return; }} if (target == 0x297640u) {{ run_297640(v); return; }} if (target == 0x29be40u) {{ run_29be40(v); return; }} dispatch(v, target, site, false); }})'), 'direct': (('166a80', '16e450', '1af970', '1d0250', '1e7d90', '208bf0', '213c00', '261a10', '265e80', '297640', '29be40'), ('1af970', '208bf0', '213c00', '261a10', '265e80', '297640', '29be40')), 'dispatched': ((), ('166a80', '16e450', '1d0250', '1e7d90'))},
    '1d0250': {'pin': ('3cf7bb9549c9fb2b4563da63ae4fd6af6f5551d4f0b952014d437522bff2b073', '7d3ec7d3bb56c75b6e0482c1b50999eeaa6bc0760846bc5b4a0ee0fc20776aad'), 'unit': ('#include "halo2/source_final_startup_storage_tu15.hpp"', '#include "halo2/source_gameplay_fade_phase_tu15.hpp"'), 'include': '#include "platform/native_tu15_final_startup_reset_ai_globals.hpp"\n', 'bridge': 'halo2::native_final_startup_reset_ai_globals_detail::bridge(s, [](auto &v) {{ {reference}(v); }})', 'direct': (), 'dispatched': ()},
    '1d6ee0': {'pin': 'acbf8c38d746aed3ea8e7e444ec9bcd0aef8df7083a474d283a9b54953ce7b07', 'unit': '#include "halo2/source_final_startup_storage_tu15.hpp"', 'include': '#include "platform/native_tu15_final_startup_init_script_data.hpp"\n', 'bridge': 'halo2::native_final_startup_init_script_data_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site) {{ if (target == 0x16e450u) {{ run_16e450(v); return; }} dispatch(v, target, site, false); }})', 'direct': ('16e450',), 'dispatched': ()},
    '1e7d90': {'pin': ('5c9ad5424616a1cfd9dcbd9adaab71f0d65aa599f6de5370b7b6de7a6ec5b7f7', '45582b4b6d2a066e85167ee387eec93400efa283b221164ee2442f94912f5b27'), 'unit': ('#include "halo2/source_final_startup_storage_tu15.hpp"', '#include "halo2/native_weapon_effect_dispatch_tu15.hpp"'), 'include': '#include "platform/native_tu15_final_startup_init_actor_data.hpp"\n', 'bridge': ('halo2::native_final_startup_init_actor_data_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site) {{ if (target == 0x140c80u) {{ run_140c80(v); return; }} if (target == 0x166a80u) {{ run_166a80(v); return; }} if (target == 0x16e450u) {{ run_16e450(v); return; }} dispatch(v, target, site, false); }})', 'halo2::native_final_startup_init_actor_data_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site) {{ if (target == 0x140c80u) {{ run_140c80(v); return; }} dispatch(v, target, site, false); }})'), 'direct': (('140c80', '166a80', '16e450'), ('140c80',)), 'dispatched': ((), ('166a80', '16e450'))},
    '1f5ea0': {'pin': '3caa0abb7aee9aa1eaf1be648cc4116ceadca7d6d88be3970772ffadc7fd1069', 'unit': '#include "halo2/source_final_startup_storage_tu15.hpp"', 'include': '#include "platform/native_tu15_final_startup_alloc_hud_storage.hpp"\n', 'bridge': 'halo2::native_final_startup_alloc_hud_storage_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site) {{ if (target == 0x166a80u) {{ run_166a80(v); return; }} dispatch(v, target, site, false); }})', 'direct': ('166a80',), 'dispatched': ()},
    '208bf0': {'pin': ('45c4ae830a5f625a7b71aaa6b8ef0c82911f219b35cf9c201b10e0d0bb5f9b04', 'c3ddc776295e904778d5cb917ec2fdc1ca27e72a6654c6ffe1052d9e4cf20033'), 'unit': ('#include "halo2/source_final_startup_storage_tu15.hpp"', '#include "halo2/source_weapon_animation_query_symbols_tu15.hpp"'), 'include': '#include "platform/native_tu15_final_startup_init_squad_data.hpp"\n', 'bridge': ('halo2::native_final_startup_init_squad_data_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site) {{ if (target == 0x16e450u) {{ run_16e450(v); return; }} dispatch(v, target, site, false); }})', 'halo2::native_final_startup_init_squad_data_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site) {{ dispatch(v, target, site, false); }})'), 'direct': (('16e450',), ()), 'dispatched': ((), ('16e450',))},
    '213c00': {'pin': ('8601ad3c493d88c1f4bdc929530b50cdda0ba92f903ae93d38d1e62cf6b702f0', 'aa6c87773ad8e5ee38262b64298295acd19a5fc1393c46a3e10112af5a2427da'), 'unit': ('#include "halo2/source_final_startup_storage_tu15.hpp"', '#include "halo2/source_weapon_animation_query_symbols_tu15.hpp"'), 'include': '#include "platform/native_tu15_final_startup_init_prop_data.hpp"\n', 'bridge': ('halo2::native_final_startup_init_prop_data_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site) {{ if (target == 0x166a80u) {{ run_166a80(v); return; }} if (target == 0x16e450u) {{ run_16e450(v); return; }} dispatch(v, target, site, false); }})', 'halo2::native_final_startup_init_prop_data_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site) {{ dispatch(v, target, site, false); }})'), 'direct': (('166a80', '16e450'), ()), 'dispatched': ((), ('166a80', '16e450'))},
    '22c980': {'pin': '8e8f21d34d43bf34afdfe2670306255d59915125f0b1218db24cef7c93876135', 'unit': '#include "halo2/source_final_startup_storage_tu15.hpp"', 'include': '#include "platform/native_tu15_final_startup_alloc_effects_flag.hpp"\n', 'bridge': 'halo2::native_final_startup_alloc_effects_flag_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site) {{ if (target == 0x166a80u) {{ run_166a80(v); return; }} dispatch(v, target, site, false); }})', 'direct': ('166a80',), 'dispatched': ()},
    '22cdc0': {'pin': 'be3f69fba9bc90adb38370ac076c58da559edc4e0dc78b586a506a57c7986278', 'unit': '#include "halo2/source_final_startup_storage_tu15.hpp"', 'include': '#include "platform/native_tu15_final_startup_init_cinematic_data.hpp"\n', 'bridge': 'halo2::native_final_startup_init_cinematic_data_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site) {{ if (target == 0x16e450u) {{ run_16e450(v); return; }} dispatch(v, target, site, false); }})', 'direct': ('16e450',), 'dispatched': ()},
    '261a10': {'pin': ('a495f8f29f6f8ef5b13745401006940bfaf4f4567e51b8b39031bea65c541614', 'cfc113dadfb61543a824e35fcc9e1104b646474cfc36348fd10231acad567cf9'), 'unit': ('#include "halo2/source_final_startup_storage_tu15.hpp"', '#include "halo2/source_weapon_animation_query_symbols_tu15.hpp"'), 'include': '#include "platform/native_tu15_final_startup_init_clump_data.hpp"\n', 'bridge': ('halo2::native_final_startup_init_clump_data_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site) {{ if (target == 0x16e450u) {{ run_16e450(v); return; }} dispatch(v, target, site, false); }})', 'halo2::native_final_startup_init_clump_data_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site) {{ dispatch(v, target, site, false); }})'), 'direct': (('16e450',), ()), 'dispatched': ((), ('16e450',))},
    '265e80': {'pin': ('a499827522071734019f9a29989faf0141f7df40920d8db3b46d43e8f226e097', 'a9bd02a445a0f68967dc596c992be6eec624dbaaa7645f7c3fd8019881797549'), 'unit': ('#include "halo2/source_final_startup_storage_tu15.hpp"', '#include "halo2/source_weapon_animation_query_symbols_tu15.hpp"'), 'include': '#include "platform/native_tu15_final_startup_init_flocks_data.hpp"\n', 'bridge': ('halo2::native_final_startup_init_flocks_data_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site) {{ if (target == 0x16e450u) {{ run_16e450(v); return; }} dispatch(v, target, site, false); }})', 'halo2::native_final_startup_init_flocks_data_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site) {{ dispatch(v, target, site, false); }})'), 'direct': (('16e450',), ()), 'dispatched': ((), ('16e450',))},
    '297640': {'pin': ('cf856e189904749b9924f60a605dd68849e78625655a695add38941c58d767a2', '2f6e704d7d2d3397c24a6725532784e97405a559f8e55797d13e6862026567a5'), 'unit': ('#include "halo2/source_final_startup_storage_tu15.hpp"', '#include "halo2/source_weapon_animation_query_symbols_tu15.hpp"'), 'include': '#include "platform/native_tu15_final_startup_init_dialogue_data.hpp"\n', 'bridge': ('halo2::native_final_startup_init_dialogue_data_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site) {{ if (target == 0x166a80u) {{ run_166a80(v); return; }} if (target == 0x16e450u) {{ run_16e450(v); return; }} dispatch(v, target, site, false); }})', 'halo2::native_final_startup_init_dialogue_data_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site) {{ dispatch(v, target, site, false); }})'), 'direct': (('166a80', '16e450'), ()), 'dispatched': ((), ('166a80', '16e450'))},
    '29be40': {'pin': 'b45609be440b1a753f2eb09d71d2b4ebf2388789f896763e4dfd67b596f48565', 'unit': '#include "halo2/source_final_startup_storage_tu15.hpp"', 'include': '#include "platform/native_tu15_final_startup_init_ai_direction_tables.hpp"\n', 'bridge': 'halo2::native_final_startup_init_ai_direction_tables_detail::bridge(s, [](auto &v) {{ {reference}(v); }})', 'direct': (), 'dispatched': ()},
    '3879b3': {'pin': '7ab61e22474af939ee6984a31193997efa3e27090920ebe3717b6fd713f94401', 'unit': '#include "halo2/source_sound_dsp_image_tu15.hpp"', 'include': '#include "audio/dsp/native_tu15_sound_dsp_image_free_pool.hpp"\n', 'bridge': 'halo2::native_sound_dsp_image_free_pool_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site, bool tail) {{ dispatch(v, target, site, tail); }})', 'direct': (), 'dispatched': ()},
    '388275': {'pin': '1f855a3d5880dc374082f5ce467f6d69a91549d8e0f5d1bee3ac993e87562ae5', 'unit': '#include "halo2/source_sound_dsp_image_tu15.hpp"', 'include': '#include "audio/dsp/native_tu15_sound_dsp_image_init_descriptor.hpp"\n', 'bridge': 'halo2::native_sound_dsp_image_init_descriptor_detail::bridge(s, [](auto &v) {{ {reference}(v); }})', 'direct': (), 'dispatched': ()},
    '388294': {'pin': 'f01b5e5340bbd5318033722eef4ee0c581f1113c2c3619bc0ce2ed33078b3887', 'unit': '#include "halo2/source_sound_dsp_image_tu15.hpp"', 'include': '#include "audio/dsp/native_tu15_sound_dsp_image_alloc_scratch.hpp"\n', 'bridge': 'halo2::native_sound_dsp_image_alloc_scratch_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v) {{ run_38dd0c(v); }}, [](auto &v) {{ run_38dd54(v); }}, [](auto &v) {{ run_38de59(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site, bool tail) {{ dispatch(v, target, site, tail); }})', 'direct': ('38dd0c', '38dd54', '38de59'), 'dispatched': ('387a32',)},
    '388309': {'pin': 'eb69d15ec0ddf4f656099704bf9a8fcb99c9fba3ba76532384cbe2b45935c47d', 'unit': '#include "halo2/source_sound_dsp_image_tu15.hpp"', 'include': '#include "audio/dsp/native_tu15_sound_dsp_image_load_effects.hpp"\n', 'bridge': 'halo2::native_sound_dsp_image_load_effects_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v) {{ run_38de81(v); }}, [](auto &v) {{ run_38dfd2(v); }}, [](auto &v) {{ run_38dfff(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site, bool tail) {{ dispatch(v, target, site, tail); }})', 'direct': ('38de81', '38dfd2', '38dfff'), 'dispatched': ('387a32', '387a9a')},
    '38850a': {'pin': 'bc12d1bc2b0385c61b443288856eeca801c5b82546035d1a63bbab6630bf0f0c', 'unit': '#include "halo2/source_sound_dsp_image_tu15.hpp"', 'include': '#include "audio/dsp/native_tu15_sound_dsp_image_append_scratch_pages.hpp"\n', 'bridge': 'halo2::native_sound_dsp_image_append_scratch_pages_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v) {{ run_38de07(v); }})', 'direct': ('38de07',), 'dispatched': ()},
    '388576': {'pin': '59a71f808c3fbf00f44a0f87d1220589d64d5217ae7440ab52997495a4f443f5', 'unit': '#include "halo2/source_sound_dsp_image_tu15.hpp"', 'include': '#include "audio/dsp/native_tu15_sound_dsp_image_download_effects.hpp"\n', 'bridge': 'halo2::native_sound_dsp_image_download_effects_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v) {{ run_38de59(v); }}, [](auto &v) {{ run_388309(v); }})', 'direct': ('388309', '38de59'), 'dispatched': ()},
    '38dd0c': {'pin': '2fa86be9e84914ae0cc45faeaf056a2226a0cd6380c2d2edc9c551059ec4b252', 'unit': '#include "halo2/source_sound_dsp_image_tu15.hpp"', 'include': '#include "audio/dsp/native_tu15_sound_dsp_image_init_scratch_table.hpp"\n', 'bridge': 'halo2::native_sound_dsp_image_init_scratch_table_detail::bridge(s, [](auto &v) {{ {reference}(v); }})', 'direct': (), 'dispatched': ()},
    '38dd26': {'pin': '993855ef4c0ac27d8de2b54f32bd9af34a0aa6f991c53a6368cd4bf049b51947', 'unit': '#include "halo2/source_sound_dsp_image_tu15.hpp"', 'include': '#include "audio/dsp/native_tu15_sound_dsp_image_free_scratch_table.hpp"\n', 'bridge': 'halo2::native_sound_dsp_image_free_scratch_table_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v) {{ run_3879b3(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site, bool tail) {{ dispatch(v, target, site, tail); }})', 'direct': ('3879b3',), 'dispatched': ()},
    '38dd54': {'pin': '570b5a61e3de56cfa9ec62faf9d9b801cefc8b0831e407c87a0060b3330ea093', 'unit': '#include "halo2/source_sound_dsp_image_tu15.hpp"', 'include': '#include "audio/dsp/native_tu15_sound_dsp_image_build_page_table.hpp"\n', 'bridge': 'halo2::native_sound_dsp_image_build_page_table_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v) {{ run_38e6df(v); }})', 'direct': ('38e6df',), 'dispatched': ()},
    '38de07': {'pin': '6800803a160b14776828bd6b6ace45a69b2d09dc637cbd76a092e42095462706', 'unit': '#include "halo2/source_sound_dsp_image_tu15.hpp"', 'include': '#include "audio/dsp/native_tu15_sound_dsp_image_map_scratch_pages.hpp"\n', 'bridge': 'halo2::native_sound_dsp_image_map_scratch_pages_detail::bridge(s, [](auto &v) {{ {reference}(v); }})', 'direct': (), 'dispatched': ()},
    '38de59': {'pin': '65d1c50b8a710c80f664520c4c118f9bc81ebbb346f259705232ec61bd1cce31', 'unit': '#include "halo2/source_sound_dsp_image_tu15.hpp"', 'include': '#include "audio/dsp/native_tu15_sound_dsp_image_write_scratch_bytes.hpp"\n', 'bridge': 'halo2::native_sound_dsp_image_write_scratch_bytes_detail::bridge(s, [](auto &v) {{ {reference}(v); }})', 'direct': (), 'dispatched': ()},
    '38de81': {'pin': 'cbd8ce5f8dce2702c9325268c9c0375873f04a73ac2c4dbbf1420981be8f36f3', 'unit': '#include "halo2/source_sound_dsp_image_tu15.hpp"', 'include': '#include "audio/dsp/native_tu15_sound_dsp_image_resize_scratch.hpp"\n', 'bridge': 'halo2::native_sound_dsp_image_resize_scratch_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v) {{ run_3879b3(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site, bool tail) {{ dispatch(v, target, site, tail); }})', 'direct': ('3879b3',), 'dispatched': ('38796c',)},
    '38df59': {'pin': '82ec47845b57f052b5cb7a22bd63add2b973a218b7e496c18e1d6aca604827ab', 'unit': '#include "halo2/source_sound_dsp_image_tu15.hpp"', 'include': '#include "audio/dsp/native_tu15_sound_dsp_image_lfsr_step.hpp"\n', 'bridge': 'halo2::native_sound_dsp_image_lfsr_step_detail::bridge(s, [](auto &v) {{ {reference}(v); }})', 'direct': (), 'dispatched': ()},
    '38dfd2': {'pin': 'b1b4c2cbba7345b0a252993c22f903da116711ea9117bcf98bdc1f2dbfad37fc', 'unit': '#include "halo2/source_sound_dsp_image_tu15.hpp"', 'include': '#include "audio/dsp/native_tu15_sound_dsp_image_lfsr_init_key.hpp"\n', 'bridge': 'halo2::native_sound_dsp_image_lfsr_init_key_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v) {{ run_38df59(v); }})', 'direct': ('38df59',), 'dispatched': ()},
    '38dfff': {'pin': '59c1baff52a9c90de26f6497f28eedaf5654d1c28f75366c4bc1745071fb9dd5', 'unit': '#include "halo2/source_sound_dsp_image_tu15.hpp"', 'include': '#include "audio/dsp/native_tu15_sound_dsp_image_decrypt_buffer.hpp"\n', 'bridge': 'halo2::native_sound_dsp_image_decrypt_buffer_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v) {{ run_38dfd2(v); }}, [](auto &v) {{ run_38df59(v); }})', 'direct': ('38df59', '38dfd2'), 'dispatched': ()},
    '38e668': {'pin': 'e099f064bf0da4c3b253854ffc25b8ea9045e2d21cb188f167c486a66e6d869c', 'unit': '#include "halo2/source_sound_dsp_image_tu15.hpp"', 'include': '#include "audio/dsp/native_tu15_sound_dsp_image_query_physical_span.hpp"\n', 'bridge': 'halo2::native_sound_dsp_image_query_physical_span_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site, bool tail) {{ dispatch(v, target, site, tail); }})', 'direct': (), 'dispatched': ()},
    '38e6df': {'pin': '0581dd398ae0f6a457d8b9d2e6bf1dfed9fcd88f15ed396290f0416c2df6320b', 'unit': '#include "halo2/source_sound_dsp_image_tu15.hpp"', 'include': '#include "audio/dsp/native_tu15_sound_dsp_image_next_physical_page.hpp"\n', 'bridge': 'halo2::native_sound_dsp_image_next_physical_page_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v) {{ run_38e668(v); }})', 'direct': ('38e668',), 'dispatched': ()},
    '38f544': {'pin': '156981236b53e3ad708b609ba7c9a1d08b6db73a127860ae5ad612f5e949bb30', 'unit': '#include "halo2/source_sound_dsp_image_tu15.hpp"', 'include': '#include "audio/dsp/native_tu15_sound_dsp_image_select_ep_program.hpp"\n', 'bridge': 'halo2::native_sound_dsp_image_select_ep_program_detail::bridge(s, [](auto &v) {{ {reference}(v); }})', 'direct': (), 'dispatched': ()},
    '38f5f3': {'pin': '8ca564b26412be8b245596d67d6a270622673ae199dc01453ad1e7917e39df24', 'unit': '#include "halo2/source_sound_dsp_image_tu15.hpp"', 'include': '#include "audio/dsp/native_tu15_sound_dsp_image_append_ep_scratch.hpp"\n', 'bridge': 'halo2::native_sound_dsp_image_append_ep_scratch_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v) {{ run_38850a(v); }})', 'direct': ('38850a',), 'dispatched': ()},
    'a6780': {'pin': '5a52800db80a4ab806e76270b0f85826549a77113d70fba6e41914b7a4e8a80d', 'unit': '#include "halo2/source_ctf_activation_tu15.hpp"', 'include': '#include "gameplay/multiplayer/native_tu15_ctf_activation_always_true.hpp"\n', 'bridge': 'halo2::native_ctf_activation_always_true_detail::bridge(s, [](auto &v) {{ {reference}(v); }})', 'direct': (), 'dispatched': ()},
    'b1a10': {'pin': '7f64843854a9ad58d6a66e68270ddd98eaa9de050b95648dcff23c8af7c99e75', 'unit': '#include "halo2/source_ctf_activation_tu15.hpp"', 'include': '#include "gameplay/multiplayer/native_tu15_ctf_activation_notify_objective_sound.hpp"\n', 'bridge': 'halo2::native_ctf_activation_notify_objective_sound_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site) {{ dispatch(v, target, site, false); }})', 'direct': (), 'dispatched': ('b7e50',)},
    '106350': {'pin': '10444baf038ea65b425b55f093240e37e19afd60327fda6c9aeb9dfb745e3b68', 'unit': '#include "halo2/source_ctf_activation_tu15.hpp"', 'include': '#include "gameplay/multiplayer/native_tu15_ctf_activation_unit_team_from_datum.hpp"\n', 'bridge': 'halo2::native_ctf_activation_unit_team_from_datum_detail::bridge(s, [](auto &v) {{ {reference}(v); }})', 'direct': (), 'dispatched': ()},
    '15a500': {'pin': 'd9e7b1c48d6c9b4b69abc526f588937b4ed939cbb530ad7b1d962f4386e2049b', 'unit': '#include "halo2/source_ctf_activation_tu15.hpp"', 'include': '#include "gameplay/multiplayer/native_tu15_ctf_activation_reset_player_round_flags.hpp"\n', 'bridge': 'halo2::native_ctf_activation_reset_player_round_flags_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site) {{ dispatch(v, target, site, false); }})', 'direct': (), 'dispatched': ('1a8e50',)},
    '15a560': {'pin': 'e774b54ae235bf0a06a36d6d61da79c32160e132407d122ee73f0008ba6d9305', 'unit': '#include "halo2/source_ctf_activation_tu15.hpp"', 'include': '#include "gameplay/multiplayer/native_tu15_ctf_activation_reset_round_state.hpp"\n', 'bridge': 'halo2::native_ctf_activation_reset_round_state_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site, bool tail) {{ if (target == 0x15a500u) {{ run_15a500(v); return; }} if (target == 0x15d750u) {{ run_15d750(v); return; }} if (target == 0x160680u) {{ run_160680(v); return; }} if (target == 0x1f1a60u) {{ run_1f1a60(v); return; }} dispatch(v, target, site, tail); }})', 'direct': ('15a500', '15d750', '160680', '1f1a60'), 'dispatched': ('15c840',)},
    '15afb0': {'pin': 'c379f2f889a7c3904a7a20eda6cae95253e1ff0a8108be5b8ec39da1b69b7010', 'unit': '#include "halo2/source_ctf_activation_tu15.hpp"', 'include': '#include "gameplay/multiplayer/native_tu15_ctf_activation_initialize_engine_state.hpp"\n', 'bridge': 'halo2::native_ctf_activation_initialize_engine_state_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site, bool tail) {{ if (target == 0x15a560u) {{ run_15a560(v); return; }} if (target == 0x15b840u) {{ run_15b840(v); return; }} if (target == 0x15f5e0u) {{ run_15f5e0(v); return; }} dispatch(v, target, site, tail); }})', 'direct': ('15a560', '15b840', '15f5e0'), 'dispatched': ('8df30', '8e220', 'b7d60')},
    '15b3b0': {'pin': 'c5f97604cee50cfc3d53902ac3870fbf2d764ae1fd0c564fc9c9eb07f49afb7a', 'unit': '#include "halo2/source_ctf_activation_tu15.hpp"', 'include': '#include "gameplay/multiplayer/native_tu15_ctf_activation_find_player_slot.hpp"\n', 'bridge': 'halo2::native_ctf_activation_find_player_slot_detail::bridge(s, [](auto &v) {{ {reference}(v); }})', 'direct': (), 'dispatched': ()},
    '15b840': {'pin': '368288ab48c4145cdb29607127da4b3ecf562f67680528ff5206afa2f5117376', 'unit': '#include "halo2/source_ctf_activation_tu15.hpp"', 'include': '#include "gameplay/multiplayer/native_tu15_ctf_activation_update_player_count_flags.hpp"\n', 'bridge': 'halo2::native_ctf_activation_update_player_count_flags_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site) {{ dispatch(v, target, site, false); }})', 'direct': (), 'dispatched': ('1a8e50',)},
    '15d750': {'pin': '9f706c192b5f802f63723a16c1e3d45f8963d3e3a6550cca8baee749b618b707', 'unit': '#include "halo2/source_ctf_activation_tu15.hpp"', 'include': '#include "gameplay/multiplayer/native_tu15_ctf_activation_clear_objective_markers.hpp"\n', 'bridge': 'halo2::native_ctf_activation_clear_objective_markers_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site) {{ dispatch(v, target, site, false); }})', 'direct': (), 'dispatched': ('ba570',)},
    '15f5e0': {'pin': '8bf4e1838d240fc50dca05201cac48c9e059493beddc79eee9964dcb27270f58', 'unit': '#include "halo2/source_ctf_activation_tu15.hpp"', 'include': '#include "gameplay/multiplayer/native_tu15_ctf_activation_handle_engine_event.hpp"\n', 'bridge': 'halo2::native_ctf_activation_handle_engine_event_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site, bool tail) {{ if (target == 0x15a500u) {{ run_15a500(v); return; }} dispatch(v, target, site, tail); }})', 'direct': ('15a500',), 'dispatched': ('15c840',)},
    '160680': {'pin': '030daaa841c9a64363df762dac09c13df6ae48a6a47e53fbf05c173e4c2d5c23', 'unit': '#include "halo2/source_ctf_activation_tu15.hpp"', 'include': '#include "gameplay/multiplayer/native_tu15_ctf_activation_reset_player_objectives.hpp"\n', 'bridge': 'halo2::native_ctf_activation_reset_player_objectives_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site) {{ dispatch(v, target, site, false); }})', 'direct': (), 'dispatched': ('1a8e50',)},
    '160a90': {'pin': '91bfbd7bd10a9d93c828e69c330e9cb3499f10da10c0b32b2e0f97d612f6611c', 'unit': '#include "halo2/source_ctf_activation_tu15.hpp"', 'include': '#include "gameplay/multiplayer/native_tu15_ctf_activation_register_objective_object.hpp"\n', 'bridge': 'halo2::native_ctf_activation_register_objective_object_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site) {{ dispatch(v, target, site, false); }})', 'direct': (), 'dispatched': ('160c90', 'b7e50')},
    '160d40': {'pin': '4303f53c403813d138a5f458d2e6b34e593315db800cf4de658503e07cc0d123', 'unit': '#include "halo2/source_ctf_activation_tu15.hpp"', 'include': '#include "gameplay/multiplayer/native_tu15_ctf_activation_sync_tracked_object_time.hpp"\n', 'bridge': 'halo2::native_ctf_activation_sync_tracked_object_time_detail::bridge(s, [](auto &v) {{ {reference}(v); }})', 'direct': (), 'dispatched': ()},
    '160da0': {'pin': '568433419fc58ed6b814dbaa04466349b372256bf50ffc71376f4b0cfb87d687', 'unit': '#include "halo2/source_ctf_activation_tu15.hpp"', 'include': '#include "gameplay/multiplayer/native_tu15_ctf_activation_reset_objective_object.hpp"\n', 'bridge': 'halo2::native_ctf_activation_reset_objective_object_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site) {{ dispatch(v, target, site, false); }})', 'direct': (), 'dispatched': ('3ddc0', 'b93e0', 'b95d0', 'd0a00')},
    '160e50': {'pin': 'c03d272e417ee3e61bae3f865fba3f607ceb6a5cfa614b34da48aef684827d30', 'unit': '#include "halo2/source_ctf_activation_tu15.hpp"', 'include': '#include "gameplay/multiplayer/native_tu15_ctf_activation_find_tracked_entry_by_type.hpp"\n', 'bridge': 'halo2::native_ctf_activation_find_tracked_entry_by_type_detail::bridge(s, [](auto &v) {{ {reference}(v); }})', 'direct': (), 'dispatched': ()},
    '160f10': {'pin': '2973dee2ff84b1da3af0e8f1c8d56e9a12f663efb6931bd025f28f48a299a659', 'unit': '#include "halo2/source_ctf_activation_tu15.hpp"', 'include': '#include "gameplay/multiplayer/native_tu15_ctf_activation_clear_tracked_objects.hpp"\n', 'bridge': 'halo2::native_ctf_activation_clear_tracked_objects_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site) {{ dispatch(v, target, site, false); }})', 'direct': (), 'dispatched': ('160b70', 'ba570')},
    '164930': {'pin': 'd1b955de63ea7a919ea885dac63aa02ddfedd49ad94714b58b1b17a963058621', 'unit': '#include "halo2/source_ctf_activation_tu15.hpp"', 'include': '#include "gameplay/multiplayer/native_tu15_ctf_activation_next_active_team.hpp"\n', 'bridge': 'halo2::native_ctf_activation_next_active_team_detail::bridge(s, [](auto &v) {{ {reference}(v); }})', 'direct': (), 'dispatched': ()},
    '165610': {'pin': '508750ef80aa9878c09cabb66b89742a47a40b42cd743f9be19d41ac370cc44c', 'unit': '#include "halo2/source_ctf_activation_tu15.hpp"', 'include': '#include "gameplay/multiplayer/native_tu15_ctf_activation_point_below_kill_plane.hpp"\n', 'bridge': 'halo2::native_ctf_activation_point_below_kill_plane_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site) {{ dispatch(v, target, site, false); }})', 'direct': (), 'dispatched': ('fce50',)},
    '1a87c0': {'pin': '782bbe08dfe9aaa2d295b1d74449680db94ae05495f987c558f7854c82774e60', 'unit': '#include "halo2/source_ctf_activation_tu15.hpp"', 'include': '#include "gameplay/multiplayer/native_tu15_ctf_activation_init_spawn_descriptor.hpp"\n', 'bridge': 'halo2::native_ctf_activation_init_spawn_descriptor_detail::bridge(s, [](auto &v) {{ {reference}(v); }})', 'direct': (), 'dispatched': ()},
    '1f1a60': {'pin': '5d0b8472cdb8c77de43066022d4b42b72c3084f476f941b3d9e140b4c41f6c1e', 'unit': '#include "halo2/source_ctf_activation_tu15.hpp"', 'include': '#include "gameplay/multiplayer/native_tu15_ctf_activation_flush_round_stats.hpp"\n', 'bridge': 'halo2::native_ctf_activation_flush_round_stats_detail::bridge(s, [](auto &v) {{ {reference}(v); }})', 'direct': (), 'dispatched': ()},
    # Round 29: sound_frontend_dpc (26) + sound_sdk (30) + ui_script_startup (52) = 108 owners
    '383da9': {'pin': 'dfa453a8efab1d891486f337dec3985f5a353d1e1b4f1bb8e4afd351ea7b5115', 'unit': '#include "halo2/source_sound_frontend_dpc_tu15.hpp"', 'include': '#include "audio/native_tu15_sound_frontend_dpc_enter_lock.hpp"\n', 'bridge': 'halo2::native_sound_frontend_dpc_enter_lock_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site) {{ dispatch(v, target, site, false); }})', 'direct': (), 'dispatched': ()},
    '383dce': {'pin': '88d0a418fd5b01aa74b6f9a42f5e4c29b7e6f659e1f145c442038eda364bd28d', 'unit': '#include "halo2/source_sound_frontend_dpc_tu15.hpp"', 'include': '#include "audio/native_tu15_sound_frontend_dpc_leave_lock.hpp"\n', 'bridge': 'halo2::native_sound_frontend_dpc_leave_lock_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site) {{ dispatch(v, target, site, false); }})', 'direct': (), 'dispatched': ()},
    '383dec': {'pin': 'e8644cd7ba80f69d185592cb0cd69030536a88f9a13274cf16dbbb8a8214e0ee', 'unit': ('#include "halo2/source_sound_frontend_dpc_tu15.hpp"', '#include "halo2/source_sound_sdk_tu15.hpp"'), 'include': '#include "audio/native_tu15_sound_frontend_dpc_com_add_ref.hpp"\n', 'bridge': 'halo2::native_sound_frontend_dpc_com_add_ref_detail::bridge(s, [](auto &v) {{ {reference}(v); }})', 'direct': (), 'dispatched': ()},
    '38405a': {'pin': '942eca878acec0d5d46e07cb2960773ae6c75d405e8db8cdccfa04f72d600a1d', 'unit': '#include "halo2/source_sound_frontend_dpc_tu15.hpp"', 'include': '#include "audio/native_tu15_sound_frontend_dpc_hz_to_pitch.hpp"\n', 'bridge': 'halo2::native_sound_frontend_dpc_hz_to_pitch_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site) {{ if (target == 0x383da9u) {{ run_383da9(v); return; }} if (target == 0x383dceu) {{ run_383dce(v); return; }} dispatch(v, target, site, false); }})', 'direct': ('383da9', '383dce'), 'dispatched': ('38a2bf',)},
    '38524f': {'pin': 'a29f1a26ff8ec4d4067151e4a1e4aeeef24ea6fac171d9d90661f0927ec8cffe', 'unit': ('#include "halo2/source_sound_frontend_dpc_tu15.hpp"', '#include "halo2/source_sound_sdk_tu15.hpp"'), 'include': '#include "audio/native_tu15_sound_frontend_dpc_add_ref_nullable.hpp"\n', 'bridge': 'halo2::native_sound_frontend_dpc_add_ref_nullable_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site) {{ dispatch(v, target, site, false); }})', 'direct': (), 'dispatched': ()},
    '385d69': {'pin': 'e176720d0f98ab80b451996cdbc78685ffdb993ecbf9f7132fee2411dd6500af', 'unit': '#include "halo2/source_sound_frontend_dpc_tu15.hpp"', 'include': '#include "audio/native_tu15_sound_frontend_dpc_set_mix_bins.hpp"\n', 'bridge': 'halo2::native_sound_frontend_dpc_set_mix_bins_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site) {{ dispatch(v, target, site, false); }})', 'direct': (), 'dispatched': ('3845e0',)},
    '386905': {'pin': '75420cb86cc77acd49d9c8c013b9300aeb46013daee9754b3d83ead86a6adf08', 'unit': '#include "halo2/source_sound_frontend_dpc_tu15.hpp"', 'include': '#include "audio/native_tu15_sound_frontend_dpc_set_format.hpp"\n', 'bridge': 'halo2::native_sound_frontend_dpc_set_format_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site) {{ if (target == 0x387b67u) {{ run_387b67(v); return; }} if (target == 0x385d69u) {{ run_385d69(v); return; }} if (target == 0x38405au) {{ run_38405a(v); return; }} dispatch(v, target, site, false); }})', 'direct': ('387b67', '385d69', '38405a'), 'dispatched': ('383e7d',)},
    '386eaa': {'pin': 'fdf26ecf9bdbbd552d98a54d6b61bea1e9857196f51dd3a86d72cc982cf79058', 'unit': '#include "halo2/source_sound_frontend_dpc_tu15.hpp"', 'include': '#include "audio/native_tu15_sound_frontend_dpc_init_voice_settings.hpp"\n', 'bridge': 'halo2::native_sound_frontend_dpc_init_voice_settings_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site) {{ if (target == 0x386905u) {{ run_386905(v); return; }} if (target == 0x385d69u) {{ run_385d69(v); return; }} dispatch(v, target, site, false); }})', 'direct': ('386905', '385d69'), 'dispatched': ('387a32',)},
    '386fd1': {'pin': 'bf6b7204a21b6db6d74f35645cd307e6e947bd85a87e6f203d39a585ec048bdd', 'unit': '#include "halo2/source_sound_frontend_dpc_tu15.hpp"', 'include': '#include "audio/native_tu15_sound_frontend_dpc_init_buffer_settings.hpp"\n', 'bridge': 'halo2::native_sound_frontend_dpc_init_buffer_settings_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site) {{ if (target == 0x386eaau) {{ run_386eaa(v); return; }} dispatch(v, target, site, false); }})', 'direct': ('386eaa',), 'dispatched': ('38698b',)},
    '387ace': {'pin': '17247a09ac1258787b5e30927938960562e3197e5e47540ca8bb60ef9e2a4e33', 'unit': '#include "halo2/source_sound_frontend_dpc_tu15.hpp"', 'include': '#include "audio/native_tu15_sound_frontend_dpc_unpack_pcm_format.hpp"\n', 'bridge': 'halo2::native_sound_frontend_dpc_unpack_pcm_format_detail::bridge(s, [](auto &v) {{ {reference}(v); }})', 'direct': (), 'dispatched': ()},
    '387b67': {'pin': 'befe6c87229ba0fdc59d747dbdc749577c0ff4408af0a0663f300d2cc5b3efdd', 'unit': '#include "halo2/source_sound_frontend_dpc_tu15.hpp"', 'include': '#include "audio/native_tu15_sound_frontend_dpc_unpack_wave_format.hpp"\n', 'bridge': 'halo2::native_sound_frontend_dpc_unpack_wave_format_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site) {{ if (target == 0x387aceu) {{ run_387ace(v); return; }} dispatch(v, target, site, false); }})', 'direct': ('387ace',), 'dispatched': ('387b1e', '387af7')},
    '388915': {'pin': 'fa1daa7f203ee9b56838c0f98f6ba9638f3a5cb3b5eb4bf1875654aca490686b', 'unit': '#include "halo2/source_sound_frontend_dpc_tu15.hpp"', 'include': '#include "audio/native_tu15_sound_frontend_dpc_wait_dsp_idle.hpp"\n', 'bridge': 'halo2::native_sound_frontend_dpc_wait_dsp_idle_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site) {{ if (target == 0x38e574u) {{ run_38e574(v); return; }} dispatch(v, target, site, false); }})', 'direct': ('38e574',), 'dispatched': ()},
    '388978': {'pin': 'c4b82e090bde3022b57bbab80b7b14e980e07443742aa39cf4bc5a9915cbfcc7', 'unit': '#include "halo2/source_sound_frontend_dpc_tu15.hpp"', 'include': '#include "audio/native_tu15_sound_frontend_dpc_service_voice_lists.hpp"\n', 'bridge': 'halo2::native_sound_frontend_dpc_service_voice_lists_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site) {{ if (target == 0x388915u) {{ run_388915(v); return; }} if (target == 0x383d40u) {{ run_383d40(v); return; }} dispatch(v, target, site, false); }})', 'direct': ('388915', '383d40'), 'dispatched': ()},
    '3890f0': {'pin': '40cf34dd5ef1d95a5669199c1fedbc6ae0869746d83f505297fc5d778e5d5912', 'unit': '#include "halo2/source_sound_frontend_dpc_tu15.hpp"', 'include': '#include "audio/native_tu15_sound_frontend_dpc_run_dpc_work.hpp"\n', 'bridge': 'halo2::native_sound_frontend_dpc_run_dpc_work_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site) {{ if (target == 0x388978u) {{ run_388978(v); return; }} dispatch(v, target, site, false); }})', 'direct': ('388978',), 'dispatched': ()},
    '389148': {'pin': '4caa133a5647716ce55a8f3ca6b533d8035eae1bd8e201982776502d0b96aa84', 'unit': '#include "halo2/source_sound_frontend_dpc_tu15.hpp"', 'include': '#include "audio/native_tu15_sound_frontend_dpc_unlink_scheduled_voice.hpp"\n', 'bridge': 'halo2::native_sound_frontend_dpc_unlink_scheduled_voice_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site) {{ if (target == 0x383d70u) {{ run_383d70(v); return; }} if (target == 0x383d40u) {{ run_383d40(v); return; }} if (target == 0x383d92u) {{ run_383d92(v); return; }} dispatch(v, target, site, false); }})', 'direct': ('383d70', '383d40', '383d92'), 'dispatched': ('388be7',)},
    '38918c': {'pin': 'e2890cca64edc077113829ded981691916bc606a2aac062770e594a4aa21a12e', 'unit': '#include "halo2/source_sound_frontend_dpc_tu15.hpp"', 'include': '#include "audio/native_tu15_sound_frontend_dpc_callback_entry.hpp"\n', 'bridge': 'halo2::native_sound_frontend_dpc_callback_entry_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site) {{ if (target == 0x3890f0u) {{ run_3890f0(v); return; }} dispatch(v, target, site, false); }})', 'direct': ('3890f0',), 'dispatched': ()},
    '389325': {'pin': 'c74bc07e25187066f0148a7f21c37abc9ff969d14473048a7748ba76d7cdedc3', 'unit': '#include "halo2/source_sound_frontend_dpc_tu15.hpp"', 'include': '#include "audio/native_tu15_sound_frontend_dpc_schedule_voice_update.hpp"\n', 'bridge': 'halo2::native_sound_frontend_dpc_schedule_voice_update_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site) {{ if (target == 0x383d70u) {{ run_383d70(v); return; }} if (target == 0x383d92u) {{ run_383d92(v); return; }} dispatch(v, target, site, false); }})', 'direct': ('383d70', '383d92'), 'dispatched': ('388bc2', '3891fa')},
    '3894e7': {'pin': '8d08dab75754955f369d51370a02b3db2287fa1752ddc5032584c5c40ce977cc', 'unit': '#include "halo2/source_sound_frontend_dpc_tu15.hpp"', 'include': '#include "audio/native_tu15_sound_frontend_dpc_check_notifier_event.hpp"\n', 'bridge': 'halo2::native_sound_frontend_dpc_check_notifier_event_detail::bridge(s, [](auto &v) {{ {reference}(v); }})', 'direct': (), 'dispatched': ()},
    '38a99e': {'pin': '3011691086b13e09cf294b68a59f33e99a1c44a692083273c5ff998a94820082', 'unit': '#include "halo2/source_sound_frontend_dpc_tu15.hpp"', 'include': '#include "audio/native_tu15_sound_frontend_dpc_set_status_bits.hpp"\n', 'bridge': 'halo2::native_sound_frontend_dpc_set_status_bits_detail::bridge(s, [](auto &v) {{ {reference}(v); }})', 'direct': (), 'dispatched': ()},
    '38b2da': {'pin': 'b2ac0a3f179e947f7e12f10abc7c6d628d7771f8aea2f1593f416afbed1dd80e', 'unit': '#include "halo2/source_sound_frontend_dpc_tu15.hpp"', 'include': '#include "audio/native_tu15_sound_frontend_dpc_update_pause_state.hpp"\n', 'bridge': 'halo2::native_sound_frontend_dpc_update_pause_state_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site) {{ if (target == 0x383d70u) {{ run_383d70(v); return; }} if (target == 0x38a99eu) {{ run_38a99e(v); return; }} if (target == 0x383d92u) {{ run_383d92(v); return; }} dispatch(v, target, site, false); }})', 'direct': ('383d70', '38a99e', '383d92'), 'dispatched': ('388def', '388e16', '38c5ca')},
    '38bf73': {'pin': '27f194b9aba596ca13fc76f7157a02f5adff6e3713d192f2916c72eb7c4a0e29', 'unit': '#include "halo2/source_sound_frontend_dpc_tu15.hpp"', 'include': '#include "audio/native_tu15_sound_frontend_dpc_construct_base_voice.hpp"\n', 'bridge': 'halo2::native_sound_frontend_dpc_construct_base_voice_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site) {{ if (target == 0x38524fu) {{ run_38524f(v); return; }} dispatch(v, target, site, false); }})', 'direct': ('38524f',), 'dispatched': ()},
    '38bfd8': {'pin': '4e898212ee73852da27f3366c566de0e5966845370d4cfb944299ce15709753c', 'unit': '#include "halo2/source_sound_frontend_dpc_tu15.hpp"', 'include': '#include "audio/native_tu15_sound_frontend_dpc_stop_voice.hpp"\n', 'bridge': 'halo2::native_sound_frontend_dpc_stop_voice_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site) {{ if (target == 0x38b2dau) {{ run_38b2da(v); return; }} if (target == 0x383d70u) {{ run_383d70(v); return; }} if (target == 0x38a99eu) {{ run_38a99e(v); return; }} if (target == 0x383d92u) {{ run_383d92(v); return; }} dispatch(v, target, site, false); }})', 'direct': ('38b2da', '383d70', '38a99e', '383d92'), 'dispatched': ('38c5ca', '38ceb2', '38beee')},
    '38cad7': {'pin': '488de22c0f72d47537f983d7597d143415279c7c795d5f0b8f64c9556d8cca24', 'unit': '#include "halo2/source_sound_frontend_dpc_tu15.hpp"', 'include': '#include "audio/native_tu15_sound_frontend_dpc_service_buffer_notifier.hpp"\n', 'bridge': 'halo2::native_sound_frontend_dpc_service_buffer_notifier_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site) {{ if (target == 0x3894e7u) {{ run_3894e7(v); return; }} if (target == 0x38bfd8u) {{ run_38bfd8(v); return; }} dispatch(v, target, site, false); }})', 'direct': ('3894e7', '38bfd8'), 'dispatched': ()},
    '38cbb9': {'pin': '1ed3788e55e7072ab3ea00ece635abe345a6b7d5656fc842fa92011584072957', 'unit': '#include "halo2/source_sound_frontend_dpc_tu15.hpp"', 'include': '#include "audio/native_tu15_sound_frontend_dpc_schedule_buffer_deferred.hpp"\n', 'bridge': 'halo2::native_sound_frontend_dpc_schedule_buffer_deferred_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site) {{ if (target == 0x389325u) {{ run_389325(v); return; }} dispatch(v, target, site, false); }})', 'direct': ('389325',), 'dispatched': ()},
    '38cbe8': {'pin': '69e0aeb9aeddf307a079f2596534e66d025be42b5f07fe462ffdd2940f9ced39', 'unit': '#include "halo2/source_sound_frontend_dpc_tu15.hpp"', 'include': '#include "audio/native_tu15_sound_frontend_dpc_cancel_buffer_deferred.hpp"\n', 'bridge': 'halo2::native_sound_frontend_dpc_cancel_buffer_deferred_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site) {{ if (target == 0x389148u) {{ run_389148(v); return; }} dispatch(v, target, site, false); }})', 'direct': ('389148',), 'dispatched': ()},
    '38cc02': {'pin': '91730f38abf1a3b1ff27ec009f7fcb91e214ed6a03ee41f584e09236dca0b8b3', 'unit': '#include "halo2/source_sound_frontend_dpc_tu15.hpp"', 'include': '#include "audio/native_tu15_sound_frontend_dpc_construct_buffer_voice.hpp"\n', 'bridge': 'halo2::native_sound_frontend_dpc_construct_buffer_voice_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site) {{ if (target == 0x38bf73u) {{ run_38bf73(v); return; }} if (target == 0x38524fu) {{ run_38524f(v); return; }} dispatch(v, target, site, false); }})', 'direct': ('38bf73', '38524f'), 'dispatched': ()},
    '37da9a': {'pin': '367e64d748c07d005a5f6d45f8cbfaf5eea9f9920b5733fcaa283cae7ca484be', 'unit': '#include "halo2/source_sound_sdk_tu15.hpp"', 'include': '#include "audio/native_tu15_sound_sdk_query_surround_caps.hpp"\n', 'bridge': 'halo2::native_sound_sdk_query_surround_caps_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site) {{ if (target == 0x2e101cu) {{ run_2e101c(v); return; }} dispatch(v, target, site, false); }})', 'direct': ('2e101c',), 'dispatched': ()},
    '383d5f': {'pin': 'fdbc9a59f4c4e777f8c679c81ed00d2b6404c69b6a8c2d25dca3c4dad1a1dc7b', 'unit': '#include "halo2/source_sound_sdk_tu15.hpp"', 'include': '#include "audio/native_tu15_sound_sdk_alloc_object.hpp"\n', 'bridge': 'halo2::native_sound_sdk_alloc_object_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site) {{ if (target == 0x387a32u) {{ run_387a32(v); return; }} dispatch(v, target, site, false); }})', 'direct': ('387a32',), 'dispatched': ()},
    '383f7e': {'pin': '1de1d7c799f7d364221fdfbc9aee788198feefa3ca67fb2b4def6c942b481174', 'unit': '#include "halo2/source_sound_sdk_tu15.hpp"', 'include': '#include "audio/native_tu15_sound_sdk_enter_api_lock.hpp"\n', 'bridge': 'halo2::native_sound_sdk_enter_api_lock_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site) {{ dispatch(v, target, site, false); }})', 'direct': (), 'dispatched': ()},
    '3841f0': {'pin': 'dcc74664e0d622fee6c3184d3f4161d0dc787922938c1ae5e9b2a2c09f0eca88', 'unit': '#include "halo2/source_sound_sdk_tu15.hpp"', 'include': '#include "audio/native_tu15_sound_sdk_set_3d_pair.hpp"\n', 'bridge': 'halo2::native_sound_sdk_set_3d_pair_detail::bridge(s, [](auto &v) {{ {reference}(v); }})', 'direct': (), 'dispatched': ()},
    '384212': {'pin': 'd5a1c77b724dee93b1ac1568c40c64b7ace4570e708b21a5f87fc24b92bd9199', 'unit': '#include "halo2/source_sound_sdk_tu15.hpp"', 'include': '#include "audio/native_tu15_sound_sdk_construct_directsound.hpp"\n', 'bridge': 'halo2::native_sound_sdk_construct_directsound_detail::bridge(s, [](auto &v) {{ {reference}(v); }})', 'direct': (), 'dispatched': ()},
    '3842b0': {'pin': '35792571f3223e3916a401304fc75da061668b8c7fc39926b5bee255c6c5aa06', 'unit': '#include "halo2/source_sound_sdk_tu15.hpp"', 'include': '#include "audio/native_tu15_sound_sdk_get_caps.hpp"\n', 'bridge': 'halo2::native_sound_sdk_get_caps_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site) {{ if (target == 0x383f7eu) {{ run_383f7e(v); return; }} dispatch(v, target, site, false); }})', 'direct': ('383f7e',), 'dispatched': ()},
    '38568e': {'pin': '13ac51460549dd78a6889738583ec571938842b568f9f8b011709cec1e726c8c', 'unit': '#include "halo2/source_sound_sdk_tu15.hpp"', 'include': '#include "audio/native_tu15_sound_sdk_com_get_caps.hpp"\n', 'bridge': 'halo2::native_sound_sdk_com_get_caps_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site) {{ if (target == 0x3842b0u) {{ run_3842b0(v); return; }} dispatch(v, target, site, false); }})', 'direct': ('3842b0',), 'dispatched': ()},
    '386d4a': {'pin': '35dd4bddbafcaf92666ab891ae1cafa209157f474b2399d07e1e2f51fde0f199', 'unit': '#include "halo2/source_sound_sdk_tu15.hpp"', 'include': '#include "audio/native_tu15_sound_sdk_construct_core_settings.hpp"\n', 'bridge': 'halo2::native_sound_sdk_construct_core_settings_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site) {{ if (target == 0x37da9au) {{ run_37da9a(v); return; }} if (target == 0x3841f0u) {{ run_3841f0(v); return; }} dispatch(v, target, site, false); }})', 'direct': ('37da9a', '3841f0'), 'dispatched': ()},
    '3876d1': {'pin': 'b48cf5ba65f58c42ca828f6119d17e008a7994578bcef08808875fa097747ae4', 'unit': '#include "halo2/source_sound_sdk_tu15.hpp"', 'include': '#include "audio/native_tu15_sound_sdk_initialize_core.hpp"\n', 'bridge': 'halo2::native_sound_sdk_initialize_core_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site) {{ if (target == 0x383d5fu) {{ run_383d5f(v); return; }} if (target == 0x386d4au) {{ run_386d4a(v); return; }} if (target == 0x38871cu) {{ run_38871c(v); return; }} if (target == 0x389378u) {{ run_389378(v); return; }} if (target == 0x387a32u) {{ run_387a32(v); return; }} dispatch(v, target, site, false); }})', 'direct': ('383d5f', '386d4a', '38871c', '389378', '387a32'), 'dispatched': ('387239', '386d2a', '3857bf')},
    '38780a': {'pin': 'd75e73e485c5fd06cca723487dc738904ae618b605d231e2a7864e5a610f32e0', 'unit': '#include "halo2/source_sound_sdk_tu15.hpp"', 'include': '#include "audio/native_tu15_sound_sdk_create_singleton.hpp"\n', 'bridge': 'halo2::native_sound_sdk_create_singleton_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site) {{ if (target == 0x38524fu) {{ run_38524f(v); return; }} if (target == 0x383d5fu) {{ run_383d5f(v); return; }} if (target == 0x384212u) {{ run_384212(v); return; }} if (target == 0x3876d1u) {{ run_3876d1(v); return; }} dispatch(v, target, site, false); }})', 'direct': ('38524f', '383d5f', '384212', '3876d1'), 'dispatched': ()},
    '387877': {'pin': '581e4b80b8e12a456d796843d5e6f34265eaba8df2b7b591f3617f08f52affb5', 'unit': '#include "halo2/source_sound_sdk_tu15.hpp"', 'include': '#include "audio/native_tu15_sound_sdk_directsound_create.hpp"\n', 'bridge': 'halo2::native_sound_sdk_directsound_create_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site) {{ if (target == 0x383f7eu) {{ run_383f7e(v); return; }} if (target == 0x38780au) {{ run_38780a(v); return; }} dispatch(v, target, site, false); }})', 'direct': ('383f7e', '38780a'), 'dispatched': ()},
    '38796c': {'pin': 'c900ab3f18e9a56b79a834a68f59ffc67c124b41e6fd152ac571d942f80f9d3e', 'unit': '#include "halo2/source_sound_sdk_tu15.hpp"', 'include': '#include "audio/native_tu15_sound_sdk_alloc_pool_block.hpp"\n', 'bridge': 'halo2::native_sound_sdk_alloc_pool_block_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site) {{ dispatch(v, target, site, false); }})', 'direct': (), 'dispatched': ()},
    '387a32': {'pin': '471e70ab3d51a0c024cd4010d21ceec275b507a24642633e18db0a9328f86e05', 'unit': '#include "halo2/source_sound_sdk_tu15.hpp"', 'include': '#include "audio/native_tu15_sound_sdk_alloc_tracked_memory.hpp"\n', 'bridge': 'halo2::native_sound_sdk_alloc_tracked_memory_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site) {{ if (target == 0x38796cu) {{ run_38796c(v); return; }} dispatch(v, target, site, false); }})', 'direct': ('38796c',), 'dispatched': ('38a687',)},
    '387baa': {'pin': 'efe61ca8cf40559fe5366a5f5d82299439144865e6b0b82e123209a7dfe75d0a', 'unit': '#include "halo2/source_sound_sdk_tu15.hpp"', 'include': '#include "audio/native_tu15_sound_sdk_init_pool_counter.hpp"\n', 'bridge': 'halo2::native_sound_sdk_init_pool_counter_detail::bridge(s, [](auto &v) {{ {reference}(v); }})', 'direct': (), 'dispatched': ()},
    '3886f2': {'pin': 'e3d18f55cfd084b9c639560d27b9105f72d9c76ff86993ed8c8b30cea337d037', 'unit': '#include "halo2/source_sound_sdk_tu15.hpp"', 'include': '#include "audio/native_tu15_sound_sdk_list_move_node.hpp"\n', 'bridge': 'halo2::native_sound_sdk_list_move_node_detail::bridge(s, [](auto &v) {{ {reference}(v); }})', 'direct': (), 'dispatched': ()},
    '38871c': {'pin': '33252e981539c5b4776a42478c49556b0c405679a97912f734039971cc172fe0', 'unit': '#include "halo2/source_sound_sdk_tu15.hpp"', 'include': '#include "audio/native_tu15_sound_sdk_construct_apu_core.hpp"\n', 'bridge': 'halo2::native_sound_sdk_construct_apu_core_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site) {{ if (target == 0x38e801u) {{ run_38e801(v); return; }} if (target == 0x38a33au) {{ if (static_cast<LiveState &>(v).route_mapping_pool_to_owner) v.required(site, target, false); else run_38a33a(v); return; }} dispatch(v, target, site, false); }})', 'direct': ('38e801', '38a33a'), 'dispatched': ()},
    '388817': {'pin': 'e006041fdc0d61e013bd812fd2bcf48b4bdbf835ee57faeb6b2887b1b1667670', 'unit': '#include "halo2/source_sound_sdk_tu15.hpp"', 'include': '#include "audio/native_tu15_sound_sdk_alloc_hw_voices.hpp"\n', 'bridge': 'halo2::native_sound_sdk_alloc_hw_voices_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site) {{ dispatch(v, target, site, false); }})', 'direct': (), 'dispatched': ('383d70', '383d92')},
    '3888a8': {'pin': '5d560a03fd6d022cb4a920a6673842bfa44b5c730d6b35a76c88a59d5bc1cce0', 'unit': '#include "halo2/source_sound_sdk_tu15.hpp"', 'include': '#include "audio/native_tu15_sound_sdk_free_hw_voices.hpp"\n', 'bridge': 'halo2::native_sound_sdk_free_hw_voices_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site) {{ dispatch(v, target, site, false); }})', 'direct': (), 'dispatched': ('383d70', '383d92')},
    '389378': {'pin': '6b37689f19c4cf2498c4b1a29aebf9c0f7025341dbe3ea2a5bafad01b981cdc5', 'unit': '#include "halo2/source_sound_sdk_tu15.hpp"', 'include': '#include "audio/native_tu15_sound_sdk_initialize_apu_core.hpp"\n', 'bridge': 'halo2::native_sound_sdk_initialize_apu_core_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site) {{ if (target == 0x38ec8bu) {{ run_38ec8b(v); return; }} if (target == 0x38a37cu) {{ if (static_cast<LiveState &>(v).route_mapping_pool_to_owner) v.required(site, target, false); else run_38a37c(v); return; }} dispatch(v, target, site, false); }})', 'direct': ('38ec8b', '38a37c'), 'dispatched': ('38e53d', '388d73', '388daa')},
    '38a2dd': {'pin': '4efde3f47e21914c2684173ac46f3adb304eaace487ad5cd447a8693ec74d354', 'unit': '#include "halo2/source_sound_sdk_tu15.hpp"', 'include': '#include "audio/native_tu15_sound_sdk_insert_mapping_entry.hpp"\n', 'bridge': 'halo2::native_sound_sdk_insert_mapping_entry_detail::bridge(s, [](auto &v) {{ {reference}(v); }})', 'direct': (), 'dispatched': ()},
    '38a33a': {'pin': 'ed0463044135033176ce585e0cd2de5b5fe3297c96d82d3420b03772746db10c', 'unit': '#include "halo2/source_sound_sdk_tu15.hpp"', 'include': '#include "audio/native_tu15_sound_sdk_construct_mapping_pool.hpp"\n', 'bridge': 'halo2::native_sound_sdk_construct_mapping_pool_detail::bridge(s, [](auto &v) {{ {reference}(v); }})', 'direct': (), 'dispatched': ()},
    '38a37c': {'pin': '5a041a7d796f7fc9b6a99926bf177fafdd41d77fa64cd610f67a9c04cf39c860', 'unit': '#include "halo2/source_sound_sdk_tu15.hpp"', 'include': '#include "audio/native_tu15_sound_sdk_initialize_mapping_pool.hpp"\n', 'bridge': 'halo2::native_sound_sdk_initialize_mapping_pool_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site) {{ if (target == 0x387a32u) {{ run_387a32(v); return; }} if (target == 0x38a2ddu) {{ run_38a2dd(v); return; }} dispatch(v, target, site, false); }})', 'direct': ('387a32', '38a2dd'), 'dispatched': ()},
    '38a407': {'pin': 'ba8ea477c9e65d73d0eda242cff8cb1b3482258047d2cd43da0bc270545f9946', 'unit': '#include "halo2/source_sound_sdk_tu15.hpp"', 'include': '#include "audio/native_tu15_sound_sdk_alloc_mapping_range.hpp"\n', 'bridge': 'halo2::native_sound_sdk_alloc_mapping_range_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site) {{ if (target == 0x383d40u) {{ run_383d40(v); return; }} if (target == 0x38a2ddu) {{ run_38a2dd(v); return; }} dispatch(v, target, site, false); }})', 'direct': ('383d40', '38a2dd'), 'dispatched': ()},
    '38a4d8': {'pin': '6a19df5e9b9b5e93e3659c3cd26fca9170ad0345d4ba1663329780e3d54ab3e8', 'unit': '#include "halo2/source_sound_sdk_tu15.hpp"', 'include': '#include "audio/native_tu15_sound_sdk_coalesce_mapping_entry.hpp"\n', 'bridge': 'halo2::native_sound_sdk_coalesce_mapping_entry_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site) {{ if (target == 0x3886f2u) {{ run_3886f2(v); return; }} dispatch(v, target, site, false); }})', 'direct': ('3886f2',), 'dispatched': ()},
    '38a988': {'pin': '145e87eb475c31bcf9b798211ca35abbf5b6f3b2893453daf8e3e10606931ad8', 'unit': '#include "halo2/source_sound_sdk_tu15.hpp"', 'include': '#include "audio/native_tu15_sound_sdk_init_mixer_counter.hpp"\n', 'bridge': 'halo2::native_sound_sdk_init_mixer_counter_detail::bridge(s, [](auto &v) {{ {reference}(v); }})', 'direct': (), 'dispatched': ()},
    '38a993': {'pin': 'cbf4912d13e97d8ca3fa402efb7c21be2330cf33b8eb0b03af1712ee92a836bf', 'unit': '#include "halo2/source_sound_sdk_tu15.hpp"', 'include': '#include "audio/native_tu15_sound_sdk_init_voice_counter.hpp"\n', 'bridge': 'halo2::native_sound_sdk_init_voice_counter_detail::bridge(s, [](auto &v) {{ {reference}(v); }})', 'direct': (), 'dispatched': ()},
    '38e801': {'pin': '99209f4ecbe2ac69f5f88bcd7571fcd52086f0b73e18877394b3e78ba66776d1', 'unit': '#include "halo2/source_sound_sdk_tu15.hpp"', 'include': '#include "audio/native_tu15_sound_sdk_construct_apu_base.hpp"\n', 'bridge': 'halo2::native_sound_sdk_construct_apu_base_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site) {{ if (target == 0x38ecf7u) {{ run_38ecf7(v); return; }} if (target == 0x38524fu) {{ run_38524f(v); return; }} dispatch(v, target, site, false); }})', 'direct': ('38ecf7', '38524f'), 'dispatched': ()},
    '38ec8b': {'pin': '4e1c752ec75808dbc8d8e8a7580bcc1acfd47e4cdfb5d1c7fabc4183458d48d6', 'unit': '#include "halo2/source_sound_sdk_tu15.hpp"', 'include': '#include "audio/native_tu15_sound_sdk_init_apu_hardware.hpp"\n', 'bridge': 'halo2::native_sound_sdk_init_apu_hardware_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site) {{ dispatch(v, target, site, false); }})', 'direct': (), 'dispatched': ('38ec0e', '38e996', '38e8c9', '38e0ce', '38e484', '38e7d5', '38e606', '38f0aa')},
    '38ecf7': {'pin': 'fddff10d18810bc1af97a965de3195fc6df87297ebc371315c0b3fa7893dd612', 'unit': '#include "halo2/source_sound_sdk_tu15.hpp"', 'include': '#include "audio/native_tu15_sound_sdk_bind_ac97_global.hpp"\n', 'bridge': 'halo2::native_sound_sdk_bind_ac97_global_detail::bridge(s, [](auto &v) {{ {reference}(v); }})', 'direct': (), 'dispatched': ()},
    '20650': {'pin': ('4be25d99ef185f4fd6187c0110e3eaa45a1619cf398bbaefc146d19b051af904', '584dd3540fb1c015e45832e7d56b760475b16517b6191c508568669c268fec01'), 'unit': ('#include "halo2/source_ui_script_startup_tu15.hpp"', '#include "halo2/death_cycle_runtime_tu15.hpp"'), 'include': '#include "ui/native_tu15_ui_script_startup_construct_array_elements.hpp"\n', 'bridge': 'halo2::native_ui_script_startup_construct_array_elements_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site, bool tail) {{ dispatch(v, target, site, tail); }})', 'direct': (), 'dispatched': ()},
    '59670': {'pin': 'bf02f78d66178f9b0f06cb413304f1a971e93139ad173c1d882bf9ddc77e72a7', 'unit': '#include "halo2/source_ui_script_startup_tu15.hpp"', 'include': '#include "ui/native_tu15_ui_script_startup_reset_player_ui_slot_table.hpp"\n', 'bridge': 'halo2::native_ui_script_startup_reset_player_ui_slot_table_detail::bridge(s, [](auto &v) {{ {reference}(v); }})', 'direct': (), 'dispatched': ()},
    '84890': {'pin': '3a22eeb4d3914fbffff1d0d5b178a0777621ec20187f954516b840eb96242244', 'unit': '#include "halo2/source_ui_script_startup_tu15.hpp"', 'include': '#include "ui/native_tu15_ui_script_startup_init_dynamic_stream_header.hpp"\n', 'bridge': 'halo2::native_ui_script_startup_init_dynamic_stream_header_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site, bool tail) {{ if (target == 0x848b0u) {{ run_848b0(v); return; }} dispatch(v, target, site, tail); }})', 'direct': ('848b0',), 'dispatched': ()},
    '848b0': {'pin': '4dc18a917f604a27c3e85014293bfd4992d89a44370993fd306516281896920e', 'unit': '#include "halo2/source_ui_script_startup_tu15.hpp"', 'include': '#include "ui/native_tu15_ui_script_startup_reset_stream_descriptor.hpp"\n', 'bridge': 'halo2::native_ui_script_startup_reset_stream_descriptor_detail::bridge(s, [](auto &v) {{ {reference}(v); }})', 'direct': (), 'dispatched': ()},
    'd7320': {'pin': '82f0ca641c50657f4fba8a864d18589fa714315b59340b114ea17783cf9ddeeb', 'unit': '#include "halo2/source_ui_script_startup_tu15.hpp"', 'include': '#include "ui/native_tu15_ui_script_startup_allocate_tag_memory_block.hpp"\n', 'bridge': 'halo2::native_ui_script_startup_allocate_tag_memory_block_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site, bool tail) {{ if (target == 0x166a80u) {{ run_166a80(v); return; }} dispatch(v, target, site, tail); }})', 'direct': ('166a80',), 'dispatched': ()},
    '11f390': {'pin': '184da5bb504fbd463ef676acd59ebdb40ea9348362440575229aed9344981fd3', 'unit': '#include "halo2/source_ui_script_startup_tu15.hpp"', 'include': '#include "ui/native_tu15_ui_script_startup_format_bounded_string.hpp"\n', 'bridge': 'halo2::native_ui_script_startup_format_bounded_string_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site, bool tail) {{ dispatch(v, target, site, tail); }})', 'direct': (), 'dispatched': ('32ba80',)},
    '126890': {'pin': '320d756e5e2a8239e0300099d391a2dcbc217db39b8b4a19733802f1b68a5922', 'unit': ('#include "halo2/source_ui_script_startup_tu15.hpp"', 'void source_run_physics_live_support_tu15('), 'include': '#include "ui/native_tu15_ui_script_startup_allocate_aligned_runtime_buffer.hpp"\n', 'bridge': 'halo2::native_ui_script_startup_allocate_aligned_runtime_buffer_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site, bool tail) {{ if (target == 0x166a80u) {{ run_166a80(v); return; }} dispatch(v, target, site, tail); }})', 'direct': ('166a80',), 'dispatched': ()},
    '13bc10': {'pin': '91dd74b8878867870d84ab86358a951083407c1690c78de4c3a81fd65e37ee7f', 'unit': '#include "halo2/source_ui_script_startup_tu15.hpp"', 'include': '#include "ui/native_tu15_ui_script_startup_init_ui_screen_globals.hpp"\n', 'bridge': 'halo2::native_ui_script_startup_init_ui_screen_globals_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site, bool tail) {{ if (target == 0x126850u) {{ run_126850(v); return; }} if (target == 0x13d710u) {{ run_13d710(v); return; }} dispatch(v, target, site, tail); }})', 'direct': ('126850', '13d710'), 'dispatched': ()},
    '13bc32': {'pin': 'f70f4787d043253253a862d1e69bf0341a8fb76d0d1b5fd9f9bb1d3bcb3e7649', 'unit': '#include "halo2/source_ui_script_startup_tu15.hpp"', 'include': '#include "ui/native_tu15_ui_script_startup_reset_ui_screen_state.hpp"\n', 'bridge': 'halo2::native_ui_script_startup_reset_ui_screen_state_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site, bool tail) {{ if (target == 0x231048u) {{ run_231048(v); return; }} if (target == 0x13d710u) {{ run_13d710(v); return; }} dispatch(v, target, site, tail); }})', 'direct': ('231048', '13d710'), 'dispatched': ()},
    '13d710': {'pin': '5074558e7d027426b276ea48ea1991b75b0f17686e4cd7de4cb349bf7f762b5c', 'unit': '#include "halo2/source_ui_script_startup_tu15.hpp"', 'include': '#include "ui/native_tu15_ui_script_startup_reset_all_ui_screen_slots.hpp"\n', 'bridge': 'halo2::native_ui_script_startup_reset_all_ui_screen_slots_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site, bool tail) {{ if (target == 0x13d722u) {{ run_13d722(v); return; }} dispatch(v, target, site, tail); }})', 'direct': ('13d722',), 'dispatched': ()},
    '13d722': {'pin': '7e27db647c6ea8c71b33ce148ae475ed2e0989889ba066ccb1bf5397dd7af8eb', 'unit': ('#include "halo2/source_ui_script_startup_tu15.hpp"', 'void source_run_physics_live_support_tu15('), 'include': '#include "ui/native_tu15_ui_script_startup_reset_ui_screen_slot.hpp"\n', 'bridge': 'halo2::native_ui_script_startup_reset_ui_screen_slot_detail::bridge(s, [](auto &v) {{ {reference}(v); }})', 'direct': (), 'dispatched': ()},
    '1410a7': {'pin': '5de543b79685927e4f9159a9697353d4ecc5102a5c9c2c3cab6e40a1111b9315', 'unit': '#include "halo2/source_ui_script_startup_tu15.hpp"', 'include': '#include "ui/native_tu15_ui_script_startup_init_ui_runtime_subsystems.hpp"\n', 'bridge': 'halo2::native_ui_script_startup_init_ui_runtime_subsystems_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site, bool tail) {{ if (target == 0x1976cfu) {{ run_1976cf(v); return; }} if (target == 0x168ba3u) {{ run_168ba3(v); return; }} if (target == 0x232a33u) {{ run_232a33(v); return; }} dispatch(v, target, site, tail); }})', 'direct': ('1976cf', '168ba3', '232a33'), 'dispatched': ()},
    '1410f5': {'pin': 'f70c1888a5191f2aa335fff8a13e40f429df067f0523ac9ee1f1a1a33b5fdd21', 'unit': '#include "halo2/source_ui_script_startup_tu15.hpp"', 'include': '#include "ui/native_tu15_ui_script_startup_resolve_global_ui_tag_datum.hpp"\n', 'bridge': 'halo2::native_ui_script_startup_resolve_global_ui_tag_datum_detail::bridge(s, [](auto &v) {{ {reference}(v); }})', 'direct': (), 'dispatched': ()},
    '14a17d': {'pin': '314feb56aa3cffba3050225303dc3418ff111451cb0102cfb618bcfd2b794c41', 'unit': '#include "halo2/source_ui_script_startup_tu15.hpp"', 'include': '#include "ui/native_tu15_ui_script_startup_construct_saved_game_ui_context.hpp"\n', 'bridge': 'halo2::native_ui_script_startup_construct_saved_game_ui_context_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site, bool tail) {{ if (target == 0x23b649u) {{ run_23b649(v); return; }} if (target == 0x20650u) {{ run_20650(v); return; }} if (target == 0x23c17au) {{ run_23c17a(v); return; }} if (target == 0x23c1beu) {{ run_23c1be(v); return; }} if (target == 0x23b823u) {{ run_23b823(v); return; }} dispatch(v, target, site, tail); }})', 'direct': ('23b649', '20650', '23c17a', '23c1be', '23b823'), 'dispatched': ()},
    '14a1ff': {'pin': '32b1d53593b563a55e50007a0438986f4e6a4545dc3120d98a9775cad1cb4f59', 'unit': '#include "halo2/source_ui_script_startup_tu15.hpp"', 'include': '#include "ui/native_tu15_ui_script_startup_reset_saved_game_ui_globals.hpp"\n', 'bridge': 'halo2::native_ui_script_startup_reset_saved_game_ui_globals_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site, bool tail) {{ if (target == 0x23b670u) {{ run_23b670(v); return; }} if (target == 0x23b844u) {{ run_23b844(v); return; }} if (target == 0x192380u) {{ run_192380(v); return; }} dispatch(v, target, site, tail); }})', 'direct': ('23b670', '23b844', '192380'), 'dispatched': ()},
    '168ba3': {'pin': 'e5b947b95f1dace2a868818520548ba42f786848cbbc413d188562a33788d2da', 'unit': ('#include "halo2/source_ui_script_startup_tu15.hpp"', 'void source_run_physics_live_support_tu15('), 'include': '#include "ui/native_tu15_ui_script_startup_allocate_ui_bitmap_cache.hpp"\n', 'bridge': 'halo2::native_ui_script_startup_allocate_ui_bitmap_cache_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site, bool tail) {{ if (target == 0x126850u) {{ run_126850(v); return; }} if (target == 0x126890u) {{ run_126890(v); return; }} dispatch(v, target, site, tail); }})', 'direct': ('126850', '126890'), 'dispatched': ()},
    '16e3d0': {'pin': '4491fcf10b3b8b668cc549e6cdc3ce1d9514bd91d3061b791195bf7ae4857996', 'unit': ('#include "halo2/source_ui_script_startup_tu15.hpp"', 'void source_run_physics_live_support_tu15('), 'include': '#include "ui/native_tu15_ui_script_startup_allocate_datum_array.hpp"\n', 'bridge': 'halo2::native_ui_script_startup_allocate_datum_array_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site, bool tail) {{ if (target == 0x16e450u) {{ run_16e450(v); return; }} dispatch(v, target, site, tail); }})', 'direct': ('16e450',), 'dispatched': ()},
    '192380': {'pin': '568d46bc4f18a160aaf76c60a632212c71aef646e59fe25f19b34c6574106a96', 'unit': '#include "halo2/source_ui_script_startup_tu15.hpp"', 'include': '#include "ui/native_tu15_ui_script_startup_reset_user_profile_slots.hpp"\n', 'bridge': 'halo2::native_ui_script_startup_reset_user_profile_slots_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site, bool tail) {{ if (target == 0x59670u) {{ run_59670(v); return; }} if (target == 0x193b63u) {{ run_193b63(v); return; }} if (target == 0x19307au) {{ run_19307a(v); return; }} if (target == 0x19e0abu) {{ run_19e0ab(v); return; }} dispatch(v, target, site, tail); }})', 'direct': ('59670', '193b63', '19307a', '19e0ab'), 'dispatched': ()},
    '192a05': {'pin': '5f01a47a981155cb62e1f72f6a4ae8eff3c67cd2b07bb7339b4a42220dfe9e0d', 'unit': '#include "halo2/source_ui_script_startup_tu15.hpp"', 'include': '#include "ui/native_tu15_ui_script_startup_clear_profile_emblem_state.hpp"\n', 'bridge': 'halo2::native_ui_script_startup_clear_profile_emblem_state_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site, bool tail) {{ dispatch(v, target, site, tail); }})', 'direct': (), 'dispatched': ('21dcb0',)},
    '19307a': {'pin': '3a146149be869f75fa96910b671ba687748055d5bf4b15b2de70c93235275a74', 'unit': '#include "halo2/source_ui_script_startup_tu15.hpp"', 'include': '#include "ui/native_tu15_ui_script_startup_next_controller_slot.hpp"\n', 'bridge': 'halo2::native_ui_script_startup_next_controller_slot_detail::bridge(s, [](auto &v) {{ {reference}(v); }})', 'direct': (), 'dispatched': ()},
    '193b22': {'pin': 'f8a3f7e39b95ce1c35a4d7699ad23bfb0483e57a922130757717f68964ffa6e7', 'unit': '#include "halo2/source_ui_script_startup_tu15.hpp"', 'include': '#include "ui/native_tu15_ui_script_startup_release_profile_custom_bitmaps.hpp"\n', 'bridge': 'halo2::native_ui_script_startup_release_profile_custom_bitmaps_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site, bool tail) {{ dispatch(v, target, site, tail); }})', 'direct': (), 'dispatched': ('6cd00',)},
    '193b63': {'pin': 'b7ed2b4e3bcb2e4790592756c51b6f90a983fee2f28c5c77cdd10c3c1267afd5', 'unit': '#include "halo2/source_ui_script_startup_tu15.hpp"', 'include': '#include "ui/native_tu15_ui_script_startup_reset_profile_slot_runtime.hpp"\n', 'bridge': 'halo2::native_ui_script_startup_reset_profile_slot_runtime_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site, bool tail) {{ if (target == 0x193bc3u) {{ run_193bc3(v); return; }} if (target == 0x192a05u) {{ run_192a05(v); return; }} dispatch(v, target, site, tail); }})', 'direct': ('193bc3', '192a05'), 'dispatched': ('65710',)},
    '193bc3': {'pin': 'ad18233eb58256968c10c41dd9feb56b69759c4f61df888ecba0f33d298ec6f1', 'unit': '#include "halo2/source_ui_script_startup_tu15.hpp"', 'include': '#include "ui/native_tu15_ui_script_startup_reset_profile_slot_payload.hpp"\n', 'bridge': 'halo2::native_ui_script_startup_reset_profile_slot_payload_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site, bool tail) {{ if (target == 0x193b22u) {{ run_193b22(v); return; }} dispatch(v, target, site, tail); }})', 'direct': ('193b22',), 'dispatched': ()},
    '1976cf': {'pin': 'e11bbcf0eed77ce9979cafdf9c6996990851ceaedb1413aa5b9126a6924ea952', 'unit': '#include "halo2/source_ui_script_startup_tu15.hpp"', 'include': '#include "ui/native_tu15_ui_script_startup_init_ui_globals_and_screens.hpp"\n', 'bridge': 'halo2::native_ui_script_startup_init_ui_globals_and_screens_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site, bool tail) {{ if (target == 0x126850u) {{ run_126850(v); return; }} if (target == 0x25a71cu) {{ run_25a71c(v); return; }} if (target == 0x25b5cau) {{ run_25b5ca(v); return; }} if (target == 0x1ab975u) {{ run_1ab975(v); return; }} if (target == 0x13bc10u) {{ run_13bc10(v); return; }} dispatch(v, target, site, tail); }})', 'direct': ('126850', '25a71c', '25b5ca', '1ab975', '13bc10'), 'dispatched': ()},
    '1976fe': {'pin': '2b73331d49c719e962b89bb69500f9d28490f4aade9f0633edcd56f80c0975b9', 'unit': '#include "halo2/source_ui_script_startup_tu15.hpp"', 'include': '#include "ui/native_tu15_ui_script_startup_reset_ui_globals_and_screens.hpp"\n', 'bridge': 'halo2::native_ui_script_startup_reset_ui_globals_and_screens_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site, bool tail) {{ if (target == 0x1410f5u) {{ run_1410f5(v); return; }} if (target == 0x13bc32u) {{ run_13bc32(v); return; }} dispatch(v, target, site, tail); }})', 'direct': ('1410f5', '13bc32'), 'dispatched': ()},
    '19e0ab': {'pin': '2cdc060dde8d1de25505123fa8f942045da16236748ba5200f0b0151076e3e9e', 'unit': '#include "halo2/source_ui_script_startup_tu15.hpp"', 'include': '#include "ui/native_tu15_ui_script_startup_init_saved_game_streams.hpp"\n', 'bridge': 'halo2::native_ui_script_startup_init_saved_game_streams_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site, bool tail) {{ if (target == 0x25d841u) {{ run_25d841(v); return; }} dispatch(v, target, site, tail); }})', 'direct': ('25d841',), 'dispatched': ()},
    '1ab975': {'pin': 'ede2ceeacb897a9bfa148a47d6726e81bca85af5dfb615b62ff8acbd65978090', 'unit': '#include "halo2/source_ui_script_startup_tu15.hpp"', 'include': '#include "ui/native_tu15_ui_script_startup_allocate_ui_alert_buffer.hpp"\n', 'bridge': 'halo2::native_ui_script_startup_allocate_ui_alert_buffer_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site, bool tail) {{ if (target == 0x126850u) {{ run_126850(v); return; }} dispatch(v, target, site, tail); }})', 'direct': ('126850',), 'dispatched': ()},
    '1e6fb0': {'pin': ('b16ec1a0f637ebfb1d70091daae22b4aae542229cf125d64f89035406480ee85', '864a410f485665ebfa7c5f53dd37805db0b526ed6c8045c37e51e1e60684c7a6'), 'unit': ('#include "halo2/source_ui_script_startup_tu15.hpp"', '#include "halo2/source_campaign_runtime_tu15.hpp"'), 'include': '#include "ui/native_tu15_ui_script_startup_init_script_globals_tables.hpp"\n', 'bridge': ('halo2::native_ui_script_startup_init_script_globals_tables_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site, bool tail) {{ if (target == 0x16e450u) {{ run_16e450(v); return; }} if (target == 0x29ff80u) {{ run_29ff80(v); return; }} dispatch(v, target, site, tail); }})', 'halo2::native_ui_script_startup_init_script_globals_tables_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site, bool tail) {{ dispatch(v, target, site, tail); }})'), 'direct': (('16e450', '29ff80'), ()), 'dispatched': ((), ('16e450', '29ff80'))},
    '2112b0': {'pin': ('4a56136d5a8663039f3ddbd380d1893897ed6ce0a5c8f68fe6baa543d533847c', '141f57516e58994eb2aa7bd68d0c95683fe600922d21466c808cd6c795e39405'), 'unit': ('#include "halo2/source_ui_script_startup_tu15.hpp"', '#include "halo2/source_campaign_runtime_tu15.hpp"'), 'include': '#include "ui/native_tu15_ui_script_startup_init_hs_runtime_tables.hpp"\n', 'bridge': ('halo2::native_ui_script_startup_init_hs_runtime_tables_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site, bool tail) {{ if (target == 0x16e450u) {{ run_16e450(v); return; }} if (target == 0x16e600u) {{ run_16e600(v); return; }} if (target == 0x16e7f0u) {{ run_16e7f0(v); return; }} if (target == 0x212470u) {{ run_212470(v); return; }} dispatch(v, target, site, tail); }})', 'halo2::native_ui_script_startup_init_hs_runtime_tables_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site, bool tail) {{ if (target == 0x16e7f0u) {{ run_16e7f0(v); return; }} if (target == 0x212470u) {{ run_212470(v); return; }} dispatch(v, target, site, tail); }})'), 'direct': (('16e450', '16e600', '16e7f0', '212470'), ('16e7f0', '212470')), 'dispatched': ((), ('16e450', '16e600'))},
    '211360': {'pin': ('0027f8e31500ad6845747c49076cecca4294ea6e6f0bd6210d0b564f548acb33', '153bfc5abc888882ca88d10ec5854646ab678fe6788a174ad9448fc97f70bceb'), 'unit': ('#include "halo2/source_ui_script_startup_tu15.hpp"', '#include "halo2/source_campaign_runtime_tu15.hpp"'), 'include': '#include "ui/native_tu15_ui_script_startup_reset_hs_runtime_for_new_map.hpp"\n', 'bridge': ('halo2::native_ui_script_startup_reset_hs_runtime_for_new_map_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site, bool tail) {{ if (target == 0x16e600u) {{ run_16e600(v); return; }} if (target == 0x16e7f0u) {{ run_16e7f0(v); return; }} dispatch(v, target, site, tail); }})', 'halo2::native_ui_script_startup_reset_hs_runtime_for_new_map_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site, bool tail) {{ if (target == 0x211a80u) {{ run_211a80(v); return; }} if (target == 0x16e7f0u) {{ run_16e7f0(v); return; }} if (target == 0x211cb0u) {{ run_211cb0(v); return; }} if (target == 0x211b10u) {{ run_211b10(v); return; }} dispatch(v, target, site, tail); }})'), 'direct': (('16e600', '16e7f0'), ('211a80', '16e7f0', '211cb0', '211b10')), 'dispatched': (('211a80', '211cb0', '211b10', '2125b0', '212760', '16e8a0'), ('16e600', '2125b0', '212760', '16e8a0'))},
    '212470': {'pin': ('c62692628c8948695810abb3f93ca33994492ca7bf6424c0f5d10dcab46cb85c', 'd489af0538bd8077b1c1c68f24003f620c94dd43ada018f28478639af7934f1c'), 'unit': ('#include "halo2/source_ui_script_startup_tu15.hpp"', '#include "halo2/source_campaign_runtime_tu15.hpp"'), 'include': '#include "ui/native_tu15_ui_script_startup_init_hs_type_parser_table.hpp"\n', 'bridge': 'halo2::native_ui_script_startup_init_hs_type_parser_table_detail::bridge(s, [](auto &v) {{ {reference}(v); }})', 'direct': (), 'dispatched': ()},
    '2129d0': {'pin': ('6764589cb095b6d6622454eb499d13d668e5bae10dc62ce5011544ff44170ead', 'f87d833778c61db08dd6912b695113e1dea977fd21d4958ae617c5af77f09d9d'), 'unit': ('#include "halo2/source_ui_script_startup_tu15.hpp"', '#include "halo2/source_campaign_runtime_tu15.hpp"'), 'include': '#include "ui/native_tu15_ui_script_startup_init_hs_scripting_system.hpp"\n', 'bridge': ('halo2::native_ui_script_startup_init_hs_scripting_system_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site, bool tail) {{ if (target == 0x16e4b0u) {{ run_16e4b0(v); return; }} if (target == 0x1e6fb0u) {{ run_1e6fb0(v); return; }} if (target == 0x2112b0u) {{ run_2112b0(v); return; }} if (target == 0x212a20u) {{ run_212a20(v); return; }} dispatch(v, target, site, tail); }})', 'halo2::native_ui_script_startup_init_hs_scripting_system_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site, bool tail) {{ if (target == 0x1e6fb0u) {{ run_1e6fb0(v); return; }} if (target == 0x2112b0u) {{ run_2112b0(v); return; }} if (target == 0x212a20u) {{ run_212a20(v); return; }} dispatch(v, target, site, tail); }})'), 'direct': (('16e4b0', '1e6fb0', '2112b0', '212a20'), ('1e6fb0', '2112b0', '212a20')), 'dispatched': ((), ('16e4b0',))},
    '212a20': {'pin': ('ebee41ee25df727d464512a8e89d1b710640ddf748ad9b5bcbf577af984ce9f1', '196aa9e2e30d21a3aa30fdfe51e7efbb78af7f6f5ecddf719284c9634425a293'), 'unit': ('#include "halo2/source_ui_script_startup_tu15.hpp"', '#include "halo2/source_campaign_runtime_tu15.hpp"'), 'include': '#include "ui/native_tu15_ui_script_startup_reset_hs_scripting_system.hpp"\n', 'bridge': ('halo2::native_ui_script_startup_reset_hs_scripting_system_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site, bool tail) {{ if (target == 0x16e600u) {{ run_16e600(v); return; }} if (target == 0x211360u) {{ run_211360(v); return; }} dispatch(v, target, site, tail); }})', 'halo2::native_ui_script_startup_reset_hs_scripting_system_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site, bool tail) {{ if (target == 0x16e510u) {{ run_16e510(v); return; }} if (target == 0x2aa6d0u) {{ run_2aa6d0(v); return; }} if (target == 0x211360u) {{ run_211360(v); return; }} dispatch(v, target, site, tail); }})'), 'direct': (('16e600', '211360'), ('16e510', '2aa6d0', '211360')), 'dispatched': (('16e510', '2aa6d0'), ('16e600',))},
    '231048': {'pin': '57a85719df71fdaee3539548551f4b12b8df22bbeff25018a864ebf54c01f46f', 'unit': '#include "halo2/source_ui_script_startup_tu15.hpp"', 'include': '#include "ui/native_tu15_ui_script_startup_reset_ui_camera_transition.hpp"\n', 'bridge': 'halo2::native_ui_script_startup_reset_ui_camera_transition_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site, bool tail) {{ dispatch(v, target, site, tail); }})', 'direct': (), 'dispatched': ('2c390',)},
    '232a33': {'pin': '6d27d0560146d52c9ba61c11283a1244e6dc46ab19f13bea031f1224368bf0f0', 'unit': '#include "halo2/source_ui_script_startup_tu15.hpp"', 'include': '#include "ui/native_tu15_ui_script_startup_allocate_ui_input_state.hpp"\n', 'bridge': 'halo2::native_ui_script_startup_allocate_ui_input_state_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site, bool tail) {{ if (target == 0x126850u) {{ run_126850(v); return; }} dispatch(v, target, site, tail); }})', 'direct': ('126850',), 'dispatched': ()},
    '23b649': {'pin': '59003a9e3eeefc382671257b6d6aff958664e2f1c1b171a3acfafcd37dbd1d89', 'unit': '#include "halo2/source_ui_script_startup_tu15.hpp"', 'include': '#include "ui/native_tu15_ui_script_startup_construct_saved_game_header_widget.hpp"\n', 'bridge': 'halo2::native_ui_script_startup_construct_saved_game_header_widget_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site, bool tail) {{ if (target == 0x23b823u) {{ run_23b823(v); return; }} dispatch(v, target, site, tail); }})', 'direct': ('23b823',), 'dispatched': ()},
    '23b670': {'pin': '52e0f04d320e621ed29c19d7b9769cc7b5726c322d91c9e93d1f918bc20e9d94', 'unit': '#include "halo2/source_ui_script_startup_tu15.hpp"', 'include': '#include "ui/native_tu15_ui_script_startup_reset_saved_game_header_widget.hpp"\n', 'bridge': 'halo2::native_ui_script_startup_reset_saved_game_header_widget_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site, bool tail) {{ if (target == 0x23b844u) {{ run_23b844(v); return; }} dispatch(v, target, site, tail); }})', 'direct': ('23b844',), 'dispatched': ()},
    '23b813': {'pin': '87ed472138552c1edcbdbd8a3a9bf91996d3df0d4a0b7eba0d14395af795d0b2', 'unit': '#include "halo2/source_ui_script_startup_tu15.hpp"', 'include': '#include "ui/native_tu15_ui_script_startup_construct_saved_game_slot_widget.hpp"\n', 'bridge': 'halo2::native_ui_script_startup_construct_saved_game_slot_widget_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site, bool tail) {{ if (target == 0x23be50u) {{ run_23be50(v); return; }} dispatch(v, target, site, tail); }})', 'direct': ('23be50',), 'dispatched': ()},
    '23b823': {'pin': '324342e4ab84b6f9130d8ae464564ff752cb48e66b84193bf827088be7b085a5', 'unit': '#include "halo2/source_ui_script_startup_tu15.hpp"', 'include': '#include "ui/native_tu15_ui_script_startup_construct_saved_game_base_widget.hpp"\n', 'bridge': 'halo2::native_ui_script_startup_construct_saved_game_base_widget_detail::bridge(s, [](auto &v) {{ {reference}(v); }})', 'direct': (), 'dispatched': ()},
    '23b844': {'pin': '04530f62fd25edda23b21e720c5295f338e76d5fcfd9515fbc257c7e3eb7144a', 'unit': '#include "halo2/source_ui_script_startup_tu15.hpp"', 'include': '#include "ui/native_tu15_ui_script_startup_reset_saved_game_base_widget.hpp"\n', 'bridge': 'halo2::native_ui_script_startup_reset_saved_game_base_widget_detail::bridge(s, [](auto &v) {{ {reference}(v); }})', 'direct': (), 'dispatched': ()},
    '23b861': {'pin': 'aad761bfee2b24ebddb2201e118e623016cc8e1515e87790acb3195f6bbf14a0', 'unit': '#include "halo2/source_ui_script_startup_tu15.hpp"', 'include': '#include "ui/native_tu15_ui_script_startup_invoke_widget_vtable_slot3.hpp"\n', 'bridge': 'halo2::native_ui_script_startup_invoke_widget_vtable_slot3_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site, bool tail) {{ dispatch(v, target, site, tail); }})', 'direct': (), 'dispatched': ()},
    '23be50': {'pin': 'a344e8368b526d98420200c2801e9af6c36b207fc27f471dbb8e321ee91f9f43', 'unit': '#include "halo2/source_ui_script_startup_tu15.hpp"', 'include': '#include "ui/native_tu15_ui_script_startup_construct_saved_game_profile_widget.hpp"\n', 'bridge': 'halo2::native_ui_script_startup_construct_saved_game_profile_widget_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site, bool tail) {{ if (target == 0x23b823u) {{ run_23b823(v); return; }} dispatch(v, target, site, tail); }})', 'direct': ('23b823',), 'dispatched': ()},
    '23be6b': {'pin': '83deed3fdd2a3af92e2c964cf742387be520be61ea374534b04f8a62b3fe4209', 'unit': '#include "halo2/source_ui_script_startup_tu15.hpp"', 'include': '#include "ui/native_tu15_ui_script_startup_reset_saved_game_profile_widget.hpp"\n', 'bridge': 'halo2::native_ui_script_startup_reset_saved_game_profile_widget_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site, bool tail) {{ if (target == 0x23b844u) {{ run_23b844(v); return; }} dispatch(v, target, site, tail); }})', 'direct': ('23b844',), 'dispatched': ()},
    '23c17a': {'pin': '821e331e529789eacd1d753e83c759731b5dc8b49b4bcc996476f5e0780c6fc1', 'unit': '#include "halo2/source_ui_script_startup_tu15.hpp"', 'include': '#include "ui/native_tu15_ui_script_startup_construct_saved_game_metadata_widget.hpp"\n', 'bridge': 'halo2::native_ui_script_startup_construct_saved_game_metadata_widget_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site, bool tail) {{ if (target == 0x23b823u) {{ run_23b823(v); return; }} dispatch(v, target, site, tail); }})', 'direct': ('23b823',), 'dispatched': ()},
    '23c1ae': {'pin': 'b8d9c4ceb882e859c1cf0982fa3e57c4dd473e4074a1450de6c2db85855d45a5', 'unit': '#include "halo2/source_ui_script_startup_tu15.hpp"', 'include': '#include "ui/native_tu15_ui_script_startup_construct_saved_game_item_widget.hpp"\n', 'bridge': 'halo2::native_ui_script_startup_construct_saved_game_item_widget_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site, bool tail) {{ if (target == 0x23b823u) {{ run_23b823(v); return; }} dispatch(v, target, site, tail); }})', 'direct': ('23b823',), 'dispatched': ()},
    '23c1be': {'pin': '0cd921b3d48afe79a1bb4ca1819e406eb0db62de287b9b574ad5555dc50ab69f', 'unit': '#include "halo2/source_ui_script_startup_tu15.hpp"', 'include': '#include "ui/native_tu15_ui_script_startup_construct_saved_game_list_widget.hpp"\n', 'bridge': 'halo2::native_ui_script_startup_construct_saved_game_list_widget_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site, bool tail) {{ if (target == 0x23b823u) {{ run_23b823(v); return; }} dispatch(v, target, site, tail); }})', 'direct': ('23b823',), 'dispatched': ()},
    '25a71c': {'pin': 'c081b56df8c2ab076fffe2ed26ad5684b206669ed9610eafbe69e514314afbb6', 'unit': '#include "halo2/source_ui_script_startup_tu15.hpp"', 'include': '#include "ui/native_tu15_ui_script_startup_allocate_ui_dialog_state.hpp"\n', 'bridge': 'halo2::native_ui_script_startup_allocate_ui_dialog_state_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site, bool tail) {{ if (target == 0x126850u) {{ run_126850(v); return; }} dispatch(v, target, site, tail); }})', 'direct': ('126850',), 'dispatched': ()},
    '25b5ca': {'pin': '46cd666ec5cfe3bff7642bcf17caac080383e6a6c9d495b02d8a4b6917aac4a8', 'unit': '#include "halo2/source_ui_script_startup_tu15.hpp"', 'include': '#include "ui/native_tu15_ui_script_startup_allocate_ui_toast_buffer.hpp"\n', 'bridge': 'halo2::native_ui_script_startup_allocate_ui_toast_buffer_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site, bool tail) {{ if (target == 0x126850u) {{ run_126850(v); return; }} dispatch(v, target, site, tail); }})', 'direct': ('126850',), 'dispatched': ()},
    '25d841': {'pin': '87b6d043a71f8faab8739700619dbe68ff9305a62c58446dd96346ddafb828a8', 'unit': '#include "halo2/source_ui_script_startup_tu15.hpp"', 'include': '#include "ui/native_tu15_ui_script_startup_init_saved_game_file_streams.hpp"\n', 'bridge': 'halo2::native_ui_script_startup_init_saved_game_file_streams_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site, bool tail) {{ if (target == 0x25d886u) {{ run_25d886(v); return; }} if (target == 0x19307au) {{ run_19307a(v); return; }} dispatch(v, target, site, tail); }})', 'direct': ('25d886', '19307a'), 'dispatched': ()},
    '25d886': {'pin': '3ef99b8b58307e87ae07ef63718e11c29d56d127532d9b8eea6db63443ac1d62', 'unit': '#include "halo2/source_ui_script_startup_tu15.hpp"', 'include': '#include "ui/native_tu15_ui_script_startup_init_saved_game_stream_slot.hpp"\n', 'bridge': 'halo2::native_ui_script_startup_init_saved_game_stream_slot_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site, bool tail) {{ if (target == 0x84890u) {{ run_84890(v); return; }} dispatch(v, target, site, tail); }})', 'direct': ('84890',), 'dispatched': ()},
    '29ff80': {'pin': ('ffd92000372361cb31f84470d6be19fa37ca28c4a17572697769248d8bed4b83', 'bb4738bc2bb56e26867389b845ee88562c65230e696c44acb89b16153651e738'), 'unit': ('#include "halo2/source_ui_script_startup_tu15.hpp"', 'void source_run_physics_live_support_tu15('), 'include': '#include "ui/native_tu15_ui_script_startup_create_named_datum_array.hpp"\n', 'bridge': ('halo2::native_ui_script_startup_create_named_datum_array_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site, bool tail) {{ if (target == 0x11f390u) {{ run_11f390(v); return; }} if (target == 0x16e3d0u) {{ run_16e3d0(v); return; }} dispatch(v, target, site, tail); }})', 'halo2::native_ui_script_startup_create_named_datum_array_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site, bool tail) {{ if (target == 0x16e3d0u) {{ run_16e3d0(v); return; }} dispatch(v, target, site, tail); }})'), 'direct': (('11f390', '16e3d0'), ('16e3d0',)), 'dispatched': ((), ('11f390',))},
    '381390': {'pin': '1e9233a7cdeaa70b491bd31b49053daada516dc4d311ee8eaa602c487045ab08', 'unit': '#include "halo2/source_ui_script_startup_tu15.hpp"', 'include': '#include "ui/native_tu15_ui_script_startup_construct_saved_game_ui_singleton.hpp"\n', 'bridge': 'halo2::native_ui_script_startup_construct_saved_game_ui_singleton_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site, bool tail) {{ if (target == 0x14a17du) {{ run_14a17d(v); return; }} dispatch(v, target, site, tail); }})', 'direct': ('14a17d',), 'dispatched': ()},
    # Round 30 Part 1: vehicle_director (1) + vehicle_look (1) + lens_query (12) = 14 owners
    '247140': {'pin': 'a1df376f3e724163cadba897cfa85adb43f934337433167064cf818066f7e312', 'unit': '#include "halo2/source_vehicle_director_tu15.hpp"', 'include': '#include "gameplay/vehicles/native_tu15_vehicle_director_update_camera.hpp"\n', 'bridge': 'halo2::native_vehicle_director_update_camera_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site) {{ switch (target) {{ case 0x247020u: run_247020(v); break; case 0x247090u: run_247090(v); break; default: dispatch(v, target, site, false); break; }} }})', 'direct': ('247020', '247090'), 'dispatched': ('11fa50', '172200', '175380', '30bd0', 'bcdf0')},
    '18a300': {'pin': ('29490903979e9ce2fe04617fada1ac7592361425bd2df6f5aebecbdb48e2cbee', '837d8fe98db0d90714fcf66591609904c3dfd85c654a798ebeacfaae44b57af4'), 'unit': ('#include "halo2/source_vehicle_look_tu15.hpp"', '#include "halo2/source_sandbox_special_tu15.hpp"'), 'include': '#include "gameplay/vehicles/native_tu15_vehicle_look_update_camera_angles.hpp"\n', 'bridge': ('halo2::native_vehicle_look_update_camera_angles_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site) {{ switch (target) {{ case 0x11f7e0u: run_11f7e0(v); break; default: dispatch(v, target, site, false); break; }} }})', 'halo2::native_vehicle_look_update_camera_angles_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site) {{ switch (target) {{ case 0xbad60u: run_bad60(v); break; default: dispatch(v, target, site, false); break; }} }})'), 'direct': (('11f7e0',), ('bad60',)), 'dispatched': (('189fd0', 'bad60'), ('11f7e0', '189fd0'))},
    '3803b0': {'pin': 'fccf7919f72128b059fe49e430e0f4f66ee989fb46c49bad27094642e2724a97', 'unit': '#include "halo2/source_lens_query_tu15.hpp"', 'include': '#include "rendering/effects/native_tu15_lens_query_init_occlusion_reciprocal.hpp"\n', 'bridge': 'halo2::native_lens_query_init_occlusion_reciprocal_detail::bridge(s, [](auto &v) {{ {reference}(v); }})', 'direct': (), 'dispatched': ()},
    '402650': {'pin': '2f41bca0b448c6e6795f4381aaa5fdbe97a3a204a88fc5aa2fdf5e166d95377a', 'unit': '#include "halo2/source_lens_query_tu15.hpp"', 'include': '#include "rendering/effects/native_tu15_lens_query_resolve_visibility_query_slot.hpp"\n', 'bridge': 'halo2::native_lens_query_resolve_visibility_query_slot_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site) {{ dispatch(v, target, site, false); }})', 'direct': (), 'dispatched': ('2da8b0',)},
    '4026b0': {'pin': '6db894743dec1ca680b5c683abab8dcba4feaf2d0e9d02364893e0cd606269b7', 'unit': '#include "halo2/source_lens_query_tu15.hpp"', 'include': '#include "rendering/effects/native_tu15_lens_query_begin_visibility_query.hpp"\n', 'bridge': 'halo2::native_lens_query_begin_visibility_query_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site) {{ switch (target) {{ case 0x402650u: run_402650(v); break; default: dispatch(v, target, site, false); break; }} }})', 'direct': ('402650',), 'dispatched': ('404bc0',)},
    '402710': {'pin': '31128fb3ec861540bf450ebfdf4d026694537e6526a7b994f06af04873b013e8', 'unit': '#include "halo2/source_lens_query_tu15.hpp"', 'include': '#include "rendering/effects/native_tu15_lens_query_read_visibility_query_result.hpp"\n', 'bridge': 'halo2::native_lens_query_read_visibility_query_result_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site) {{ dispatch(v, target, site, false); }})', 'direct': (), 'dispatched': ('404760',)},
    '405560': {'pin': '5ae5077dfe319439a0623b0f279ccc7f15f193283edb1536dc90de9fe42fa204', 'unit': ('#include "halo2/source_lens_query_tu15.hpp"', '#include "halo2/source_lens_draw_tu15.hpp"'), 'include': '#include "rendering/effects/native_tu15_lens_query_end_visibility_query.hpp"\n', 'bridge': 'halo2::native_lens_query_end_visibility_query_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site) {{ dispatch(v, target, site, false); }})', 'direct': (), 'dispatched': ('404760', '404bc0')},
    '40b080': {'pin': ('2d7b653b4523847f78521b12886af6ef06ac3ca3c4529a0e8ae8bdc5b06ba0dd', '416748a1718c325aa459497c2c21fc09b38b346c6b4bbfe80a6d014b0a1a8810'), 'unit': ('#include "halo2/source_lens_query_tu15.hpp"', '#include "halo2/source_lens_draw_tu15.hpp"'), 'include': '#include "rendering/effects/native_tu15_lens_query_flush_dirty_render_states.hpp"\n', 'bridge': ('halo2::native_lens_query_flush_dirty_render_states_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site) {{ dispatch(v, target, site, false); }})', 'halo2::native_lens_query_flush_dirty_render_states_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site) {{ switch (target) {{ case 0x409b60u: run_409b60(v); break; case 0x409ee0u: run_409ee0(v); break; case 0x40d4e0u: run_40d4e0(v); break; default: dispatch(v, target, site, false); break; }} }})'), 'direct': ((), ('409b60', '409ee0', '40d4e0')), 'dispatched': (('409a00', '409b60', '409ee0', '40a0e0', '40a2d0', '40ab00', '40ae70', '40d4e0'), ('409a00', '40a0e0', '40a2d0', '40ab00', '40ae70'))},
    '32ea95': {'pin': '6496f0a9df6713532c42ccdbcdd790bad06523a12f26778bb6f7b8e2926c29c2', 'unit': '#include "halo2/source_lens_query_tu15.hpp"', 'include': '#include "rendering/effects/native_tu15_lens_query_crt_math_raise_domain_error.hpp"\n', 'bridge': 'halo2::native_lens_query_crt_math_raise_domain_error_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site) {{ switch (target) {{ case 0x32ece9u: run_32ece9(v); break; default: dispatch(v, target, site, false); break; }} }})', 'direct': ('32ece9',), 'dispatched': ('32e9f7', '32f1e5')},
    '32eae8': {'pin': '0f545ddb5d4efa4fa96b17e348893697cb094c2435b89764718005dd0a05fef3', 'unit': '#include "halo2/source_lens_query_tu15.hpp"', 'include': '#include "rendering/effects/native_tu15_lens_query_crt_math_handle_exception.hpp"\n', 'bridge': 'halo2::native_lens_query_crt_math_handle_exception_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site) {{ switch (target) {{ case 0x32ece9u: run_32ece9(v); break; default: dispatch(v, target, site, false); break; }} }})', 'direct': ('32ece9',), 'dispatched': ('32e511', '32e7b5', '32e9a2', '32e9ca', '32e9f7')},
    '20d60': {'pin': '8d9b8e7f36180e247f52946b1702e0017741649ae2d014e54dbcb50f70637d2c', 'unit': ('#include "halo2/source_lens_query_tu15.hpp"', '#include "halo2/source_lens_draw_tu15.hpp"'), 'include': '#include "rendering/effects/native_tu15_lens_query_sample_occlusion_factor.hpp"\n', 'bridge': 'halo2::native_lens_query_sample_occlusion_factor_detail::bridge(s, [](auto &v) {{ {reference}(v); }})', 'direct': (), 'dispatched': ()},
    '48af0': {'pin': 'a46268088754dd5f46f0a675563fe5cd8583f533bb135f9e42e0f89a3af95f75', 'unit': ('#include "halo2/source_lens_query_tu15.hpp"', '#include "halo2/source_lens_draw_tu15.hpp"'), 'include': '#include "rendering/effects/native_tu15_lens_query_project_world_point_to_viewport.hpp"\n', 'bridge': 'halo2::native_lens_query_project_world_point_to_viewport_detail::bridge(s, [](auto &v) {{ {reference}(v); }})', 'direct': (), 'dispatched': ()},
    '20750': {'pin': '6c92a594b5707b10d1e54d94c477b3bd472ecfb8fbb234b83b9adf73026bea0f', 'unit': '#include "halo2/source_lens_query_tu15.hpp"', 'include': '#include "rendering/effects/native_tu15_lens_query_update_occlusion_queries.hpp"\n', 'bridge': 'halo2::native_lens_query_update_occlusion_queries_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site) {{ switch (target) {{ case 0x20e30u: run_20e30(v); break; case 0x32cc0cu: run_32cc0c(v); break; case 0x402710u: run_402710(v); break; default: dispatch(v, target, site, false); break; }} }})', 'direct': ('20e30', '32cc0c', '402710'), 'dispatched': ()},
    '2e520': {'pin': 'db62d2c3ae1ccfc2302e7a7c9b65ed09827af012763048e6c1513734d9573e02', 'unit': '#include "halo2/source_lens_query_tu15.hpp"', 'include': '#include "rendering/effects/native_tu15_lens_query_issue_occlusion_quad.hpp"\n', 'bridge': 'halo2::native_lens_query_issue_occlusion_quad_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site) {{ switch (target) {{ case 0x32b199u: run_32b199(v); break; case 0x405560u: run_405560(v); break; case 0x40b080u: run_40b080(v); break; case 0x48af0u: run_48af0(v); break; default: dispatch(v, target, site, false); break; }} }})', 'direct': ('32b199', '405560', '40b080', '48af0'), 'dispatched': ('404bc0',)},
    # Round 30 Unit 4: campaign_environment (18 owners)
    '381010': {'pin': '91cc97f4d1786e38cf624c53ac837042361d0beae7a5b5ff62475195af016206', 'unit': '#include "halo2/source_campaign_environment_tu15.hpp"', 'include': '#include "campaign/native_tu15_campaign_environment_init_pi_constant.hpp"\n', 'bridge': 'halo2::native_campaign_environment_init_pi_constant_detail::bridge(s, [](auto &v) {{ {reference}(v); }})', 'direct': (), 'dispatched': ()},
    '3811b0': {'pin': 'e4d669b85b74afca089d35ecda6d51ba1c9962a28cf829d589677f46f7275dae', 'unit': '#include "halo2/source_campaign_environment_tu15.hpp"', 'include': '#include "campaign/native_tu15_campaign_environment_init_one_constant.hpp"\n', 'bridge': 'halo2::native_campaign_environment_init_one_constant_detail::bridge(s, [](auto &v) {{ {reference}(v); }})', 'direct': (), 'dispatched': ()},
    '1378b0': {'pin': 'fc0d94b3074aad06027fcc33a5e713b118a10bda3b2a5458966d65a01727a235', 'unit': '#include "halo2/source_campaign_environment_tu15.hpp"', 'include': '#include "campaign/native_tu15_campaign_environment_detach_controllers.hpp"\n', 'bridge': 'halo2::native_campaign_environment_detach_controllers_detail::bridge(s, [](auto &v) {{ {reference}(v); }})', 'direct': (), 'dispatched': ()},
    '1378c0': {'pin': 'b2cc834eac8dbf2df231a5f4918685f704cfe38a7065c9b69be5a3462e2e998a', 'unit': ('#include "halo2/source_campaign_environment_tu15.hpp"', '#include "halo2/source_campaign_activation_tu15.hpp"'), 'include': '#include "campaign/native_tu15_campaign_environment_reset_controllers.hpp"\n', 'bridge': 'halo2::native_campaign_environment_reset_controllers_detail::bridge(s, [](auto &v) {{ {reference}(v); }})', 'direct': (), 'dispatched': ()},
    '1343b0': {'pin': '3df1d88cb005243dafc67e727997a4b776290cd6f955609cd66bd117fed6ced0', 'unit': '#include "halo2/source_campaign_environment_tu15.hpp"', 'include': '#include "campaign/native_tu15_campaign_environment_lookup_fog_palette.hpp"\n', 'bridge': 'halo2::native_campaign_environment_lookup_fog_palette_detail::bridge(s, [](auto &v) {{ {reference}(v); }})', 'direct': (), 'dispatched': ()},
    '137800': {'pin': '05a8f1aece034024b0097e1df37531db00397d744341aaa0dc7bc91f9fa19794', 'unit': '#include "halo2/source_campaign_environment_tu15.hpp"', 'include': '#include "campaign/native_tu15_campaign_environment_find_controller.hpp"\n', 'bridge': 'halo2::native_campaign_environment_find_controller_detail::bridge(s, [](auto &v) {{ {reference}(v); }})', 'direct': (), 'dispatched': ()},
    '137bf0': {'pin': 'fff36336902dd2dd3213c1680a71d3d270eec2bd2680812a773dd566866f8f7d', 'unit': '#include "halo2/source_campaign_environment_tu15.hpp"', 'include': '#include "campaign/native_tu15_campaign_environment_start_controller_linear.hpp"\n', 'bridge': 'halo2::native_campaign_environment_start_controller_linear_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site) {{ switch (target) {{ case 0x137800u: run_137800(v); break; default: dispatch(v, target, site, false); break; }} }})', 'direct': ('137800',), 'dispatched': ()},
    '137c60': {'pin': '70fa265e67fc1e71de87cf094070aaa47eb6a00048f7ff8d3b8c8b163764d690', 'unit': '#include "halo2/source_campaign_environment_tu15.hpp"', 'include': '#include "campaign/native_tu15_campaign_environment_start_controller_eased.hpp"\n', 'bridge': 'halo2::native_campaign_environment_start_controller_eased_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site) {{ switch (target) {{ case 0x137bf0u: run_137bf0(v); break; default: dispatch(v, target, site, false); break; }} }})', 'direct': ('137bf0',), 'dispatched': ()},
    '137730': {'pin': 'f83aa110abb7095bbd4658bdaedb0c554eba954ce57187c74f2f6a891307b668', 'unit': '#include "halo2/source_campaign_environment_tu15.hpp"', 'include': '#include "campaign/native_tu15_campaign_environment_cosine_ease.hpp"\n', 'bridge': 'halo2::native_campaign_environment_cosine_ease_detail::bridge(s, [](auto &v) {{ {reference}(v); }})', 'direct': (), 'dispatched': ()},
    '1378e0': {'pin': '5af6efb6d379ada1d7c20fc8c96399ba42ac62af332160c34c24c3267550da84', 'unit': '#include "halo2/source_campaign_environment_tu15.hpp"', 'include': '#include "campaign/native_tu15_campaign_environment_update_controllers.hpp"\n', 'bridge': 'halo2::native_campaign_environment_update_controllers_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site) {{ switch (target) {{ case 0x137730u: run_137730(v); break; default: dispatch(v, target, site, false); break; }} }})', 'direct': ('137730',), 'dispatched': ()},
    '137ac0': {'pin': '51409e6147c4ccd94fd344c948e38b20798f0d42cbc3574cf9a588b10852d6f5', 'unit': '#include "halo2/source_campaign_environment_tu15.hpp"', 'include': '#include "campaign/native_tu15_campaign_environment_eval_controller.hpp"\n', 'bridge': 'halo2::native_campaign_environment_eval_controller_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site) {{ switch (target) {{ case 0x137ac0u: run_137ac0(v); break; default: dispatch(v, target, site, false); break; }} }})', 'direct': ('137ac0',), 'dispatched': ('13de70', '13e670')},
    '14de90': {'pin': '978f34018166c4d805a8ca2308fe8ff75d6d30f1d6129cb01f72214e2311286e', 'unit': '#include "halo2/source_campaign_environment_tu15.hpp"', 'include': '#include "campaign/native_tu15_campaign_environment_query_cluster_fog_color.hpp"\n', 'bridge': 'halo2::native_campaign_environment_query_cluster_fog_color_detail::bridge(s, [](auto &v) {{ {reference}(v); }})', 'direct': (), 'dispatched': ()},
    '1310f0': {'pin': 'f30ca238cf7def2eb9043463316ef632fa7599a6963f6bf9c3d67ed39fe11185', 'unit': '#include "halo2/source_campaign_environment_tu15.hpp"', 'include': '#include "campaign/native_tu15_campaign_environment_evaluate_fog_state.hpp"\n', 'bridge': 'halo2::native_campaign_environment_evaluate_fog_state_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site) {{ switch (target) {{ case 0x131ac0u: run_131ac0(v); break; case 0x1329b0u: run_1329b0(v); break; case 0x132cd0u: run_132cd0(v); break; case 0x1330e0u: run_1330e0(v); break; case 0x1336c0u: run_1336c0(v); break; case 0x1338f0u: run_1338f0(v); break; default: dispatch(v, target, site, false); break; }} }})', 'direct': ('131ac0', '1329b0', '132cd0', '1330e0', '1336c0', '1338f0'), 'dispatched': ()},
    '1329b0': {'pin': '9e75c4cc886ee837f0df8dd0d1713f5442929d16fa37310d430910969aaa7b56', 'unit': '#include "halo2/source_campaign_environment_tu15.hpp"', 'include': '#include "campaign/native_tu15_campaign_environment_select_planar_fog.hpp"\n', 'bridge': 'halo2::native_campaign_environment_select_planar_fog_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site) {{ switch (target) {{ case 0x1343b0u: run_1343b0(v); break; default: dispatch(v, target, site, false); break; }} }})', 'direct': ('1343b0',), 'dispatched': ()},
    '132cd0': {'pin': '27b22179e48b82d491b8a0914b9b40121ffcd26fc8260c48ca92f7d1ea0f37cc', 'unit': '#include "halo2/source_campaign_environment_tu15.hpp"', 'include': '#include "campaign/native_tu15_campaign_environment_clamp_fog_parameters.hpp"\n', 'bridge': 'halo2::native_campaign_environment_clamp_fog_parameters_detail::bridge(s, [](auto &v) {{ {reference}(v); }})', 'direct': (), 'dispatched': ()},
    '1330e0': {'pin': '2cdcc88d4afe6b3ca8d406f6f2fbac055936ec76a6eb52340c3dca35ec2cffc4', 'unit': '#include "halo2/source_campaign_environment_tu15.hpp"', 'include': '#include "campaign/native_tu15_campaign_environment_blend_fog_layers.hpp"\n', 'bridge': 'halo2::native_campaign_environment_blend_fog_layers_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site) {{ dispatch(v, target, site, false); }})', 'direct': (), 'dispatched': ('171070',)},
    '1336c0': {'pin': '8a937785ab5b211d317b8199bb4347ec2eb878df9cfb372d98a2dd71f98d42ab', 'unit': '#include "halo2/source_campaign_environment_tu15.hpp"', 'include': '#include "campaign/native_tu15_campaign_environment_clamp_patchy_fog.hpp"\n', 'bridge': 'halo2::native_campaign_environment_clamp_patchy_fog_detail::bridge(s, [](auto &v) {{ {reference}(v); }})', 'direct': (), 'dispatched': ()},
    '1338f0': {'pin': '0f9b48dc49a3ba4a72cbcb82c363901ac46e25c8c6604fcbca5651682d396b86', 'unit': '#include "halo2/source_campaign_environment_tu15.hpp"', 'include': '#include "campaign/native_tu15_campaign_environment_classify_fog_mode.hpp"\n', 'bridge': 'halo2::native_campaign_environment_classify_fog_mode_detail::bridge(s, [](auto &v) {{ {reference}(v); }})', 'direct': (), 'dispatched': ()},
    # Round 30 Unit 6: campaign_ai_object_callbacks (22 owners)
    '267a40': {'pin': '571e2c91cc366fe98fd85694ee22cbe521d4338080cc7413b432c19cd111aa57', 'unit': '#include "halo2/source_campaign_ai_object_callbacks_tu15.hpp"', 'include': '#include "campaign/ai/native_tu15_ai_object_callbacks_handles_equal.hpp"\n', 'bridge': 'halo2::native_ai_object_callbacks_handles_equal_detail::bridge(s, [](auto &v) {{ {reference}(v); }})', 'direct': (), 'dispatched': ()},
    '1b92d0': {'pin': 'a5580a28fb6c3e1f82fa992cf0695a230b37977c4106950e134871febc1c3860', 'unit': '#include "halo2/source_campaign_ai_object_callbacks_tu15.hpp"', 'include': '#include "campaign/ai/native_tu15_ai_object_callbacks_query_grenade_danger_radius.hpp"\n', 'bridge': 'halo2::native_ai_object_callbacks_query_grenade_danger_radius_detail::bridge(s, [](auto &v) {{ {reference}(v); }})', 'direct': (), 'dispatched': ()},
    '1bec60': {'pin': '62314c21f47f4e4379794e5448752e4eebac14caad4ae5c4c2151ed2d2a7b0cb', 'unit': '#include "halo2/source_campaign_ai_object_callbacks_tu15.hpp"', 'include': '#include "campaign/ai/native_tu15_ai_object_callbacks_point_in_firing_position_set.hpp"\n', 'bridge': 'halo2::native_ai_object_callbacks_point_in_firing_position_set_detail::bridge(s, [](auto &v) {{ {reference}(v); }})', 'direct': (), 'dispatched': ()},
    'ce260': {'pin': 'fc64be948e5e503bef19455f46fd6cc9ff4629b0630518c12fbbd7784351b9fa', 'unit': '#include "halo2/source_campaign_ai_object_callbacks_tu15.hpp"', 'include': '#include "campaign/ai/native_tu15_ai_object_callbacks_find_unit_active_weapon.hpp"\n', 'bridge': 'halo2::native_ai_object_callbacks_find_unit_active_weapon_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site) {{ switch (target) {{ case 0xce260u: run_ce260(v); break; default: dispatch(v, target, site, false); break; }} }})', 'direct': ('ce260',), 'dispatched': ()},
    'e77d0': {'pin': '80db7c16416307c3732a2625426b770a741895d7a3a22d0724ba127cb028d293', 'unit': '#include "halo2/source_campaign_ai_object_callbacks_tu15.hpp"', 'include': '#include "campaign/ai/native_tu15_ai_object_callbacks_resolve_unit_or_vehicle_weapon.hpp"\n', 'bridge': 'halo2::native_ai_object_callbacks_resolve_unit_or_vehicle_weapon_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site) {{ switch (target) {{ case 0xce260u: run_ce260(v); break; default: dispatch(v, target, site, false); break; }} }})', 'direct': ('ce260',), 'dispatched': ()},
    '268490': {'pin': '6807f4f71c6adf4e02f142b36345d46f5ec7b85e4c8f228d73998b05b11efc44', 'unit': '#include "halo2/source_campaign_ai_object_callbacks_tu15.hpp"', 'include': '#include "campaign/ai/native_tu15_ai_object_callbacks_score_firing_positions_by_time.hpp"\n', 'bridge': 'halo2::native_ai_object_callbacks_score_firing_positions_by_time_detail::bridge(s, [](auto &v) {{ {reference}(v); }})', 'direct': (), 'dispatched': ()},
    '268810': {'pin': '3de8fe3f69c4e52fbfd1d22d30e18ea4ca796b9618b0a0a8a678c7f594cac3d8', 'unit': '#include "halo2/source_campaign_ai_object_callbacks_tu15.hpp"', 'include': '#include "campaign/ai/native_tu15_ai_object_callbacks_weight_positions_by_facing_dot.hpp"\n', 'bridge': 'halo2::native_ai_object_callbacks_weight_positions_by_facing_dot_detail::bridge(s, [](auto &v) {{ {reference}(v); }})', 'direct': (), 'dispatched': ()},
    '268880': {'pin': '837bb45915763c1b3167c114e549ff9f27ec3ae8709bfd45cd68d44511f5b241', 'unit': '#include "halo2/source_campaign_ai_object_callbacks_tu15.hpp"', 'include': '#include "campaign/ai/native_tu15_ai_object_callbacks_score_positions_by_distance_bands.hpp"\n', 'bridge': 'halo2::native_ai_object_callbacks_score_positions_by_distance_bands_detail::bridge(s, [](auto &v) {{ {reference}(v); }})', 'direct': (), 'dispatched': ()},
    '268a70': {'pin': '62681706295ca848a641172bac7cee93869f5438592b23d21d432159371f0528', 'unit': '#include "halo2/source_campaign_ai_object_callbacks_tu15.hpp"', 'include': '#include "campaign/ai/native_tu15_ai_object_callbacks_score_positions_by_openness.hpp"\n', 'bridge': 'halo2::native_ai_object_callbacks_score_positions_by_openness_detail::bridge(s, [](auto &v) {{ {reference}(v); }})', 'direct': (), 'dispatched': ()},
    '268ae0': {'pin': 'bc09f7f1254d5208fbb8556b5173342d2a833585cf3152a41d3d91203e2a4ca4', 'unit': '#include "halo2/source_campaign_ai_object_callbacks_tu15.hpp"', 'include': '#include "campaign/ai/native_tu15_ai_object_callbacks_score_positions_by_enemy_proximity.hpp"\n', 'bridge': 'halo2::native_ai_object_callbacks_score_positions_by_enemy_proximity_detail::bridge(s, [](auto &v) {{ {reference}(v); }})', 'direct': (), 'dispatched': ()},
    '269940': {'pin': '59030881a56936e672c01b58ccca4cee1e8fc72388b3c01389d75d78f4b2d160', 'unit': '#include "halo2/source_campaign_ai_object_callbacks_tu15.hpp"', 'include': '#include "campaign/ai/native_tu15_ai_object_callbacks_score_cover_recent_fire.hpp"\n', 'bridge': 'halo2::native_ai_object_callbacks_score_cover_recent_fire_detail::bridge(s, [](auto &v) {{ {reference}(v); }})', 'direct': (), 'dispatched': ()},
    '269a60': {'pin': '4d4fd33d4f006d6dab97f2036e09f790d175181aeea537e8bd1a3788146c262f', 'unit': '#include "halo2/source_campaign_ai_object_callbacks_tu15.hpp"', 'include': '#include "campaign/ai/native_tu15_ai_object_callbacks_score_cover_stance_table.hpp"\n', 'bridge': 'halo2::native_ai_object_callbacks_score_cover_stance_table_detail::bridge(s, [](auto &v) {{ {reference}(v); }})', 'direct': (), 'dispatched': ()},
    '269b60': {'pin': '88a16e85ed7fe9e54d27a69f221b1b8fcb5bd5a5286381e9cf089823de84c69f', 'unit': '#include "halo2/source_campaign_ai_object_callbacks_tu15.hpp"', 'include': '#include "campaign/ai/native_tu15_ai_object_callbacks_score_cover_height_table.hpp"\n', 'bridge': 'halo2::native_ai_object_callbacks_score_cover_height_table_detail::bridge(s, [](auto &v) {{ {reference}(v); }})', 'direct': (), 'dispatched': ()},
    '269bf0': {'pin': 'ed8de3c27d49881fdea1569f99ba30dc708d1176a9b1e478c9eb308d9478cb8c', 'unit': '#include "halo2/source_campaign_ai_object_callbacks_tu15.hpp"', 'include': '#include "campaign/ai/native_tu15_ai_object_callbacks_score_cover_combat_range.hpp"\n', 'bridge': 'halo2::native_ai_object_callbacks_score_cover_combat_range_detail::bridge(s, [](auto &v) {{ {reference}(v); }})', 'direct': (), 'dispatched': ()},
    '269ca0': {'pin': '51ac3edc1c9945a394bd867aaaa3ce61bd14ba118184290593f88586e75d716b', 'unit': '#include "halo2/source_campaign_ai_object_callbacks_tu15.hpp"', 'include': '#include "campaign/ai/native_tu15_ai_object_callbacks_score_cover_crouch_bonus.hpp"\n', 'bridge': 'halo2::native_ai_object_callbacks_score_cover_crouch_bonus_detail::bridge(s, [](auto &v) {{ {reference}(v); }})', 'direct': (), 'dispatched': ()},
    '2a7450': {'pin': 'c2ec231158c9975a1d85848c3c280a0cc8feef2451228620092666511861a1c8', 'unit': '#include "halo2/source_campaign_ai_object_callbacks_tu15.hpp"', 'include': '#include "campaign/ai/native_tu15_ai_object_callbacks_compute_edge_normal_2d.hpp"\n', 'bridge': 'halo2::native_ai_object_callbacks_compute_edge_normal_2d_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site) {{ dispatch(v, target, site, false); }})', 'direct': (), 'dispatched': ('30bd0',)},
    '271790': {'pin': '04a54d9b1fd3a110f3b88a7c429d949e7655df142147749ea5b9325aada384ee', 'unit': '#include "halo2/source_campaign_ai_object_callbacks_tu15.hpp"', 'include': '#include "campaign/ai/native_tu15_ai_object_callbacks_classify_firing_arc.hpp"\n', 'bridge': 'halo2::native_ai_object_callbacks_classify_firing_arc_detail::bridge(s, [](auto &v) {{ {reference}(v); }})', 'direct': (), 'dispatched': ()},
    '2a74c0': {'pin': '07e6c64cdac647e97aaca9fc48cfd4068dd2fc324f5827392e290c1d48de43f2', 'unit': '#include "halo2/source_campaign_ai_object_callbacks_tu15.hpp"', 'include': '#include "campaign/ai/native_tu15_ai_object_callbacks_project_to_nav_edge.hpp"\n', 'bridge': 'halo2::native_ai_object_callbacks_project_to_nav_edge_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site) {{ switch (target) {{ case 0x2a7450u: run_2a7450(v); break; default: dispatch(v, target, site, false); break; }} }})', 'direct': ('2a7450',), 'dispatched': ('218a40', '30bd0')},
    '268510': {'pin': 'be35bc769b717507144ac77f6550fd90781c202fdeb548b07a0abf4962bac15c', 'unit': '#include "halo2/source_campaign_ai_object_callbacks_tu15.hpp"', 'include': '#include "campaign/ai/native_tu15_ai_object_callbacks_score_firing_positions.hpp"\n', 'bridge': 'halo2::native_ai_object_callbacks_score_firing_positions_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site) {{ switch (target) {{ case 0x1bec60u: run_1bec60(v); break; default: dispatch(v, target, site, false); break; }} }})', 'direct': ('1bec60',), 'dispatched': ('26c850',)},
    '268140': {'pin': '85736047e1cd3c035b87ef4a81ec06983b8c0363b4cc4e79efcea00dbc16409f', 'unit': '#include "halo2/source_campaign_ai_object_callbacks_tu15.hpp"', 'include': '#include "campaign/ai/native_tu15_ai_object_callbacks_update_cover_positions.hpp"\n', 'bridge': 'halo2::native_ai_object_callbacks_update_cover_positions_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site) {{ switch (target) {{ case 0x2a74c0u: run_2a74c0(v); break; default: dispatch(v, target, site, false); break; }} }})', 'direct': ('2a74c0',), 'dispatched': ('218780', '218960', '218a40', '2762a0')},
    '268bb0': {'pin': '8269b81f6c17d6c69ae0c8d2b882c0bdb2edca3e6a5b7bcde606a83f440030d0', 'unit': '#include "halo2/source_campaign_ai_object_callbacks_tu15.hpp"', 'include': '#include "campaign/ai/native_tu15_ai_object_callbacks_score_weapon_range_and_los.hpp"\n', 'bridge': 'halo2::native_ai_object_callbacks_score_weapon_range_and_los_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site) {{ switch (target) {{ case 0xe77d0u: run_e77d0(v); break; default: dispatch(v, target, site, false); break; }} }})', 'direct': ('e77d0',), 'dispatched': ('1ea1d0', '1ed530', '27c710', 'd2b60', 'd2bd0')},
    '268fa0': {'pin': '877982269f52deb099f1966ab7e9ad8779dbdbfd572f57525b248253c190f13f', 'unit': '#include "halo2/source_campaign_ai_object_callbacks_tu15.hpp"', 'include': '#include "campaign/ai/native_tu15_ai_object_callbacks_score_cover_and_threats.hpp"\n', 'bridge': 'halo2::native_ai_object_callbacks_score_cover_and_threats_detail::bridge(s, [](auto &v) {{ {reference}(v); }}, [](auto &v, std::uint32_t target, std::uint32_t site) {{ switch (target) {{ case 0x1b92d0u: run_1b92d0(v); break; case 0x271790u: run_271790(v); break; default: dispatch(v, target, site, false); break; }} }})', 'direct': ('1b92d0', '271790'), 'dispatched': ('1e7810', '1ed4f0', 'bbe00')},
    '22ac50': dict(
        pin='2e611616c206c56e0359519c87d4c45eddbfab47ca8c8b22b72ac1f5c941a47e',
        unit='#include "halo2/source_effect_particle_frame_tu15.hpp"',
        include='#include "rendering/effects/native_tu15_effect_particle_frame_read_emitter_param_6c.hpp"\n',
        bridge='halo2::native_effect_particle_frame_read_emitter_param_6c_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '22ac60': dict(
        pin='d40f4c6c8a0635efae57542f6114d1c7cb890e0cb5d58f2eaf64dc12edd5c4e7',
        unit='#include "halo2/source_effect_particle_frame_tu15.hpp"',
        include='#include "rendering/effects/native_tu15_effect_particle_frame_read_emitter_param_70.hpp"\n',
        bridge='halo2::native_effect_particle_frame_read_emitter_param_70_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '22ac70': dict(
        pin='601c739c142e0772e2d6f03bf28053629786b052feef74eb35dd93ade983a65e',
        unit='#include "halo2/source_effect_particle_frame_tu15.hpp"',
        include='#include "rendering/effects/native_tu15_effect_particle_frame_read_emitter_param_74.hpp"\n',
        bridge='halo2::native_effect_particle_frame_read_emitter_param_74_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '22ac80': dict(
        pin='f4fa5ffc8a623e0b39a22d168040b36287297868ec56ebe3faea41634197cac6',
        unit='#include "halo2/source_effect_particle_frame_tu15.hpp"',
        include='#include "rendering/effects/native_tu15_effect_particle_frame_read_emitter_param_78.hpp"\n',
        bridge='halo2::native_effect_particle_frame_read_emitter_param_78_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '22acc0': dict(
        pin='5a9fe78a64c7bd205b1489a314a782ff33959087166f8d99abadefdf8448c6b4',
        unit='#include "halo2/source_effect_particle_frame_tu15.hpp"',
        include='#include "rendering/effects/native_tu15_effect_particle_frame_read_emitter_param_7c.hpp"\n',
        bridge='halo2::native_effect_particle_frame_read_emitter_param_7c_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '22acd0': dict(
        pin='03bc3dea9cbc2ba18c71387259f8f7b86be47fb351d9ce8ef5a8269d94014e8a',
        unit='#include "halo2/source_effect_particle_frame_tu15.hpp"',
        include='#include "rendering/effects/native_tu15_effect_particle_frame_read_emitter_param_80.hpp"\n',
        bridge='halo2::native_effect_particle_frame_read_emitter_param_80_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '22b6e0': dict(
        pin='d35ab14ea4155adb6da37b980088077f6f22d5250e8d67331c6f5abc3c98d7a6',
        unit='#include "halo2/source_effect_particle_frame_tu15.hpp"',
        include='#include "rendering/effects/native_tu15_effect_particle_frame_read_emitter_param_60.hpp"\n',
        bridge='halo2::native_effect_particle_frame_read_emitter_param_60_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '22b6f0': dict(
        pin='230f8c0a91db25ece6c6427a5f5c14360173fe17e60b8c8d0725e66094a297e5',
        unit='#include "halo2/source_effect_particle_frame_tu15.hpp"',
        include='#include "rendering/effects/native_tu15_effect_particle_frame_read_emitter_param_64.hpp"\n',
        bridge='halo2::native_effect_particle_frame_read_emitter_param_64_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '22b700': dict(
        pin='5ea8afcee4ac5b2bdb34375d26999c12923decee9c7b6fcff194da99d5b19b95',
        unit='#include "halo2/source_effect_particle_frame_tu15.hpp"',
        include='#include "rendering/effects/native_tu15_effect_particle_frame_read_emitter_param_68.hpp"\n',
        bridge='halo2::native_effect_particle_frame_read_emitter_param_68_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '22ad20': dict(
        pin='9f74f1f0345fef5342c3cee7e655c373659d0a8cf7a4d24a84efebff1c7136f9',
        unit='#include "halo2/source_effect_particle_frame_tu15.hpp"',
        include='#include "rendering/effects/native_tu15_effect_particle_frame_test_emitter_flag_bit14.hpp"\n',
        bridge='halo2::native_effect_particle_frame_test_emitter_flag_bit14_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '22ad30': dict(
        pin='b29a5bc9c9b5dc2ad2ece5d017a8829256ffdae06e38f94c11f8e5b45683d705',
        unit='#include "halo2/source_effect_particle_frame_tu15.hpp"',
        include='#include "rendering/effects/native_tu15_effect_particle_frame_test_emitter_flag_bit9.hpp"\n',
        bridge='halo2::native_effect_particle_frame_test_emitter_flag_bit9_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '22ad40': dict(
        pin='e4bc61a55133d3fe6a51f5031c7bf237a47f13b6125f64e030196c6a8572f67b',
        unit=('#include "halo2/source_effect_particle_frame_tu15.hpp"', '#include "halo2/death_cycle_runtime_tu15.hpp"'),
        include='#include "rendering/effects/native_tu15_effect_particle_frame_test_emitter_flag_bit7.hpp"\n',
        bridge='halo2::native_effect_particle_frame_test_emitter_flag_bit7_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '22ad50': dict(
        pin='0bf8e5a3fcca9f3895520b82ca3d0a0b9fa0bc296fc70353f6f19d70dbe6d9d4',
        unit=('#include "halo2/source_effect_particle_frame_tu15.hpp"', '#include "halo2/death_cycle_runtime_tu15.hpp"'),
        include='#include "rendering/effects/native_tu15_effect_particle_frame_test_emitter_flag_bit8.hpp"\n',
        bridge='halo2::native_effect_particle_frame_test_emitter_flag_bit8_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '22b750': dict(
        pin='cbabc82026bcefdea100236b1d65f5cb82a5e9bceb79bb7df99c46a985ff7aed',
        unit='#include "halo2/source_effect_particle_frame_tu15.hpp"',
        include='#include "rendering/effects/native_tu15_effect_particle_frame_test_emitter_flag_bit10.hpp"\n',
        bridge='halo2::native_effect_particle_frame_test_emitter_flag_bit10_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '22b760': dict(
        pin='0abdd0c5891699fc8429d793fd1f8388a92a1bba3aeb928542df694aabb0d737',
        unit='#include "halo2/source_effect_particle_frame_tu15.hpp"',
        include='#include "rendering/effects/native_tu15_effect_particle_frame_test_emitter_flag_bit11.hpp"\n',
        bridge='halo2::native_effect_particle_frame_test_emitter_flag_bit11_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '22b780': dict(
        pin='204ce114dd3aedaa4e892f0e5dc60fcfe8a479040aeb77b6c1172dee5354ad4a',
        unit='#include "halo2/source_effect_particle_frame_tu15.hpp"',
        include='#include "rendering/effects/native_tu15_effect_particle_frame_push_unit_scale_x87.hpp"\n',
        bridge='halo2::native_effect_particle_frame_push_unit_scale_x87_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '22c480': dict(
        pin='e70171c8bc633d6543a2416cea9d80145cfc644297b2a081583ab4aff74d03b9',
        unit='#include "halo2/source_effect_particle_frame_tu15.hpp"',
        include='#include "rendering/effects/native_tu15_effect_particle_frame_reset_render_counters.hpp"\n',
        bridge='halo2::native_effect_particle_frame_reset_render_counters_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '17ba10': dict(
        pin='439e654203bd00e6bfef4f5f37dcaace87e4433a20040be85631ab9bf6189a3f',
        unit=('#include "halo2/source_effect_particle_frame_tu15.hpp"', '#include "halo2/death_cycle_runtime_tu15.hpp"'),
        include='#include "rendering/effects/native_tu15_effect_particle_frame_clear_effect_event_slot.hpp"\n',
        bridge='halo2::native_effect_particle_frame_clear_effect_event_slot_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '148de0': dict(
        pin='b9a0ec7e80d6af68bb3512b7c03c7b900b9e5049a67b2b5d34725518bd4f1bf1',
        unit=('#include "halo2/source_effect_particle_frame_tu15.hpp"', '#include "halo2/source_combat_action_tu15.hpp"', '#include "halo2/source_map_world_support_tu15.hpp"'),
        include='#include "rendering/effects/native_tu15_effect_particle_frame_sample_unit_direction_table.hpp"\n',
        bridge='halo2::native_effect_particle_frame_sample_unit_direction_table_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '17de10': dict(
        pin='1509fa92dc6f4dc03482d0a58494e14dd40539a9e55773c08de56cf7983921ff',
        unit='#include "halo2/source_effect_particle_frame_tu15.hpp"',
        include='#include "rendering/effects/native_tu15_effect_particle_frame_unlink_effect_event_and_clear.hpp"\n',
        bridge='halo2::native_effect_particle_frame_unlink_effect_event_and_clear_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v,std::uint32_t target,std::uint32_t){{switch(target){{case 0x177fa0u:run_177fa0(v);break;case 0x17ba10u:run_17ba10(v);break;default:break;}}}})',
        direct=('177fa0', '17ba10'), dispatched=()),
    '16e940': dict(
        pin='5b74bbd7be9e3a297211f0c2981ea93dbf4a0fb4048848d7bb797961a5b788b9',
        unit=('#include "halo2/source_effect_particle_frame_tu15.hpp"', '#include "halo2/source_ai_frame_tu15.hpp"'),
        include='#include "rendering/effects/native_tu15_effect_particle_frame_lookup_datum_slot_by_handle.hpp"\n',
        bridge='halo2::native_effect_particle_frame_lookup_datum_slot_by_handle_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '178290': dict(
        pin='57d11cdd552df31b376610c3ef25f2f91937a03efc436cc50b38a4e17066da70',
        unit=('#include "halo2/source_effect_particle_frame_tu15.hpp"', '#include "halo2/death_cycle_runtime_tu15.hpp"'),
        include='#include "rendering/effects/native_tu15_effect_particle_frame_clear_event_particle_list.hpp"\n',
        bridge='halo2::native_effect_particle_frame_clear_event_particle_list_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v,std::uint32_t target,std::uint32_t){{switch(target){{case 0x2519f0u:run_2519f0(v);break;default:break;}}}})',
        direct=('2519f0',), dispatched=()),
    '2502b0': dict(
        pin=('b4ebfc62182f1a08d9a8bfdf0f86785a74bbd9ac5c152b7f1801f50366a13a1e', '2e336d057755aa42290514699e0c47bbb7b80dd9bffb3b15d796d740785d891e'),
        unit=('#include "halo2/source_effect_particle_frame_tu15.hpp"', '#include "halo2/death_cycle_runtime_tu15.hpp"'),
        include='#include "rendering/effects/native_tu15_effect_particle_frame_spawn_particle_impact_effect.hpp"\n',
        bridge=('halo2::native_effect_particle_frame_spawn_particle_impact_effect_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v,std::uint32_t target,std::uint32_t site){{switch(target){{case 0x178e30u:run_178e30(v);break;case 0x2501c0u:run_2501c0(v);break;case 0x250220u:run_250220(v);break;default:dispatch(v,target,site,false);break;}}}})', 'halo2::native_effect_particle_frame_spawn_particle_impact_effect_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v,std::uint32_t target,std::uint32_t){{switch(target){{case 0x178e30u:run_178e30(v);break;case 0x1798e0u:run_1798e0(v);break;case 0x2501c0u:run_2501c0(v);break;case 0x250220u:run_250220(v);break;default:break;}}}})'),
        direct=(('178e30', '2501c0', '250220'), ('178e30', '1798e0', '2501c0', '250220')), dispatched=(('1798e0',), ())),
    '250310': dict(
        pin=('4ed72c58cc66306d6d41e43c0df75e5fadfaed4ae6ff6740f68f639705806c16', '3b7f60f67e6865efdc41e01e65c153a2697bdca1de09287e114f3c7b0c1d2250'),
        unit=('#include "halo2/source_effect_particle_frame_tu15.hpp"', '#include "halo2/death_cycle_runtime_tu15.hpp"'),
        include='#include "rendering/effects/native_tu15_effect_particle_frame_play_particle_impact_sound.hpp"\n',
        bridge=('halo2::native_effect_particle_frame_play_particle_impact_sound_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v,std::uint32_t target,std::uint32_t site){{switch(target){{case 0x18bbc0u:run_18bbc0(v);break;case 0x2501c0u:run_2501c0(v);break;default:dispatch(v,target,site,false);break;}}}})', 'halo2::native_effect_particle_frame_play_particle_impact_sound_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v,std::uint32_t target,std::uint32_t site){{switch(target){{case 0x2501c0u:run_2501c0(v);break;default:dispatch(v,target,site,false);break;}}}})'),
        direct=(('18bbc0', '2501c0'), ('2501c0',)), dispatched=(('11e600', '18c3e0'), ('11e600', '18bbc0', '18c3e0'))),
    '2501c0': dict(
        pin='c0085e0428e82cc324926e0a0a32ad7fb9c0b6ca8d72fe9d3c589fdfc93a19d1',
        unit=('#include "halo2/source_effect_particle_frame_tu15.hpp"', '#include "halo2/death_cycle_runtime_tu15.hpp"'),
        include='#include "rendering/effects/native_tu15_effect_particle_frame_compute_particle_speed_clamped.hpp"\n',
        bridge='halo2::native_effect_particle_frame_compute_particle_speed_clamped_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '380e70': dict(
        pin='6d8a9ca16c82ff94e8a7607a31bb40de96b7c81b7657663822b78cca828237a5',
        unit='#include "halo2/source_effect_particle_frame_tu15.hpp"',
        include='#include "rendering/effects/native_tu15_effect_particle_frame_init_effect_render_globals.hpp"\n',
        bridge='halo2::native_effect_particle_frame_init_effect_render_globals_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '2c4110': dict(
        pin='4fbfb5c762dcba9829cdf3426195a53f9b8645812ad766cdcb0fc0e926deaf87',
        unit='#include "halo2/source_effect_particle_frame_tu15.hpp"',
        include='#include "rendering/effects/native_tu15_effect_particle_frame_build_particle_orientation_frame.hpp"\n',
        bridge='halo2::native_effect_particle_frame_build_particle_orientation_frame_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})',
        direct=(), dispatched=('122b60',)),
    '250380': dict(
        pin='b9458a2c80a7f0c08f172ac22f786c193244057d069ebbd140e8589fc260fc41',
        unit=('#include "halo2/source_effect_particle_frame_tu15.hpp"', '#include "halo2/death_cycle_runtime_tu15.hpp"'),
        include='#include "rendering/effects/native_tu15_effect_particle_frame_emit_particle_collision_decal.hpp"\n',
        bridge='halo2::native_effect_particle_frame_emit_particle_collision_decal_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v,std::uint32_t target,std::uint32_t site){{switch(target){{case 0x13a6b0u:run_13a6b0(v);break;case 0x2501c0u:run_2501c0(v);break;default:dispatch(v,target,site,false);break;}}}})',
        direct=('13a6b0', '2501c0'), dispatched=('11e600', '18af70')),
    '250220': dict(
        pin=('a8308c330ab342cf5159f5e72eb93010f6838b3aab6dc7d7b176362d93cf8a84', 'd047c6c03448375f7f190f71256db223b8243f201c94dd96e4427ded109528e2'),
        unit=('#include "halo2/source_effect_particle_frame_tu15.hpp"', '#include "halo2/death_cycle_runtime_tu15.hpp"'),
        include='#include "rendering/effects/native_tu15_effect_particle_frame_build_particle_impact_basis.hpp"\n',
        bridge=('halo2::native_effect_particle_frame_build_particle_impact_basis_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})', 'halo2::native_effect_particle_frame_build_particle_impact_basis_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v,std::uint32_t target,std::uint32_t site){{switch(target){{case 0x179230u:run_179230(v);break;default:dispatch(v,target,site,false);break;}}}})'),
        direct=((), ('179230',)), dispatched=(('122b60', '179230'), ('122b60',))),
    '11f9c0': dict(
        pin='79092a00d252ebf35f7871ae02b928f6027b42ca900907e0048e908eaa0c4327',
        unit='#include "halo2/source_effect_particle_frame_tu15.hpp"',
        include='#include "rendering/effects/native_tu15_effect_particle_frame_compute_perpendicular_vector.hpp"\n',
        bridge='halo2::native_effect_particle_frame_compute_perpendicular_vector_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '177fa0': dict(
        pin='50e56c7596e4438308ea806308acaeb947b7fef047cce5fdb48ebbb09abe2056',
        unit=('#include "halo2/source_effect_particle_frame_tu15.hpp"', '#include "halo2/death_cycle_runtime_tu15.hpp"'),
        include='#include "rendering/effects/native_tu15_effect_particle_frame_unlink_event_list_node.hpp"\n',
        bridge='halo2::native_effect_particle_frame_unlink_event_list_node_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '17ba50': dict(
        pin=('1e3dda4ca23cee7156d9eed59f5a3adb26cba65a252a73fdc2d63b9a04426ef8', '900f8ae686e4125422e8321726a8020f6f50b0050394408f6187b014269e6fe1', 'b150ee5ff1f12bf6b821c850498743e544ead1843f5c369ce99427d3fad958df'),
        unit=('#include "halo2/source_effect_particle_frame_tu15.hpp"', '#include "halo2/death_cycle_runtime_tu15.hpp"', '#include "halo2/source_combat_action_tu15.hpp"', 'void source_run_physics_live_support_tu15('),
        include='#include "rendering/effects/native_tu15_effect_particle_frame_resolve_event_location_basis.hpp"\n',
        bridge=('halo2::native_effect_particle_frame_resolve_event_location_basis_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v,std::uint32_t target,std::uint32_t site){{switch(target){{case 0x145560u:run_145560(v);break;case 0x17ddc0u:run_17ddc0(v);break;case 0x3eb10u:run_3eb10(v);break;default:dispatch(v,target,site,false);break;}}}})', 'halo2::native_effect_particle_frame_resolve_event_location_basis_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v,std::uint32_t target,std::uint32_t site){{switch(target){{case 0x17ddc0u:run_17ddc0(v);break;default:dispatch(v,target,site,false);break;}}}})', 'halo2::native_effect_particle_frame_resolve_event_location_basis_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v,std::uint32_t target,std::uint32_t site){{switch(target){{case 0x145560u:run_145560(v);break;case 0x3eb10u:run_3eb10(v);break;case 0x3ebc0u:run_3ebc0(v);break;default:dispatch(v,target,site,false);break;}}}})'),
        direct=(('145560', '17ddc0', '3eb10'), ('17ddc0',), ('145560', '3eb10', '3ebc0')), dispatched=(('3ebc0',), ('145560', '3eb10', '3ebc0'), ('17ddc0',))),
    '177020': dict(
        pin=('304f472b7e4a0d1e9f1c0099c2fff6bc1c22c6f995506cdd64c9ec2022e7f7a0', 'b5c0616ea771b327d854deb211cd51585e85cc5656bbff43989bb9a2fb2399c6'),
        unit=('#include "halo2/source_effect_particle_frame_tu15.hpp"', '#include "halo2/death_cycle_runtime_tu15.hpp"'),
        include='#include "rendering/effects/native_tu15_effect_particle_frame_delete_event_tree_recursive.hpp"\n',
        bridge=('halo2::native_effect_particle_frame_delete_event_tree_recursive_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v,std::uint32_t target,std::uint32_t){{switch(target){{case 0x16e8a0u:run_16e8a0(v);break;case 0x177020u:run_177020(v);break;case 0x177fa0u:run_177fa0(v);break;case 0x178290u:run_178290(v);break;case 0x17ba10u:run_17ba10(v);break;default:break;}}}})', 'halo2::native_effect_particle_frame_delete_event_tree_recursive_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v,std::uint32_t target,std::uint32_t site){{switch(target){{case 0x177020u:run_177020(v);break;case 0x177fa0u:run_177fa0(v);break;case 0x178290u:run_178290(v);break;case 0x17ba10u:run_17ba10(v);break;default:dispatch(v,target,site,false);break;}}}})'),
        direct=(('16e8a0', '177020', '177fa0', '178290', '17ba10'), ('177020', '177fa0', '178290', '17ba10')), dispatched=((), ('16e8a0',))),
    '178920': dict(
        pin='941b943efb558c9120c5ae5c51fefb50b053b872e2054f071730168c7da28927',
        unit=('#include "halo2/source_effect_particle_frame_tu15.hpp"', '#include "halo2/death_cycle_runtime_tu15.hpp"'),
        include='#include "rendering/effects/native_tu15_effect_particle_frame_blend_event_color_channel.hpp"\n',
        bridge='halo2::native_effect_particle_frame_blend_event_color_channel_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})',
        direct=(), dispatched=('1346c0', '1349e0')),
    '1458a0': dict(
        pin='339d76af745aae9d9b458e17307f74fab5efe50d45a17e73faabd93e238782e2',
        unit=('#include "halo2/source_effect_particle_frame_tu15.hpp"', '#include "halo2/source_combat_action_tu15.hpp"'),
        include='#include "rendering/effects/native_tu15_effect_particle_frame_euler_angles_to_rotation_matrix.hpp"\n',
        bridge='halo2::native_effect_particle_frame_euler_angles_to_rotation_matrix_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '17e160': dict(
        pin='9da89115bc02e21018bb8603b61e42a109c22b9706d943f2202e81ea094a53e9',
        unit='#include "halo2/source_effect_particle_frame_tu15.hpp"',
        include='#include "rendering/effects/native_tu15_effect_particle_frame_query_effect_event_transform.hpp"\n',
        bridge='halo2::native_effect_particle_frame_query_effect_event_transform_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v,std::uint32_t target,std::uint32_t){{switch(target){{case 0x145560u:run_145560(v);break;case 0x17dce0u:run_17dce0(v);break;case 0x17dd50u:run_17dd50(v);break;default:break;}}}})',
        direct=('145560', '17dce0', '17dd50'), dispatched=()),
    '2c3e30': dict(
        pin='f7ae7e711199ac28500a71c6b1c3f26a31fe0c17119bed67f0f470fc66a27784',
        unit='#include "halo2/source_effect_particle_frame_tu15.hpp"',
        include='#include "rendering/effects/native_tu15_effect_particle_frame_apply_particle_turbulence_forces.hpp"\n',
        bridge='halo2::native_effect_particle_frame_apply_particle_turbulence_forces_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})',
        direct=('176a40', '24ffe0'), dispatched=('17f790', '219e40')),
    '252100': dict(
        pin=('2a3e64f69f7a817e6d9c1053ebb1518c92147f57a929702d590a0231da628427', 'd5ac4ac2180567668e0d597684f0d70a36bcb2a3f1d0fb06758e745d0c9cba8f'),
        unit=('#include "halo2/source_effect_particle_frame_tu15.hpp"', '#include "halo2/source_combat_action_tu15.hpp"', '#include "halo2/death_cycle_runtime_tu15.hpp"'),
        include='#include "rendering/effects/native_tu15_effect_particle_frame_evaluate_particle_property_input.hpp"\n',
        bridge=('halo2::native_effect_particle_frame_evaluate_particle_property_input_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v,std::uint32_t target,std::uint32_t){{switch(target){{case 0x4efa0u:run_4efa0(v);break;default:break;}}}},[](std::uint32_t p,SourcePhysicsContactImage image){{return canonical_branch(p,image);}})', 'halo2::native_effect_particle_frame_evaluate_particle_property_input_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}},[](std::uint32_t p,SourcePhysicsContactImage image){{return canonical_branch(p,image);}})'),
        direct=(('4efa0',), ()), dispatched=((), ('4efa0',))),
    '230b10': dict(
        pin='88acfc3c82d0f401df6f859bc39dcf0a344aac80241f96830c90f549dd27916a',
        unit='#include "halo2/source_effect_particle_frame_tu15.hpp"',
        include='#include "rendering/effects/native_tu15_effect_particle_frame_init_particle_emitter_sound_params.hpp"\n',
        bridge='halo2::native_effect_particle_frame_init_particle_emitter_sound_params_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v,std::uint32_t target,std::uint32_t site){{switch(target){{case 0x18bbc0u:run_18bbc0(v);break;default:dispatch(v,target,site,false);break;}}}})',
        direct=('18bbc0',), dispatched=('b87d0', 'bad60', 'bbe00')),
    '250450': dict(
        pin='23a056be893036ac4b0516b34326623a11fb9b5c2063326e7cd0232f6daf3660',
        unit='#include "halo2/source_effect_particle_frame_tu15.hpp"',
        include='#include "rendering/effects/native_tu15_effect_particle_frame_step_particle_emitter_list.hpp"\n',
        bridge='halo2::native_effect_particle_frame_step_particle_emitter_list_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v,std::uint32_t target,std::uint32_t site){{switch(target){{case 0x13a6b0u:run_13a6b0(v);break;case 0x16e8a0u:run_16e8a0(v);break;case 0x251650u:run_251650(v);break;case 0x2c40d0u:run_2c40d0(v);break;default:dispatch(v,target,site,false);break;}}}})',
        direct=('13a6b0', '16e8a0', '251650', '2c40d0'), dispatched=()),
    # Round 31 Batch A: source_constraint_instance (3), source_campaign_dof_recipe (3 + extended 37cde8)
    '2fbba0': dict(
        pin=('8f76232ddeb10faf928422b4ddbb4ae587627f25a6e6f8753697948831130bd3',
             '50a3a35141ba864b7a44cd0d8f24bbd9c8256d211c4420b0d3490fed7e1f76cc'),
        unit=('#include "halo2/source_constraint_instance_tu15.hpp"',
              '#include "halo2/source_scene_device_constructor_tu15.hpp"'),
        include='#include "physics/native_tu15_havok_box_sphere_process_collision.hpp"\n',
        bridge=(
            'halo2::native_havok_box_sphere_process_collision_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})',
            'halo2::native_havok_box_sphere_process_collision_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v,std::uint32_t target,std::uint32_t site){{switch(target){{case 0x2e3250u:run_2e3250(v);break;case 0x2e46e0u:run_2e46e0(v);break;default:dispatch(v,target,site,false);break;}}}})',
        ),
        direct=((), ('2e3250', '2e46e0')),
        dispatched=(('2e3250', '2e46e0'), ())),
    '2fbec0': dict(
        pin='9b98a9c5ef114d60a95f16cfaaa66d2e0b78c1e310935aa1de0fce69acdd57b5',
        unit='#include "halo2/source_constraint_instance_tu15.hpp"',
        include='#include "physics/native_tu15_havok_box_sphere_get_closest_points.hpp"\n',
        bridge='halo2::native_havok_box_sphere_get_closest_points_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})',
        direct=(), dispatched=('2e46e0',)),
    '308ca0': dict(
        pin='eaa194b9958b7f58adbb31e2c06a09bcf1d1b882a29675ea27147dea091dc3b0',
        unit='#include "halo2/source_constraint_instance_tu15.hpp"',
        include='#include "physics/native_tu15_havok_linear_cast_iterative_sweep.hpp"\n',
        bridge='halo2::native_havok_linear_cast_iterative_sweep_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v,std::uint32_t target,std::uint32_t site){{if(target==0x2f1da0u)run_2f1da0(v);else dispatch(v,target,site,false);}})',
        direct=('2f1da0',), dispatched=()),
    '21a60': dict(
        pin='d7dfa3e3b84277ce9658f617f56bfed7682d1c32e65318d95b02c6eb68bb4bac',
        unit='#include "halo2/source_campaign_dof_recipe_tu15.hpp"',
        include='#include "campaign/native_tu15_campaign_dof_render_composite_recipe.hpp"\n',
        bridge='halo2::native_campaign_dof_render_composite_recipe_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v,std::uint32_t target,std::uint32_t site){{switch(target){{case 0x21180u:run_21180(v);break;case 0x37cde8u:run_37cde8(v);break;case 0x134ad0u:run_134ad0(v);break;default:dispatch(v,target,site,false);break;}}}})',
        direct=('21180', '37cde8', '134ad0'),
        dispatched=('4044b0', '34a80', '14f40', '1ccd0', '15760', '222b0')),
    '33216d': dict(
        pin=('026fadfd50bea5d0f14767d72a3398dfb2f8d88090fbfa346dceceda4115663b',
             'ada31a5feaffb661f68bae9d21a0209c6fee039c5930be3185949c84b73eb12c'),
        unit=('#include "halo2/source_campaign_dof_recipe_tu15.hpp"',
              '#include "halo2/source_ai_frame_tu15.hpp"'),
        include='#include "campaign/native_tu15_crt_x87_math_range_check.hpp"\n',
        bridge='halo2::native_crt_x87_math_range_check_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})',
        direct=(), dispatched=('332030', '332047')),
    '37ce0c': dict(
        pin=('57686a0b4ed53a7a040a1ad03d46c6b0343d2201f5cb548ae920895b93a11732',
             'f7676b201a4f552f48a92803579ef8bace7c9ab118e442c609d06bc125027850',
             'e43014a4dc40ce20051d534f9c08be07bcb6aff3bfc781b4e468e905ac60b1fc'),
        unit=('#include "halo2/source_campaign_dof_recipe_tu15.hpp"',
              '#include "halo2/source_ai_frame_tu15.hpp"',
              '#include "halo2/physics_live_support_tu15.hpp"'),
        include='#include "campaign/native_tu15_crt_x87_pow_core.hpp"\n',
        bridge=(
            'halo2::native_crt_x87_pow_core_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v,std::uint32_t target,std::uint32_t site,bool tail){{switch(target){{case 0x332084u:run_332084(v);break;case 0x332099u:run_332099(v);break;case 0x3320c9u:run_3320c9(v);break;case 0x332122u:run_332122(v);break;case 0x33216du:run_33216d(v);break;case 0x37cfd1u:run_37cfd1(v);break;default:dispatch(v,target,site,tail);break;}}}})',
            'halo2::native_crt_x87_pow_core_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v,std::uint32_t target,std::uint32_t site,bool tail){{switch(target){{case 0x332084u:run_332084(v);break;case 0x3320c9u:run_3320c9(v);break;case 0x33216du:run_33216d(v);break;default:dispatch(v,target,site,tail);break;}}}})',
            'halo2::native_crt_x87_pow_core_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v,std::uint32_t target,std::uint32_t site,bool tail){{switch(target){{case 0x332030u:run_332030(v);break;case 0x332084u:run_332084(v);break;case 0x332099u:run_332099(v);break;case 0x3320c9u:run_3320c9(v);break;case 0x332122u:run_332122(v);break;case 0x33216du:run_33216d(v);break;case 0x37cfd1u:run_37cfd1(v);break;default:dispatch(v,target,site,tail);break;}}}})',
        ),
        direct=(('332084', '332099', '3320c9', '332122', '33216d', '37cfd1'),
                ('332084', '3320c9', '33216d'),
                ('332030', '332084', '332099', '3320c9', '332122', '33216d', '37cfd1')),
        dispatched=(('332030', '37d948'),
                    ('332030', '332099', '332122', '37cfd1', '37d948'),
                    ('37d948',))),
    # Round 31 Batch B: native_light_portal (26 owners)
    '1769f0': dict(
        pin='2fa5a3f2f75731d6a4171316dd46215f8268f01d8ff44366c2339e3f74d48394',
        unit='#include "halo2/pstencil/native_light_portal_tu15.hpp"',
        include='#include "pstencil/native_tu15_light_portal_queue_push.hpp"\n',
        bridge='halo2::native_light_portal_queue_push_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '1761b0': dict(
        pin='8c45250bf2fe16dd89997a54a0cfb07a6510f50f8764f3185f99efd95276ca64',
        unit='#include "halo2/pstencil/native_light_portal_tu15.hpp"',
        include='#include "pstencil/native_tu15_light_portal_node_find.hpp"\n',
        bridge='halo2::native_light_portal_node_find_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '30d80': dict(
        pin='9d4d9e19525158c89ec3af8730620a2311bec9634412afeef02fdf91bf403245',
        unit='#include "halo2/pstencil/native_light_portal_tu15.hpp"',
        include='#include "pstencil/native_tu15_light_portal_visibility_mode.hpp"\n',
        bridge='halo2::native_light_portal_visibility_mode_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '176990': dict(
        pin='159c6a9f508f5df18f421bf0d641cbb9ef172c3553722cd1ed10e2a5b147b6e7',
        unit='#include "halo2/pstencil/native_light_portal_tu15.hpp"',
        include='#include "pstencil/native_tu15_light_portal_bucket_insert.hpp"\n',
        bridge='halo2::native_light_portal_bucket_insert_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '1761e0': dict(
        pin='e56792e1469e3dd527c873ae9bfe184d48957ac56e7bda79021c856b46d2f046',
        unit='#include "halo2/pstencil/native_light_portal_tu15.hpp"',
        include='#include "pstencil/native_tu15_light_portal_clip_polygon.hpp"\n',
        bridge='halo2::native_light_portal_clip_polygon_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v){{run_2435a0(v);}})',
        direct=('2435a0',), dispatched=()),
    '175f00': dict(
        pin='d2032dcc3c0188c7457331b5aaa1f461b69a61cefff083bf3e87377dbf349248',
        unit='#include "halo2/pstencil/native_light_portal_tu15.hpp"',
        include='#include "pstencil/native_tu15_light_portal_traverse_nodes.hpp"\n',
        bridge='halo2::native_light_portal_traverse_nodes_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v){{run_175d40(v);}})',
        direct=('175d40',), dispatched=()),
    '176720': dict(
        pin='6134e0fe22a767bc7db860605c0d9eff5ebe40b88d6d2808ffddf112cbd89124',
        unit='#include "halo2/pstencil/native_light_portal_tu15.hpp"',
        include='#include "pstencil/native_tu15_light_portal_classify_plane_side.hpp"\n',
        bridge='halo2::native_light_portal_classify_plane_side_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v){{run_1767a0(v);}})',
        direct=('1767a0',), dispatched=()),
    '242fa0': dict(
        pin='718b35bbd26b5cc5e0438a25344ce4433763559d0e9d5c5520e9afe83c64fbe5',
        unit='#include "halo2/pstencil/native_light_portal_tu15.hpp"',
        include='#include "pstencil/native_tu15_light_portal_project_polygon_2d.hpp"\n',
        bridge='halo2::native_light_portal_project_polygon_2d_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v){{run_243040(v);}})',
        direct=('243040',), dispatched=()),
    '175a10': dict(
        pin='2c69f42d7d9a9a97925f1e074a199b26f6aeabb2096bbe9fc12d0908b5847b9f',
        unit='#include "halo2/pstencil/native_light_portal_tu15.hpp"',
        include='#include "pstencil/native_tu15_light_portal_alloc_node.hpp"\n',
        bridge='halo2::native_light_portal_alloc_node_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '242e70': dict(
        pin='b40bf54417643be59db7df7ccbbb8895ef73844ebd89888820ac5e0788ab782e',
        unit='#include "halo2/pstencil/native_light_portal_tu15.hpp"',
        include='#include "pstencil/native_tu15_light_portal_point_set_dimension.hpp"\n',
        bridge='halo2::native_light_portal_point_set_dimension_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '135410': dict(
        pin='e9ad69d7c11b9d39b59c7ad872da61791efed273b2f8292ae847ba0730f983a0',
        unit='#include "halo2/pstencil/native_light_portal_tu15.hpp"',
        include='#include "pstencil/native_tu15_light_portal_merge_cluster_pairs.hpp"\n',
        bridge='halo2::native_light_portal_merge_cluster_pairs_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v){{run_135290(v);}})',
        direct=('135290',), dispatched=()),
    '243040': dict(
        pin='872cb3e75d8ba2e6c54621feceaf5b54dce45025303e41126b381a473a651459',
        unit='#include "halo2/pstencil/native_light_portal_tu15.hpp"',
        include='#include "pstencil/native_tu15_light_portal_build_hull_2d.hpp"\n',
        bridge='halo2::native_light_portal_build_hull_2d_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v){{run_243140(v);}})',
        direct=('243140',), dispatched=()),
    '135290': dict(
        pin='87b121744a3bb83751e5d49ecd4edc2da1b7e1d5b57ee4e0e2a5e5691d27dc16',
        unit='#include "halo2/pstencil/native_light_portal_tu15.hpp"',
        include='#include "pstencil/native_tu15_light_portal_collect_intersections.hpp"\n',
        bridge='halo2::native_light_portal_collect_intersections_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v){{run_1677b0(v);}})',
        direct=('1677b0',), dispatched=()),
    '2435a0': dict(
        pin='9a130e783cabefe71d447159b50ad7bcc4729a49989587e4242d7375ede04a60',
        unit='#include "halo2/pstencil/native_light_portal_tu15.hpp"',
        include='#include "pstencil/native_tu15_light_portal_clip_polygon_2d.hpp"\n',
        bridge='halo2::native_light_portal_clip_polygon_2d_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}},[](auto &v){{run_243720(v);}})',
        direct=('243720',), dispatched=('32a660',)),
    '121fb0': dict(
        pin='f52fa7f83b8095a50dcec04a892b8cd1eb4ab23d12531fc04b6140db6a2f334e',
        unit='#include "halo2/pstencil/native_light_portal_tu15.hpp"',
        include='#include "pstencil/native_tu15_light_portal_expand_bounds_2d.hpp"\n',
        bridge='halo2::native_light_portal_expand_bounds_2d_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '175d40': dict(
        pin='1a7c09c11f448cf204e6fc88e94f5094544e403aae671e86d8c932f42bf0cc36',
        unit='#include "halo2/pstencil/native_light_portal_tu15.hpp"',
        include='#include "pstencil/native_tu15_light_portal_emit_cluster_volumes.hpp"\n',
        bridge='halo2::native_light_portal_emit_cluster_volumes_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})',
        direct=(), dispatched=('166c90',)),
    '1767a0': dict(
        pin='8c3d53504cc0ce24ea2c2500a55807731d10e0935c5a29be91a0f41dfc9e5c0e',
        unit='#include "halo2/pstencil/native_light_portal_tu15.hpp"',
        include='#include "pstencil/native_tu15_light_portal_near_plane_contains.hpp"\n',
        bridge='halo2::native_light_portal_near_plane_contains_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}},[](auto &v){{run_243510(v);}})',
        direct=('243510',), dispatched=('123210',)),
    '175f90': dict(
        pin='5b0ff22b6b160fcfdf1f5dc1a306aa3254d21decf0355353efdcc6a01ac708af',
        unit='#include "halo2/pstencil/native_light_portal_tu15.hpp"',
        include='#include "pstencil/native_tu15_light_portal_build_visibility_set.hpp"\n',
        bridge='halo2::native_light_portal_build_visibility_set_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v,std::uint32_t target,std::uint32_t site){{switch(target){{case 0x175a10u:run_175a10(v);break;case 0x176990u:run_176990(v);break;case 0x1756a0u:run_1756a0(v);break;case 0x175ad0u:run_175ad0(v);break;case 0x175f00u:run_175f00(v);break;default:dispatch(v,target,site,false);break;}}}})',
        direct=('1756a0', '175a10', '175ad0', '175f00', '176990'), dispatched=('140910', '32a660')),
    '175ad0': dict(
        pin='57ea904581bb1141b07b903fcd3e454e951f13a3bc30c67db14a38e96b2ea133',
        unit='#include "halo2/pstencil/native_light_portal_tu15.hpp"',
        include='#include "pstencil/native_tu15_light_portal_merge_cluster_bounds.hpp"\n',
        bridge='halo2::native_light_portal_merge_cluster_bounds_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '243720': dict(
        pin='185c9f645a69ae0cfeb69be02156fe19cb20eb0656c2c90f0a3d1f35bd127023',
        unit='#include "halo2/pstencil/native_light_portal_tu15.hpp"',
        include='#include "pstencil/native_tu15_light_portal_clip_polygon_halfplane.hpp"\n',
        bridge='halo2::native_light_portal_clip_polygon_halfplane_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '31650': dict(
        pin='47c6a31b2639c8f76ccf1dacbe47d08427f76b0fc159c7a0c7819206de315da4',
        unit='#include "halo2/pstencil/native_light_portal_tu15.hpp"',
        include='#include "pstencil/native_tu15_light_portal_apply_light_flags.hpp"\n',
        bridge='halo2::native_light_portal_apply_light_flags_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '243140': dict(
        pin='74f0ffd326b80af2b677bbcbeedf611250e109c43ee154b61d758372bab06ec5',
        unit='#include "halo2/pstencil/native_light_portal_tu15.hpp"',
        include='#include "pstencil/native_tu15_light_portal_convex_hull_indices_2d.hpp"\n',
        bridge='halo2::native_light_portal_convex_hull_indices_2d_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v,std::uint32_t target,std::uint32_t){{switch(target){{case 0x242e70u:run_242e70(v);break;case 0x32a990u:run_32a990(v);break;default:break;}}}})',
        direct=('242e70', '32a990'), dispatched=()),
    '1756a0': dict(
        pin='010cc398768c3125aca5168dbd6b7472320a92872002da1feca258e954fe2a0e',
        unit='#include "halo2/pstencil/native_light_portal_tu15.hpp"',
        include='#include "pstencil/native_tu15_light_portal_expand_bfs.hpp"\n',
        bridge='halo2::native_light_portal_expand_bfs_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v,std::uint32_t target,std::uint32_t){{switch(target){{case 0x1763b0u:run_1763b0(v);break;case 0x1761b0u:run_1761b0(v);break;case 0x1761e0u:run_1761e0(v);break;case 0x121fb0u:run_121fb0(v);break;case 0x176990u:run_176990(v);break;case 0x1769f0u:run_1769f0(v);break;default:break;}}}})',
        direct=('121fb0', '1761b0', '1761e0', '1763b0', '176990', '1769f0'), dispatched=()),
    '1763b0': dict(
        pin='4f5cd1948a5fb7717f0373c10fe2593e842e6ef78cc3eaa88796687f7a944107',
        unit='#include "halo2/pstencil/native_light_portal_tu15.hpp"',
        include='#include "pstencil/native_tu15_light_portal_project_view_portal.hpp"\n',
        bridge='halo2::native_light_portal_project_view_portal_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v,std::uint32_t target,std::uint32_t site){{switch(target){{case 0x122640u:run_122640(v);break;case 0x176720u:run_176720(v);break;default:dispatch(v,target,site,false);break;}}}})',
        direct=('122640', '176720'), dispatched=('1454d0',)),
    '122640': dict(
        pin='db547c44ada0f1ed5f8d1244830e7ffbaddd0356ef0b639a4f2cd201bc831cb1',
        unit='#include "halo2/pstencil/native_light_portal_tu15.hpp"',
        include='#include "pstencil/native_tu15_light_portal_clip_polygon_3d_plane.hpp"\n',
        bridge='halo2::native_light_portal_clip_polygon_3d_plane_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '1677b0': dict(
        pin='bc0f0b1402b89006d883510997843f08fa4f9bcec885f8bb68d1b8644a3a8ebc',
        unit='#include "halo2/pstencil/native_light_portal_tu15.hpp"',
        include='#include "pstencil/native_tu15_light_portal_intersect_volumes.hpp"\n',
        bridge='halo2::native_light_portal_intersect_volumes_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v,std::uint32_t target,std::uint32_t site){{switch(target){{case 0x242fa0u:run_242fa0(v);break;default:dispatch(v,target,site,false);break;}}}})',
        direct=('242fa0',), dispatched=('1681c0',)),
    '3040d0': dict(
        pin='1eacb24e1c4356b83e0c422a6e0147d811aa3c7a8c90fbada27a82ffe5bcfc48',
        unit='#include "halo2/source_collision_query_tu15.hpp"',
        include='#include "physics/collision/native_tu15_collision_query_alloc_mopp_agent.hpp"\n',
        bridge='halo2::native_collision_query_alloc_mopp_agent_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})',
        direct=(), dispatched=('2f3620',)),
    '2fc150': dict(
        pin='7dcdcef9b89b1ca79f792b6996150a07cc070d83102b560711249ed7f36b41c5',
        unit='#include "halo2/source_collision_query_tu15.hpp"',
        include='#include "physics/collision/native_tu15_collision_query_box_sphere_get_closest_points.hpp"\n',
        bridge='halo2::native_collision_query_box_sphere_get_closest_points_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v,std::uint32_t target,std::uint32_t site){{switch(target){{case 0x2e46e0u:run_2e46e0(v);break;default:dispatch(v,target,site,false);break;}}}})',
        direct=('2e46e0',), dispatched=()),
    '2fc3e0': dict(
        pin='7234403552ba28c4477c4e467f2ec6f6283608da03a6fb3c99a7026296e0ca46',
        unit='#include "halo2/source_collision_query_tu15.hpp"',
        include='#include "physics/collision/native_tu15_collision_query_box_sphere_penetrating.hpp"\n',
        bridge='halo2::native_collision_query_box_sphere_penetrating_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v,std::uint32_t target,std::uint32_t site){{switch(target){{case 0x2e46e0u:run_2e46e0(v);break;default:dispatch(v,target,site,false);break;}}}})',
        direct=('2e46e0',), dispatched=()),
    '2ee660': dict(
        pin='8fee788de9fa75c714999a55bc48d8618ddb27d3e961770eb66c0dea8569651b',
        unit='#include "halo2/source_collision_query_tu15.hpp"',
        include='#include "physics/collision/native_tu15_collision_query_broadphase_cast_aabb.hpp"\n',
        bridge='halo2::native_collision_query_broadphase_cast_aabb_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v,std::uint32_t target,std::uint32_t site){{switch(target){{case 0x2ebbe0u:run_2ebbe0(v);break;case 0x2ebc70u:run_2ebc70(v);break;default:dispatch(v,target,site,false);break;}}}})',
        direct=('2ebbe0', '2ebc70'), dispatched=()),
    '2f1590': dict(
        pin='505191d4aaa9870c228d763187eeb33e5ee5a46b818488d43437daa8f278ca0d',
        unit='#include "halo2/source_collision_query_tu15.hpp"',
        include='#include "physics/collision/native_tu15_collision_query_bv_shape_get_closest_points.hpp"\n',
        bridge='halo2::native_collision_query_bv_shape_get_closest_points_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})',
        direct=(), dispatched=()),
    '2f4880': dict(
        pin='7f3c354869e110fef2cc9ecaea65a2c8ac7ce015e93a6ef468f1601537d4d6b5',
        unit='#include "halo2/source_collision_query_tu15.hpp"',
        include='#include "physics/collision/native_tu15_collision_query_bv_tree_closest_points.hpp"\n',
        bridge='halo2::native_collision_query_bv_tree_closest_points_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})',
        direct=(), dispatched=('2f36f0',)),
    '2f4de0': dict(
        pin=('78cd5cee6921d6d5693c6c77e64e34f52b7dc9717f2d10695b1e77a75f151100', 'c606d7eec89530119178c36ac93726857c5112ab76530479107e5f2e5a774226'),
        unit=('#include "halo2/source_collision_query_tu15.hpp"', '#include "halo2/death_cycle_runtime_tu15.hpp"'),
        include='#include "physics/collision/native_tu15_collision_query_bv_tree_get_penetrations.hpp"\n',
        bridge=('halo2::native_collision_query_bv_tree_get_penetrations_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})', 'halo2::native_collision_query_bv_tree_get_penetrations_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v,std::uint32_t target,std::uint32_t site){{switch(target){{case 0x176a10u:run_176a10(v);break;case 0x186c00u:run_186c00(v);break;case 0x186c90u:run_186c90(v);break;case 0x186ca0u:run_186ca0(v);break;case 0x1d6590u:run_1d6590(v);break;case 0x2f3210u:run_2f3210(v);break;default:dispatch(v,target,site,false);break;}}}})'),
        direct=((), ('176a10', '186c00', '186c90', '186ca0', '1d6590', '2f3210')), dispatched=(('176a10', '186c00', '186c90', '186ca0', '1d6590', '2f3210', '46210'), ('46210',))),
    '2f4690': dict(
        pin='c47279e1a45a52c098f59a8639cc45fff62908c216fe030af031463a69dec240',
        unit='#include "halo2/source_collision_query_tu15.hpp"',
        include='#include "physics/collision/native_tu15_collision_query_bv_tree_linear_cast_stateless.hpp"\n',
        bridge='halo2::native_collision_query_bv_tree_linear_cast_stateless_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v,std::uint32_t target,std::uint32_t site){{switch(target){{case 0x2f3190u:run_2f3190(v);break;default:dispatch(v,target,site,false);break;}}}})',
        direct=('2f3190',), dispatched=()),
    '2f4580': dict(
        pin='d4de4cce681f57c3d6054b178207888f8ec9a77034217084b4ab407e51166ccb',
        unit='#include "halo2/source_collision_query_tu15.hpp"',
        include='#include "physics/collision/native_tu15_collision_query_bv_tree_linear_cast.hpp"\n',
        bridge='halo2::native_collision_query_bv_tree_linear_cast_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v,std::uint32_t target,std::uint32_t site){{switch(target){{case 0x2f3de0u:run_2f3de0(v);break;default:dispatch(v,target,site,false);break;}}}})',
        direct=('2f3de0',), dispatched=()),
    '2f3de0': dict(
        pin='0b2fdfd9a5952c87da069ae753fd6936cf188fbed6e2b43772bdc13c8c7ff28f',
        unit='#include "halo2/source_collision_query_tu15.hpp"',
        include='#include "physics/collision/native_tu15_collision_query_bv_tree_update_child_agents.hpp"\n',
        bridge='halo2::native_collision_query_bv_tree_update_child_agents_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v,std::uint32_t target,std::uint32_t site){{switch(target){{case 0x2f3190u:run_2f3190(v);break;default:dispatch(v,target,site,false);break;}}}})',
        direct=('2f3190',), dispatched=('2e31e0', '2f33b0', '2f3430', '2f34d0', '30bad0')),
    '2f3260': dict(
        pin='c3f5738e33ea7a63b934b204bf84d7d0452a6968cf0c91af19cce92e264f4d8d',
        unit='#include "halo2/source_collision_query_tu15.hpp"',
        include='#include "physics/collision/native_tu15_collision_query_bv_tree_update_filter.hpp"\n',
        bridge='halo2::native_collision_query_bv_tree_update_filter_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})',
        direct=(), dispatched=('30bad0',)),
    '2f3190': dict(
        pin='d193a004068b79b8928803d74eed8619ba2f81daf4a11a4fb236aa057d9c5967',
        unit='#include "halo2/source_collision_query_tu15.hpp"',
        include='#include "physics/collision/native_tu15_collision_query_compute_swept_aabb.hpp"\n',
        bridge='halo2::native_collision_query_compute_swept_aabb_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})',
        direct=(), dispatched=('2e4550', '2e47b0')),
    '303ea0': dict(
        pin='f76daf397f67ec204ee0440e491ef94ef98d08849651ac6bde009fc03413eb73',
        unit='#include "halo2/source_collision_query_tu15.hpp"',
        include='#include "physics/collision/native_tu15_collision_query_dispatch_cd_body_2f3260.hpp"\n',
        bridge='halo2::native_collision_query_dispatch_cd_body_2f3260_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v){{run_2f3260(v);}})',
        direct=('2f3260',), dispatched=()),
    '1ce2c0': dict(
        pin='77cd9634ee78d6fb36fcff953f409a944b2fb2b2472f4b1b276e21b4e9f04f94',
        unit='#include "halo2/source_collision_query_tu15.hpp"',
        include='#include "physics/collision/native_tu15_collision_query_filter_dynamic_object_contact.hpp"\n',
        bridge='halo2::native_collision_query_filter_dynamic_object_contact_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})',
        direct=(), dispatched=('1d7530', '3161e0', 'bbbc0')),
    '303f80': dict(
        pin='29f66d2c17adfd1abbd0d9e6cc3663fb245b8a4c895d764063f995c801bea028',
        unit='#include "halo2/source_collision_query_tu15.hpp"',
        include='#include "physics/collision/native_tu15_collision_query_linear_cast_swap_wrapper_2f4580.hpp"\n',
        bridge='halo2::native_collision_query_linear_cast_swap_wrapper_2f4580_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v){{run_2f4580(v);}})',
        direct=('2f4580',), dispatched=()),
    '303a30': dict(
        pin='ad116f3acf45a5b0f26b1818cccf5aebd79b65897d2fb77e410f9f8250dca44e',
        unit='#include "halo2/source_collision_query_tu15.hpp"',
        include='#include "physics/collision/native_tu15_collision_query_linear_cast_swap_wrapper_2f4690.hpp"\n',
        bridge='halo2::native_collision_query_linear_cast_swap_wrapper_2f4690_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v){{run_2f4690(v);}})',
        direct=('2f4690',), dispatched=()),
    '304ac0': dict(
        pin='67870555a0e3aa21c2361e8c9ffe287fa574669f84ff0bf0987f62307a4a3df6',
        unit='#include "halo2/source_collision_query_tu15.hpp"',
        include='#include "physics/collision/native_tu15_collision_query_mopp_swap_and_negate_normals.hpp"\n',
        bridge='halo2::native_collision_query_mopp_swap_and_negate_normals_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})',
        direct=(), dispatched=('304350',)),
    '325d80': dict(
        pin='79e7967fe606692c7b9581c6203bfd6554da9d2d656d194525a444e5c8682413',
        unit='#include "halo2/source_collision_query_tu15.hpp"',
        include='#include "physics/collision/native_tu15_collision_query_set_hit_flag.hpp"\n',
        bridge='halo2::native_collision_query_set_hit_flag_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '2f9d70': dict(
        pin='fb28916d8ba99fa16d12c9831fe6058220678274369f813a8b82588df16ec8c9',
        unit='#include "halo2/source_collision_query_tu15.hpp"',
        include='#include "physics/collision/native_tu15_collision_query_sphere_sphere_penetrating.hpp"\n',
        bridge='halo2::native_collision_query_sphere_sphere_penetrating_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})',
        direct=(), dispatched=()),
    '2ebbe0': dict(
        pin='ded71bfda39a6aa2d0b2037b8cbf7b7da26d49ed28ba0c9665792f58f36525ce',
        unit='#include "halo2/source_collision_query_tu15.hpp"',
        include='#include "physics/collision/native_tu15_collision_query_temp_array_alloc.hpp"\n',
        bridge='halo2::native_collision_query_temp_array_alloc_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})',
        direct=(), dispatched=()),
    '2ebc70': dict(
        pin='f2f684856def0b0cbc2ac132613b6d7636c9bc116a0b33be1d7169064eebfd8c',
        unit='#include "halo2/source_collision_query_tu15.hpp"',
        include='#include "physics/collision/native_tu15_collision_query_temp_array_free.hpp"\n',
        bridge='halo2::native_collision_query_temp_array_free_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})',
        direct=(), dispatched=()),
    '2f6ca0': dict(
        pin=('b139805c28f657554028d09e32e9930a311517ee698f882b28d91b4e003c1ea5', '81d77e0ff2e678a7081140fe101d9b81f5652a29efd2d25d7e7d1319d06d2916', 'e2467e1d9e89f3af8aebf4a9b16a606c7779a1da69ac87f7829600e4c69bacf7'),
        unit=('#include "halo2/source_collision_query_tu15.hpp"', '#include "halo2/death_cycle_runtime_tu15.hpp"', '#include "halo2/source_map_world_support_tu15.hpp"'),
        include='#include "physics/collision/native_tu15_collision_query_transform_agent_closest_points.hpp"\n',
        bridge=('halo2::native_collision_query_transform_agent_closest_points_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v,std::uint32_t target,std::uint32_t site){{switch(target){{case 0x2e44d0u:run_2e44d0(v);break;default:dispatch(v,target,site,false);break;}}}})', 'halo2::native_collision_query_transform_agent_closest_points_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})', 'halo2::native_collision_query_transform_agent_closest_points_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v,std::uint32_t target,std::uint32_t site){{switch(target){{case 0x2e44d0u:run_2e44d0(v);break;default:dispatch(v,target,site,false);break;}}}})'),
        direct=(('2e44d0',), (), ('2e44d0',)), dispatched=((), ('2e44d0',), ())),
    '2f7480': dict(
        pin=('7f5af063536775227b42bf657f867d62f32b9b263f86bfddac250c53ecb14f9f', '4e3468c0d8416344332f75b020192863d354b6c5ef468e85e296762e7245ff43'),
        unit=('#include "halo2/source_collision_query_tu15.hpp"', '#include "halo2/source_map_world_support_tu15.hpp"'),
        include='#include "physics/collision/native_tu15_collision_query_transform_swap_and_negate_normals.hpp"\n',
        bridge=('halo2::native_collision_query_transform_swap_and_negate_normals_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v){{run_2f6ca0(v);}})', 'halo2::native_collision_query_transform_swap_and_negate_normals_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v){{run_2f6ca0(v);}})'),
        direct=(('2f6ca0',), ('2f6ca0',)), dispatched=((), ())),
    '303e20': dict(
        pin='65ffd7f43b1e284c3ecd0218c43cfeef1b7ec384fb118d1b97fecf0cb99eec56',
        unit='#include "halo2/source_collision_query_tu15.hpp"',
        include='#include "physics/collision/native_tu15_collision_query_wrap_cd_body_2f4880.hpp"\n',
        bridge='halo2::native_collision_query_wrap_cd_body_2f4880_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v){{run_2f4880(v);}})',
        direct=('2f4880',), dispatched=()),
    '3039b0': dict(
        pin='37b62b1eed89aa35576d6fecb840823986889d43e07e2f460ef84758a2c55db0',
        unit='#include "halo2/source_collision_query_tu15.hpp"',
        include='#include "physics/collision/native_tu15_collision_query_wrap_cd_body_2f4990.hpp"\n',
        bridge='halo2::native_collision_query_wrap_cd_body_2f4990_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})',
        direct=(), dispatched=('2f4990',)),
    '2f1930': dict(
        pin='fe083549260d8aa2f0640f62c4cc96ab6f095553130d958c217500e7fe173b27',
        unit='#include "halo2/source_collision_query_tu15.hpp"',
        include='#include "physics/collision/native_tu15_collision_query_wrap_collector_2f1590.hpp"\n',
        bridge='halo2::native_collision_query_wrap_collector_2f1590_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v){{run_2f1590(v);}})',
        direct=('2f1590',), dispatched=()),
    '2fc690': dict(
        pin='8b193a5bc6d9e4fc0eb8cb8ae32533ac7cf84ed99d523bdb214066119f598f03',
        unit='#include "halo2/source_collision_query_tu15.hpp"',
        include='#include "physics/collision/native_tu15_collision_query_wrap_collector_2fc150.hpp"\n',
        bridge='halo2::native_collision_query_wrap_collector_2fc150_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v){{run_2fc150(v);}})',
        direct=('2fc150',), dispatched=()),
    '303da0': dict(
        pin='5d5311c8a2f84d8557613b874750ef6a59ca80ee5ec551d0be63407ea58729df',
        unit='#include "halo2/source_collision_query_tu15.hpp"',
        include='#include "physics/collision/native_tu15_collision_query_wrap_flag_cd_body_2f4bc0.hpp"\n',
        bridge='halo2::native_collision_query_wrap_flag_cd_body_2f4bc0_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})',
        direct=(), dispatched=('2f4bc0',)),
    '303930': dict(
        pin='e8e3a1167177ab3d9ff905b89a6be76202f893a984c149896ef99eb028b56800',
        unit='#include "halo2/source_collision_query_tu15.hpp"',
        include='#include "physics/collision/native_tu15_collision_query_wrap_flag_cd_body_2f4de0_disp.hpp"\n',
        bridge='halo2::native_collision_query_wrap_flag_cd_body_2f4de0_disp_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})',
        direct=(), dispatched=()),
    '304c90': dict(
        pin='7ad1c19cd6b7cc3316980388daefa1b1efd9920ab35fc1098fb43604f8ac2b48',
        unit='#include "halo2/source_collision_query_tu15.hpp"',
        include='#include "physics/collision/native_tu15_collision_query_wrap_flag_cd_body_2f4de0.hpp"\n',
        bridge='halo2::native_collision_query_wrap_flag_cd_body_2f4de0_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v){{run_2f4de0(v);}})',
        direct=('2f4de0',), dispatched=()),
    '2f70d0': dict(
        pin='d45c2e7e32634f2a77bddd62f964cebda404311b4a9f6ac5c9cf44716803398e',
        unit='#include "halo2/source_collision_query_tu15.hpp"',
        include='#include "physics/collision/native_tu15_collision_query_wrap_flag_collector_2f6fc0.hpp"\n',
        bridge='halo2::native_collision_query_wrap_flag_collector_2f6fc0_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})',
        direct=(), dispatched=('2f6fc0',)),
    '2fc5d0': dict(
        pin='7e1f922945ac30f92c42ef9234088b0fbeb778496b427641907ff763afd6b1fd',
        unit='#include "halo2/source_collision_query_tu15.hpp"',
        include='#include "physics/collision/native_tu15_collision_query_wrap_flag_collector_2fc3e0.hpp"\n',
        bridge='halo2::native_collision_query_wrap_flag_collector_2fc3e0_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v){{run_2fc3e0(v);}})',
        direct=('2fc3e0',), dispatched=()),
    # Round 32: source_object_loop_audio (22) + source_campaign_camera (28)
    '129170': dict(
        pin=('45b250772bd484af8d64ff53181226f7cf153b79a0789a750a8d6da2e31d9fc3', '7994c6e8c2355419a0306e499e3b24e8526a9b820282edb4f25e9eba8a15d8e3'),
        unit=('#include "halo2/source_object_loop_audio_tu15.hpp"', '#include "halo2/source_scene_device_constructor_tu15.hpp"'),
        include='#include "audio/native_tu15_object_loop_audio_blend_reverb_slots.hpp"\n',
        bridge='halo2::native_object_loop_audio_blend_reverb_slots_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '18f9b0': dict(
        pin='5bd12ff48146ab62bc6c05493e4c48a635a3117e5fe6904b442f7971682daf0b',
        unit='#include "halo2/source_object_loop_audio_tu15.hpp"',
        include='#include "audio/native_tu15_object_loop_audio_build_sound_parameters.hpp"\n',
        bridge='halo2::native_object_loop_audio_build_sound_parameters_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v,std::uint32_t target,std::uint32_t site){{switch(target){{case 0x18b580u:run_18b580(v);break;default:dispatch(v,target,site,false);break;}}}})',
        direct=('18b580',), dispatched=('11e600', '17e160', '18bbc0', '1902e0', '230b10', 'bac70', 'bad60', 'bc200', 'bc330', 'bcb70')),
    '226370': dict(
        pin='916964dc9fd9d8ff33ff0c2117f595a8e1364b43a3d2f3441f8b7c6e32ccaab9',
        unit='#include "halo2/source_object_loop_audio_tu15.hpp"',
        include='#include "audio/native_tu15_object_loop_audio_commit_dsp_blocks.hpp"\n',
        bridge='halo2::native_object_loop_audio_commit_dsp_blocks_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})',
        direct=(), dispatched=('3856ed', '385b4f')),
    '190a80': dict(
        pin=('f6db048bd75a561f30cf7836a78ca75fd4f5b7e87b734eade1c699a4f995d818', '2954fc06cceb63c530f7a78abda10201bae6c7f8a6f1f7d41f69ea13ea326d66'),
        unit=('#include "halo2/source_object_loop_audio_tu15.hpp"', '#include "halo2/source_scene_device_constructor_tu15.hpp"'),
        include='#include "audio/native_tu15_object_loop_audio_find_reverb_clusters.hpp"\n',
        bridge=('halo2::native_object_loop_audio_find_reverb_clusters_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v,std::uint32_t target,std::uint32_t site){{switch(target){{case 0x253070u:run_253070(v);break;default:dispatch(v,target,site,false);break;}}}})', 'halo2::native_object_loop_audio_find_reverb_clusters_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v,std::uint32_t target,std::uint32_t site){{switch(target){{case 0x14dd70u:run_14dd70(v);break;case 0x220200u:run_220200(v);break;default:dispatch(v,target,site,false);break;}}}})'),
        direct=(('253070',), ('14dd70', '220200')), dispatched=(('140910', '14dd70', '220200'), ('140910', '253070'))),
    '18ffb0': dict(
        pin='3760d7a31dc490ea5b3d96f59bb743314298ae15208b2cfe6ab0acfbaf137258',
        unit='#include "halo2/source_object_loop_audio_tu15.hpp"',
        include='#include "audio/native_tu15_object_loop_audio_find_tagged_loop.hpp"\n',
        bridge='halo2::native_object_loop_audio_find_tagged_loop_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})',
        direct=(), dispatched=('16ea60',)),
    '223da0': dict(
        pin='9152cc8ad10be7ce3d352aa005ec25b608509c738e0612c5bf751bc704d406a5',
        unit='#include "halo2/source_object_loop_audio_tu15.hpp"',
        include='#include "audio/native_tu15_object_loop_audio_gc_sound_effects.hpp"\n',
        bridge='halo2::native_object_loop_audio_gc_sound_effects_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})',
        direct=(), dispatched=('16e8a0', '223fb0', '224040')),
    '1904d0': dict(
        pin='39646bdec61a14243509b1f46cb5c6f81708f4eeb779e404ff1cd1c155067546',
        unit='#include "halo2/source_object_loop_audio_tu15.hpp"',
        include='#include "audio/native_tu15_object_loop_audio_listener_gain_scale.hpp"\n',
        bridge='halo2::native_object_loop_audio_listener_gain_scale_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '18d3d0': dict(
        pin='be13cf03cc3202aca377f2be7069773393481cfbc1b93230b6221d52b97aa623',
        unit='#include "halo2/source_object_loop_audio_tu15.hpp"',
        include='#include "audio/native_tu15_object_loop_audio_mark_active.hpp"\n',
        bridge='halo2::native_object_loop_audio_mark_active_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '18f900': dict(
        pin='9b11a3ff0e587825be0c1abfe45f658bde0ce733a3cf62ff826ed6775e61320b',
        unit='#include "halo2/source_object_loop_audio_tu15.hpp"',
        include='#include "audio/native_tu15_object_loop_audio_mark_audible_clusters.hpp"\n',
        bridge='halo2::native_object_loop_audio_mark_audible_clusters_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v){{run_253070(v);}})',
        direct=('253070',), dispatched=()),
    '190460': dict(
        pin='16c0c78526929a86d03711c8191e3c668c7e1b3d47029d1980fa30316c8f5940',
        unit='#include "halo2/source_object_loop_audio_tu15.hpp"',
        include='#include "audio/native_tu15_object_loop_audio_point_within_listener_radius.hpp"\n',
        bridge='halo2::native_object_loop_audio_point_within_listener_radius_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '18d960': dict(
        pin=('012c8c201c4a6db47555bc13abbacbd453ff51d10f9ca321fc0e156ca864269a', '91ef77c66a1c95eb3e8cabd3d0455d226cda93049600e1e39527a324b354e24a'),
        unit=('#include "halo2/source_object_loop_audio_tu15.hpp"', '#include "halo2/source_scene_device_constructor_tu15.hpp"'),
        include='#include "audio/native_tu15_object_loop_audio_project_portal_arc.hpp"\n',
        bridge=('halo2::native_object_loop_audio_project_portal_arc_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})', 'halo2::native_object_loop_audio_project_portal_arc_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v,std::uint32_t target,std::uint32_t site){{switch(target){{case 0x14dd70u:run_14dd70(v);break;default:dispatch(v,target,site,false);break;}}}})'),
        direct=((), ('14dd70',)), dispatched=(('14dd70', '32ccd8'), ('32ccd8',))),
    '18b580': dict(
        pin='058fdbb8b8ff7346c51295aca1505798267a39eb590740bae05d6f3c4bfc2500',
        unit='#include "halo2/source_object_loop_audio_tu15.hpp"',
        include='#include "audio/native_tu15_object_loop_audio_quantize_gain_word.hpp"\n',
        bridge='halo2::native_object_loop_audio_quantize_gain_word_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '129dd0': dict(
        pin='028de37678b0443c185fcf48a0e658c4e99ff46417aa329442d8aa40456f2a42',
        unit='#include "halo2/source_object_loop_audio_tu15.hpp"',
        include='#include "audio/native_tu15_object_loop_audio_set_active_environment.hpp"\n',
        bridge='halo2::native_object_loop_audio_set_active_environment_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '220640': dict(
        pin='773cd75eccee344827023dfa29eeaa8e831b863c5f11e95e739c72e0351093c0',
        unit='#include "halo2/source_object_loop_audio_tu15.hpp"',
        include='#include "audio/native_tu15_object_loop_audio_stop_looping_sound.hpp"\n',
        bridge='halo2::native_object_loop_audio_stop_looping_sound_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})',
        direct=(), dispatched=('220320', '220370', '2208e0')),
    '220c60': dict(
        pin='53dfc3e25c8d5a6052c0d7053b8f0e3f225d72b198a0f6dab315b5a9add4a9fb',
        unit='#include "halo2/source_object_loop_audio_tu15.hpp"',
        include='#include "audio/native_tu15_object_loop_audio_submit_looping_sound.hpp"\n',
        bridge='halo2::native_object_loop_audio_submit_looping_sound_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})',
        direct=(), dispatched=('129900', '12a810', '12d320', '12d6f0', '145200', '198cf0', '198d80', '21f960', '2218c0', '221a80', '222280', '222320', '222350', '222710', '222830', '223990', '223a70', '30bd0')),
    '18ed80': dict(
        pin='79d51df6aef4562b27203973e31a71268725263bf82c16542532326079440aff',
        unit='#include "halo2/source_object_loop_audio_tu15.hpp"',
        include='#include "audio/native_tu15_object_loop_audio_tick_impulse_slots.hpp"\n',
        bridge='halo2::native_object_loop_audio_tick_impulse_slots_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v,std::uint32_t target,std::uint32_t site){{switch(target){{case 0x18f510u:run_18f510(v);break;default:dispatch(v,target,site,false);break;}}}})',
        direct=('18f510',), dispatched=('213690', 'bcdf0')),
    '18dc70': dict(
        pin=('21050b42006ac38e17d8519c50744762b7260501e48facfcaa70b54733027dff', '22f0d1e6f1b700ea3c382b3240246b6cfff7ac7fa0a7b380c827c3f50fa96f88'),
        unit=('#include "halo2/source_object_loop_audio_tu15.hpp"', '#include "halo2/source_scene_device_constructor_tu15.hpp"'),
        include='#include "audio/native_tu15_object_loop_audio_update_background_sounds.hpp"\n',
        bridge=('halo2::native_object_loop_audio_update_background_sounds_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})', 'halo2::native_object_loop_audio_update_background_sounds_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v,std::uint32_t target,std::uint32_t site){{switch(target){{case 0x14dd70u:run_14dd70(v);break;case 0x16e6a0u:run_16e6a0(v);break;case 0x190520u:run_190520(v);break;default:dispatch(v,target,site,false);break;}}}})'),
        direct=((), ('14dd70', '16e6a0', '190520')), dispatched=(('14dd70', '16e6a0', '190520'), ())),
    '18ee50': dict(
        pin='38f1b62ba240fc1960c441fe6c64e23630a9c175f2b6827ce5daefc4cb34f9d0',
        unit='#include "halo2/source_object_loop_audio_tu15.hpp"',
        include='#include "audio/native_tu15_object_loop_audio_update_frame.hpp"\n',
        bridge='halo2::native_object_loop_audio_update_frame_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v,std::uint32_t target,std::uint32_t site){{switch(target){{case 0x129dd0u:run_129dd0(v);break;case 0x18d5a0u:run_18d5a0(v);break;case 0x18e970u:run_18e970(v);break;case 0x18ed80u:run_18ed80(v);break;case 0x18f900u:run_18f900(v);break;case 0x18ffb0u:run_18ffb0(v);break;case 0x223da0u:run_223da0(v);break;case 0x22c560u:run_22c560(v);break;default:dispatch(v,target,site,false);break;}}}})',
        direct=('129dd0', '18d5a0', '18e970', '18ed80', '18f900', '18ffb0', '223da0', '22c560'), dispatched=('129f10', '16e8a0', 'bbd50', 'bc330', 'bcdf0')),
    '18d390': dict(
        pin='dc27dc2ec79a01bbc3ea606a9a6ae4f3a9ec96bf7ec0ca4198fb502920b75430',
        unit='#include "halo2/source_object_loop_audio_tu15.hpp"',
        include='#include "audio/native_tu15_object_loop_audio_update_gain.hpp"\n',
        bridge='halo2::native_object_loop_audio_update_gain_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})',
        direct=(), dispatched=('18bd80',)),
    '18e970': dict(
        pin=('ec8f8eba295fa5e918c37e7a4ad65769aeb04bf1644c5b9d9e1cd823eacf7f88', 'd39f594e0178e5394fbde41b4934a8254bd91852156da5cdb1c0783380377e6b'),
        unit=('#include "halo2/source_object_loop_audio_tu15.hpp"', '#include "halo2/source_scene_device_constructor_tu15.hpp"'),
        include='#include "audio/native_tu15_object_loop_audio_update_listener_reverb.hpp"\n',
        bridge='halo2::native_object_loop_audio_update_listener_reverb_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v,std::uint32_t target,std::uint32_t site){{switch(target){{case 0x129170u:run_129170(v);break;case 0x18d960u:run_18d960(v);break;case 0x18dc70u:run_18dc70(v);break;case 0x190a80u:run_190a80(v);break;default:dispatch(v,target,site,false);break;}}}})',
        direct=('129170', '18d960', '18dc70', '190a80'), dispatched=('18cdd0',)),
    '18d5a0': dict(
        pin='fb8a82eb0f97c976b4862d4a67ea957289403235afbf301fd7fbbc5577ebcce7',
        unit='#include "halo2/source_object_loop_audio_tu15.hpp"',
        include='#include "audio/native_tu15_object_loop_audio_update_looping_sound.hpp"\n',
        bridge='halo2::native_object_loop_audio_update_looping_sound_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v,std::uint32_t target,std::uint32_t site){{switch(target){{case 0x18f9b0u:run_18f9b0(v);break;case 0x18ffb0u:run_18ffb0(v);break;case 0x190460u:run_190460(v);break;case 0x1904d0u:run_1904d0(v);break;case 0x220640u:run_220640(v);break;case 0x220c60u:v.required(site,0x220c60u,false);break;default:dispatch(v,target,site,false);break;}}}})',
        direct=('18f9b0', '18ffb0', '190460', '1904d0', '220640'), dispatched=('16e8a0', '18bbc0', 'bbe00', 'bbff0', 'bc200', 'bcb70')),
    '22c560': dict(
        pin='84e348b457ddc9a1cb24d24cf7a79ba9e3f09014b8a86196ad2c139092285376',
        unit='#include "halo2/source_object_loop_audio_tu15.hpp"',
        include='#include "audio/native_tu15_object_loop_audio_update_sound_effects.hpp"\n',
        bridge='halo2::native_object_loop_audio_update_sound_effects_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v,std::uint32_t target,std::uint32_t site){{switch(target){{case 0x226370u:run_226370(v);break;default:dispatch(v,target,site,false);break;}}}})',
        direct=('226370',), dispatched=('13de70', '18fe80', '1903a0', '224040', '2292e0')),
    '157220': dict(
        pin='6988011e00bfdf4c6a034d25fc9db0d2027241943920af3c6387af3af68e5059',
        unit='#include "halo2/source_campaign_camera_tu15.hpp"',
        include='#include "campaign/native_tu15_campaign_camera_accumulate_camera_shake.hpp"\n',
        bridge='halo2::native_campaign_camera_accumulate_camera_shake_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v,std::uint32_t target,std::uint32_t site){{switch(target){{case 0x157010u:run_157010(v);break;default:dispatch(v,target,site,false);break;}}}})',
        direct=('157010',), dispatched=('1447e0', '145560', '17f790', '17f8a0')),
    '3f440': dict(
        pin='2db8f52896d6f21638ef4169e714dc3fb1847c21b861f043518390fc1d80a68c',
        unit='#include "halo2/source_campaign_camera_tu15.hpp"',
        include='#include "campaign/native_tu15_campaign_camera_activate_cluster_pvs.hpp"\n',
        bridge='halo2::native_campaign_camera_activate_cluster_pvs_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})',
        direct=(), dispatched=('171440',)),
    '171a50': dict(
        pin='1d901cd1fdce29b601aaa0e1381b7ea4756f49a6b2f76668a0cff19982741653',
        unit='#include "halo2/source_campaign_camera_tu15.hpp"',
        include='#include "campaign/native_tu15_campaign_camera_apply_camera_shake_and_clip.hpp"\n',
        bridge='halo2::native_campaign_camera_apply_camera_shake_and_clip_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v,std::uint32_t target,std::uint32_t site){{switch(target){{case 0x157220u:run_157220(v);break;case 0x174b60u:run_174b60(v);break;default:dispatch(v,target,site,false);break;}}}})',
        direct=('157220', '174b60'), dispatched=('11e600', '122b60', '145560', '158290', 'b1720')),
    '174690': dict(
        pin='6a7951e04cbc68cc7f8f6245381cdfc9c170e79cbcc96238c4d0f84aee3e8942',
        unit='#include "halo2/source_campaign_camera_tu15.hpp"',
        include='#include "campaign/native_tu15_campaign_camera_bisect_camera_collision_distance.hpp"\n',
        bridge='halo2::native_campaign_camera_bisect_camera_collision_distance_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v,std::uint32_t target,std::uint32_t site){{switch(target){{case 0x174b60u:run_174b60(v);break;default:dispatch(v,target,site,false);break;}}}})',
        direct=('174b60',), dispatched=('11e600', '16c620')),
    '173a60': dict(
        pin='7d01616a0bbebcc48a8072179c19239cd79a559561934f21a43975cf30f35945',
        unit='#include "halo2/source_campaign_camera_tu15.hpp"',
        include='#include "campaign/native_tu15_campaign_camera_compute_camera_orientation_delta.hpp"\n',
        bridge='halo2::native_campaign_camera_compute_camera_orientation_delta_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v,std::uint32_t target,std::uint32_t site){{switch(target){{case 0x144ff0u:run_144ff0(v);break;default:dispatch(v,target,site,false);break;}}}})',
        direct=('144ff0',), dispatched=()),
    '16f550': dict(
        pin='7cc458ada6d561a7f19b82254601760e7a21bd370d2552f349dcdec95fd46f99',
        unit='#include "halo2/source_campaign_camera_tu15.hpp"',
        include='#include "campaign/native_tu15_campaign_camera_copy_object_camera_block.hpp"\n',
        bridge='halo2::native_campaign_camera_copy_object_camera_block_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})',
        direct=(), dispatched=('bcdf0',)),
    '173a10': dict(
        pin='a1f7d166f1081a4c62a0355510f943e1876dea122ff7cf2d1363411d9335410a',
        unit='#include "halo2/source_campaign_camera_tu15.hpp"',
        include='#include "campaign/native_tu15_campaign_camera_diff_camera_pose_state.hpp"\n',
        bridge='halo2::native_campaign_camera_diff_camera_pose_state_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v,std::uint32_t target,std::uint32_t site){{switch(target){{case 0x173a60u:run_173a60(v);break;default:dispatch(v,target,site,false);break;}}}})',
        direct=('173a60',), dispatched=()),
    '16fe00': dict(
        pin='593e9ae6b74ab728369f20d76c5cebb70823034fbc962b209775df57b863511b',
        unit='#include "halo2/source_campaign_camera_tu15.hpp"',
        include='#include "campaign/native_tu15_campaign_camera_evaluate_animated_camera_pose.hpp"\n',
        bridge='halo2::native_campaign_camera_evaluate_animated_camera_pose_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})',
        direct=(), dispatched=('11e010', '11fa50', '144bf0', '145560', '1751b0', '1d3180', '1d3350', '1d3380', '1d4200', '1e3150', '1e5360', 'bcdf0')),
    '173050': dict(
        pin='08daac223459a87bc83a5feddd31132947968586dc118ebdfbf6188d511c1a42',
        unit='#include "halo2/source_campaign_camera_tu15.hpp"',
        include='#include "campaign/native_tu15_campaign_camera_evaluate_camera_cubic_splines.hpp"\n',
        bridge='halo2::native_campaign_camera_evaluate_camera_cubic_splines_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '173250': dict(
        pin='1e7994331ea0a526696e6d24d701c5c988256bd8f6ad666f99ed586b30e18cc7',
        unit='#include "halo2/source_campaign_camera_tu15.hpp"',
        include='#include "campaign/native_tu15_campaign_camera_evaluate_camera_quartic_splines.hpp"\n',
        bridge='halo2::native_campaign_camera_evaluate_camera_quartic_splines_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '16f6a0': dict(
        pin='ac1d4c8879d0ec56c4655bc26dda552db6cf89fae9c748b299218d31ca46bfb4',
        unit='#include "halo2/source_campaign_camera_tu15.hpp"',
        include='#include "campaign/native_tu15_campaign_camera_evaluate_scripted_camera_mode.hpp"\n',
        bridge='halo2::native_campaign_camera_evaluate_scripted_camera_mode_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v,std::uint32_t target,std::uint32_t site){{switch(target){{case 0x16f110u:run_16f110(v);break;case 0x16f550u:run_16f550(v);break;case 0x16fe00u:run_16fe00(v);break;default:dispatch(v,target,site,false);break;}}}},[](std::uint32_t p,SourcePhysicsContactImage image){{return canonical_branch(p,image);}})',
        direct=('16f110', '16f550', '16fe00'), dispatched=('1203d0', '144910', '144a60', '145810', '16ecb0', '175380', '2453d0', 'bcdf0')),
    '16f110': dict(
        pin='bdcca531e7ce643efea11221026cec9be10dba4ff9e1b75a08d23376c2d2d1bb',
        unit='#include "halo2/source_campaign_camera_tu15.hpp"',
        include='#include "campaign/native_tu15_campaign_camera_get_cinematic_camera_object.hpp"\n',
        bridge='halo2::native_campaign_camera_get_cinematic_camera_object_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})',
        direct=(), dispatched=('bcdf0',)),
    '173490': dict(
        pin='70b3595206eab9755feb453333d8d9b5dbdcb748e5af7a0bba1703b119bf1e90',
        unit='#include "halo2/source_campaign_camera_tu15.hpp"',
        include='#include "campaign/native_tu15_campaign_camera_integrate_camera_quintic_splines.hpp"\n',
        bridge='halo2::native_campaign_camera_integrate_camera_quintic_splines_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v,std::uint32_t target,std::uint32_t site){{switch(target){{case 0x173bd0u:run_173bd0(v);break;default:dispatch(v,target,site,false);break;}}}})',
        direct=('173bd0',), dispatched=()),
    '174b60': dict(
        pin='a9301c5b0e6bc2265e7c5266e83e12e8a7c18b6e048cb4850a762618dde2d34a',
        unit='#include "halo2/source_campaign_camera_tu15.hpp"',
        include='#include "campaign/native_tu15_campaign_camera_raycast_camera_segment.hpp"\n',
        bridge='halo2::native_campaign_camera_raycast_camera_segment_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})',
        direct=(), dispatched=('16c620',)),
    '173e30': dict(
        pin='7f7a25e85d7a6e7b4bc0e74d150ad19823e0094bcb8fb546178ae9a178eb6fe3',
        unit='#include "halo2/source_campaign_camera_tu15.hpp"',
        include='#include "campaign/native_tu15_campaign_camera_resolve_camera_collision_and_pvs.hpp"\n',
        bridge='halo2::native_campaign_camera_resolve_camera_collision_and_pvs_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v,std::uint32_t target,std::uint32_t site){{switch(target){{case 0x174690u:run_174690(v);break;default:dispatch(v,target,site,false);break;}}}})',
        direct=('174690',), dispatched=('11e600', '174bf0', '3f4f0', 'b1720')),
    '11e720': dict(
        pin='9ade5fe0c795cb81c8b60db93affeda4cfe77b02dbd376e3416c22aa58bd5d27',
        unit='#include "halo2/source_campaign_camera_tu15.hpp"',
        include='#include "campaign/native_tu15_campaign_camera_resolve_leaf_cluster.hpp"\n',
        bridge='halo2::native_campaign_camera_resolve_leaf_cluster_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '16fd40': dict(
        pin='b05f41b1e2892c910b9c10731b93213fa6ebcf9ec2ba2fb7e980538a63e84330',
        unit='#include "halo2/source_campaign_camera_tu15.hpp"',
        include='#include "campaign/native_tu15_campaign_camera_resolve_scripted_camera_cluster.hpp"\n',
        bridge='halo2::native_campaign_camera_resolve_scripted_camera_cluster_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v,std::uint32_t target,std::uint32_t site){{switch(target){{case 0x11e720u:run_11e720(v);break;case 0x16f110u:run_16f110(v);break;case 0x16fe00u:run_16fe00(v);break;default:dispatch(v,target,site,false);break;}}}},[](std::uint32_t p,SourcePhysicsContactImage image){{return canonical_branch(p,image);}})',
        direct=('11e720', '16f110', '16fe00'), dispatched=('14cdb0', '244f80')),
    '173bd0': dict(
        pin='9ad74d29f990c25f044e3c7bfefd82ef609d092569891caf8029de8ee4c8b53f',
        unit='#include "halo2/source_campaign_camera_tu15.hpp"',
        include='#include "campaign/native_tu15_campaign_camera_rotate_camera_basis_by_axis_angle.hpp"\n',
        bridge='halo2::native_campaign_camera_rotate_camera_basis_by_axis_angle_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '157010': dict(
        pin='f0043c00b87ae792a0253e357019f9460ac9536ef3a65cec0b7a1ca5da352f1d',
        unit='#include "halo2/source_campaign_camera_tu15.hpp"',
        include='#include "campaign/native_tu15_campaign_camera_sample_camera_shake_transform.hpp"\n',
        bridge='halo2::native_campaign_camera_sample_camera_shake_transform_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '144ff0': dict(
        pin='c7ab40e155392e74b053125d4a5783eb5b3ba5f30bf0a66f534366651f66e153',
        unit='#include "halo2/source_campaign_camera_tu15.hpp"',
        include='#include "campaign/native_tu15_campaign_camera_scale_relative_camera_basis.hpp"\n',
        bridge='halo2::native_campaign_camera_scale_relative_camera_basis_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})',
        direct=(), dispatched=('120150', '144090', '144a60', '145560')),
    '158560': dict(
        pin='22a3954e9d4b13ca34c9c9b77a0afc232aa777f91b480cc6c8534d0ea657348c',
        unit='#include "halo2/source_campaign_camera_tu15.hpp"',
        include='#include "campaign/native_tu15_campaign_camera_set_director_cinematic_mode.hpp"\n',
        bridge='halo2::native_campaign_camera_set_director_cinematic_mode_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v,std::uint32_t target,std::uint32_t site){{switch(target){{case 0x158340u:run_158340(v);break;case 0x158900u:run_158900(v);break;default:dispatch(v,target,site,false);break;}}}})',
        direct=('158340', '158900'), dispatched=()),
    '16f5a0': dict(
        pin='1eb8fa496ba438764c4e88c6bdf99dbd6ac25f9aa039aca3ec79d72eff54cf38',
        unit='#include "halo2/source_campaign_camera_tu15.hpp"',
        include='#include "campaign/native_tu15_campaign_camera_set_scripted_camera_fov.hpp"\n',
        bridge='halo2::native_campaign_camera_set_scripted_camera_fov_detail::bridge(s,[](auto &v){{{reference}(v);}})',
        direct=(), dispatched=()),
    '16f150': dict(
        pin='69eb6b88a8a0e8e81f14a247c9ed5571b79587f8688a2d713941773441714de5',
        unit='#include "halo2/source_campaign_camera_tu15.hpp"',
        include='#include "campaign/native_tu15_campaign_camera_set_scripted_camera_point.hpp"\n',
        bridge='halo2::native_campaign_camera_set_scripted_camera_point_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v,std::uint32_t target,std::uint32_t site){{switch(target){{case 0x16f550u:run_16f550(v);break;case 0x1720e0u:run_1720e0(v);break;default:dispatch(v,target,site,false);break;}}}},[](std::uint32_t p,SourcePhysicsContactImage image){{return canonical_branch(p,image);}})',
        direct=('16f550', '1720e0'), dispatched=('120920', '145070', '145140', '157fe0', '30bd0')),
    '172d70': dict(
        pin='2439f29c207ba19ee298ec2e80640ae2667805059910ba59e4d6771a11518ce9',
        unit='#include "halo2/source_campaign_camera_tu15.hpp"',
        include='#include "campaign/native_tu15_campaign_camera_solve_camera_spline_coefficients.hpp"\n',
        bridge='halo2::native_campaign_camera_solve_camera_spline_coefficients_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})',
        direct=(), dispatched=('175380',)),
    '16edd0': dict(
        pin='d93e14c3f261d926e528bdf6abece2de7d37cac6fb5986ab27526e48f4c340cc',
        unit='#include "halo2/source_campaign_camera_tu15.hpp"',
        include='#include "campaign/native_tu15_campaign_camera_start_animated_camera_track.hpp"\n',
        bridge='halo2::native_campaign_camera_start_animated_camera_track_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})',
        direct=(), dispatched=('11e010', '1d3180', '1d3350', '1d3380', '1e3150', '1e5360', 'bcdf0')),
    '1723d0': dict(
        pin='ccf1cdd036c0aae03cb0af41a2d86d3fb704e5058708a9904c61f8f3dfce07a5',
        unit='#include "halo2/source_campaign_camera_tu15.hpp"',
        include='#include "campaign/native_tu15_campaign_camera_step_camera_mode_frame.hpp"\n',
        bridge='halo2::native_campaign_camera_step_camera_mode_frame_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}})',
        direct=(), dispatched=('144090', '145560', '175380')),
    '172cf0': dict(
        pin='557b2abb75f157923d73add717503b3a8268072a9168d6e26ec77b14e320e1c8',
        unit='#include "halo2/source_campaign_camera_tu15.hpp"',
        include='#include "campaign/native_tu15_campaign_camera_tick_camera_controller.hpp"\n',
        bridge='halo2::native_campaign_camera_tick_camera_controller_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v,std::uint32_t target,std::uint32_t site){{switch(target){{case 0x172d70u:run_172d70(v);break;case 0x173050u:run_173050(v);break;case 0x173250u:run_173250(v);break;case 0x173490u:run_173490(v);break;case 0x173a10u:run_173a10(v);break;default:dispatch(v,target,site,false);break;}}}})',
        direct=('172d70', '173050', '173250', '173490', '173a10'), dispatched=()),
    '1720e0': dict(
        pin='01aae452325dea8ac7abca4803f6cab120e4bccc3eeeac57123efd3f5c35fb58',
        unit='#include "halo2/source_campaign_camera_tu15.hpp"',
        include='#include "campaign/native_tu15_campaign_camera_update_player_cameras.hpp"\n',
        bridge='halo2::native_campaign_camera_update_player_cameras_detail::bridge(s,[](auto &v){{{reference}(v);}},[](auto &v,std::uint32_t target,std::uint32_t site){{switch(target){{case 0x171a50u:run_171a50(v);break;case 0x1723d0u:run_1723d0(v);break;case 0x172cf0u:run_172cf0(v);break;case 0x173e30u:run_173e30(v);break;case 0x3f440u:run_3f440(v);break;default:dispatch(v,target,site,false);break;}}}})',
        direct=('171a50', '1723d0', '172cf0', '173e30', '3f440'), dispatched=('14cdb0', '3f4f0')),
}


def body(text, name, *, complete_cfg=False):
    opening = r'static void run_' + name + r'\((\w+) &s\) \{'
    # The 1CD7F0 body already contains a braced native row handler in
    # the canonical unit. Authenticate the return path following it too.
    if not complete_cfg and name != '1cd7f0':
        return re.search(opening + r'.*?\n\}', text, re.S)
    start = re.search(opening, text)
    if start is None:
        return None
    following = re.compile(r'^static void run_[0-9a-f]+\(\w+ &s\) \{', re.M).search(text, start.end())
    end = following.start() if following else len(text)
    closing = r'\nthrow std::runtime_error\("Original solver fell outside authenticated CFG"\);\n\}'
    return re.compile(opening + r'.*?' + closing, re.S).match(text, start.start(), end)


def digest(found):
    return hashlib.sha256(found[0].replace(found[1] + ' &s', 'STATE &s').encode()).hexdigest()


def reference_name(name):
    return f'native_frame_misc_reference_{name}'


def markers(name):
    return (f'// BEGIN native frame misc reference {name}\n', f'// END native frame misc reference {name}\n',
            f'\n    // BEGIN native frame misc {name}\n', f'\n    // END native frame misc {name}')


def bridge(name, found=None):
    """An owner's bridge; copies whose units differ in what the bridge passes
    (a child route, a symbol hook) give one bridge per pin, in pin order."""
    owner = OWNERS[name]
    if isinstance(owner['bridge'], str):
        return owner['bridge']
    if found is None:
        raise ValueError(f'{name} has a bridge per pin: name the copy')
    return owner['bridge'][alternatives(owner['pin']).index(digest(found))]


def children(name, found, route):
    """Resolve a single child list or per-pin lists for units with mixed routes."""
    owner = OWNERS[name]
    routes = owner[route]
    if routes and isinstance(routes[0], tuple):
        return routes[alternatives(owner['pin']).index(digest(found))]
    return routes


# These effects may run under the temporary weapon-birth collector.
# A service can change the instruction policy or the outer store observer.
# Resume at its actual return address without replaying the child.
EFFECT_RETURNS = {
    '17bd40': ('17bd9b', '17bdad', '17bddf', '17bdfa', '17be16', '17be7c', '17be96'),
    '17c370': ('17c3bc', '17c3c7', '17c3e8', '17c468', '17c481', '17c49c', '17c4b3', '17c4d6', '17c523', '17c53e', '17c561', '17c56c', '17c572'),
    '17ba50': ('17ba7d', '17ba8a', '17ba93', '17baf9'),
    '17c5c0': ('17c604', '17c62f', '17c63c', '17c678'),
    '178920': ('178939', '178977', '17898f', '17899a', '1789d7'),
}


def effect_return_labels(text, name):
    for pc in EFFECT_RETURNS[name]:
        site = (rf'^(?:L{pc}: )?(?=(?:s\.instruction_literal|'
                rf'if\(s\.services\.instruction\)\{{s\.services\.instruction)\(0x{pc}u\))')
        text, count = re.subn(site, f'L{pc}: ', text, flags=re.M)
        if count != 1:
            raise ValueError(f'Changed {name} effect return at {pc}')
    return text


def prefix(name, found=None):
    begin, end = markers(name)[2:]
    invoke = bridge(name, found).format(reference=reference_name(name))
    # DeathCycle calls 3EB10 and BCB70 through the World. CombatAction shares the
    # 17BA50 source pin, so the pin alone cannot authorize this transfer.
    if (name in ('17ba50', '17c5c0', '17c370') and found is not None and
            '#include "halo2/death_cycle_runtime_tu15.hpp"' in found.string):
        invoke = invoke.replace('::bridge(', '::bridge<true>(', 1)
    # CombatAction shares the dispatched 145560 product, but keeps its own
    # 3EB10 path. The other two 17BA50 units call their local matrix owner.
    if (name == '17ba50' and found is not None and
            '#include "halo2/source_combat_action_tu15.hpp"' in found.string):
        invoke = invoke.replace('::bridge(', '::bridge<false,true>(', 1)
    continuations = OWNERS[name].get('continuations', ())
    if name in EFFECT_RETURNS:
        if not invoke.endswith(')') or continuations:
            raise ValueError(f'Changed {name} effect bridge')
        continuations = EFFECT_RETURNS[name]
        invoke = 'halo2::native_observed_effect::enter([&]{return ' + invoke[:-1] + ',true);})'
    if not continuations:
        return begin + f'    if({invoke})return;' + end
    # The original entry remains available. A partially native call resumes
    # with the already-published register state at its real source case.
    labels = ''.join(f'        case 0x{pc}u:goto L{pc};\n' for pc in continuations)
    return (begin + f'    switch({invoke}){{\n        case 0u:return;\n'
            + labels + '        case 0xffffffffu:break;\n'
            + '        default:throw std::logic_error("Invalid native authored function continuation");\n    }'
            + end)


# Packed SSE whose operands both hold NaNs takes the destination's payload.
# Without instruction callbacks the compiler may swap a commutative
# intrinsic's operands, so the verification reference pins the original's
# destination (as tools/specialize_native_operands.py pins the matrix
# leaves); the owner's adapter includes physics/runtime/native_tu15_packed_sse.hpp.
PACKED = {'_mm_add_ps(': 'halo2::native_packed_sse::add(', '_mm_mul_ps(': 'halo2::native_packed_sse::multiply('}

# REPE CMPSD in 19AE70 reads the player identity (ESI) before the roster
# identity (EDI). Spell out that order for both translated routes because C++
# does not specify the order of evaluation of the subtraction's arguments.
DEPARTURE_COMPARE = re.compile(
    r'(0x19af88u\);\}? while\(s\.gp\[1\]\)\{)'
    r's\.flags\.minus\(r\(s\.memory,s\.gp\[6\],4\),r\(s\.memory,s\.gp\[7\],4\),4\);')
DEPARTURE_COMPARE_ORDERED = (
    r'\g<1>const auto player=r(s.memory,s.gp[6],4);'
    'const auto roster=r(s.memory,s.gp[7],4);s.flags.minus(player,roster,4);')
HOST_MATCH_COMPARE = re.compile(
    r'(0x87916u\);\}? while\(s\.gp\[1\]\)\{)'
    r's\.flags\.minus\(r\(s\.memory,s\.gp\[6\],2\),r\(s\.memory,s\.gp\[7\],2\),2\);')
HOST_MATCH_COMPARE_ORDERED = (
    r'\g<1>const auto left=r(s.memory,s.gp[6],2);'
    'const auto right=r(s.memory,s.gp[7],2);s.flags.minus(left,right,2);')
SNAPSHOT_WEAPONS_COMPARE = re.compile(
    r'(0x155271u\);\}? while\(s\.gp\[1\]\)\{)'
    r's\.flags\.minus\(r\(s\.memory,s\.gp\[6\],1\),r\(s\.memory,s\.gp\[7\],1\),1\);')
SNAPSHOT_WEAPONS_COMPARE_ORDERED = (
    r'\g<1>const auto left=r(s.memory,s.gp[6],1);'
    'const auto right=r(s.memory,s.gp[7],1);s.flags.minus(left,right,1);')
SAVE_PROFILE_COMPARE = re.compile(
    r'(0x192afau\);\}? while\(s\.gp\[1\]\)\{)'
    r's\.flags\.minus\(r\(s\.memory,s\.gp\[6\],4\),r\(s\.memory,s\.gp\[7\],4\),4\);')
SAVE_PROFILE_COMPARE_ORDERED = (
    r'\g<1>const auto left=r(s.memory,s.gp[6],4);'
    'const auto right=r(s.memory,s.gp[7],4);s.flags.minus(left,right,4);')
COMMIT_DSP_BLOCKS_COMPARE = re.compile(
    r'(0x22645du\);\}? while\(s\.gp\[1\]\)\{)'
    r's\.flags\.minus\(r\(s\.memory,s\.gp\[6\],1\),r\(s\.memory,s\.gp\[7\],1\),1\);')
COMMIT_DSP_BLOCKS_COMPARE_ORDERED = (
    r'\g<1>const auto left=r(s.memory,s.gp[6],1);'
    'const auto right=r(s.memory,s.gp[7],1);s.flags.minus(left,right,1);')

# Scalar SSE preserves the destination's upper lanes and selects its NaN
# payload when both inputs are NaNs. Pin distinct-operand commutative
# instructions in the retained body and in its verification reference.
SCALAR_ARITHMETIC_SITES = {
    '_mm_sub_ss': ('halo2::native_tu15_leaves::ordered_difference_ss', {
        '333f0': (('33512', 1),),
        '3d7e0': (('3d997', 2), ('3d9a2', 0), ('3da23', 2), ('3dab3', 1)),
        'e1c10': (('e1d1e', 0), ('e1d2b', 0), ('e1d3a', 0)),
        '1aef30': (('1aef5c', 5), ('1aef69', 6), ('1aef76', 7), ('1aefb0', 4), ('1aefba', 3), ('1aefc8', 1),
                   ('1aefd8', 2), ('1aeff2', 0), ('1aeffe', 1), ('1af086', 0), ('1af08f', 3), ('1af0a2', 1),
                   ('1af0bf', 4), ('1af16d', 3), ('1af176', 2), ('1af17f', 0)),
        '1af1a0': (('1af1c3', 0), ('1af1cc', 4), ('1af1df', 5), ('1af201', 3), ('1af2ae', 3), ('1af2b7', 2),
                   ('1af2c0', 1)),
        '1ad460': (('1ad491', 3), ('1ad495', 0), ('1ad4d1', 0), ('1ad4d5', 1)),
        '1aea30': (('1aeb22', 0), ('1aeb34', 0), ('1aeb44', 0), ('1aebdb', 0), ('1aebe9', 0), ('1aebf8', 0)),
        '1aece0': (('1aecfd', 1), ('1aed05', 3), ('1aed0a', 2)),
    }),
    '_mm_mul_ss': ('halo2::native_tu15_leaves::ordered_mul_ss', {
        '333f0': (('334d8', 1), ('334e2', 0), ('334f8', 1), ('33535', 1), ('33539', 1)),
        '3d7e0': (('3d946', 0), ('3d992', 2), ('3da2b', 2), ('3dab7', 1)),
        'e1c10': (('e1cae', 1), ('e1cc0', 1), ('e1cd9', 1), ('e1d76', 0), ('e1d94', 1), ('e1da1', 1), ('e1daf', 1)),
        '1aef30': (('1aef3d', 0), ('1aef42', 5), ('1aef4c', 6), ('1aef54', 7), ('1aef64', 0), ('1aef71', 0),
                   ('1aef7d', 0), ('1aef84', 1), ('1aef8f', 1), ('1aefcf', 0), ('1aefd4', 2), ('1aefe0', 0),
                   ('1aefe9', 4), ('1aefed', 1), ('1aeffa', 4), ('1af002', 0), ('1af006', 1), ('1af011', 2),
                   ('1af03b', 1), ('1af04a', 1), ('1af05e', 1), ('1af0a7', 2), ('1af0ab', 5), ('1af0b6', 5),
                   ('1af0c7', 2), ('1af0d2', 0), ('1af0e0', 1), ('1af0eb', 3), ('1af0f2', 4), ('1af0fd', 4),
                   ('1af10e', 5)),
        '1af1a0': (('1af1e4', 1), ('1af1e8', 2), ('1af1f5', 2), ('1af20a', 2), ('1af217', 1), ('1af21f', 0),
                   ('1af22a', 3), ('1af231', 4), ('1af23c', 4), ('1af24e', 5)),
        '1ad460': (('1ad479', 1), ('1ad4a6', 2), ('1ad4b8', 0), ('1ad4c7', 0), ('1ad4dd', 0)),
        '1ae2b0': (('1ae36d', 5), ('1ae371', 0), ('1ae37c', 5), ('1ae3a9', 5), ('1ae3af', 5), ('1ae3bb', 5),
                   ('1ae3c2', 0), ('1ae3cd', 1), ('1ae3d4', 0), ('1ae3df', 0), ('1ae3ed', 1), ('1ae3f1', 1)),
        '1ae7f0': (('1ae9b9', 0),),
        '1aea30': (('1aec30', 0), ('1aec3a', 1), ('1aec47', 1)),
        '1aece0': (('1aed0f', 0), ('1aed18', 3), ('1aed21', 2), ('1aee63', 0)),
        '145b70': (('145b96', 0), ('145ba0', 1), ('145bad', 1), ('145bbe', 0), ('145bc8', 1), ('145bd5', 1),
                   ('145be8', 0), ('145bf2', 1), ('145bff', 1)),
        '1ce8d0': (('1ce90d', 1),),
        '25800': (('258c2', 0),),
        '29be40': (('29bf41', 5), ('29bf64', 5), ('29bf72', 5), ('29bf7e', 5), ('29bf8c', 5), ('29bf9a', 5)),
        'e05d0': (('e061c', 4), ('e0630', 4), ('e069e', 3), ('e06b2', 3)),
        '1ee3d0': (('1ee517', 0), ('1ee51b', 6), ('1ee535', 0), ('1ee539', 6),
                   ('1ee556', 0), ('1ee55f', 1), ('1ee5a7', 0), ('1ee5bb', 0)),
        '24ffe0': (('250038', 1), ('250065', 1)),
        'd05a0': (('d0655', 7), ('d0659', 4), ('d0662', 0), ('d066f', 0), ('d0676', 3), ('d0686', 0),
                  ('d06c2', 3), ('d06c6', 4), ('d06ca', 5), ('d06dc', 3), ('d06ee', 4), ('d0700', 5),
                  ('d070a', 1), ('d070e', 6), ('d071c', 0), ('d0720', 6), ('d0728', 1),
                  ('d0748', 1), ('d0750', 7), ('d0758', 0),
                  ('d0772', 2), ('d0776', 0), ('d078c', 0), ('d0796', 2),
                  ('d08e5', 2), ('d08e9', 3), ('d0901', 2), ('d0908', 3), ('d0924', 2), ('d0930', 0)),
        'e18d0': (('e1a38', 4), ('e1a3f', 0), ('e1a58', 5), ('e1a6f', 3), ('e1abf', 2), ('e1acb', 2),
                  ('e1ad1', 3), ('e1ad5', 3), ('e1ae3', 0), ('e1ae7', 6), ('e1af4', 1),
                  ('e1b02', 4), ('e1b06', 4), ('e1b0c', 7)),
        'cdf30': (('cdfc3', 0), ('cdfd1', 3), ('cdfec', 7), ('cdff0', 2), ('cdff8', 4), ('cdfff', 3),
                  ('ce007', 7), ('ce00e', 1), ('ce012', 4), ('ce016', 3), ('ce01a', 2), ('ce01e', 0),
                  ('ce097', 3), ('ce09b', 4), ('ce0a9', 4), ('ce0c3', 3), ('ce0c7', 4), ('ce0d5', 4),
                  ('ce0f3', 3), ('ce0fd', 2), ('ce10b', 1)),
        '185190': (('1853f6', 2), ('1853fa', 1), ('185407', 2), ('18540e', 6), ('185417', 0), ('185424', 2),
                   ('185435', 0), ('18543e', 4), ('18544b', 4), ('18545d', 3), ('185461', 4), ('18546d', 4),
                   ('185479', 0), ('18548e', 2), ('185494', 4), ('18549e', 1),
                   ('185521', 0), ('18552d', 1), ('18553d', 1)),
        'f8bd0': (('f8cf3', 0), ('f8dc7', 2), ('f8de4', 3), ('f8e01', 4), ('f8e1d', 1), ('f8e21', 2),
                  ('f8e25', 3), ('f8ebd', 0), ('f8f2d', 2), ('f8fec', 1), ('f9083', 0)),
        '1ede60': (('1ee098', 1), ('1ee0aa', 1), ('1ee0c2', 1), ('1ee119', 0), ('1ee121', 1), ('1ee139', 2),
                   ('1ee14a', 4), ('1ee151', 7), ('1ee16a', 0), ('1ee171', 2), ('1ee17f', 4), ('1ee183', 1),
                   ('1ee18e', 3), ('1ee19a', 3), ('1ee1a2', 7), ('1ee1b1', 3), ('1ee1be', 2), ('1ee1ce', 3),
                   ('1ee1d2', 5), ('1ee1e3', 2), ('1ee1e7', 6), ('1ee1ef', 4), ('1ee21e', 0), ('1ee228', 1),
                   ('1ee235', 1), ('1ee25a', 1), ('1ee25f', 0), ('1ee268', 4), ('1ee271', 5), ('1ee27b', 7),
                   ('1ee28a', 1), ('1ee296', 1), ('1ee2a4', 1), ('1ee2ab', 6), ('1ee2b8', 1), ('1ee2c4', 1),
                   ('1ee2d3', 1), ('1ee300', 3), ('1ee309', 1), ('1ee318', 3), ('1ee337', 2), ('1ee33b', 1),
                   ('1ee348', 2), ('1ee351', 0), ('1ee360', 2), ('1ee36f', 2), ('1ee377', 1)),
        '1f9c80': (('1f9da4', 2), ('1f9dae', 1), ('1f9db7', 0), ('1f9dc0', 7), ('1f9de0', 2), ('1f9dee', 2),
                   ('1f9df9', 7), ('1f9e59', 2)),
        'bec50': (('bed2a', 0),),
        '1fa510': (('1fa6e6', 3), ('1fa6ea', 1), ('1fa6ee', 2), ('1fa74b', 2), ('1fa792', 7), ('1fa799', 5),
                   ('1fa7a4', 4), ('1fa82b', 1), ('1fa82f', 4), ('1fa833', 0), ('1fa91b', 1), ('1fa91f', 0),
                   ('1fa92d', 1), ('1fa9e2', 4), ('1fa9e6', 5), ('1fa9fe', 0), ('1fab08', 3), ('1fab0e', 2),
                   ('1fab12', 1), ('1fab21', 0), ('1fab28', 5), ('1fab2f', 4), ('1fab3d', 3), ('1fab41', 2),
                   ('1fab45', 1), ('1fab66', 0), ('1fab77', 2), ('1fab7b', 1), ('1fac46', 1), ('1fac51', 0),
                   ('1fac6a', 0)),
        '17c710': (('17c88f', 1), ('17c8e5', 0), ('17c8e9', 4), ('17c8ed', 3), ('17c906', 2), ('17c90a', 1),
                   ('17c91b', 6), ('17c935', 6), ('17c948', 2), ('17c959', 7), ('17c979', 6), ('17c989', 7),
                   ('17c99a', 7), ('17c9c3', 6), ('17c9db', 7), ('17c9e6', 5), ('17c9ec', 1), ('17c9fc', 5),
                   ('17ca08', 6), ('17ca11', 0), ('17ca2d', 7), ('17ca3e', 6), ('17ca4b', 6), ('17ca77', 5),
                   ('17ca83', 6), ('17ca9d', 5), ('17caac', 1), ('17cab5', 0), ('17cabe', 3), ('17cad2', 4),
                   ('17cada', 2), ('17cb6e', 1), ('17cc31', 2), ('17cc40', 2), ('17cc46', 1)),
        'df880': (('df99f', 0), ('dfb03', 3), ('dfb0a', 2), ('dfb11', 1)),
        '135ea0': (('135f12', 1), ('135f16', 3), ('135f1a', 2), ('135f65', 0), ('135f75', 3), ('135f87', 1), ('135fe4', 1), ('135fea', 1)),
        'e6b30': (('e6b58', 0),),
        '14fec0': (('150060', 0),),
        'e58d0': (('e5995', 0), ('e59dc', 1), ('e59e9', 1), ('e5a02', 1), ('e5a22', 1), ('e5a31', 1), ('e5a40', 1),
                  ('e5aa9', 1), ('e5abb', 1), ('e5acd', 1), ('e5ad1', 2), ('e5b1f', 1), ('e5b36', 2), ('e5b4d', 4),
                  ('e5b69', 0), ('e5b6d', 1), ('e5b71', 2)),
        '31f40': (('31fa6', 4), ('31faa', 0), ('31fb6', 4), ('31fc2', 6), ('31fc6', 5), ('31fee', 4)),
        '136030': (('136097', 1), ('1360a4', 0), ('1360ba', 0), ('136106', 0), ('13611a', 0), ('13612f', 0), ('136145', 0)),
        '209f40': (('209f71', 0), ('209f8f', 0)),
        '20a830': (('20a8d1', 0), ('20a94e', 1)),
        '17f8a0': (('17f8c4', 0), ('17f92b', 0), ('17f955', 0), ('17f960', 0), ('17f968', 4), ('17f96c', 4)),
        '20b620': (('20b8e0', 1), ('20b8ed', 1), ('20b8fb', 1), ('20b950', 0)),
        '20a9e0': (('20aa7f', 1), ('20ab57', 1)),
        '20a160': (('20a3eb', 0), ('20a4bb', 0), ('20a53b', 1), ('20a550', 1), ('20a565', 1)),
        '29a9e0': (('29aa62', 0),),
        '49790': (('498ac', 0), ('498bf', 1), ('498d2', 0), ('498df', 2), ('498f0', 0), ('498fd', 3),
                  ('49959', 0), ('49968', 5), ('4997d', 5), ('49990', 5), ('499a0', 0), ('499b1', 5),
                  ('499c6', 5), ('499e4', 0), ('49acd', 1), ('49adb', 1), ('49ae9', 1), ('49af7', 1),
                  ('49b05', 1), ('49b13', 1), ('49b49', 0), ('49b50', 1), ('49b5b', 3), ('49b5f', 1),
                  ('49b66', 7), ('49b77', 2), ('49b8b', 3), ('49b92', 5), ('49b98', 4), ('49baa', 4),
                  ('49bb4', 7), ('49bbe', 6), ('49bd5', 0), ('49bd9', 2), ('49be3', 1), ('49c04', 5),
                  ('49c0e', 3), ('49c16', 4), ('49c3b', 6), ('49c3f', 0), ('49c48', 2), ('49c57', 1),
                  ('49c63', 0), ('49c71', 3), ('49c80', 4), ('49cb5', 2), ('49cc4', 2), ('49cc8', 3),
                  ('49cd6', 5), ('49d14', 1), ('49d22', 1), ('49d30', 1), ('49d43', 1), ('49d7e', 2),
                  ('49d8b', 2), ('49d8f', 1), ('49d9b', 1), ('49daa', 1), ('49dc0', 1), ('49dc4', 1),
                  ('49e1f', 1), ('49e30', 1), ('49e43', 1), ('49e5f', 1), ('49e70', 1), ('49e83', 1),
                  ('49ed9', 1), ('49ef9', 1), ('49efd', 6), ('49f01', 4), ('49f05', 3), ('49f09', 5),
                  ('49f98', 4), ('49fae', 3), ('49fc9', 5), ('49fe4', 1), ('4a00d', 2), ('4a02e', 2),
                  ('4a068', 4), ('4a07e', 3), ('4a099', 5), ('4a0b4', 1), ('4a0dd', 2), ('4a0fe', 2)),
        '2cbd0': (('2cdd3', 2), ('2ce75', 0), ('2cea3', 0)),
        'c39b0': (('c39ef', 1),),
        '31b30': (('31bac', 0), ('31bb2', 1), ('31bb6', 3), ('31bcb', 4), ('31bcf', 0), ('31bd4', 2),
                  ('31bd8', 1), ('31be5', 4), ('31bf2', 4)),
        '166c90': (('166cf5', 1), ('166cf9', 2), ('166cfd', 3), ('166d01', 4), ('166e15', 0), ('166e19', 5),
                   ('166e26', 5), ('166e3c', 0), ('166e40', 5), ('166e4d', 5), ('166e5f', 0), ('166e68', 3),
                   ('166e71', 2), ('166e87', 1), ('166e91', 2), ('166e9e', 2), ('166ea7', 0), ('166f05', 5),
                   ('166f09', 0), ('166f16', 5), ('166f2d', 5), ('166f31', 0), ('166f3e', 5), ('166f50', 0),
                   ('166f59', 3), ('166f62', 2), ('166f78', 1), ('166f82', 2), ('166f8f', 2), ('166f98', 0),
                   ('166ffe', 0), ('167002', 5), ('16700f', 5), ('167025', 0), ('167029', 5), ('167036', 5),
                   ('167048', 0), ('167051', 3), ('16705e', 2), ('167070', 1), ('167079', 0), ('167087', 0),
                   ('167093', 0), ('1670f4', 0), ('1670fe', 5), ('16710b', 5), ('167121', 0), ('167129', 5),
                   ('167136', 5), ('167148', 0), ('167151', 3), ('16715e', 2), ('167170', 1), ('167179', 0),
                   ('167187', 0), ('167193', 0), ('16723a', 0), ('16723e', 5), ('16724b', 5), ('167265', 0),
                   ('167269', 5), ('167276', 5), ('16728b', 0), ('167294', 3), ('16729d', 2), ('1672b6', 1),
                   ('1672c6', 2), ('1672d3', 2), ('1672dc', 0), ('167342', 0), ('167346', 4), ('167353', 4),
                   ('16736d', 0), ('167371', 4), ('16737e', 4), ('167393', 0), ('16739c', 3), ('1673a9', 2),
                   ('1673be', 1), ('1673ce', 2), ('1673de', 2), ('1673e7', 0)),
        '127d70': (('127dda', 0),),
        'c3430': (('c3541', 1),),
        '47860': (('478a9', 3), ('478b5', 2), ('478c1', 1)),
        '217470': (('217523', 0),),
        'c2550': (('c2726', 0), ('c272a', 3), ('c2738', 4), ('c278a', 0), ('c278e', 4), ('c279a', 4),
                  ('c27a2', 0), ('c27af', 4), ('c27c2', 4), ('c27d6', 4), ('c27f4', 3), ('c2800', 2),
                  ('c280e', 1)),
        '1f5620': (('1f56b0', 1), ('1f56bd', 2), ('1f56ce', 2)),
        'e3e20': (('e3efd', 0), ('e3f31', 1), ('e3f3e', 2), ('e3f4f', 2)),
        'c3300': (('c33d0', 2),),
        '1110d0': (('111142', 2), ('111192', 0)),
        '13ecc0': (('13ed06', 0),),
        '13f160': (('13f23b', 0),),
        '16a10': (('16a21', 1), ('16a29', 0)),
        '2b9450': (('2b94b0', 1), ('2b94f8', 1), ('2b9540', 1), ('2b958a', 1), ('2b95f8', 1), ('2b964e', 1),
                   ('2b9694', 1)),
        '1055f0': (('10565b', 0), ('1058a0', 0)),
        '1af490': (('1af5d0', 0), ('1af5dc', 1), ('1af5f4', 1), ('1af60c', 1), ('1af610', 2), ('1af614', 3)),
        '1ad4f0': (('1ad700', 1), ('1ad704', 5), ('1ad72b', 0), ('1ad731', 2)),
        '253070': (('2530f3', 0), ('253100', 0), ('25311c', 0)),
        '2287b0': (('22880d', 0),),
        '12a930': (('12a9d2', 0), ('12a9d6', 2), ('12aa01', 3), ('12aa05', 0), ('12aa10', 2)),
        '12a810': (('12a8d7', 1),),
        '129b20': (('129bdf', 0), ('129be3', 0), ('129bff', 0), ('129c29', 0), ('129c8a', 0), ('129d35', 0),
                   ('129d99', 0)),
        '20f10': (('20f6a', 0),),
        '21180': (('211d9', 0), ('21299', 0), ('212f2', 0)),
    }),
    '_mm_add_ss': ('halo2::native_world_leaves_detail::ordered_add_ss', {
        'e1c10': (('e1ca1', 1), ('e1cbb', 1), ('e1cce', 1), ('e1d87', 1)),
        '1aef30': (('1aef88', 0), ('1aef93', 0), ('1af00a', 0), ('1af015', 0), ('1af03f', 1), ('1af04f', 1),
                   ('1af062', 1), ('1af0af', 2), ('1af0bb', 2), ('1af0cb', 2), ('1af0d7', 0), ('1af0e4', 1),
                   ('1af0f6', 3), ('1af101', 3)),
        '1af1a0': (('1af1ec', 1), ('1af1f9', 1), ('1af20e', 2), ('1af21b', 1), ('1af223', 0), ('1af235', 3),
                   ('1af240', 3)),
        '1aea30': (('1aec3f', 0), ('1aec4b', 0)),
        '1aece0': (('1aed2d', 0), ('1aed31', 0)),
        '1ae2b0': (('1ae375', 0), ('1ae380', 0), ('1ae397', 5), ('1ae3b7', 5),
                   ('1ae3c6', 5), ('1ae3d8', 1), ('1ae3e3', 1)),
        '145b70': (('145ba5', 0), ('145bb1', 0), ('145bcc', 0), ('145bda', 0), ('145bf6', 0), ('145c04', 0)),
        '1ee3d0': (('1ee4ac', 0), ('1ee4b7', 0), ('1ee51f', 0), ('1ee53d', 0), ('1ee563', 0)),
        '24ffe0': (('25003c', 1), ('250078', 1)),
        '4efa0': (('4efbd', 0), ('4efc5', 0)),
        '185670': (('185693', 0), ('185697', 2), ('18569c', 4)),
        'd05a0': (('d0712', 1), ('d0724', 1), ('d074c', 0), ('d0754', 0), ('d077a', 2), ('d0792', 2),
                  ('d08ed', 2), ('d0910', 2), ('d0934', 2)),
        'e18d0': (('e1a4b', 4), ('e1a80', 5), ('e1aeb', 0), ('e1aef', 0), ('e1b10', 1), ('e1b14', 1), ('e1b18', 0)),
        'cdf30': (('ce09f', 3), ('ce0ad', 3), ('ce0cb', 3), ('ce0d9', 3), ('ce107', 3), ('ce10f', 3)),
        '185190': (('185332', 0), ('1853fe', 1), ('18541b', 1), ('185428', 2), ('18542c', 2), ('185442', 0),
                   ('185454', 0), ('185465', 3), ('18547f', 3), ('1854a4', 0), ('1854a8', 3), ('1854ac', 0),
                   ('185533', 0), ('185543', 0)),
        'f8bd0': (('f8dcb', 2), ('f8de8', 3), ('f8e05', 4), ('f8fe8', 1)),
        '1ede60': (('1ee126', 0), ('1ee13e', 0), ('1ee193', 1), ('1ee1d6', 3), ('1ee1eb', 2), ('1ee22d', 0),
                   ('1ee239', 0), ('1ee30f', 1), ('1ee322', 1), ('1ee33f', 1), ('1ee357', 1), ('1ee366', 0),
                   ('1ee373', 0)),
        '1f9c80': (('1f9dcc', 2), ('1f9dd0', 2), ('1f9de5', 7), ('1f9df5', 7), ('1f9e5e', 2)),
        'bec50': (('bed32', 0),),
        '1fa510': (('1fa7a0', 7), ('1fa7a8', 7), ('1fa923', 0), ('1fa931', 0), ('1fab35', 0), ('1fab39', 0),
                   ('1fabdd', 7), ('1fac60', 1), ('1fac6f', 1)),
        '17c710': (('17c90e', 2), ('17c91f', 2), ('17c923', 2), ('17c94c', 6), ('17c95d', 6), ('17c961', 6),
                   ('17c993', 6), ('17c9a4', 6), ('17c9a8', 6), ('17c9df', 7), ('17c9f2', 7), ('17ca1a', 6),
                   ('17ca31', 6), ('17ca44', 0), ('17ca55', 0), ('17ca8c', 6), ('17ca90', 6), ('17cac4', 5),
                   ('17cace', 0), ('17cad6', 0), ('17cade', 5)),
        'df880': (('dfb1d', 3), ('dfb21', 3)),
        '135ea0': (('135eef', 1), ('135efe', 3), ('135f03', 2), ('135f83', 0), ('135f8b', 0), ('135f91', 0)),
        'e6b30': (('e6b95', 1), ('e6ba0', 1)),
        'e58d0': (('e59a1', 0),),
        '31f40': (('31fae', 0), ('31fba', 0), ('32029', 0), ('32061', 0)),
        '136030': (('1360b2', 1), ('1360c2', 1), ('1360c6', 1)),
        '20a830': (('20a8d6', 0), ('20a953', 1)),
        '17f8a0': (('17f970', 0),),
        '20b620': (('20b745', 0), ('20b8a0', 0), ('20b8b6', 0), ('20b8c8', 0)),
        '20a160': (('20a53f', 1), ('20a554', 1), ('20a569', 1)),
        '49790': (('4996e', 5), ('49981', 5), ('49994', 5), ('499b7', 5), ('499cc', 5), ('499ea', 0),
                  ('49bdd', 2), ('49bf4', 1), ('49c08', 5), ('49c12', 0), ('49c1a', 4), ('49c2c', 3),
                  ('49d3e', 1), ('49db8', 1), ('49dc8', 1), ('49e23', 1), ('49e34', 1), ('49e47', 1),
                  ('49e63', 1), ('49e74', 1), ('49e87', 1)),
        '166c90': (('166e1d', 0), ('166e2a', 0), ('166e44', 0), ('166e51', 0), ('166e75', 0), ('166e79', 0),
                   ('166e95', 1), ('166eab', 1), ('166eaf', 1), ('166f0d', 0), ('166f1a', 0), ('166f35', 0),
                   ('166f42', 0), ('166f66', 0), ('166f6a', 0), ('166f86', 1), ('166f9d', 1), ('166fa1', 1),
                   ('167006', 0), ('167013', 0), ('16702d', 0), ('16703a', 0), ('16705a', 0), ('167062', 0),
                   ('16707e', 1), ('16708b', 1), ('167098', 1), ('167102', 0), ('16710f', 0), ('16712d', 0),
                   ('16713a', 0), ('16715a', 0), ('167162', 0), ('16717e', 1), ('16718b', 1), ('167198', 1),
                   ('167242', 0), ('16724f', 0), ('16726d', 0), ('16727a', 0), ('1672a1', 0), ('1672a5', 0),
                   ('1672ca', 1), ('1672e4', 1), ('1672e8', 1), ('16734a', 0), ('167357', 0), ('167375', 0),
                   ('167382', 0), ('1673a5', 0), ('1673ad', 0), ('1673d5', 1), ('1673ef', 1), ('1673f3', 1)),
        '127d70': (('127de3', 0), ('127de7', 0)),
        '47860': (('478cf', 3), ('478d3', 3)),
        'c2550': (('c272e', 0), ('c273c', 0), ('c2792', 0), ('c279e', 0), ('c27b3', 4), ('c27c6', 4),
                  ('c27da', 4), ('c27f8', 3), ('c2804', 2), ('c2812', 1)),
        '1f5620': (('1f56c7', 1), ('1f56d2', 1)),
        'e3e20': (('e3f48', 1), ('e3f53', 1)),
        '13f160': (('13f1bc', 0), ('13f22a', 1)),
        '31e690': (('31e6be', 1), ('31e6c9', 2)),
        '2b9450': (('2b9480', 0), ('2b95c4', 0), ('2b961a', 0)),
        '1af490': (('1af5e8', 0), ('1af600', 0)),
        '1ad4f0': (('1ad708', 1),),
        '253070': (('253104', 0),),
        '12a930': (('12a9da', 0), ('12aa0c', 0), ('12aa14', 0)),
        '21f780': (('21f7de', 0),),
        '21f7f0': (('21f84f', 0),),
        '129b20': (('129bb9', 0), ('129bf3', 1), ('129c33', 0), ('129c37', 1), ('129c8e', 0), ('129c92', 0),
                   ('129cb4', 0), ('129d39', 0), ('129d3d', 0), ('129d9d', 0), ('129da1', 0)),
        '127cf0': (('127d53', 0), ('127d59', 1)),
        '2216d0': (('221784', 0),),
        '20f10': (('20f66', 0),),
        '21180': (('211e2', 2), ('21304', 0)),
    }),
}

X87_MEMORY_OPERANDS = {
    '2e4350': ('halo2::native_rotation_quaternion_detail::load_operand', 29),
    '24ffe0': ('halo2::native_particle_property_detail::load_operand', 2),
}

FIRST_PERSON_STACK_UPDATES = {
    '168dfb': ('fffffffc', 'logic(({read})&(selected(0x0u,s.image)),4)'),
    '168e54': ('fffffff8', 'increment({read},4,true)'),
    '168e9c': ('ffffffe4', 'logic(({read})&(selected(0x0u,s.image)),4)'),
    '168eac': ('ffffffec', 'logic(({read})&(selected(0x0u,s.image)),4)'),
    '16904d': ('fffffffc', 'increment({read},4,false)'),
    '169050': ('fffffff0', 'plus({read},selected(0xd0cu,s.image),4)'),
    '16905d': ('fffffff4', 'increment({read},4,true)'),
    '1690f2': ('fffffffc', 'increment({read},4,false)'),
}
FIRST_PERSON_IDENTITY_OPERAND = re.compile(r'selected\((0x[0-9a-f]+u),s\.image\)')

def retained(text, name):
    if name == '30a020':
        # The six bounds each subtract a float origin and multiply by the
        # float scale. Pin the memory operand in retained bodies and replay.
        pairs = (('30a0b1', '30a0bb', 2, 0), ('30a0d9', '30a0db', 0, 0),
                 ('30a0f9', '30a0fc', 0, 4), ('30a11a', '30a11d', 0, 4),
                 ('30a13b', '30a13e', 0, 8), ('30a15c', '30a15f', 0, 8))
        for subtract, scale, reg, origin in pairs:
            for pc, op, offset, multiply in ((subtract, 'sub', origin, 'false'), (scale, 'mul', 12, 'true')):
                prefix = rf'(0x{pc}u\);\}}? s\.fp\.st\(0\)=)'
                load = f'r(s.memory,(0x{offset:x}u+s.gp[{reg}]),4)'
                operand = re.escape(f'{op}(s.fp.st(0),ext(f({load})));')
                call = f'halo2::native_mopp_oriented_aabb_query_detail::memory_operand<{multiply}>(s.fp.st(0),{load});'
                text, count = re.subn(prefix + operand, r'\g<1>' + call, text)
                if count != 1:
                    raise ValueError(f'{name} retained x87 m32 operand at {pc} changed')
        # Replay already chooses the original destination for packed dual
        # NaNs. Keep the same order in the retained (including forced)
        # 30A020 body. Match every PC, opcode and input register pair.
        packed = (('30a064', 'mul', 4, 3), ('30a072', 'mul', 5, 3), ('30a07b', 'mul', 6, 3),
                  ('30a08f', 'add', 6, 5), ('30a095', 'add', 0, 4), ('30a098', 'add', 0, 1),
                  ('30a0a5', 'add', 1, 2), ('30a0b3', 'add', 0, 2))
        for pc, op, dest, src in packed:
            prefix = rf'(0x{pc}u\);\}}? s\.xmm\[{dest}\]=)'
            intrinsic = f'_mm_{op}_ps('
            ordered = PACKED[intrinsic]
            operands = re.escape(f's.xmm[{dest}],s.xmm[{src}]);')
            choices = f'(?:{re.escape(intrinsic)}|{re.escape(ordered)})'
            text, count = re.subn(prefix + choices + f'({operands})', r'\g<1>' + ordered + r'\g<2>', text)
            if count != 1:
                raise ValueError(f'{name} retained packed operand at {pc} changed')
    if name == '3d7e0':
        # Both distance calculations consume x87 m32 operands in-place.
        # Match either the canonical selected() address or its bound literal.
        for pc, address in (('3d867', '4c65c0'), ('3d879', '4c65c4'), ('3d888', '4c65c8'),
                            ('3d8ab', '4c65ec'), ('3d8ec', '4c65c0'), ('3d8fb', '4c65c4'),
                            ('3d90a', '4c65c8'), ('3d928', '4c65ec')):
            op, multiply = ('mul', 'true') if address == '4c65ec' else ('sub', 'false')
            at = rf'(?:selected\(0x{address}u,s\.image\)|0x{address}u)'
            prefix = rf'(0x{pc}u\);\}}? s\.fp\.st\(0\)=)'
            operand = rf'{op}\(s\.fp\.st\(0\),ext\(f\((r\(s\.memory,\({at}\),4\))\)\)\)'
            call = rf'halo2::native_shadow_fade::scalar::memory_operand<{multiply}>(s.fp.st(0),\g<2>)'
            text, count = re.subn(prefix + operand, r'\g<1>' + call, text)
            if count != 1:
                raise ValueError(f'{name} retained x87 m32 operand at {pc} changed')
    if name == '333f0':
        for pc in ('334e8', '334fe', '33502'):
            site = rf'(0x{pc}u\);\}}? s\.xmm\[0\]=)_mm_add_ss\('
            text, count = re.subn(site, r'\g<1>halo2::native_tu15_leaves::ordered_add_ss(', text)
            if count != 1:
                raise ValueError(f'{name} retained ADDSS at {pc} changed')
    if name in EFFECT_RETURNS:
        text = effect_return_labels(text, name)
    if name in MOVEMENT_RESUME:
        text = MOVEMENT_RESUME[name](text, name)
    if name == '1902e0' and text.startswith('static void run_'):
        for pc in OWNERS[name]['continuations']:
            site = (rf'^(?:L{pc}: )?(?=(?:if\(s\.services\.instruction\)\{{s\.services\.instruction'
                    rf'|s\.instruction_literal|s\.instruction)\(0x{pc}u\);)')
            text, count = re.subn(site, f'L{pc}: ', text, flags=re.MULTILINE)
            if count != 1:
                raise ValueError(f'Player relation continuation {pc} changed')
    if name == '168ded':
        for pc, (offset, operation) in FIRST_PERSON_STACK_UPDATES.items():
            address = f'(selected(0x{offset}u,s.image)+s.gp[5])'
            old = operation.format(read=f'r(s.memory,{address},4)')
            literal = f'w(s.memory,s.observe,0x{pc}u,{address},4,s.flags.{old});'
            new = operation.format(read='value')
            replacement = ('halo2::native_first_person_model_preparation::modify'
                           f'(s,0x{pc}u,{address},[&](auto &flags,auto value){{return flags.{new};}});')
            if literal not in text:  # The production alias has resolved these identity operands.
                literal = FIRST_PERSON_IDENTITY_OPERAND.sub(r'\1', literal)
                replacement = FIRST_PERSON_IDENTITY_OPERAND.sub(r'\1', replacement)
            if text.count(literal) != 1:
                raise ValueError(f'168DED stack update at {pc} changed')
            text = text.replace(literal, replacement, 1)
    if name in X87_MEMORY_OPERANDS:
        # These x87 memory operands raise denormal exceptions even when
        # a compiler could lower a C++ extension through SSE.
        loader, expected = X87_MEMORY_OPERANDS[name]
        text, count = re.subn(r'ext\(f\((r\(s\.memory,[^\n]*?,4\))\)\)', rf'{loader}(\1)', text)
        if count != expected:
            raise ValueError(f'{name} retained x87 operands changed')
        if name == '2e4350':
            # The original last store on the positive branch publishes
            # its C1 rounding direction. Keep replay and native in step.
            store = '0x2e43a7u,(0xcu+s.gp[1]),4,u(spill(s.fp.st(0))))'
            if text.count(store) != 1:
                raise ValueError('2E43A7 quaternion spill changed')
            text = text.replace(store, store.replace('u(spill(s.fp.st(0)))',
                'halo2::native_rotation_quaternion_detail::positive_spill(s.fp.st(0),s.fp.status)'))
    if name == '19ae70':
        text, count = DEPARTURE_COMPARE.subn(DEPARTURE_COMPARE_ORDERED, text)
        if count != 1:
            raise ValueError('19ae70 retained REPE CMPSD changed')
    if name == '878c0':
        text, count = HOST_MATCH_COMPARE.subn(HOST_MATCH_COMPARE_ORDERED, text)
        if count != 1:
            raise ValueError('878c0 retained REPE CMPSW changed')
    if name == '155190':
        text, count = SNAPSHOT_WEAPONS_COMPARE.subn(SNAPSHOT_WEAPONS_COMPARE_ORDERED, text)
        if count != 1:
            raise ValueError('155190 retained REPE CMPSB changed')
    if name == '192ac1':
        text, count = SAVE_PROFILE_COMPARE.subn(SAVE_PROFILE_COMPARE_ORDERED, text)
        if count != 1:
            raise ValueError('192ac1 retained REPE CMPSD changed')
    if name == '226370':
        text, count = COMMIT_DSP_BLOCKS_COMPARE.subn(COMMIT_DSP_BLOCKS_COMPARE_ORDERED, text)
        if count != 1:
            raise ValueError('226370 retained REPE CMPSB changed')
    for intrinsic, (ordered, sites) in SCALAR_ARITHMETIC_SITES.items():
        for pc, register in sites.get(name, ()):
            instruction = rf'(0x{pc}u\);\}}? s\.xmm\[{register}\]=){intrinsic}\('
            text, count = re.subn(instruction, rf'\g<1>{ordered}(', text)
            if count != 1:
                raise ValueError(f'{name} retained {intrinsic} at {pc} changed')
    return text


def pinned(text, name):
    """Keep the original operand order in the translated verification body."""
    for packed, ordered in PACKED.items():
        text = text.replace(packed, ordered)
    return retained(text, name)


def authored_function_reference(found, continuations):
    # Both authenticated copies share this prefix and three leaf exits.
    # Stop at a retained target before its first effect, so its caller runs
    # the residual body only once, after replay has checked the native prefix.
    text = found[0]
    text = (text[:text.index('\nL13dee5:')]
            + text[text.index('\nL13e0d2:'):text.index('\nL13e0ed:')]
            + text[text.index('\nL13e5d5:'):])
    text = text.replace(f'static void run_13de70({found[1]} &s) {{',
                        f'std::uint32_t {reference_name("13de70")}(WorldState &s) {{', 1)
    if text.count('return;') != 3:
        raise ValueError('13de70 bounded reference return sites changed')
    text = text.replace('return;', 'return 0u;')
    for pc in continuations:
        edge = f'case 0x{pc}u:goto L{pc};'
        if text.count(edge) != 1:
            raise ValueError(f'13de70 continuation {pc} changed')
        text = text.replace(edge, f'case 0x{pc}u:return 0x{pc}u;', 1)
    if re.search(r'\brun_[0-9a-f]+\(|\bdispatch\(|required\(', text):
        raise ValueError('13de70 bounded reference kept an unrouted child')
    return text + '\n'


# TU1.5 jump table 13E5F4 maps 4 to linear, 5 to ramp, 7/10 to
# cubic. 9 enters the separate power case at 13DF3F.
AUTHORED_LINEAR_RAMP_CASES = (('linear', '13e0ed', '13e146'), ('ramp', '13e146', '13e2a2'))
AUTHORED_CUBIC_CASES = (('input', '13e2a2', '13e2b0'), ('base', '13e3e8', '13e43e'),
                        ('refresh', '13e574', '13e5d5'), ('blend', '13e582', '13e5d5'))
AUTHORED_RESIDUAL_HEADERS = ('#include "core/native_tu15_authored_linear_ramp.hpp"\n'
                             '#include "core/native_tu15_authored_cubic.hpp"\n')
AUTHORED_SSE_SITES = {
    '_mm_mul_ss': (('13e0fc', 0), ('13e118', 2), ('13e130', 1), ('13e136', 2),
                   ('13e15c', 0), ('13e17e', 0), ('13e1a0', 0), ('13e1c0', 0),
                   ('13e1c9', 2), ('13e1d6', 2), ('13e202', 0), ('13e224', 0),
                   ('13e240', 1), ('13e25c', 4), ('13e265', 1), ('13e272', 0),
                   ('13e289', 2), ('13e28f', 4), ('13e3fc', 1), ('13e400', 3),
                   ('13e404', 4), ('13e414', 2), ('13e418', 4), ('13e577', 1),
                   ('13e57e', 2), ('13e587', 3), ('13e590', 1), ('13e5a5', 0),
                   ('13e5bc', 1), ('13e5c2', 3)),
    '_mm_add_ss': (('13e100', 0), ('13e11c', 2), ('13e13a', 2), ('13e1cd', 0),
                   ('13e1da', 0), ('13e1de', 0), ('13e26e', 4), ('13e276', 4),
                   ('13e280', 4), ('13e293', 4), ('13e408', 3), ('13e41c', 3),
                   ('13e420', 3), ('13e599', 3), ('13e5a9', 3), ('13e5b3', 3),
                   ('13e5c6', 3)),
}


def authored_residual_operands(text):
    # Pin two-address scalar operations only at the authenticated case PCs.
    for intrinsic, sites in AUTHORED_SSE_SITES.items():
        ordered = SCALAR_ARITHMETIC_SITES[intrinsic][0]
        for pc, register in sites:
            instruction = rf'(0x{pc}u\);\}}? s\.xmm\[{register}\]=){intrinsic}\('
            text, count = re.subn(instruction, rf'\g<1>{ordered}(', text)
            if count != 1:
                raise ValueError(f'13de70 retained {intrinsic} at {pc} changed')
    return text


def authored_site(text, pc, label=True):
    if label:
        markers = (f'\nL{pc}: ',)
    else:
        markers = (f'\nif(s.services.instruction){{s.services.instruction(0x{pc}u);',
                   f'\ns.instruction_literal(0x{pc}u);')
    present = [marker for marker in markers if marker in text]
    if len(present) != 1 or text.count(present[0]) != 1:
        raise ValueError(f'13de70 authored case site {pc} changed')
    return present[0]


def authored_case(text, start, end):
    end_label = end not in ('13e2b0', '13e43e')
    return text[text.index(authored_site(text, start)) + 1:text.index(authored_site(text, end, end_label)) + 1]


def authored_linear_ramp_reference(found):
    text = authored_residual_operands(found[0])
    references = []
    for case, start, end in AUTHORED_LINEAR_RAMP_CASES:
        section = authored_case(text, start, end)
        if section.count('goto L13e0d2;') != 2 or re.search(r'\bdispatch\(|\brun_[0-9a-f]+\(|required\(', section):
            raise ValueError(f'13de70 {case} reference no longer rejoins the shared clamp')
        references.append(f'void {reference_name("13de70")}_{case}(WorldState &s) {{\n'
                          f'    goto L{start};\n{section}L13e0d2: return;\n}}\n')
    return ''.join(references)


def authored_cubic_reference(found):
    text = authored_residual_operands(found[0])
    references = []
    continuation = 'halo2::native_authored_cubic::Continuation'
    for case, start, end in AUTHORED_CUBIC_CASES:
        section = authored_case(text, start, end).removeprefix(f'L{start}: ')
        if re.search(r'\bdispatch\(|\brun_[0-9a-f]+\(|required\(', section):
            raise ValueError(f'13de70 cubic {case} reference unexpectedly calls a child')
        name = f'{reference_name("13de70")}_cubic_{case}'
        returns = {
            'input': (('13e3e8', 'polynomial'),),
            'base': (('13e0d2', 'clamp'), ('13e582', 'blend')),
            'refresh': (('13e0d2', ''),),
            'blend': (('13e0d2', ''),),
        }
        for pc, route in returns[case]:
            source = f'goto L{pc};'
            if section.count(source) != 1:
                raise ValueError(f'13de70 cubic {case} continuation {pc} changed')
            section = section.replace(source, f'return {continuation}::{route};' if route else 'return;')
        entry = case in ('input', 'base')
        if entry:
            tail = 'powered_input' if case == 'input' else 'powered_layer'
            section += f'return {continuation}::{tail};\n'
        section = section.replace('L13e582: ', '')
        references.append(f'{continuation if entry else "void"} {name}(WorldState &s) {{\n{section}}}\n')
    return ''.join(references)


def authored_clamp_reference(found):
    text = found[0]
    low = authored_case(text, '13e0d2', '13e0ed').removeprefix('L13e0d2: ')
    high = text[text.index(authored_site(text, '13e5d5')) + 1:text.rindex('\n}')]
    if text.count('goto L13e5d5;') != 1 or low.count('goto L13e5d5;') != 1:
        raise ValueError('13de70 upper clamp gained a nonterminal entry')
    return f'void {reference_name("13de70")}_clamp(WorldState &s) {{\n{low}{high}\n}}\n'


def install_authored_transition(text):
    start = authored_site(text, '13dee5')
    action = """    {
        using NextTransition = halo2::native_authored_transition::Next;
        switch (halo2::native_authored_transition::evaluate(s, [](auto &v) { run_17f8a0(v); })) {
        case NextTransition::after_base: goto native_authored_first_return;
        case NextTransition::after_blend: goto native_authored_second_return;
        case NextTransition::clamp: goto L13e0d2;
        case NextTransition::original: break;
        }
    }
"""
    text = text.replace(start, start + action, 1)
    for site, label in (('13def5', 'first'), ('13df29', 'second')):
        marker = authored_site(text, site, label=False)
        text = text.replace(marker, f'\nnative_authored_{label}_return: {marker[1:]}', 1)
    return text


def install_authored_residuals(text):
    text = authored_residual_operands(text)
    text = install_authored_transition(text)
    clamp = authored_site(text, '13e0d2')
    clamp_call = f'halo2::native_authored_function_detail::bridge_clamp(s,{reference_name("13de70")}_clamp)'
    text = text.replace(clamp, f'{clamp}if({clamp_call})return;\n', 1)
    for case, start, _ in AUTHORED_LINEAR_RAMP_CASES:
        label = authored_site(text, start)
        owner = 'halo2::native_authored_linear_ramp'
        reference = f'{reference_name("13de70")}_{case}'
        bridge = f'{owner}::bridge(s,{owner}::Kind::{case},{reference})'
        text = text.replace(label, f'{label}if({bridge})goto L13e0d2;\n', 1)
    for pc in ('13e2b0', '13e43e'):
        site = authored_site(text, pc, label=False)
        text = text.replace(site, f'\nL{pc}: {site[1:]}', 1)
    starts = {
        'input': (('powered_input', '13e2b0'), ('polynomial', '13e3e8')),
        'base': (('clamp', '13e0d2'), ('powered_layer', '13e43e'), ('blend', '13e582')),
    }
    owner = 'halo2::native_authored_cubic'
    for case, start, _ in AUTHORED_CUBIC_CASES:
        label = authored_site(text, start)
        reference = f'{reference_name("13de70")}_cubic_{case}'
        arguments = f's,{owner}::Entry::{case},{reference}'
        if case in starts:
            branches = ''.join(f'case {owner}::Continuation::{route}:goto L{pc};' for route, pc in starts[case])
            hook = f'switch({owner}::begin({arguments})){{{branches}default:break;}}'
        else:
            hook = f'if({owner}::blend({arguments}))goto L13e0d2;'
        text = text.replace(label, f'{label}{hook}\n', 1)
    return text


# The authored kind-10 parameter correction reaches the genuine control-point
# and CRT power dispatchers. The two original copies have different C1 spills.
AUTHORED_POWERED_CASES = (('base', '13e2b0', '13e3e8'), ('blend', '13e43e', '13e574'))
AUTHORED_POWERED_HEADER = '#include "core/native_tu15_authored_powered_parameter.hpp"\n'
AUTHORED_POWERED_ADDS = (('13e301', 1), ('13e33a', 3), ('13e48f', 1), ('13e4c7', 3))


def authored_powered_operands(text):
    ordered = SCALAR_ARITHMETIC_SITES['_mm_add_ss'][0]
    for pc, register in AUTHORED_POWERED_ADDS:
        pattern = rf'(0x{pc}u\);\}}? s\.xmm\[{register}\]=)_mm_add_ss\('
        text, count = re.subn(pattern, rf'\g<1>{ordered}(', text)
        if count != 1:
            raise ValueError(f'13de70 powered parameter ADDSS at {pc} changed')
    return text


def authored_powered_reference(found):
    text = authored_powered_operands(found[0])
    references = []
    for layer, start, end in AUTHORED_POWERED_CASES:
        section = text[text.index(authored_site(text, start, label=False)) + 1:text.index(authored_site(text, end)) + 1]
        section, children = re.subn(r'dispatch\(s,target,(0x[0-9a-f]+u),false\)', r'child(s,target,\1)', section)
        if children != 5 or section.count('source_estimate(s,') != 1 or section.count(f'goto L{end};') != 3:
            raise ValueError(f'13de70 powered {layer} child or continuation changed')
        section = section.replace('source_estimate(s,', 'estimate(s,', 1)
        name = f'{reference_name("13de70")}_powered_{layer}'
        references.append(f'template<class Child, class Estimate>\n'
                          f'void {name}(WorldState &s, Child child, Estimate estimate) {{\n'
                          f'{section}L{end}: return;\n}}\n')
    return ''.join(references)


def install_authored_powered(text, found, has_residual_labels):
    text = authored_powered_operands(text)
    pins = alternatives(OWNERS['13de70']['pin'])
    spill = ('world', 'lens')[pins.index(digest(found))]
    owner = 'halo2::native_authored_powered_parameter'
    for layer, start, end in AUTHORED_POWERED_CASES:
        site = authored_site(text, start, label=has_residual_labels)
        reference = f'{reference_name("13de70")}_powered_{layer}'
        callback = f'[](auto &v,auto child,auto estimate){{{reference}(v,child,estimate);}}'
        dispatch = '[](auto &v,std::uint32_t target,std::uint32_t pc){dispatch(v,target,pc,false);}'
        hook = f'if({owner}::bridge(s,{owner}::Layer::{layer},{owner}::Spill::{spill},{callback},{dispatch}))goto L{end};'
        if has_residual_labels:
            replacement = site + hook + '\n'
        else:
            replacement = '\n' + hook + site
        text = text.replace(site, replacement, 1)
    return text


def reference(name, found):
    if name == '13de70':
        return authored_function_reference(found, OWNERS[name]['continuations'])
    text = pinned(found[0].replace(f'static void run_{name}({found[1]} &s) {{', f'void {reference_name(name)}(WorldState &s) {{', 1), name)
    text = DIRECT.sub(lambda m: f'{DETAIL}::replay(s,0x{m[1]}u)', text)
    text = DISPATCH.sub(lambda m: f'{DETAIL}::replay(s,{m[1]})', text)
    # A child that leaves the unit through the World's required owner at its
    # site (as tools/native_object_subtree_replacements.py replays it).
    text = REQUIRED.sub(lambda m: f'{DETAIL}::replay(s,{m[1]})', text)
    text = re.sub(
        rf'if\(static_cast<LiveState &>\(s\)\.route_mapping_pool_to_owner\)'
        rf'{re.escape(DETAIL)}::replay\(s,(0x[0-9a-f]+u)\);else '
        rf'{re.escape(DETAIL)}::replay\(s,\1\);',
        rf'{DETAIL}::replay(s,\1);',
        text,
    )
    if re.search(r'\brun_[0-9a-f]+\(|\bdispatch\(|required\(', text) or not text.startswith('void '):
        raise ValueError(f'Frame misc reference {name} kept an unrouted child')
    return text + '\n'


def alternatives(value):
    """A routine whose copies live in several units names each unit's marker
    line and each copy's pin; a single unit names one of each."""
    return value if isinstance(value, tuple) else (value,)


def admitted(canonical, name):
    owner = OWNERS[name]
    found = body(canonical, name)
    if not found or not any(unit in canonical for unit in alternatives(owner['unit'])):
        return False
    if digest(found) not in alternatives(owner['pin']):
        return False
    if name == 'cd4a0' and digest(found) == owner['pin'][0]:
        # Only the live camera can call E18D0 directly. Require its exact
        # live correction body before bypassing the World dispatch.
        correction = body(canonical, 'e18d0')
        if (owner['unit'][0] not in canonical or not correction or
                digest(correction) != OWNERS['e18d0']['pin'][0]):
            return False
    if (owner.get('selected_identity') or name in ('2aa6d0', '145b70', '168ded') or
            (name == '130d20' and children(name, found, 'dispatched'))):
        resolver = re.search(r'^std::uint32_t selected\(std::uint32_t p,SourcePhysicsContactImage image\)\{[^\n]*$',
                             canonical, re.M)
        operands = set(re.findall(r'\bselected\(0x([0-9a-f]+)u,s\.image\)', found[0])) | {name}
        if not resolver or any(resolver[0].count(f'case 0x{operand}u:return 0x{operand}u;') != 1
                               for operand in operands):
            return False
        if name == '168ded':
            dispatcher = re.search(r'^static void dispatch\(WorldState &s,[^\n]*$', canonical, re.M)
            routes = children(name, found, 'direct')
            if (not dispatcher or not dispatcher[0].endswith('s.required(site,target,tail);}') or
                any(dispatcher[0].count(f'if(target==selected(0x{child}u,s.image)){{run_{child}(s);return;}}') != 1
                    for child in routes)):
                return False
    if any(not body(canonical, child) for child in children(name, found, 'direct')):
        return False
    return not any(body(canonical, child) for child in children(name, found, 'dispatched'))


# These entries authenticate the complete generator and prepared bodies.
# The prepared body can include an earlier conditional leaf binding.
HOSTILITY_CHILDREN_INCLUDE = '#include "gameplay/multiplayer/native_tu15_hostility_children.hpp"\n'
CANDIDATE_GEOMETRY_INCLUDE = '#include "gameplay/units/native_tu15_candidate_geometry.hpp"\n'
WEAPON_EFFECT_DISPATCH_INCLUDE = '#include "halo2/native_weapon_effect_dispatch_tu15.hpp"\n'
CRT_ANGLE_INCLUDE = '#include "physics/runtime/native_tu15_crt_angle.hpp"\n'
CRT_THREAD_INCLUDE = '#include "physics/runtime/native_tu15_crt_thread.hpp"\n'
CRT_EXIT_INCLUDE = '#include "physics/runtime/native_tu15_crt_exit.hpp"\n'
CRT_DESCRIPTOR_INCLUDE = '#include "physics/runtime/native_tu15_crt_descriptor.hpp"\n'
CRT_DESCRIPTOR_ALLOCATION_INCLUDE = '#include "physics/runtime/native_tu15_crt_descriptor_allocation.hpp"\n'
CRT_DESCRIPTOR_WRITE_INCLUDE = '#include "physics/runtime/native_tu15_crt_descriptor_write.hpp"\n'
CRT_DESCRIPTOR_SEEK_INCLUDE = '#include "physics/runtime/native_tu15_crt_descriptor_seek.hpp"\n'
CRT_DESCRIPTOR_READ_INCLUDE = '#include "physics/runtime/native_tu15_crt_descriptor_read.hpp"\n'
CRT_DESCRIPTOR_MODE_INCLUDE = '#include "physics/runtime/native_tu15_crt_descriptor_mode.hpp"\n'
CRT_DESCRIPTOR_RESIZE_INCLUDE = '#include "physics/runtime/native_tu15_crt_descriptor_resize.hpp"\n'
CRT_CHARACTER_CONVERSION_INCLUDE = '#include "physics/runtime/native_tu15_crt_character_conversion.hpp"\n'
CRT_STREAM_BUFFER_INCLUDE = '#include "physics/runtime/native_tu15_crt_stream_buffer.hpp"\n'
CRT_FORMATTER_OUTPUT_INCLUDE = '#include "physics/runtime/native_tu15_crt_formatter_output.hpp"\n'
CRT_FORMATTER_FLUSH_INCLUDE = '#include "physics/runtime/native_tu15_crt_formatter_flush.hpp"\n'
CRT_INTEGER_DIVIDE_INCLUDE = '#include "physics/runtime/native_tu15_crt_divide.hpp"\n'
CRT_MISSING_FLOAT_INCLUDE = '#include "physics/runtime/native_tu15_crt_missing_float.hpp"\n'
CRT_BOUNDED_FORMATTER_INCLUDE = '#include "physics/runtime/native_tu15_crt_bounded_formatter.hpp"\n'
CRT_WIDE_COMPARE_INCLUDE = '#include "physics/runtime/native_tu15_crt_wide_compare.hpp"\n'
CRT_WIDE_COPY_INCLUDE = '#include "physics/runtime/native_tu15_crt_bounded_utf16.hpp"\n'
CRT_UTF16_LENGTH_INCLUDE = '#include "physics/runtime/native_tu15_crt_utf16_length.hpp"\n'
CRT_UTF16_FIND_INCLUDE = '#include "physics/runtime/native_crt_utf16_find.hpp"\n'
CRT_ASCII_COMPARE_INCLUDE = '#include "physics/runtime/native_crt_ascii_compare.hpp"\n'
CRT_RANDOM_FRAME_INCLUDE = '#include "physics/runtime/native_tu15_crt_random_frame.hpp"\n'
CRT_TIME_FRAME_INCLUDE = '#include "physics/runtime/native_crt_time_frame.hpp"\n'
CRT_CREATE_FILE_INCLUDE = '#include "physics/runtime/native_tu15_crt_create_file.hpp"\n'
CRT_OPEN_DESCRIPTOR_INCLUDE = '#include "physics/runtime/native_tu15_crt_open_descriptor.hpp"\n'
CRT_FILE_API_INCLUDE = '#include "physics/runtime/native_tu15_crt_file_api.hpp"\n'
CRT_EXCEPTION_INCLUDE = '#include "physics/runtime/native_tu15_crt_exception.hpp"\n'
CRT_EXCEPTION_FLAGS_INCLUDE = '#include "physics/runtime/native_tu15_crt_exception_flags.hpp"\n'
CRT_EXCEPTION_RECORD_INCLUDE = '#include "physics/runtime/native_tu15_crt_exception_record.hpp"\n'
COMPLETE_TU15_SOURCE_ENTRIES = {
    '32a604': {
        'raw': '2c2f88d594c32033df8fc8f9a2d627431da09da831614abea37c274c656e131a',
        'prepared': '0df6a3df077ebe9b3b546caf1b3270a94e3764a51ec45f24485bfa14c22b56a6',
        'include': CRT_ASCII_COMPARE_INCLUDE,
        'complete_cfg': True,
    },
    '32d9e0': {
        'raw': '5c24a3cdd346483ab5c178e986e9479f2f8a73b4876dc21afc0f9a5c055a9ef4',
        'prepared': 'a720444baf7dc4cfe3897c98bcdb16be3bc6c04d4c8399650fc11bed60b74b67',
        'include': CRT_ASCII_COMPARE_INCLUDE,
        'complete_cfg': True,
    },
    '32bbae': {
        'raw': 'c24d2b9a901984a8aed15491e7f3be332f2b976ee4a5a1d7656d99d657bbeaad',
        'prepared': '1cc8cc68f78aeb9ab59f57c84063f4d05d1a12ad540603cbbb7811c6832a7850',
        'include': CRT_TIME_FRAME_INCLUDE,
        'complete_cfg': True,
    },
    '33a4d3': {
        'raw': '93fa55b93d74e9df8ac0553cb020c64da941f488535d101552237b6cc6b78a0d',
        'prepared': 'd08319e9045fedcae80a4ae19e4c34e32b94d7807946cbdfd3f79486eea2be94',
        'include': CRT_TIME_FRAME_INCLUDE,
        'complete_cfg': True,
    },
    '32c075': {
        'raw': '623832ce3ac7dd133402906f7a9eaee058ee345c4da513da199f5680c10675f4',
        'prepared': 'd30ece3f2a6910aee9a476ade2388437fd661c105899728889fee2bc00b06422',
        'include': CRT_RANDOM_FRAME_INCLUDE,
        'complete_cfg': True,
    },
    '32bde4': {
        'raw': '4ab3fe61d765bbf343a3003b99d2862e054ba8c5afde71638a4ba266be2bb8ec',
        'prepared': 'c67e7cf7d6dd99ef5da6a073c7c42a5fa153ed67c258b5f516a91d645a352bad',
        'include': CRT_WIDE_COMPARE_INCLUDE,
        'complete_cfg': True,
    },
    '32a8ed': {
        'raw': '37d03508a49182793a4be39a9c09b3948874ec60e3c83482b61427e1af464f0f',
        'prepared': '354beda0032fafa863acfa5812565c528d867622b8f286532abf65a562cc0d2d',
        'include': CRT_WIDE_COPY_INCLUDE,
        'complete_cfg': True,
    },
    '32a970': {
        'raw': 'bc4969ce3dd60e417bfbc945a63082b690e1c06220b9572cb0619741b0718bf2',
        'prepared': '498d00305023e62f6330443edc873bdf37640bb356feedd08973a6ca29dc0814',
        'include': CRT_UTF16_LENGTH_INCLUDE,
        'complete_cfg': True,
    },
    '32bdc2': {
        'raw': '5ace2e8f65ca7ea4fe1ebf60cf00cbafcc3451406cc133212eb73e1a241065fc',
        'prepared': '2c6ed78d430919944162bd9b6118be4cb011e0b5a1865732c6fe2e076549b5ca',
        'include': CRT_UTF16_FIND_INCLUDE,
        'complete_cfg': True,
    },
    '330389': {
        'raw': 'ed055cdcc84eab6825afc1b1711bc0474a5f6b36cd4dc712972a48549fcecc9f',
        'prepared': 'ca4891981b50a0ae3fd0865b50ca6aee413bcb9c6c298c984a0e7691de05ce10',
        'include': '#include "physics/runtime/native_crt_single_byte_widen.hpp"\n',
        'complete_cfg': True,
    },
    '32b479': {
        'providers': {
            'source_run_network_session_startup_tu15': {
                'raw': '3eda6987d186db19c5600d168c7bc8a289cc318a53c00b639b87cd6f56378349',
                'prepared': 'bb56727ceca6a78ca7c9df1fc8249086f07cfb16a308aff0a0fdcc4f22b94231',
            },
            'source_run_scene_device_constructor_tu15': {
                'raw': 'b7822d585053b7b3f866f1f1e32180f27c8a5a3c513d583326040c92679bb272',
                'prepared': 'd69fcfc61b257b0244088a1920eb26a601f311f95b7158a160a7b7145991e710',
            },
        },
        'include': CRT_EXIT_INCLUDE,
        'complete_cfg': True,
    },
    '32ce01': {
        'raw': 'c2a42f7a66df2ef7ed0c0489e5f3e8dbf06ade7e6f3c8befeafc19ba62d91fc3',
        'prepared': 'a3507d7e113e157d00ff7ccccce07608b75c5e89824f3654a8277236641c9590',
        'include': '#include "physics/runtime/native_crt_array_destruction.hpp"\n',
        'complete_cfg': True,
    },
    '32ce49': {
        'raw': '2d9eae54da672d3026701a3b1114e519b099d61f1668757e9aa20be1884bcc05',
        'prepared': 'c725278e9cff11abec5874a881ab1973aabbef1e5a876215ef9cb30dda300c97',
        'include': '#include "physics/runtime/native_crt_array_destruction.hpp"\n',
        'complete_cfg': True,
    },
    '32a4e0': {
        'raw': ('600597ef82f70f99f45f9a714b73f6aeac897a55393e2c7eb3d3a7211273f971',
                'fce0132962550111e65bcf194f7309640f1ade805dc21ed3d5ec3a268ecbc149'),
        'prepared': ('370519935954d50d2b69f1f69ead2f494b8dc9bb04f8a1417c0e3e0247bbdec3',
                     '0a245ee5d9545f02429753f3d5c1753f74d26d2112b8a64f0ed02a4edddee186'),
        'include': '#include "physics/runtime/native_tu15_crt_bounded_string.hpp"\n',
        'complete_cfg': True,
    },
    '32b4f0': {
        'raw': '098c254832596e97954127f7a927969be97a343db88673616a20f92dbaec8b0b',
        'prepared': '6359155da1a106889d5187596f4557ad4b95c4e6961fea1fa8fb9d3cb396b35b',
        'include': '#include "physics/runtime/native_crt_short_sort.hpp"\n',
        'complete_cfg': True,
    },
    '32b560': {
        'include': '#include "physics/runtime/native_crt_quick_sort.hpp"\n',
        'complete_cfg': True,
        'providers': {
            'source_run_combat_action_tu15': {
                'raw': '8fa6281d54356b883686d53e28bd7fbc33f038aaba5a15535b80a647deef6e7b',
                'prepared': '487305e82750dd8e97f903715be43e9627b6af2391d5335efe9fde2e4780f7f5',
            },
            'source_run_level_handles_new_map_tu15': {
                'raw': '92fe255564c1fedfbb20cf994906e897e02fa3e87991904194a2e5fb59ba69c5',
                'prepared': '03d9cd4f698917b8a95caa0e1807c96af153f6988629d3ac181eb04223ac2246',
                'reference': '9695006260dc81fd36fdcad01870182ebe40555d99b1b56f1abad9466bebc6cf',
            },
            'source_run_ai_frame_tu15': {
                'raw': '32f1614c395238392669779c392d815ff7f121758e76b0299c3a3b3dadd09926',
                'prepared': '543e9460a6d879c2677d7a84d2cfd9c7c75ae415d18c53cd97266e47b53198bb',
                'reference': '1944de6ba0ba0f35a7914f926904aadf332a43755b065e76ea9609e31c676965',
            },
        },
    },
    '32bf34': {
        'raw': '3e283548ece79826120bbfdf8d5a9c73af84f486377c06bf6dfb2e36473ce020',
        'prepared': '29a592f2bc7ab4c9b3c0100bdd687d70daf6b899e04ea7b8750c2ca8807b5fbd',
        'include': '#include "physics/runtime/native_tu15_crt_put_wide_character.hpp"\n',
        'complete_cfg': True,
    },
    '32bff9': {
        'raw': 'ce3f85c16b63a1c13c1f1c9355276b14446ba9d9a412c0129b61d36c3fcd9200',
        'prepared': '1b069fb132eb69bd37bd79bfea274749a21e11b0d66ec61b6761b2f1afb2d485',
        'include': '#include "physics/runtime/native_tu15_crt_bounded_wide_formatter.hpp"\n',
        'complete_cfg': True,
    },
    '32db25': {
        'raw': 'ab6e416ec2975d36685aaa1839413b4279c7f7b9cbad201d662c2391bcf6a36a',
        'prepared': '781bffac5e792293605040aa4dc3a68ed08dd17fab90c2666e2b15d499d69a7d',
        'include': '#include "physics/runtime/native_tu15_crt_wide_formatter_parser.hpp"\n',
        'complete_cfg': True,
    },
    '32da9e': {
        'raw': '59fc80419608c3a69e489c728e196ec4ab0f6b3bfabdaa4d5818b4b44047c0f3',
        'prepared': 'e934fd1697792fafb409730517a10f9ad29a2aa781d0ed5b6f030ab7bc5863ac',
        'include': '#include "physics/runtime/native_tu15_crt_wide_output.hpp"\n',
        'complete_cfg': True,
    },
    '32dac3': {
        'raw': 'cd3b9ec94be27668978ce51e177e90a2ecdafc3a0b8fb49ac8d47c4f7d550872',
        'prepared': '3becbae5a186d916c68098e95bb1497ff6575d18e320071aa995147e4ddf792a',
        'include': '#include "physics/runtime/native_tu15_crt_wide_output.hpp"\n',
        'complete_cfg': True,
    },
    '32dae8': {
        'raw': '89f5e60b430bf88f15c0bf3d250a05c820be97946154a51b066ad69bfbc3b442',
        'prepared': '8c24cf0782fab9fa991301d60ada7892452e590cc00e38b5eb5001c9df1d2037',
        'include': '#include "physics/runtime/native_tu15_crt_wide_output.hpp"\n',
        'complete_cfg': True,
    },
    '330491': {
        'raw': '728eff98347f6fba3c86ecd39bbe43b178aeee1028d2be526837ee46fb935962',
        'prepared': 'ed93a5bfe2b941d94c63b3c5fed65cb68fb00c97f523ea2364262f25f4e6a297',
        'include': '#include "physics/runtime/native_tu15_crt_wide_flush.hpp"\n',
        'complete_cfg': True,
    },
    '32c0a0': {
        'raw': '03bd9e3cd76465fddcc2d76b9604475d5a70b281d08f036bcd68b7b8e9d95fc6',
        'prepared': 'b0cdb31219c007370cd710415253013e07f40da0c13454fac0fee2dbe5a4a0e6',
        'include': '#include "physics/runtime/native_crt_reverse_byte_search.hpp"\n',
        'complete_cfg': True,
    },
    '32ae00': {
        'raw': '92312deb2c14041ad3189e1984a72184d27022557231acb3d3476697641ec49c',
        'prepared': 'c7cd320bb82184e2a1ef0754c5b3bbfedcb249dc10923d71fd1c777160dd63dd',
        'include': CRT_INTEGER_DIVIDE_INCLUDE,
        'complete_cfg': True,
    },
    '32acd0': {
        'raw': 'c130c9e59d217aab2c4466af0787d61615919d961b82ccca1e8b0b7778dfcb92',
        'prepared': 'f808de2909f47e34db08f98dceb113f09649924570379c0277265472e2fabfe2',
        'include': '#include "physics/runtime/native_tu15_crt_multiply.hpp"\n',
        'complete_cfg': True,
    },
    '32ae70': {
        'raw': '07551e630e1cda71451f086842f4c7d6475e87fbb392f5e4d99e7c6a89c11bf9',
        'prepared': '89c5abf2a1ba9327061eaab32c4489fdff0a174d86ac3cb34eef28e0470ed223',
        'include': '#include "physics/runtime/native_tu15_crt_signed_divide.hpp"\n',
        'complete_cfg': True,
    },
    '32a895': {
        'raw': 'e11f37d88b9cc9d42a75bb528ab918bafc71477825936c6e94af20efcf7d65a0',
        'prepared': '806ae7f64198ba030359fb124796ecbb4908f98b80facaacc086d926cb5af4b4',
        'include': CRT_BOUNDED_FORMATTER_INCLUDE,
        'complete_cfg': True,
    },
    '32b8c0': {
        'raw': '98d82683bbadb1bab4d3cb6a72ba72bf5be7cd4bb745027067bda9365c897e47',
        'prepared': '70d12b62f3f31ec4061760d4bd447396ab09aea3a7997706cb8afd8cff7f42ea',
        'include': '#include "physics/runtime/native_crt_substring_search.hpp"\n',
        'complete_cfg': True,
    },
    '3305b9': {
        'raw': '0d59e24e1b87489092d5651a10dbda277e25e70bfbc8d799ea76afbf84879afd',
        'prepared': 'a34dd12c19cb7817bb367d19526aef99b3f260a0504fc75f1084387d32bfe11a',
        'include': CRT_CHARACTER_CONVERSION_INCLUDE,
        'complete_cfg': True,
    },
    '3305e4': {
        'raw': 'febee3fc15ee33cd5f71ada3990beaba87f0caeecc5fde095890104297eca89a',
        'prepared': '70248e72846f1c9c34aedc8d483e99a0ba5b87d60155ba24959196a398ef9136',
        'include': CRT_STREAM_BUFFER_INCLUDE,
        'complete_cfg': True,
    },
    '32d0b1': {
        'raw': 'f1b2560a896524ebc0a3450046cb7a4ef82387617630883d5c7bbe6a2b7b2eff',
        'prepared': '1b7d90ea20092cffeb3ab3a5942f5ddb46446aa39eb843538902b3426b1d945c',
        'include': CRT_FORMATTER_FLUSH_INCLUDE,
        'complete_cfg': True,
    },
    '332274': {
        'raw': '52d4b80a4f02a0b840bb192fd7bad5f7f7889aa18071e6035cc544a33c729243',
        'prepared': 'f987c85c435a7c9b0abd9b68275251070a2f3c1625d0be96c80f3362e20eab6d',
        'include': CRT_FORMATTER_FLUSH_INCLUDE,
        'complete_cfg': True,
    },
    '3322a0': {
        'raw': '30116e4bc95727122a75f5376ea39283df4fe3d51310497288458ddfda66bf91',
        'prepared': 'bf8f2fc2a1a3849e8700e3c78ef32a352996ce35d29e8ad29d351f897fc30ebf',
        'include': CRT_INTEGER_DIVIDE_INCLUDE,
        'complete_cfg': True,
    },
    '32ba80': {
        'raw': '19f1aaed8c31e8b0d53626ec6cd218c64662adfd9770a9e01346f07e2297ab83',
        'prepared': '7c5eca7f614a408c34a07bf96b2f56eaea92a5e52d5dd8621ccec669609b1311',
        'include': CRT_BOUNDED_FORMATTER_INCLUDE,
        'complete_cfg': True,
    },
    '32d1ca': {
        'raw': '80fd8a3aaa56f4e772e465da76321169e0218cf0b134835e3a308b2737c4b827',
        'prepared': 'd14d4213f0dd592cd0b5e45bb51c5cff4de0ce23821935a99b9cc0bba7d51e87',
        'include': CRT_FORMATTER_OUTPUT_INCLUDE,
        'complete_cfg': True,
    },
    '32d1fd': {
        'raw': 'cc7c7fe3ecf2bf66ea5696f991bd6d8b2a706094b885fae7c82650abac89af39',
        'prepared': '40cd096e39fac39a616a49089f632848aceb5c6ee917f4ec315eba3e78ff4956',
        'include': CRT_FORMATTER_OUTPUT_INCLUDE,
        'complete_cfg': True,
    },
    '32d221': {
        'raw': 'e4d046d456512a2eb8e098c9e443114929948d876dca41ae89c52a7ea05edf0f',
        'prepared': 'ed8e4d906662dc8a28d46cf695d999ee820d62de8bdc1806515053806867d369',
        'include': CRT_FORMATTER_OUTPUT_INCLUDE,
        'complete_cfg': True,
    },
    '2dc131': {
        'raw': 'a7b5cfa155137086c023cdcc40b5cfcd07a477bc51d5a73b4b8b45beb9bf39d8',
        'prepared': '05a58b568f39223ee331452d5c77a4301de40739ddcd83d343d7e7b2eeac04df',
        'include': CRT_DESCRIPTOR_READ_INCLUDE,
    },
    '2dc378': {
        'raw': ('b216f9dfae2a3e1092cd0022e4844ca986256bd7acc288250343f7ba23dc6856',
                '04fff78c7153fb0893722edaf54410a9534ab0a2ff60a62898a9f75413760192'),
        'prepared': 'c976893fd9e4e83059f0676137740a964f0d701509492ce094ab6beadd2de3ea',
        'include': CRT_DESCRIPTOR_SEEK_INCLUDE,
        'complete_cfg': True,
    },
    '330ac1': {
        'raw': 'a5a7a85a9dfd7ee3b0d60ddaabdea87f7963849c03fea31819de77edf1f1e3c1',
        'prepared': '4bdf366c475986ea39410022385615cd9901618b40b3e7ecf47c2d75adab14c5',
        'include': CRT_DESCRIPTOR_INCLUDE,
        'complete_cfg': True,
    },
    '331900': {
        'raw': 'da586dae79fc7bffb44d73bff540e37e1914e5dd39497a5e2d9a187264a84289',
        'prepared': 'f646ce67d19801cd553347e714d8578c5496d006fd5e1c2b0d2cd9bddaec5da0',
        'include': CRT_DESCRIPTOR_SEEK_INCLUDE,
        'complete_cfg': True,
    },
    '2dbc2e': {
        'raw': 'adef4bc7aa783eb1f58e0a22809dce91abe3c3e0001de2849dd74538d4748408',
        'prepared': 'f8eb50a302df9e3a372d2c76947d5b576198be6cf0709722ecf7f2504619da49',
        'include': CRT_FILE_API_INCLUDE,
        'complete_cfg': True,
    },
    '2dbc84': {
        'raw': '9a958426c5d1a1540798a344fc59613f986e74b45aaa1a03f898ce3c4d0ae699',
        'prepared': '6aa1ea145b9b3429e369b9b0654f497c82fbc3b33d272d2ccf817673ffbaa478',
        'include': CRT_FILE_API_INCLUDE,
        'complete_cfg': True,
    },
    '2db402': {
        'raw': '67790e84f8b67ac9e399b97332d6fbe7ebcacfc79c94056d12f2b6eeaf22283a',
        'prepared': '2d4ed0437a6870176cc39beb48e7b56f30eb095ec3884579de193b4fe9a6e4f7',
        'include': CRT_EXIT_INCLUDE,
    },
    '2dbc56': {
        'raw': 'e9bb9312c19554a968be7f5e9a6b3ada80d09c72602161b81883415032e49122',
        'prepared': '8c9f9fa7eead68a0b3532e987e24571604474aa88e6afa564e1ec3c72bbbaaec',
        'include': CRT_EXIT_INCLUDE,
    },
    '32ed91': {
        'raw': '632a242a4cacc335da1d2618bf6313d423c48943fe38306a1ca995b8e7e67d95',
        'prepared': 'efd4c6cb4ad716d179c5c2cfda39688108f1d562d955cd3a63cc63ef59cfcd98',
        'include': CRT_EXIT_INCLUDE,
        'complete_cfg': True,
    },
    '32ede0': {
        'raw': '90ba198c269753ad40ab96722448e1824d4d07767a7671d6af9663161c5a9d6b',
        'prepared': 'fbc4cb217fc9656c9c13de7654df6986072e9e266682c0f8e6f1e215c4350241',
        'include': CRT_EXIT_INCLUDE,
    },
    '330c90': {
        'raw': '72e657419773000c400639cd00cf0257ae884c1848ceee5ca1173a0c728c1cd4',
        'prepared': '8bd462be5afda159a45fcef612eea27761b632231233ac511da4e992bb8e88a5',
        'include': CRT_EXIT_INCLUDE,
    },
    '32f1e5': {
        'raw': '3f4fa5c863fbd18d34de528a562bda6a5eb9b34cc6e2a1b672a22dea5b6bd6ca',
        'prepared': '1077623e8affb72e2a0a94816bbd7907aeda15a108c5b70e551ca8d6abfb1528',
        'include': CRT_THREAD_INCLUDE,
    },
    '330179': {
        'raw': '1a2ca04305d6290836c39adaefe70a2fdc36af988dbc6556d1a01d8bd3389f35',
        'prepared': 'ebd4fef69a020ea2808744a9a8b18138db3897c91e5f9ab63130296f92e8410b',
        'include': CRT_THREAD_INCLUDE,
        'complete_cfg': True,
    },
    '2dc124': {
        'raw': '1a7aadf5df34017ac5d79e94b71e961904b7beaadabbf167fe8cb6ae97bbfb7d',
        'prepared': 'a26e7282d02c079e614166909105f7e06debcc10bbdf124a1be493e8d9aaff7c',
        'include': CRT_THREAD_INCLUDE,
    },
    '332383': {
        'raw': '32c33a9f3e018974cd29428617f4249b14b7ea50f0231a8c593e4c7765a7793f',
        'prepared': '5ec584f7c85f84a5628c3c2788c2186a9851bfb6ed556492d608745d9e73a0b7',
        'include': CRT_THREAD_INCLUDE,
    },
    '32ed0d': {
        'raw': '1efe6670348e1beac6d806104341cdc05c7ab4a7455c616de2067d2bb841b30c',
        'prepared': '32b7d49fbcf8ae397c1395c221c69e175a4052fbeca23039d09eacb631595887',
        'include': CRT_EXCEPTION_FLAGS_INCLUDE,
    },
    '32ec1e': {
        'raw': '5d6b87c317e71c8f5e9d14224dda1d29dab58ce9e5eb21d9a6b7388ef919ee25',
        'prepared': '7682485acfa995d83cf20b0dfc3870e292043817165732822513fa57c09e139c',
        'include': CRT_EXCEPTION_FLAGS_INCLUDE,
    },
    '32e7b5': {
        'raw': 'b6749fbe6a34f499c10ed7b5ccb93cb50a44c34b0defd5525e749664f0f8eef6',
        'prepared': 'e76088dc24397ec5be693c79466ef054dc07463dd98d5ae2575b8847ad022e2b',
        'include': CRT_EXCEPTION_FLAGS_INCLUDE,
    },
    '32e511': {
        'raw': '843fc9a20009bd3b8492ff85370cf05a386b8204bd03b2b3c3982f5a6f090af6',
        'prepared': '53be06f062a66b2820b03ce6095464b9388fe625b89b75820509709a87945a62',
        'include': CRT_EXCEPTION_RECORD_INCLUDE,
    },
    '3334f0': {
        'raw': 'babb2d25be841aaaa57cfcad20af2212e767b57d7b132fb61e2472a4bb0a8259',
        'prepared': '7d786a6c662dac30dc19fa53f464a662269f249d37584be136145638a1a7f47f',
        'include': CRT_EXCEPTION_INCLUDE,
    },
    '33d1e8': {
        'raw': '63320ef90319b15d6f1e1ceaa0fcbf08a8d9ebfa43490689bffd291e49c59cc2',
        'prepared': '7240304023106218e0aeaed5e167754502ba74abe3627503b3a4e64fc0a22b79',
        'include': CRT_EXCEPTION_INCLUDE,
    },
    '32e9a2': {
        'raw': '56001e40cfb4ce5464838b7f1921c0486489ed610834595273b5d2b0ccdaec2d',
        'prepared': '4a81e188b5e7dd09574606e4bfa1b7931033e40baa01635823f8c79a227a1ac7',
        'include': CRT_EXCEPTION_INCLUDE,
    },
    '32ecd2': {
        'raw': '57939a039af714e24adb60d78129ca4a2a1f40494dc1be272306d2c753b2f53a',
        'prepared': '84a208def3c5bd053a326d83b480fedc3b4f5a480304ebe62915b9c8d322b923',
        'include': CRT_EXCEPTION_INCLUDE,
    },
    '32ecdd': {
        'raw': 'c9c0cf469bb5237fa3f7e8e717b155095a1b88fd794d8428fe6e3411336f5670',
        'prepared': 'e212000e5a8b1502f3fc4ac42535291b7f0ca423e6f07550c434643bdaa1ab73',
        'include': CRT_EXCEPTION_INCLUDE,
    },
    '32eb99': {
        'raw': 'e77cbef3962abace5cfab98c6c7b382ae03861a0be7cec01b71cce613c779d4a',
        'prepared': '10cae41012603fc468f03444a1cd9e3e0bfd58e4b5f44ca599d45e3fe8651607',
        'include': CRT_EXCEPTION_INCLUDE,
    },
    '2dbf1e': {
        'raw': 'b75f29bf8732cb9247d0a867e9d40429e8893b23781baaa794dde994787d42f8',
        'prepared': 'ae9355af282aac17aa53799a97eafb8d4c0352c42ce215a9dd184d5a09cc1c16',
        'include': CRT_EXCEPTION_INCLUDE,
    },
    '32ccd8': {
        'raw': ('0d21b928a8a3f7e78f47047fac19e48512e61cae134658623b25015abd2c4abc',
                '9d13b5b979c28956c9ecb7440447788f3b86dd0a71f3db8267f860e00ddd6036'),
        'prepared': ('ae4a55da577fdcc302fe8e772d8982f739e34a4cae14d4dc8baed49c51eccc79',
                     'e9728d9d968d895f7642548b6d03c88d194adb2e37ac7c52ac7c9c0e2ee282be'),
        'include': CRT_ANGLE_INCLUDE,
    },
    '32ccf5': {
        'raw': ('9f94dc8ee353af10320c4e56fdc8dc5a27ae5becfb36023dba43836bf90d8117',
                'de67ec4ec28fcb7c2b387501bfe8832e143bdbfcb4d39ad31e90e364904d6ea8'),
        'prepared': ('71d2b14d53200bdbe7bc8f51fe1edb320032e5cef58fa9c03c657c4bd10364c8',
                     '1cf5ece4ddf142b6cb82485bdb2d4f4f178595d6a23b4f9d126f6f4fcb791d58'),
        'include': CRT_ANGLE_INCLUDE,
    },
    '332047': {
        'raw': '00ddeb31c9fe9bf9caf62f78cb92f8f69a39bdf466a2051f579f2dc8be1234e0',
        'prepared': '09112e366d37253ec79893da16f0b8a7d31cb83383854928519420e2beb6c92f',
        'include': CRT_ANGLE_INCLUDE,
    },
    '332099': {
        'raw': '630fce709e8a74de4be5efeb03eb49177df8f17e1b51a02b085afe35d371ae71',
        'prepared': '493e56ff86e414c7a45160392c83cc10bb82eb5e8aa4daacb1a0dcbe0fcf175b',
        'include': CRT_ANGLE_INCLUDE,
    },
    '3320b0': {
        'raw': 'bf3e35aacd255cf5528515f0a6139083ae5b7127299aecaa36717724bb20f16e',
        'prepared': 'fedf016613b6cea28003ebd303e9b5f2cf4d59cb3a3ca6deadf48e3f5086b361',
        'include': CRT_ANGLE_INCLUDE,
    },
    '332122': {
        'raw': 'ded05517a12815c49190ef39c80c527ba48336e921de90fe8defb14618edb884',
        'prepared': 'f00b8b0045d043f2c548f979cd527f5fbf5f60326c438d1b25a53e0fe9eab4ce',
        'include': CRT_ANGLE_INCLUDE,
    },
    '33212f': {
        'raw': ('96c51a3f8611ce8c50c32dc5147d5eb7f4aec05d4ccfe91fac2c00a01203f615',
                '2edd862f9dbeedd33da82d5e5e05b6f6355b2217447719b68c38e668ae8f2eda'),
        'prepared': ('0f1aca07d3871649901e80d45f75d2108b99067255b83a2b5587b6035ecc014c',
                     '2b65a16241b3aeac1e18eed66d1e41fd9c7bcc9d1948a27d530967d7eee09439'),
        'include': CRT_ANGLE_INCLUDE,
    },
    'e1b40': {
        'raw': '187a39cde908358ef3f7b7ee6074a7d28530bfe89b43751005b645fa483e4038',
        'prepared': 'cb956de71bbdfe411776c47c189d8f622f29a3b7ee3fbc30fda8b6eb171b0e47',
        'include': '#include "physics/runtime/native_tu15_effect_knockback_query_e1b40.hpp"\n',
        'complete_cfg': True,
    },
    '1dd9a0': {
        'raw': '104de4a7d8d3e274085fd406e9f4fa6b825cb7d996aecc279c846acbf7d06027',
        'prepared': '4eda6c4c21caf2a156ab5d280fe0e9dd1f28cfc55a996dc5df7eff0f6212604b',
        'include': '#include "physics/runtime/native_tu15_vehicle_component_shapes.hpp"\n',
        'complete_cfg': True,
    },
    'b9a70': {
        'raw': '8951dfee4d01be3210736ff3d5e5c527e7b1f46dc350a8a14fc45b503fc53d0d',
        'prepared': 'a69c6be5364a3bb3d3d793d008bfe1d05e91e3a08773e69da2689111e26c5fb6',
        'include': '#include "campaign/native_tu15_scenario_placement_identity.hpp"\n',
        'complete_cfg': True,
    },
    '30bd0': {
        'raw': 'c02f1edbb513522a68da50976af1a0cfa39426c5c9668f11fdb3c33b8d9d3af0',
        'prepared': '6c6df2b207e3b2ee183d1889254d5f7a1ce288b89f8aabede77febe1184554c4',
        'include': '#include "gameplay/weapons/native_tu15_projectile_normalize_vector.hpp"\n',
    },
    'bbe00': {
        'raw': 'e034630989c49ea25badcb7b87243869453fb19741e350c445d8c89c81b2e7f1',
        'prepared': '44b7aa2cfdc1c64c1286f488111e0720eb6d789a5053417309414da745945681',
        'include': WEAPON_EFFECT_DISPATCH_INCLUDE,
        'complete_cfg': True,
    },
    'bad60': {
        'raw': '7c3a685d54eaf886dfbcacdcafa56efd058cc9bbeb575443e4167879d87249a8',
        'prepared': '317bd97399a6a3db953d672c5789b2bb55f306467f5952f4c3b3b6795ee967f2',
        'include': WEAPON_EFFECT_DISPATCH_INCLUDE,
        'complete_cfg': True,
    },
    '1af3e0': {
        'raw': 'df9960cbabddf37ba8dd05d3f21772a6fa25104509c5189158318539e0655df5',
        'prepared': '53371b65247932faaf5798d75bd65d3efba1ac2dc20fac45c5d1bbc2951031a2',
        'include': '#include "physics/runtime/native_tu15_aim_visibility.hpp"\n',
    },
    'c1e90': {
        'raw': ('41f4be2f70f13e2b73b758bc1322b05bac9468915003f9b3384f224447c6d20f',
                'f1b544db6d3485e52fc814d89aa17dfdebad44c8b94357cc0c1f444d8f1152d5'),
        'prepared': 'f55a6353b4d1f936b3e162fc4f29747fcffc3b2d0244a77e54583c0f225696f7',
        'include': HOSTILITY_CHILDREN_INCLUDE,
    },
    '160a60': {
        'raw': 'ea51902fc0a7d145ce5b5a8d5cb48969802b7bce60ad33a5f554e413de5bf642',
        'prepared': '3bfb0f2f7d91c43125222db124d7843bb40737dbae4e0ce45757472a34f9c0e9',
        'include': HOSTILITY_CHILDREN_INCLUDE,
    },
    '198680': {
        'raw': '321c8e9df1003c9c27eba24f2e9323ad317e9f5ad55058f8a74dd74b3076bcdf',
        'prepared': 'e16253a16aad8529cf0815a54d15f9ac792d4b1ebd67e85e3551882693fe7255',
        'include': HOSTILITY_CHILDREN_INCLUDE,
    },
    '1aea30': {
        'raw': 'c918c49ae4974bc40728f52de8613e3949849ad05a7ff30c77b7d30c17322fa7',
        'prepared': 'f9156a2a52ad1a7f757605773733691824209338a2abe6b432040ad8e80f6152',
        'include': '#include "gameplay/units/native_tu15_candidate_fill_score.hpp"\n',
    },
    '1aeed0': {
        'raw': '8b6b7196a8d2bb95b3538f2b96a417da0e20d0459e928e9463b00172865a76a0',
        'prepared': '00f6eb911124b7703885d9cff5717d161ef920cdbf4728b7b10def984f5afb10',
        'include': CANDIDATE_GEOMETRY_INCLUDE,
    },
    'e1c10': {
        'raw': '8d194586d761072a4fbb6b7ce7d1e2784c083674d098a78782934498e107ba55',
        'prepared': '9d82edb9e4110d0500bb0bd54e23e9549af3a6b4077a3d11b697e1b25daad970',
        'include': CANDIDATE_GEOMETRY_INCLUDE,
    },
    '1aef30': {
        'raw': 'e612bdde7495fb7e454183aa7718332942c3f0a7152c7318804c7a04a3c8da78',
        'prepared': 'd18503bbeff25a7e363273f4a942de1f4799046e33068429cfa21f7de32d177e',
        'include': CANDIDATE_GEOMETRY_INCLUDE,
    },
    '33b590': {
        'prepared': '2be8346507ba38d746cd50935a013961edc2304a26787c1356d1cdbc262923c3',
        'include': '#include "platform/native_tu15_millisecond_clock_entry.hpp"\n',
        'complete_cfg': True,
        'providers': {
            'source_run_combat_action_tu15': {
                'raw': '755a9038df793274eb71d6e5959056b2cf32a980930f6d313c008dc106ab8efc',
            },
            'source_run_physics_live_support_tu15': {
                'raw': '9f2b6ecda000835ab2eb9499409955c598d17935218bf7f71d4c0b2505065527',
            },
        },
    },
    '1af1a0': {
        'raw': 'db137069f57d1b5056406518a5be19b55ddddcf9ef05d526defbddd884ef3dff',
        'prepared': 'f6b4020c28e20073e01e71ff6b5dd7b1cd4f1da0a0c12d30ae324c670dfe12ce',
        'include': CANDIDATE_GEOMETRY_INCLUDE,
    },
    '1ad460': {
        'raw': 'a0ff2db3b76475a3e61975a025707c395a0781f431f38f1754d18e6fb85af065',
        'prepared': '75d8e15bbeb214f317f90aa3259aa9e16bbb5cc7657481066e9744c73259de44',
        'include': CANDIDATE_GEOMETRY_INCLUDE,
    },
    '1aece0': {
        'raw': 'af90a8d19c3f91b502d927bcb6b47635f58eacc4a1590fcfde2f47944a3d509e',
        'prepared': 'b638ef6823df35a05935ac16774253232281db6eaf1dec1f2227b51220c288b4',
        'include': '#include "gameplay/units/native_tu15_candidate_fill_score.hpp"\n',
    },
}


def install_complete_tu15_entries(canonical, output, public_entry, replacements, *, literal):
    entry = re.search(r'^void ' + public_entry + r'\(.*?^}', canonical, re.M | re.S)
    resolver = re.search(r'^std::uint32_t selected\([^\n]+', canonical, re.M)
    if entry is None or 'constexpr auto image=SourcePhysicsContactImage::TitleUpdate15;' not in entry[0] or resolver is None:
        raise ValueError(f'{public_entry} must retain the authenticated TU1.5 image route')

    installed = {}
    for name, replacement in replacements.items():
        source_only = COMPLETE_TU15_SOURCE_ENTRIES.get(name)
        if source_only and 'providers' in source_only:
            if public_entry not in source_only['providers']:
                raise ValueError(f'{public_entry} has no authenticated {name} body')
            source_only = {**source_only, **source_only['providers'][public_entry]}
        complete_cfg = source_only is not None and source_only.get('complete_cfg', False)
        original = body(canonical, name, complete_cfg=complete_cfg)
        if name == '33b590':
            # The original retained clock used the complete resolver pin,
            # including its image check, for the selected pointer operand.
            from native_millisecond_clock_replacements import RESOLVER_PINS, require_selected_identity
            if original is not None:
                require_selected_identity(canonical, original[0], RESOLVER_PINS)
        if source_only:
            if original is None or digest(original) not in alternatives(source_only['raw']):
                raise ValueError(f'The original {public_entry} body {name} drifted')
        elif not admitted(canonical, name):
            raise ValueError(f'The original {public_entry} body {name} drifted')
        operands = set(re.findall(r'\bselected\((0x[0-9a-f]+u),s\.image\)', original[0]))
        if any(resolver[0].count(f'case {value}:return {value};') != 1 for value in operands):
            raise ValueError(f'{public_entry} entry {name} must retain its authenticated TU1.5 operands')

        current = body(output, name, complete_cfg=complete_cfg)
        if current is None:
            raise ValueError(f'The compiler input for {public_entry} lost {name}')
        if literal:
            if source_only:
                prepared_matches = digest(current) in alternatives(source_only['prepared'])
            else:
                prepared_matches = prefix(name, original) in current[0]
            if not prepared_matches:
                raise ValueError(f'The prepared {public_entry} route {name} changed before native installation')
        if not literal and current[0] != original[0]:
            raise ValueError(f'The raw {public_entry} route {name} changed before native installation')
        output = output[:current.start()] + replacement + output[current.end():]
        if literal and not source_only:
            begin, end, _, _ = markers(name)
            references = re.compile(re.escape(begin) + r'.*?' + re.escape(end), re.S)
            blocks = references.findall(output)
            if len(blocks) != 1 or reference_name(name) not in blocks[0]:
                raise ValueError(f'Expected one offline {public_entry} comparison block for {name}')
            output = references.sub('', output, count=1)
        include = (source_only or OWNERS[name])['include']
        if include not in output:
            output = include + output
        if output.count(include) != 1 or reference_name(name) in output:
            raise ValueError(f'The {public_entry} input still owns the fallback for {name}')
        sites = set(re.findall(r's\.services\.instruction\((0x[0-9a-f]+u)\)', original[0]))
        installed[name] = dict(entry=name, image='TitleUpdate15', original_body_sha256=digest(original),
                               observation_sites=len(sites), literal_callbacks=literal)
    return output, installed


def fixed_millisecond_clock_wrapper(literal):
    tag = 'true' if literal else 'false'
    return ('static void run_33b590(WorldState &s) {\n'
            f'    halo2::native_millisecond_clock_detail::run_fixed_tu15<{tag}>(s);\n'
            + PARTITIONED_NATIVE_OWNER_END)


def install_crt_quick_sort(canonical, output, public, *, literal):
    entry = '32b560'
    owner = COMPLETE_TU15_SOURCE_ENTRIES[entry]['providers'][public]
    dispatcher = re.search(r'^static void dispatch\(WorldState &s,[^\n]+', output, re.M)
    public_entry = re.search(rf'^void {public}\(.*?^}}', output, re.M | re.S)
    if not dispatcher or not public_entry or dispatcher[0].count('run_32b560(s);return;') != 1 or \
            public_entry[0].count('case 0x32b560u:run_32b560(s);break;') != 1:
        raise ValueError(f'The configured {public} quicksort routes changed')
    short_sort = 'run_32b4f0'
    if 'reference' in owner:
        short_sort = ('[](WorldState &state) { dispatch(state, 0x32b4f0u, 0x32b5bfu, false); }')
        if literal:
            begin, end, _, _ = markers(entry)
            reference = re.compile(re.escape(begin) + r'.*?' + re.escape(end), re.S)
            ranges = reference.findall(output)
            if len(ranges) != 1 or hashlib.sha256(ranges[0].encode()).hexdigest() != owner['reference']:
                raise ValueError(f'The verified {public} quicksort reference changed')
            output = reference.sub('', output, count=1)
    tag = 'true' if literal else 'false'
    wrapper = f'''static void run_32b560(WorldState &s) {{
    halo2::native_crt_quick_sort::run<{tag}>(s,
        [](WorldState &state, std::uint32_t target, std::uint32_t site) {{
            dispatch(state, target, site, false);
        }}, {short_sort});
}}'''
    return install_complete_tu15_entries(canonical, output, public, {entry: wrapper}, literal=literal)


def install_combat_native_entries(canonical, output, *, literal):
    """Install fully observed native TU1.5 entries in the CombatAction input."""
    dispatcher = re.search(r'^static void dispatch\(WorldState &s,[^\n]+', output, re.M)
    if (dispatcher is None or not dispatcher[0].endswith('s.required(site,target,tail);}') or
            '0x16c620u' in dispatcher[0] or body(output, '16c620') is not None or
            output.count('case 0x1af3e0u:run_1af3e0(s);break;') != 1):
        raise ValueError('TU1.5 aim visibility must retain its CombatAction entry and required ray route')
    tag = 'true' if literal else 'false'
    aim_choice = f'''static void run_1adf60(WorldState &s) {{
    native_aim_choice_detail::run_native<{tag}>(s,
        [](WorldState &state, std::uint32_t target) {{
            switch (target) {{
                case 0x1ae090u: run_1ae090(state); return;
                case 0x32b560u: run_32b560(state); return;
                case 0x1af3e0u: run_1af3e0(state); return;
                default: throw std::logic_error("Unbound native aim-choice child");
            }}
        }},
        [](WorldState &state, std::uint32_t target, std::uint32_t site) {{
            dispatch(state, target, site, false);
        }});
}}'''
    entry_kind = f'''static void run_1062a0(WorldState &s) {{
    native_entry_kind_detail::run_native<{tag}>(s);
}}'''
    weapon_ranges = f'''static void run_1adc90(WorldState &s) {{
    native_weapon_ranges_detail::run_native<{tag}>(s, run_106160, run_1062a0,
        [](WorldState &state, std::uint32_t target, std::uint32_t site) {{
            dispatch(state, target, site, false);
        }});
}}'''
    weapon_magnification = f'''static void run_106160(WorldState &s) {{
    halo2::native_weapon_magnification_detail::run_native<{tag}>(s, [](WorldState &state) {{
        dispatch(state, 0x37cde8u, 0x10620du, false);
    }});
}}'''
    aim_visibility = f'''static void run_1af3e0(WorldState &s) {{
    halo2::native_aim_visibility::run<{tag}>(s, [](WorldState &state, std::uint32_t target, std::uint32_t site) {{
        dispatch(state, target, site, false);
    }});
}}'''
    aim_search = f'''static void run_1ae090(WorldState &s) {{
    halo2::native_aim_search_detail::run_native<{tag}>(s,
        [](WorldState &state, std::uint32_t target, std::uint32_t site) {{
            dispatch(state, target, site, false);
        }},
        run_14d200, run_bd460, run_16ea60, run_1ae2b0);
}}'''
    aim_clusters = f'''static void run_14d200(WorldState &s) {{
    halo2::native_aim_clusters_detail::run_native<{tag}>(s);
}}'''
    cluster_objects = f'''static void run_bd460(WorldState &s) {{
    halo2::native_cluster_objects_detail::run_native<{tag}>(s);
}}'''
    aim_targets = f'''static void run_1ae2b0(WorldState &s) {{
    halo2::native_aim_targets_detail::run_native<{tag}>(s, run_1ae500, run_1ae7f0, run_1ae2b0);
}}'''
    target_admission = f'''static void run_1ae500(WorldState &s) {{
    halo2::native_action_target_check_detail::run_native<{tag}>(s, run_1ae5e0,
        [](WorldState &state, std::uint32_t target, std::uint32_t site) {{
            dispatch(state, target, site, false);
        }});
}}'''
    target_append = f'''static void run_1ae7f0(WorldState &s) {{
    halo2::native_action_candidates_detail::run_native<{tag}>(s, run_1aea30, run_1aece0,
        [](WorldState &state, std::uint32_t target, std::uint32_t site) {{
            dispatch(state, target, site, false);
        }});
}}'''
    deferred_target = f'''static void run_1ae5e0(WorldState &s) {{
    halo2::native_action_target_defer_detail::run_native<{tag}>(s, run_1ae500, run_1ae6f0);
}}'''
    rider_check = f'''static void run_1ae6f0(WorldState &s) {{
    halo2::native_rider_check_detail::run_native<{tag}>(s,
        [](WorldState &state, std::uint32_t target, std::uint32_t site) {{
            dispatch(state, target, site, false);
        }});
}}'''
    candidate_fill = f'''static void run_1aea30(WorldState &s) {{
    halo2::native_candidate_fill_score::fill<{tag}>(s, run_1aeed0, run_1aef30, run_1af1a0,
        [](WorldState &state, std::uint32_t target, std::uint32_t site) {{
            dispatch(state, target, site, false);
        }}, native_single_spill);
}}'''
    candidate_score = f'''static void run_1aece0(WorldState &s) {{
    halo2::native_candidate_fill_score::score<{tag}>(s, run_1ad460,
        [](WorldState &state, std::uint32_t target, std::uint32_t site) {{
            dispatch(state, target, site, false);
        }});
}}'''
    unit_geometry = f'''static void run_1aeed0(WorldState &s) {{
    halo2::native_candidate_geometry::unit<{tag}>(s, run_e1c10, run_1aef30);
}}'''
    unit_base = f'''static void run_e1c10(WorldState &s) {{
    halo2::native_candidate_geometry::lookup_unit_base<{tag}>(s,
        [](WorldState &state, std::uint32_t target, std::uint32_t site) {{
            dispatch(state, target, site, false);
        }});
}}'''
    marker_geometry = f'''static void run_1aef30(WorldState &s) {{
    halo2::native_candidate_geometry::marker<{tag}>(s, native_single_spill);
}}'''
    default_marker_geometry = f'''static void run_1af1a0(WorldState &s) {{
    halo2::native_candidate_geometry::default_marker<{tag}>(s, native_single_spill);
}}'''
    candidate_weight = f'''static void run_1ad460(WorldState &s) {{
    halo2::native_candidate_geometry::weight<{tag}>(s);
}}'''
    widen_byte = f'''static void run_330389(WorldState &s) {{
    halo2::native_crt_single_byte_widen::convert<{tag}>(s);
}}'''
    comparator_target = '0x1af2e0u' if literal else 'selected(0x1af2e0u,s.image)'
    qsort_target = '0x32b4f0u' if literal else 'selected(0x32b4f0u,s.image)'
    qsort = body(output, '32b560', complete_cfg=True)
    if (qsort is None or qsort[0].count('run_32b4f0(s);') != 1 or
            dispatcher[0].count(f'if(target=={qsort_target}){{run_32b4f0(s);return;}}') != 1 or
            dispatcher[0].count(f'if(target=={comparator_target}){{run_1af2e0(s);return;}}') != 1 or
            output.count('case 0x32b4f0u:run_32b4f0(s);break;') != 1):
        raise ValueError('CombatAction short sort must preserve its qsort and comparator owners')
    short_sort = f'''static void run_32b4f0(WorldState &s) {{
    halo2::native_crt_short_sort::run<{tag}>(s, [](WorldState &state, std::uint32_t target, std::uint32_t site) {{
        dispatch(state, target, site, false);
    }});
}}'''
    wide_entry = '0x32bff9u' if literal else 'selected(0x32bff9u,s.image)'
    wide_parser = body(output, '32db25', complete_cfg=True)
    parser_entry = '0x32db25u' if literal else 'selected(0x32db25u,s.image)'
    if (wide_parser is None or
            dispatcher[0].count(f'if(target=={wide_entry}){{run_32bff9(s);return;}}') != 1 or
            dispatcher[0].count(f'if(target=={parser_entry}){{run_32db25(s);return;}}') != 1 or
            output.count('case 0x32bff9u:run_32bff9(s);break;') != 1 or
            output.count('case 0x32db25u:run_32db25(s);break;') != 1 or
            any(wide_parser[0].count(f'run_{child}(s);') == 0
                for child in ('32da9e', '32dac3', '32dae8', '330389'))):
        raise ValueError('CombatAction bounded wide formatter lost its parser or entry routing')
    for external in ('32ed91', '3322a0', '32cf16'):
        external_operand = f'0x{external}u' if literal else f'selected(0x{external}u,s.image)'
        if body(output, external, complete_cfg=True) is not None or external_operand not in wide_parser[0]:
            raise ValueError(f'CombatAction wide formatter lost external owner {external}')
    wide_parser_wrapper = f'''static void run_32db25(WorldState &s) {{
    halo2::native_tu15_crt_stdio::run_wide_formatter_parser<{tag}>(
        s, run_32da9e, run_32dac3, run_32dae8, run_330389,
        [](WorldState &state) {{ dispatch(state, 0x32ed91u, 0x32e2a8u, false); }},
        [](WorldState &state) {{ dispatch(state, 0x3322a0u, 0x32e15eu, false); }},
        [](WorldState &state, std::uint32_t target, std::uint32_t site) {{
            dispatch(state, target, site, false);
        }});
}}'''
    wide_children = {'32da9e': ('emit_character', '32bf34'),
                     '32dac3': ('emit_repeat', '32da9e'),
                     '32dae8': ('emit_span', '32da9e')}
    native_wide_children = {}
    wide_writer_input = body(output, '32bf34', complete_cfg=True)
    if (wide_writer_input is None or wide_writer_input[0].count('run_330491(s);') != 1 or
            output.count('case 0x32bf34u:run_32bf34(s);break;') != 1 or
            output.count('case 0x330491u:run_330491(s);break;') != 1):
        raise ValueError('CombatAction wide character writer lost its entry or wide flush')
    for symbol, (function, child) in wide_children.items():
        if f'run_{symbol}(s);' not in wide_parser[0] or f'case 0x{symbol}u:run_{symbol}(s);break;' not in output:
            raise ValueError(f'CombatAction wide formatter lost entry {symbol}')
        native_wide_children[symbol] = f'''static void run_{symbol}(WorldState &s) {{
    halo2::native_tu15_crt_wide_output::{function}<{tag}>(s, run_{child});
}}'''
    wide_formatter = f'''static void run_32bff9(WorldState &s) {{
    halo2::native_tu15_crt_stdio::format_bounded_wide_buffer<{tag}, SourcePhysicsContactImage::TitleUpdate15>(
        s, run_32db25, [](WorldState &state, std::uint32_t site) {{
            dispatch(state, 0x32d0b1u, site, false);
        }});
}}'''
    wide_writer = f'''static void run_32bf34(WorldState &s) {{
    halo2::native_tu15_crt_stdio::put_wide_character<{tag}, SourcePhysicsContactImage::TitleUpdate15>(s,
        [](WorldState &state, std::uint32_t target, std::uint32_t site) {{
            dispatch(state, target, site, false);
        }}, run_330491);
}}'''
    wide_flush = f'''static void run_330491(WorldState &s) {{
    halo2::native_tu15_crt_stdio::flush_wide_character<{tag}, SourcePhysicsContactImage::TitleUpdate15>(
        s, [](WorldState &state, std::uint32_t target, std::uint32_t site) {{
            dispatch(state, target, site, false);
        }});
}}'''
    return install_complete_tu15_entries(canonical, output, 'source_run_combat_action_tu15',
                                         {'1adf60': aim_choice, '1062a0': entry_kind, '1adc90': weapon_ranges,
                                          '106160': weapon_magnification, '1af3e0': aim_visibility,
                                          '33b590': fixed_millisecond_clock_wrapper(literal),
                                          '1ae090': aim_search, '14d200': aim_clusters, 'bd460': cluster_objects,
                                          '1ae2b0': aim_targets, '1ae500': target_admission, '1ae7f0': target_append,
                                          '1ae5e0': deferred_target, '1ae6f0': rider_check,
                                          '1aea30': candidate_fill, '1aece0': candidate_score,
                                          '1aeed0': unit_geometry, '1aef30': marker_geometry,
                                          '1af1a0': default_marker_geometry, '1ad460': candidate_weight,
                                          'e1c10': unit_base, '330389': widen_byte, '32b4f0': short_sort,
                                          '32bff9': wide_formatter, '32bf34': wide_writer, '330491': wide_flush,
                                          '32db25': wide_parser_wrapper,
                                          **native_wide_children,
                                          **wide_map_string_wrappers(literal)},
                                         literal=literal)


def team_hostility_wrapper(literal, decide):
    tag = 'true' if literal else 'false'
    return f'''static void run_1e7810(WorldState &s) {{
    halo2::native_team_hostility_detail::run_native<{tag}>(s, run_c1e90, {decide});
}}'''


def hostility_child_wrapper(entry, function, literal):
    tag = 'true' if literal else 'false'
    return f'''static void run_{entry}(WorldState &s) {{
    halo2::native_hostility_children::{function}<{tag}>(s);
}}'''


def crt_angle_entries(*, literal, ai):
    tag = 'true' if literal else 'false'
    track_status = 'true' if ai else 'false'
    spill = 'native_double_spill(state.fp.st(0), state.fp.status)' if ai else 'native_double_spill(state.fp.st(0))'
    route = '''[](WorldState &state, std::uint32_t target, std::uint32_t site, bool tail) {
            if (target == 0x33212fu) run_33212f(state);
            else dispatch(state, target, site, tail);
        }''' if ai else 'dispatch'
    entries = {
        '32ccd8': f'''static void run_32ccd8(WorldState &s) {{
    halo2::native_tu15_crt_angle::angle<{tag}>(s, run_33210c, run_32ccf5,
        [](WorldState &state) {{ return {spill}; }});
}}''',
        '32ccf5': f'''static void run_32ccf5(WorldState &s) {{
    halo2::native_tu15_crt_angle::evaluate<{tag}, {track_status}>(s,
        {route}, native_control_word, native_fldpi, native_extended_load);
}}''',
        '33210c': f'''static void run_33210c(WorldState &s) {{
    halo2::native_double_exponent_detail::run_native<{tag}>(s);
}}''',
        '33212f': f'''static void run_33212f(WorldState &s) {{
    halo2::native_tu15_crt_angle::check_precision<{tag}>(s, native_load_control_word, dispatch);
}}''',
    }
    if not ai:
        entries.update({
            '332047': f'''static void run_332047(WorldState &s) {{
    halo2::native_tu15_crt_angle::report_exception<{tag}>(s, native_double_spill, native_read64,
        native_load_control_word, dispatch);
}}''',
            '332099': f'''static void run_332099(WorldState &s) {{
    halo2::native_tu15_crt_angle::mask_control<{tag}>(s, native_load_control_word);
}}''',
            '3320b0': f'''static void run_3320b0(WorldState &s) {{
    halo2::native_tu15_crt_angle::quiet_nan<{tag}>(s, native_read64);
}}''',
            '332122': f'''static void run_332122(WorldState &s) {{
    halo2::native_tu15_crt_angle::restore_control<{tag}>(s, native_load_control_word);
}}''',
        })
    return entries


def add_crt_exit_entries(output, tag, route, entries):
    roots = {
        '3334e7': (f'missing_float_support<{tag}>(s, run_32ed75)', 4,
                   'c8157eccbdb2c51bdf5f19f39f8192ec2a9726d0e5663be0cb76def22112ab52'),
        '32ed75': (f'fatal_error<{tag}>(s, {route})', 8,
                   '411b1803f0155e5c15afa8bdcbcf23416e0fdc9b9a967fd5eb49b775f05fd122'),
        '330bde': (f'release_lock<{tag}>(s, {route})', 4,
                   '3157b0395b0688a3498d01156ea37b840b303a859709df221af0c6a0380a9b0d'),
        '332256': (f'install_exception_filter<{tag}>(s)', 5,
                   '7b5a47fb59a3586ac613c5b4b3553150f5d305918709ed798251d2f14e7dd8c8'),
        '332268': (f'restore_exception_filter<{tag}>(s)', 3,
                   '99619882fd4e952c1858ab1f280f4fd6c77fe485ff6a1290fbabe6d3ce8bdd2b'),
        '2dbf87': (f'exchange_exception_filter<{tag}>(s)', 4,
                   '3518fcb61f814665d832384ec9772d5ac60ac941f0d399fe46b6fe59e1c3d3b9'),
        '330b6c': (f'initialize_static_locks<{tag}>(s, {route})', 27,
                   'c94abf5e14e1f554f4ee6959465df5c0853de54b799202f61b87ebd9e9c6cebd'),
        '330bf0': (f'initialize_lazy_lock<{tag}>(s, {route})', 52,
                   '1d6e951b21f25b6c4034218ade0a907f4524e3be11af225715debba18a3d3373'),
        '330c87': (f'release_initialization_lock<{tag}>(s, {route})', 4,
                   '27aa367300a1575f3cd353fa65fb439a8e62b7cfc6ac73e1b8dc815afd38b951'),
        '33274f': (f'initialize_lock_record<{tag}>(s, {route})', 15,
                   '867222050d779d4203639e34ba2f63b42df04df36ba8bb37d3379d94b627a5c8'),
        '33273f': (f'initialize_critical_section<{tag}>(s, {route})', 5,
                   'c7ded69f242c827a88096f8a5d26e64a3718ef802124548d5bdc361dfd246f43'),
        '32ad24': (f'unwind::unwind_handler<{tag}>(s)', 9,
                   '317f0d9b53dfdc0872f82123d15aaef4d54d2f29316eb886f31bc3c4507ae344'),
        '32ad46': (f'unwind::unwind_local_frame<{tag}>(s, {route})', 33,
                   'a0e5549e9ed4205671197fa2f84784ad56731b28fe634ab4b8ab352bd34c637d'),
        '32adda': (f'unwind::record_finalizer<{tag}>(s)', 10,
                   '45b6509668d5d960a7995bd466791cb043194fcc2b5cc838c6482776aea275c1'),
        '332783': (f'capture_lock_exception<{tag}>(s)', 7,
                   '59e7dd809760c4a764b81c86d7dbc18587e13ee9e1b5e0de1f1a09b76137df03'),
        '332791': (f'finish_failed_lock_initialization<{tag}>(s, {route})', 9,
                   '2160ab92b15abbc0b82a31152b1e62c165b899ca5f5a822e8748ef8037ceb9ef'),
    }
    stdio_roots = {
        '32ee92': (f'finalize_streams<{tag}>(s, {route})', 5,
                   '4cd733f22e94b955238721171368da446dfb2663cab6bfb3763a8241ea9ef36b'),
        '32cbb7': (f'flush_all_streams<{tag}>(s, {route})', 4,
                   'd464d602271eea6249764b9f6e3d5698bff4b35b42e22a09f15ba18a27d2e028'),
        '32ca92': (f'flush_streams<{tag}>(s, {route})', 64,
                   'bd9897c4c3f3a57c9bc6b759d6c96a60f57a1e0a2c7ab4835822c8253592ab5a'),
        '32cb2d': (f'release_flushed_stream<{tag}, true>(s, {route})', 9,
                   '43a441944798734920c75ff672b2f6020452946599ee9d5f2e65b23961b6f156'),
        '32cb32': (f'release_flushed_stream<{tag}, false>(s, {route})', 7,
                   'a0c0e40bdb08c66cec69956991d9cd1cdeddde661624b0854fe29597527fc61d'),
        '32cb5e': (f'release_stream_table<{tag}, 0x32cb5eu>(s, {route})', 4,
                   '70eabdeccc6602345903c533531569142cfda7ffb74b74b2fde5776777f3ca05'),
        '3323d0': (f'close_nonstandard_streams<{tag}>(s, {route})', 41,
                   '094fbf618eca975e1d89ca97d5bce57af3f9ce73a705df37bf0bb0a365170f2f'),
        '33244b': (f'release_stream_table<{tag}, 0x33244bu>(s, {route})', 4,
                   'e62e34991e95d87217b0c9fca321d0cead4586919f428d0e16d1781556fd1b89'),
        '32eed5': (f'stream_lock_by_index<{tag}, false>(s, {route})', 13,
                   'ccc8ac9cdf54869bab10fd9376c453bc2a135b9d69f5ec0e0a714b662e340bd6'),
        '32ef27': (f'stream_lock_by_index<{tag}, true>(s, {route})', 13,
                   'c40824e062451f443e16c8c4b9fc9004ad61d366cde573d8be9eae32cb2a6131'),
        '32ca64': (f'flush_stream<{tag}>(s, {route})', 22,
                   '2c15a3298b95e47f93b788ebb4010d91c87c51a4df959194d218bf373a33ed4f'),
        '32ca07': (f'flush_buffer<{tag}>(s, {route})', 40,
                   'd104ec74407dd9b95b0fecd7f11bc21faa22ba358a3c1e3ff6efef610adcbe18'),
        '32bd71': (f'close_stream<{tag}>(s, {route})', 22,
                   'e9daaf97e810fe7cb97460db6d4b79dcf406cc7bd7c366f2eca344cf1e79dae8'),
        '32bd25': (f'close_unlocked_stream<{tag}>(s, {route})', 30,
                   'a8432b35c1874230fdf20fe63223105b583e55e11508ca441465eb39142e794a'),
        '32eea6': (f'stream_lock_by_pointer<{tag}, false>(s, {route})', 17,
                   'da9c651d90c386ab23ec723678ca9691c0d069027d04113833d2e966121e1c21'),
        '32eef8': (f'stream_lock_by_pointer<{tag}, true>(s, {route})', 17,
                   '90778c41c88a1d0887a2bc673eee76919eda73353de22f91d04eb2f70cb1513f'),
        '32bdba': (f'release_closing_stream<{tag}, false>(s, {route})', 4,
                   '71274b1b0925fe03350b58b059b2d99fe7f49e84a56a3e0f0ba0cac6e070a9e6'),
        '32bdb7': (f'release_closing_stream<{tag}, true>(s, {route})', 5,
                   'af0f76a4916c50f00429d4057131207587b02ef2c5f7820691e5ab5ea400cae0'),
        '33014e': (f'release_stream_buffer<{tag}>(s, {route})', 17,
                   '23ddced404f2720d55691e96f734a8acf2c987d2e8de25dd6316072b167189be'),
    }
    descriptor_roots = {
        '33160c': (f'read_unlocked_descriptor<{tag}, SourcePhysicsContactImage::TitleUpdate15>(s, {route})', 167,
                   'c7dc0539d4f39ca78df6e7dd5e4dd4ba650baedff98a46c92c0fabc9b1a83322'),
        '2dc131': (f'read_file_handle<{tag}, SourcePhysicsContactImage::TitleUpdate15>(s, {route})', 100,
                   '24c84cd0fe8f3731c2356557452b7461da21c2f9c9bdae376c29d4899f5231f6'),
        '3335cd': (f'resize_descriptor<{tag}>(s, {route})', 103,
                   '19ae9ad0b863314d196e725b64c472dda689f737f0732346f4b4e1f1be5f66e8'),
        '2dc2f4': (f'set_end_of_file<{tag}>(s, {route})', 56,
                   'd946a4be49eca02a5ba1dee6e16b2a8fd890ce4b4dd9f76680840216d18d30b5'),
        '333da7': (f'set_descriptor_mode<{tag}>(s, {route})', 34,
                   '89d6e6ecbf41179ddfb58ab01f4d905b3294bd7526843278e05a4553ac30d80f'),
        '330628': (f'publish_descriptor_handle<{tag}>(s, {route})', 21,
                   'd63edba6160941c509181febe204c2e16f6c9409a43cc4860ba3b26866700c26'),
        '330936': (f'write_unlocked_descriptor<{tag}>(s, {route})', 140,
                   'f69ad179262e167435627657d55acde24a802e9b5f24b9887b0cb9e6ac93e047'),
        '2dc21e': (f'write_file_handle<{tag}>(s, {route})', 90,
                   '8020170ad6ef6f1acf8630d0422d1ad78946897979d0d434aa88fe29e21c51fb'),
        '332a86': (f'seek_descriptor<{tag}>(s, {route})', 51,
                   'c2e32ad9d3c46f9e2b0f5a76ac53a1926428f03cb645206f16df4572428fda2a'),
        '33188e': (f'seek_unlocked_descriptor_32<{tag}>(s, {route})', 43,
                   '493136c071b7146e63113aa22df6688d8df0e23f9f4f5ad723f9ba5523da7995'),
        '331984': (f'release_descriptor_finalizer<{tag}, 0x331987u, true>(s, {route})', 5,
                   'b9c8f60e44e12235a83b56e1aeea123b283fa50c4f6d9d767cd79ee9626a0654'),
        '331987': (f'release_descriptor_finalizer<{tag}, 0x331987u, false>(s, {route})', 4,
                   'e959cee145abbd06a50a91d56992b73ee12e87aa9eb1f690db267ffa5710ae1c'),
        '2dc640': (f'create_file<{tag}>(s, {route})', 136,
                   '9b95934acee0fc9391fe7e8d49cc56daa0bed79dd75734fc54cbabfc7f7e58c9'),
        '332454': (f'open_descriptor_worker<{tag}>(s, {route})', 224,
                   '91f4d7ba662b0d2aecbec4cc042c988bb2a19e13e4c6a2c10a597ef3da072ce1'),
        '3326ea': (f'open_descriptor<{tag}>(s, {route})', 21,
                   '3a20d967b14cbcd9b35a135e60045405dfb98889887767e3101c79b9d3d16469'),
        '33272f': (f'release_open_descriptor<{tag}>(s, {route})', 6,
                   'cfd7b060682b7f37aea1acb3022dbfd1c33b874e547382c3edf1d46570261a76'),
        '2dc378': (f'seek_file_handle<{tag}>(s, {route})', 104,
                   '8b3678e28b070c7f5a3e377d5d3f160a39cbee73abc86f8cea5d21d1c9fc58e1'),
        '33042c': (f'initialize_descriptor_table<{tag}>(s, {route})', 29,
                   '64fe60774e6050dd712e4fbb65e035e1c733814791f84bdd02c28e6dc1993921'),
        '3307ba': (f'allocate_descriptor<{tag}>(s, {route})', 113,
                   '92077fec7e89fa8b94e9d50cda2fa61a50d429fd170025afa6ec48f375749fd6'),
        '33088d': (f'release_descriptor_allocation_guard<{tag}, true>(s, {route})', 6,
                   'ea353bff18f5a7a2fe0aedc24192c60dd86d09893621f2065da46855374ea4ad'),
        '330893': (f'release_descriptor_allocation_guard<{tag}, false>(s, {route})', 4,
                   '1cf89cb7e39a596f0669e50ca11e05a0fc8ded207ae4a72dbf6a539f0b36564a'),
        '33092d': (f'release_descriptor_allocation_table<{tag}>(s, {route})', 4,
                   '7e1bd6b0a14249e7bb315ebb898b55201de6752f9f93d980158a520215bf5c82'),
        '3319ab': (f'commit_descriptor<{tag}>(s, {route})', 51,
                   'c5588bc05e686386dfc9300b19e2da5d7d5e086afe673964fc35096425420e62'),
        '3300b3': (f'close_descriptor<{tag}>(s, {route})', 42,
                   '6a799981facc1ee7b04c51f571c3ec62e8fcb2a3d32b4ae53fa036b5a3260c2b'),
        '330032': (f'close_unlocked_descriptor<{tag}>(s, {route})', 52,
                   '8f2234f7db241cf6935ae18c553e4d3d80817b65ef530def67279cff4ffd8b63'),
        '3306f8': (f'acquire_descriptor_lock<{tag}>(s, {route})', 51,
                   '691752be53734f332bdb03ff67f26688185f68d080658fe92d1d240fa0ec55a4'),
        '330798': (f'release_descriptor_lock<{tag}>(s, {route})', 10,
                   'b9498977f9bc8fac1031d124b37c85fb3278dad9ce3f17ae64ca0f590c94ff12'),
        '3306b7': (f'descriptor_handle<{tag}, false>(s, {route})', 19,
                   '3e14a8a6853dd1fb090f7186d276005958f1dcd6c5cb256131fa60b86df9147b'),
        '33066e': (f'descriptor_handle<{tag}, true>(s, {route})', 22,
                   '07f4a7aa8586bf0ff268e5702eb53e8838ad9bddada891a664d13dde9b53c1aa'),
        '330b45': (f'release_descriptor_finalizer<{tag}, 0x330b48u, true>(s, {route})', 5,
                   '9871e07af6a2f36fbab2599e5618329216367eb08bb4d656cfceb640d8d86ab6'),
        '330b48': (f'release_descriptor_finalizer<{tag}, 0x330b48u, false>(s, {route})', 4,
                   '6a32214228e0011c1e67f8a436bf278bd214b88cf96658276e5dfe83c97de5cb'),
        '331a46': (f'release_descriptor_finalizer<{tag}, 0x331a49u, true>(s, {route})', 5,
                   '802279d324df713595fe3819e4b0584300729854b4f1cd60eefd99d09cbcab45'),
        '331a49': (f'release_descriptor_finalizer<{tag}, 0x331a49u, false>(s, {route})', 4,
                   'd831d02faf0adeb91139b2a5ec87d43fe0cb0c5403dfbcc258b251b49520d2df'),
        '330127': (f'release_descriptor_finalizer<{tag}, 0x33012au, true>(s, {route})', 5,
                   '020865cf7480aa81897fa81f35a867dc1669cad4eb853d75475f2e08e7daede4'),
        '33012a': (f'release_descriptor_finalizer<{tag}, 0x33012au, false>(s, {route})', 4,
                   '47671346d9f27ad28a0b6795a9dd4a60c9982816a52d31c1fea78e8b599c8730'),
        '33078c': (f'release_descriptor_initialization_lock<{tag}, true>(s, {route})', 5,
                   '60c71e8720c5304f0352a60cbca5854902834bf2fc9284311e1cc0925cdf0f28'),
        '33078f': (f'release_descriptor_initialization_lock<{tag}, false>(s, {route})', 4,
                   '77b4d6b353a1614e316ef4ff2a436031a3d86368e0e584399f277720b31963da'),
        '2dc5a0': (f'commit_file_handle<{tag}>(s, {route})', 18,
                   '0c2f2d376e061a4da833d6fcc3feb0b61875a2639442b440b605b0bde645fb30'),
        '2dbe2a': (f'close_file_handle<{tag}>(s, {route})', 11,
                   'c7a1c8f1a4b821ec2cac15dc06c287878a3841bcc52380ef6aa101af335bd5cd'),
        '32f1ee': (f'dos_errno_address<{tag}>(s, {route})', 3,
                   'bb96236839238093a661b534582ff7362cea4046233b4529231fe2722eba1ee3'),
        '32f1f7': (f'map_dos_error<{tag}>(s, {route})', 35,
                   'c1b410bdd421fc5691a81b7cc764b47ae9b2ae251b257e05d0df46407cb69ccf'),
    }
    all_roots = roots | stdio_roots | descriptor_roots
    if output.count(CRT_EXIT_INCLUDE) != 1:
        raise ValueError('TU1.5 CRT exit include changed')
    output = output.replace(CRT_EXIT_INCLUDE, CRT_EXIT_INCLUDE +
                            '#include "physics/runtime/native_tu15_crt_stdio.hpp"\n'
                            '#include "physics/runtime/native_tu15_crt_stream_io.hpp"\n', 1)
    for header in (CRT_DESCRIPTOR_INCLUDE, CRT_DESCRIPTOR_ALLOCATION_INCLUDE,
                   CRT_DESCRIPTOR_WRITE_INCLUDE, CRT_DESCRIPTOR_SEEK_INCLUDE, CRT_FILE_API_INCLUDE,
                   CRT_CREATE_FILE_INCLUDE, CRT_OPEN_DESCRIPTOR_INCLUDE,
                   CRT_DESCRIPTOR_READ_INCLUDE, CRT_DESCRIPTOR_MODE_INCLUDE,
                   CRT_DESCRIPTOR_RESIZE_INCLUDE, CRT_MISSING_FLOAT_INCLUDE):
        if header not in output:
            output = header + output
    anchor = '32ede0'
    dispatch = 'static void dispatch(WorldState &s,std::uint32_t target,std::uint32_t site,bool tail){'
    nested_only = {'2dc131': ('331686', '331757'), '2dc2f4': ('3336aa',)}
    public_roots = [entry for entry in all_roots if entry not in nested_only]
    declared = ''.join(f'static void run_{entry}(WorldState &);\n' for entry in all_roots)
    cases = ''.join(f'case 0x{entry}u:run_{entry}(s);return;' for entry in public_roots)
    scoped = ''.join(f'if(target==0x{entry}u&&!tail&&(' +
                     '||'.join(f'site==0x{site}u' for site in sites) + f')){{run_{entry}(s);return;}}'
                     for entry, sites in nested_only.items())
    public_cases = ''.join(f'case 0x{entry}u:run_{entry}(s);break;\n' for entry in public_roots)
    ownership = ''.join(f'case 0x{entry}u:' for entry in public_roots)
    patterns = {
        f'static void run_{anchor}(WorldState &);': declared + f'static void run_{anchor}(WorldState &);',
        dispatch + 'switch(target){': dispatch + scoped + 'switch(target){' + cases,
        f'case 0x{anchor}u:run_{anchor}(s);break;': public_cases + f'case 0x{anchor}u:run_{anchor}(s);break;',
        f'case 0x{anchor}u:case 0x32f1e5u:': ownership + f'case 0x{anchor}u:case 0x32f1e5u:',
    }
    if any(body(output, entry) for entry in all_roots) or any(output.count(marker) != 1 for marker in patterns):
        raise ValueError('TU1.5 CRT exit routing changed')
    for old, new in patterns.items():
        output = output.replace(old, new, 1)
    definition = body(output, anchor)
    if definition is None:
        raise ValueError('The native CRT exit definitions lost their insertion point')
    native = []
    for entry, (call, sites, sha256) in all_roots.items():
        if entry in descriptor_roots:
            namespace = 'native_tu15_crt_descriptor'
        elif entry in stdio_roots:
            namespace = 'native_tu15_crt_stdio'
        else:
            namespace = 'native_tu15_crt_exit'
        native.append(f'static void run_{entry}(WorldState &s) {{\n'
                      f'    halo2::{namespace}::{call};\n}}\n\n')
        entries[entry] = dict(entry=entry, image='TitleUpdate15', literal_callbacks=tag=='true',
                              observation_sites=sites, original_listing_sha256=sha256)
        if entry in nested_only:
            entries[entry]['caller_sites'] = nested_only[entry]
    return output[:definition.start()] + ''.join(native) + output[definition.start():]


def install_live_support_native_entries(canonical, output, *, literal):
    tag = 'true' if literal else 'false'
    dimensions = f'''static void run_e1b40(WorldState &s) {{
    halo2::native_tu15_effect_knockback_query_e1b40::run_native<{tag}>(s, run_bbe00);
}}'''
    vehicle_shapes = f'''static void run_1dd9a0(WorldState &s) {{
    halo2::native_tu15_vehicle_component_shapes::run<{tag}>(s,
        [](WorldState &state, std::uint32_t target, std::uint32_t site) {{
            switch (site) {{
                case 0x1dd9f7u: run_1ddbf0(state); return;
                case 0x1dda63u: run_315700(state); return;
                case 0x1dda6du: run_1dc610(state); return;
                case 0x1dda8fu: run_184e20(state); return;
                case 0x1ddab3u: run_315ba0(state); return;
                default: dispatch(state, target, site, false); return;
            }}
        }});
}}'''
    normalization = f'''static void run_30bd0(WorldState &s) {{
    halo2::native_tu15_projectile_normalize_vector::normalize<{tag}>(s);
}}'''
    def weapon_effect(entry):
        return f'''static void run_{entry}(WorldState &s) {{
    halo2::native_weapon_effect_dispatch_tu15_state(s, 0x{entry}u);
}}'''

    slot_kinds = f'''static void run_106230(WorldState &s) {{
    halo2::native_slot_kinds_detail::run_native<{tag}>(s);
}}'''
    unit_chain = f'''static void run_d2b00(WorldState &s) {{
    halo2::native_unit_chain_detail::run_native<{tag}>(s);
}}'''
    engine_dispatch = f'''static void run_160a60(WorldState &s) {{
    halo2::native_hostility_children::engine_dispatch<{tag}>(s,
        [](WorldState &state, std::uint32_t target) {{
            dispatch(state, target, 0x160a7bu, true);
        }});
}}'''
    crt_route = '''[](WorldState &state, std::uint32_t target, std::uint32_t site) {
            dispatch(state, target, site, false);
        }'''
    crt_thread = {
        '32f1e5': f'errno_address<{tag}>(s, run_330179)',
        '330179': f'thread_context<{tag}>(s, run_332383, run_2dc124, {crt_route})',
        '2dc124': f'thread_token<{tag}>(s)',
        '332383': f'allocate_zeroed<{tag}>(s, {crt_route})',
    }
    formatter_entries = {
        entry: f'''static void run_{entry}(WorldState &s) {{
    halo2::native_tu15_crt_stdio::{operation}<{tag}>(s, run_{child});
}}'''
        for entry, operation, child in (
            ('32d1ca', 'emit_character', '32d0b1'),
            ('32d1fd', 'emit_repeat', '32d1ca'),
            ('32d221', 'emit_span', '32d1ca'),
        )
    }
    crt_thread_wrappers = {
        entry: f'static void run_{entry}(WorldState &s) {{\n'
               f'    halo2::native_tu15_crt_thread::{call};\n}}'
        for entry, call in crt_thread.items()
    }
    crt_time = {
        '32bbae': f'''static void run_32bbae(WorldState &s) {{
    halo2::native_crt_time_frame::run<{tag}>(s, run_33a4d3, run_32ae00);
}}''',
        '33a4d3': f'''static void run_33a4d3(WorldState &s) {{
    halo2::native_crt_time_frame::tail<{tag}>(s,
        [](WorldState &state, std::uint32_t target, std::uint32_t site, bool tail) {{
            dispatch(state, target, site, tail);
        }});
}}''',
    }
    crt_exit_calls = {
        '330c90': f'acquire_lock<{tag}>(s, {crt_route})',
        '32ed91': f'free_crt_block<{tag}>(s, {crt_route})',
        '32ede0': f'release_heap_lock<{tag}>(s, {crt_route})',
        '2db402': f'free_heap_allocation<{tag}>(s, {crt_route})',
        '2dbc56': f'set_thread_last_error<{tag}>(s)',
    }
    crt_exit = {
        entry: f'static void run_{entry}(WorldState &s) {{\n'
               f'    halo2::native_tu15_crt_exit::{call};\n}}'
        for entry, call in crt_exit_calls.items()
    }
    descriptor_calls = {
        '330ac1': f'write_descriptor<{tag}>(s, {crt_route})',
        '331900': f'seek_locked_descriptor_32<{tag}>(s, {crt_route})',
        '2dbc2e': f'get_thread_last_error<{tag}>(s)',
        '2dbc84': f'set_thread_last_status<{tag}>(s, {crt_route})',
    }
    descriptor_wrappers = {
        entry: f'static void run_{entry}(WorldState &s) {{\n'
               f'    halo2::native_tu15_crt_descriptor::{call};\n}}'
        for entry, call in descriptor_calls.items()
    }
    replaced, entries = install_complete_tu15_entries(canonical, output, 'source_run_physics_live_support_tu15',
                                         {'106230': slot_kinds, 'd2b00': unit_chain,
                                          '1e7810': team_hostility_wrapper(literal, 'run_160a60'),
                                          'c1e90': hostility_child_wrapper('c1e90', 'alliance_bit', literal),
                                          '160a60': engine_dispatch, 'e1b40': dimensions,
                                          '1dd9a0': vehicle_shapes,
                                          '33b590': fixed_millisecond_clock_wrapper(literal),
                                          '30bd0': normalization, 'bbe00': weapon_effect('bbe00'),
                                          'bad60': weapon_effect('bad60'),
                                          **crt_exit, **crt_angle_entries(literal=literal, ai=False),
                                          '3305b9': f'''static void run_3305b9(WorldState &s) {{
    halo2::native_tu15_crt_character_conversion::to_byte<{tag}>(s, {crt_route});
}}''',
                                          '3305e4': f'''static void run_3305e4(WorldState &s) {{
    halo2::native_tu15_crt_stdio::allocate_stream_buffer<{tag}>(s, {crt_route});
}}''',
                                          '32d0b1': f'''static void run_32d0b1(WorldState &s) {{
    halo2::native_tu15_crt_stdio::flush_character<{tag}>(s, run_332274, run_3305e4, run_330ac1, run_331900);
}}''',
                                          '332274': f'''static void run_332274(WorldState &s) {{
    halo2::native_tu15_crt_stdio::descriptor_device_flag<{tag}>(s);
}}''',
                                          '3322a0': f'''static void run_3322a0(WorldState &s) {{
    halo2::native_tu15_crt_integer::divide_unsigned_64<{tag}>(s);
}}''',
                                          '32ae00': f'''static void run_32ae00(WorldState &s) {{
    halo2::native_tu15_crt_integer::quotient_unsigned_64<{tag}>(s);
}}''',
                                          '32bde4': f'''static void run_32bde4(WorldState &s) {{
    halo2::native_tu15_crt_string::compare_bounded_utf16<{tag}>(s);
}}''',
                                          '32c075': f'''static void run_32c075(WorldState &s) {{
    halo2::native_crt_random_frame::run<{tag}>(s, run_330179);
}}''',
                                          '32ba80': f'''static void run_32ba80(WorldState &s) {{
    halo2::native_tu15_crt_stdio::format_bounded_buffer<{tag}>(s, run_32d258, run_32d0b1);
}}''',
                                          **formatter_entries, **crt_thread_wrappers, **descriptor_wrappers,
                                          **crt_time},
                                         literal=literal)
    return add_crt_exit_entries(replaced, tag, crt_route, entries), entries


def install_ai_frame_native_entries(canonical, output, *, literal):
    tag = 'true' if literal else 'false'
    decide = '''[](WorldState &state) {
        dispatch(state, 0x160a60u, 0x1e786du, false);
    }'''
    return install_complete_tu15_entries(canonical, output, 'source_run_ai_frame_tu15',
                                         {'1e7810': team_hostility_wrapper(literal, decide),
                                          'c1e90': hostility_child_wrapper('c1e90', 'alliance_bit', literal),
                                          '32a604': f'''static void run_32a604(WorldState &s) {{
    halo2::native_crt_ascii_compare::compare_current_locale<{tag}>(s, run_32d9e0,
        [](WorldState &state, std::uint32_t target, std::uint32_t site) {{
            dispatch(state, target, site, false);
        }});
}}''',
                                          '32d9e0': f'''static void run_32d9e0(WorldState &s) {{
    halo2::native_crt_ascii_compare::compare_bounded<{tag}>(s);
}}''',
                                          **crt_angle_entries(literal=literal, ai=True)},
                                         literal=literal)


def install_actor_behavior_crt_entries(canonical, output, *, literal):
    tag = 'true' if literal else 'false'
    route = '''[](WorldState &state, std::uint32_t target, std::uint32_t site) {
            dispatch(state, target, site, false);
        }'''
    calls = {
        '3334f0': f'report<{tag}>(s, {route}, native_read64, native_double_spill)',
        '33d1e8': f'default_matherr<{tag}>(s)',
        '32e9a2': f'math_errno<{tag}>(s, {route})',
        '32ecd2': f'x87_status<{tag}, false>(s)',
        '32ecdd': f'x87_status<{tag}, true>(s)',
        '32eb99': f'scale_exponent<{tag}>(s, native_read64, native_double_spill)',
        '2dbf1e': f'raise_exception<{tag}>(s, {route})',
        '32ed0d': (f'generate_status<{tag}>(s, native_extended_load, native_fldpi,\n'
                   '        native_double_spill, [](long double value, std::uint16_t &status) {\n'
                   '            return integer_spill(value, status);\n'
                   '        })'),
        '32ec1e': f'decompose<{tag}>(s, native_read64, native_double_spill, run_32eb99)',
        '32e7b5': (f'mask_exceptions<{tag}>(s, native_read64, native_double_spill,\n'
                   '        run_32ed0d, run_32ec1e)'),
        '32e511': (f'exception_record<{tag}>(s, native_read64, native_double_spill,\n'
                   '        run_32ecd2, run_32ecdd, run_2dbf1e)'),
    }
    replacements = {
        entry: f'static void run_{entry}(WorldState &s) {{\n'
               f'    halo2::native_tu15_crt_exception::{call};\n}}'
        for entry, call in calls.items()
    }
    return install_complete_tu15_entries(canonical, output, 'source_run_campaign_ai_actor_behavior_body_tu15',
                                         replacements, literal=literal)


def install_stock_hostility_children(canonical, output, *, literal):
    if 'void source_run_lens_query_tu15(' in canonical:
        return install_complete_tu15_entries(canonical, output, 'source_run_lens_query_tu15',
                                             {'c1e90': hostility_child_wrapper('c1e90', 'alliance_bit', literal)},
                                             literal=literal)
    return install_complete_tu15_entries(canonical, output, 'source_run_multiplayer_engines_tu15',
                                         {'25bc70': hostility_child_wrapper('25bc70', 'default_relationship', literal),
                                          '198680': hostility_child_wrapper('198680', 'juggernaut_relationship', literal)},
                                         literal=literal)


def install_multiplayer_crt(canonical, output, *, literal):
    public = 'source_run_multiplayer_engines_tu15'
    formatter = '32a895'
    leaves = {
        '32acd0': ('22a5c0', 'native_tu15_crt_integer::multiply_low_64'),
        '32ae70': ('22a5c0', 'native_tu15_crt_integer::quotient_signed_64'),
        '32b8c0': ('228390', 'native_crt_substring_search::run'),
        formatter: ('1562d0', 'native_tu15_crt_stdio::format_variadic_buffer'),
    }
    for source in (canonical, output):
        dispatcher = re.search(r'^static void dispatch\(WorldState &s,[^\n]+', source, re.M)
        public_entry = re.search(rf'^void {public}\(.*?^}}', source, re.M | re.S)
        for entry, (caller, _) in leaves.items():
            parent = body(source, caller, complete_cfg=True)
            if (not dispatcher or not public_entry or not parent or
                    dispatcher[0].count(f'case 0x{entry}u:run_{entry}(s);return;') != 1 or
                    public_entry[0].count(f'case 0x{entry}u:run_{entry}(s);break;') != 1 or
                    parent[0].count(f'run_{entry}(s);') != 1):
                raise ValueError(f'The MultiplayerEngines CRT entry {entry} lost its configured routes')
        if ('constexpr auto image=SourcePhysicsContactImage::TitleUpdate15;' not in public_entry[0] or
                any(f'case 0x{child}u:' in dispatcher[0] for child in ('32d258', '32d0b1'))):
            raise ValueError('The MultiplayerEngines variadic formatter lost its required TU1.5 child routes')
    tag = 'true' if literal else 'false'
    wrappers = {
        entry: f'''static void run_{entry}(WorldState &s) {{
    halo2::{kernel}<{tag}>(s);
}}'''
        for entry, (_, kernel) in leaves.items()
    }
    wrappers[formatter] = f'''static void run_32a895(WorldState &s) {{
    halo2::native_tu15_crt_stdio::format_variadic_buffer<{tag}>(s,
        [](auto &v) {{ dispatch(v, 0x32d258u, 0x32a8bfu, false); }},
        [](auto &v) {{ dispatch(v, 0x32d0b1u, 0x32a8e0u, false); }});
}}'''
    return install_complete_tu15_entries(canonical, output, public, wrappers, literal=literal)


def install_arena_crc32_table(canonical, output, *, literal):
    entry = '165700'
    update = '1656a0'
    original = body(canonical, entry, complete_cfg=True)
    current = body(output, entry, complete_cfg=True)
    raw = '986279c710acc72e495598210c0ce8540c80f9a0da02bac07ba78fff543ad3f4'
    prepared = 'b3d27209920178a466f4a9e6ff9b975104ffd10336807c97c451e6b6d74efcc0'
    if not original or not current or digest(original) != raw or digest(current) != (prepared if literal else raw):
        raise ValueError('The Arena canonical CRC table body changed')
    update_raw = 'e02c9e77fda765e302ad774d1264cc9d19055b2e2858889d0be2345f3ba37281'
    update_prepared = 'c3356e5db1a8d5a97723bc2809a29fc531009f288f52b01b65f68ca8efa307c4'
    update_current = body(output, update, complete_cfg=True)
    for source, expected in ((canonical, update_raw), (output, update_prepared if literal else update_raw)):
        parent = body(source, update, complete_cfg=True)
        dispatcher = re.search(r'^static void dispatch\(WorldState &s,[^\n]+', source, re.M)
        public = re.search(r'^void source_run_physics_game_arena_runtime\(.*?^}', source, re.M | re.S)
        if (not parent or digest(parent) != expected or not dispatcher or not public or
                parent[0].count('run_165700(s);') != 1 or
                dispatcher[0].count('run_165700(s);return;') != 1 or
                dispatcher[0].count('run_1656a0(s);return;') != 1 or
                public[0].count('case 0x165700u:run_165700(s);break;') != 1 or
                public[0].count('case 0x1656a0u:run_1656a0(s);break;') != 1 or
                source.count('case 0x165700u:return 0x166ae0u;') != 1 or
                source.count('case 0x1656a0u:return 0x166a80u;') != 1 or
                'if(image!=SourcePhysicsContactImage::MapPack11&&image!=SourcePhysicsContactImage::TitleUpdate15)' not in public[0]):
            raise ValueError('The Arena CRC image or caller route changed')
    tag = 'true' if literal else 'false'
    wrapper = f'''static void run_165700(WorldState &s) {{
    halo2::native_arena_crc32_table::run<{tag}>(s);
}}'''
    update_wrapper = f'''static void run_1656a0(WorldState &s) {{
    halo2::native_arena_crc32_update::run<{tag}>(s, run_165700);
}}'''
    include = ('#include "physics/runtime/native_tu15_arena_crc32_table.hpp"\n'
               '#include "physics/runtime/native_tu15_arena_crc32_update.hpp"\n')
    output = output[:current.start()] + wrapper + output[current.end():]
    output = include + output[:update_current.start()] + update_wrapper + output[update_current.end():]
    return output, {
        entry: dict(image='MapPack11/TitleUpdate15', original_body_sha256=raw,
                    observation_sites=23, literal_callbacks=literal),
        update: dict(image='MapPack11/TitleUpdate15', original_body_sha256=update_raw,
                     observation_sites=29, literal_callbacks=literal),
    }


def wide_copy_wrapper(literal):
    tag = 'true' if literal else 'false'
    return f'''static void run_32a8ed(WorldState &s) {{
    halo2::native_tu15_crt_stdio::copy_bounded_utf16<{tag}>(s);
}}'''


def wide_map_string_wrappers(literal):
    tag = 'true' if literal else 'false'
    calls = {
        '32a970': f'halo2::native_tu15_crt_string::length_utf16<{tag}>(s);',
        '32bdc2': f'halo2::native_crt_utf16_find::run<{tag}>(s);',
    }
    return {'32a8ed': wide_copy_wrapper(literal), **{
        entry: f'static void run_{entry}(WorldState &s) {{\n    {call}\n}}'
        for entry, call in calls.items()
    }}


def install_map_world_crt(canonical, output, *, literal):
    return install_complete_tu15_entries(canonical, output, 'source_run_map_world_support_tu15',
                                         wide_map_string_wrappers(literal), literal=literal)


BOUNDED_BYTE_PROVIDERS = (
    'source_run_startup_sound_storage_tu15', 'source_run_recorded_animation_tu15',
    'source_run_level_handles_new_map_tu15', 'source_run_physics_live_support_tu15',
    'source_run_final_startup_storage_tu15', 'source_run_render_object_startup_tu15',
    'source_run_renderer_debug_storage_tu15', 'source_run_renderer_transparent_storage_tu15',
    'source_run_ui_script_startup_tu15',
)


def install_bounded_bytes(canonical, output, *, literal):
    entry = '32a4e0'
    public = next((name for name in BOUNDED_BYTE_PROVIDERS if f'void {name}(' in canonical), None)
    if not public or not admitted(canonical, entry):
        raise ValueError('Bounded byte copy requires an authenticated TU1.5 provider')
    if literal:
        begin, end, _, _ = markers(entry)
        reference = re.compile(re.escape(begin) + r'.*?' + re.escape(end), re.S)
        ranges = reference.findall(output)
        if len(ranges) != 1 or hashlib.sha256(ranges[0].encode()).hexdigest() not in {
                '7d1a4f0fa038fb2970f82b077a391351cd8cc21202ca5c994db07288160a521d',
                '668f7a2bcd0671a90ac088be177f5b12604f0b6d204b8946ab7412393c62af2c'}:
            raise ValueError(f'{public} retained byte-copy reference changed')
        output = reference.sub('', output, count=1)
    tag = 'true' if literal else 'false'
    wrapper = f'''static void run_32a4e0(WorldState &s) {{
    halo2::native_tu15_crt_string::copy_bounded_bytes<{tag}>(s);
}}'''
    return install_complete_tu15_entries(canonical, output, public, {entry: wrapper}, literal=literal)


def install_reverse_byte_search(canonical, output, *, literal):
    entry = '32c0a0'
    public = 'source_run_campaign_completion_tu15'
    route = 'case 0x32c0a0u:run_32c0a0(s);'
    for source in (canonical, output):
        dispatcher = re.search(r'^static void dispatch\(WorldState &s,[^\n]+', source, re.M)
        public_entry = re.search(rf'^void {public}\(.*?^}}', source, re.M | re.S)
        if not dispatcher or not public_entry or any(m[0].count(route) != 1 for m in (dispatcher, public_entry)):
            raise ValueError('The CampaignCompletion reverse-byte-search routes changed')
    if literal:
        begin, end, _, _ = markers(entry)
        reference = re.compile(re.escape(begin) + r'.*?' + re.escape(end), re.S)
        ranges = reference.findall(output)
        if len(ranges) != 1 or hashlib.sha256(ranges[0].encode()).hexdigest() != \
                '0d9886e661e51e9e14f39c5d952c7edf6297bd941bfb4b4cd7e21002657dda1f':
            raise ValueError('The verified reverse-byte-search reference changed')
        output = reference.sub('', output, count=1)
    tag = 'true' if literal else 'false'
    native = f'''static void run_32c0a0(WorldState &s) {{
    halo2::native_crt_reverse_byte_search::run<{tag}>(s);
}}'''
    return install_complete_tu15_entries(canonical, output, public, {entry: native}, literal=literal)


def install_scene_placement_identity(canonical, output, *, literal):
    public = 'source_run_scene_device_constructor_tu15'
    entry = 'b9a70'
    caller_sites = {'29fb70': ('29fbbb', '29fcca'), '29fdf0': ('29fe48', '29feb3')}
    for source, prepared_literals in ((canonical, False), (output, literal)):
        target = f'0x{entry}u'
        internal_target = target if prepared_literals else f'selected({target},s.image)'
        if (source.count(f'case {target}:run_{entry}(s);break;') != 1 or
                source.count(f'if(target=={internal_target}){{run_{entry}(s);return;}}') != 1):
            raise ValueError('Scene placement identity lost its public or internal route')
        for caller, calls in caller_sites.items():
            original_caller = body(source, caller, complete_cfg=True)
            if original_caller is None or original_caller[0].count(f'run_{entry}(s);') != len(calls):
                raise ValueError(f'Scene placement identity owner changed in caller {caller}')
            for site in calls:
                address = f'0x{site}u'
                next_site = f'0x{int(site, 16) + 5:x}u'
                callback = f's.instruction_literal({address});' if prepared_literals else \
                    f'if(s.services.instruction){{s.services.instruction({address});}}'
                continuation = next_site if prepared_literals else f'selected({next_site},s.image)'
                if original_caller[0].count(f'{callback} s.push({address},{continuation});run_{entry}(s);') != 1:
                    raise ValueError(f'Scene placement identity direct call changed at {site}')
    tag = 'true' if literal else 'false'
    wrapper = f'''static void run_{entry}(WorldState &s) {{
    halo2::native_tu15_scenario_placement_identity::find<{tag}, SourcePhysicsContactImage::TitleUpdate15>(s);
}}'''
    result, receipt = install_complete_tu15_entries(canonical, output, public, {entry: wrapper}, literal=literal)
    receipt[entry].update(direct_call_sites=[site for calls in caller_sites.values() for site in calls],
                          reference_body_retained=False)
    return result, receipt


def install_scene_crt_free(canonical, output, *, literal):
    tag = 'true' if literal else 'false'
    wrapper = f'''static void run_32b479(WorldState &s) {{
    halo2::native_tu15_crt_exit::tail_free_crt_block<{tag}>(s,
        [](WorldState &state, std::uint32_t, std::uint32_t, bool) {{
            halo2::native_tu15_crt_exit::free_crt_block<{tag}, SourcePhysicsContactImage::TitleUpdate15, true>(state,
                [](WorldState &child, std::uint32_t target, std::uint32_t site) {{
                    dispatch(child, target, site, false);
                }});
        }});
}}'''
    return install_complete_tu15_entries(canonical, output, 'source_run_scene_device_constructor_tu15',
                                         {'32b479': wrapper}, literal=literal)


def install_scene_crt_array_destruction(canonical, output, *, literal):
    public = 'source_run_scene_device_constructor_tu15'
    for source, specialized in ((canonical, False), (output, literal)):
        dispatcher = re.search(r'^static void dispatch\(WorldState &s,[^\n]+', source, re.M)
        caller = body(source, '2eeff0', complete_cfg=True)
        parent = body(source, '32ce01', complete_cfg=True)
        if (dispatcher is None or caller is None or parent is None or
                caller[0].count('run_32ce01(s);') != 1 or parent[0].count('run_32ce49(s);') != 1 or
                any(source.count(f'case 0x{entry}u:run_{entry}(s);break;') != 1
                    for entry in ('32ce01', '32ce49'))):
            raise ValueError('The SceneDeviceConstructor array destructor lost its public or direct route')
        for entry in ('32ce01', '32ce49', '2e15c0'):
            operand = f'0x{entry}u' if specialized else f'selected(0x{entry}u,s.image)'
            if dispatcher[0].count(f'if(target=={operand}){{run_{entry}(s);return;}}') != 1:
                raise ValueError(f'The SceneDeviceConstructor array destructor lost {entry} dispatch')
    tag = 'true' if literal else 'false'
    route = '''[](auto &state, std::uint32_t target, std::uint32_t site) {
        dispatch(state, target, site, false);
    }'''
    wrappers = {
        '32ce01': f'''static void run_32ce01(WorldState &s) {{
    halo2::native_crt_array_destruction::destroy<{tag}>(s, {route}, run_32ce49);
}}''',
        '32ce49': f'''static void run_32ce49(WorldState &s) {{
    halo2::native_crt_array_destruction::finish<{tag}>(s, {route});
}}''',
    }
    return install_complete_tu15_entries(canonical, output, public, wrappers, literal=literal)


def install_file_seek(canonical, output, *, literal):
    public = next((entry for entry in ('source_run_network_session_startup_tu15',
                                       'source_run_multiplayer_engines_tu15')
                   if f'void {entry}(' in canonical), None)
    if public is None:
        raise ValueError('The native file seek must retain its TU1.5 provider')
    tag = 'true' if literal else 'false'
    wrapper = f'''static void run_2dc378(WorldState &s) {{
    halo2::native_tu15_crt_descriptor::seek_file_handle<{tag}>(s,
        [](WorldState &state, std::uint32_t target, std::uint32_t site) {{
            dispatch(state, target, site, false);
        }});
}}'''
    replacements = {'2dc378': wrapper}
    if public == 'source_run_network_session_startup_tu15':
        replacements['32b479'] = f'''static void run_32b479(WorldState &s) {{
    halo2::native_tu15_crt_exit::tail_free_crt_block<{tag}>(s,
        [](WorldState &state, std::uint32_t target, std::uint32_t site, bool tail) {{
            dispatch(state, target, site, tail);
        }});
}}'''
        replacements['32a8ed'] = wide_copy_wrapper(literal)
        replacements['2dc131'] = f'''static void run_2dc131(WorldState &s) {{
    halo2::native_tu15_crt_descriptor::read_file_handle<{tag}, SourcePhysicsContactImage::TitleUpdate15>(s,
        [](WorldState &state, std::uint32_t target, std::uint32_t site) {{
            dispatch(state, target, site, false);
        }});
}}'''
    return install_complete_tu15_entries(canonical, output, public, replacements, literal=literal)


def install_cache_language(canonical, output, *, literal):
    public = 'source_run_cache_startup_tu15'
    pins = {
        '33a4a6': ('ac67e60811de53bb7a77565cddc002272775d91248c4e9228b56266396d91d07',
                   'd1f6b01b5c78d6baa0b6c846019cfc8d3503a8e0086af7bca0e2b3cf7b7682b6'),
        '2e101c': ('95e8f052cd2da8a6c5e569405301f5d6cd5116f97d8f2e1ee7839ce57f3b4a12',
                   'aa851319fcb794ae047bc3d366240e1d11b60d749960b395ccd3559857e61d87'),
    }
    for source, selected in ((canonical, False), (output, literal)):
        dispatcher = re.search(r'^static void dispatch\(WorldState &s,[^\n]+', source, re.M)
        caller = body(source, '21c0a0', complete_cfg=True)
        if (dispatcher is None or not dispatcher[0].endswith('s.required(site,target,tail);}') or
                caller is None or 'run_33a4a6(' not in caller[0]):
            raise ValueError('CacheStartup language caller or dispatcher changed')
        for entry, (prepared, reference) in pins.items():
            operand = f'0x{entry}u' if selected else f'selected(0x{entry}u,s.image)'
            if (dispatcher[0].count(f'if(target=={operand}){{run_{entry}(s);return;}}') != 1 or
                    source.count(f'case 0x{entry}u:run_{entry}(s);break;') != 1):
                raise ValueError(f'CacheStartup language entry {entry} lost its route')
            if selected:
                found = body(source, entry, complete_cfg=True)
                start, end, _, _ = markers(entry)
                blocks = re.findall(re.escape(start) + r'.*?' + re.escape(end), source, re.S)
                if found is None or digest(found) != prepared or len(blocks) != 1 or \
                        hashlib.sha256(blocks[0].encode()).hexdigest() != reference:
                    raise ValueError(f'CacheStartup prepared language references for {entry} changed')
    tag = 'true' if literal else 'false'
    replacements = {
        '33a4a6': f'''static void run_33a4a6(WorldState &s) {{
    halo2::native_xbox_get_language_detail::run<{tag}>(s, run_2e101c);
}}''',
        '2e101c': f'''static void run_2e101c(WorldState &s) {{
    halo2::native_nv_setting_thunk_detail::run<{tag}>(s,
        [](WorldState &state, std::uint32_t target, std::uint32_t site, bool tail) {{
            dispatch(state, target, site, tail);
        }});
}}''',
    }
    return install_complete_tu15_entries(canonical, output, public, replacements, literal=literal)


def install_vehicle_magnification(canonical, output, *, literal):
    tag = 'true' if literal else 'false'
    wrapper = f'''static void run_106160(WorldState &s) {{
    halo2::native_weapon_magnification_detail::run_native<{tag}>(s, run_37cde8);
}}'''
    return install_complete_tu15_entries(canonical, output, 'source_run_vehicle_director_tu15',
                                         {'106160': wrapper}, literal=literal)


def install_mappack_related_object(source):
    """Bind MapPack11's linked object query from the unmodified generator input."""
    original = body(source, '106160')
    image = 'physics_contact_runtime_detail::State{m,o,shared,SourcePhysicsContactImage::MapPack11}'
    dispatcher = re.search(r'^static void dispatch\(State &s,[^\n]+', source, re.M)
    if (original is None or original[1] != 'State' or
            digest(original) != 'f33df78d1756487f249ffc7ecceaac788a21cace152db4163b1de54b0fe7d64c' or
            source.count(image) != 1 or
            source.count('case 0x106160u:run_106160(s);break;') != 1 or
            dispatcher is None or not dispatcher[0].endswith('s.required(site,target,tail); }') or
            '0xbbcb0u' in dispatcher[0] or
            body(source, 'bbcb0') is not None):
        raise ValueError('The MapPack11 DeathObjectPhases linked object owner or lookup route changed')
    include = '#include "gameplay/units/native_mappack11_related_object.hpp"\n'
    if include in source:
        raise ValueError('Expected the untouched MapPack11 DeathObjectPhases generator input')
    replacement = '''static void run_106160(State &s) {
    halo2::native_mappack11_related_object::run(s, [](State &state, std::uint32_t target, std::uint32_t site) {
        dispatch(state, target, site, false);
    });
}'''
    output = include + source[:original.start()] + replacement + source[original.end():]
    return output, dict(entry='106160', image='MapPack11', original_body_sha256=digest(original),
                        observation_sites=62, lookup='bbcb0', literal_callbacks=False)


# Owners installed by default. Each closure is now written to the code standard
# of docs/native_replacement/REMAINING_TRANSLATED_20261115.md (game logic in
# its *_systems.hpp, a thin boundary adapter in the bridge's header) and
# re-proven by tools/validate_native_frame_misc_tu15.py (2026-11-16). Bound
# after the live checks on the restored MCC cache (2026-11-16 evening): Armory
# parity in every role, and the MP and campaign verify sweep with 0
# differences; see docs/native_replacement/REMAINING_TRANSLATED_20261115.md.
BOUND = ('1306b0', 'd7230', '1eee80', '41970', '133a70', '153ba0', '131610', '14d200', 'bd460', '1ae2b0', '1ae090', '3d7e0', '16b240', '170730', '1d30f0', '1e5250', '333f0', '15c4e0', '3f3e0', 'bcfe0', '17faf0', '180520', '144bf0', '179a40', '1a8e50', '1902e0', 'b1720', '17fb60', '1d2f10', '17beb0', '165860', '157fe0', 'e9530', '10e1f0', '125790', '1e1390', '116060', 'aa200', 'aa270', 'b9390', '1751b0', 'e65a0',
         '106230', '1d9f50', '144cb0', 'bac30', '10e340', 'be7e0', 'bda50', '1ce810', '130d20', '145b70', 'e0500', 'c0700', '1eedb0', '18bbc0', 'c93d0',
         'c92c0', '1e1620', '110fc0', '1e1920', '11fa50', 'dfd20', '1a8f10', '175300',
         '175280', '175240', '1752c0', 'b16c0', '17c5c0', '1ae500', '212c70', '30c40', '11e060', 'd2330', '105950',
         '10dde0', '10b0f0', '1d3f90', '16e290', 'b8d90', 'bbff0', 'caaa0',
         '14fbc0', 'ce230', 'cfb40', '13f620', '11e780', 'e3310', '15dd10',
         'bc330', 'bbd50', '15c7f0', 'df820', '111d10',
         'c5250', '17c330', 'c9590', '1e5d60', 'ba910',
         'd2b00', '1062a0', '1cd620', '11e600', '152e00', '106040', '115ff0', '1e15d0', 'c6e50', '15b470', '1f0f90', '17e100', '161560',
         '1cee60', '144210', '1452f0', 'ba7e0', 'b92c0', 'd3a80', '31edf0', '33210c', '161530', '1d4140', '116480', 'e32c0', 'cb440',
         '172200', 'bcf70', '111f00', '140ec0', '105fd0', 'c8c20', '113c70', '1e5160',
         '1e5df0', '1cf070', '1cefb0',
         '1e5a70', 'bbf20',
         '1d4e50', '1fa110', '102910',
         '1e5f20', '1e7810', '212d40',
         '1e5e40', '1521b0', '152d60',
         'c8cf0', '1be90',
         '2a0100', '2db80', '1d3930', '1dc610', 'bc190', '10c5d0', 'dfe30', '1e5a50', '335b0', '150990', '25bc70', '226b0',
         '189f20', '158450', '25bcc0', 'd2b60', '1d9f10', '43980', '12f0c0', '118760', '1d6430', '304c50', '1582f0',
         '18a240', '171ff0', '20700', '1f33c0', 'c5170', '31500', '10db40', '2e9750',
         '243510', '16e7f0', '2e3250', '158340', '1d9080', '1d9100', '3d2b0', '1e5360', '244f80',
         '168d76', '168ded', '158790', '161610', '13da89', '1540d0', '15b620',
         '1ae5e0', '15b2d0', '154d00', '13e670', '11ef70', '1262f0', '1ae6f0', 'b95d0',
         'c9010', '1dc680', '1157d0', '153360', '2e2e30', '1edda0', '1ceb70', 'c3960', '140cf0', 'c3a20', 'be2b0', '15cab0',
         '118120', '4b150', 'c3820', '1617a0', '1a6830',
         '1718c0', '15b740', 'e53e0', 'e52d0', '113b70', '14fdc0',
         '17cd10', '1ce950', 'ba630', '1cec60', 'e06e0',
         '1cf700', '15b4d0', '1459b0', '15be80', '1181f0', 'c8e70', 'c8390', 'd35c0',
         '1601b0', '160360', '160570', '164890', '1d5970', 'cdcf0', '69ad0', '1afa90', 'e71a0',
         '1d45a0', '191130', 'be3b0', '175380', '144910', '1af970', '1d39c0', '111b10', '16bbc0',
         '16bda0', '1cebd0', '185820', '13b610', '16e510', '13dc44', '1d8b90', '1d9190', '2e9140',
         '315190', '2f20f0', '1ddea0', '168ca1', '164ef0', '164750', '17bd40', '13b6f0', '154270', '15e870', 'e79c0', '1ae7f0', '1adc90', '1770c0', '245060', 'c7dd0', '113190', '1f8710', '17c370', '1618b0', '17ead0', '14d790', 'cd4a0', '1de8e0', '1538b0', '1700e0', '14d410', '1115d0', '1adf60', '1139d0', '15d890', 'd2bd0', '4a7b0',
         '4ac20', '1efd60', '1ddbf0', 'cad60', '1e1010', '19ae70', '1ce8d0', 'e05d0',
         '106160', '1ee3d0', '2e56a0', '1e14f0',
         '116280', '2e4350', '24ffe0', '10dfa0', '13de70', 'b9460', '2aa6d0',
         'bd8b0', '4efa0', '307b50', '20fbb0', '185670', 'd05a0', 'e18d0',
         '16b4e8', 'cdf30', '185190', 'f8bd0', '1ede60', '1f9c80', 'bec50',
         '1fa510', '17c710', '1d46a0', '30a020', '2b9f0', 'df880',
         '135ea0', 'e6b30', 'e69a0', 'e5c50', 'e61e0', '14fec0', 'e58d0',
         'c3750', '31f40', '136030', '20a0b0', '20a630', '20a780', '209f40',
         '20a6e0', '20a5d0', '20a830', '17f8a0', '20b620', '20a9e0', '20acc0',
         '20cff0', '1ea090', '1e7880', '1e9460', '20beb0', '20aea0', '20a160',
         '1e96a0', '1e9560', '29a9e0', '29ab30', '213d30', '20d180', '20d2d0',
         '20b570', '29afd0',
         '20b500',
         '203b60',
         '134a50',
         '49790', '2cbd0', 'c39b0', '166c30', '31b30', '10b3d0', '166c90',
         'bd790', '30e10', 'fce50', 'b3350', '10fa30', '219080', '272200', '1296e0',
         '18b4c0', '1c7f0', '127d70', '127e00', 'c3430', '44c80', '423b0',
         '387a1a', '21f960', '228220', '127b20', '129470', '12b1c0',
         '1ecc80', '20b980', '324e60', '324f80', '179700', '2aa360', '16af0', '1c190',
         '8fdb0', '48e30', '47860', '19da10', '19da60', '878c0',
         '1263c0', '126400', '125fb0', '105420', '116790',
         '217310', '217470', 'e89b0', '1e9290', 'c29f0', 'c2550', '1f5620', 'e3e20',
         '387bb5', '3879cb', '38e71c', '33b3ac', '11f3f0', '140c80', '1e0f0',
         '21f3b0', '1293f0', '128970', '21f260', 'c2a80', 'c3300', 'c35d0',
         '22c100', '1e7710', '2b27b0', '377460', '3ec900', '1589d0',
         '1a5410', '2b2d80', '2b2da0', '2ad5b0', '38e75b', '388a1d', '38e8c9',
         '380df0', '111080', '1110d0', '1118c0', '111940',
         '13ecc0', '13f160', '2b3620',
         '11f440', '2e101c', '33a4a6', '1392b0', '21ce50', '21c0a0',
         '166ae0', '166a80', '20e90', '1fb90', '12822',
         '21feb0', '1974b0', '18ff60', '18fe80', '2290c0',
         'e7790', 'f20c0', '1d9b70', '1d9bc0', '31e690',
         '25940', '1dcd0', '1dd00', '1cd10', '14ba0', '169d0', '16a10', '128a0', '12560',
         '383d70', '383d92', '38f1f4', '38f24b', '38f378', '38f3d4', '38f443',
         '38f53e', '38a57d', '38a313', '38a603', '38e996', '12db00', '2b9450', '1055f0',
         '1d640', '1fcb0', '1fce0', '32a4e0', '1af490', '1ad4f0',
         '2531e0', '253070', '2287b0', '12a930', '12a810',
         '21f780', '21f7f0', '129b20', '220000', '220200', '127cf0', '2216d0',
         '134ad0', '20f10', '21180',
         '140e80', '359d0', '1383c0', '1cfe0', '1efd0',
         '38e53d', '38e574', '38e5ab', '38e606', '38eb16', '38ec0e', '38f395',
         '246e90', '246f30', '247090', '246cf0', '158690',
         '2db4ca', '1d6d0', '1daf0', '1df00', '1d750',
         '38ed90', '38edad', '38e484', '38f45f',
         '382360', '382380', '158900', '247020',
         '127210', '2035b0', '2035f0', '203610', '2039b0',
         '2f1da0', '2fbb10', '2fbb70', '2fc570', '2fc630', '2fc7f0',
         '315d10', '31f660', '31f810', '325af0', '383bf0', '383c00', '383c10',
         '38e0ce', '38e159',
         '383e0a', '387a9a', '38a768', '38a8a4', '38edc5', '38f05c', '38f1a6',
         'bdf70', '126850', '13e9e0', 'fd190', '13ea40', '13ead0', '10f510', '10ffd0', '13f560',
         '117560', '18c000', '18c1f0', '218070', '2180f0', '218190',
         '83050', 'b2dc0', 'd3470', 'ed500', '154c70', '19b180', '1aa2b0',
         '21fcc0', '21fd20',
         '10fa80', '10fa90', '10fb60', '10fb70', '10fc30', '10fd50', '170030', '170080', 'bc440',
         '21fd80', '21fde0', '21fed0', '21ff70', '21fa80', '21fb20',
         '2802f0', '20b20', '20990', '2e210', '179b40',
         '1f15b0', '1c5f00', '165740', '1360f0', '133760', '16d210', '16d560',
         '33785c', '33788a', '11e150', '11e180', '1d2620', '2284c0', '228540',
         '325e90', '31f720', '31f740', '31f820', '31f840', '383420', '383440', '383460',
         '1e1170', '355d0', '11f7e0', '18a2a0', '37cde8', '245400',
         '85e70', '158240', '6c190', '88470', '69220', '6c1c0', '6a8e0', '6c830', '69ff0',
         '2753c0', '274450', '274490', '1fb3c0', '26eef0', '274e30', '265620', '26efa0',
         'd3300', '110520', '110b60', '18f510', '18f7a0', '18f810', '1d4400', '21f860', '380dd0',
         'b2cd0', '11ef30', '1a6530', '1a66b0', '1a6930', '1a6a40', '24eee0', '24f090', '24f200',
         '119060', '1190d0', '119880', '119ac0', '119e70', '11a160', '11ab10',
         'f85c0', '1da710', '288e70', '305140', '30bae0', '383130', '383b30',
         '149e96', '193ed6', '23bc5b', 'cae40', '21ef20', '14bb3c', '193a4c',
         '383d40', '38c5ca', '38a9c4', '38bb54', '38bb72', '389132', '38936c', '388b72', '3891b3', '3892d0', '38afc1',
         '13b2e0', '13b320', '13fd10', '140430', '22a810', '130720', '130890', '130bd0', '130da0', '130f90',
         '2e4d60', '14ead0', '19dbf0', '19dc50', '19dd10', '6a9a0', '88c50', '15a860', '15a950', '155920',
         '2c33a0', '2c3480', '2c35e0', '2c3730', '2c3840',
         '12eb50', '1972c0', '1973e0', '2254f0', '2275a0', '227ea0', '224ec0', '1a6000', '1a59d0', '1a5960',
         '140bc0', '140910', '1a5f10', '1a6020', '32b560', '11f5e0', '127ee0', '12dad0', '1563a0', '18b5c0',
         '2131b0', '21efe0', '220550', '220ad0', '223ea0', '2247b0', '2293e0', '22c440', '53840', '54fb0',
         '55e30', '65690', '65850', '142650', '14ae25', '14ae8d', '14df40', '156320', '192931', '192b91',
         '193cd1', '1aa360', '21dcb0', '23cbf2', '33c971', '33ce8d',
         '64fd0', '12e490', '13b3c0', '13b4a0', '154f80', '155190', '191580', '191750', '191fb0', '192a41', '192ac1', '193257', '32c0a0',
         '16780', '2b480', '3b890', '3d260', '43880', '13fc50', '157e10', '171e10', '176c80', '1789f0', '17e640', '1800b0', '186cb0', '228260', '31d400',
         'be130', '11db00', '128a20', '18d1d0', '20d070', '20d0d0', '27ca60', '27f760', '2abca0', '2abea0', '2accf0', '2ad6e0', '2af4c0', '2b3e10', '2b63c0', '2b64b0', '2b6550',
         '38851e', '38a687', '38e2e0', '38ecff', '38ed2c', '38edf4', '38ee84', '38eeb5', '38eef1', '38ef59', '38efea', '38f0aa', '38f104', '38f5e2', '38f5ef', '38f66a', '38f692', '38f6f4',
         # Round 28: texture_camera_producer (14), final_startup_storage (17+10), sound_dsp_image (19), ctf_activation (20)
         '13c00', '255c0', '255e0', '256d0', '25800', '2b770', '3ea50', '14aa8c', '14cd61', '14cd8d',
         '229a90', '23590b', '2acc20', '2acc70', '137870', '149630', '149680', '1cb130', '1cfa40', '1d0250',
         '1d6ee0', '1e7d90', '1f5ea0', '208bf0', '213c00', '22c980', '22cdc0', '261a10', '265e80', '297640',
         '29be40', '3879b3', '388275', '388294', '388309', '38850a', '388576', '38dd0c', '38dd26', '38dd54',
         '38de07', '38de59', '38de81', '38df59', '38dfd2', '38dfff', '38e668', '38e6df', '38f544', '38f5f3',
         'a6780', 'b1a10', '106350', '15a500', '15a560', '15afb0', '15b3b0', '15b840', '15d750', '15f5e0',
         '160680', '160a90', '160d40', '160da0', '160e50', '160f10', '164930', '165610', '1a87c0', '1f1a60',
         # Round 29: sound_frontend_dpc (26+2), sound_sdk (29), ui_script_startup (52+12)
         '383da9', '383dce', '383dec', '38405a', '38524f', '385d69', '386905', '386eaa', '386fd1', '387ace',
         '387b67', '388915', '388978', '3890f0', '389148', '38918c', '389325', '3894e7', '38a99e', '38b2da',
         '38bf73', '38bfd8', '38cad7', '38cbb9', '38cbe8', '38cc02',
         '37da9a', '383d5f', '383f7e', '3841f0', '384212', '3842b0', '38568e', '386d4a', '3876d1', '38780a',
         '387877', '38796c', '387a32', '387baa', '3886f2', '38871c', '388817', '3888a8', '389378', '38a2dd',
         '38a33a', '38a37c', '38a407', '38a4d8', '38a988', '38a993', '38e801', '38ec8b', '38ecf7',
         '20650', '59670', '84890', '848b0', 'd7320', '11f390', '126890', '13bc10', '13bc32', '13d710',
         '13d722', '1410a7', '1410f5', '14a17d', '14a1ff', '168ba3', '16e3d0', '192380', '192a05', '19307a',
         '193b22', '193b63', '193bc3', '1976cf', '1976fe', '19e0ab', '1ab975', '1e6fb0', '2112b0', '211360',
         '212470', '2129d0', '212a20', '231048', '232a33', '23b649', '23b670', '23b813', '23b823', '23b844',
         '23b861', '23be50', '23be6b', '23c17a', '23c1ae', '23c1be', '25a71c', '25b5ca', '25d841', '25d886',
         '29ff80', '381390',
         # Round 30: vehicle_director (1), vehicle_look (1), lens_query (12), campaign_environment (18),
         #           campaign_ai_object_callbacks (22), effect_particle_frame (40 + 2 shared 1459b0/22c440)
         '247140', '18a300',
         '3803b0', '402650', '4026b0', '402710', '405560', '40b080',
         '32ea95', '32eae8', '20d60', '48af0', '20750', '2e520',
         '381010', '3811b0', '1378b0', '1378c0', '1343b0', '137800',
         '137bf0', '137c60', '137730', '1378e0', '137ac0', '14de90',
         '1310f0', '1329b0', '132cd0', '1330e0', '1336c0', '1338f0',
         '267a40', '1b92d0', '1bec60', 'ce260', 'e77d0', '268490',
         '268810', '268880', '268a70', '268ae0', '269940', '269a60',
         '269b60', '269bf0', '269ca0', '2a7450', '271790', '2a74c0',
         '268510', '268140', '268bb0', '268fa0',
         '22ac50', '22ac60', '22ac70', '22ac80', '22acc0', '22acd0',
         '22b6e0', '22b6f0', '22b700', '22ad20', '22ad30', '22ad40',
         '22ad50', '22b750', '22b760', '22b780', '22c480',
         '17ba10', '148de0', '17de10', '16e940', '178290', '2502b0',
         '250310', '2501c0', '380e70', '2c4110', '250380', '250220',
         '11f9c0', '177fa0', '17ba50', '177020', '178920', '1458a0',
         '17e160', '2c3e30', '252100', '230b10', '250450',
         # Round 31: constraint_instance (3), campaign_dof_recipe (3 + 1 shared 37cde8),
         #           light_portal (26), collision_query (32 + 4 cross-unit copies)
         '2fbba0', '2fbec0', '308ca0',
         '21a60', '33216d', '37ce0c',
         '1769f0', '1761b0', '30d80', '176990', '1761e0', '175f00', '176720', '242fa0',
         '175a10', '242e70', '135410', '243040', '135290', '2435a0', '121fb0', '175d40',
         '1767a0', '175f90', '175ad0', '243720', '31650', '243140', '1756a0', '1763b0',
         '122640', '1677b0',
         '325d80', '303ea0', '2f1930', '2fc690', '2f70d0', '2fc5d0', '3040d0', '3039b0',
         '303e20', '303930', '303da0', '304c90', '2f7480', '304ac0', '1ce2c0', '2f6ca0',
         '2ebbe0', '2ebc70', '2f3190', '2f9d70', '303a30', '303f80', '2f4880', '2f4580',
         '2fc3e0', '2f1590', '2f3260', '2f4690', '2fc150', '2f4de0', '2f3de0', '2ee660',
         # Round 32: source_object_loop_audio (22) + source_campaign_camera (28)
         '11e720', '129170', '129dd0', '144ff0', '157010', '157220', '158560', '16edd0', '16f110', '16f150',
         '16f550', '16f5a0', '16f6a0', '16fd40', '16fe00', '171a50', '1720e0', '1723d0', '172cf0', '172d70',
         '173050', '173250', '173490', '173a10', '173a60', '173bd0', '173e30', '174690', '174b60', '18b580',
         '18d390', '18d3d0', '18d5a0', '18d960', '18dc70', '18e970', '18ed80', '18ee50', '18f900', '18f9b0',
         '18ffb0', '190460', '1904d0', '190a80', '220640', '220c60', '223da0', '226370', '22c560', '3f440',
         )

def _movement_module(name):
    # This installer is also imported by path with no tools directory on sys.path.
    spec = importlib.util.spec_from_file_location(name, Path(__file__).with_name(name + '.py'))
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


MOVEMENT_RESUME = {}
for _module in ('native_frame_move_11ece0', 'native_frame_move_unit', 'native_frame_move_queries',
                'native_frame_animation', 'native_frame_move_services', 'native_frame_update_axes',
                'native_frame_animation_queries', 'native_frame_update_queries', 'native_frame_display',
                'native_frame_player_commands', 'native_frame_update_motion', 'native_frame_update_common',
                'native_frame_control_projection', 'native_frame_update_actions',
                'native_frame_prediction'):
    _provider = _movement_module(_module)
    _entries = _provider.owners()
    if OWNERS.keys() & _entries.keys() or not _provider.RESUME.keys() <= _entries.keys():
        raise ValueError(f'Inconsistent TU1.5 movement entry in {_module}')
    MOVEMENT_RESUME.update(dict.fromkeys(_provider.RESUME, _provider.resume_labels))
    OWNERS.update(_entries)
    BOUND += tuple(_entries)


PICKUP_QUERY_INCLUDE = '#include "gameplay/units/native_tu15_pickup_queries.hpp"\n'
PICKUP_QUERIES = {
    'cf060': ('carried_powerup', '17e4346ce6dda6b2f96dc2f80a2936a60345c9b8458c8f53026ef0a8232007e9'),
    '13b360': ('deferred_session', '2b70dc0dc5c73750b5a7b1acdf078d82b428ea09ec7bec1a0f2609ffb6978622'),
}


def install_pickup_queries(canonical, output):
    if ('void source_run_multiplayer_engines_tu15(' not in canonical or
            PICKUP_QUERY_INCLUDE in output):
        return output, []
    if canonical.count('constexpr auto image=SourcePhysicsContactImage::TitleUpdate15;') != 1:
        raise ValueError('Multiplayer pickup query image changed')
    for entry, (query, pin) in PICKUP_QUERIES.items():
        original, prepared = body(canonical, entry), body(output, entry)
        if (not original or not prepared or prepared[1] != 'WorldState' or
                hashlib.sha256(original[0].replace(original[1] + ' &s', 'STATE &s').encode()).hexdigest() != pin or
                canonical.count(f'case 0x{entry}u:run_{entry}(s);return;') != 1 or
                canonical.count(f'case 0x{entry}u:run_{entry}(s);break;') != 1):
            raise ValueError(f'Multiplayer pickup query {entry} body or route changed')
        native = (f'static void run_{entry}(WorldState &s) {{\n'
                  f'    halo2::native_pickup_queries_detail::{query}(s);\n'
                  '}')
        output = output[:prepared.start()] + native + output[prepared.end():]
    return PICKUP_QUERY_INCLUDE + output, list(PICKUP_QUERIES)


STOCK_MULTIPLAYER_TICK_INCLUDE = '#include "gameplay/multiplayer/native_tu15_stock_multiplayer_tick.hpp"\n'
STOCK_MULTIPLAYER_TICK_PIN = '05765dc6035eb216378732d45a7feec62841e0c26f6c8422880fa2599f7e18be'


def install_stock_multiplayer_tick(canonical, output):
    if ('void source_run_multiplayer_engines_tu15(' not in canonical or
            STOCK_MULTIPLAYER_TICK_INCLUDE in output):
        return output, []
    owner, prepared = body(canonical, '15eba0'), body(output, '15eba0')
    if (not owner or not prepared or prepared[1] != 'WorldState' or digest(owner) != STOCK_MULTIPLAYER_TICK_PIN or
            canonical.count('constexpr auto image=SourcePhysicsContactImage::TitleUpdate15;') != 1 or
            canonical.count('case 0x15eba0u:run_15eba0(s);break;') != 1):
        raise ValueError('Stock multiplayer tick 15EBA0 body or export changed')
    original_prefix = owner[0].split('source_observe_gameplay_fade_tu15(s.memory,0u,s.save());', 1)[0]
    for child in re.findall(r'run_([0-9a-f]+)\(s\);', original_prefix):
        if canonical.count(f'case 0x{child}u:run_{child}(s);return;') != 1:
            raise ValueError(f'Stock multiplayer tick 15EBA0 child {child} dispatch changed')

    text = prepared[0]
    continuation = re.search(r'(?m)^(?=[^\n]*instruction(?:_literal)?\(0x15ed59u\))', text)
    if not continuation or text.count('L15ef91:') != 1:
        raise ValueError('Stock multiplayer tick 15EBA0 continuations changed')
    text = text[:continuation.start()] + 'L15ed59: ' + text[continuation.start():]
    start = text.index('{') + 1
    prefix = (
        '\n    using halo2::native_stock_multiplayer_tick::Resume;\n'
        '    switch (halo2::native_stock_multiplayer_tick::run(s, [](auto &v, std::uint32_t target, std::uint32_t site) {\n'
        '        dispatch(v, target, site, false);\n'
        '    })) {\n'
        '    case Resume::finish: goto L15ef91;\n'
        '    case Resume::fade: goto L15ed59;\n'
        '    case Resume::reference: break;\n'
        '    }')
    output = output[:prepared.start()] + text[:start] + prefix + text[start:] + output[prepared.end():]
    return STOCK_MULTIPLAYER_TICK_INCLUDE + output, ['15eba0']


AMMO_TRANSFER_INCLUDE = '#include "gameplay/weapons/native_tu15_ammo_pickup_104d30.hpp"\n'
AMMO_TRANSFER_PIN = '5a1c745fd5e9415be62101b8be29c19da5cb283cc0c5e19a21442490d4b1f518'


def install_ammo_transfer(canonical, output):
    if ('void source_run_multiplayer_engines_tu15(' not in canonical or
            AMMO_TRANSFER_INCLUDE in output):
        return output, []
    owner, prepared = body(canonical, '104d30'), body(output, '104d30')
    if (not owner or not prepared or prepared[1] != 'WorldState' or
            hashlib.sha256(owner[0].replace(owner[1] + ' &s', 'STATE &s').encode()).hexdigest() != AMMO_TRANSFER_PIN or
            canonical.count('constexpr auto image=SourcePhysicsContactImage::TitleUpdate15;') != 1):
        raise ValueError('Multiplayer ammunition owner 104D30 or its image changed')

    if (canonical.count('case 0x104d30u:run_104d30(s);return;') != 1 or
            canonical.count('case 0x104d30u:run_104d30(s);break;') != 1 or
            not body(canonical, 'b2ad0')):
        raise ValueError('Multiplayer ammunition owner 104D30 route changed')
    native = ('static void run_104d30(WorldState &s) {\n'
              '    halo2::native_ammo_pickup_detail::MagazineTransfer transfer{s};\n'
              '    if (!transfer.prepare()) {\n'
              '        transfer.finish(false);\n'
              '        return;\n'
              '    }\n'
              '    if (transfer.run() == halo2::native_ammo_pickup_detail::Resume::restore) {\n'
              '        transfer.finish(true);\n'
              '        return;\n'
              '    }\n'
              '    transfer.publish([](auto &v, std::uint32_t target, std::uint32_t site) {\n'
              '        switch (target) {\n'
              '        case 0x106710u: halo2::native_ammo_pickup_detail::source_weapon_retention_flags(v); break;\n'
              '        case 0xb2ad0u: run_b2ad0(v); break;\n'
              '        default: dispatch(v, target, site, false); break;\n'
              '        }\n'
              '    });\n'
              '}')
    output = output[:prepared.start()] + native + output[prepared.end():]
    return AMMO_TRANSFER_INCLUDE + output, ['104d30']


AMMUNITION_EVENT_INCLUDE = '#include "gameplay/weapons/native_tu15_ammunition_event_b2ad0.hpp"\n'
AMMUNITION_EVENT_PIN = '7ef6837bf2b55e19d2925224052572f9e4c62f298cd77a1d8e4253ad46cd2345'


def install_ammunition_event(canonical, output):
    if ('void source_run_multiplayer_engines_tu15(' not in canonical or
            AMMUNITION_EVENT_INCLUDE in output):
        return output, []
    owner, prepared = body(canonical, 'b2ad0'), body(output, 'b2ad0')
    if (not owner or not prepared or prepared[1] != 'WorldState' or
            hashlib.sha256(owner[0].replace(owner[1] + ' &s', 'STATE &s').encode()).hexdigest() != AMMUNITION_EVENT_PIN or
            canonical.count('constexpr auto image=SourcePhysicsContactImage::TitleUpdate15;') != 1 or
            canonical.count('case 0xb2ad0u:run_b2ad0(s);return;') != 1 or
            canonical.count('case 0xb2ad0u:run_b2ad0(s);break;') != 1):
        raise ValueError('Multiplayer ammunition publication owner B2AD0 changed')
    native = ('static void run_b2ad0(WorldState &s) {\n'
              '    halo2::native_ammunition_event_detail::AmmunitionEvent{s}.run(\n'
              '        [](auto &v, std::uint32_t target, std::uint32_t site) { dispatch(v, target, site, false); });\n'
              '}')
    output = output[:prepared.start()] + native + output[prepared.end():]
    return AMMUNITION_EVENT_INCLUDE + output, ['b2ad0']


GAME_EVENT_ROUTER_INCLUDE = '#include "gameplay/multiplayer/native_tu15_game_event_router_b8180.hpp"\n'
GAME_EVENT_ROUTER_PIN = '4fa753443ba1c11448ebfacbc95399e93d266975a5a9a3febc971f5d71cc6bb6'


def install_game_event_router(canonical, output):
    if ('void source_run_combat_action_tu15(' not in canonical or
            GAME_EVENT_ROUTER_INCLUDE in output):
        return output, []
    owner, prepared = body(canonical, 'b8180'), body(output, 'b8180')
    if (not owner or not prepared or prepared[1] != 'WorldState' or
            hashlib.sha256(owner[0].replace(owner[1] + ' &s', 'STATE &s').encode()).hexdigest() != GAME_EVENT_ROUTER_PIN or
            canonical.count('constexpr auto image=SourcePhysicsContactImage::TitleUpdate15;') != 1 or
            canonical.count('case 0xb8180u:run_b8180(s);break;') != 1 or
            canonical.count('if(target==selected(0xb8180u,s.image)){run_b8180(s);return;}') != 1 or
            any(body(canonical, child) for child in ('afb30', 'afb80'))):
        raise ValueError('Combat event router B8180 body, image, or entry changed')
    resolver = re.search(r'^std::uint32_t selected\(.*$', canonical, re.M)
    operands = set(re.findall(r'selected\((0x[0-9a-f]+u),s\.image\)', owner[0]))
    if not resolver or any(f'case {op}:return {op};' not in resolver[0] for op in operands):
        raise ValueError('Combat event router B8180 operands changed')
    native = ('static void run_b8180(WorldState &s) {\n'
              '    halo2::native_game_event_router_detail::EventRouter{s}.run(\n'
              '        [](auto &v, std::uint32_t target, std::uint32_t site) {\n'
              '            switch (target) {\n'
              '            case 0xafb30u: halo2::native_game_event_router_detail::recipient_entity<true>(v); break;\n'
              '            case 0xafb80u: halo2::native_game_event_router_detail::recipient_entity<false>(v); break;\n'
              '            default: dispatch(v, target, site, false); break;\n'
              '            }\n'
              '        });\n'
              '}')
    output = output[:prepared.start()] + native + output[prepared.end():]
    return GAME_EVENT_ROUTER_INCLUDE + output, ['b8180']


PEER_IDENTITY_LOOKUP_INCLUDE = '#include "gameplay/multiplayer/native_tu15_peer_identity_lookup_877c0.hpp"\n'
PEER_IDENTITY_LOOKUP_PIN = '3a786cc689362430d7abdc130aca0898dc472022908fb66ca0c62dfdc4bd1a18'
# The translation splitter uses the canonical CFG footer to delimit each
# WorldState body. Whole-owner adapters return before that sentry.
PARTITIONED_NATIVE_OWNER_END = (
    '    return;\n'
    'throw std::runtime_error("Original solver fell outside authenticated CFG");\n'
    '}')


FTOL2_INCLUDE = '#include "physics/runtime/native_crt_ftol2.hpp"\n'
FTOL2_PROVIDERS = {
    'ai_frame': 'tracked_explicit',
    'combat_action': 'tracked',
    'lens_flare': 'tracked',
    'lens_query': 'tracked',
    'physics_live_support': 'untracked',
    'shadow_frame': 'tracked_explicit',
}
FTOL2_PINS = {
    'tracked': (
        'a986de85270b3abd08af1de2d4263b7c734a2cfc7d474e75e05955c08b7778ac',
        '55f7f2f055ade9841a03bb2e4921c464476b63115515f2154238320c5659c918',
        'StoreRounding',
    ),
    'tracked_explicit': (
        '27ecb2521416216d1c5774536ebfec6cce41d13d2fde473aeba92b3e80b7e265',
        'ef7a3e9f2e7ad040f3327b8090c85e0dbfabd44115890248ff01a05a949dff17',
        'StoreRounding',
    ),
    'untracked': (
        'f2d0eed9f8a02e38dfc7e0c94fb57c9dac1dfe681e383a58f55f4c6ea49e7c8d',
        '5cd177be5af8c0dbd7fc4873d35e8d103cde012225670242b840d10cc9bed5f9',
        'UntrackedStores',
    ),
}


def install_ftol2(canonical, output, *, literal):
    from native_live_support_leaves_replacements import identity_operands

    providers = [name for name in FTOL2_PROVIDERS if f'\nvoid source_run_{name}_tu15(' in canonical]
    if not providers:
        return output, {}
    if len(providers) != 1:
        raise ValueError('Expected one TU1.5 CRT float-to-int64 provider')
    provider = providers[0]
    public = re.search(r'^void source_run_' + provider + r'_tu15\(.*?^}', canonical, re.M | re.S)
    original = body(canonical, '32cc0c', complete_cfg=True)
    prepared = body(output, '32cc0c', complete_cfg=True)
    raw, folded, policy = FTOL2_PINS[FTOL2_PROVIDERS[provider]]
    if (public is None or 'constexpr auto image=SourcePhysicsContactImage::TitleUpdate15;' not in public[0] or
            public[0].count('case 0x32cc0cu:run_32cc0c(s);break;') != 1 or
            original is None or digest(original) != raw or not identity_operands(canonical, original) or
            prepared is None or digest(prepared) != (folded if literal else raw)):
        raise ValueError(f'The {provider} CRT float-to-int64 body or route drifted')

    tag = 'true' if literal else 'false'
    native = (f'static void run_32cc0c({prepared[1]} &s) {{\n'
              f'    halo2::native_crt_ftol2::run<{tag}, halo2::native_crt_ftol2::X87Status::{policy}>(s);\n'
              + PARTITIONED_NATIVE_OWNER_END)
    output = output[:prepared.start()] + native + output[prepared.end():]
    if FTOL2_INCLUDE not in output:
        output = FTOL2_INCLUDE + output
    return output, {'32cc0c': dict(entry='32cc0c', image='TitleUpdate15', original_body_sha256=raw,
                                   observation_sites=37, literal_callbacks=literal, x87_status=policy)}


def install_peer_identity_lookup(canonical, output):
    if ('void source_run_physics_live_support_tu15(' not in canonical or
            PEER_IDENTITY_LOOKUP_INCLUDE in output):
        return output, []
    owner, prepared = body(canonical, '877c0'), body(output, '877c0')
    if (not owner or not prepared or prepared[1] != 'WorldState' or
            hashlib.sha256(owner[0].replace(owner[1] + ' &s', 'STATE &s').encode()).hexdigest() != PEER_IDENTITY_LOOKUP_PIN or
            canonical.count('constexpr auto image=SourcePhysicsContactImage::TitleUpdate15;') != 1 or
            canonical.count('case 0x877c0u:run_877c0(s);break;') != 1 or
            canonical.count('case 0x877c0u:run_877c0(s);return;') != 1):
        raise ValueError('Live connection identity owner 877C0 changed')
    native = ('static void run_877c0(WorldState &s) {\n'
              '    halo2::native_peer_identity_lookup_detail::PeerIdentityLookup{s}.run();\n'
              + PARTITIONED_NATIVE_OWNER_END)
    output = output[:prepared.start()] + native + output[prepared.end():]
    return PEER_IDENTITY_LOOKUP_INCLUDE + output, ['877c0']


SESSION_RECIPIENT_ITERATOR_INCLUDE = '#include "gameplay/multiplayer/native_tu15_session_recipient_iterator_6a890.hpp"\n'
GAME_EVENT_PACKET_INCLUDE = '#include "gameplay/multiplayer/native_tu15_game_event_packet_8f310.hpp"\n'
SESSION_RECIPIENT_ITERATOR_PINS = {
    'void source_run_physics_live_support_tu15(': 'bd7b7441c139aaa3c51ae40ec6f632c618fdb461fb32c4db49ae5194351894e3',
    'void source_run_player_departure_tu15(': '84b70c31ea039b24e253b6d3ea8c062e3c8f02768d6ba479573ada07dc7838de',
}
GAME_EVENT_PACKET_PIN = 'c218ff9d83481e17b3fd0b208f2494cf1f48cbdc1dc3af7b5df459bfe32a69c1'


def install_game_event_packet(canonical, output):
    for unit, pin in SESSION_RECIPIENT_ITERATOR_PINS.items():
        if unit in canonical:
            break
    else:
        return output, []
    if SESSION_RECIPIENT_ITERATOR_INCLUDE in output:
        return output, []
    owner, prepared = body(canonical, '6a890'), body(output, '6a890')
    live = unit == 'void source_run_physics_live_support_tu15('
    dispatch = ('case 0x6a890u:run_6a890(s);return;' if live else
                'if(target==selected(0x6a890u,s.image)){run_6a890(s);return;}')
    if (not owner or not prepared or prepared[1] != 'WorldState' or digest(owner) != pin or
            canonical.count('constexpr auto image=SourcePhysicsContactImage::TitleUpdate15;') != 1 or
            canonical.count('case 0x6a890u:run_6a890(s);break;') != 1 or canonical.count(dispatch) != 1):
        raise ValueError('TU1.5 session recipient iterator 6A890 changed')
    iterator = ('static void run_6a890(WorldState &s) {\n'
                '    halo2::native_session_recipient_iterator_detail::next_recipient(s);\n'
                + PARTITIONED_NATIVE_OWNER_END)
    output = SESSION_RECIPIENT_ITERATOR_INCLUDE + output[:prepared.start()] + iterator + output[prepared.end():]
    if not live:
        return output, ['6a890']

    owner, prepared = body(canonical, '8f310'), body(output, '8f310')
    if (not owner or not prepared or prepared[1] != 'WorldState' or digest(owner) != GAME_EVENT_PACKET_PIN or
            canonical.count('case 0x8f310u:run_8f310(s);break;') != 1 or
            canonical.count('case 0x8f310u:run_8f310(s);return;') != 1):
        raise ValueError('TU1.5 live event packet owner 8F310 changed')
    packet = ('static void run_8f310(WorldState &s) {\n'
              '    halo2::native_game_event_packet_detail::EventPacket{s}.run(\n'
              '        [](auto &v) { run_8dc00(v); },\n'
              '        [](auto &v) { run_8eef0(v); },\n'
              '        [](auto &v, auto target) { dispatch(v, target, 0x8f432u, false); },\n'
              '        [](auto &v) { run_8dd30(v); },\n'
              '        [](auto &v) { run_8dc80(v); });\n'
              + PARTITIONED_NATIVE_OWNER_END)
    output = output[:prepared.start()] + packet + output[prepared.end():]
    return GAME_EVENT_PACKET_INCLUDE + output, ['6a890', '8f310']


GAME_EVENT_PUBLISHER_INCLUDE = '#include "gameplay/multiplayer/native_tu15_game_event_publisher_b8050.hpp"\n'
GAME_EVENT_PUBLISHER_PIN = '80d34e19f56b68e2052c832b01c7b20d1f534527de40b1f0be2c9ac505b3785c'


def install_game_event_publisher(canonical, output):
    if 'void source_run_physics_live_support_tu15(' not in canonical or GAME_EVENT_PUBLISHER_INCLUDE in output:
        return output, []
    original, prepared = body(canonical, 'b8050'), body(output, 'b8050')
    if (not original or digest(original) != GAME_EVENT_PUBLISHER_PIN or not prepared or
            prepared[1] != 'WorldState' or PEER_IDENTITY_LOOKUP_INCLUDE not in output or
            GAME_EVENT_PACKET_INCLUDE not in output or
            canonical.count('case 0xb8050u:run_b8050(s);break;') != 1 or
            canonical.count('case 0xb8050u:run_b8050(s);return;') != 1 or
            any(prepared[0].count(f'run_{name}(s);') != 1 for name in ('afb30', 'afb80', '877c0', '8f310'))):
        raise ValueError('Live event publisher B8050 owner or provider edge changed')
    native = '''static void run_b8050(WorldState &s) {
    halo2::native_game_event_publisher_detail::EventPublisher{s}.run(
        [](auto &v) { run_877c0(v); },
        [](auto &v) { run_8f310(v); });
''' + PARTITIONED_NATIVE_OWNER_END
    return (GAME_EVENT_PUBLISHER_INCLUDE + output[:prepared.start()] + native + output[prepared.end():],
            ['b8050'])


GAME_EVENT_ALLOCATION_INCLUDE = '#include "gameplay/multiplayer/native_tu15_game_event_allocation.hpp"\n'
GAME_EVENT_ALLOCATION_PINS = {
    '8dc00': ('bb927635fb002e39d59648b0a29a71eb4a467311e72978e9954004966afee8e3', 'allocate_record'),
    '8eef0': ('080afcd2783a3357169206639fbb4aa64fb5293f9b7d99d585db2222aac46221', 'copy_payload'),
}


def install_game_event_allocation(canonical, output):
    if ('void source_run_physics_live_support_tu15(' not in canonical or
            GAME_EVENT_ALLOCATION_INCLUDE in output):
        return output, []
    if canonical.count('constexpr auto image=SourcePhysicsContactImage::TitleUpdate15;') != 1:
        raise ValueError('TU1.5 live game event allocator image changed')
    for entry, (pin, operation) in GAME_EVENT_ALLOCATION_PINS.items():
        owner, prepared = body(canonical, entry), body(output, entry)
        if (not owner or not prepared or prepared[1] != 'WorldState' or digest(owner) != pin or
                canonical.count(f'case 0x{entry}u:run_{entry}(s);break;') != 1 or
                canonical.count(f'case 0x{entry}u:run_{entry}(s);return;') != 1):
            raise ValueError(f'TU1.5 game event allocation owner {entry} changed')
        native = (f'static void run_{entry}(WorldState &s) {{\n'
                  f'    halo2::native_game_event_allocation_detail::EventAllocation{{s}}.{operation}(\n'
                  '        [](auto &v, auto target, auto site) { dispatch(v, target, site, false); });\n'
                  + PARTITIONED_NATIVE_OWNER_END)
        output = output[:prepared.start()] + native + output[prepared.end():]
    return GAME_EVENT_ALLOCATION_INCLUDE + output, list(GAME_EVENT_ALLOCATION_PINS)


GAME_EVENT_PUBLICATION_INCLUDE = '#include "gameplay/multiplayer/native_tu15_game_event_publication_8dd30.hpp"\n'
GAME_EVENT_PUBLICATION_PIN = '7c0e3fa4a21bc3b7eec47b7c4dcda87c198cfa0479e91e1ab4171331e78821fc'


def install_game_event_publication(canonical, output):
    if ('void source_run_physics_live_support_tu15(' not in canonical or
            GAME_EVENT_PUBLICATION_INCLUDE in output):
        return output, []
    owner, prepared = body(canonical, '8dd30'), body(output, '8dd30')
    if (not owner or not prepared or prepared[1] != 'WorldState' or
            digest(owner) != GAME_EVENT_PUBLICATION_PIN or
            canonical.count('constexpr auto image=SourcePhysicsContactImage::TitleUpdate15;') != 1 or
            canonical.count('case 0x8dd30u:run_8dd30(s);break;') != 1 or
            canonical.count('case 0x8dd30u:run_8dd30(s);return;') != 1):
        raise ValueError('TU1.5 game event publication owner 8DD30 changed')
    native = ('static void run_8dd30(WorldState &s) {\n'
              '    halo2::native_game_event_publication_detail::EventPublication{s}.run(\n'
              '        [](auto &v) { run_33b590(v); },\n'
              '        [](auto &v, auto target, auto site) { dispatch(v, target, site, false); });\n'
              + PARTITIONED_NATIVE_OWNER_END)
    output = output[:prepared.start()] + native + output[prepared.end():]
    return GAME_EVENT_PUBLICATION_INCLUDE + output, ['8dd30']


EVENT_WORLD_CLEANUP_INCLUDE = '#include "gameplay/multiplayer/native_tu15_event_world_cleanup_8f2a0.hpp"\n'


def install_event_world_cleanup(canonical, output):
    if ('void source_run_physics_live_support_tu15(' not in canonical or
            EVENT_WORLD_CLEANUP_INCLUDE in output):
        return output, []
    # 8DD30's 8DD9E virtual dispatch resolves original event-world vtable
    # 45CB40 +0C to 8F2A0. The generated unit has no body for that target.
    declaration = 'static void run_8f310(WorldState &);'
    if (GAME_EVENT_PUBLICATION_INCLUDE not in output or
            canonical.count('constexpr auto image=SourcePhysicsContactImage::TitleUpdate15;') != 1 or
            re.search(r'\brun_8f2a0\b|case 0x8f2a0u:', output) or
            canonical.count(declaration) != 1 or output.count(declaration) != 1):
        raise ValueError('TU1.5 event-world cleanup owner 8F2A0 route changed')
    output = output.replace(declaration, 'static void run_8f2a0(WorldState &);\n' + declaration, 1)
    # Resolve the authenticated edge in the publisher. Other owners pin the
    # shared generated dispatcher and continue to use its exported services.
    publisher = body(output, '8dd30')
    call = '[](auto &v, auto target, auto site) { dispatch(v, target, site, false); });'
    if not publisher or publisher[0].count(call) != 1:
        raise ValueError('TU1.5 publisher cleanup call placement changed')
    dispatch_cleanup = ('[](auto &v, auto target, auto site) {\n'
                        '            if (site == 0x8dd9eu && target == 0x8f2a0u)\n'
                        '                run_8f2a0(v);\n'
                        '            else\n'
                        '                dispatch(v, target, site, false);\n'
                        '        });')
    output = output[:publisher.start()] + publisher[0].replace(call, dispatch_cleanup) + output[publisher.end():]
    prepared = body(output, '8f310')
    if not prepared or prepared[1] != 'WorldState':
        raise ValueError('TU1.5 event-world cleanup owner 8F2A0 placement changed')
    native = ('static void run_8f2a0(WorldState &s) {\n'
              '    halo2::native_event_world_cleanup_detail::EventWorldCleanup{s}.run(\n'
              '        [](auto &v, auto target, auto site) { dispatch(v, target, site, false); });\n'
              + PARTITIONED_NATIVE_OWNER_END + '\n\n')
    return EVENT_WORLD_CLEANUP_INCLUDE + output[:prepared.start()] + native + output[prepared.start():], ['8f2a0']


REPLICATION_ALLOCATOR_INFO_INCLUDE = '#include "gameplay/multiplayer/native_tu15_replication_allocator_info.hpp"\n'


def install_replication_allocator_info(canonical, output):
    if ('void source_run_physics_live_support_tu15(' not in canonical or
            REPLICATION_ALLOCATOR_INFO_INCLUDE in output):
        return output, []
    declaration = 'static void run_33b590(WorldState &);'
    if (EVENT_WORLD_CLEANUP_INCLUDE not in output or
            canonical.count('constexpr auto image=SourcePhysicsContactImage::TitleUpdate15;') != 1 or
            re.search(r'\brun_334070\b|\brun_335ef0\b', output) or
            canonical.count(declaration) != 1 or output.count(declaration) != 1):
        raise ValueError('TU1.5 replication allocator information owner 334070 route changed')
    output = output.replace(declaration, 'static void run_334070(WorldState &);\n' + declaration, 1)
    publisher = body(output, '8dd30')
    fallback = '            else\n                dispatch(v, target, site, false);'
    if not publisher or publisher[0].count(fallback) != 1:
        raise ValueError('TU1.5 publisher information call placement changed')
    route = ('            else if ((site == 0x8dde2u || site == 0x8de13u) && target == 0x334070u)\n'
             '                run_334070(v);\n')
    output = output[:publisher.start()] + publisher[0].replace(fallback, route + fallback) + output[publisher.end():]
    prepared = body(output, '33b590')
    if not prepared or prepared[1] != 'WorldState':
        raise ValueError('TU1.5 replication allocator information owner 334070 placement changed')
    native = ('static void run_334070(WorldState &s) {\n'
              '    halo2::native_replication_allocator_info_detail::AllocatorInformation{s}.run(\n'
              '        [](auto &v, auto target, auto site) { dispatch(v, target, site, false); });\n'
              + PARTITIONED_NATIVE_OWNER_END + '\n\n')
    return REPLICATION_ALLOCATOR_INFO_INCLUDE + output[:prepared.start()] + native + output[prepared.start():], ['334070', '335ef0']


REPLICATION_BLOCK_LOOKUP_INCLUDE = '#include "gameplay/multiplayer/native_tu15_replication_block_lookup_337950.hpp"\n'


def install_replication_block_lookup(canonical, output):
    if ('void source_run_physics_live_support_tu15(' not in canonical or
            REPLICATION_BLOCK_LOOKUP_INCLUDE in output):
        return output, []
    declaration = 'static void run_33b590(WorldState &);'
    if (REPLICATION_ALLOCATOR_INFO_INCLUDE not in output or
            canonical.count('constexpr auto image=SourcePhysicsContactImage::TitleUpdate15;') != 1 or
            re.search(r'\brun_337950\b', output) or
            canonical.count(declaration) != 1 or output.count(declaration) != 1):
        raise ValueError('TU1.5 replication block lookup owner 337950 route changed')
    output = output.replace(declaration, 'static void run_337950(WorldState &);\n' + declaration, 1)
    caller = body(output, '334070')
    call = '[](auto &v, auto target, auto site) { dispatch(v, target, site, false); });'
    if not caller or caller[0].count(call) != 1:
        raise ValueError('TU1.5 replication block lookup call placement changed')
    route = ('[](auto &v, auto target, auto site) {\n'
             '            if ((site == 0x335f1bu || site == 0x335f32u) && target == 0x337950u)\n'
             '                run_337950(v);\n'
             '            else\n'
             '                dispatch(v, target, site, false);\n'
             '        });')
    output = output[:caller.start()] + caller[0].replace(call, route) + output[caller.end():]
    prepared = body(output, '33b590')
    if not prepared or prepared[1] != 'WorldState':
        raise ValueError('TU1.5 replication block lookup owner 337950 placement changed')
    native = ('static void run_337950(WorldState &s) {\n'
              '    halo2::native_replication_block_lookup_detail::BlockLookup{s}.run(\n'
              '        [](auto &v, auto target, auto site) { dispatch(v, target, site, false); });\n'
              + PARTITIONED_NATIVE_OWNER_END + '\n\n')
    return REPLICATION_BLOCK_LOOKUP_INCLUDE + output[:prepared.start()] + native + output[prepared.start():], ['337950', '339240', '2dc124']


REPLICATION_DESCRIPTOR_HASH_INCLUDE = '#include "gameplay/multiplayer/native_tu15_replication_descriptor_hash.hpp"\n'


def install_replication_descriptor_hash(canonical, output):
    if ('void source_run_physics_live_support_tu15(' not in canonical or
            REPLICATION_DESCRIPTOR_HASH_INCLUDE in output):
        return output, []
    declaration = 'static void run_33b590(WorldState &);'
    if (REPLICATION_BLOCK_LOOKUP_INCLUDE not in output or
            canonical.count('constexpr auto image=SourcePhysicsContactImage::TitleUpdate15;') != 1 or
            re.search(r'\brun_338420\b|\brun_337aa0\b', output) or
            canonical.count(declaration) != 1 or output.count(declaration) != 1):
        raise ValueError('TU1.5 replication descriptor hash owner 338420 route changed')
    output = output.replace(declaration, 'static void run_338420(WorldState &);\n' + declaration, 1)
    caller = body(output, '337950')
    call = '[](auto &v, auto target, auto site) { dispatch(v, target, site, false); });'
    if not caller or caller[0].count(call) != 1:
        raise ValueError('TU1.5 replication descriptor hash call placement changed')
    route = ('[](auto &v, auto target, auto site) {\n'
             '            if (site == 0x3379efu && target == 0x338420u)\n'
             '                run_338420(v);\n'
             '            else\n'
             '                dispatch(v, target, site, false);\n'
             '        });')
    output = output[:caller.start()] + caller[0].replace(call, route) + output[caller.end():]
    prepared = body(output, '33b590')
    if not prepared or prepared[1] != 'WorldState':
        raise ValueError('TU1.5 replication descriptor hash owner 338420 placement changed')
    native = ('static void run_338420(WorldState &s) {\n'
              '    halo2::native_replication_descriptor_hash_detail::DescriptorHash{s}.run();\n'
              + PARTITIONED_NATIVE_OWNER_END + '\n\n')
    return REPLICATION_DESCRIPTOR_HASH_INCLUDE + output[:prepared.start()] + native + output[prepared.start():], ['338420', '337aa0']


REPLICATION_DESCRIPTOR_VALIDATION_INCLUDE = '#include "gameplay/multiplayer/native_tu15_replication_descriptor_validation.hpp"\n'


def install_replication_descriptor_validation(canonical, output):
    if ('void source_run_physics_live_support_tu15(' not in canonical or
            REPLICATION_DESCRIPTOR_VALIDATION_INCLUDE in output):
        return output, []
    declaration = 'static void run_338420(WorldState &);'
    if (REPLICATION_DESCRIPTOR_HASH_INCLUDE not in output or
            re.search(r'\brun_3393a0\b', output) or output.count(declaration) != 1):
        raise ValueError('TU1.5 replication descriptor validation owner 3393A0 route changed')
    output = output.replace(declaration, 'static void run_3393a0(WorldState &);\n' + declaration, 1)
    caller = body(output, '337950')
    fallback = '            else\n                dispatch(v, target, site, false);'
    if not caller or caller[0].count(fallback) != 1:
        raise ValueError('TU1.5 replication descriptor validation call placement changed')
    route = ('            else if (site == 0x337a13u && target == 0x3393a0u)\n'
             '                run_3393a0(v);\n')
    output = output[:caller.start()] + caller[0].replace(fallback, route + fallback) + output[caller.end():]
    prepared = body(output, '33b590')
    if not prepared or prepared[1] != 'WorldState':
        raise ValueError('TU1.5 replication descriptor validation owner 3393A0 placement changed')
    native = ('static void run_3393a0(WorldState &s) {\n'
              '    halo2::native_replication_descriptor_validation_detail::DescriptorValidation{s}.run(\n'
              '        [](auto &v, auto target, auto site) {\n'
              '            if (site == 0x3393d1u && target == 0x3399a0u)\n'
              '                halo2::native_replication_descriptor_validation_detail::DescriptorValidation{v}.find_block_position();\n'
              '            else if (site == 0x3393d1u && target == 0x3399c0u)\n'
              '                halo2::native_replication_descriptor_validation_detail::DescriptorValidation{v}.find_divided_block_position();\n'
              '            else if (site == 0x3393d1u && target == 0x3399e0u)\n'
              '                halo2::native_replication_descriptor_validation_detail::DescriptorValidation{v}.find_grouped_block_position();\n'
              '            else\n'
              '                dispatch(v, target, site, false);\n'
              '        });\n'
              + PARTITIONED_NATIVE_OWNER_END + '\n\n')
    owners = ['3393a0', '338400', '3399a0', '3399c0', '3399e0']
    return REPLICATION_DESCRIPTOR_VALIDATION_INCLUDE + output[:prepared.start()] + native + output[prepared.start():], owners


REPLICATION_CACHE_PUBLICATION_INCLUDE = '#include "gameplay/multiplayer/native_tu15_replication_cache_publication.hpp"\n'


def install_replication_cache_publication(canonical, output):
    if ('void source_run_physics_live_support_tu15(' not in canonical or
            REPLICATION_CACHE_PUBLICATION_INCLUDE in output):
        return output, []
    declaration = 'static void run_3393a0(WorldState &);'
    if (REPLICATION_DESCRIPTOR_VALIDATION_INCLUDE not in output or
            re.search(r'\brun_3372d0\b', output) or output.count(declaration) != 1):
        raise ValueError('TU1.5 replication cache publication owner 3372D0 route changed')
    output = output.replace(declaration, 'static void run_3372d0(WorldState &);\n' + declaration, 1)
    caller = body(output, '337950')
    fallback = '            else\n                dispatch(v, target, site, false);'
    if not caller or caller[0].count(fallback) != 1:
        raise ValueError('TU1.5 replication cache publication call placement changed')
    route = ('            else if (site == 0x337a44u && target == 0x3372d0u)\n'
             '                run_3372d0(v);\n')
    output = output[:caller.start()] + caller[0].replace(fallback, route + fallback) + output[caller.end():]
    prepared = body(output, '33b590')
    if not prepared or prepared[1] != 'WorldState':
        raise ValueError('TU1.5 replication cache publication owner 3372D0 placement changed')
    native = ('static void run_3372d0(WorldState &s) {\n'
              '    halo2::native_replication_cache_publication_detail::CachePublication{s}.run(\n'
              '        [](auto &v, auto target, auto site) { dispatch(v, target, site, false); });\n'
              + PARTITIONED_NATIVE_OWNER_END + '\n\n')
    return REPLICATION_CACHE_PUBLICATION_INCLUDE + output[:prepared.start()] + native + output[prepared.start():], ['3372d0']


REPLICATION_ALLOCATOR_RELEASE_INCLUDE = '#include "gameplay/multiplayer/native_tu15_replication_allocator_release.hpp"\n'


def install_replication_allocator_release(canonical, output):
    if ('void source_run_physics_live_support_tu15(' not in canonical or
            REPLICATION_ALLOCATOR_RELEASE_INCLUDE in output):
        return output, []
    declaration = 'static void run_334070(WorldState &);'
    if (REPLICATION_CACHE_PUBLICATION_INCLUDE not in output or
            re.search(r'\brun_333f40\b', output) or output.count(declaration) != 1):
        raise ValueError('TU1.5 replication allocator release owner 333F40 route changed')
    output = output.replace(declaration, 'static void run_333f40(WorldState &);\n' + declaration, 1)
    publisher = body(output, '8dd30')
    fallback = '            else\n                dispatch(v, target, site, false);'
    if not publisher or publisher[0].count(fallback) != 1:
        raise ValueError('TU1.5 publisher release call placement changed')
    route = ('            else if ((site == 0x8ddfau || site == 0x8de2au) && target == 0x333f40u)\n'
             '                run_333f40(v);\n')
    output = output[:publisher.start()] + publisher[0].replace(fallback, route + fallback) + output[publisher.end():]
    prepared = body(output, '33b590')
    if not prepared or prepared[1] != 'WorldState':
        raise ValueError('TU1.5 replication allocator release owner 333F40 placement changed')
    native = ('static void run_333f40(WorldState &s) {\n'
              '    halo2::native_replication_allocator_release_detail::AllocatorRelease{s}.run(\n'
              '        [](auto &v, auto target, auto site) { dispatch(v, target, site, false); });\n'
              + PARTITIONED_NATIVE_OWNER_END + '\n\n')
    return REPLICATION_ALLOCATOR_RELEASE_INCLUDE + output[:prepared.start()] + native + output[prepared.start():], ['333f40', '336b00', '335f60']


REPLICATION_POOL_RELEASE_INCLUDES = (
    '#include "gameplay/multiplayer/native_tu15_replication_pool_release.hpp"\n'
    '#include "gameplay/multiplayer/native_tu15_replication_class_release.hpp"\n'
)


def install_replication_pool_release(canonical, output):
    if ('void source_run_physics_live_support_tu15(' not in canonical or
            REPLICATION_POOL_RELEASE_INCLUDES in output):
        return output, []
    declaration = 'static void run_333f40(WorldState &);'
    if (REPLICATION_ALLOCATOR_RELEASE_INCLUDE not in output or
            re.search(r'\brun_(337780|3382d0)\b', output) or output.count(declaration) != 1):
        raise ValueError('TU1.5 replication pool release owners 337780/3382D0 route changed')
    output = output.replace(declaration,
                            'static void run_337780(WorldState &);\n'
                            'static void run_3382d0(WorldState &);\n' + declaration, 1)
    caller = body(output, '333f40')
    fallback = '[](auto &v, auto target, auto site) { dispatch(v, target, site, false); });'
    if not caller or caller[0].count(fallback) != 1:
        raise ValueError('TU1.5 replication pool release call placement changed')
    route = ('[](auto &v, auto target, auto site) {\n'
             '            if ((site == 0x336b29u || site == 0x336b3au || site == 0x336b5fu || site == 0x336b79u)\n'
             '                    && target == 0x337780u)\n'
             '                run_337780(v);\n'
             '            else\n'
             '                dispatch(v, target, site, false);\n'
             '        });')
    output = output[:caller.start()] + caller[0].replace(fallback, route) + output[caller.end():]
    prepared = body(output, '33b590')
    if not prepared or prepared[1] != 'WorldState':
        raise ValueError('TU1.5 replication pool release owner 337780 placement changed')
    native = ('static void run_3382d0(WorldState &s) {\n'
              '    halo2::native_replication_class_release_detail::ClassRelease{s}.run(\n'
              '        [](auto &v, auto target, auto site) {\n'
              '            if (site == 0x339aa5u && target == 0x3393a0u)\n'
              '                run_3393a0(v);\n'
              '            else\n'
              '                dispatch(v, target, site, false);\n'
              '        });\n'
              + PARTITIONED_NATIVE_OWNER_END + '\n\n'
              'static void run_337780(WorldState &s) {\n'
              '    halo2::native_replication_pool_release_detail::PoolRelease{s}.run(\n'
              '        [](auto &v, auto target, auto site) {\n'
              '            if (site == 0x337820u && target == 0x338420u)\n'
              '                run_338420(v);\n'
              '            else if (site == 0x337835u && target == 0x3393a0u)\n'
              '                run_3393a0(v);\n'
              '            else if (site == 0x33788eu && target == 0x3372d0u)\n'
              '                run_3372d0(v);\n'
              '            else if ((site == 0x33789au || site == 0x3378f5u) && target == 0x3382d0u)\n'
              '                run_3382d0(v);\n'
              '            else\n'
              '                dispatch(v, target, site, false);\n'
              '        });\n'
              + PARTITIONED_NATIVE_OWNER_END + '\n\n')
    owners = ['337780', '3382d0', '339a80', '339260']
    return REPLICATION_POOL_RELEASE_INCLUDES + output[:prepared.start()] + native + output[prepared.start():], owners


REPLICATION_DESCRIPTOR_RECLAMATION_INCLUDE = '#include "gameplay/multiplayer/native_tu15_replication_descriptor_reclamation.hpp"\n'


def install_replication_descriptor_reclamation(canonical, output):
    if ('void source_run_physics_live_support_tu15(' not in canonical or
            REPLICATION_DESCRIPTOR_RECLAMATION_INCLUDE in output):
        return output, []
    declaration = 'static void run_3382d0(WorldState &);'
    if (REPLICATION_POOL_RELEASE_INCLUDES not in output or
            re.search(r'\brun_3353a0\b', output) or output.count(declaration) != 1):
        raise ValueError('TU1.5 replication descriptor reclamation owner 3353A0 route changed')
    output = output.replace(declaration, 'static void run_3353a0(WorldState &);\n' + declaration, 1)
    class_release = body(output, '3382d0')
    fallback = '            else\n                dispatch(v, target, site, false);'
    if not class_release or class_release[0].count(fallback) != 1:
        raise ValueError('TU1.5 replication descriptor reclamation call placement changed')
    route = ('            else if (site == 0x3392c9u && target == 0x3353a0u)\n'
             '                run_3353a0(v);\n')
    output = (output[:class_release.start()] + class_release[0].replace(fallback, route + fallback)
              + output[class_release.end():])
    prepared = body(output, '33b590')
    if not prepared or prepared[1] != 'WorldState':
        raise ValueError('TU1.5 replication descriptor reclamation owner 3353A0 placement changed')
    native = ('static void run_3353a0(WorldState &s) {\n'
              '    halo2::native_replication_descriptor_reclamation_detail::DescriptorReclamation{s}.run(\n'
              '        [](auto &v, auto target, auto site) { dispatch(v, target, site, false); });\n'
              + PARTITIONED_NATIVE_OWNER_END + '\n\n')
    owners = ['3353a0', '339ad0', '339840', '3370d0', '338f60',
              '338fb0', '3397c0', '339150', '339080', '1ab610']
    return REPLICATION_DESCRIPTOR_RECLAMATION_INCLUDE + output[:prepared.start()] + native + output[prepared.start():], owners


REPLICATION_BACKING_RELEASE_INCLUDE = '#include "gameplay/multiplayer/native_tu15_replication_backing_release.hpp"\n'


def install_replication_backing_release(canonical, output):
    if ('void source_run_physics_live_support_tu15(' not in canonical or
            REPLICATION_BACKING_RELEASE_INCLUDE in output):
        return output, []
    declaration = 'static void run_3353a0(WorldState &);'
    if (REPLICATION_DESCRIPTOR_RECLAMATION_INCLUDE not in output or
            re.search(r'\brun_338b80\b', output) or output.count(declaration) != 1):
        raise ValueError('TU1.5 replication backing release owner 338B80 route changed')
    output = output.replace(declaration, 'static void run_338b80(WorldState &);\n' + declaration, 1)
    reclaim = body(output, '3353a0')
    fallback = '[](auto &v, auto target, auto site) { dispatch(v, target, site, false); });'
    if not reclaim or reclaim[0].count(fallback) != 1:
        raise ValueError('TU1.5 replication backing release call placement changed')
    route = ('[](auto &v, auto target, auto site) {\n'
             '            if (site == 0x335497u && target == 0x338b80u)\n'
             '                run_338b80(v);\n'
             '            else\n'
             '                dispatch(v, target, site, false);\n'
             '        });')
    output = output[:reclaim.start()] + reclaim[0].replace(fallback, route) + output[reclaim.end():]
    class_release = body(output, '3382d0')
    reclaim_edge = 'else if (site == 0x3392c9u && target == 0x3353a0u)'
    if not class_release or class_release[0].count(reclaim_edge) != 1:
        raise ValueError('TU1.5 replication trim reclaim call placement changed')
    slot_or_trim = '(site == 0x3392c9u || site == 0x339d36u) && target == 0x3353a0u'
    output = (output[:class_release.start()]
              + class_release[0].replace(reclaim_edge, 'else if (' + slot_or_trim + ')')
              + output[class_release.end():])
    prepared = body(output, '33b590')
    if not prepared or prepared[1] != 'WorldState':
        raise ValueError('TU1.5 replication backing release owner 338B80 placement changed')
    native = ('static void run_338b80(WorldState &s) {\n'
              '    halo2::native_replication_backing_release_detail::BackingRelease{s}.run(\n'
              '        [](auto &v, auto target, auto site) {\n'
              '            if (site == 0x338c38u && target == 0x3393a0u)\n'
              '                run_3393a0(v);\n'
              '            else if (' + slot_or_trim + ')\n'
              '                run_3353a0(v);\n'
              '            else\n'
              '                dispatch(v, target, site, false);\n'
              '        });\n'
              + PARTITIONED_NATIVE_OWNER_END + '\n\n')
    owners = ['338b80', '339b20', '338fe0', '339030', '339d10']
    return REPLICATION_BACKING_RELEASE_INCLUDE + output[:prepared.start()] + native + output[prepared.start():], owners


REPLICATION_ALLOCATOR_ALLOCATION_INCLUDE = '#include "gameplay/multiplayer/native_tu15_replication_allocator_allocation.hpp"\n'
REPLICATION_DESCRIPTOR_PROVISIONING_INCLUDE = '#include "gameplay/multiplayer/native_tu15_replication_descriptor_provisioning.hpp"\n'
REPLICATION_QUEUE_STORAGE_INCLUDE = '#include "gameplay/multiplayer/native_tu15_replication_queue_storage.hpp"\n'
REPLICATION_QUEUE_FILL_INCLUDE = '#include "gameplay/multiplayer/native_tu15_replication_queue_fill.hpp"\n'


def install_replication_allocator_allocation(canonical, output):
    if ('void source_run_physics_live_support_tu15(' not in canonical or
            REPLICATION_ALLOCATOR_ALLOCATION_INCLUDE in output):
        return output, []
    declaration = 'static void run_333f40(WorldState &);'
    if (REPLICATION_BACKING_RELEASE_INCLUDE not in output or
            re.search(r'\brun_(3343c0|3355a0|3381d0|339c10)\b', output) or output.count(declaration) != 1):
        raise ValueError('TU1.5 replication allocator allocation owner 3343C0 route changed')
    output = output.replace(declaration, 'static void run_3343c0(WorldState &);\n'
                            'static void run_3355a0(WorldState &);\n'
                            'static void run_3381d0(WorldState &);\n'
                            'static void run_339c10(WorldState &);\n' + declaration, 1)
    fallback = '[](auto &v, auto target, auto site) { dispatch(v, target, site, false); });'
    for entry, first, retry in (('8dc00', '8dc12', '8dc29'), ('8eef0', '8ef03', '8ef1b')):
        caller = body(output, entry)
        if not caller or caller[0].count(fallback) != 1:
            raise ValueError(f'TU1.5 event allocation owner {entry} placement changed')
        route = ('[](auto &v, auto target, auto site) {\n'
                 f'            if ((site == 0x{first}u || site == 0x{retry}u) && target == 0x3343c0u)\n'
                 '                run_3343c0(v);\n'
                 '            else\n'
                 '                dispatch(v, target, site, false);\n'
                 '        });')
        output = output[:caller.start()] + caller[0].replace(fallback, route) + output[caller.end():]
    prepared = body(output, '33b590')
    if not prepared or prepared[1] != 'WorldState':
        raise ValueError('TU1.5 replication allocator allocation owner 3343C0 placement changed')
    call_provider = ('        [](auto &v, auto target, auto site) {\n'
                     '            if (site == 0x339ce4u && target == 0x3355a0u)\n'
                     '                run_3355a0(v);\n'
                     '            else if (site == 0x3386abu && target == 0x3381d0u)\n'
                     '                run_3381d0(v);\n'
                     '            else if (site == 0x338686u && target == 0x339c10u)\n'
                     '                run_339c10(v);\n'
                     '            else\n'
                     '                dispatch(v, target, site, false);\n'
                     '        });\n')
    native = ('static void run_3343c0(WorldState &s) {\n'
              '    halo2::native_replication_allocator_allocation_detail::AllocatorAllocation{s}.run(\n'
              + call_provider + PARTITIONED_NATIVE_OWNER_END + '\n\n'
              'static void run_3355a0(WorldState &s) {\n'
              '    halo2::native_replication_descriptor_provisioning_detail::DescriptorProvisioning{s}.run(\n'
              + call_provider
              + PARTITIONED_NATIVE_OWNER_END + '\n\n'
              'static void run_3381d0(WorldState &s) {\n'
              '    halo2::native_replication_queue_storage_detail::QueueStorage{s}.initialize(\n'
              '        [](auto &v, auto target, auto site) { dispatch(v, target, site, false); });\n'
              + PARTITIONED_NATIVE_OWNER_END + '\n\n'
              'static void run_339c10(WorldState &s) {\n'
              '    halo2::native_replication_queue_fill_detail::QueueFill{s}.reserve_class_batch(\n'
              '        [](auto &v, auto target, auto site) {\n'
              '            if (site == 0x339c5cu && target == 0x3355a0u)\n'
              '                run_3355a0(v);\n'
              '            else\n'
              '                dispatch(v, target, site, false);\n'
              '        });\n'
              + PARTITIONED_NATIVE_OWNER_END + '\n\n')
    owners = ['3343c0', '3361f0', '3385e0', '338710', '339cb0',
              '3395e0', '339920', '339930', '339940', '3355a0', '335510', '338240', '1ab6a0',
              '3391b0', '3390f0', '338f50', '339870', '337f90', '337b50',
              '1ab690', '338ee0', '338eb0', '3381d0', '335b70', '339c10', '339490']
    includes = (REPLICATION_ALLOCATOR_ALLOCATION_INCLUDE + REPLICATION_DESCRIPTOR_PROVISIONING_INCLUDE
                + REPLICATION_QUEUE_STORAGE_INCLUDE + REPLICATION_QUEUE_FILL_INCLUDE)
    return includes + output[:prepared.start()] + native + output[prepared.start():], owners


GAME_EVENT_RECORD_CLEANUP_INCLUDE = '#include "gameplay/multiplayer/native_tu15_game_event_record_cleanup.hpp"\n'
GAME_EVENT_RECORD_CLEANUP_PIN = '2ba146f4b68301daf5508413b5e2bdda1dcc5b93397446c84de44e63365ffea7'


def install_game_event_record_cleanup(canonical, output):
    if ('void source_run_physics_live_support_tu15(' not in canonical or
            GAME_EVENT_RECORD_CLEANUP_INCLUDE in output):
        return output, []
    owner, prepared = body(canonical, '8dc80'), body(output, '8dc80')
    if (not owner or not prepared or prepared[1] != 'WorldState' or
            digest(owner) != GAME_EVENT_RECORD_CLEANUP_PIN or
            REPLICATION_ALLOCATOR_RELEASE_INCLUDE not in output or
            'static void run_334070(WorldState &);' not in output or
            'static void run_333f40(WorldState &);' not in output or
            canonical.count('case 0x8dc80u:run_8dc80(s);break;') != 1 or
            canonical.count('case 0x8dc80u:run_8dc80(s);return;') != 1):
        raise ValueError('TU1.5 game event record cleanup owners 8DC80/8DCC0 changed')
    native = ('static void run_8dc80(WorldState &s) {\n'
              '    halo2::native_game_event_record_cleanup_detail::EventRecordCleanup{s}.discard(\n'
              '        [](auto &v, auto target, auto site) {\n'
              '            if ((site == 0x8dcd9u || site == 0x8dd0au) && target == 0x334070u)\n'
              '                run_334070(v);\n'
              '            else if ((site == 0x8dceau || site == 0x8dd1au) && target == 0x333f40u)\n'
              '                run_333f40(v);\n'
              '            else\n'
              '                dispatch(v, target, site, false);\n'
              '        });\n'
              + PARTITIONED_NATIVE_OWNER_END)
    return (GAME_EVENT_RECORD_CLEANUP_INCLUDE + output[:prepared.start()] + native + output[prepared.end():],
            ['8dc80', '8dcc0'])


REPLICATION_ALLOCATOR_COMPACTION_INCLUDE = '#include "gameplay/multiplayer/native_tu15_replication_allocator_compaction.hpp"\n'


def install_replication_allocator_compaction(canonical, output):
    if ('void source_run_physics_live_support_tu15(' not in canonical or
            REPLICATION_ALLOCATOR_COMPACTION_INCLUDE in output):
        return output, []
    declaration = 'static void run_3343c0(WorldState &);'
    if (REPLICATION_DESCRIPTOR_PROVISIONING_INCLUDE not in output or
            output.count(declaration) != 1 or re.search(r'\brun_(334610|339b90)\b', output)):
        raise ValueError('TU1.5 replication allocator compaction owner 334610 route changed')
    output = output.replace(declaration, 'static void run_334610(WorldState &);\n'
                            'static void run_339b90(WorldState &);\n' + declaration, 1)
    fallback = '            else\n                dispatch(v, target, site, false);'
    for entry, site in (('8dc00', '8dc1e'), ('8eef0', '8ef0f')):
        caller = body(output, entry)
        if not caller or caller[0].count(fallback) != 1:
            raise ValueError(f'TU1.5 allocator compaction call {site} placement changed')
        route = (f'            else if (site == 0x{site}u && target == 0x334610u)\n'
                 '                run_334610(v);\n')
        output = output[:caller.start()] + caller[0].replace(fallback, route + fallback) + output[caller.end():]
    release = body(output, '3382d0')
    if not release or release[0].count(fallback) != 1:
        raise ValueError('TU1.5 deferred release batch call 338379 placement changed')
    batch = ('            else if (site == 0x338379u && target == 0x339b90u)\n'
             '                run_339b90(v);\n')
    output = output[:release.start()] + release[0].replace(fallback, batch + fallback) + output[release.end():]
    prepared = body(output, '33b590')
    if not prepared or prepared[1] != 'WorldState':
        raise ValueError('TU1.5 replication allocator compaction owner 334610 placement changed')
    dispatch = ('        [](auto &v, auto target, auto site) {\n'
                '            if (site == 0x339bcdu && target == 0x3393a0u)\n'
                '                run_3393a0(v);\n'
                '            else if ((site == 0x3392c9u || site == 0x339d36u) && target == 0x3353a0u)\n'
                '                run_3353a0(v);\n'
                '            else\n'
                '                dispatch(v, target, site, false);\n'
                '        });\n')
    native = ('static void run_334610(WorldState &s) {\n'
              '    halo2::native_replication_allocator_compaction_detail::AllocatorCompaction{s}.run(\n'
              + dispatch + PARTITIONED_NATIVE_OWNER_END + '\n\n'
              'static void run_339b90(WorldState &s) {\n'
              '    halo2::native_replication_allocator_compaction_detail::AllocatorCompaction{s}.release_deferred_rows(\n'
              + dispatch
              + PARTITIONED_NATIVE_OWNER_END + '\n\n')
    owners = ['334610', '336260', '338920', '3387b0', '339b90']
    return REPLICATION_ALLOCATOR_COMPACTION_INCLUDE + output[:prepared.start()] + native + output[prepared.start():], owners


REPLICATION_SYNCHRONIZATION_INCLUDE = '#include "gameplay/multiplayer/native_tu15_replication_synchronization.hpp"\n'


def install_replication_synchronization(canonical, output):
    if ('void source_run_physics_live_support_tu15(' not in canonical or
            REPLICATION_SYNCHRONIZATION_INCLUDE in output):
        return output, []
    declaration = 'static void run_334610(WorldState &);'
    methods = {
        '335020': 'wait_class', '3350d0': 'wake_class',
        '33a240': 'wait_pool_writer', '33a340': 'wait_pool_reader', '33a0b0': 'wake_pool',
    }
    if (REPLICATION_ALLOCATOR_COMPACTION_INCLUDE not in output or
            output.count(declaration) != 1 or any(re.search(rf'\brun_{entry}\b', output) for entry in methods)):
        raise ValueError('TU1.5 replication synchronization declarations changed')
    output = output.replace(declaration,
                            ''.join(f'static void run_{entry}(WorldState &);\n' for entry in methods)
                            + declaration, 1)
    routes = {
        '3343c0': {'335020': ('33861e', '33874e'), '3350d0': ('3386f0', '338799')},
        '3381d0': {'335020': ('335baf',), '3350d0': ('335c7f',)},
        '3382d0': {'335020': ('33830e',), '3350d0': ('3383d2',)},
        '334610': {'335020': ('338967', '3387ed'), '3350d0': ('338adc', '338831'),
                   '33a340': ('3389de',), '33a0b0': ('338a79',)},
        '337780': {'33a340': ('3377c6',), '33a0b0': ('3378e5', '337940')},
        '3372d0': {'33a240': ('337319',), '33a0b0': ('3373ca',)},
        '3353a0': {'335020': ('335406',), '3350d0': ('33547d',),
                   '33a240': ('33712c',), '33a0b0': ('337213',)},
        '338b80': {'335020': ('338bc0',), '3350d0': ('338cdf',),
                   '33a340': ('338c06',), '33a0b0': ('338c7f',)},
        '3355a0': {'335020': ('33560b', '335854', '33827e'),
                   '3350d0': ('335791', '33590d', '337f78', '3382c3'), '33a0b0': ('337c9a', '337ecd', '3380ea'),
                   '33a240': ('337d6e', '337f4a', '337fee')},
    }
    fallback = '            else\n                dispatch(v, target, site, false);'
    plain = '[](auto &v, auto target, auto site) { dispatch(v, target, site, false); });'
    for entry, calls in routes.items():
        caller = body(output, entry)
        if not caller or caller[1] != 'WorldState':
            raise ValueError(f'TU1.5 replication synchronization caller {entry} changed')
        additions = []
        for target, sites in calls.items():
            condition = ' || '.join(f'site == 0x{site}u' for site in sites)
            if len(sites) > 1:
                condition = f'({condition})'
            additions.append(f'            else if ({condition} && target == 0x{target}u)\n'
                             f'                run_{target}(v);\n')
        edges = ''.join(additions)
        if caller[0].count(fallback) == 1:
            replacement = caller[0].replace(fallback, edges + fallback)
        elif caller[0].count(plain) == 1:
            replacement = caller[0].replace(plain, '[](auto &v, auto target, auto site) {\n'
                                             + edges.replace('else if', 'if', 1) + fallback + '\n        });')
        else:
            raise ValueError(f'TU1.5 replication synchronization call placement changed in {entry}')
        output = output[:caller.start()] + replacement + output[caller.end():]
    prepared = body(output, '33b590')
    if not prepared or prepared[1] != 'WorldState':
        raise ValueError('TU1.5 replication synchronization placement changed')
    native = ''.join(
        f'static void run_{entry}(WorldState &s) {{\n'
        f'    halo2::native_replication_synchronization_detail::ReplicationSynchronization{{s}}.{method}(\n'
        '        [](auto &v, auto target, auto site) { dispatch(v, target, site, false); });\n'
        + PARTITIONED_NATIVE_OWNER_END + '\n\n'
        for entry, method in methods.items())
    return REPLICATION_SYNCHRONIZATION_INCLUDE + output[:prepared.start()] + native + output[prepared.start():], list(methods)


REPLICATION_SEMAPHORE_INCLUDE = '#include "gameplay/multiplayer/native_tu15_replication_semaphore.hpp"\n'


def install_replication_semaphore(canonical, output):
    if ('void source_run_physics_live_support_tu15(' not in canonical or
            REPLICATION_SEMAPHORE_INCLUDE in output):
        return output, []
    declaration = 'static void run_335020(WorldState &);'
    methods = {
        '334fa0': 'ensure_class', '33a030': 'ensure_pool', '2e0269': 'create',
        '2e02c4': 'release', '2e0478': 'wait', '2e04a4': 'delay_creation',
    }
    if (REPLICATION_SYNCHRONIZATION_INCLUDE not in output or output.count(declaration) != 1 or
            any(re.search(rf'\brun_{entry}\b', output) for entry in methods)):
        raise ValueError('TU1.5 replication semaphore declarations changed')
    output = output.replace(declaration,
                            ''.join(f'static void run_{entry}(WorldState &);\n' for entry in methods)
                            + declaration, 1)
    plain = '[](auto &v, auto target, auto site) { dispatch(v, target, site, false); });'
    fallback = '            else\n                dispatch(v, target, site, false);\n        });'
    routes = {
        '335020': {'334fa0': ('335031',), '2e0478': ('335071',)},
        '3350d0': {'2e02c4': ('335117',)},
        '33a240': {'33a030': ('33a2a5',), '2e0478': ('33a2c9',)},
        '33a340': {'33a030': ('33a390',), '2e0478': ('33a3b0',)},
        '33a0b0': {'2e02c4': ('33a0fa', '33a15e')},
        '334fa0': {'2e0269': ('334ff6',), '2e04a4': ('334fdc',)},
        '33a030': {'2e0269': ('33a085',), '2e04a4': ('33a06a',)},
    }
    prepared = body(output, '33b590')
    if not prepared or prepared[1] != 'WorldState':
        raise ValueError('TU1.5 replication semaphore placement changed')
    native = ''.join(
        f'static void run_{entry}(WorldState &s) {{\n'
        f'    halo2::native_replication_semaphore_detail::ReplicationSemaphore{{s}}.{method}(\n'
        + '        ' + plain + '\n' + PARTITIONED_NATIVE_OWNER_END + '\n\n'
        for entry, method in methods.items())
    output = output[:prepared.start()] + native + output[prepared.start():]
    for entry, calls in routes.items():
        caller = body(output, entry)
        if not caller or caller[1] != 'WorldState' or caller[0].count(plain) != 1:
            raise ValueError(f'TU1.5 replication semaphore caller {entry} changed')
        edges = []
        for target, sites in calls.items():
            condition = ' || '.join(f'site == 0x{site}u' for site in sites)
            if len(sites) > 1:
                condition = f'({condition})'
            edges.append(f'            else if ({condition} && target == 0x{target}u)\n'
                         f'                run_{target}(v);\n')
        replacement = '[](auto &v, auto target, auto site) {\n' + ''.join(edges).replace('else if', 'if', 1) + fallback
        output = output[:caller.start()] + caller[0].replace(plain, replacement) + output[caller.end():]
    return REPLICATION_SEMAPHORE_INCLUDE + output, [*methods, '2e0362', '2e0426', '2e01ba']


def install_replication_semaphore_lifetime(canonical, output):
    export = 'bool source_try_replication_semaphore_live_support_tu15('
    if ('void source_run_physics_live_support_tu15(' not in canonical or
            export in output):
        return output, []
    declaration = 'static void run_334fa0(WorldState &);'
    closing = '} // namespace halo2\n'
    if (REPLICATION_SEMAPHORE_INCLUDE not in output or output.count(declaration) != 1 or
            'static void run_335150(WorldState &);' in output or not output.endswith(closing)):
        raise ValueError('TU1.5 replication semaphore lifetime declarations changed')
    with_dispatch = {'335150': 'destroy_class', '33a1b0': 'destroy_pool', '339f80': 'construct_pool'}
    without_dispatch = {'338f00': 'register_lock', '334f70': 'construct_class'}
    new_owners = (*with_dispatch, *without_dispatch)
    output = output.replace(declaration,
        ''.join(f'static void run_{entry}(WorldState &);\n' for entry in new_owners)+declaration, 1)
    entries = (*new_owners, '334fa0', '33a030', '335020', '3350d0', '33a240', '33a340', '33a0b0', '2e0478', '2e02c4')
    route = ''.join(f'    case 0x{entry}u:owner=run_{entry};break;\n' for entry in entries)
    router = export+'''M &m,std::uint32_t entry,
    SourcePhysicsContactRuntimeAbi &abi,FP fp,
    const SourcePhysicsContactRuntimeServices &services,const O &observe) {
    decltype(&run_335150) owner;
    switch(entry) {
'''+route+'''    default:return false;
    }
    FpScope scope(fp);
    LiveState s{m,observe,services,SourcePhysicsContactImage::TitleUpdate15};
    s.load(abi);
    try {owner(s);} catch(...) {abi=s.save();throw;}
    abi=s.save();
    return true;
}
'''
    output = output.removesuffix(closing)+router+closing
    prepared = body(output, '33b590')
    if not prepared or prepared[1] != 'WorldState':
        raise ValueError('TU1.5 replication semaphore lifetime placement changed')
    native = ''.join(
        f'static void run_{entry}(WorldState &s) {{\n'
        f'    halo2::native_replication_semaphore_detail::ReplicationSemaphore{{s}}.{method}(\n'
        '        [](auto &v, auto target, auto site) { dispatch(v, target, site, false); });\n'
        + PARTITIONED_NATIVE_OWNER_END + '\n\n'
        for entry, method in with_dispatch.items())
    native += ''.join(
        f'static void run_{entry}(WorldState &s) {{\n'
        f'    halo2::native_replication_semaphore_detail::ReplicationSemaphore{{s}}.{method}();\n'
        + PARTITIONED_NATIVE_OWNER_END + '\n\n'
        for entry, method in without_dispatch.items())
    return output[:prepared.start()]+native+output[prepared.start():], [*new_owners, '2dbe2a', '2dbc56', '338f40']


ENTITY_RESERVATION_INCLUDE = '#include "gameplay/multiplayer/native_tu15_replication_entity_reservation.hpp"\n'


def install_replication_entity_reservation(canonical, output):
    if ('void source_run_scene_device_constructor_tu15(' not in canonical or
            ENTITY_RESERVATION_INCLUDE in output):
        return output, []
    owner, prepared = body(canonical, '8da50'), body(output, '8da50')
    parent = body(canonical, '8df30')
    if (not owner or not prepared or not parent or prepared[1] != 'WorldState' or
            digest(owner) != 'eca49c0e27971059aaa86b2c262fd1965b448303180eb84421b62564ff76b586' or
            digest(parent) != '9f2d21f0011a3765a831e227e9870097b8b7ff0ae246c5075958c9c52556273d' or
            parent[0].count('s.push(0x8df80u,selected(0x8df85u,s.image));run_8da50(s);') != 1 or
            canonical.count('case 0x8da50u:run_8da50(s);break;') != 1 or
            canonical.count('if(target==selected(0x8da50u,s.image)){run_8da50(s);return;}') != 1):
        raise ValueError('TU1.5 replication entity reservation body or caller changed')
    start = prepared[0].index('{') + 1
    prefix = ('\n    if (s.image == SourcePhysicsContactImage::TitleUpdate15) {\n'
              '        halo2::native_replication_entity_detail::Reservation{s}.run();\n'
              '        return;\n'
              '    }')
    replacement = prepared[0][:start] + prefix + prepared[0][start:]
    return ENTITY_RESERVATION_INCLUDE + output[:prepared.start()] + replacement + output[prepared.end():], ['8da50']


ENTITY_PUBLICATION_INCLUDE = '#include "gameplay/multiplayer/native_tu15_replication_entity_publication.hpp"\n'


def install_replication_entity_publication(canonical, output):
    if ('void source_run_scene_device_constructor_tu15(' not in canonical or
            ENTITY_PUBLICATION_INCLUDE in output):
        return output, []
    entries = {
        '8dad0': ('2af612ae2fae36f424aefc240a0f9545ef2dd65b3419fb63ff8e64abf3074b3c',
                  'publish_handle([](auto &replica) { run_a36d0(replica); })'),
        'a36d0': ('f455d02d32877376030a47f70dd123d796723e121a3ed88e45318e63e3348588',
                  'notify_replica()'),
    }
    parent = body(canonical, '8df30')
    publication = body(canonical, '8dad0')
    if (not parent or not publication or
            digest(parent) != '9f2d21f0011a3765a831e227e9870097b8b7ff0ae246c5075958c9c52556273d' or
            parent[0].count('s.push(0x8df8eu,selected(0x8df93u,s.image));run_8dad0(s);') != 1 or
            publication[0].count('s.push(0x8db10u,selected(0x8db15u,s.image));run_a36d0(s);') != 1):
        raise ValueError('TU1.5 entity publication call edges changed')
    for entry, (pin, method) in entries.items():
        owner, prepared = body(canonical, entry), body(output, entry)
        if (not owner or not prepared or prepared[1] != 'WorldState' or digest(owner) != pin or
                canonical.count(f'case 0x{entry}u:run_{entry}(s);break;') != 1 or
                canonical.count(f'if(target==selected(0x{entry}u,s.image)){{run_{entry}(s);return;}}') != 1):
            raise ValueError(f'TU1.5 replication entity publication owner {entry} changed')
        start = prepared[0].index('{') + 1
        prefix = ('\n    if (s.image == SourcePhysicsContactImage::TitleUpdate15) {\n'
                  f'        halo2::native_replication_entity_detail::Publication{{s}}.{method};\n'
                  '        return;\n'
                  '    }')
        replacement = prepared[0][:start] + prefix + prepared[0][start:]
        output = output[:prepared.start()] + replacement + output[prepared.end():]
    return ENTITY_PUBLICATION_INCLUDE + output, list(entries)


ENTITY_INITIALIZATION_INCLUDE = '#include "gameplay/multiplayer/native_tu15_replication_entity_initialization.hpp"\n'


def install_replication_entity_initialization(canonical, output):
    if ('void source_run_scene_device_constructor_tu15(' not in canonical or
            ENTITY_INITIALIZATION_INCLUDE in output):
        return output, []
    owner, prepared = body(canonical, '8ecc0'), body(output, '8ecc0')
    parent, prepared_parent = body(canonical, '8df30'), body(output, '8df30')
    start = 's.instruction_literal(0x8df7au);'
    if (not owner or not prepared or not parent or not prepared_parent or prepared[1] != 'WorldState' or
            digest(owner) != 'b5a5def3c8037cb105356d9f55bdf6eaca6036efe3e36a0e0822d5d5d5155eac' or
            digest(parent) != '9f2d21f0011a3765a831e227e9870097b8b7ff0ae246c5075958c9c52556273d' or
            parent[0].count('s.push(0x8dfb9u,selected(0x8dfbeu,s.image));run_8ecc0(s);') != 1 or
            prepared_parent[0].count(start) != 1 or prepared_parent[0].count('L8dfca:') != 1 or
            canonical.count('case 0x8ecc0u:run_8ecc0(s);break;') != 1 or
            canonical.count('if(target==selected(0x8ecc0u,s.image)){run_8ecc0(s);return;}') != 1):
        raise ValueError('TU1.5 replication entity row initializer or caller changed')
    offset = prepared[0].index('{') + 1
    prefix = ('\n    if (s.image == SourcePhysicsContactImage::TitleUpdate15) {\n'
              '        halo2::native_replication_entity_detail::Initialization{s}.initialize_row();\n'
              '        return;\n'
              '    }')
    replacement = prepared[0][:offset] + prefix + prepared[0][offset:]
    output = output[:prepared.start()] + replacement + output[prepared.end():]
    prepared_parent = body(output, '8df30')
    assert prepared_parent
    caller = ('static bool finish_replication_entity_creation(WorldState &s) {\n'
              '    return halo2::native_replication_entity_detail::Initialization{s}.finish_creation(\n'
              '        [](auto &v) { run_8da50(v); },\n'
              '        [](auto &v) { run_8dad0(v); },\n'
              '        [](auto &v) { run_8ecc0(v); });\n'
              '}\n\n')
    prefix = ('    if (s.image == SourcePhysicsContactImage::TitleUpdate15) {\n'
              '        if (finish_replication_entity_creation(s)) return;\n'
              '        goto L8dfca;\n'
              '    }\n')
    replacement = caller + prepared_parent[0].replace(start, prefix + start, 1)
    return (ENTITY_INITIALIZATION_INCLUDE + output[:prepared_parent.start()] + replacement +
            output[prepared_parent.end():]), ['8ecc0', '8df7a']


ENTITY_BUFFERS_INCLUDE = '#include "gameplay/multiplayer/native_tu15_replication_entity_buffers.hpp"\n'


def install_replication_entity_buffers(canonical, output):
    if ('void source_run_scene_device_constructor_tu15(' not in canonical or
            ENTITY_BUFFERS_INCLUDE in output):
        return output, []
    entries = {
        '8edc0': ('aa020aeed1bac28b28d7b84e6fe287bb3b8b75e506395e55bca53e4a58af774f', 'prepare_creation'),
        '8ee60': ('17795f2629c7f49eef9bd2603d0c99b5bce4d527e96058dfb388ff6ffc532ea2', 'prepare_state'),
    }
    parent = body(canonical, '8df30')
    rollback_edges = ((0x8dfe5, 4, 0x8dfe8), (0x8dff5, 0, 0x8dff7),
                      (0x8e00d, 4, 0x8e010), (0x8e01d, 0, 0x8e01f))
    if (not parent or digest(parent) != '9f2d21f0011a3765a831e227e9870097b8b7ff0ae246c5075958c9c52556273d' or
            parent[0].count('s.push(0x8df5au,selected(0x8df5fu,s.image));run_8edc0(s);') != 1 or
            parent[0].count('s.push(0x8df71u,selected(0x8df76u,s.image));run_8ee60(s);') != 1 or
            any(parent[0].count(f'const auto target=r(s.memory,(selected(0x{slot:x}u,s.image)+s.gp[2]),4);'
                                f's.push(0x{site:x}u,selected(0x{return_site:x}u,s.image));'
                                f'dispatch(s,target,0x{site:x}u,false);') != 1
                for site, slot, return_site in rollback_edges)):
        raise ValueError('TU1.5 entity buffer preparation or rollback caller changed')
    for entry, (pin, method) in entries.items():
        owner, prepared = body(canonical, entry), body(output, entry)
        if (not owner or not prepared or prepared[1] != 'WorldState' or digest(owner) != pin or
                canonical.count(f'case 0x{entry}u:run_{entry}(s);break;') != 1 or
                canonical.count(f'if(target==selected(0x{entry}u,s.image)){{run_{entry}(s);return;}}') != 1):
            raise ValueError(f'TU1.5 replication entity buffer owner {entry} changed')
        start = prepared[0].index('{') + 1
        prefix = ('\n    if (s.image == SourcePhysicsContactImage::TitleUpdate15) {\n'
                  f'        halo2::native_replication_entity_detail::Buffers{{s}}.{method}(\n'
                  '            [](auto &v, auto target, auto site) { dispatch(v, target, site, false); });\n'
                  '        return;\n'
                  '    }')
        replacement = prepared[0][:start] + prefix + prepared[0][start:]
        output = output[:prepared.start()] + replacement + output[prepared.end():]
    prepared_parent = body(output, '8df30')
    mid_tail = ('    if (s.image == SourcePhysicsContactImage::TitleUpdate15) {\n'
                '        if (finish_replication_entity_creation(s)) return;\n'
                '        goto L8dfca;\n'
                '    }\n')
    if not prepared_parent or prepared_parent[0].count(mid_tail) != 1:
        raise ValueError('TU1.5 entity buffer preparation native tail is unavailable')
    start = prepared_parent[0].index('{') + 1
    prepare = ('static halo2::native_replication_entity_detail::Preparation prepare_replication_entity_buffers(WorldState &s) {\n'
               '    return halo2::native_replication_entity_detail::Buffers{s}.prepare_inputs(\n'
               '        [](auto &v) { run_8edc0(v); }, [](auto &v) { run_8ee60(v); });\n'
               '}\n\n')
    prefix = ('\n    if (s.image == SourcePhysicsContactImage::TitleUpdate15) {\n'
              '        const auto prepared = prepare_replication_entity_buffers(s);\n'
              '        using Preparation = halo2::native_replication_entity_detail::Preparation;\n'
              '        if (prepared == Preparation::ready && finish_replication_entity_creation(s)) return;\n'
              '        halo2::native_replication_entity_detail::Buffers{s}.rollback_creation(prepared,\n'
              '            [](auto &v, auto target, auto site) { dispatch(v, target, site, false); });\n'
              '        return;\n'
              '    }')
    replacement = prepare + prepared_parent[0][:start] + prefix + prepared_parent[0][start:].replace(mid_tail, '', 1)
    output = output[:prepared_parent.start()] + replacement + output[prepared_parent.end():]
    return ENTITY_BUFFERS_INCLUDE + output, [*entries, '8df30']


def install_replication_entity_allocator_router(canonical, output):
    export = 'bool source_try_replication_entity_allocator_tu15('
    if ('void source_run_physics_live_support_tu15(' not in canonical or export in output):
        return output, []
    closing = '} // namespace halo2\n'
    owners = ('3343c0', '334610', '334070', '333f40')
    if (not output.endswith(closing) or any(not body(output, owner) for owner in owners) or
            REPLICATION_ALLOCATOR_COMPACTION_INCLUDE not in output or
            REPLICATION_ALLOCATOR_ALLOCATION_INCLUDE not in output or
            REPLICATION_ALLOCATOR_INFO_INCLUDE not in output or
            REPLICATION_ALLOCATOR_RELEASE_INCLUDE not in output):
        raise ValueError('TU1.5 entity-buffer allocator router dependencies changed')
    router = export+'''M &m,const SourcePhysicsContactRuntimeCall &call,
    SourcePhysicsContactRuntimeAbi &abi,FP fp,
    const SourcePhysicsContactRuntimeServices &services,const O &observe) {
    if(call.tail)return false;
    auto return_site=call.instruction+3u;
    decltype(&run_3343c0) owner;
    switch(call.instruction) {
    case 0x8edeau:case 0x8ee04u:case 0x8ee82u:case 0x8ee9cu:
        if(call.target!=0x3343c0u)return false;
        owner=run_3343c0;
        break;
    case 0x8edf9u:case 0x8ee90u:
        if(call.target!=0x334610u)return false;
        owner=run_334610;
        break;
    case 0x8dfe5u:case 0x8e00du:
        if(call.target!=0x334070u)return false;
        owner=run_334070;
        break;
    case 0x8dff5u:case 0x8e01du:
        if(call.target!=0x333f40u)return false;
        owner=run_333f40;
        --return_site;
        break;
    default:return false;
    }
    if(physics_step_detail::r(m,abi.gp[4])!=return_site)
        throw std::runtime_error("TU1.5 entity-buffer allocator return site differs");
    FpScope scope(fp);
    LiveState s{m,observe,services,SourcePhysicsContactImage::TitleUpdate15};
    s.load(abi);
    try {owner(s);} catch(...) {abi=s.save();throw;}
    abi=s.save();
    return true;
}
'''
    return output.removesuffix(closing)+router+closing, []


MELEE_ACTION_INCLUDE = '#include "gameplay/units/native_tu15_melee_action.hpp"\n'
MELEE_ACTION_PINS = {
    'ec620': 'efd2d45bee58a0f7c3bba6983d186c8c1ed01f3b394821b3f21f4da5042b6904',
    'ec750': 'c08939113c3bfc3659a97542b9f007be98e3268eaaf6604b6f4dd83150e6e3bb',
}


def install_melee_action(canonical, output):
    if ('void source_run_physics_live_support_tu15(' not in canonical or
            MELEE_ACTION_INCLUDE in output):
        return output, []
    for name, pin in MELEE_ACTION_PINS.items():
        owner, prepared = body(canonical, name), body(output, name)
        if (not owner or not prepared or prepared[1] != 'WorldState' or digest(owner) != pin or
                canonical.count('constexpr auto image=SourcePhysicsContactImage::TitleUpdate15;') != 1 or
                canonical.count(f'case 0x{name}u:run_{name}(s);break;') != 1 or
                canonical.count(f'case 0x{name}u:run_{name}(s);return;') != 1):
            raise ValueError(f'TU1.5 melee action owner {name} changed')
        if name == 'ec620':
            call = ('update([](auto &state, auto target, auto site) '
                    '{ dispatch(state, target, site, false); });\n')
        else:
            call = 'interrupt();\n'
        native = (f'static void run_{name}(WorldState &s) {{\n'
                  '    halo2::native_tu15_melee_action::MeleeAction{s}.' + call + PARTITIONED_NATIVE_OWNER_END)
        output = output[:prepared.start()] + native + output[prepared.end():]
    return MELEE_ACTION_INCLUDE + output, list(MELEE_ACTION_PINS)


MELEE_IMPACT_INCLUDE = '#include "gameplay/units/native_tu15_melee_impact.hpp"\n'
MELEE_IMPACT_PIN = '3e13347202db15f3dc55b41ae34300b8bf78b7856145c97af757d5267ca07688'


def install_melee_impact(canonical, output):
    if ('void source_run_combat_action_tu15(' not in canonical or MELEE_IMPACT_INCLUDE in output):
        return output, []
    owner, prepared = body(canonical, 'd18c0'), body(output, 'd18c0')
    if (not owner or not prepared or prepared[1] != 'WorldState' or digest(owner) != MELEE_IMPACT_PIN or
            canonical.count('constexpr auto image=SourcePhysicsContactImage::TitleUpdate15;') != 1 or
            canonical.count('case 0xd18c0u:run_d18c0(s);break;') != 1):
        raise ValueError('TU1.5 melee impact owner D18C0 changed')
    text = prepared[0]
    anchors = ('\nLd1aa0:', '\nLd1ac0:', '\nLd1da3:')
    result = re.search(r'\n[^\n]*\b0xd1b89u\b[^\n]*s\.flags\.logic\(', text)
    if not result or any(text.count(label) != 1 for label in anchors):
        raise ValueError('TU1.5 melee impact continuation changed')
    begin_end = text.index(anchors[0])
    cast_begin = text.index(anchors[1])
    dispatch = ('[](auto &state, auto target, auto site) '
                '{ dispatch(state, static_cast<std::uint32_t>(target), site, false); }')
    begin = ('\n    if (!halo2::native_tu15_melee_impact::MeleeImpact{s}.begin(' + dispatch + ')) goto Ld1da3;')
    cast = ('\nLd1ac0:\n    halo2::native_tu15_melee_impact::MeleeImpact{s}.cast(' + dispatch + ');')
    native = text[:text.index('{') + 1] + begin + text[begin_end:cast_begin] + cast + text[result.start():]
    return MELEE_IMPACT_INCLUDE + output[:prepared.start()] + native + output[prepared.end():], ['d18c0']


MELEE_CONTACT_INCLUDE = '#include "gameplay/units/native_tu15_melee_contact.hpp"\n'


def install_melee_contact(canonical, output):
    if ('void source_run_combat_action_tu15(' not in canonical or MELEE_CONTACT_INCLUDE in output):
        return output, []
    owner, prepared = body(canonical, 'd18c0'), body(output, 'd18c0')
    if (not owner or digest(owner) != MELEE_IMPACT_PIN or not prepared or
            MELEE_IMPACT_INCLUDE not in output or
            canonical.count('case 0xd18c0u:run_d18c0(s);break;') != 1):
        raise ValueError('TU1.5 melee contact owner changed')
    text = prepared[0]
    first = re.search(r'\n[^\n]*\b0xd1b89u\b[^\n]*s\.flags\.logic\(', text)
    last = re.search(r'\n[^\n]*\b0xd1cf8u\b[^\n]*s\.set\(', text)
    if not first or not last or 'goto Ld1cd4;' in (text[:first.start()] + text[last.start():]):
        raise ValueError('TU1.5 melee contact continuation changed')
    native = '''
    halo2::native_tu15_melee_contact::MeleeContact{s}.select();
    switch (halo2::native_tu15_melee_contact::MeleeContact{s}.advance_grid()) {
    case halo2::native_tu15_melee_contact::NextRay::next_column: goto Ld1ab5;
    case halo2::native_tu15_melee_contact::NextRay::next_row: goto Ld1aa0;
    case halo2::native_tu15_melee_contact::NextRay::finished: break;
    }'''
    return (MELEE_CONTACT_INCLUDE + output[:prepared.start()] + text[:first.start()] + native +
            text[last.start():] + output[prepared.end():], ['d1b89'])


MELEE_DAMAGE_REFERENCE_INCLUDE = '#include "gameplay/units/native_tu15_melee_damage_reference.hpp"\n'


def install_melee_damage_reference(canonical, output):
    if ('void source_run_combat_action_tu15(' not in canonical or
            MELEE_DAMAGE_REFERENCE_INCLUDE in output):
        return output, []
    owner, prepared = body(canonical, 'd18c0'), body(output, 'd18c0')
    if (not owner or digest(owner) != MELEE_IMPACT_PIN or not prepared or prepared[1] != 'WorldState' or
            MELEE_CONTACT_INCLUDE not in output or canonical.count('case 0xd18c0u:run_d18c0(s);break;') != 1):
        raise ValueError('TU1.5 melee damage reference owner changed')
    text = prepared[0]
    first = re.search(r'\n[^\n]*\b0xd1cf8u\b[^\n]*s\.set\(', text)
    unarmed = '\nLd1da3:'
    continuations = ('\nLd1e3b:', '\nLd1e44:')
    if not first or text.count(unarmed) != 1 or any(text.count(label) != 1 for label in continuations):
        raise ValueError('TU1.5 melee damage reference continuation changed')
    end = text.index(unarmed)
    head, original, tail = text[:first.start()], text[first.start():end], text[end:]
    removed_labels = re.findall(r'^Ld[0-9a-f]+(?=:)', original, flags=re.MULTILINE)
    if (not removed_labels or any(re.search(rf'\bgoto\s+{label}\s*;', head + tail) for label in removed_labels) or
            not all(f'goto {label[1:-1]};' in original for label in continuations)):
        raise ValueError('TU1.5 melee damage reference edges changed')
    native = '''
    if (halo2::native_tu15_melee_damage_reference::MeleeDamageReference{s}.select() ==
        halo2::native_tu15_melee_damage_reference::Next::check_target) goto Ld1e44;
    goto Ld1e3b;'''
    return (MELEE_DAMAGE_REFERENCE_INCLUDE + output[:prepared.start()] + head + native + tail +
            output[prepared.end():], ['d1cf8'])


MELEE_HIT_RECORD_INCLUDE = '#include "gameplay/units/native_tu15_melee_hit_record.hpp"\n'


def install_melee_hit_record(canonical, output):
    if 'void source_run_combat_action_tu15(' not in canonical or MELEE_HIT_RECORD_INCLUDE in output:
        return output, []
    owner, prepared = body(canonical, 'd18c0'), body(output, 'd18c0')
    if (not owner or digest(owner) != MELEE_IMPACT_PIN or not prepared or prepared[1] != 'WorldState' or
            MELEE_DAMAGE_REFERENCE_INCLUDE not in output or
            canonical.count('case 0xd18c0u:run_d18c0(s);break;') != 1):
        raise ValueError('TU1.5 melee hit-record owner changed')
    text = prepared[0]
    entries = ('\nLd1e3b:', '\nLd1e44:', '\nLd1f60:')
    submit = re.search(r'\n[^\n]*\b0xd1f23u\b[^\n]*s\.set\(', text)
    if not submit or any(text.count(label) != 1 for label in entries):
        raise ValueError('TU1.5 melee hit-record continuation changed')
    begin, end = text.index(entries[0]), submit.start()
    head, original, tail = text[:begin], text[begin:end], text[end:]
    labels = re.findall(r'^Ld[0-9a-f]+(?=:)', original, flags=re.MULTILINE)
    if (labels[:2] != ['Ld1e3b', 'Ld1e44'] or len(labels) <= 2 or
            any(re.search(rf'\bgoto\s+{label}\s*;', head + tail) for label in labels[2:]) or
            'goto Ld1f60;' not in original):
        raise ValueError('TU1.5 melee hit-record edges changed')
    native = '''
Ld1e3b:
    if (!halo2::native_tu15_melee_hit_record::MeleeHitRecord{s}.has_primary()) goto Ld1f60;
Ld1e44:
    if (!halo2::native_tu15_melee_hit_record::MeleeHitRecord{s}.stage()) goto Ld1f60;'''
    return (MELEE_HIT_RECORD_INCLUDE + output[:prepared.start()] + head + native + tail +
            output[prepared.end():], ['d1e3b', 'd1e44'])


MELEE_DAMAGE_ROUTING_INCLUDE = '#include "gameplay/units/native_tu15_melee_damage_routing.hpp"\n'


def install_melee_damage_routing(canonical, output):
    if 'void source_run_combat_action_tu15(' not in canonical or MELEE_DAMAGE_ROUTING_INCLUDE in output:
        return output, []
    owner, prepared = body(canonical, 'd18c0'), body(output, 'd18c0')
    if (not owner or digest(owner) != MELEE_IMPACT_PIN or not prepared or prepared[1] != 'WorldState' or
            MELEE_HIT_RECORD_INCLUDE not in output or
            canonical.count('case 0xd18c0u:run_d18c0(s);break;') != 1):
        raise ValueError('TU1.5 melee authority owner changed')
    text = prepared[0]
    start = re.search(r'\n[^\n]*\b0xd1f23u\b[^\n]*s\.set\(', text)
    finish = '\nLd1f60:'
    if not start or text.count(finish) != 1:
        raise ValueError('TU1.5 melee authority continuation changed')
    begin, end = start.start(), text.index(finish)
    head, original, tail = text[:begin], text[begin:end], text[end:]
    labels = re.findall(r'^Ld[0-9a-f]+(?=:)', original, flags=re.MULTILINE)
    if (labels != ['Ld1f42'] or re.search(r'\bgoto\s+Ld1f42\s*;', head + tail) or
            any(original.count(call) != 1 for call in ('dispatch(s,target,0xd1f2du,false);',
                                                       'run_b3490(s);', 'run_d2180(s);'))):
        raise ValueError('TU1.5 melee authority provider edges changed')
    native = '''
    switch (halo2::native_tu15_melee_damage_routing::MeleeDamageRouting{s}.prepare()) {
    case halo2::native_tu15_melee_damage_routing::Route::replicated:
        run_b3490(s);
        s.instruction_literal(0xd1f40u);
        break;
    case halo2::native_tu15_melee_damage_routing::Route::local:
        run_d2180(s);
        break;
    case halo2::native_tu15_melee_damage_routing::Route::none:
        break;
    }'''
    return (MELEE_DAMAGE_ROUTING_INCLUDE + output[:prepared.start()] + head + native + tail +
            output[prepared.end():], ['d1f23'])


MELEE_REPLICATION_INCLUDE = '#include "gameplay/units/native_tu15_melee_replication.hpp"\n'
MELEE_REPLICATION_PIN = '835d16c07a69fac4eee66a59a02e2ad4419dc63f81f73059204ea1dc2f6642c4'


def install_melee_replication(canonical, output):
    if 'void source_run_combat_action_tu15(' not in canonical or MELEE_REPLICATION_INCLUDE in output:
        return output, []
    original, prepared = body(canonical, 'b3490'), body(output, 'b3490')
    if (not original or digest(original) != MELEE_REPLICATION_PIN or not prepared or prepared[1] != 'WorldState' or
            MELEE_DAMAGE_ROUTING_INCLUDE not in output or
            canonical.count('case 0xb3490u:run_b3490(s);break;') != 1 or
            prepared[0].count('dispatch(s,target,0xb3556u,false);') != 1):
        raise ValueError('TU1.5 melee replication owner or publication edge changed')
    native = '''static void run_b3490(WorldState &s) {
    halo2::native_tu15_melee_replication::MeleeReplication event{s};
    if (event.prepare()) dispatch(s, 0xb8050u, 0xb3556u, false);
    event.finish();
''' + PARTITIONED_NATIVE_OWNER_END
    return (MELEE_REPLICATION_INCLUDE + output[:prepared.start()] + native + output[prepared.end():], ['b3490'])


MELEE_LOCAL_DAMAGE_INCLUDE = '#include "gameplay/units/native_tu15_melee_local_damage.hpp"\n'
MELEE_LOCAL_DAMAGE_PIN = '8ad7563b6d3bd72b8779fb2525919b90c51f6ce74d7eae19d8f4241e79576025'


def install_melee_local_damage(canonical, output):
    if 'void source_run_combat_action_tu15(' not in canonical or MELEE_LOCAL_DAMAGE_INCLUDE in output:
        return output, []
    original, prepared = body(canonical, 'd2180'), body(output, 'd2180')
    if (not original or digest(original) != MELEE_LOCAL_DAMAGE_PIN or not prepared or prepared[1] != 'WorldState' or
            MELEE_DAMAGE_ROUTING_INCLUDE not in output or
            canonical.count('case 0xd2180u:run_d2180(s);break;') != 1):
        raise ValueError('TU1.5 local melee damage owner changed')
    direct = ('run_10c420(s);', 'run_186ed0(s);')
    dispatched = tuple(f'dispatch(s,target,0x{site:x}u,false);'
                       for site in (0xd21c5, 0xd21f7, 0xd220d, 0xd22f9, 0xd231e))
    if any(prepared[0].count(call) != 1 for call in direct + dispatched):
        raise ValueError('TU1.5 local melee damage provider edges changed')
    native = '''static void run_d2180(WorldState &s) {
    halo2::native_tu15_melee_local_damage::MeleeLocalDamage{s, [](auto &v, auto target, auto site) {
        if (target == 0x10c420u) run_10c420(v);
        else if (target == 0x186ed0u) run_186ed0(v);
        else dispatch(v, target, site, false);
    }}.execute();
''' + PARTITIONED_NATIVE_OWNER_END
    return (MELEE_LOCAL_DAMAGE_INCLUDE + output[:prepared.start()] + native + output[prepared.end():], ['d2180'])


DAMAGE_REQUEST_INITIALIZER_INCLUDE = '#include "gameplay/units/native_tu15_damage_request_initializer.hpp"\n'
DAMAGE_REQUEST_INITIALIZER_PIN = 'fd639101deac9e9388d7f273816d5d5b7812361f6f14e11e7b324e3760484d65'


def install_damage_request_initializer(canonical, output):
    if ('void source_run_physics_live_support_tu15(' not in canonical or
            DAMAGE_REQUEST_INITIALIZER_INCLUDE in output):
        return output, []
    original, prepared = body(canonical, 'd8bb0'), body(output, 'd8bb0')
    public_entry = 'case 0xd8bb0u:run_d8bb0(s);break;'
    if (not original or digest(original) != DAMAGE_REQUEST_INITIALIZER_PIN or
            not prepared or prepared[1] != 'WorldState' or
            canonical.count(public_entry) != 1 or output.count(public_entry) != 1):
        raise ValueError('TU1.5 damage request initializer owner changed')
    native = '''static void run_d8bb0(WorldState &s) {
    halo2::native_tu15_damage_request_initializer::initialize(s);
''' + PARTITIONED_NATIVE_OWNER_END
    return (DAMAGE_REQUEST_INITIALIZER_INCLUDE + output[:prepared.start()] + native + output[prepared.end():], ['d8bb0'])


OBJECT_DAMAGE_ENTRY_INCLUDE = '#include "gameplay/units/native_tu15_object_damage_entry.hpp"\n'
OBJECT_DAMAGE_ENTRY_PIN = '3c3de69f5d1e044ddb49ce5278ff5979b3fffd368d55f68e5599e7ae1f6af7bb'
OBJECT_DAMAGE_CONTINUATION = re.compile(
    r'\n(?:if\(s\.services\.instruction\)\{s\.services\.instruction|s\.instruction_literal)\(0xda180u\)')
OBJECT_DAMAGE_BODY = re.compile(r'^static void run_da0d0\((\w+) &s\) \{.*?\n'
                                r'throw std::runtime_error\("Original solver fell outside authenticated CFG"\);\n\}',
                                re.M | re.S)
OBJECT_DAMAGE_SETUP_INCLUDE = '#include "gameplay/units/native_tu15_damage_vitality_setup.hpp"\n'
OBJECT_DAMAGE_LANE_INCLUDE = '#include "gameplay/units/native_tu15_damage_lane.hpp"\n'
OBJECT_DAMAGE_LIVE_SETUP = 'halo2::native_tu15_damage_vitality_setup::live_setup(s)'
OBJECT_DAMAGE_SETUP_PHASES = {
    'da180': ('da1b2', 'after_model', '42b7cd71bf8c803a8abdbc900d4917fd734a728f4e8294127242b25cb2bbd3e9'),
    'da1b2': ('da1c0', 'reuse_amount', '1181e59018f1053066f54fb89c0c9b54d0f5c1c58f17c5a5fad63ec714c403b1'),
    'da1c0': ('da271', 'prepare_target', 'a9628c1b5b2ece4c1762cb7b6a0b374d624740f321e5d322ab4d1e70e347b9a5'),
}
OBJECT_DAMAGE_LANE_ENTRY = 'da271'
OBJECT_DAMAGE_LANE_END = 'da427'
OBJECT_DAMAGE_LANE_CALL = 'halo2::native_tu15_damage_lane::live_lane(s).admits_vitality('
OBJECT_DAMAGE_LANE_PIN = '673b5a92d9f9258c61ab0f5f7def5d22800ff9f27c271b2a89c06443e2628069'
OBJECT_DAMAGE_LANE_SPAN = re.compile(r'^Lda271:[\s\S]*?(?=^Lda427:)', re.M)
OBJECT_DAMAGE_POST_LANE_PHASES = {
    'da427': ('da4a2', 'native_tu15_damage_attribution_publish',
              'halo2::native_tu15_damage_attribution_publish::publish_live(s, [](auto &v) { run_1e7810(v); });',
              '8def7bce67b2f22460afd3f4c61353c368c01714e429ba6b74f7d77b88e5d81e'),
    'da4a2': ('da538', 'native_tu15_damage_expansion',
              'halo2::native_tu15_damage_expansion::expand_live(s,\n'
              '        [](auto &v) { dispatch(v, 0xce4f0u, 0xda4d7u, false); },\n'
              '        [](auto &v) { run_1e7810(v); });',
              '9aeb4117e38489945ed608e2a5d58f2245290d4ae5be6f730bb6d213aa186248'),
}


def object_damage_post_lane_span(entry, end):
    return re.compile(rf'^L{entry}:[\s\S]*?(?=^L{end}:)', re.M)


def object_damage_setup_bound(entry, name):
    call = f'{OBJECT_DAMAGE_LIVE_SETUP}.{name}()'
    if entry == 'da180':
        return f'    if (!{call}) goto Lda81c;\n    goto Lda1c0;\n'
    return f'L{entry}:\n    {call};\n'


def object_damage_setup_span(entry, end, name):
    first = '^L' + entry + ':' if entry != 'da180' else (
        r'^(?:s\.instruction_literal\(0xda180u\);|' + re.escape(object_damage_setup_bound(entry, name)) + ')')
    return re.compile(first + rf'[\s\S]*?(?=^L{end}:)', re.M)


def install_object_damage_entry(canonical, output):
    if ('void source_run_physics_live_support_tu15(' not in canonical or
            OBJECT_DAMAGE_ENTRY_INCLUDE in output):
        return output, None
    original, prepared = OBJECT_DAMAGE_BODY.search(canonical), OBJECT_DAMAGE_BODY.search(output)
    public_entry = 'case 0xda0d0u:run_da0d0(s);break;'
    if (not original or digest(original) != OBJECT_DAMAGE_ENTRY_PIN or not prepared or
            prepared[1] != 'WorldState' or canonical.count(public_entry) != 1 or output.count(public_entry) != 1):
        raise ValueError('TU1.5 Support object damage owner changed')
    markers = list(OBJECT_DAMAGE_CONTINUATION.finditer(prepared[0]))
    if len(markers) != 1:
        raise ValueError('TU1.5 object damage continuation changed')
    seam = markers[0].start()
    providers = ('dispatch(s,target,0xda119u,false);', 'run_d80a0(s);')
    if any(prepared[0][:seam].count(provider) != 1 for provider in providers):
        raise ValueError('TU1.5 object damage entry provider changed')
    native = '''static void run_da0d0(WorldState &s) {
    halo2::native_tu15_object_damage_entry::ObjectDamageEntry{s}.start(
        [](auto &v) { dispatch(v, 0xdc0b0u, 0xda119u, false); },
        [](auto &v) { run_d80a0(v); });'''
    retained = prepared[0][seam:]
    for address, (end, function_name, pin) in OBJECT_DAMAGE_SETUP_PHASES.items():
        pattern = object_damage_setup_span(address, end, function_name)
        selected = pattern.search(retained)
        if not selected or hashlib.sha256(selected[0].encode()).hexdigest() != pin:
            raise ValueError(f'Prepared LiveSupport damage target setup changed at {address}')
        retained = retained[:selected.start()] + object_damage_setup_bound(address, function_name) + retained[selected.end():]
    lane = OBJECT_DAMAGE_LANE_SPAN.search(retained)
    if not lane or hashlib.sha256(lane[0].encode()).hexdigest() != OBJECT_DAMAGE_LANE_PIN:
        raise ValueError('Prepared LiveSupport material damage lane changed')
    bound_lane = f'''Lda271:
    if (!{OBJECT_DAMAGE_LANE_CALL}[](auto &v) {{ dispatch(v, 0x15f7d0u, 0xda2a4u, false); }}))
        goto Lda777;
    goto Lda427;
'''
    retained = retained[:lane.start()] + bound_lane + retained[lane.end():]
    includes = ''
    for entry, (end, header, call, pin) in OBJECT_DAMAGE_POST_LANE_PHASES.items():
        segment = object_damage_post_lane_span(entry, end).search(retained)
        if not segment or hashlib.sha256(segment[0].encode()).hexdigest() != pin:
            raise ValueError(f'Prepared LiveSupport damage continuation changed at {entry}')
        native_segment = f'L{entry}:\n    {call}\n    goto L{end};\n'
        retained = retained[:segment.start()] + native_segment + retained[segment.end():]
        includes += f'#include "gameplay/units/{header}.hpp"\n'
    return (includes + OBJECT_DAMAGE_LANE_INCLUDE + OBJECT_DAMAGE_SETUP_INCLUDE + OBJECT_DAMAGE_ENTRY_INCLUDE
            + output[:prepared.start()] + native + retained + output[prepared.end():],
            hashlib.sha256(retained.encode()).hexdigest())


def admit_frame_wake(canonical, installed, names):
    # Only this Scene unit owns the inspected LiveState, selector and BCFB0.
    # Partial fixture bindings must never provide the live external entry.
    return (names is None and 'bda50' in installed and 'b9390' in installed and 'be7e0' in installed and
            hashlib.sha256(canonical.encode()).hexdigest() ==
            'f517aae9c1e5581dda02dd7d81509f9f1845e4b49e0f71a90739ca802233f61a')


def install(canonical, output, names=None, *, authored_residuals=False, authored_powered=False):
    """Return the installed entries; authored residuals are opt-in for validation."""
    installed = []
    for name in (BOUND if names is None else names):
        if not admitted(canonical, name):
            continue
        current = body(output, name, complete_cfg=OWNERS[name].get('complete_cfg', False))
        begin, end, prefix_begin, _ = markers(name)
        if not current or prefix_begin in current[0]:
            continue
        current_text = retained(current[0], name)
        authored = name == '13de70' and authored_residuals
        if authored:
            current_text = install_authored_residuals(current_text)
        powered = name == '13de70' and authored_powered
        if powered:
            current_text = install_authored_powered(current_text, body(canonical, name), authored)
        start = current_text.index('{') + 1
        # Scoped query lifetimes enclose native work and resumed instructions.
        prologue = OWNERS[name].get('prologue', '')
        if not current_text.startswith(prologue, start):
            raise ValueError(f'Frame owner {name} query scope changed')
        start += len(prologue)
        output = output[:current.start()] + current_text[:start] + prefix(name, body(canonical, name)) + current_text[start:] + output[current.end():]
        first = FIRST_BODY.search(output)
        if not first or begin in output:
            raise ValueError(f'Frame misc reference {name} needs one unbound unit')
        original = body(canonical, name)
        reference_body = reference(name, original)
        if authored:
            reference_body += (authored_linear_ramp_reference(original) + authored_cubic_reference(original)
                               + authored_clamp_reference(original))
        if powered:
            reference_body += authored_powered_reference(original)
        block = begin + reference_body + end
        output = output[:first.start()] + block + output[first.start():]
        include = OWNERS[name]['include']
        if authored:
            include += AUTHORED_RESIDUAL_HEADERS
            include += '#include "core/native_tu15_authored_transition.hpp"\n'
        if powered:
            include += AUTHORED_POWERED_HEADER
        if include not in output:
            output = include + output
        installed.append(name)
    # This TU has its own LiveState and dispatch. Bind our typed caller only
    # to the inspected specialization that owns the original model routine.
    if ('168ded' in installed and names is None and
            hashlib.sha256(canonical.encode()).hexdigest() ==
            '371ca2b82b0d79ae8aaaa98cd503bc9b5e484e25c8e6f28341cc4f889cd1d9d0'):
        output += '\n#include "gameplay/objects/native_tu15_frame_first_person_models_entry.hpp"\n'
    if admit_frame_wake(canonical, installed, names):
        output += '\n#include "physics/runtime/native_tu15_frame_wake_entry.hpp"\n'
    if names is None:
        output, melee = install_melee_action(canonical, output)
        output, melee_impact = install_melee_impact(canonical, output)
        output, melee_contact = install_melee_contact(canonical, output)
        output, melee_damage_reference = install_melee_damage_reference(canonical, output)
        output, melee_hit_record = install_melee_hit_record(canonical, output)
        output, melee_damage_routing = install_melee_damage_routing(canonical, output)
        output, melee_replication = install_melee_replication(canonical, output)
        output, melee_local_damage = install_melee_local_damage(canonical, output)
        output, damage_initializer = install_damage_request_initializer(canonical, output)
        output, queries = install_pickup_queries(canonical, output)
        output, stock_multiplayer_tick = install_stock_multiplayer_tick(canonical, output)
        output, ammo = install_ammo_transfer(canonical, output)
        output, events = install_ammunition_event(canonical, output)
        output, router = install_game_event_router(canonical, output)
        output, peer = install_peer_identity_lookup(canonical, output)
        output, packet = install_game_event_packet(canonical, output)
        output, publisher = install_game_event_publisher(canonical, output)
        output, allocation = install_game_event_allocation(canonical, output)
        output, publication = install_game_event_publication(canonical, output)
        output, cleanup = install_event_world_cleanup(canonical, output)
        output, allocator_info = install_replication_allocator_info(canonical, output)
        output, block_lookup = install_replication_block_lookup(canonical, output)
        output, descriptor_hash = install_replication_descriptor_hash(canonical, output)
        output, descriptor_validation = install_replication_descriptor_validation(canonical, output)
        output, cache_publication = install_replication_cache_publication(canonical, output)
        output, allocator_release = install_replication_allocator_release(canonical, output)
        output, pool_release = install_replication_pool_release(canonical, output)
        output, reclamation = install_replication_descriptor_reclamation(canonical, output)
        output, backing_release = install_replication_backing_release(canonical, output)
        output, allocator_allocation = install_replication_allocator_allocation(canonical, output)
        output, record_cleanup = install_game_event_record_cleanup(canonical, output)
        output, allocator_compaction = install_replication_allocator_compaction(canonical, output)
        output, replication_synchronization = install_replication_synchronization(canonical, output)
        output, replication_semaphore = install_replication_semaphore(canonical, output)
        output, entity_reservation = install_replication_entity_reservation(canonical, output)
        output, entity_publication = install_replication_entity_publication(canonical, output)
        output, entity_initialization = install_replication_entity_initialization(canonical, output)
        output, entity_buffers = install_replication_entity_buffers(canonical, output)
        output, entity_allocator_router = install_replication_entity_allocator_router(canonical, output)
        installed.extend(melee)
        installed.extend(melee_impact)
        installed.extend(melee_contact)
        installed.extend(melee_damage_reference)
        installed.extend(melee_hit_record)
        installed.extend(melee_damage_routing)
        installed.extend(melee_replication)
        installed.extend(melee_local_damage)
        installed.extend(damage_initializer)
        installed.extend(queries)
        installed.extend(stock_multiplayer_tick)
        installed.extend(ammo)
        installed.extend(events)
        installed.extend(router)
        installed.extend(peer)
        installed.extend(packet)
        installed.extend(publisher)
        installed.extend(allocation)
        installed.extend(publication)
        installed.extend(cleanup)
        installed.extend(allocator_info)
        installed.extend(block_lookup)
        installed.extend(descriptor_hash)
        installed.extend(descriptor_validation)
        installed.extend(cache_publication)
        installed.extend(allocator_release)
        installed.extend(pool_release)
        installed.extend(reclamation)
        installed.extend(backing_release)
        installed.extend(allocator_allocation)
        installed.extend(record_cleanup)
        installed.extend(allocator_compaction)
        installed.extend(replication_synchronization)
        installed.extend(replication_semaphore)
        installed.extend(entity_reservation)
        installed.extend(entity_publication)
        installed.extend(entity_initialization)
        installed.extend(entity_buffers)
        installed.extend(entity_allocator_router)
    return output, installed
