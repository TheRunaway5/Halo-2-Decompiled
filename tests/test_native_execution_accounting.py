#!/usr/bin/env python3
"""Exercise route accounting without replacing/disabling instruction services."""
import json
import hashlib
from collections import Counter
import re
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest
from unittest import mock

ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'tools'))
from instrument_native_execution import encode_manifest,instrument,instrument_translation
from native_observed_bsp_point_leaf_replacements import INCLUDE, LIVE, install as install_point_leaf
from native_execution_report import SCALAR_FIELDS, STACK_FIELDS, analyze, decode_manifest, frame_loop, observe_stack, stack_report
from native_service_observations import NATIVE_SERVICE_OBSERVATIONS
from native_execution_report import decoded_dispatch_links
from validate_local_presentation_world import command_field_counts, command_field_evidence
from validate_local_presentation_world import executor_totals, frame_transfer_checks, transfer_totals

REPORTS={}

FIXTURE=r'''
#include <functional>
#include <stdexcept>
#include <iostream>
#include <thread>
#include <vector>
#include <xmmintrin.h>
namespace halo2 {enum class SourcePhysicsContactImage {MapPack11,TitleUpdate15};}
struct State {
 halo2::SourcePhysicsContactImage image=halo2::SourcePhysicsContactImage::TitleUpdate15;
 struct {std::function<void(unsigned)> instruction;} services;
 bool native{},child_native{};int depth{};unsigned visits{},gp[2]{};
 void instruction_literal(unsigned pc){if(services.instruction)services.instruction(pc);}
};
static void run_200(State &s) {
 if(s.child_native)return;
 if(s.services.instruction){s.services.instruction(0x200u);}++s.visits;
}
[[gnu::noinline]] static void run_100(State &s) {
 if(s.native){run_200(s);return;}
L100: if(s.services.instruction){s.services.instruction(0x100u);}++s.visits;run_200(s);
 for(unsigned n=0;n<2;++n){if(s.services.instruction)s.services.instruction(0x101u);++s.visits;}
}
static void run_300(State &s) {
 s.instruction_literal(0x300u);++s.visits;if(s.depth-->0)run_300(s);
}
static void run_400(State &s) {
 if(s.services.instruction){s.services.instruction(0x400u);}throw std::runtime_error("after body");
}
static void run_500(State &s) {
 if(s.native)throw std::runtime_error("before body");
 if(s.services.instruction){s.services.instruction(0x500u);}
}
static void run_600(State &s, const std::function<void()> &observer={}) {
 if(s.services.instruction){s.services.instruction(0x600u);}++s.visits;
}
static void run_700(State &s) {
 if(s.services.instruction){s.services.instruction(0x700u);}++s.visits;
}
static void run_800(State &s) {
 if(s.services.instruction){s.services.instruction(0x800u);}
 s.gp[1]=3;do {++s.visits;--s.gp[1];if(s.gp[1]&&s.services.instruction)s.services.instruction(0x800u);}while(s.gp[1]);
}
static void run_900(State &s) {
 if(s.services.instruction){s.services.instruction(0x900u);}
}
int main(){
 _mm_setcsr(0x5fc1u);State s;unsigned callbacks{};
 // The registry and function-local counter both initialize concurrently.
 {std::vector<std::thread> cold;for(unsigned n=0;n<4;++n)cold.emplace_back([]{State t;run_900(t);});for(auto& t:cold)t.join();}
 // Disabled service callbacks must not hide translated body execution.
 s.native=true;run_100(s);s.native=false;s.child_native=true;run_100(s);
 s.depth=2;run_300(s);try{run_400(s);}catch(const std::runtime_error&){}
 run_800(s);
 s.native=true;try{run_500(s);}catch(const std::runtime_error&){}
 s.image=halo2::SourcePhysicsContactImage::MapPack11;run_100(s);
 // Counts remain independent when a real callback is present too.
 s.services.instruction=[&](unsigned){++callbacks;};run_600(s);
 std::vector<std::thread> threads;
 for(unsigned n=0;n<4;++n)threads.emplace_back([]{State t;for(unsigned k=0;k<1000;++k){if(k&1)run_600(t);else run_700(t);}});
 for(auto& t:threads)t.join();
 std::cout<<s.visits<<' '<<callbacks<<' '<<_mm_getcsr()<<'\n';
}
'''


class Accounting(unittest.TestCase):
    def setUp(self):
        self.temp=tempfile.TemporaryDirectory(dir=os.environ.get('HALO2_TEST_SCRATCH'))
        self.addCleanup(self.temp.cleanup);self.directory=Path(self.temp.name)

    def test_update_calls_support_isolated_specialization(self):
        # The production build can load the pass by file name. Late installers
        # need the same sibling search path as the initial operand pass.
        script = r"""
import importlib.util
from pathlib import Path
import sys
root = Path(sys.argv[1])
before = tuple(sys.path)
assert str(root / 'tools') not in before
spec = importlib.util.spec_from_file_location('isolated', root / 'tools/specialize_native_operands.py')
module = importlib.util.module_from_spec(spec)
spec.loader.exec_module(module)
source = (root / 'src/gameplay/units/death_cycle_runtime_tu15_generated.cpp').read_text()
selected, receipt = module.specialize(source)
assert selected.count('#define HALO2_FRAME_UPDATE_DEATH 1') == 1
assert tuple(sys.path) == before
"""
        subprocess.run([sys.executable, '-I', '-B', '-c', script, str(ROOT)], check=True)

    def test_update_calls_keep_their_selected_private_children(self):
        from specialize_native_operands import bind_frame_update_calls, specialize
        for path, label, entries in (
                ('rendering/renderer/source_scene_device_constructor_tu15_generated.cpp', 'SCENE', ('1179c0', '10b840')),
                ('gameplay/units/death_cycle_runtime_tu15_generated.cpp', 'DEATH', ('1030f0',)),
                ('gameplay/units/source_damage_delivery_runtime_generated.cpp', 'DAMAGE', ('d73e0',))):
            with self.subTest(owner=path):
                source = (ROOT / 'src' / path).read_text()
                selected, receipt = specialize(source)
                marker = f'#define HALO2_FRAME_UPDATE_{label} 1'
                self.assertEqual(selected.count(marker), 1)
                self.assertEqual(receipt['specialized_sha256'], hashlib.sha256(selected.encode()).hexdigest())
                before = selected.split(marker, 1)[0].removesuffix('\n')
                self.assertEqual(bind_frame_update_calls(source, before), selected)
                self.assertEqual(bind_frame_update_calls(source + '\n', before), before)
                with self.assertRaises(ValueError):
                    bind_frame_update_calls(source, source)
                for entry in entries:
                    dispatch = f'case 0x{entry}u:run_{entry}(s);break;'
                    with self.assertRaises(ValueError):
                        bind_frame_update_calls(source, before.replace(dispatch, ''))
                    with self.assertRaises(ValueError):
                        bind_frame_update_calls(source, before + dispatch)

    def test_dynamic_cpu_evidence_requires_same_thread_factory_and_pose_trace(self):
        from validate_local_presentation_world import dynamic_cpu_comparisons, dynamic_cpu_evidence

        def report(hits):
            log = ('Dynamic CPU comparison: calls=12 vertices=960 reuses=%d reused_vertices=%d '
                   'repeated=9 repeated_vertices=720 sticky=1 status=0 error=0 sha256=%s'
                   % (hits, hits * 80, 'a' * 64))
            return dict(dynamic_cpu=dict(requests=12, vertices=960, reuses=hits, reused_vertices=80*hits,
                                         updated_poses=0, updated_vertices=0),
                        dynamic_cpu_comparisons=dynamic_cpu_comparisons(log))

        control, candidate = report(7), report(5)
        candidate['dynamic_cpu'].update(updated_poses=3, updated_vertices=240)
        self.assertTrue(dynamic_cpu_evidence(control, candidate))
        self.assertFalse(dynamic_cpu_evidence(candidate, control))
        self.assertFalse(dynamic_cpu_evidence(control, dict(candidate, dynamic_cpu_comparisons=[])))
        for k, value in (('reuses', 7), ('reused_vertices', 560), ('sha256', 'b' * 64), ('repeated', 8),
                         ('repeated_vertices', 640), ('calls', 13), ('vertices', 902), ('sticky', 5)):
            with self.subTest(field=k):
                rows = [dict(candidate['dynamic_cpu_comparisons'][0], **{k: value})]
                self.assertFalse(dynamic_cpu_evidence(control, dict(candidate, dynamic_cpu_comparisons=rows)))
        for key in candidate['dynamic_cpu_comparisons'][0]:
            row = candidate['dynamic_cpu_comparisons'][0].copy()
            del row[key]
            self.assertFalse(dynamic_cpu_evidence(control, dict(candidate, dynamic_cpu_comparisons=[row])))

    def test_frame_call_counts_and_selected_work(self):
        valid = {
            'vehicle_section_skins': dict(requests=52, compact=38, poses=4, corners=8192,
                                          inputs=3470, draws=6, selected=10240),
            'vehicle_section_deformation': dict(poses=4, deferred=3, inputs=1800, selected=760,
                                                 full=1, completed=185),
            'motion_sensor_masks': dict(visible=10, direct=8, single=1, quarters=7, fallback=2, pixels=45056),
            'lens_plan': dict(calls=17, direct=15, normal=11, special=3, pair=1, checked=2, inputs=90),
            'view_model_roots': dict(calls=21, published=19, direct=18, faults=1, stores=95),
            'instance_query': dict(calls=18, direct=10, policy=1, inputs=2, target=1,
                                   writes=3, faults=0, guards=1, late=0, arguments=90, collection=6),
            'update_calls': dict(calls=29, direct=27, machines=11, devices=10, deaths=4,
                                 damage=2, declined=2, stopped=1),
            'frame_body_queries': dict(calls=30, direct=21, policy=4, inputs=3, writes=2, seats=8,
                                       vehicles=4, weapons=5, placements=3, effects=1, masks=16, hits=12, stores=42),
            'frame_inverses': dict(calls=13, direct=9, policy=1, inputs=1, writes=2, components=4,
                                   targets=2, nodes=3, presented=2, cleared=1, stores=135),
            'dynamic_cpu': dict(requests=34, reuses=9, vertices=12000, reused_vertices=4000,
                                updated_poses=21, updated_vertices=7380),
            'phantom_channels': dict(calls=29, direct=17, policy=2, inputs=7, writes=3,
                                     linear=9, angular=8, defaults=12, stores=68),
            'fade_model': dict(calls=7, direct=6, declined=1, conversions=12, stores=75),
            'fade_shadow': dict(calls=3, direct=3, declined=0, conversions=6, stores=38),
            'player_walk': dict(direct=576, linked=384, active=192, matched=252, skipped=1140,
                                scans=382, saved=345, stores=9137, declined=520),
            'effect_datum_calls': dict(calls=29, direct=22, policy=5, stack=2, particles=7,
                                       emitters=3, parts=2, elements=9, locations=1, stopped=6),
        }
        self.assertEqual(frame_transfer_checks(valid), dict.fromkeys(valid, True))
        for kind, row in valid.items():
            for field in row:
                with self.subTest(kind=kind, field=field):
                    incomplete = row.copy()
                    del incomplete[field]
                    self.assertFalse(frame_transfer_checks({**valid, kind: incomplete})[kind])
        for kind, changes in (
            ('vehicle_section_deformation', dict(poses=3, deferred=5, inputs=3471, selected=1616,
                                                 full=0, completed=0)),
            ('motion_sensor_masks', dict(visible=11, fallback=3, quarters=6, pixels=45055)),
            ('lens_plan', dict(special=2, inputs=89, checked=1)),
            ('view_model_roots', dict(calls=18, published=20, direct=20, faults=19, stores=94)),
            ('instance_query', dict(calls=19, direct=9, policy=2, inputs=1, target=2,
                                    writes=2, faults=1, guards=2, late=11, arguments=89, collection=11)),
            ('update_calls', dict(calls=30, direct=26, machines=8, devices=9, deaths=5,
                                  damage=3, declined=1, stopped=28)),
            ('frame_body_queries', dict(calls=31, direct=22, policy=3, inputs=2, writes=3, seats=7,
                                        vehicles=3, weapons=6, placements=2, effects=2, masks=22, hits=17, stores=43)),
            ('frame_inverses', dict(calls=12, direct=10, policy=2, components=5, targets=3,
                                    nodes=4, presented=5, cleared=10, stores=136)),
            ('dynamic_cpu', dict(requests=29, reuses=14, vertices=11379, reused_vertices=4621,
                                 updated_poses=0, updated_vertices=1343)),
            ('phantom_channels', dict(calls=28, direct=16, policy=4, inputs=3, writes=0,
                                      linear=10, angular=9, defaults=18, stores=67)),
            ('fade_shadow', dict(conversions=4, stores=35, declined=1)),
            ('fade_model', dict(stores=85, calls=8)),
            ('player_walk', dict(stores=9136, saved=250, skipped=1139, active=193, matched=346)),
            ('effect_datum_calls', dict(direct=21, stopped=23, stack=3, particles=6)),
        ):
            for field, value in changes.items():
                with self.subTest(kind=kind, field=field):
                    changed = {**valid[kind], field: value}
                    self.assertFalse(frame_transfer_checks({**valid, kind: changed})[kind])
        full = dict(poses=4, deferred=0, inputs=0, selected=0, full=0, completed=0)
        fallback = dict(visible=2, direct=0, single=0, quarters=0, fallback=2, pixels=0)
        reference = dict(valid, vehicle_section_deformation=full, motion_sensor_masks=fallback)
        reference['dynamic_cpu'] = dict(valid['dynamic_cpu'], updated_poses=0, updated_vertices=0)
        self.assertTrue(all(frame_transfer_checks(reference).values()))
        channels = dict(calls=9, positions=3, clamps=2, policy=1, inputs=1, descriptor=1, writes=1,
                        requests=13, reuses=8, stores=103, faults=0)
        readers = dict(pc_1ce8f6=3, pc_1ce839=5, pc_1cec91=5)
        for changes, sites, ok in (
            ({}, {}, True), (dict(calls=8), {}, False), (dict(descriptor=-1, writes=3), {}, False),
            (dict(reuses=7), {}, False), (dict(stores=102), {}, False), (dict(faults=6), {}, False),
            (dict(requests=14, reuses=9), {}, False), ({}, dict(pc_1ce839=4), False),
            ({}, dict(pc_1ce8f6=2), False), ({}, dict(pc_1cec91=4), False),
            (dict(faults=1, requests=11, reuses=6), dict(pc_1ce839=4, pc_1cec91=4), True),
            (dict(faults=1, requests=10, reuses=5), {}, False),
        ):
            result = dict(channel_positions={**channels, **changes}, descriptor_typed_returns={**readers, **sites})
            self.assertEqual(frame_transfer_checks(result)['channel_positions'], ok)
        surfaces = dict(calls=12, batches=6, policy=1, inputs=2, writes=3, stores=75, keys=25,
                        checked=22, reuses=17)
        for changes, ok in (({}, True), (dict(checked=0, reuses=0), True),
                            (dict(batches=0, calls=6, checked=0, reuses=0, keys=0, stores=0), True),
                            (dict(stores=76), False), (dict(calls=11), False), (dict(batches=5), False),
                            (dict(checked=17), False), (dict(checked=24), False), (dict(reuses=-1), False),
                            (dict(checked=26, reuses=20), False), (dict(checked=0, reuses=0, keys=11, stores=33), False),
                            (dict(policy=-1, calls=10), False), (dict(inputs=-1, calls=9), False),
                            (dict(writes=-1, calls=8), False)):
            result = dict(surface_filters={**surfaces, **changes})
            self.assertEqual(frame_transfer_checks(result)['surface_filters'], ok)
        for key in surfaces:
            data = dict(surfaces)
            del data[key]
            self.assertFalse(frame_transfer_checks(dict(surface_filters=data))['surface_filters'])
        programs = dict(calls=16, direct=8, policy=1, inputs=2, writes=5, stores=112, faults=0)
        for changes, ok in (({}, True), (dict(direct=0, calls=8, stores=0), True),
                            (dict(calls=15), False), (dict(direct=7), False), (dict(faults=1), False),
                            (dict(inputs=-1, calls=13), False), (dict(policy=-1, calls=14), False),
                            (dict(writes=-1, calls=10), False), (dict(stores=111), False)):
            result = dict(mopp_programs={**programs, **changes})
            self.assertEqual(frame_transfer_checks(result)['mopp_programs'], ok)
        for key in programs:
            data = dict(programs)
            del data[key]
            self.assertFalse(frame_transfer_checks(dict(mopp_programs=data))['mopp_programs'])
        sample = dict(calls=14, direct=8, policy=1, inputs=2, target=1, writes=2, stores=168)
        for current, changes, ok in ((8, {}, True), (9, {}, True), (7, {}, False), (0, {}, False),
                                     (8, dict(calls=15), False), (8, dict(stores=167), False),
                                     (8, dict(target=-1, writes=4), False), (0, dict(direct=0, calls=6, stores=0), True)):
            result = dict(frame_acceleration={**sample, **changes}, motion_vectors=dict(object_linear=current))
            self.assertEqual(frame_transfer_checks(result)['frame_acceleration'], ok)
        for hits, masks, ok in ((0, 0, True), (21, 21, True), (1, 0, False), (-1, 0, False), (1, 22, False)):
            body = dict(valid['frame_body_queries'], hits=hits, masks=masks)
            self.assertEqual(frame_transfer_checks({'frame_body_queries': body})['frame_body_queries'], ok)
        for late, faults, arguments, ok in ((1, 0, 81, True), (1, 0, 91, False),
                                           (0, 1, 97, True), (0, 1, 100, False)):
            query = dict(valid['instance_query'], calls=18 + faults, late=late, faults=faults,
                         arguments=arguments)
            self.assertEqual(frame_transfer_checks({'instance_query': query})['instance_query'], ok)
        for collection, ok in ((-1, False), (0, True), (10, True), (11, False)):
            query = dict(valid['instance_query'], collection=collection)
            self.assertEqual(frame_transfer_checks({'instance_query': query})['instance_query'], ok)
        service_rows = [dict(site=site, target=target, route=route, calls=calls)
                        for site, target, route, calls in (
                            ('10dd5b', '1179c0', 'callback', 11), ('10dd5b', '10b840', 'callback', 10),
                            ('10dd5b', '1030f0', 'callback', 4), ('be557', 'd8330', 'routed', 2),
                            ('be557', 'd8330', 'direct', 50))]
        self.assertTrue(frame_transfer_checks(dict(valid, services=service_rows))['update_services'])
        for i in range(4):
            rows = service_rows.copy()
            rows[i] = dict(rows[i], calls=rows[i]['calls'] - 1)
            self.assertFalse(frame_transfer_checks(dict(valid, services=rows))['update_services'])
        swapped = dict(valid['update_calls'], machines=10, devices=11)
        checks = frame_transfer_checks(dict(valid, update_calls=swapped, services=service_rows))
        self.assertTrue(checks['update_calls'])
        self.assertFalse(checks['update_services'])
        for posted in (16, 17, 18):
            totals = dict(valid, type_objects={'posted': posted}, damage_object={'posted': 12})
            self.assertEqual(frame_transfer_checks(totals)['update_calls'], posted == 17)

    def test_aim_targets_preserve_early_rejection_and_push_counts(self):
        log = ('Native aim targets: calls=11 batches=8 direct=12 shared=63 stores=300 entered=5 finished=2 '
               'policy=1 frame=1 writes=1 input=1 candidate=3 sibling=2 type=6 header=4 object=2\n')
        totals = executor_totals(log * 2, 'Native aim targets: ')
        self.assertEqual(totals['direct'], 24)

        def accepted(row):
            return frame_transfer_checks({'aim_targets': row})['aim_targets']

        self.assertTrue(accepted(totals))
        for field in totals:
            with self.subTest(field=field):
                self.assertFalse(accepted({k: v for k, v in totals.items() if k != field}))
                self.assertFalse(accepted(dict(totals, **{field: totals[field] + 1})))
        self.assertFalse(accepted(dict(totals, batches=0, shared=7 * (totals['direct'] + totals['entered']))))
        self.assertFalse(accepted(dict(totals, finished=9, calls=27)))
        self.assertFalse(accepted(dict(totals, header=-1, type=21)))

    def test_command_fields_cross_check_independent_walk_and_emit_counts(self):
        log = """Native40E80 command fields: planes=5 banks=7 transparent=3
Native40E80 store batches: packets=3 banks=6
Native40E80 plane storage: inspected=1 reused=5
Emit41030 stats: native=9 reference=2 residual=1 banks=6 transparent=3
"""
        rows = command_field_counts(log * 2)
        self.assertEqual(rows['direct'], dict(planes=10, banks=14, transparent=6))
        self.assertTrue(command_field_evidence(rows, required=True))
        self.assertFalse(command_field_evidence(rows, disabled=True))
        self.assertFalse(command_field_evidence(command_field_counts(''), required=True))
        zero = dict(rows, direct=dict.fromkeys(rows['direct'], 0))
        self.assertTrue(command_field_evidence(zero, disabled=True))
        self.assertFalse(command_field_evidence(zero, required=True))
        for name, fields in rows.items():
            for key in fields:
                partial = dict(fields)
                del partial[key]
                self.assertFalse(command_field_evidence(dict(rows, **{name: partial})))
        for name, field, value in (('direct', 'planes', 11), ('direct', 'banks', 15),
                                   ('direct', 'transparent', 7), ('planes', 'reused', 9),
                                   ('batches', 'packets', 5), ('emits', 'native', 17),
                                   ('emits', 'banks', 11), ('emits', 'transparent', 5)):
            with self.subTest(name=name, field=field):
                changed = dict(rows, **{name: dict(rows[name], **{field: value})})
                self.assertFalse(command_field_evidence(changed))

    def test_model_cache_links_count_only_reused_validation(self):
        label = 'Model cache links: '
        log = (label + 'contexts=1 checks=2 tables=6 stamps=1 repeated=2\n'
               + label + 'contexts=4 checks=8 tables=10 stamps=3 repeated=0\n')
        data = executor_totals(log, label)
        self.assertEqual(data, dict(contexts=5, checks=10, tables=16, stamps=4, repeated=2))
        valid = lambda sample: frame_transfer_checks({'model_cache_links': sample})['model_cache_links']
        self.assertTrue(valid(data))
        self.assertTrue(valid(dict(contexts=0, checks=0, tables=0, stamps=0, repeated=7)))
        self.assertFalse(valid(dict(data, checks=9)))
        for key in data:
            self.assertFalse(valid({k: v for k, v in data.items() if k != key}))
            self.assertFalse(valid({**data, key: -1}))

    def test_frame_transfers_count_only_successful_calls_and_reached_saves(self):
        log = """Native marker groups: calls=3 hits=1 empty=1 stores=5 refused=1
Native marker groups: calls=1 hits=0 empty=1 stores=1 refused=0
Native marker emission: calls=3 selected=2 opened=1 stores=32 refused=0 resumed=4 invalidated=1
Native indexed gate: calls=3 elements=1 views=1 locations=0 basis=0 activity=1 matches=1 stores=6 policy=0 inputs=1 writes=0
Native pair transforms: relative=2 collections=1 normals=1 types=2 contacts=4 scaled=1 stores=107 policy=0 inputs=0 writes=0
Native frame attachments: reservations=3 probes=6 stores=12 declined=1 caller_stores=9
Native frame attachment lens: pairs=9 reads=108 declined=1
Native object scalar: calls=6 first=1 second=1 contrails=1 one=3 zero=2 absent=1 stores=67 policy=0 inputs=0 writes=0 cached=1 authored=1 emitters=1 parameters=1 sources=1
Native light scalar: calls=27 active=20 policy=0 arguments=1 writes=0 faults=0
Native effect event fields: calls=6 groups=42 reads=91 stack_reads=18 refused=2 policy=1 separate=2 ordered=3
Native resource scans: calls=7 empty=2 rows=22 queries=8 stores=57 policy=1 inputs=2 capacity=0 fences=3 writes=1
Native frame light reconnect: calls=19 tick=15 placement=4 stores=42 declined=2 faults=2
Native node rebuild: calls=8 placement=6 motion=2 stores=18 declined=3 faults=1
Native effect basis fields: calls=29 accepted=23 reads=542 stack_reads=46 fallback_reads=10 stores=207
Native pair simplex: calls=19 faults=1 policy=4 inputs=3 stores=160
Native effect location fields: calls=29 accepted=23 reads=402 fallback_reads=12 copies=21 stores=273
Native frame object sound: calls=16 channel=12 relation=4 stores=44 inputs=19 declined=3 faults=1
Native collection arguments: filters=11 shapes=9 queries=5 stores=212 policy=1 inputs=2 target=1 refused=4 faults=3
Native body snapshot: calls=26 moving=7 fixed=4 stores=259 policy=5 composed=4 inputs=3 alias=2 outputs=1
Native body rotation: calls=13 positive=4 diagonal=3 stores=70 policy=1 inputs=2 outputs=3
Native particle direction: calls=19 animation=7 rotation=6 scaled=9 stores=66 policy=1 inputs=2 outputs=3
Native component island: calls=18 direct=12 policy=2 inputs=1 writes=3 tick=7 cluster=5 empty=3 active=4 rows=13 stores=113
Native phantom velocity: calls=15 direct=8 policy=1 inputs=4 writes=2 notify=3 linear=4 angular=3 stores=57
Native component frame: calls=15 direct=8 policy=1 inputs=4 writes=2 single=5 multiple=3 presented=7 parent=3 stores=238
Native frame surface polygons: structures=4 instances=3 raw=3 policy=1 inputs=2 guarded=3 stores=37
Model submission defaults: grouped=7 scalar=2
Native MOPP ray arguments: shapes=7 collectors=8 reloaded=3 policy=4 inputs=6 target=3 refused=1 faults=2
Native frame sphere bounds: calls=14 stores=140 policy=4 inputs=3 target=1 refused=2
Native bound sweep: calls=37 direct=35 declined=2 arguments=140 locals=70 lanes=350 stores=210 growth=7 faults=0
Native bound reserve: calls=17 direct=13 declined=4 first=7 second=6 arguments=13 fields=52 stores=305 allocator=3
Native bound compose: calls=10 direct=9 declined=1 arguments=18 vectors=180 stores=207
Native frame fixed queries: calls=24 direct=21 policy=2 inputs=1 clamp=1 acceleration=2 kind=3 lights=4 motion=5 particle=6
Native contact material: calls=17 direct=15 policy=1 inputs=1 instance=2 global=9 defaults=3 stopped=1
Native frame integer queries: calls=19 direct=17 policy=2 inputs=0 cluster=1 hierarchy=2 slot=3 kind=4 both=5 channel=1 hold=1 stopped=1
Native effect vector transfer: calls=13 direct=10 declined=3
Native attachment scale: calls=12 named=10 declined=4 faults=1
Native first person camera inputs: calls=14 basis=6 inverse=4 cleared=1 policy=1 inputs=2 writes=1 stores=180
Native first person attachment inputs: calls=21 managers=8 weights=6 policy=1 inputs=2 writes=1 curves=3 nested=5 stores=19
Native frame local shape types: calls=14 direct=10 policy=2 inputs=1 other=1 collection=4 swept=5 cache=1 type_23=4 type_24=6
Native frame moving shape types: calls=14 direct=10 policy=3 inputs=1 first=5 second=4 refresh=1
Native light model view: calls=14 direct=10 parented=3 policy=2 inputs=1 writes=1 stores=423
Object function rows: calls=10 indexed=8 scanned=2
Object function literals: calls=11 forwarded=6 remapped=5 mcc=8 changed=4
Native particle root ray: calls=12 published=10 direct=7 refused=2 resumed=2 faults=1 arguments=42 stores=70
Native frame wake: calls=19 direct=13 policy=3 inputs=2 faults=1 component=10 pose=3
Native item detach: calls=12 direct=8 detached=1 empty=2 absent=5 members=2 secondary=1 refused=1 stores=41
Native frame damage object: calls=11 posted=9 direct=8 declined=2 missed=1 inputs=8 stores=40
Native frame body matrix: calls=19 direct=12 policy=1 inputs=2 offset=3 writes=1 marker=8 row=4 stores=264 presented=10
Native frame HUD reserve: calls=13 direct=10 policy=1 inputs=1 writes=1 team=4 mask=3 linked=2 vehicle=5 stores=96
Native frame emitter basis: calls=13 direct=10 policy=1 inputs=1 writes=1 euler=4 product=6 stores=190
Native frame loop root: calls=13 direct=10 visible=5 policy=1 inputs=1 writes=1
Native frame audio root: calls=13 direct=10 policy=1 inputs=1 writes=1 chained=2 active=6 locations=6 stores=50
Native frame audio distance: calls=7 direct=4 pan=1 gain=2 background=1 inside=3 outside=1 stores=24 policy=1 inputs=1 writes=1
Native frame audio distance: calls=5 direct=3 pan=1 gain=1 background=1 inside=2 outside=1 stores=18 policy=2 inputs=0 writes=0
Native frame audio scalar: calls=1 direct=1 sources=1 parameters=0 declined=0 inputs=3 stores=11 returns=1 faults=0
Native sphere ray transfer: calls=9 direct=7 declined=2 positive=3 negative=4 finished=6 interrupted=1 features=81 origins=80 directions=80 outputs=6
Native type objects: calls=39 posted=37 routed=36 machines=20 deaths=11 devices=4 declined=2 missed=2 stores=74
Native wheel contacts: calls=25 first=12 second=10 policy=1 refused=2 faults=1 stores=358 inputs=44 restored=19 empty=11 missing=9 members=5 children=20 candidates=16 visits=15 skipped=3 declines=13 lists=5 selected=4 child_inputs=43 child_stores=199
Native frame contact key: calls=27 direct=22 policy=1 inputs=2 writes=2 indexed=12 pairs=7 matches=18 arguments=270 stores=438 moving_calls=6 moving_direct=4
Placement portal disks: direct=10 vertices=43 fallback=1 exceptional=0
Native presented locations: checks=10 secondary=4 inactive=2 reused=7 stale=1 walks_saved=10
Shadow object runs: windows=0 reused=0 uses=0
Deferred node chains: attempts=14 direct=10 nodes=55 stores=1100 disabled=1 ranges=1 math=1 refused=1 claimed=2 claimed_nodes=28
Native cast controls: calls=24 mask=9 restore=8 invalid=2 stores=306 policy=3 inputs=2 writes=2
Vehicle section skins: requests=52 compact=38 poses=4 corners=8192 inputs=3470 draws=6 selected=10240
Native render object rows: queues=4 rows=21 validated=16 batches=3 bodies=9 resolved=8
Model scalar stores main: builds=6 attempts=41 direct=27 bytes=61 refused=7 ineligible=7
Model scalar stores main: builds=1 attempts=2 direct=1 bytes=4 refused=1 ineligible=0
Model scalar stores light: builds=3 attempts=24 direct=21 bytes=84 refused=0 ineligible=3
Native swarm inputs: calls=14 swarm=4 particle=6 empty=2 properties=40 scratch=9 stores=275 policy=1 inputs=1 writes=2 faults=0
Native inline bitmap stamps: model=5 combat=6 retained=8 direct=6 ordinary=5 policy=1 reference=0 declined=1 mismatch=0 changed=3 bytes=144
Native frame object marker: calls=12 stores=48 inputs=11 declined=2 faults=1
Native motion position: calls=20 direct=17 presented=10 declined=3 faults=4
Native body island: calls=31 transform=6 tick=19 presented=7 declined=6 faults=2
Native marked submission: calls=23 direct=17 declined=6 arguments=34 handle_reads=13 handle_fallback=2 stores=51
Native weld predicate: calls=16 rejected=9 normal=14 separation=8 stores=150 policy=2 layout=1 guarded=5
Native move nodes: calls=18 matrices=8 bounds=6 changed=4 stores=30 declined=3 faults=1
Native node storage: matrices=8 bounds=6 initialized=512 full=229376
Native eager node storage: unchanged=2 matrices=4 bounds=2 rebuilds=1 consumers=2 initialized=180224
Native eager node storage: unchanged=1 matrices=0 bounds=0 rebuilds=0 consumers=0 initialized=16384
Native consumer node storage: deferred=4 updates=3 rebuilds=2 states=1 products=1 initialized=1280 full=180224
Native rebuild storage: calls=3 initialized=840 full=49152
Native rebuild storage: calls=2 initialized=80 full=32768
Native effect update: calls=16 direct=14 declined=2 follow=6 activity=3 advance=5 arguments=19 stores=30 handles=10 steps=5
Native frame object leaves: calls=15 direction=6 location=9 stores=15 inputs=24 spills=31 declined=2 faults=1
Native effect systems: calls=21 direct=18 declined=3 systems=10 first=3 following=5 stores=52 handles=10 cursors=8 modes=7 effects=6
Native frame camera product: calls=7 inputs=14 stores=77 declined=2
Native frame attachment product: calls=3 inputs=6 stores=33 declined=4
Native frame attachment resets: calls=3 inputs=15 stores=126 declined=2
Native record step: calls=13 direct=8 records=3 exhausted=5 policy=2 frame=2 faults=1
Native hull support: calls=28 first=5 second=6 boxes=7 reads=36 policy=4 frame=2 target=3 faults=1
Native frame kind slots: calls=19 direct=10 policy=4 inputs=3 writes=2 matched=2 listed=3 empty=4 found=1 stores=45
Native frame orientation: calls=20 direct=10 policy=4 inputs=3 writes=2 floating=1 attached=2 flagged=3 definitions=4 upright=1 stores=40
Native machine property: calls=15 absent=2 unsupported=3 published=4 policy=2 inputs=2 writes=2 stores=83
Native convex bounds: calls=19 direct=9 reads=27 policy=3 frame=4 target=2 faults=1
Native agent pairs: calls=4 faults=1 inputs=10 stores=45 policy=1 layout=1
Native agent pairs: calls=2 faults=0 inputs=4 stores=18 policy=0 layout=0
Native frame damage marker: calls=5 policy=1 refused=2
Native camera aim: calls=7 direct=4 declined=2 faults=1 inputs=15 reads=9 returns=4 stores=20
Native camera basis: calls=10 direct=6 declined=3 faults=1 axes=2 fields=50 stores=56
Native frame sphere flood: calls=5 machine=2 inputs=25 stores=35 visits=19 policy=2 declined=4 invalidated=1 faults=1
Native player sphere: calls=5 direct=4 declined=1 faults=0 inputs=28 stores=44 claims=4 resumes=3 invalidated=0 reads=20 returns=4
Native facing basis: calls=7 direct=4 policy=1 inputs=2 stores=76 components=24 reads=72
Native collection update: calls=10 direct=5 policy=2 layout=2 guarded=1 arguments=15 fields=20 stores=45
Native gameplay rays: raised=2 center=3 segment=1 target=4 muzzle=2 offset=7 shifted=6 occlusion=4 faults=1 policy=5 inputs=7 arguments=180
Native steering power: updates=6 bound=5 calls=4 faults=1 policy=0 remap=1 layout=0 values=0 inputs=10 stores=35
Native steering power: updates=4 bound=4 calls=2 faults=0 policy=0 remap=0 layout=1 values=1 inputs=4 stores=14
Native frame marker rotation: calls=3 inputs=12 stores=39 unbound=0 observed=1 remap=2 policy=1 bounds=4 aliases=2 writes=0
Native first person models: calls=14 direct=8 policy=1 inputs=2 writes=3 faults=1
Native channel seeks: calls=12 direct=9 resources=8 policy=2 inputs=1 writes=0 faults=2
Native frame record views: calls=7 faults=1 inputs=48 stores=176 policy=3 layout=2 clock=1
Native effect basis transfer: calls=15 direct=9 policy=2 inputs=1 aliases=2 writes=1 views=18 stores=99
Native world effect locations: batches=13 direct=11 empty=2 copies=1 products=8 inputs=1 adjustments=1 verified=11
Native frame vehicle calls: animation=6 suspension=3 idle=1 faults=1 handles=10 stores=30 requests=5 fields=15 writes=20 resolves=4 resolve_fields=12 returns=8 policy=2 remap=1 layout=0
Native effect parts transfer: calls=17 direct=9 declined=8 handles=9 repeats=7 locations=12 scales=11 fields=3 ordered=1 stores=36
Native effect body transfer: calls=24 direct=18 declined=6 roots=10 lights=8 masks=13 hits=12 stores=72
Native effect scalar transfer: calls=11 direct=8 declined=3 inputs=24 stores=88
Native contrail scalar transfer: calls=8 direct=6 declined=2 inputs=18 stores=66
Native simplex: initialized=45 first=15 last_first=3 hull_initialized=3 hull_first=3 hull_last_first=1
Native collection simplex: initialized=30 first=12 last_first=4 hull_initialized=0 hull_first=0 hull_last_first=0
Native frame marker parents: calls=24 direct=12 unbound=1 observed=2 cursor=1 policy=1 packet=1 audio_fp=2 callback=1 inputs=2 writes=1 synced=3 control=2 status=3 mxcsr_control=2 mxcsr_status=4 backend=1 policy_bank=0 policy_table=1 policy_binding=0 policy_world=0 policy_owner=0 policy_literal=0 policy_trace=0 policy_handler=0 policy_vehicle_batch=0 policy_vehicle_route=0
Native frame audio markers: calls=4 occupied=1 policy=2 faults=1
Native frame portal gain: calls=5 direct=3 stores=12 inputs=9 returns=3 declined=2
Native effect iterator transfer: calls=9 direct=8 declined=1 clusters=3 colors=4 sounds=1 stores=28 returns=6 cursors=8 modes=7 effects=5
Native effect iterator transfer: calls=3 direct=2 declined=1 clusters=0 colors=1 sounds=1 stores=4 returns=2 cursors=1 modes=1 effects=1
Native attachment marker: calls=4 inputs=3 stores=16 declined=1 faults=1
Native particle rays: contact=7 swarm=2 faults=1 policy=2 inputs=3 arguments=60
Native particle rays: contact=0 swarm=4 faults=0 policy=0 inputs=0 arguments=24
Native lightmap rays: primary=3 secondary=2 faults=1 policy=4 inputs=3 arguments=36
Native lightmap rays: primary=5 secondary=0 faults=0 policy=0 inputs=2 arguments=30
Native frame audio emitters: calls=4 locations=2 stores=6 inputs=12 returns=5 declined=3 faults=1
Native frame audio emitters: calls=3 locations=1 stores=4 inputs=8 returns=4 declined=0 faults=0
Native effect event transfer: calls=9 direct=8 declined=1 inputs=7 stores=30 returns=7
Native effect event transfer: calls=2 direct=2 declined=0 inputs=1 stores=6 returns=2
Native node rebuild callers: calls=18 machine=5 device=1 factory=3 scale=2 attach=7 stores=38 declined=2 faults=1
Native frame object audio: emitters=25 requests=4 stores=36 inputs=82 returns=27 declined=8 faults=2
Native frame object audio: emitters=6 requests=1 stores=9 inputs=20 returns=7 declined=0 faults=0
Native effect transfer: calls=49 direct=46 declined=3 tails=4 updates=34 locations=8 steps=34 stores=100 frame_returns=4 matrix_returns=7
Native geometry inputs: attempts=9 posted=7 entered=5 direct=3 fields=4 reloads=1 stores=34
Native geometry reads: calls=7 stores=56 fields=98 policy=1 layout=2 allocation=3 faults=1 requests=26 resident=22 acquired=4
Native geometry reads: calls=2 stores=16 fields=28 policy=2 layout=0 allocation=0 faults=1 requests=8 resident=7 acquired=0
Native first person callers: calls=23 update=18 activity=2 inventory=3 stores=56 declined=2 faults=4
"""
        data = {
            'marker_groups': executor_totals(log, 'Native marker groups: '),
            'marker_emission': executor_totals(log, 'Native marker emission: '),
            'indexed_gate': executor_totals(log, 'Native indexed gate: '),
            'pair_transforms': executor_totals(log, 'Native pair transforms: '),
            'frame_attachments': executor_totals(log, 'Native frame attachments: '),
            'attachment_lens': executor_totals(log, 'Native frame attachment lens: '),
            'object_scalar': executor_totals(log, 'Native object scalar: '),
            'light_scalar': executor_totals(log, 'Native light scalar: '),
            'effect_event_fields': executor_totals(log, 'Native effect event fields: '),
            'resource_scans': executor_totals(log, 'Native resource scans: '),
            'light_reconnect': executor_totals(log, 'Native frame light reconnect: '),
            'node_rebuild': executor_totals(log, 'Native node rebuild: '),
            'effect_basis_fields': executor_totals(log, 'Native effect basis fields: '),
            'pair_simplex': executor_totals(log, 'Native pair simplex: '),
            'effect_location_fields': executor_totals(log, 'Native effect location fields: '),
            'object_sound': executor_totals(log, 'Native frame object sound: '),
            'collection_arguments': executor_totals(log, 'Native collection arguments: '),
            'object_marker': executor_totals(log, 'Native frame object marker: '),
            'motion_position': executor_totals(log, 'Native motion position: '),
            'body_island': executor_totals(log, 'Native body island: '),
            'body_snapshot': executor_totals(log, 'Native body snapshot: '),
            'body_rotation': executor_totals(log, 'Native body rotation: '),
            'particle_direction': executor_totals(log, 'Native particle direction: '),
            'component_island': executor_totals(log, 'Native component island: '),
            'phantom_velocity': executor_totals(log, 'Native phantom velocity: '),
            'component_frame': executor_totals(log, 'Native component frame: '),
            'surface_polygons': executor_totals(log, 'Native frame surface polygons: '),
            'submission_defaults': executor_totals(log, 'Model submission defaults: '),
            'mopp_ray_arguments': executor_totals(log, 'Native MOPP ray arguments: '),
            'frame_sphere_bounds': executor_totals(log, 'Native frame sphere bounds: '),
            'bound_sweep': executor_totals(log, 'Native bound sweep: '),
            'bound_reserve': executor_totals(log, 'Native bound reserve: '),
            'bound_compose': executor_totals(log, 'Native bound compose: '),
            'fixed_queries': executor_totals(log, 'Native frame fixed queries: '),
            'contact_material': executor_totals(log, 'Native contact material: '),
            'integer_queries': executor_totals(log, 'Native frame integer queries: '),
            'effect_vector': executor_totals(log, 'Native effect vector transfer: '),
            'attachment_scale': executor_totals(log, 'Native attachment scale: '),
            'first_person_camera_inputs': executor_totals(log, 'Native first person camera inputs: '),
            'first_person_attachment_inputs': executor_totals(log, 'Native first person attachment inputs: '),
            'local_shape_types': executor_totals(log, 'Native frame local shape types: '),
            'moving_shape_types': executor_totals(log, 'Native frame moving shape types: '),
            'light_model': executor_totals(log, 'Native light model view: '),
            'function_rows': executor_totals(log, 'Object function rows: '),
            'function_literals': executor_totals(log, 'Object function literals: '),
            'particle_root': executor_totals(log, 'Native particle root ray: '),
            'wake_tree': executor_totals(log, 'Native frame wake: '),
            'item_detach': executor_totals(log, 'Native item detach: '),
            'damage_object': executor_totals(log, 'Native frame damage object: '),
            'body_matrix': executor_totals(log, 'Native frame body matrix: '),
            'cast_controls': executor_totals(log, 'Native cast controls: '),
            'hud_reserve': executor_totals(log, 'Native frame HUD reserve: '),
            'emitter_basis': executor_totals(log, 'Native frame emitter basis: '),
            'loop_root': executor_totals(log, 'Native frame loop root: '),
            'audio_root': executor_totals(log, 'Native frame audio root: '),
            'audio_distance': executor_totals(log, 'Native frame audio distance: '),
            'audio_scalar': executor_totals(log, 'Native frame audio scalar: '),
            'query_ray': executor_totals(log, 'Native sphere ray transfer: '),
            'type_objects': executor_totals(log, 'Native type objects: '),
            'wheel_contacts': executor_totals(log, 'Native wheel contacts: '),
            'contact_key': executor_totals(log, 'Native frame contact key: '),
            'placement_disks': executor_totals(log, 'Placement portal disks: '),
            'shadow_object_runs': executor_totals(log, 'Shadow object runs: '),
            'presented_locations': executor_totals(log, 'Native presented locations: '),
            'deferred_chains': executor_totals(log, 'Deferred node chains: '),
            'vehicle_section_skins': executor_totals(log, 'Vehicle section skins: '),
            'render_object_rows': executor_totals(log, 'Native render object rows: '),
            'model_main_stores': executor_totals(log, 'Model scalar stores main: '),
            'model_light_stores': executor_totals(log, 'Model scalar stores light: '),
            'swarm_inputs': executor_totals(log, 'Native swarm inputs: '),
            'inline_bitmap_stamps': executor_totals(log, 'Native inline bitmap stamps: '),
            'marked_submission': executor_totals(log, 'Native marked submission: '),
            'weld_predicate': executor_totals(log, 'Native weld predicate: '),
            'move_nodes': executor_totals(log, 'Native move nodes: '),
            'node_storage': executor_totals(log, 'Native node storage: '),
            'eager_node_storage': executor_totals(log, 'Native eager node storage: '),
            'consumer_node_storage': executor_totals(log, 'Native consumer node storage: '),
            'rebuild_storage': executor_totals(log, 'Native rebuild storage: '),
            'effect_update': executor_totals(log, 'Native effect update: '),
            'object_leaves': executor_totals(log, 'Native frame object leaves: '),
            'effect_systems': executor_totals(log, 'Native effect systems: '),
            'camera_product': executor_totals(log, 'Native frame camera product: '),
            'attachment_product': executor_totals(log, 'Native frame attachment product: '),
            'attachment_resets': executor_totals(log, 'Native frame attachment resets: '),
            'record_steps': executor_totals(log, 'Native record step: '),
            'hull_support': executor_totals(log, 'Native hull support: '),
            'kind_slots': executor_totals(log, 'Native frame kind slots: '),
            'orientation': executor_totals(log, 'Native frame orientation: '),
            'machine_property': executor_totals(log, 'Native machine property: '),
            'convex_bounds': executor_totals(log, 'Native convex bounds: '),
            'agent_pairs': executor_totals(log, 'Native agent pairs: '),
            'steering_power': executor_totals(log, 'Native steering power: '),
            'damage_marker': executor_totals(log, 'Native frame damage marker: '),
            'camera_aim': executor_totals(log, 'Native camera aim: '),
            'camera_basis': executor_totals(log, 'Native camera basis: '),
            'sphere_flood': executor_totals(log, 'Native frame sphere flood: '),
            'player_sphere': executor_totals(log, 'Native player sphere: '),
            'facing_basis': executor_totals(log, 'Native facing basis: '),
            'collection_update': executor_totals(log, 'Native collection update: '),
            'gameplay_rays': executor_totals(log, 'Native gameplay rays: '),
            'marker_rotation': executor_totals(log, 'Native frame marker rotation: '),
            'first_person_models': executor_totals(log, 'Native first person models: '),
            'channel_seeks': executor_totals(log, 'Native channel seeks: '),
            'record_views': executor_totals(log, 'Native frame record views: '),
            'effect_basis_transfer': executor_totals(log, 'Native effect basis transfer: '),
            'world_effect_locations': executor_totals(log, 'Native world effect locations: '),
            'vehicle_calls': executor_totals(log, 'Native frame vehicle calls: '),
            'effect_parts_transfer': executor_totals(log, 'Native effect parts transfer: '),
            'effect_body_transfer': executor_totals(log, 'Native effect body transfer: '),
            'effect_scalar_transfer': executor_totals(log, 'Native effect scalar transfer: '),
            'contrail_scalar_transfer': executor_totals(log, 'Native contrail scalar transfer: '),
            'simplex': executor_totals(log, 'Native simplex: '),
            'collection_simplex': executor_totals(log, 'Native collection simplex: '),
            'marker_parents': executor_totals(log, 'Native frame marker parents: '),
            'audio_markers': executor_totals(log, 'Native frame audio markers: '),
            'portal_gain': executor_totals(log, 'Native frame portal gain: '),
            'iterator_transfer': executor_totals(log, 'Native effect iterator transfer: '),
            'attachment_marker': executor_totals(log, 'Native attachment marker: '),
            'particle_rays': executor_totals(log, 'Native particle rays: '),
            'lightmap_rays': executor_totals(log, 'Native lightmap rays: '),
            'audio_emitters': executor_totals(log, 'Native frame audio emitters: '),
            'event_transfer': executor_totals(log, 'Native effect event transfer: '),
            'node_callers': executor_totals(log, 'Native node rebuild callers: '),
            'object_audio': executor_totals(log, 'Native frame object audio: '),
            'effect_transfer': executor_totals(log, 'Native effect transfer: '),
            'geometry_inputs': executor_totals(log, 'Native geometry inputs: '),
            'geometry_reads': executor_totals(log, 'Native geometry reads: '),
            'first_person_callers': executor_totals(log, 'Native first person callers: '),
        }
        self.assertEqual(frame_transfer_checks({}), {})
        self.assertEqual(data['marker_groups']['calls'], 4)
        self.assertEqual(frame_transfer_checks(data), dict.fromkeys(data, True))
        for key, field, wrong in (
                ('marker_groups', 'hits', 3), ('marker_groups', 'stores', 7),
                ('marker_emission', 'stores', 31), ('marker_emission', 'opened', 3),
                ('marker_emission', 'selected', 4), ('indexed_gate', 'stores', 4),
                ('indexed_gate', 'stores', 10), ('indexed_gate', 'basis', 1),
                ('pair_transforms', 'stores', 106), ('pair_transforms', 'normals', 2),
                ('pair_transforms', 'contacts', 3), ('pair_transforms', 'scaled', 5),
                ('frame_attachments', 'probes', 5), ('frame_attachments', 'stores', 11),
                ('frame_attachments', 'caller_stores', 6), ('frame_attachments', 'caller_stores', 10),
                ('frame_attachments', 'caller_stores', 15),
                ('attachment_lens', 'reads', 8), ('attachment_lens', 'reads', 109),
                ('object_scalar', 'stores', 59), ('object_scalar', 'first', 2), ('object_scalar', 'absent', 2),
                ('object_scalar', 'emitters', 0), ('object_scalar', 'parameters', 0),
                ('object_scalar', 'sources', 0),
                ('light_scalar', 'calls', 19), ('light_scalar', 'active', 28), ('light_scalar', 'arguments', -1),
                ('resource_scans', 'stores', 56), ('resource_scans', 'empty', 8), ('resource_scans', 'capacity', -1),
                ('resource_scans', 'queries', 23), ('resource_scans', 'rows', 81), ('resource_scans', 'rows', 4),
                ('light_reconnect', 'stores', 38), ('light_reconnect', 'tick', 14), ('light_reconnect', 'faults', 3),
                ('node_rebuild', 'motion', 1), ('node_rebuild', 'stores', 16), ('node_rebuild', 'declined', -1),
                ('effect_basis_fields', 'calls', 22), ('effect_basis_fields', 'stack_reads', 47),
                ('effect_basis_fields', 'reads', 552), ('effect_basis_fields', 'fallback_reads', 9),
                ('effect_basis_fields', 'stores', 208),
                ('pair_simplex', 'stores', 152), ('pair_simplex', 'policy', -1),
                ('pair_simplex', 'faults', 2), ('pair_simplex', 'inputs', -1),
                ('effect_location_fields', 'calls', 22), ('effect_location_fields', 'copies', 24),
                ('effect_location_fields', 'reads', 403), ('effect_location_fields', 'fallback_reads', 11),
                ('effect_location_fields', 'stores', 272),
                ('object_sound', 'calls', 15), ('object_sound', 'channel', 11),
                ('object_sound', 'stores', 45), ('object_sound', 'relation', 8),
                ('object_sound', 'inputs', 21), ('object_sound', 'faults', 17),
                ('collection_arguments', 'stores', 176), ('collection_arguments', 'policy', -2),
                ('collection_arguments', 'target', -1), ('collection_arguments', 'faults', 26),
                ('collection_arguments', 'queries', 4), ('collection_arguments', 'queries', -1),
                ('body_snapshot', 'calls', 25), ('body_snapshot', 'fixed', 3), ('body_snapshot', 'moving', 8),
                ('body_snapshot', 'stores', 258), ('body_snapshot', 'alias', -1), ('body_snapshot', 'policy', 1),
                ('body_rotation', 'calls', 12),
                ('body_rotation', 'diagonal', 4),
                ('body_rotation', 'positive', 5),
                ('body_rotation', 'stores', 69),
                ('body_rotation', 'inputs', -1),
                ('body_rotation', 'policy', -1),
                ('body_rotation', 'outputs', -1),
                ('particle_direction', 'calls', 18),
                ('particle_direction', 'scaled', 14),
                ('particle_direction', 'rotation', 4),
                ('particle_direction', 'stores', 65),
                ('particle_direction', 'inputs', -1),
                ('component_island', 'calls', 19),
                ('component_island', 'direct', 13),
                ('component_island', 'tick', 6),
                ('component_island', 'cluster', 4),
                ('component_island', 'empty', 13),
                ('component_island', 'active', 10),
                ('component_island', 'rows', 8),
                ('component_island', 'stores', 112),
                ('phantom_velocity', 'calls', 16),
                ('phantom_velocity', 'policy', 2),
                ('phantom_velocity', 'inputs', 3),
                ('phantom_velocity', 'notify', 5),
                ('phantom_velocity', 'linear', 9),
                ('phantom_velocity', 'angular', 9),
                ('phantom_velocity', 'stores', 58),
                ('component_frame', 'calls', 14),
                ('component_frame', 'direct', 9),
                ('component_frame', 'writes', 1),
                ('component_frame', 'single', 4),
                ('component_frame', 'multiple', 2),
                ('component_frame', 'presented', 9),
                ('component_frame', 'parent', 9),
                ('component_frame', 'stores', 240),
                ('surface_polygons', 'structures', 5),
                ('surface_polygons', 'instances', 4),
                ('surface_polygons', 'raw', -1),
                ('surface_polygons', 'inputs', -1),
                ('surface_polygons', 'guarded', -1),
                ('surface_polygons', 'stores', 36),
                ('submission_defaults', 'grouped', -1),
                ('submission_defaults', 'scalar', -1),
                ('mopp_ray_arguments', 'shapes', -1), ('mopp_ray_arguments', 'collectors', 2),
                ('mopp_ray_arguments', 'reloaded', 9), ('mopp_ray_arguments', 'faults', -1),
                ('frame_sphere_bounds', 'calls', 13), ('frame_sphere_bounds', 'stores', 141),
                ('bound_sweep', 'calls', 40), ('bound_sweep', 'direct', 34), ('bound_sweep', 'declined', -1),
                ('bound_sweep', 'arguments', 141), ('bound_sweep', 'locals', 68), ('bound_sweep', 'lanes', 349),
                ('bound_sweep', 'stores', 209), ('bound_sweep', 'growth', -1), ('bound_sweep', 'faults', 1),
                ('bound_reserve', 'calls', 18), ('bound_reserve', 'second', 5), ('bound_reserve', 'allocator', 5),
                ('bound_reserve', 'fields', 51), ('bound_reserve', 'stores', 304),
                ('bound_compose', 'direct', 10), ('bound_compose', 'vectors', 181), ('bound_compose', 'stores', 206),
                ('fixed_queries', 'calls', 23), ('fixed_queries', 'lights', 3), ('fixed_queries', 'inputs', -1),
                ('contact_material', 'calls', 15), ('contact_material', 'direct', 14),
                ('contact_material', 'instance', 1), ('contact_material', 'global', 8),
                ('contact_material', 'defaults', 4), ('contact_material', 'stopped', -1),
                ('integer_queries', 'calls', 18), ('integer_queries', 'both', 4), ('integer_queries', 'stopped', 18),
                ('integer_queries', 'hold', 0),
                ('effect_vector', 'calls', 12), ('effect_vector', 'direct', -1),
                ('attachment_scale', 'calls', 8), ('attachment_scale', 'faults', 13),
                ('attachment_scale', 'declined', -1),
                ('first_person_camera_inputs', 'calls', 12), ('first_person_camera_inputs', 'cleared', 5),
                ('first_person_camera_inputs', 'stores', 181), ('first_person_camera_inputs', 'basis', 7),
                ('first_person_attachment_inputs', 'stores', 20), ('first_person_attachment_inputs', 'calls', 20),
                ('first_person_attachment_inputs', 'weights', 7), ('first_person_attachment_inputs', 'nested', 7),
                ('first_person_attachment_inputs', 'inputs', -1), ('first_person_attachment_inputs', 'curves', -1),
                ('local_shape_types', 'calls', 12), ('local_shape_types', 'inputs', -1),
                ('local_shape_types', 'type_23', 5), ('local_shape_types', 'cache', 0),
                ('moving_shape_types', 'calls', 12), ('moving_shape_types', 'inputs', -1),
                ('moving_shape_types', 'second', 5), ('moving_shape_types', 'refresh', 0),
                ('light_model', 'calls', 12), ('light_model', 'parented', 11),
                ('light_model', 'policy', -1), ('light_model', 'stores', 420),
                ('function_rows', 'calls', 11), ('function_rows', 'scanned', -1), ('function_rows', 'indexed', 9),
                ('function_literals', 'calls', 12), ('function_literals', 'forwarded', 7), ('function_literals', 'remapped', -1),
                ('function_literals', 'mcc', 12), ('function_literals', 'changed', 9), ('function_literals', 'changed', -1),
                ('particle_root', 'calls', 11), ('particle_root', 'published', 11), ('particle_root', 'faults', -1),
                ('particle_root', 'resumed', 1), ('particle_root', 'refused', 1), ('particle_root', 'direct', 6),
                ('particle_root', 'arguments', 41), ('particle_root', 'stores', 69),
                ('wake_tree', 'calls', 17), ('wake_tree', 'policy', -1), ('wake_tree', 'inputs', 0),
                ('wake_tree', 'direct', 12), ('wake_tree', 'component', 11), ('wake_tree', 'pose', 2),
                ('item_detach', 'calls', 11), ('item_detach', 'direct', 7), ('item_detach', 'absent', 6),
                ('item_detach', 'members', -1), ('item_detach', 'secondary', -1), ('item_detach', 'stores', 40),
                ('damage_object', 'calls', 10), ('damage_object', 'posted', 8), ('damage_object', 'missed', 0),
                ('damage_object', 'inputs', 7), ('damage_object', 'stores', 39), ('damage_object', 'declined', -1),
                ('body_matrix', 'calls', 18), ('body_matrix', 'marker', 7), ('body_matrix', 'stores', 263),
                ('body_matrix', 'offset', -2), ('body_matrix', 'writes', -1),
                ('body_matrix', 'presented', 13), ('cast_controls', 'calls', 23), ('cast_controls', 'policy', -1),
                ('cast_controls', 'invalid', 9), ('cast_controls', 'stores', 305), ('cast_controls', 'mask', -1),
                ('hud_reserve', 'calls', 14), ('hud_reserve', 'linked', 4), ('hud_reserve', 'vehicle', 11),
                ('hud_reserve', 'stores', 95), ('hud_reserve', 'mask', 5), ('hud_reserve', 'inputs', -1),
                ('emitter_basis', 'calls', 14), ('emitter_basis', 'direct', 11), ('emitter_basis', 'inputs', -1),
                ('emitter_basis', 'euler', 5), ('emitter_basis', 'product', 5), ('emitter_basis', 'stores', 191),
                ('loop_root', 'calls', 14), ('loop_root', 'direct', 11), ('loop_root', 'visible', 11),
                ('loop_root', 'inputs', -1), ('loop_root', 'writes', 2),
                ('audio_root', 'calls', 14), ('audio_root', 'active', 5), ('audio_root', 'chained', 11),
                ('audio_root', 'locations', 11), ('audio_root', 'stores', 55), ('audio_root', 'inputs', -1),
                ('audio_distance', 'calls', 11), ('audio_distance', 'direct', 8), ('audio_distance', 'stores', 41),
                ('audio_distance', 'pan', 3), ('audio_distance', 'gain', 2), ('audio_distance', 'background', 3),
                ('audio_distance', 'inside', 4), ('audio_distance', 'outside', 1), ('audio_distance', 'policy', 4),
                ('audio_distance', 'inputs', -1), ('audio_distance', 'writes', 2),
                ('audio_scalar', 'inputs', 2), ('audio_scalar', 'parameters', 1), ('audio_scalar', 'calls', 2),
                ('audio_scalar', 'declined', -1), ('audio_scalar', 'stores', 10), ('audio_scalar', 'faults', 1),
                ('query_ray', 'calls', 10), ('query_ray', 'direct', 9), ('query_ray', 'positive', 4),
                ('query_ray', 'features', -1), ('query_ray', 'origins', -1), ('query_ray', 'directions', -1),
                ('query_ray', 'outputs', 5), ('query_ray', 'outputs', 8), ('query_ray', 'interrupted', 2),
                ('type_objects', 'calls', 40), ('type_objects', 'posted', 36), ('type_objects', 'missed', 1),
                ('type_objects', 'machines', 19), ('type_objects', 'deaths', 10), ('type_objects', 'devices', 3),
                ('type_objects', 'routed', 34), ('type_objects', 'routed', 38), ('type_objects', 'stores', 73),
                ('wheel_contacts', 'calls', 24), ('wheel_contacts', 'inputs', 43), ('wheel_contacts', 'stores', 357),
                ('wheel_contacts', 'members', -1), ('wheel_contacts', 'members', 12),
                ('wheel_contacts', 'restored', 22), ('wheel_contacts', 'missing', 12), ('wheel_contacts', 'faults', -1),
                ('wheel_contacts', 'children', 23), ('wheel_contacts', 'children', -1), ('wheel_contacts', 'candidates', 21),
                ('wheel_contacts', 'visits', 17), ('wheel_contacts', 'skipped', 16), ('wheel_contacts', 'skipped', -1),
                ('wheel_contacts', 'declines', 17), ('wheel_contacts', 'selected', 14), ('wheel_contacts', 'lists', 14),
                ('wheel_contacts', 'child_inputs', 42), ('wheel_contacts', 'child_stores', 198),
                ('contact_key', 'pairs', 11), ('contact_key', 'calls', 28), ('contact_key', 'matches', 23),
                ('contact_key', 'arguments', 271), ('contact_key', 'stores', 439), ('contact_key', 'inputs', -1),
                ('contact_key', 'moving_calls', 10), ('contact_key', 'moving_direct', 7),
                ('contact_key', 'moving_calls', 3), ('contact_key', 'moving_direct', -1),
                ('placement_disks', 'vertices', 1300), ('placement_disks', 'exceptional', 11),
                ('placement_disks', 'vertices', 9), ('placement_disks', 'fallback', -1),
                ('presented_locations', 'checks', 8), ('presented_locations', 'walks_saved', 12),
                ('presented_locations', 'walks_saved', 6), ('presented_locations', 'secondary', 11),
                ('presented_locations', 'inactive', -1), ('presented_locations', 'stale', 2),
                ('shadow_object_runs', 'windows', 1), ('shadow_object_runs', 'reused', 1),
                ('shadow_object_runs', 'uses', 1),
                ('deferred_chains', 'nodes', 54), ('deferred_chains', 'attempts', 15),
                ('deferred_chains', 'direct', 11), ('deferred_chains', 'math', -1),
                ('deferred_chains', 'refused', 3), ('deferred_chains', 'stores', 1099),
                ('deferred_chains', 'claimed', 0), ('deferred_chains', 'claimed', 11), ('deferred_chains', 'claimed', -1),
                ('deferred_chains', 'claimed_nodes', 1), ('deferred_chains', 'claimed_nodes', 48),
                ('vehicle_section_skins', 'compact', 53), ('vehicle_section_skins', 'corners', 2047),
                ('vehicle_section_skins', 'draws', 3), ('vehicle_section_skins', 'inputs', 8193),
                ('render_object_rows', 'queues', 2), ('render_object_rows', 'rows', 3),
                ('render_object_rows', 'validated', 22), ('render_object_rows', 'validated', 2),
                ('render_object_rows', 'batches', 0), ('render_object_rows', 'resolved', 10),
                ('render_object_rows', 'resolved', -1), ('render_object_rows', 'bodies', 7),
                ('vehicle_section_skins', 'selected', -1), ('model_main_stores', 'attempts', 42),
                ('model_main_stores', 'bytes', 27), ('model_light_stores', 'bytes', 85),
                ('model_light_stores', 'refused', -1), ('model_light_stores', 'builds', 0),
                ('swarm_inputs', 'calls', 15), ('swarm_inputs', 'swarm', 5), ('swarm_inputs', 'particle', -1),
                ('swarm_inputs', 'empty', 11), ('swarm_inputs', 'properties', 71), ('swarm_inputs', 'scratch', 10),
                ('swarm_inputs', 'stores', 276), ('swarm_inputs', 'faults', 1),
                ('inline_bitmap_stamps', 'retained', 9), ('inline_bitmap_stamps', 'ordinary', 4),
                ('inline_bitmap_stamps', 'changed', 7), ('inline_bitmap_stamps', 'bytes', 0),
                ('inline_bitmap_stamps', 'reference', 1), ('inline_bitmap_stamps', 'mismatch', 1),
                ('frame_sphere_bounds', 'refused', -1), ('frame_sphere_bounds', 'policy', -1),
                ('collection_arguments', 'filters', 10), ('collection_arguments', 'shapes', 8),
                ('object_marker', 'stores', 47), ('object_marker', 'faults', 13),
                ('object_marker', 'inputs', 10), ('object_marker', 'inputs', 13),
                ('motion_position', 'direct', 16), ('motion_position', 'presented', 18),
                ('motion_position', 'faults', 18), ('motion_position', 'declined', -1),
                ('body_island', 'transform', 7), ('body_island', 'tick', 20),
                ('body_island', 'presented', 26), ('body_island', 'faults', 7),
                ('marked_submission', 'direct', 18), ('marked_submission', 'arguments', 36),
                ('marked_submission', 'handle_reads', 1089), ('marked_submission', 'handle_fallback', 14),
                ('marked_submission', 'stores', 48), ('marked_submission', 'declined', -6),
                ('weld_predicate', 'stores', 151), ('weld_predicate', 'normal', 17),
                ('weld_predicate', 'separation', 15), ('weld_predicate', 'rejected', 17),
                ('weld_predicate', 'guarded', -1), ('weld_predicate', 'layout', -1),
                ('move_nodes', 'bounds', 7), ('move_nodes', 'changed', 7), ('move_nodes', 'declined', -1),
                ('move_nodes', 'stores', 28), ('move_nodes', 'faults', 2), ('node_storage', 'full', 16384),
                ('node_storage', 'bounds', 5), ('node_storage', 'initialized', 229377),
                ('eager_node_storage', 'unchanged', 2), ('eager_node_storage', 'matrices', -1),
                ('eager_node_storage', 'bounds', 0), ('eager_node_storage', 'rebuilds', 2),
                ('eager_node_storage', 'initialized', 147456),
                ('eager_node_storage', 'consumers', 0), ('consumer_node_storage', 'deferred', 3),
                ('consumer_node_storage', 'updates', -1), ('consumer_node_storage', 'full', 163840),
                ('consumer_node_storage', 'initialized', 1281), ('consumer_node_storage', 'initialized', 180480),
                ('rebuild_storage', 'calls', 4), ('rebuild_storage', 'full', 81921),
                ('rebuild_storage', 'initialized', 81921), ('rebuild_storage', 'initialized', -1),
                ('effect_update', 'activity', 2), ('effect_update', 'direct', 10), ('effect_update', 'declined', -1),
                ('effect_update', 'arguments', 20), ('effect_update', 'stores', 35), ('effect_update', 'steps', 6),
                ('effect_update', 'handles', 12), ('object_leaves', 'calls', 14), ('object_leaves', 'location', 8),
                ('object_leaves', 'inputs', 21), ('object_leaves', 'declined', -2), ('object_leaves', 'faults', 16),
                ('object_leaves', 'spills', 37), ('object_leaves', 'spills', 29), ('object_leaves', 'stores', 16),
                ('effect_systems', 'direct', 19), ('effect_systems', 'systems', 11),
                ('effect_systems', 'declined', -1), ('effect_systems', 'stores', 54),
                ('effect_systems', 'handles', 11), ('effect_systems', 'first', 4),
                ('effect_systems', 'following', 6), ('effect_systems', 'cursors', 9),
                ('effect_systems', 'effects', 8), ('effect_systems', 'modes', 9),
                ('camera_product', 'calls', 8), ('camera_product', 'inputs', 13),
                ('camera_product', 'stores', 78), ('camera_product', 'declined', -1),
                ('attachment_product', 'calls', 7), ('attachment_product', 'inputs', 7),
                ('attachment_product', 'stores', 31), ('attachment_product', 'declined', -1),
                ('attachment_resets', 'calls', 7), ('attachment_resets', 'inputs', 7),
                ('attachment_resets', 'stores', 124), ('attachment_resets', 'declined', -1),
                ('record_steps', 'calls', 12), ('record_steps', 'direct', 9), ('record_steps', 'faults', 0),
                ('record_steps', 'records', 5), ('record_steps', 'exhausted', 6),
                ('record_steps', 'policy', 1), ('record_steps', 'frame', 1),
                ('hull_support', 'calls', 29), ('hull_support', 'first', 6),
                ('hull_support', 'second', 7), ('hull_support', 'boxes', 8),
                ('hull_support', 'reads', 37), ('hull_support', 'policy', 5),
                ('hull_support', 'frame', 3), ('hull_support', 'target', 4),
                ('hull_support', 'faults', 2),
                ('kind_slots', 'calls', 20), ('kind_slots', 'direct', 11),
                ('kind_slots', 'policy', 5), ('kind_slots', 'inputs', 4), ('kind_slots', 'writes', 3),
                ('kind_slots', 'matched', 3), ('kind_slots', 'listed', 4), ('kind_slots', 'empty', 5),
                ('kind_slots', 'found', 2), ('kind_slots', 'stores', 46),
                ('orientation', 'calls', 21), ('orientation', 'direct', 11),
                ('orientation', 'policy', 5), ('orientation', 'inputs', 4),
                ('orientation', 'writes', 3), ('orientation', 'floating', 2),
                ('orientation', 'attached', 3), ('orientation', 'flagged', 4),
                ('orientation', 'definitions', 5), ('orientation', 'upright', 2),
                ('orientation', 'stores', 41),
                ('machine_property', 'calls', 16), ('machine_property', 'absent', 3),
                ('machine_property', 'unsupported', 4), ('machine_property', 'published', 5),
                ('machine_property', 'policy', 3), ('machine_property', 'inputs', 3),
                ('machine_property', 'writes', 3), ('machine_property', 'stores', 84),
                ('convex_bounds', 'calls', 20), ('convex_bounds', 'direct', 10),
                ('convex_bounds', 'reads', 28), ('convex_bounds', 'policy', 4),
                ('convex_bounds', 'frame', 5), ('convex_bounds', 'target', 3),
                ('convex_bounds', 'faults', 2),
                ('agent_pairs', 'calls', 4), ('agent_pairs', 'faults', 0), ('agent_pairs', 'inputs', 10),
                ('agent_pairs', 'stores', 45), ('agent_pairs', 'policy', -1), ('agent_pairs', 'layout', -1),
                ('damage_marker', 'calls', -1), ('damage_marker', 'policy', -1), ('damage_marker', 'refused', -1),
                ('camera_aim', 'calls', 8), ('camera_aim', 'direct', 5), ('camera_aim', 'declined', -1),
                ('camera_aim', 'faults', -1), ('camera_aim', 'inputs', 12), ('camera_aim', 'reads', 11),
                ('camera_aim', 'reads', 7), ('camera_aim', 'returns', 5), ('camera_aim', 'stores', 16),
                ('camera_basis', 'calls', 11), ('camera_basis', 'direct', 7), ('camera_basis', 'axes', 7),
                ('camera_basis', 'stores', 53), ('camera_basis', 'stores', 60), ('camera_basis', 'fields', 51),
                ('camera_basis', 'faults', -1), ('camera_basis', 'declined', -1),
                ('sphere_flood', 'calls', 4), ('sphere_flood', 'inputs', 20), ('sphere_flood', 'stores', 30),
                ('sphere_flood', 'visits', -1), ('sphere_flood', 'policy', -1), ('sphere_flood', 'declined', -1),
                ('sphere_flood', 'invalidated', 6), ('sphere_flood', 'faults', 6), ('sphere_flood', 'machine', 6),
                ('player_sphere', 'calls', 4), ('player_sphere', 'direct', 3), ('player_sphere', 'declined', -1),
                ('player_sphere', 'faults', -1), ('player_sphere', 'inputs', 21), ('player_sphere', 'stores', 33),
                ('player_sphere', 'claims', 3), ('player_sphere', 'resumes', 5), ('player_sphere', 'invalidated', 5),
                ('player_sphere', 'reads', 19), ('player_sphere', 'returns', 3),
                ('facing_basis', 'calls', 8), ('facing_basis', 'direct', 3), ('facing_basis', 'policy', -1),
                ('facing_basis', 'inputs', -1), ('facing_basis', 'components', 30), ('facing_basis', 'reads', 54),
                ('facing_basis', 'stores', 77), ('collection_update', 'calls', 8), ('collection_update', 'direct', 4),
                ('collection_update', 'policy', -1), ('collection_update', 'layout', -1), ('collection_update', 'guarded', -1),
                ('collection_update', 'arguments', 20), ('collection_update', 'fields', 15), ('collection_update', 'stores', 44),
                ('gameplay_rays', 'raised', 1), ('gameplay_rays', 'center', 2), ('gameplay_rays', 'segment', 2),
                ('gameplay_rays', 'target', 5), ('gameplay_rays', 'muzzle', 3), ('gameplay_rays', 'offset', 8),
                ('gameplay_rays', 'shifted', 5), ('gameplay_rays', 'occlusion', 3), ('gameplay_rays', 'faults', -1),
                ('gameplay_rays', 'inputs', -1), ('gameplay_rays', 'policy', -1), ('gameplay_rays', 'arguments', 174),
                ('steering_power', 'calls', 5), ('steering_power', 'faults', 0), ('steering_power', 'updates', 8),
                ('steering_power', 'bound', 0), ('steering_power', 'policy', -1), ('steering_power', 'remap', -1),
                ('steering_power', 'layout', -1), ('steering_power', 'values', -1), ('steering_power', 'stores', 48),
                ('steering_power', 'inputs', 12), ('marker_rotation', 'calls', 4), ('marker_rotation', 'stores', 38),
                ('marker_rotation', 'inputs', 11), ('marker_rotation', 'unbound', -1), ('marker_rotation', 'observed', -1),
                ('marker_rotation', 'remap', -1), ('marker_rotation', 'policy', -1), ('marker_rotation', 'bounds', -1),
                ('marker_rotation', 'aliases', -1), ('marker_rotation', 'writes', -1), ('audio_markers', 'calls', 0),
                ('audio_markers', 'occupied', -1), ('audio_markers', 'policy', -1), ('audio_markers', 'faults', 5),
                ('marker_parents', 'policy_table', 0), ('marker_parents', 'policy_vehicle_batch', 1),
                ('marker_parents', 'synced', 13), ('marker_parents', 'direct', 14), ('marker_parents', 'calls', 25),
                ('marker_parents', 'status', 6), ('marker_parents', 'backend', -1), ('marker_parents', 'policy', -1),
                ('channel_seeks', 'direct', 8), ('channel_seeks', 'faults', 10),
                ('channel_seeks', 'calls', 13), ('channel_seeks', 'policy', -1),
                ('channel_seeks', 'resources', 10),
                ('record_views', 'calls', 8), ('record_views', 'faults', 0),
                ('record_views', 'inputs', 42), ('record_views', 'stores', 154), ('record_views', 'clock', -1),
                ('effect_basis_transfer', 'direct', 8), ('effect_basis_transfer', 'policy', 1),
                ('effect_basis_transfer', 'calls', 14), ('effect_basis_transfer', 'aliases', -1),
                ('effect_basis_transfer', 'views', 17), ('effect_basis_transfer', 'stores', 97),
                ('world_effect_locations', 'batches', 14), ('world_effect_locations', 'direct', 9),
                ('world_effect_locations', 'empty', 11), ('world_effect_locations', 'copies', 0),
                ('world_effect_locations', 'products', 6), ('world_effect_locations', 'adjustments', 0),
                ('world_effect_locations', 'verified', 12), ('world_effect_locations', 'inputs', -1),
                ('vehicle_calls', 'animation', 5), ('vehicle_calls', 'suspension', -1),
                ('vehicle_calls', 'idle', 2), ('vehicle_calls', 'requests', 7),
                ('vehicle_calls', 'handles', 9), ('vehicle_calls', 'stores', 31),
                ('vehicle_calls', 'fields', 16), ('vehicle_calls', 'writes', 21),
                ('vehicle_calls', 'resolves', 7), ('vehicle_calls', 'resolve_fields', 13),
                ('vehicle_calls', 'faults', 3), ('vehicle_calls', 'returns', 10),
                ('vehicle_calls', 'layout', -1), ('vehicle_calls', 'remap', -1), ('vehicle_calls', 'policy', -1),
                ('effect_parts_transfer', 'calls', 18), ('effect_parts_transfer', 'direct', 8),
                ('effect_parts_transfer', 'declined', 7), ('effect_parts_transfer', 'handles', 8),
                ('effect_parts_transfer', 'stores', 37), ('effect_parts_transfer', 'repeats', -1),
                ('effect_parts_transfer', 'locations', -1), ('effect_parts_transfer', 'scales', -1),
                ('effect_parts_transfer', 'fields', -1), ('effect_parts_transfer', 'ordered', -1),
                ('effect_body_transfer', 'calls', 25), ('effect_body_transfer', 'direct', 17),
                ('effect_body_transfer', 'declined', 5), ('effect_body_transfer', 'stores', 73),
                ('effect_body_transfer', 'roots', 11), ('effect_body_transfer', 'lights', 7),
                ('effect_body_transfer', 'masks', 19), ('effect_body_transfer', 'hits', 14),
                ('effect_scalar_transfer', 'calls', 12), ('effect_scalar_transfer', 'direct', 9),
                ('effect_scalar_transfer', 'declined', -1), ('effect_scalar_transfer', 'inputs', 23),
                ('effect_scalar_transfer', 'stores', 87),
                ('contrail_scalar_transfer', 'calls', 9), ('contrail_scalar_transfer', 'direct', 5),
                ('contrail_scalar_transfer', 'declined', -1), ('contrail_scalar_transfer', 'inputs', 21),
                ('contrail_scalar_transfer', 'stores', 65),
                ('simplex', 'hull_initialized', 46), ('simplex', 'hull_first', 16),
                ('simplex', 'hull_last_first', 4), ('simplex', 'first', 2),
                ('collection_simplex', 'hull_initialized', 1), ('collection_simplex', 'hull_first', 1),
                ('collection_simplex', 'hull_last_first', 1), ('collection_simplex', 'first', -1),
                ('first_person_models', 'direct', 12), ('first_person_models', 'faults', 9),
                ('first_person_models', 'calls', 15), ('first_person_models', 'inputs', -1),
                ('portal_gain', 'direct', 4), ('portal_gain', 'declined', -1), ('portal_gain', 'stores', 11),
                ('portal_gain', 'inputs', 6), ('portal_gain', 'returns', 2), ('portal_gain', 'calls', 4),
                ('iterator_transfer', 'direct', 8), ('iterator_transfer', 'declined', -1),
                ('iterator_transfer', 'calls', 9), ('iterator_transfer', 'clusters', 2), ('iterator_transfer', 'colors', 4),
                ('iterator_transfer', 'sounds', 3), ('iterator_transfer', 'stores', 28), ('iterator_transfer', 'returns', 11),
                ('iterator_transfer', 'cursors', 11), ('iterator_transfer', 'modes', 10), ('iterator_transfer', 'effects', 9),
                ('attachment_marker', 'calls', 5), ('attachment_marker', 'inputs', 2),
                ('attachment_marker', 'faults', 0), ('attachment_marker', 'stores', 15),
                ('attachment_marker', 'declined', -1), ('particle_rays', 'arguments', 60),
                ('particle_rays', 'faults', 0), ('particle_rays', 'contact', 6),
                ('particle_rays', 'swarm', 2), ('particle_rays', 'policy', -1), ('particle_rays', 'inputs', -1),
                ('lightmap_rays', 'arguments', 36), ('lightmap_rays', 'primary', 3), ('lightmap_rays', 'secondary', 0),
                ('lightmap_rays', 'faults', -1), ('lightmap_rays', 'policy', -1), ('lightmap_rays', 'inputs', -1),
                ('audio_emitters', 'calls', 4), ('audio_emitters', 'locations', 2), ('audio_emitters', 'stores', 6),
                ('audio_emitters', 'inputs', 12), ('audio_emitters', 'returns', 5), ('audio_emitters', 'faults', 11),
                ('audio_emitters', 'declined', -1), ('event_transfer', 'calls', 9), ('event_transfer', 'direct', 8),
                ('event_transfer', 'declined', -1), ('event_transfer', 'inputs', 11), ('event_transfer', 'returns', 11),
                ('event_transfer', 'stores', 30),
                ('node_callers', 'calls', 19), ('node_callers', 'machine', 4), ('node_callers', 'device', 2),
                ('node_callers', 'factory', 2), ('node_callers', 'scale', 3), ('node_callers', 'attach', 6),
                ('node_callers', 'stores', 36), ('node_callers', 'faults', 0), ('node_callers', 'declined', -1),
                ('object_audio', 'emitters', 30), ('object_audio', 'requests', 4), ('object_audio', 'stores', 36),
                ('object_audio', 'inputs', 101), ('object_audio', 'returns', 33), ('object_audio', 'declined', -1),
                ('object_audio', 'faults', 1), ('effect_transfer', 'calls', 48), ('effect_transfer', 'direct', 45),
                ('effect_transfer', 'declined', 2), ('effect_transfer', 'tails', 3), ('effect_transfer', 'updates', 33),
                ('effect_transfer', 'locations', 9), ('effect_transfer', 'steps', 35), ('effect_transfer', 'stores', 98),
                ('effect_transfer', 'frame_returns', 5), ('effect_transfer', 'matrix_returns', 9),
                ('geometry_inputs', 'attempts', 6), ('geometry_inputs', 'posted', 4),
                ('geometry_inputs', 'entered', 2), ('geometry_inputs', 'direct', 5),
                ('geometry_inputs', 'fields', 2), ('geometry_inputs', 'fields', 7),
                ('geometry_inputs', 'reloads', 4), ('geometry_inputs', 'reloads', -1),
                ('geometry_inputs', 'stores', 33),
                ('geometry_reads', 'calls', 8), ('geometry_reads', 'faults', 10),
                ('geometry_reads', 'fields', 98), ('geometry_reads', 'stores', 56), ('geometry_reads', 'policy', -1),
                ('geometry_reads', 'layout', -1), ('geometry_reads', 'allocation', -1),
                ('geometry_reads', 'resident', 31), ('geometry_reads', 'requests', 28),
                ('geometry_reads', 'acquired', -1), ('geometry_reads', 'acquired', 6),
                ('first_person_callers', 'calls', 24), ('first_person_callers', 'update', 19),
                ('first_person_callers', 'activity', 3), ('first_person_callers', 'inventory', 4),
                ('first_person_callers', 'stores', 57), ('first_person_callers', 'declined', -1),
                ('first_person_callers', 'faults', 24),
                ('effect_event_fields', 'calls', 0), ('effect_event_fields', 'groups', 92),
                ('effect_event_fields', 'policy', 3), ('effect_event_fields', 'ordered', 0),
                ('effect_event_fields', 'refused', 6), ('effect_event_fields', 'separate', 50),
                ('effect_event_fields', 'stack_reads', 92), ('effect_event_fields', 'reads', 0)):
            with self.subTest(key=key, field=field, value=wrong):
                changed = {key: dict(data[key], **{field: wrong})}
                self.assertEqual(frame_transfer_checks(changed), {key: False})
        for key in ('body_snapshot', 'mopp_ray_arguments', 'frame_sphere_bounds', 'collection_arguments',
                    'bound_sweep', 'bound_reserve', 'bound_compose', 'fixed_queries', 'contact_material', 'swarm_inputs',
                    'item_detach', 'damage_object',
                    'wake_tree',
                    'particle_root',
                    'function_rows', 'function_literals',
                    'light_model',
                    'moving_shape_types',
                    'first_person_camera_inputs', 'first_person_attachment_inputs', 'local_shape_types',
                    'attachment_scale',
                    'effect_vector',
                    'inline_bitmap_stamps', 'integer_queries', 'body_matrix', 'cast_controls', 'hud_reserve', 'emitter_basis', 'loop_root', 'audio_root',
                    'audio_distance', 'audio_scalar', 'query_ray',
                    'type_objects', 'wheel_contacts', 'contact_key',
                    'placement_disks', 'presented_locations', 'shadow_object_runs', 'deferred_chains',
                    'vehicle_section_skins', 'render_object_rows', 'model_main_stores', 'model_light_stores',
                    'body_rotation', 'phantom_velocity', 'component_frame', 'surface_polygons', 'submission_defaults',
                    'particle_direction', 'component_island',
                    'channel_seeks', 'record_views', 'effect_basis_transfer', 'simplex', 'collection_simplex',
                    'world_effect_locations', 'eager_node_storage', 'consumer_node_storage',
                    'vehicle_calls', 'effect_parts_transfer', 'effect_body_transfer',
                    'camera_basis', 'effect_scalar_transfer', 'contrail_scalar_transfer', 'geometry_reads',
                    'first_person_models', 'marker_parents'):
            for field in data[key]:
                with self.subTest(key=key, missing=field):
                    partial = {k: v for k, v in data[key].items() if k != field}
                    self.assertEqual(frame_transfer_checks({key: partial}), {key: False})
        for calls, invalid, guarded, valid in ((10, 0, 0, True), (9, 1, 0, True), (9, 0, 1, True),
                                               (6, 5, 0, False), (9, 0, 0, False), (11, 0, 0, False)):
            sample = dict(surface_polygons=data['surface_polygons'],
                          collection_polygon=dict(calls=calls, invalid=invalid, guarded=guarded))
            self.assertEqual(frame_transfer_checks(sample), {'surface_polygons': valid})
        fragmented = dict(data['effect_event_fields'], groups=0, refused=40, policy=0, separate=80, ordered=0)
        self.assertTrue(frame_transfer_checks({'effect_event_fields': fragmented})['effect_event_fields'])
        for reads in (0, 18, 64 * 17):
            lens = dict(data['marked_submission'], handle_reads=reads, handle_fallback=reads)
            self.assertTrue(frame_transfer_checks({'marked_submission': lens})['marked_submission'])
        del data['indexed_gate']['views']
        self.assertFalse(frame_transfer_checks(data)['indexed_gate'])

    def test_model_section_writes_use_current_plan_extents(self):
        log = ('Retained model sections builds=2 hits=3 new_frames=1 requests=7 refused=1'
               ' windows=3 window_requests=6 window_stores=22\n'
               'Retained model sections builds=1 hits=4 new_frames=2 requests=6 refused=2'
               ' windows=3 window_requests=4 window_stores=16\n')
        record = executor_totals(log, 'Retained model sections ')

        def valid(values):
            return frame_transfer_checks({'section_writes': values})['section_writes']

        self.assertTrue(valid(record))
        self.assertTrue(valid(dict(record, windows=0, window_requests=0, window_stores=0)))
        self.assertTrue(valid(dict(record, window_requests=0, window_stores=6)))
        for name in record:
            with self.subTest(missing=name):
                self.assertFalse(valid({k: v for k, v in record.items() if k != name}))
        for field, wrong in (('windows', 11), ('windows', 0), ('window_requests', 14), ('window_stores', 29),
                             ('window_stores', 117), ('new_frames', 8), ('requests', 161), ('refused', -1)):
            with self.subTest(field=field, wrong=wrong):
                self.assertFalse(valid(dict(record, **{field: wrong})))

    def test_owner_phases_exclude_boot_and_nest_per_executor(self):
        source=self.directory/'frame.cpp'
        source.write_text(r"""
#include "halo2/native_execution_accounting.hpp"
#include "halo2/detail/native_frame_accounting.hpp"
#include <thread>
using namespace halo2::execution_accounting;
constexpr UnitIdentity unit{"frame.cpp","a","b","tu15"};
Counter calls(&unit,"abcd",1);
void enter(bool fallback) {
    Scope record(calls,1);
    if(fallback) {record.literal();record.literal();}
}
void walk(FrameScope::Phase phase) {
    FrameScope owner(phase);
    for(unsigned n=0;n<30;++n) {
        enter(false);
        {FrameScope place(FrameScope::placement);enter(true);}
        enter(true);
    }
}
int main(int argc,char** argv) {
    enter(true);
    if(argc!=3 || !write_report(argv[1]))return 2;
    std::thread a(walk,FrameScope::command),b(walk,FrameScope::display);
    std::thread unmarked(enter,true);
    a.join();b.join();unmarked.join();
    if(!write_report(argv[2]))return 3;
    enter(false);
}
""")
        exe=self.directory/'frame'
        subprocess.run(['c++','-std=c++20','-O2','-pthread','-I'+str(ROOT/'include'),str(source),
                        str(ROOT/'src/runtime/native_execution_accounting.cpp'),'-o',str(exe)],check=True)
        path=self.directory/'frame.json'
        begin,end=self.directory/'begin.json',self.directory/'end.json'
        for enabled in ('0','1'):
            subprocess.run([str(exe),str(begin),str(end)],check=True,env=dict(os.environ,HALO2_NATIVE_EXECUTION_REPORT=str(path),
                           HALO2_NATIVE_EXECUTION_FRAMES=enabled))
            data=json.loads(path.read_text())
            snapshots=json.loads(begin.read_text()),json.loads(end.read_text()),data
            self.assertEqual(analyze(data)['totals']['entries'],183)
            self.assertEqual(analyze(data)['totals']['literal_statements'],244)
            if enabled=='0':
                self.assertNotIn('frame_rows',data)
                self.assertNotIn('frame_phases',analyze(data))
                with self.assertRaises(ValueError):
                    frame_loop(*snapshots)
                continue
            loop=frame_loop(*snapshots)
            self.assertEqual(loop['totals']['entries'],181)
            self.assertEqual(loop['translated_statements'],242)
            self.assertEqual(loop['unmarked'],dict(entries=1,body_entries=1,literal_statements=2))
            self.assertEqual(loop['active_phases'],['command','display','placement'])
            self.assertEqual(data['frame_fields'],['row','phase','entries','body_entries','literal_statements'])
            self.assertEqual({data['frame_phases'][phase]:[row,*counts]
                              for row,phase,*counts in data['frame_rows']},
                             {'command':[0,60,30,60],'display':[0,60,30,60],'placement':[0,60,60,120]})
            phases=analyze(data)['frame_phases']
            self.assertEqual(phases['placement']['totals']['literal_statements'],120)
            self.assertEqual(phases['command']['literal_rows'],1)
            self.assertEqual(phases['display']['top_literal_fallbacks'][0]['entries'],60)
            self.assertEqual(phases['late']['literal_rows'],0)
            for extra in (data['frame_rows'][0], [0,5,100,0,0], [0,0,0,0,-1], [1,2,1,0,0]):
                with self.assertRaises(ValueError):
                    analyze(dict(data,frame_rows=[*data['frame_rows'],extra]))

    def test_compare_pair_caller_stack_after_solver_returns(self):
        from validate_local_presentation_world import compare_pair_returns, pair_returns
        import struct
        source = self.directory / 'returns.cpp'
        source.write_text(r"""
#include "physics/runtime/native_tu15_frame_pair_return_evidence.hpp"
using namespace halo2;
namespace evidence = native_pair_return_evidence;
using evidence::Word;
struct Bank final : SourcePhysicsContactMemory {
    SourceDirectPageIndex pages;
    std::array<std::byte,4096> high{},low{};
    Bank() {
        direct_pages_=&pages;
        auto &block=pages.blocks[0];
        block=std::make_unique<SourceDirectPageIndex::Block>();
        (*block)[1]={low.data(),false};
        (*block)[2]={high.data(),false};
    }
    void read(Word,std::span<std::byte>) const override {std::abort();}
    void write(Word,std::span<const std::byte>) override {std::abort();}
    void put(Word address,Word value) {
        for(unsigned k=0;k<4;++k) {
            const Word a=address+k;
            (a<8192 ? low : high)[a&4095u]=std::byte(value>>(8*k));
        }
    }
};
int main(int argc,char**) {
    Bank bank;
    // The first argument spans two pages with no guaranteed linear backing.
    constexpr Word sp=0x2012;
    bank.put(sp-24,0x2f8994);
    for(Word j=0;j<5;++j)bank.put(sp-20+4*j,0xbcda0001u+j);
    bank.put(sp+0x10,0xf01c);
    bank.put(sp+0xfc,0x9988ff80u);
    evidence::record(bank,sp,sp,7,argc==2);
    bank.pages.blocks[0].reset();
    try {evidence::snapshot(bank,sp,sp,7,true);return 1;}
    catch(const std::runtime_error&){return 0;}
}
""")
        exe = self.directory / 'returns'
        subprocess.run(['c++', '-std=c++20', '-O2', '-I'+str(ROOT/'include'), '-I'+str(ROOT/'src'),
                        str(source), '-o', str(exe)], check=True)
        control = dict(role='serial')
        actual = dict(role='isolated', pair_simplex=dict(calls=1))
        name = 'pair-returns.bin'
        for role in ('serial', 'isolated'):
            folder = self.directory / role
            folder.mkdir()
            subprocess.run([exe] + (['typed'] if role=='isolated' else []),
                           env={**os.environ, 'HALO2_NATIVE_PAIR_RETURNS': str(folder / name)}, check=True)
        def compare():
            return compare_pair_returns(self.directory, control, actual)
        self.assertTrue(all(compare().values()))
        path = self.directory / 'isolated' / name
        expected = (1, 0x2012, 0x2012, 7, 0x2f8994, *range(0xbcda0001, 0xbcda0006), 0xf01c, 0x80)
        self.assertEqual(path.read_bytes(), struct.pack('<12I', *expected))
        for i in range(12):
            with self.subTest(field=i):
                altered = list(expected)
                altered[i] ^= 1
                path.write_bytes(struct.pack('<12I', *altered))
                if i in (1, 2, 4):
                    with self.assertRaisesRegex(ValueError, 'continuation'):
                        compare()
                else:
                    self.assertFalse(compare()['pair_caller_count' if i==0 else 'pair_caller_bytes'])
        path.write_bytes(b'x')
        with self.assertRaisesRegex(ValueError, 'Truncated'):
            pair_returns(path)
        path.unlink()
        self.assertFalse(compare()['pair_caller_count'])
        (self.directory / 'serial' / name).unlink()
        self.assertFalse(compare()['pair_caller_count'])
        actual['pair_simplex'] = {}
        self.assertTrue(all(compare().values()))

    def test_direct_stack_loads_and_fallback_reads(self):
        paths = [self.directory / name for name in ('before', 'after', 'final')]
        for scalar in (True, False):
            exe = self.directory / 'direct-reads'
            flags = ['-DHALO2_ACCOUNT_NATIVE_SCALARS=1'] if scalar else []
            subprocess.run(['c++', '-std=c++20', '-O2', '-pthread', *flags,
                            '-I'+str(ROOT/'include'), '-I'+str(ROOT/'src'),
                            str(ROOT/'tests/native_frame_direct_reads_tests.cpp'),
                            '-DHALO2_ACCOUNT_NATIVE_STACK=1', str(ROOT/'src/runtime/source_runtime_memory.cpp'),
                            str(ROOT/'src/runtime/source_runtime_snapshot_bytes.cpp'),
                            str(ROOT/'src/assets/cache_file_snapshot.cpp'),
                            str(ROOT/'src/runtime/native_execution_accounting.cpp'), '-o', str(exe)], check=True)
            subprocess.run([exe, *paths[:2]], check=True,
                           env=dict(os.environ, HALO2_NATIVE_EXECUTION_REPORT=str(paths[-1]),
                                    HALO2_NATIVE_EXECUTION_EDGES='1', HALO2_NATIVE_EXECUTION_FRAMES='1',
                                    HALO2_NATIVE_EXECUTION_OPERANDS='1'))
            reports = [json.loads(path.read_text()) for path in paths]
            expected = [(0x8004, 30, 4, 0), (0x8005, 32, 4, 1), (0x8007, 36, 8, 1),
                        (0x800b, 30, 4, 0), (0x800c, 67, 1, 1),
                        (0x8010, 0, 12, 1), (0x8011, 4, 4, 1), (0x8012, 12, 4, 1)]
            if scalar:
                expected += [(0x8000, 0, 4, 2), (0x30aa7e, 8, 4, 2), (0x8001, 1, 1, 2),
                             (0x8002, 16, 2, 2), (0x8003, 19, 3, 2), (0x8005, 32, 4, 2),
                             (0x8006, 4, 4, 2), (0x8007, 36, 8, 0), (0x8009, 12, 4, 2),
                             (0x800a, 29, 2, 2), (0x800c, 67, 1, 2),
                             (0x8010, 0, 12, 0), (0x8012, 12, 4, 2)]
            rows = [[0x30b952, 0x30aa70, 0, *r, 1] for r in sorted(expected)]
            self.assertEqual(frame_loop(*reports)['stack_operands']['rows'], rows)

    def test_recursive_callers_on_independent_threads(self):
        source = self.directory/'scopes.cpp'
        source.write_text(r"""
#include "halo2/native_execution_accounting.hpp"
#include "halo2/detail/native_frame_accounting.hpp"
#include "halo2/detail/physics_scalar_memory.hpp"
#include "halo2/physics_contact_runtime.hpp"
#include <thread>
using namespace halo2::execution_accounting;
constexpr UnitIdentity unit{"scopes.cpp","a","b","tu15"};
Counter root(&unit,"caller",0), child(&unit,"required_entry_original",1);
struct Bank : halo2::SourcePhysicsContactMemory {
    std::array<std::byte,4096> bytes{};
    halo2::SourceDirectPageIndex index;
    Bank() {
        index.blocks[0] = std::make_unique<halo2::SourceDirectPageIndex::Block>();
        (*index.blocks[0])[1] = {bytes.data(),false};
        direct_pages_ = &index;
    }
    void read(unsigned, std::span<std::byte>) const override { throw 1; }
    void write(unsigned, std::span<const std::byte>) override { throw 2; }
};
void walk(unsigned depth) {
    Scope call(child,1);
    Bank bank, other;
    unsigned cursor=0x2000+depth;
    RequiredCall border(0x1234,0x10+depth,depth==0,&bank,0x1000,&cursor);
    halo2::SourcePhysicsContactRuntimeAbi abi{};
    abi.gp[4]=0x1000;
    RequiredRegisters registers(border,abi);
    abi.gp[4]+=4;
    if(depth==0) {
        abi.gp[0]=depth+1;
        abi.xmm[3][0]=0x7fc00000;
        abi.eflags=1;
        abi.x87_status=0x40;
    } else if(depth==1) {
        abi.xmm[4][2]=0x80000000;
        abi.floating_point.emplace(halo2::SourcePhysicsFactoryFloatingPoint{0x37f,0x1f80});
    }
    for (unsigned address : {0x1000,0x1003,0x1004,0x1043,0x1044})
        (void)halo2::physics_step_detail::r(bank,address,1);
    (void)halo2::physics_step_detail::r(other,0x1004);
    cursor+=16;
    RequiredCall::access(&bank,0x1000,4,false);
    RequiredCall::access(&bank,0x1004,4,false);
    RequiredCall::access(&bank,0x1043,1,true);
    RequiredCall::access(&bank,0x1044,4,false);
    RequiredCall::access(&bank,0x0fff,1,false);
    RequiredCall::access(&other,0x1008,4,false);
    RequiredCall::access(&bank,0x100c,0,true);
    if(depth) {
        try {walk(depth-1);} catch (...) {
            RequiredCall::access(&bank,0x1008,4,false);
            (void)halo2::physics_step_detail::r(bank,0x1008);
            throw;
        }
    } else throw 3;
}
void worker() {
    Scope outer(root,1);
    for(unsigned i=0;i<128;++i)try {walk(2);}catch(int) {}
}
int main(int argc,char** argv) {
    {Scope boot(child,1);required_call(0xf0,0x11,false);}
    if(argc!=3 || !write_report(argv[1]))return 2;
    std::thread a(worker),b(worker);
    a.join();b.join();
    if(!write_report(argv[2]))return 3;
    {Scope cleanup(root,1);}
}
""")
        exe = self.directory/'scopes'
        subprocess.run(['c++', '-std=c++20', '-O2', '-pthread', '-DHALO2_ACCOUNT_NATIVE_SCALARS=1',
                        '-I'+str(ROOT/'include'), str(source),
                        str(ROOT/'src/runtime/native_execution_accounting.cpp'), '-o', str(exe)], check=True)
        paths = [self.directory/name for name in ('before', 'after', 'final')]
        def execute(operands, registers=0):
            subprocess.run([str(exe), *paths[:2]], check=True,
                           env=dict(os.environ, HALO2_NATIVE_EXECUTION_REPORT=str(paths[-1]),
                                    HALO2_NATIVE_EXECUTION_EDGES='1', HALO2_NATIVE_EXECUTION_FRAMES='1',
                                    HALO2_NATIVE_EXECUTION_OPERANDS=str(operands),
                                    HALO2_NATIVE_EXECUTION_REGISTERS=str(registers)))
            return [json.loads(path.read_text()) for path in paths]
        snapshots = execute(0)
        result = frame_loop(*snapshots)
        self.assertEqual(result['totals']['unwinds'], 768)
        self.assertEqual([(row['symbol'], row['entries'], row['unwinds'], row['unwinds_without_body'])
                          for row in result['unwind_owners']], [('required_entry_original', 768, 768, 768)])
        callers = result['callers']
        symbols = [None]+[owner[1] for owner in callers['owners']]
        self.assertEqual({(symbols[p], symbols[c]): n for p, c, n in callers['rows']},
                         {(None, 'caller'): 2, ('caller', 'required_entry_original'): 256,
                          ('required_entry_original', 'required_entry_original'): 512})
        self.assertEqual(callers['entries'], 770)
        required = result['required_calls']
        self.assertEqual(required['entries'], 768)
        self.assertEqual(sorted(required['rows']), [[0x1234, n, int(n == 16), 256] for n in (16, 17, 18)])
        self.assertEqual(result['stack_accesses']['fields'], SCALAR_FIELDS)
        self.assertEqual(result['stack_accesses']['rows'],
                         [[0x1234, n, int(n == 16), 256, 256, 256, 256, 256 if n == 16 else 512, 0, 256,
                           256, 512, 512 if n == 16 else 768]
                          for n in (16, 17, 18)])
        first, after, final = snapshots
        with self.assertRaisesRegex(ValueError, 'Scalar stack layout changed'):
            frame_loop(dict(first, stack_fields=STACK_FIELDS), after, final)
        row = after['stack_rows'][0]
        for bad in ([row, row], [row[:-1]], [row[:3]+[257]+row[4:]], [row[:4]+[257]+row[5:]],
                    [row[:-3]+[257,512,512]], [row[:-3]+[0,512,1]], [row[:-3]+[256,512,255]],
                    [row[:-1]+[0]], [row[:-1]+[-1]], [row[:-1]+[True]], [[-1]+row[1:]]):
            with self.assertRaises(ValueError):
                analyze(dict(after, stack_rows=bad))
        with self.assertRaisesRegex(ValueError, 'collection changed'):
            frame_loop({k: v for k, v in first.items() if not k.startswith('stack_')}, after, final)
        with self.assertRaisesRegex(ValueError, 'decreased'):
            frame_loop(first, after, dict(final, stack_rows=final['stack_rows'][1:]))
        for bad in ([], [[0, 0, False, 1]], [[0, 1, 2, 1]], [[0x100000000, 0, 0, 1]],
                    [[0, -1, 0, 1]], [[0, 10, 0, 0]], [[0, 10, 0, 1]]*2):
            with self.assertRaises(ValueError):
                analyze(dict(first, required_rows=bad))
        with self.assertRaisesRegex(ValueError, 'decreased'):
            frame_loop(dict(first, required_rows=[[0x99, 0x11, 0, 1]]), after, final)
        with self.assertRaisesRegex(ValueError, 'collection changed'):
            frame_loop({k: v for k, v in first.items() if not k.startswith(('required_', 'stack_'))}, after, final)
        with self.assertRaisesRegex(ValueError, 'Incomplete stack access'):
            analyze({k: v for k, v in first.items() if not k.startswith('required_')})
        for bad in ([], [[0, 1, True]], [[2, 1, 1]], [[0, 0, 1]], [[0, 1, 2]], [[0, 1, 1]]*2):
            with self.assertRaises(ValueError):
                analyze(dict(first, edge_rows=bad))
        # Counts still reconcile per callee, but a previously recorded edge
        # disappeared between snapshots. Refuse the interval as incomplete.
        with self.assertRaisesRegex(ValueError, 'decreased'):
            frame_loop(first, dict(after, edge_rows=[[0,1,2],[1,2,257],[2,2,512]]), final)
        with self.assertRaisesRegex(ValueError, 'collection changed'):
            frame_loop({k: v for k, v in first.items() if not k.startswith('edge_')}, after, final)

        # The detailed report must reconcile independently with every access
        # counter. Each exception returns to a different instruction cursor.
        self.assertNotIn('stack_operands', result)
        before, measured, end = execute(1)
        detailed = frame_loop(before, measured, end)
        operands = detailed.pop('stack_operands')
        self.assertNotIn('register_changes', detailed)
        initial, active, stopped = execute(1, 1)
        changed = frame_loop(initial, active, stopped)
        changes = changed.pop('register_changes')
        calls = {tuple(row[:3]): row[3] for row in changed['required_calls']['rows']}
        self.assertEqual(len(decoded_dispatch_links(changed, calls)), 5)
        broken = dict(changed, callers=dict(changed['callers'], rows=[]))
        with self.assertRaisesRegex(ValueError, 'changed relative'):
            decoded_dispatch_links(broken, calls)
        path_report = changed.pop('dispatch_links')
        self.assertNotIn('dispatch_links', result)
        self.assertEqual((path_report['arrivals'], path_report['children']), (768, 512))
        names = [None, *(row[1] for row in path_report['owners'])]
        self.assertEqual({(target, side, names[owner]): count
                          for _, target, _, side, owner, count in path_report['rows']}, {
            (18, 0, 'caller'): 256, (18, 1, 'required_entry_original'): 256,
            (17, 0, 'required_entry_original'): 256, (17, 1, 'required_entry_original'): 256,
            (16, 0, 'required_entry_original'): 256})
        links = active['dispatch_link_rows']
        def altered_link(index, value):
            altered = [row[:] for row in links]
            altered[-1][index] = value
            return altered
        for invalid in (links[:-1], links * 2, altered_link(0, -1), altered_link(3, 2),
                        altered_link(4, 0), altered_link(4, 3), altered_link(5, 1),
                        altered_link(5, False), altered_link(5, -5)):
            with self.assertRaisesRegex(ValueError, 'dispatcher link|Dispatcher link'):
                analyze(dict(active, dispatch_link_rows=invalid))
        with self.assertRaisesRegex(ValueError, 'collection changed'):
            frame_loop({k: v for k, v in initial.items() if not k.startswith('dispatch_link_')},
                       active, stopped)
        self.assertEqual(changed.pop('stack_operands'), operands)
        self.assertEqual(changed, result)
        totals = changes['totals']
        for key in ('measured', 'unwound', 'esp'):
            self.assertEqual(totals[key], 768)
        for key in ('eax', 'xmm3_lo', 'xmm4_hi', 'controls', 'same_except_esp', 'eflags', 'x87_status'):
            self.assertEqual(totals[key], 256)
        self.assertEqual(totals['xmm'], 512)
        self.assertEqual(totals['gp_except_esp'], 256)
        self.assertEqual(totals['xmm4_lo'], 0)
        self.assertEqual(totals['xmm3_hi'], 0)
        self.assertEqual(totals['mmx_present'], 0)
        # Each of the three nested calls unwinds. ESP changes in its low
        # byte and the innermost one changes AL too.
        self.assertEqual(changes['byte_rows'], [
            [0x1234, 16+d, int(not d), 0x10000+int(not d), 1, 256] for d in range(3)])
        # Only calls with changes outside GP need a second row. Both
        # rows retain the exact GP mask, unwind bit and 32-bit XMM lane.
        self.assertEqual(changes['lane_rows'], [
            [0x1234, 16, 1, 0x10001, 1 << 12, 1, 0x40, 0, 0, 1, 256],
            [0x1234, 17, 0, 0x10000, 1 << 18, 0, 0, 0x37f, 0x1f80, 9, 256]])
        for pos, value in ((3, 0x10000), (4, 1 << 13), (4, 1 << 32), (5, 0), (6, 65536),
                           (7, 65536), (8, True), (9, 0), (9, 33), (10, 257)):
            malformed = [row[:] for row in active['register_lane_rows']]
            malformed[0][pos] = value
            with self.subTest(pos=pos, value=value), self.assertRaises(ValueError):
                analyze(dict(active, register_lane_rows=malformed))
        for malformed in (None, [], active['register_lane_rows']*2):
            with self.assertRaises(ValueError):
                frame_loop(initial, dict(active, register_lane_rows=malformed), stopped)
        with self.assertRaisesRegex(ValueError, 'Register lane collection changed'):
            frame_loop({k:v for k,v in initial.items() if not k.startswith('register_lane_')},
                       active, stopped)
        for pos, value in ((3, -1), (3, True), (3, 0), (3, 1 << 32), (4, 0), (4, 2), (5, 257)):
            malformed = [row[:] for row in active['register_byte_rows']]
            malformed[0][pos] = value
            with self.subTest(pos=pos, value=value), self.assertRaises(ValueError):
                analyze(dict(active, register_byte_rows=malformed))
        for malformed in (None, [], active['register_byte_rows']*2):
            with self.assertRaises(ValueError):
                frame_loop(initial, dict(active, register_byte_rows=malformed), stopped)
        with self.assertRaisesRegex(ValueError, 'Register byte collection changed'):
            frame_loop({k:v for k,v in initial.items() if not k.startswith(('register_byte_', 'register_lane_'))},
                       active, stopped)
        with self.assertRaisesRegex(ValueError, 'Register collection'):
            frame_loop(before, active, stopped)
        for field, count in (('tail', True), ('measured', 257), ('measured', -1), ('unwound', 999),
                             ('same_except_esp', 256), ('xmm', 0), ('gp_except_esp', 0)):
            rows = [row[:] for row in active['register_rows']]
            rows[0][active['register_fields'].index(field)] = count
            with self.assertRaises(ValueError):
                analyze(dict(active, register_rows=rows))
        for bad in (None, [], active['register_rows'][:-1], active['register_rows']*2):
            with self.assertRaises(ValueError):
                frame_loop(initial, dict(active, register_rows=bad), stopped)
        calls = Counter({tuple(row[:3]): row[3] for row in changed['required_calls']['rows']})
        summary = dict(totals=Counter())
        marked = dict(changed, register_changes=changes)
        for _ in range(2):
            observe_stack(marked, calls, summary)
        summed = stack_report(calls+calls, summary)['register_changes']
        self.assertEqual(summed['totals'], {k: 2*n for k, n in totals.items()})
        self.assertEqual(summed['byte_rows'], [row[:5]+[2*row[5]] for row in changes['byte_rows']])
        self.assertEqual(summed['lane_rows'], [row[:-1]+[2*row[-1]] for row in changes['lane_rows']])
        with self.assertRaisesRegex(ValueError, 'Mixed register lane coverage'):
            legacy = {k:v for k,v in changes.items() if not k.startswith('lane_')}
            observe_stack(dict(marked, register_changes=legacy), calls, summary)
        with self.assertRaisesRegex(ValueError, 'Mixed register byte coverage'):
            legacy = {k:v for k,v in changes.items() if not k.startswith('byte_')}
            observe_stack(dict(marked, register_changes=legacy), calls, summary)
        with self.assertRaisesRegex(ValueError, 'Mixed register'):
            observe_stack(changed, calls, summary)
        with self.assertRaises(ValueError):
            observe_stack(dict(marked, register_changes=dict(changes, totals={})), calls, dict(totals=Counter()))
        self.assertEqual(detailed, result)
        expected = []
        for d in range(3):
            route = [0x1234, 16 + d, int(not d)]
            for offset in (0, 3, 4, 67):
                expected.append([*route, 0x2000 + d, offset, 1, 2, 256])
            for offset, width, kind in [(0, 4, 0), (4, 4, 0), (67, 1, 1)] + ([(8, 4, 0), (8, 4, 2)] if d else []):
                expected.append([*route, 0x2010 + d, offset, width, kind, 256])
        self.assertEqual(operands['rows'], sorted(expected))
        for changes in ({0: 0}, {2: False}, {3: -1}, {3: 1 << 32}, {4: 68}, {5: 0},
                        {5: 5}, {6: 3}, {7: 255}, {7: 0}, {7: True}):
            changed = [row[:] for row in measured['operand_rows']]
            for i, value in changes.items():
                changed[0][i] = value
            with self.assertRaises(ValueError):
                analyze(dict(measured, operand_rows=changed))
        for invalid in ([], None, expected + expected[:1], expected[1:], [expected[0][:-1], *expected[1:]]):
            with self.assertRaises(ValueError):
                analyze(dict(measured, operand_rows=invalid))
        with self.assertRaisesRegex(ValueError, 'operand collection changed'):
            frame_loop(first, measured, end)
        # Aggregate counts are unchanged if the cursor moves. A single
        # disappearing operand must still invalidate the interval.
        moved = [r[:] for r in end['operand_rows']]
        moved[0][3] += 1
        with self.assertRaisesRegex(ValueError, 'decreased'):
            frame_loop(before, measured, dict(end, operand_rows=moved))
        sites = Counter({tuple(r[:3]): r[3] for r in required['rows']})
        summary = dict(totals=Counter())
        for _ in range(2):
            observe_stack(dict(result, stack_operands=operands), sites, summary)
        report = stack_report(sites + sites, summary)
        complete = dict(result, stack_operands=operands)
        totals = transfer_totals(complete)
        self.assertEqual((totals['sites'], totals['measured'], totals['near_scalars']), (3, 768, 2048))
        for altered in (result, dict(complete, stack_accesses={}),
                        dict(complete, required_calls=dict(required, entries=767)),
                        dict(complete, required_calls=dict(required, rows=required['rows'] * 2)),
                        dict(complete, stack_operands=dict(operands, rows=expected[1:]))):
            with self.assertRaises(ValueError):
                transfer_totals(altered)
        self.assertEqual(report['stack_operands']['rows'], [r[:-1] + [512] for r in sorted(expected)])
        with self.assertRaisesRegex(ValueError, 'Mixed stack operand coverage'):
            observe_stack(result, sites, summary)
        for damaged in (None, {}, dict(operands, kinds=[]), dict(operands, rows=expected[1:])):
            with self.assertRaises(ValueError):
                observe_stack(dict(result, stack_operands=damaged), sites, summary)

    def test_frame_jobs_inherit_submission_phase_and_restore_after_exceptions(self):
        exe = self.directory/'jobs'
        subprocess.run(['c++', '-std=c++20', '-O2', '-pthread', '-DHALO2_ACCOUNT_NATIVE_FRAME=1',
                        '-I'+str(ROOT/'include'), '-I'+str(ROOT/'src'),
                        str(ROOT/'tests/native_frame_accounting_jobs_tests.cpp'),
                        str(ROOT/'src/runtime/native_parallel.cpp'),
                        str(ROOT/'src/runtime/native_execution_accounting.cpp'), '-o', str(exe)], check=True)
        for serial in (False, True):
            path = self.directory/('serial.json' if serial else 'parallel.json')
            env = dict(os.environ, HALO2_NATIVE_EXECUTION_REPORT=str(path), HALO2_NATIVE_EXECUTION_FRAMES='1')
            env.pop('HALO2_REFERENCE_SERIAL_NATIVE', None)
            if serial:
                env['HALO2_REFERENCE_SERIAL_NATIVE'] = '1'
            result = subprocess.run([str(exe)], check=True, env=env, text=True,
                                    stdout=subprocess.PIPE, timeout=20)
            counts = list(map(int, result.stdout.split()))
            report = analyze(json.loads(path.read_text()))
            self.assertEqual(len(counts), 8)
            self.assertTrue(all(count > 0 for count in counts))
            self.assertEqual(report['totals']['entries'], sum(counts))
            self.assertEqual(report['totals']['literal_statements'], sum(counts))
            self.assertEqual(report['totals']['active'], 0)
            for phase, count in zip(('command', 'display', 'effects', 'placement', 'update', 'move', 'late'),
                                    counts[:-1], strict=True):
                self.assertEqual(report['frame_phases'][phase]['totals'],
                                 dict(entries=count, body_entries=count, literal_statements=count))

    def test_native_parent_nested_fallback_recursion_exceptions_images_and_threads(self):
        transformed,manifest=instrument(FIXTURE,FIXTURE,'src/fixture_generated.cpp')
        self.assertEqual(manifest['function_count'],9)
        self.assertFalse(manifest['service_callbacks_replaced'])
        self.assertFalse(manifest['native_admission_state_modified'])
        outputs=[]
        for name,text in (('original',FIXTURE),('accounted',transformed)):
            source=self.directory/(name+'.cpp');binary=self.directory/name;source.write_text(text)
            command=['c++','-std=c++20','-O2','-pthread','-I'+str(ROOT/'include'),str(source)]
            if name=='accounted':command.append(str(ROOT/'src/runtime/native_execution_accounting.cpp'))
            command+=['-o',str(binary)];subprocess.run(command,check=True,capture_output=True)
            env=dict(os.environ,HALO2_NATIVE_EXECUTION_REPORT=str(self.directory/'counts.json'))
            outputs.append(subprocess.check_output([str(binary)],env=env,text=True))
        self.assertEqual(outputs[0],outputs[1])
        report=json.loads((self.directory/'counts.json').read_text());fields=report['row_fields']
        REPORTS['nested_recursion_exceptions_images_threads']=dict(runtime=report,analysis=analyze(report),output_sha256=hashlib.sha256(outputs[0].encode()).hexdigest())
        rows={(row[1],report['image_names'][row[2]]):dict(zip(fields,row)) for row in report['rows']}
        parent=rows['100','tu15'];self.assertEqual((parent['entries'],parent['body_entries'],parent['literal_statements'],parent['returns_without_body']),(2,1,3,1))
        child=rows['200','tu15'];self.assertEqual((child['entries'],child['body_entries'],child['literal_statements']),(2,1,1))
        recurse=rows['300','tu15'];self.assertEqual((recurse['entries'],recurse['body_entries'],recurse['literal_statements']),(3,3,3))
        self.assertEqual(rows['400','tu15']['unwinds'],1)
        self.assertEqual(rows['400','tu15']['unwinds_without_body'],0)
        self.assertEqual(rows['500','tu15']['unwinds_without_body'],1)
        self.assertEqual(rows['100','map-pack11']['returns_without_body'],1)
        self.assertEqual(rows['600','tu15']['entries'],2000)
        self.assertEqual(rows['600','map-pack11']['entries'],1)
        self.assertEqual(rows['700','tu15']['literal_statements'],2000)
        self.assertEqual(rows['800','tu15']['literal_statements'],3)
        self.assertEqual(rows['900','tu15']['entries'],4)
        self.assertEqual(report['omitted_records'],0);self.assertEqual(report['active_scopes'],0)
        self.assertFalse(report['native_closure_proved'])
        self.assertLess((self.directory/'counts.json').stat().st_size,1_048_576)

    def test_specialized_reference_requires_exact_prepared_source_and_records_its_origin(self):
        source='static void run_100(State &s) {s.instruction_literal(0x100u);}\n'
        for symbol in ('native_frame_misc_reference_100', 'native_frame_misc_reference_100_cubic_base'):
            reference=source.replace('static void run_100', f'void {symbol}')
            prepared=source+reference
            with self.subTest(symbol=symbol), mock.patch('specialize_native_operands.specialize',return_value=(prepared,{})):
                generated,manifest=instrument(prepared,source,'src/fixture_generated.cpp')
                body=next(row for row in manifest['functions']if row['symbol']==symbol)
                self.assertEqual(body['canonical_reference_owner'],'100')
                self.assertEqual(body['canonical_body_sha256'],hashlib.sha256(source.rstrip().encode()).hexdigest())
                self.assertEqual(body['source_body_semantics'],'specialized_reference_sites')
                self.assertEqual(generated.count('::halo2::execution_accounting::record_literal('),2)
                with self.assertRaisesRegex(ValueError,'failed complete operand specialization check'):
                    instrument(source+reference.replace('0x100u','0x101u'),source,'src/fixture_generated.cpp')
                with self.assertRaisesRegex(ValueError,'absent from canonical source'):
                    instrument(source+reference.replace('_reference_100','_reference_101'),source,'src/fixture_generated.cpp')

    def test_live_support_native_wrappers_require_exact_specializer_provenance(self):
        name='src/physics/physics_live_support_tu15_generated.cpp'
        source=('static void run_100(WorldState &s) {s.instruction_literal(0x100u);}\n'
                'void source_run_physics_live_support_tu15(WorldState &s) {run_100(s);}\n')
        wrapper=('static void run_8f2a0(WorldState &s) {\n'
                 '    halo2::native_event_world_cleanup_detail::EventWorldCleanup{s}.run();\n}\n')
        reference='void native_fixture_reference_100(WorldState &s) {s.instruction_literal(0x100u);}\n'
        prepared=source+reference+wrapper

        def receipt(alias, owners=('8f2a0',)):
            return dict(canonical_sha256=hashlib.sha256(source.encode()).hexdigest(),
                        specialized_sha256=hashlib.sha256(alias.encode()).hexdigest(),
                        native_spatial_owners=list(owners))

        with mock.patch('specialize_native_operands.specialize',return_value=(prepared,receipt(prepared))) as specialize:
            counted,manifest=instrument(prepared,source,name)
            specialize.assert_called_once_with(source)
            rows={row['symbol']:row for row in manifest['functions']}
            added=rows['8f2a0']
            self.assertEqual(added['source_body_semantics'],'generated_native_wrapper')
            self.assertIsNone(added['canonical_body_sha256'])
            self.assertEqual(added['input_body_sha256'],hashlib.sha256(wrapper.rstrip().encode()).hexdigest())
            self.assertEqual(added['literal_sites'],0)
            self.assertEqual(added['dynamic_instruction_forwarders'],[])
            self.assertEqual(rows['native_fixture_reference_100']['canonical_reference_owner'],'100')
            self.assertEqual(counted.count('::halo2::execution_accounting::record_literal('),2)
            self.assertIn('"8f2a0",0u,0u',counted)
            for changed in (prepared+'// stale alias\n', prepared.replace('Cleanup{s}.run()', 'Cleanup{s}.stop()')):
                with self.subTest(changed=changed), self.assertRaisesRegex(ValueError,'failed complete operand specialization check'):
                    instrument(changed,source,name)
            with self.assertRaisesRegex(ValueError,'absent from canonical source'):
                instrument(prepared,source,'src/unrelated_generated.cpp')

        unregistered=source+wrapper
        with mock.patch('specialize_native_operands.specialize',return_value=(unregistered,receipt(unregistered))):
            with self.assertRaisesRegex(ValueError,'native wrapper failed complete operand specialization check'):
                instrument(unregistered.replace('Cleanup{s}.run()', 'Cleanup{s}.stop()'),source,name)
            translated='static void run_8f2a0(WorldState &s) {s.instruction_literal(0x8f2a0u);}\n'
            with self.assertRaisesRegex(ValueError,'absent from canonical source'):
                instrument(source+translated,source,name)
        for metadata in (receipt(unregistered,()), receipt(unregistered,('8f2a0','8f2a0')),
                         receipt(unregistered)|{'canonical_sha256':'0'*64},
                         receipt(unregistered)|{'specialized_sha256':'0'*64}):
            with self.subTest(metadata=metadata), mock.patch('specialize_native_operands.specialize',
                     return_value=(unregistered,metadata)), self.assertRaisesRegex(ValueError,'no exact specializer registration'):
                instrument(unregistered,source,name)
        for callback in ('s.instruction_literal(0x8f2a0u);', 's.services.instruction(pc);'):
            changed=source+wrapper.replace('\n}',f'\n    {callback}\n}}')
            with self.subTest(callback=callback), mock.patch('specialize_native_operands.specialize',
                     return_value=(changed,receipt(changed))), self.assertRaisesRegex(ValueError,'contains an instruction callback'):
                instrument(changed,source,name)

    def test_manifest_can_use_compact_json_without_exceeding_the_fixed_limit(self):
        large={'functions':[{'symbol':'value'}]*34_000}
        self.assertGreater(len(json.dumps(large,indent=2)),1_048_576)
        encoded=encode_manifest(large)
        self.assertLessEqual(len(encoded.encode()),1_048_576)
        self.assertEqual(json.loads(encoded),large)
        with self.assertRaisesRegex(ValueError,'exceeds bounded report size'):
            encode_manifest({'value':'a'*1_048_576})

    def test_large_native_manifest_preserves_every_function_and_optional_key(self):
        rows=[dict(symbol=str(i),literal_sites=i,canonical_body_sha256='d'*64,
                   dynamic_instruction_forwarders=[],state_type='WorldState') for i in range(6500)]
        rows[0]['canonical_reference_owner']='1e4a40'
        rows[-1]['dynamic_instruction_forwarders']=['state.instruction_literal(site)']
        source=dict(schema='native-execution-instrumentation-v1',functions=rows,function_count=len(rows),
                    embedded_units=[{'functions':rows[:2]}])
        self.assertGreater(len(json.dumps(source,separators=(',',':'))),1_048_576)
        encoded=encode_manifest(source)
        self.assertLessEqual(len(encoded.encode()),1_048_576)
        self.assertEqual(decode_manifest(encoded),source)
        self.assertEqual(decode_manifest(json.dumps(source)),source)
        for kind in ('overlap','truncated','missing','duplicated'):
            broken=json.loads(encoded)
            if kind=='overlap':broken['functions'][0][-1]['symbol']='stale'
            if kind=='truncated':broken['functions'][0].pop()
            if kind=='missing':broken['functions'].pop()
            if kind=='duplicated':broken['function_columns'][0]=broken['function_columns'][1]
            with self.subTest(kind=kind), self.assertRaises(ValueError):
                decode_manifest(json.dumps(broken))

    def test_native_service_sites_require_exact_source_hash_without_rewriting_counts(self):
        name='src/native-service.hpp';source='inline void service(State &s){s.instruction_literal(0x33b590u);s.instruction_literal(0x33b595u);s.instruction_literal(0x33b597u);}\n'
        pin=hashlib.sha256(source.encode()).hexdigest()
        with mock.patch.dict(NATIVE_SERVICE_OBSERVATIONS,{(name,'service'):pin}):
            _,manifest=instrument(source,source,name)
            self.assertEqual(manifest['functions'][0]['source_body_semantics'],'native_service_observation_sites')
            fields=['unit','symbol','image','literal_sites','dynamic_forwarders','entries','body_entries','literal_statements','returns','unwinds','returns_without_body','unwinds_without_body','active']
            raw=dict(schema='native-execution-accounting-v1',units=[[name,pin,'1'*64,'tu15']],image_names=['map-pack11','tu15','unknown'],row_fields=fields,
                rows=[[0,'service',1,3,0,2,2,6,2,0,0,0,0]],omitted_records=0,registration_failures=0,active_scopes=0)
            report=analyze(raw);self.assertEqual(report['native_service_observation_rows'],1);self.assertEqual(report['literal_fallback_rows'],0)
            self.assertEqual(report['totals']['literal_statements'],6);self.assertEqual(report['native_service_observation_totals']['literal_statements'],6)
            raw['units'][0][1]='f'*64;report=analyze(raw)
            self.assertEqual(report['native_service_observation_rows'],0);self.assertEqual(report['literal_fallback_rows'],1)
            self.assertEqual(report['totals']['literal_statements'],6)

    def test_cull_work_requires_matching_history_and_mask_totals(self):
        from validate_local_presentation_world import cull_work_evidence, executor_totals
        row = ('Native main cull work: models=4 bsp=1 arena_read_words=3072 arena_scan_words=2560 '
               'changed_words=20 adjacent_inputs=3 adjacent_matrices=12 same_fp_inputs=2 same_fp_matrices=8 '
               'reused_inputs=2 reused_matrices=5 compared_blocks=160 changed_blocks=4 scope=main\n')
        work = executor_totals(row * 2, 'Native main cull work: ')
        self.assertTrue(cull_work_evidence(work, required=True))
        self.assertFalse(cull_work_evidence({}, required=True))
        self.assertFalse(cull_work_evidence(work, reference=True))
        empty = dict(work, reused_inputs=0, reused_matrices=0, compared_blocks=0, changed_blocks=0)
        self.assertTrue(cull_work_evidence(empty, reference=True))
        self.assertFalse(cull_work_evidence(empty))
        for key in work:
            with self.subTest(missing=key):
                self.assertFalse(cull_work_evidence({k: v for k, v in work.items() if k != key}))
        for key, value in (('models', 7), ('arena_read_words', 5119), ('arena_scan_words', 5119),
                           ('reused_inputs', 5), ('reused_matrices', 7), ('reused_matrices', 17),
                           ('adjacent_inputs', 3), ('same_fp_matrices', 9), ('changed_blocks', 2),
                           ('changed_blocks', 41), ('compared_blocks', 319)):
            with self.subTest(field=key, altered=value):
                self.assertFalse(cull_work_evidence(dict(work, **{key: value})))

    def test_shadow_rejections_account_for_both_fp_paths(self):
        from validate_local_presentation_world import executor_totals, shadow_fp_evidence
        transfers = {'134e2a': dict(joined=2), '134ee0': dict(joined=6)}
        fp = executor_totals('Shadow rejection x87: retained=3 transferred=1\n' * 2,
                             'Shadow rejection x87: ')
        self.assertTrue(shadow_fp_evidence(transfers, fp))
        self.assertTrue(shadow_fp_evidence({}, {}))
        for bad in ({}, dict(retained=8), dict(transferred=8), dict(retained=9, transferred=-1),
                    dict(fp, retained=7), dict(fp, transferred=1)):
            self.assertFalse(shadow_fp_evidence(transfers, bad))

    def test_direct_shadow_setup_and_camera_receipts(self):
        from validate_local_presentation_world import receiver_transfers, shadow_view_evidence
        def line(site,calls,words):
            return f'Receiver grouped transfer: site=0x{site:x} calls={calls} words={words}\n'
        shadow=line(0x134c39,2,92)
        copies=line(0x135768,2,222)
        light=line(0x135768,1,666)
        totals=receiver_transfers(shadow+copies+light+copies+shadow)
        self.assertEqual(totals['134c39'],dict(calls=4,words=184))
        self.assertTrue(shadow_view_evidence(totals,True))
        self.assertTrue(shadow_view_evidence({},False))
        self.assertFalse(shadow_view_evidence({},True))
        for invalid in (shadow,copies,light+shadow,shadow+line(0x135768,2,333),
                        copies+line(0x134c39,2,91),shadow+line(0x135768,2,221),
                        line(0x134c39,0,0)+light):
            self.assertFalse(shadow_view_evidence(receiver_transfers(invalid),True))

    def test_rejected_shadow_object_stack(self):
        from validate_local_presentation_world import executor_totals, rejection_stack_evidence
        label = 'Shadow rejection stack: '
        totals = executor_totals((label + 'calls=7 stores=175\n') * 2, label)
        self.assertTrue(rejection_stack_evidence(dict(object_returns=14), totals))
        self.assertTrue(rejection_stack_evidence({}, {}))
        self.assertFalse(rejection_stack_evidence({}, totals))
        for bad in ({}, dict(calls=14), dict(calls=13, stores=350), dict(calls=14, stores=349),
                    dict(calls=14, stores=420)):
            self.assertFalse(rejection_stack_evidence(dict(object_returns=14), bad))

    def test_shadow_parent_and_rejection_share_one_call(self):
        from validate_local_presentation_world import receiver_transfers, shadow_object_evidence
        def receipt(site, calls, words, joined):
            return f'Receiver grouped transfer: site=0x{site:x} calls={calls} words={words} joined={joined}\n'
        a = receipt(0x134e2a, 5, 25, 4)
        b = receipt(0x134ee0, 3, 15, 2)
        counts = receiver_transfers(a + b + a + b)
        self.assertEqual(counts['134e2a'], dict(calls=10, words=50, joined=8))
        self.assertTrue(shadow_object_evidence(counts, dict(object_returns=12), True))
        self.assertFalse(shadow_object_evidence(counts, dict(object_returns=11), True))
        self.assertFalse(shadow_object_evidence(receiver_transfers(a), dict(object_returns=4), True))
        self.assertFalse(shadow_object_evidence({}, {}, True))
        self.assertTrue(shadow_object_evidence({}, {}, False))
        zero = receiver_transfers(receipt(0x134e2a, 0, 0, 0) + receipt(0x134ee0, 0, 0, 0))
        self.assertFalse(shadow_object_evidence(zero, {}, True))
        for extra in (receipt(0x134ee0, 3, 15, 4), receipt(0x134e2a, 2, 9, 0), receipt(0x135768, 1, 5, 1)):
            with self.assertRaises(ValueError):
                receiver_transfers(a + b + extra)

    def test_frame_acceptance_requires_every_phase_and_an_exact_service(self):
        from validate_local_presentation_world import execution_evidence
        phases = ['command', 'display', 'effects', 'placement', 'update', 'move', 'late']
        fields = ['unit', 'symbol', 'image', 'literal_sites', 'dynamic_forwarders', 'entries', 'body_entries',
                  'literal_statements', 'returns', 'unwinds', 'returns_without_body', 'unwinds_without_body', 'active']
        pin = '1' * 64
        raw = dict(schema='native-execution-accounting-v1', units=[['sample.cpp', pin, '2'*64, 'tu15']],
                   image_names=['tu15'], row_fields=fields, omitted_records=0, registration_failures=0,
                   active_scopes=0, rows=[[0, 'service', 0, 1, 0, 7, 7, 7, 7, 0, 0, 0, 0],
                                         [0, 'setup', 0, 1, 0, 1, 1, 4, 1, 0, 0, 0, 0]],
                   frame_fields=['row','phase','entries','body_entries','literal_statements'],
                   frame_phases=phases, frame_rows=[[0, i, 1, 1, 1] for i in range(7)])
        path = self.directory / 'measurement.json'
        def measure():
            path.write_text(json.dumps(raw))
            return execution_evidence(path)
        with self.assertRaises(ValueError):
            execution_evidence(path)
        # The console report may be short, but the parity receipt must
        # still identify a rare translated caller after many busier ones.
        many = dict(raw, rows=list(raw['rows']), frame_rows=list(raw['frame_rows']))
        for count in range(2, 50):
            many['frame_rows'].append([len(many['rows']), 4, 1, 1, count])
            many['rows'].append([0, f'caller_{count}', 0, 1, 0, 1, 1, count, 1, 0, 0, 0, 0])
        path.write_text(json.dumps(many))
        brief = analyze(many)['frame_phases']['update']
        full = execution_evidence(path)['phases']['update']
        self.assertEqual(len(brief['top_literal_fallbacks']), 16)
        self.assertEqual(len(full['top_literal_fallbacks']), full['literal_rows'])
        self.assertEqual(full['literal_rows'], 49)
        self.assertEqual(full['top_literal_fallbacks'][-1]['symbol'], 'service')
        self.assertEqual(full['translated_statements'], sum(range(1, 50)))
        self.assertEqual(full['totals'], brief['totals'])
        self.assertFalse(measure()['passed'])
        with mock.patch.dict(NATIVE_SERVICE_OBSERVATIONS, {('sample.cpp','service'):pin}):
            self.assertTrue(measure()['passed'])
            self.assertEqual(measure()['outside_phases'], 4)
            raw['frame_rows'].append([1, 3, 1, 1, 4])
            self.assertEqual(measure()['phases']['placement']['translated_statements'], 4)
            self.assertFalse(measure()['passed'])
            raw['frame_rows'].pop()
            raw['frame_rows'].pop()
            self.assertFalse(measure()['passed'])
            raw['frame_phases'].pop()
            with self.assertRaises(ValueError):
                measure()

    def test_deferred_feedback_distinguishes_a_legacy_reference(self):
        import validate_local_presentation_world as replay
        case = replay.CASES['endpoint-last']
        nodes = dict(samples=case.displays, pending=146, completed=71, bytes=71*32, order=123)
        bsp = dict(samples=case.displays+1, missing=0, busy=0, ahead=1, next=0, order=456)
        common = dict(checks={}, script_sha256='script', gpu='device', endpoint='end', banks={},
                      completed_body_fields={}, visibility={}, model_units={}, cluster_visits=bsp)
        actual = dict(common, deferred_reported=True, deferred_nodes=nodes, world={'deferred_nodes':71})
        def compare(reference, counters, reported):
            control = dict(common, deferred_nodes=counters, deferred_reported=reported)
            captures = [(run, [], [], b'frame') for run in (control, actual)]
            with mock.patch.object(replay, 'run_case', side_effect=captures), \
                    mock.patch.object(replay, 'visibility_evidence', return_value={}):
                return replay.compare('current', reference, None, case, self.directory, None,
                                      require_independent=True)
        legacy = compare('older', {}, False)
        self.assertTrue(legacy['passed'])
        self.assertIn('candidate only', legacy['deferred_comparison'])
        self.assertNotIn('deferred_node_order', legacy['matches'])
        self.assertFalse(compare('current', {}, False)['passed'])
        self.assertFalse(compare('other', {}, True)['passed'])
        self.assertFalse(compare('other', dict(nodes, order=124), True)['passed'])
        paired = compare('current', nodes, True)
        self.assertEqual(paired['deferred_comparison'], 'paired')
        self.assertTrue(paired['passed'] and paired['matches']['cluster_visit_order']
                        and paired['matches']['deferred_node_order'])

    def test_deferred_feedback_requires_complete_endpoint_snapshots(self):
        from validate_local_presentation_world import CASES, deferred_node_evidence
        endpoints = {name: case.displays for name, case in CASES.items() if case.verify_deferred}
        self.assertEqual(endpoints, {'endpoint': 280, 'endpoint-middle': 281, 'endpoint-last': 282})
        for displays in endpoints.values():
            row = dict(samples=displays, pending=146, completed=70, bytes=70*64, order=(1 << 64)-1)
            def valid(control, actual, paired=True, completed=70):
                return all(deferred_node_evidence(control, actual, displays=displays, completed=completed,
                                                  paired=paired).values())
            self.assertTrue(valid(row, row))
            self.assertTrue(valid({}, row, paired=False))
            self.assertFalse(valid({}, row))
            self.assertFalse(valid(row, row, completed=71))
            self.assertFalse(valid(row, row, completed=None))
            for key in row:
                self.assertFalse(valid(row, {k:v for k,v in row.items() if k != key}), key)
                self.assertFalse(valid(dict(row, **{key:row[key]-1}), row), key)
            for key, value in (('samples', displays-1), ('samples', displays+1), ('pending', 69),
                               ('pending', 65536*displays+1), ('completed', 0), ('bytes', 69*32),
                               ('bytes', 70*64+1), ('bytes', 70*256*32+32), ('order', -1),
                               ('order', 1 << 64), ('order', True)):
                bad = dict(row, **{key:value})
                self.assertFalse(valid(bad, bad), key)

    def test_cluster_visits_cover_rollback_and_all_512_cells(self):
        from validate_local_presentation_world import cluster_visit_evidence
        row = dict(samples=2, missing=0, busy=0, ahead=12, next=2, order=42)
        def valid(control, actual, paired=True, dune=True):
            return all(cluster_visit_evidence(control, actual, displays=1, paired=paired,
                                              require_ahead=dune).values())
        self.assertTrue(valid(row, row))
        self.assertTrue(valid({}, row, paired=False))
        self.assertFalse(valid({}, row))
        for k in row:
            self.assertFalse(valid(row, {key:value for key,value in row.items() if key != k}), k)
            self.assertFalse(valid(row, dict(row, **{k: row[k] + 1})), k)
        for key, value in (('samples', 0), ('samples', 1), ('samples', 3),
                           ('missing', 1), ('busy', 1), ('ahead', 1025),
                           ('next', 13), ('order', -1), ('order', 1 << 64)):
            broken = dict(row, **{key:value})
            self.assertFalse(valid(broken, broken), key)
            self.assertFalse(valid(broken, broken, dune=False), key)
        quiet = dict(row, ahead=0, next=0)
        self.assertFalse(valid(quiet, quiet))
        self.assertTrue(valid(quiet, quiet, dune=False))

    def test_visibility_requires_matching_view_coverage_and_queries(self):
        from validate_local_presentation_world import visibility_evidence
        row = dict(queries=4, tested=10, accepted=3, rejected=7, queued=2, order=45,
                   merged=1, node_requests=0, pose_builds=0)
        second = dict(row, queries=11, decisions=11, queue_fields=8, merge_associations=1,
                      merge_primary=0, merge_secondary=1, decision_order=72, streams=[[11, 45, 72]])
        views = dict(main=row, light={}, secondary=second)
        def matches(serial, candidate, paired=True):
            return all(visibility_evidence(serial, candidate, paired=paired).values())
        self.assertTrue(matches(views, views))
        self.assertFalse(matches(views, dict(views, secondary={})))
        for key in second:
            incomplete = {k:v for k,v in second.items() if k != key}
            self.assertFalse(matches(views, dict(views, secondary=incomplete)), key)
            if key != 'streams':
                changed = dict(second, **{key: second[key]+1})
                self.assertFalse(matches(views, dict(views, secondary=changed)), key)
        for key, value in (('queries', 10), ('tested', 11), ('decisions', 10), ('queue_fields', 7),
                           ('merge_associations', 2), ('merge_primary', 2), ('merge_secondary', 2),
                           ('streams', [[11, 45, -1]]), ('streams', [])):
            changed = dict(views, secondary=dict(second, **{key: value}))
            self.assertFalse(matches(changed, changed), key)
        from validate_local_presentation_world import visibility_totals
        lines = ['Render visibility secondary: queries=5 order=20 decision_order=34',
                 'Render visibility secondary: queries=6 order=25 decision_order=38']
        totals = visibility_totals('\n'.join(lines), 'secondary')
        self.assertEqual(totals, visibility_totals('\n'.join(reversed(lines)), 'secondary'))
        control = dict(views, secondary=dict(second, **totals))
        self.assertTrue(matches(control, control))
        # Same sums for every scalar, different ordered streams.
        changed = dict(views, secondary=dict(second, streams=[[5, 20, 35], [6, 25, 37]]))
        self.assertFalse(matches(control, changed))
        self.assertFalse(matches(dict(views, light=row), views))
        self.assertFalse(matches(views, dict(views, light=row)))
        for key in row:
            self.assertFalse(matches(views, dict(views, main={**row, key: row[key]+1})), key)
            self.assertFalse(matches(views, dict(views, main={k:v for k,v in row.items() if k != key})), key)
        empty = dict.fromkeys(views, {})
        self.assertFalse(matches(empty, empty))
        self.assertTrue(matches(empty, views, paired=False))
        self.assertFalse(matches(empty, dict(views, main=dict(row, node_requests=1)), paired=False))

    def test_ordered_visibility_requires_real_membership_and_late_pose_witnesses(self):
        from validate_local_presentation_world import Case, CASES, counters, ordered_visibility_evidence, visibility_coverage
        binary = self.directory / 'proof'
        subprocess.run(['c++', '-std=c++20', '-O2', '-pthread', '-I'+str(ROOT/'include'), '-I'+str(ROOT/'src'),
                        str(ROOT/'tests/render_visibility_proof_tests.cpp'), '-o', str(binary)], check=True)
        fixture = subprocess.run([str(binary)], check=True, text=True, capture_output=True,
                                 env=dict(os.environ, HALO2_RENDER_VISIBILITY_STATS='1'))
        run = {'visibility_' + name: counters(fixture.stdout, f'Local visibility {name}: ')
               for name in ('proof', 'crossing', 'cameras')}
        run['publication'] = dict(sealed_rows=6, sealed_resolved=6, sealed_interpolated=6,
                                  sealed_anchors=0, eager_hierarchies=0)
        run['render_fields'] = dict(display_relocations=2, display_rebuilds=4, display_matrices=34)
        run['visibility'] = dict(main=dict(queries=4, tested=6, rejected=4, merged=0, queued=2),
                                 light=dict(queries=2, tested=2, rejected=0, merged=0, queued=2),
                                 secondary=dict(queries=6, tested=4, rejected=2, merged=2, queued=2))
        case = Case(2, 3)
        def valid(before, after):
            return all(ordered_visibility_evidence(before, after, case).values())
        self.assertTrue(valid(run, run))
        for name in ('visibility_proof', 'visibility_crossing', 'visibility_cameras'):
            for key in run[name]:
                incomplete = dict(run, **{name: {k:v for k,v in run[name].items() if k != key}})
                self.assertFalse(valid(incomplete, incomplete), (name, key))
        # A single matching number of visits is insufficient. The movement,
        # split-camera decision and actual pose order are independently checked.
        for name, key, value in [('proof', 'invalid', 1), ('proof', 'outside_membership', 1),
                                 ('proof', 'walk_requests', 1), ('proof', 'walk_builds', 1),
                                 ('proof', 'late_placement', 1), ('proof', 'unexplained_reject', 1),
                                 ('proof', 'independent', 0), ('proof', 'attached_builds', 1),
                                 ('proof', 'main_merged', 1), ('proof', 'early', 1),
                                 ('crossing', 'old_0', 0x3f800001), ('crossing', 'to', 3),
                                 ('crossing', 'old_secondary_query', 0), ('crossing', 'main_verdict', 3),
                                 ('cameras', 'admit_camera', 0), ('cameras', 'request', 1),
                                 ('cameras', 'build', 2)]:
            field = 'visibility_' + name
            changed = dict(run, **{field: dict(run[field], **{key: value})})
            self.assertFalse(valid(changed, changed), (name, key))
        for key in ('order', 'membership_order', 'main_order', 'light_order', 'secondary_order'):
            changed = dict(run, visibility_proof=dict(run['visibility_proof'], **{key: 42}))
            self.assertFalse(valid(run, changed), key)
        # A small selection need not contain every positive case. A full
        # run without a light rejection cannot claim complete coverage.
        cases = dict.fromkeys(CASES, dict(runs=[run, run]))
        self.assertTrue(visibility_coverage({'one': cases['moving']})['passed'])
        self.assertFalse(visibility_coverage(cases)['passed'])
        run['visibility_proof']['light_rejected'] = 1
        self.assertTrue(visibility_coverage(cases)['passed'])

    def test_rejected_rows_require_independent_draws_after_visibility(self):
        from validate_local_presentation_world import rejected_pose_evidence
        poses = dict(sealed_rows=7, tested_rows=6, rejected_rows=5, rejected_requests=3, rejected_builds=1,
                     prior_requests=0, rejected_eager=0, rejected_anchored=0, rejected_vehicle=3,
                     rejected_vehicle_builds=1, fallback_draws=3, fallback_interpolated=1,
                     all_prior_requests=0, prior_body=0, prior_other=0, prior_models=0, prior_commands=0,
                     prior_shadows=0, prior_forced=0, prior_collector=0, prior_retained=0, prior_vehicle=0,
                     prior_weapon=0, prior_corpse=0, prior_secondary=0)
        self.assertTrue(rejected_pose_evidence(poses))
        for key in poses:
            self.assertFalse(rejected_pose_evidence({k:v for k,v in poses.items() if k != key}), key)
        for key in ('prior_requests', 'rejected_eager', 'rejected_anchored', 'rejected_vehicle',
                    'rejected_vehicle_builds', 'fallback_draws', 'fallback_interpolated'):
            self.assertFalse(rejected_pose_evidence(dict(poses, **{key: poses[key] + 1})), key)
        self.assertFalse(rejected_pose_evidence(dict(poses, rejected_rows=2)))
        split = dict(poses, all_prior_requests=1, prior_body=1)
        self.assertTrue(rejected_pose_evidence(split, 2))
        self.assertFalse(rejected_pose_evidence(split, 1))
        self.assertFalse(rejected_pose_evidence(dict(split, prior_body=0), 2))
        self.assertFalse(rejected_pose_evidence(dict(split, prior_body=-1, all_prior_requests=-1), 2))
        for key in (key for key in poses if key.startswith('prior_')):
            self.assertFalse(rejected_pose_evidence(dict(split, **{key: 2}), 4), key)

    @staticmethod
    def _frame_loop_snapshots():
        phases = ['command', 'display', 'effects', 'placement', 'update', 'move', 'late']
        fields = ['unit', 'symbol', 'image', 'literal_sites', 'dynamic_forwarders', 'entries', 'body_entries',
                  'literal_statements', 'returns', 'unwinds', 'returns_without_body', 'unwinds_without_body', 'active']
        pin = '1' * 64
        def record(symbol, count):
            return [0, symbol, 0, 1, 0, count, count, count * 3, count, 0, 0, 0, 0]
        def snapshot(rows, events):
            return dict(schema='native-execution-accounting-v1', units=[['sample.cpp', pin, '2'*64, 'tu15']],
                        image_names=['tu15'], row_fields=fields, rows=rows, active_scopes=0,
                        frame_fields=['row','phase','entries','body_entries','literal_statements'],
                        frame_phases=phases, frame_rows=events)
        early = snapshot([record('setup', 12), record('clock', 2)], [])
        # Two template instances share a name, and the row order changes.
        events = [[0, i, 1, 1, 3] for i in range(7)]
        late = snapshot([record('clock', 7), record('clock', 3), record('setup', 12)], events)
        final = snapshot(late['rows'] + [record('teardown', 30)], events)
        return record, early, late, final

    def test_dispatch_stack_combines_visits_and_excludes_return_only_sites(self):
        calls = Counter({(10, 20, 0): 4, (15, 21, 1): 2, (35, 40, 0): 1})
        stack = dict(totals=Counter())
        rows = [[10, 20, 0, 3, 2, 3, 5, 11, 1, 7], [15, 21, 1, 2, 0, 0, 4, 0, 2, 0]]
        report = dict(stack_accesses=dict(fields=STACK_FIELDS, rows=rows))
        for _ in range(2):
            observe_stack(report, calls, stack)
        summary = stack_report(calls + calls, stack)['stack_accesses']
        self.assertEqual(summary['fields'], STACK_FIELDS[:3] + ['entries'] + STACK_FIELDS[3:])
        self.assertEqual(summary['rows'], [
            [10, 20, 0, 8, 6, 4, 6, 10, 22, 2, 14],
            [15, 21, 1, 4, 4, 0, 0, 8, 0, 4, 0],
            [35, 40, 0, 2, 0, 0, 0, 0, 0, 0, 0]])
        self.assertEqual(dict(summary['totals']), dict(
            measured=10, reading=4, viewing=6, return_reads=18, near_reads=22,
            return_views=6, near_views=14, unmeasured=4, near_sites=1))
        with self.assertRaisesRegex(ValueError, 'outside'):
            stack_report(Counter({(10, 20, 0): 6}), stack)
        with self.assertRaisesRegex(ValueError, 'More measured'):
            stack_report(calls, stack)

    def test_dispatch_stack_rejects_mixed_measurements_and_malformed_rows(self):
        calls = Counter({(10, 20, 0): 4})
        row = [10, 20, 0, 3, 1, 0, 5, 7, 0, 0]
        present = dict(stack_accesses=dict(fields=STACK_FIELDS, rows=[row]))
        extended = dict(stack_accesses=dict(fields=SCALAR_FIELDS, rows=[row + [3, 2, 4]]))
        extended_counts = dict(totals=Counter())
        observe_stack(extended, calls, extended_counts)
        totals = stack_report(calls, extended_counts)['stack_accesses']['totals']
        self.assertEqual((totals['scalar_sites'], totals['combined_sites'], totals['near_scalars']), (1, 1, 4))
        with self.assertRaisesRegex(ValueError, 'Mixed direct scalar'):
            observe_stack(present, calls, extended_counts)
        for first, last in ((present, {}), ({}, present)):
            stack = dict(totals=Counter())
            observe_stack(first, calls, stack)
            if not first:
                self.assertEqual(stack_report(calls, stack), {})
            with self.assertRaisesRegex(ValueError, 'Mixed stack'):
                observe_stack(last, calls, stack)
        for malformed in ([], {}, dict(fields=STACK_FIELDS[:-1], rows=[]),
                          dict(fields=STACK_FIELDS, rows=[row, row]), dict(fields=STACK_FIELDS, rows=[row[1:]])):
            with self.assertRaises(ValueError):
                observe_stack(dict(stack_accesses=malformed), calls, dict(totals=Counter()))
        for index, value in enumerate((11, 40, 1, 5, 4, 1, -1, 0, True, 1)):
            with self.subTest(index=index), self.assertRaises(ValueError):
                changed = row.copy()
                changed[index] = value
                observe_stack(dict(stack_accesses=dict(fields=STACK_FIELDS, rows=[changed])),
                              calls, dict(totals=Counter()))

    def test_frame_loop_distinguishes_startup_and_gaps_between_jobs(self):
        from validate_local_presentation_world import execution_evidence
        record, early, late, final = self._frame_loop_snapshots()
        pin = early['units'][0][1]
        path = self.directory / 'execution.json'
        path.write_text(json.dumps(final))
        def measure():
            (self.directory/'execution-begin.json').write_text(json.dumps(early))
            (self.directory/'execution-end.json').write_text(json.dumps(late))
            return execution_evidence(path, loop=True)
        with mock.patch.dict(NATIVE_SERVICE_OBSERVATIONS, {('sample.cpp','clock'): pin}):
            with self.assertRaises(ValueError):
                execution_evidence(path, loop=True)
            result = measure()
            self.assertTrue(result['passed'])
            self.assertEqual(result['frame_loop']['totals']['entries'], 8)
            self.assertEqual(result['frame_loop']['unmarked']['literal_statements'], 3)
            self.assertEqual(result['frame_loop']['translated_statements'], 0)
            # Move a real instruction owner into a gap while leaving every
            # marked phase and the entire process total unchanged.
            early['rows'][0] = record('setup', 11)
            result = measure()
            self.assertFalse(result['passed'])
            self.assertTrue(result['lifetime_phases_passed'])
            self.assertFalse(result['frame_loop']['passed'])
            self.assertEqual(result['frame_loop']['translated_statements'], 3)
            self.assertEqual(result['frame_loop']['translated_owners'][0]['symbol'], 'setup')
            early['rows'][0] = record('setup', 13)
            with self.assertRaises(ValueError):
                measure()
            early['rows'][0] = record('setup', 12)
            late['active_scopes'] = 1
            with self.assertRaises(ValueError):
                measure()

    def test_frame_loop_separates_marked_admission_and_shutdown(self):
        from validate_local_presentation_world import execution_evidence
        record, early, late, final = self._frame_loop_snapshots()
        early['frame_rows'] = [[0, 0, 1, 1, 3]]
        late['frame_rows'] = late['frame_rows'] + [[2, 0, 1, 1, 3]]
        final['frame_rows'] = late['frame_rows'] + [[3, 0, 1, 1, 3]]
        path = self.directory / 'execution.json'
        path.write_text(json.dumps(final))
        (self.directory / 'execution-begin.json').write_text(json.dumps(early))
        (self.directory / 'execution-end.json').write_text(json.dumps(late))
        with mock.patch.dict(NATIVE_SERVICE_OBSERVATIONS, {('sample.cpp', 'clock'): early['units'][0][1]}):
            result = execution_evidence(path, loop=True)
            interval = result['frame_loop']
            self.assertFalse(result['passed'])
            self.assertFalse(result['lifetime_phases_passed'])
            self.assertTrue(interval['passed'])
            self.assertEqual(result['phases']['command']['translated_statements'], 6)
            self.assertEqual(interval['phase_totals']['command'],
                             dict(entries=1, body_entries=1, literal_statements=3, translated_statements=0))
            self.assertEqual(interval['marked_outside_loop']['command'],
                             dict(entries=2, body_entries=2, literal_statements=6, translated_statements=6))
            # An unmarked clock call leaves room in aggregate counts, but
            # the setup owner cannot acquire a mark without running again.
            early['frame_rows'] = []
            with self.assertRaisesRegex(ValueError, 'exceeded its owner'):
                frame_loop(early, late, final)
            early['rows'][0] = record('setup', 11)
            measured = frame_loop(early, late, final)
            self.assertEqual(measured['phase_totals']['command']['translated_statements'], 3)
            self.assertEqual(measured['marked_outside_loop']['command']['translated_statements'], 3)
            self.assertEqual(measured['translated_statements'], 3)

    def test_frame_loop_reports_overlapping_owner_categories_without_inventing_body_work(self):
        record, early, late, final = self._frame_loop_snapshots()
        def wrapper(entries):
            return [0, 'wrapper', 1, 0, 2, entries, 0, 0, entries, 0, entries, 0, 0]
        for snapshot in (early, late, final):
            snapshot['image_names'].append('unknown')
        early['rows'].append(wrapper(2))
        for snapshot in (late, final):
            # Two instances of the same wrapper. A second, resolved-image
            # forwarder really executes three literal instructions.
            dynamic = record('forwarder', 1)
            dynamic[4] = 1
            snapshot['rows'].extend([wrapper(4), wrapper(3), dynamic])
        with mock.patch.dict(NATIVE_SERVICE_OBSERVATIONS, {('sample.cpp', 'clock'): early['units'][0][1]}):
            measured = frame_loop(early, late, final)
        owners = measured['owner_boundaries']
        self.assertFalse(measured['native_closure_proved'])
        self.assertEqual(measured['translated_statements'], 3)
        self.assertEqual(owners['entries'], 6)
        self.assertEqual(len(owners['rows']), 2)
        for reason in ('unknown_image', 'no_literal_sites'):
            self.assertEqual(owners['categories'][reason], dict(owners=1, entries=5, literal_statements=0))
        self.assertEqual(owners['categories']['dynamic_forwarders'], dict(owners=2, entries=6, literal_statements=3))
        rows = [dict(zip(owners['fields'], row, strict=True)) for row in owners['rows']]
        wrapper_row = next(row for row in rows if row['symbol'] == 'wrapper')
        self.assertEqual(owners['units'][wrapper_row['unit']][0], 'sample.cpp')
        self.assertEqual(wrapper_row['entries'], 5)
        self.assertEqual(wrapper_row['body_entries'], 0)
        self.assertEqual(wrapper_row['dynamic_forwarders'], 2)
        # Same symbol and count, different classification across snapshots.
        early['rows'][-1][4] = 1
        with self.assertRaisesRegex(ValueError, 'counters decreased'):
            frame_loop(early, late, final)
        early['rows'][-1][4] = 2
        # No activation may span the joined boundary, even if the process
        # counters alone have enough earlier calls for the extra statement.
        early['rows'][0][7] -= 1
        with self.assertRaisesRegex(ValueError, 'Incomplete activation'):
            frame_loop(early, late, final)
        early['rows'][0][7] += 1
        early['units'][0][1] = None
        with self.assertRaisesRegex(ValueError, 'source pin'):
            frame_loop(early, late, final)

    def test_rejects_ambiguous_or_reinstrumented_sites(self):
        source='static void run_100(State &s) {\nif(s.services.instruction){s.services.instruction(0x100u);extra();}\n}\n'
        with self.assertRaises(ValueError):instrument(source,source,'src/fixture_generated.cpp')
        source='static void run_100(State &s) {\ns.services.instruction(0x100u);\n}\n'
        with self.assertRaises(ValueError):instrument(source,source,'src/fixture_generated.cpp')
        transformed,_=instrument(FIXTURE,FIXTURE,'src/fixture_generated.cpp')
        with self.assertRaises(ValueError):instrument(transformed,FIXTURE,'src/fixture_generated.cpp')

    def test_same_line_template_owns_its_original_callback(self):
        name='src/campaign/native_campaign_map_clock_retirement_tu15.hpp'
        source=(ROOT/name).read_text()
        transformed,manifest=instrument(source,source,name,embedded=True)
        self.assertEqual([(row['symbol'],row['state_type'],row['literal_sites'])
                          for row in manifest['functions']], [('drain_empty_sound_clock','State',1)])
        declaration='template<class State,class Push,class Store> void drain_empty_sound_clock'
        self.assertIn(declaration,transformed)
        self.assertIn('s.instruction_literal(0x33b595u);',transformed)

    def test_qualified_template_method_keeps_its_literal_callbacks(self):
        name='src/physics/runtime/native_tu15_frame_map_support_weather.hpp'
        source=(ROOT/name).read_text()
        transformed,manifest=instrument(source,source,name,embedded=True)
        owner=next(row for row in manifest['functions'] if row['symbol']=='Frame<State>::seed_block')
        self.assertEqual(owner['literal_sites'],1)
        self.assertIn('void Frame<State>::seed_block()', transformed)
        self.assertIn('record_literal(halo2_execution_counter_8ef3)', transformed)
        self.assertIn('s.services.instruction(0x5068b);', transformed)
        with self.assertRaisesRegex(ValueError, 'no recognized generated function owner'):
            instrument(source+'\ns.instruction_literal(0x123u);',source+'\ns.instruction_literal(0x123u);',
                       name,embedded=True)

    def test_dsp_service_counts_inside_the_state_publication_guard(self):
        name='src/audio/dsp/native_tu15_sound_dsp_image_load_effects.hpp'
        source=(ROOT/name).read_text()
        transformed,manifest=instrument(source,source,name,embedded=True)
        row=next(row for row in manifest['functions'] if row['symbol']=='deliver_publish_service_site')
        self.assertEqual((row['literal_sites'],row['source_body_semantics']),(1,'native_service_observation_sites'))
        self.assertIn('runtime_image(this->s)',transformed)
        self.assertEqual(source.count('this->s.services.instruction(0x38846eu);'),
                         transformed.count('this->s.services.instruction(0x38846eu);'))
        with self.assertRaisesRegex(ValueError,'Unowned literal service instruction'):
            changed=source+'\n// Hash drift must not exempt the complex guard.\n'
            instrument(changed,changed,name,embedded=True)

    def test_native_only_canonical_unit_can_report_no_direct_sites(self):
        name='src/platform/source_tu15_status_runtime_generated.cpp'
        source=(ROOT/name).read_text()
        transformed,manifest=instrument(source,source,name)
        self.assertEqual(transformed,source)
        self.assertEqual((manifest['function_count'],manifest['literal_sites']),(0,0))
        self.assertFalse(manifest['native_closure_proved'])
        with self.assertRaisesRegex(ValueError,'No generated function definitions'):
            instrument(source+'\n// Unrecognized alias.\n',source,name)

    def test_scoped_reference_getter_keeps_native_and_empty_service_counts(self):
        name='src/runtime/native_tu15_diagnostic_logger_owner.hpp'
        original=(ROOT/name).read_text()
        transformed,manifest=instrument(original,original,name)
        self.assertEqual(manifest['function_count'],1)
        self.assertEqual(manifest['functions'][0]['literal_sites'],2)
        self.assertNotEqual(manifest['functions'][0]['source_body_semantics'],'native_service_observation_sites')
        driver=r'''
#include <iostream>
using namespace halo2;
struct Memory final:SourcePhysicsContactMemory{
 void read(std::uint32_t p,std::span<std::byte> bytes)const override{
  if(p!=0x62000100u||bytes.size()!=4u)throw std::runtime_error("Unexpected getter read");
  std::fill(bytes.begin(),bytes.end(),std::byte{});
 }
 void write(std::uint32_t,std::span<const std::byte>)override{throw std::runtime_error("Unexpected getter store");}
};
int main(int argc,char**){
 Memory memory;SourcePhysicsWorldRuntimeServices services;unsigned callbacks{},pc{};bool trace{};
 constexpr std::array<std::uint32_t,3> sites{0x38846eu,0x21f590u,0x33b595u};
 if(argc>1){services.instruction=[&](auto site){++callbacks;pc=site;};
  services.instruction_cursor={&pc,&trace,nullptr,sites,std::this_thread::get_id(),&services.instruction.target_type(),true,true};}
 services.required_owner=[](auto&,const auto&,auto&,const auto&){throw std::runtime_error("Getter invoked a child");};
 SourcePhysicsWorldRuntimeAbi abi{};abi.gp[1]=0xfffffffcu;abi.gp[4]=0x62000100u;abi.eflags=0x246u;
 abi.floating_point=SourcePhysicsFactoryFloatingPoint{0x37fu,0x1f80u};
 if(!native_diagnostic_logger_owner_detail::run(memory,{0x123u,0x2e16d0u,false},abi,services,{}))return 2;
 if(abi.gp[0]!=4u||abi.gp[4]!=0x62000104u||abi.eflags!=0x246u)return 3;
 std::cout<<abi.gp[0]<<' '<<abi.gp[4]<<' '<<callbacks<<'\n';
}
'''
        binaries={}
        for label,header in (('original',original),('accounted',transformed)):
            source=self.directory/(label+'.cpp');source.write_text(header+'\n'+driver);binary=self.directory/label
            command=['c++','-std=c++20','-O2','-pthread','-I'+str(ROOT/'include'),'-I'+str(ROOT/'src'),str(source)]
            if label=='accounted':command.append(str(ROOT/'src/runtime/native_execution_accounting.cpp'))
            subprocess.run(command+['-o',str(binary)],check=True,capture_output=True);binaries[label]=binary
        outcomes=[]
        for reference in (False,True):
            for present in (False,True):
                report_path=self.directory/('getter-'+str(reference)+'-'+str(present)+'.json')
                env=dict(os.environ,HALO2_NATIVE_EXECUTION_REPORT=str(report_path))
                env.pop('HALO2_REFERENCE_DIAGNOSTIC_LOGGER',None)
                if reference:env['HALO2_REFERENCE_DIAGNOSTIC_LOGGER']='1'
                arguments=['present']if present else[]
                outputs=[subprocess.check_output([str(binaries[label]),*arguments],env=env,text=True)for label in ('original','accounted')]
                self.assertEqual(*outputs)
                raw=json.loads(report_path.read_text());rows=[dict(zip(raw['row_fields'],row))for row in raw['rows']]
                self.assertEqual(len(rows),1);row=rows[0]
                self.assertEqual((row['entries'],row['body_entries'],row['literal_statements'],row['returns_without_body']),
                    (1,int(reference),2 if reference else 0,int(not reference)))
                analyzed=analyze(raw);self.assertEqual(analyzed['native_service_observation_rows'],0)
                self.assertEqual(analyzed['literal_fallback_rows'],int(reference))
                self.assertEqual(int(outputs[0].split()[-1]),2 if reference and present else 0)
                outcomes.append(dict(reference=reference,service_present=present,runtime=raw,analysis=analyzed))
        REPORTS['actual_scoped_reference_getter']=outcomes

    def test_scoped_callback_rejects_extra_statements_else_and_receiver_drift(self):
        body='if(services.instruction)scope.io([&]{services.instruction(0x2e16d0u);});'
        for changed in (body.replace(';});',';extra();});'),body+'else extra();',
                        body.replace('scope.io','scope.other'),body.replace(']{services',']{other.services')):
            source='inline void owner(){'+changed+'}\n'
            with self.assertRaises(ValueError):instrument(source,source,'src/scoped-reference.hpp')

    def test_descriptive_owners_damage_mapper_and_local_state(self):
        source=r'''
void producer(WorldState &s) {
 if(s.services.instruction)s.services.instruction(0x1482a0u);
}
void run_status(WorldState &s) {
 if(s.services.instruction){s.services.instruction(0x80023653u);}
}
void source_run_tu15_power_dpc(Memory &memory,
 const Services &services) {
 WorldState s{memory,observe,services,SourcePhysicsContactImage::TitleUpdate15};
 if(services.instruction)services.instruction(0x2e009du);
}
static void run_200(ObservedDamageState &s) {
 if(s.services.instruction){s.services.instruction(damage_observation_pc(0x200u,0x300u,s));}
}
'''
        output,manifest=instrument(source,source,'src/fixture_generated.cpp')
        self.assertEqual([row['symbol'] for row in manifest['functions']],['producer','run_status','source_run_tu15_power_dpc','200'])
        self.assertEqual(manifest['literal_sites'],4)
        self.assertIn('halo2_execution_counter_8ef3,1u',output)
        with self.assertRaisesRegex(ValueError,'no recognized generated function owner'):
            instrument('auto unsupported=[] {instruction(0x100u);};','', 'src/fixture_generated.cpp')

    def test_nonvoid_owners_unchanged_lambda_captures_and_orphan_refusal(self):
        fixture=r'''
#include <functional>
#include <iostream>
namespace halo2 {enum class SourcePhysicsContactImage {MapPack11,TitleUpdate15};}
struct State {halo2::SourcePhysicsContactImage image=halo2::SourcePhysicsContactImage::TitleUpdate15;};
unsigned visits{};std::function<void()> deferred;
void instruction(unsigned){++visits;}
static void child(State &s,const std::function<void()>& callback) {
 instruction(0x200u);callback();
}
template<class T> T passthrough(T value){return value;}
[[gnu::noinline]] static unsigned parent(State &s) {
 const auto callback=[] {instruction(0x100u);};
 child(s,callback);deferred=callback;return passthrough(visits);
}
int main(){State s;std::cout<<parent(s)<<' ';
// SNAPSHOT
deferred();std::cout<<visits<<'\n';}
'''
        transformed,manifest=instrument(fixture,fixture,'src/ordinary.cpp')
        self.assertEqual(manifest['function_count'],2)
        self.assertIn('const auto callback=[]',transformed)
        outputs=[]
        for name,text in (('original',fixture),('accounted',transformed)):
            valid=self.directory/'valid.json'
            if name=='accounted':text=text.replace('// SNAPSHOT','::halo2::execution_accounting::write_report("'+str(valid)+'");')
            source=self.directory/(name+'.cpp');source.write_text(text);binary=self.directory/name
            command=['c++','-std=c++20','-O2','-I'+str(ROOT/'include'),str(source)]
            if name=='accounted':command.append(str(ROOT/'src/runtime/native_execution_accounting.cpp'))
            subprocess.run(command+['-o',str(binary)],check=True,capture_output=True)
            outputs.append(subprocess.check_output([str(binary)],env=dict(os.environ,HALO2_NATIVE_EXECUTION_REPORT=str(self.directory/'orphan.json')),text=True))
        self.assertEqual(outputs[0],outputs[1]);self.assertEqual(outputs[0],'2 3\n')
        valid=json.loads((self.directory/'valid.json').read_text());self.assertEqual(analyze(valid)['totals']['body_entries'],2)
        orphan=json.loads((self.directory/'orphan.json').read_text());self.assertEqual(orphan['orphan_literal_events'],1)
        with self.assertRaisesRegex(ValueError,'no live owning activation'):analyze(orphan)
        REPORTS['nonvoid_lambda_and_orphan']=dict(valid=valid,orphan=orphan,captures_preserved=True)

    def test_embedded_header_identity_and_namespace_compile(self):
        (self.directory/'src').mkdir();header=self.directory/'src/body.hpp'
        header.write_text('#pragma once\ninline unsigned helper(State &s){s.instruction(0x100u);return 1;}\n')
        source='''#include <iostream>
struct State {unsigned visits{};void instruction(unsigned){++visits;}};
namespace nested {
#include "body.hpp"
}
static unsigned owner(State &s){s.instruction(0x200u);return nested::helper(s);}
int main(){State s;std::cout<<owner(s)<<' '<<s.visits<<'\\n';}
'''
        generated,receipt,dependencies=instrument_translation(source,source,'src/ordinary.cpp',self.directory)
        self.assertEqual(len(receipt['embedded_units']),1)
        self.assertEqual(receipt['embedded_units'][0]['canonical_source'],'src/body.hpp')
        self.assertIn(header,dependencies);self.assertIn('HALO2_ACCOUNTED_HEADER_BEGIN',generated)
        path=self.directory/'alias.cpp';path.write_text(generated);binary=self.directory/'headers'
        subprocess.run(['c++','-std=c++20','-O2','-I'+str(ROOT/'include'),str(path),str(ROOT/'src/runtime/native_execution_accounting.cpp'),'-o',str(binary)],check=True,capture_output=True)
        report=self.directory/'headers.json'
        self.assertEqual(subprocess.check_output([str(binary)],env=dict(os.environ,HALO2_NATIVE_EXECUTION_REPORT=str(report)),text=True),'1 2\n')
        raw=json.loads(report.read_text());self.assertEqual({unit[0]for unit in raw['units']},{'src/ordinary.cpp','src/body.hpp'})
        self.assertEqual(analyze(raw)['totals']['literal_statements'],2)

    def test_real_numeric_leaf_preserves_live_x87_and_complete_simd_abi(self):
        original=(ROOT/'src/rendering/models/source_model_render_tu15_generated.cpp').read_text()
        from generated_routine_ownership import function_bodies
        body=next(body for match,body in function_bodies(original) if match[1]=='145d50')
        harness=r'''
#include "physics/runtime/physics_world_runtime_internal.hpp"
#include "rendering/models/native_tu15_prt_matrix_vector.hpp"
#include <iostream>
#include <iomanip>
using namespace halo2;using namespace halo2::physics_world_runtime_detail;
struct Bank:SourcePhysicsContactMemory {
 std::array<std::byte,65536> bytes{};
 void read(std::uint32_t at,std::span<std::byte> out)const override{std::copy_n(bytes.begin()+at,out.size(),out.begin());}
 void write(std::uint32_t at,std::span<const std::byte> in)override{std::copy(in.begin(),in.end(),bytes.begin()+at);}
 void put(std::uint32_t at,std::uint32_t word){for(unsigned n=0;n<4;++n)bytes.at(at+n)=std::byte(word>>(n*8));}
};
std::uint32_t selected(std::uint32_t value,SourcePhysicsContactImage){return value;}
// BODY
int main(){
 const long double extended=0x1.000000000000001p+0L;
 for(unsigned depth: {0u,1u,4u})for(unsigned precision: {0u,0x200u,0x300u})for(unsigned rounding: {0u,0x400u,0x800u,0xc00u}) {
  Bank bank;SourcePhysicsWorldRuntimeServices services;SourcePhysicsContactRecordObserver observe;
  WorldState s{bank,observe,services,SourcePhysicsContactImage::TitleUpdate15};
  SourcePhysicsWorldRuntimeAbi abi{};abi.eflags=0xad7;abi.gp={0x4000,0xabc,0xdef,5,0xf000,0x111,0x222,0x333};
  for(unsigned n=0;n<8;++n)for(unsigned k=0;k<4;++k)abi.xmm[n][k]=0x3f000001u+n*0x100+k;
  bank.put(0xf004,0x1000);bank.put(0xf008,0x3000);
  for(unsigned n=0;n<25;++n)bank.put(0x1000+n*4,0x3f000001u+n*0x1234);
  for(unsigned n=0;n<5;++n)bank.put(0x3000+n*4,0x3e000003u+n*0x12345);
  s.load(abi);
  const unsigned short cw=static_cast<unsigned short>(0x3fu|precision|rounding);
  asm volatile("fninit\n\tfldcw %0"::"m"(cw):"memory");
  // Seed nonzero condition codes as well as a nondefault control word.
  asm volatile("fld1\n\tfldz\n\tfcompp":::"st");
  for(unsigned n=0;n<depth;++n)asm volatile("fldt %0"::"m"(extended):"st");
  _mm_setcsr(0x1f81u|((rounding>>10u)<<13u));
  alignas(16) std::array<unsigned char,512> before{},after{};
  asm volatile("fxsave %0":"=m"(before)::"memory");
  run_145d50(s);
  asm volatile("fxsave %0":"=m"(after)::"memory");
  // The numeric kernel uses SSE; the live host x87 stack/CW/status must survive.
  for(unsigned n: {0u,1u,2u,3u,4u})if(before[n]!=after[n])return 21;
  for(unsigned lane=0;lane<depth;++lane)for(unsigned n=0;n<10;++n)
   if(before[32+lane*16+n]!=after[32+lane*16+n])return 22;
  asm volatile("fninit":::"memory");
  const auto saved=s.save();
  auto hex=[&](const auto& object){const auto* p=reinterpret_cast<const unsigned char*>(&object);
   for(unsigned n=0;n<sizeof(object);++n)std::cout<<std::hex<<std::setw(2)<<std::setfill('0')<<unsigned(p[n]);};
  hex(saved.gp);hex(saved.eflags);hex(saved.xmm);
  hex(saved.x87_status);hex(bank.bytes);
  for(unsigned n: {0u,1u,2u,3u,4u,24u,25u,26u,27u})hex(after[n]);
  std::cout<<'\n';
 }
}
'''.replace('// BODY',body)
        counted,_=instrument(harness,harness,'src/rendering/models/source_model_render_tu15_generated.cpp')
        outputs=[]
        for name,source_text in (('numeric-original',harness),('numeric-accounted',counted)):
            source=self.directory/(name+'.cpp');source.write_text(source_text);binary=self.directory/name
            command=['c++','-std=c++20','-O2','-fno-fast-math','-ffp-contract=off','-I'+str(ROOT/'include'),'-I'+str(ROOT/'src'),str(source)]
            if name=='numeric-accounted':command.append(str(ROOT/'src/runtime/native_execution_accounting.cpp'))
            compiled=subprocess.run(command+['-o',str(binary)],capture_output=True,text=True)
            self.assertEqual(compiled.returncode,0,compiled.stderr)
            for reference in (False,True):
                report=self.directory/(name+str(reference)+'.json')
                env=dict(os.environ,HALO2_NATIVE_EXECUTION_REPORT=str(report));env.pop('HALO2_REFERENCE_MODEL_PRT_HELPERS',None)
                if reference:env['HALO2_REFERENCE_MODEL_PRT_HELPERS']='1'
                outputs.append(subprocess.check_output([str(binary)],env=env))
                if name=='numeric-accounted':
                    result=analyze(json.loads(report.read_text()))
                    REPORTS['numeric-reference' if reference else 'numeric-native']=dict(
                        runtime=json.loads(report.read_text()),analysis=result,
                        caller_fp_setups=36,output_sha256=hashlib.sha256(outputs[-1]).hexdigest())
                    self.assertEqual(result['totals']['entries'],36)
                    self.assertEqual(result['totals']['body_entries'],36 if reference else 0)
        self.assertEqual(outputs[0],outputs[2]);self.assertEqual(outputs[1],outputs[3])

    def test_registration_failure_cannot_replace_source_exception(self):
        fixture=r'''
#include <cstdlib>
#include <new>
#include <cstdio>
#include <cerrno>
bool fail_allocation{};
void* operator new(std::size_t size){if(fail_allocation)throw std::bad_alloc();if(auto* p=std::malloc(size))return p;throw std::bad_alloc();}
void operator delete(void* p)noexcept{std::free(p);}
void operator delete(void* p,std::size_t)noexcept{std::free(p);}
struct State {struct {void(*instruction)(unsigned);}services;};
static int original_exception;
static void run_100(State &s) {
 if(s.services.instruction)s.services.instruction(0x100u);
 throw &original_exception;
}
static void run_200(State &s) {
 if(s.services.instruction)s.services.instruction(0x200u);
}
int main(){State s{};errno=EDOM;fail_allocation=true;
 try{run_100(s);return 20;}catch(int* p){if(p!=&original_exception)return 21;}
 catch(...){return 22;}
 fail_allocation=false;if(errno!=EDOM)return 23;run_200(s);return 0;
}
'''
        counted,_=instrument(fixture,fixture,'src/failure_generated.cpp')
        source=self.directory/'failure.cpp';source.write_text(counted);binary=self.directory/'failure'
        subprocess.run(['c++','-std=c++20','-O2','-I'+str(ROOT/'include'),str(source),
            str(ROOT/'src/runtime/native_execution_accounting.cpp'),'-o',str(binary)],check=True,capture_output=True)
        report=self.directory/'registration-failure.json'
        subprocess.run([str(binary)],check=True,env=dict(os.environ,HALO2_NATIVE_EXECUTION_REPORT=str(report)))
        data=json.loads(report.read_text());self.assertEqual(data['registration_failures'],1)
        REPORTS['registration_failure']=dict(runtime=data,reader_rejected=True,source_exception_identity_preserved=True)
        with self.assertRaisesRegex(ValueError,'registration failed'):analyze(data)

    def test_real_post_binding_bsp_admission_with_callbacks_disabled(self):
        original=(ROOT/'src/physics/physics_live_support_tu15_generated.cpp').read_text()
        prepared,leaves=install_point_leaf(original,original,LIVE,literal=False)
        self.assertEqual(set(leaves),{'14cdb0'})
        self.assertFalse(leaves['14cdb0']['reference_body_retained'])
        body_pattern=r'static void run_14cdb0\(WorldState &s\) \{.*?\n\}'
        harness=r'''
#include "physics/runtime/physics_world_runtime_internal.hpp"
#include <iostream>
using namespace halo2;using namespace halo2::physics_world_runtime_detail;
struct Bank:SourcePhysicsContactMemory {
 std::vector<std::byte> bytes=std::vector<std::byte>(65536);
 void read(std::uint32_t at,std::span<std::byte> out)const override{std::copy_n(bytes.begin()+at,out.size(),out.begin());}
 void write(std::uint32_t at,std::span<const std::byte> in)override{std::copy(in.begin(),in.end(),bytes.begin()+at);}
 void put(std::uint32_t at,std::uint32_t word,unsigned width=4){for(unsigned n=0;n<width;++n)bytes.at(at+n)=std::byte(word>>(n*8));}
};
std::uint32_t sign_extend(std::uint32_t value,unsigned width){unsigned shift=32-width*8;return std::uint32_t(std::int32_t(value<<shift)>>shift);}
// BODY
int main(){Bank bank;bank.put(0x1004,0x2000);bank.put(0x100c,0x4000);
 bank.put(0x2000,0,2);bank.put(0x2002,0x800005,3);bank.put(0x2005,0x800005,3);
 SourcePhysicsWorldRuntimeServices services;SourcePhysicsContactRecordObserver observer;
 WorldState state{bank,observer,services,SourcePhysicsContactImage::TitleUpdate15};
 SourcePhysicsWorldRuntimeAbi abi{};abi.eflags=2;abi.gp[1]=0x1000;abi.gp[2]=0x3000;abi.gp[4]=0xf000;
 state.load(abi);run_14cdb0(state);std::cout<<state.gp[0]<<' '<<state.gp[4]<<'\n';}
'''
        canonical=harness.replace('// BODY',re.search(body_pattern,original,re.S).group())
        admitted=INCLUDE+harness.replace('// BODY',re.search(body_pattern,prepared,re.S).group())
        outputs=[]
        for name,fixture,reference in (('bsp-native',admitted,False),('bsp-reference',canonical,True)):
            counted,_=instrument(fixture,canonical,'src/physics/physics_live_support_tu15_generated.cpp')
            source=self.directory/(name+'.cpp')
            binary=self.directory/name
            source.write_text(counted)
            subprocess.run(['c++','-std=c++20','-O2','-I'+str(ROOT/'include'),'-I'+str(ROOT/'src'),
                str(source),str(ROOT/'src/runtime/native_execution_accounting.cpp'),'-o',str(binary)],check=True,capture_output=True)
            report=self.directory/(name+'.json')
            env=dict(os.environ,HALO2_NATIVE_EXECUTION_REPORT=str(report))
            outputs.append(subprocess.check_output([str(binary)],env=env,text=True))
            data=json.loads(report.read_text());row=dict(zip(data['row_fields'],data['rows'][0]))
            REPORTS[name]=dict(runtime=data,analysis=analyze(data),output=outputs[-1])
            self.assertEqual(row['entries'],1)
            self.assertEqual(row['body_entries'],int(reference))
            self.assertEqual(row['returns_without_body'],int(not reference))
            self.assertEqual(bool(row['literal_statements']),reference)
        self.assertEqual(outputs[0],outputs[1]);self.assertEqual(outputs[0],'5 61444\n')

    def test_cli_requires_owned_separate_alias(self):
        source=self.directory/'fixture_generated.cpp';source.write_text(FIXTURE)
        command=[sys.executable,str(ROOT/'tools/instrument_native_execution.py'),
                 '--source',str(source),'--canonical',str(source),'--root',str(self.directory),
                 '--output',str(source),'--manifest',str(self.directory/'manifest.json')]
        result=subprocess.run(command,capture_output=True,text=True)
        self.assertEqual(result.returncode,2);self.assertEqual(source.read_text(),FIXTURE)


if __name__=='__main__':
    result=unittest.main(exit=False).result
    requested=os.environ.get('HALO2_EXECUTION_ACCOUNTING_TEST_REPORT')
    if requested:
        output=Path(requested)
        report=dict(schema='native-execution-accounting-regression-v1',passed=result.wasSuccessful(),
            tests_run=result.testsRun,source_hashes={str(path.relative_to(ROOT)):hashlib.sha256(path.read_bytes()).hexdigest()
                for path in (Path(__file__),ROOT/'tools/instrument_native_execution.py',
                    ROOT/'tools/generated_routine_ownership.py',ROOT/'tools/native_execution_report.py',
                    ROOT/'include/halo2/native_execution_accounting.hpp',ROOT/'src/runtime/native_execution_accounting.cpp')},
            cases=REPORTS,large_artifacts_retained=[],engine_execution_proved=False)
        encoded=json.dumps(report,indent=2,sort_keys=True)+'\n'
        if len(encoded.encode())>1_048_576:raise ValueError('Regression report exceeds bounded retention size')
        output.parent.mkdir(parents=True,exist_ok=True);output.write_text(encoded)
    raise SystemExit(not result.wasSuccessful())
