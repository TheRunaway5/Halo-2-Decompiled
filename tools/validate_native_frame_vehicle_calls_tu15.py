#!/usr/bin/env python3
"""Compare the two F2340 suspension sites and its animation request against TU1.5."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import random
import re
import struct
import subprocess
import tempfile

import native_animation_request_replacements as animation
import native_frame_misc_replacements as misc
import native_vehicle_controller_replacements as vehicle
from validate_native_animation_request_tu15 import fixture_reference
from validate_native_node_rebuild_transfer_tu15 import PIN, Xbe, physical_original, sha
from validate_native_collection_polygon_tu15 import ROOT, STORAGE

RUNTIME = ROOT / 'src/physics/runtime'
VEHICLES = ROOT / 'src/physics/vehicles'
TEST = ROOT / 'tests/native_tu15_frame_vehicle_calls_tests.cpp'
SUPPORT = ROOT / 'src/physics/physics_live_support_tu15_generated.cpp'
PARENT = VEHICLES / 'physics_vehicle_runtime_generated.cpp'
ENTRY = RUNTIME / 'native_tu15_frame_vehicle_calls_entry.hpp'
TOP = 0x62000400
UNIT, SYSTEM, SLOTS, DEFINITION, TAGS = 0x10001000, 0x10002000, 0x10002100, 0x10002800, 0x10002c00
REGIONS = ((0x46a000, 4096), (0x474000, 4096), (0x4ec000, 4096), (0x4f0000, 4096), (0x56e000, 4096),
           (0x10001000, 0x3000), (0x62000000, 0x2000))
SITES = ((0xf164a, 0xf164d, 0xf1652), (0xf1730, 0xf1733, 0xf1738), (0xf1c97, 0xf1c9b, 0xf1ca0))


def extract(work):
    support, parent = SUPPORT.read_text(), PARENT.read_text()
    if sha(SUPPORT) != animation.VEHICLE_UNIT or not misc.admitted(support, 'f8bd0'):
        raise ValueError('LiveSupport changed')
    view = animation.BODY.search(support)[0]
    if animation.digest(view) != animation.CANONICAL:
        raise ValueError('113D30 changed')
    owner = vehicle.body(parent, 'f1420')[0]
    if animation.digest(owner) != vehicle.ENTRIES['f1420'][0] or animation.digest(vehicle.routes(parent)) != vehicle.ROUTES:
        raise ValueError('F2340 or the vehicle remap changed')
    front, back = ENTRY.read_text().split('void operator()(live::LiveState &s, Word target) const')
    def children(code):
        return sorted(re.findall(r'case 0x([0-9a-f]+)u: return live::run_\1\(s\);', code))
    direct = {f'{t:x}' for _, _, t, routed in animation.routes(view) if not routed}
    dispatched = {f'{t:x}' for _, _, t, routed in animation.routes(view) if routed}
    if (children(front) != sorted(direct) or direct & dispatched or
        'default: return live::dispatch(s,target,site,false);' not in front or
        children(back) != sorted(misc.OWNERS['f8bd0']['direct'])):
        raise ValueError('Wrong LiveSupport children')
    suspension = misc.body(support, 'f8bd0')[0]
    def intercept(match):
        return match[1] + f'fixture_child(s,0x{match[3]}u,0x{match[2]}u);'
    suspension, n = re.subn(r'(s\.push\(0x([0-9a-f]+)u,0x[0-9a-f]+u\);)run_([0-9a-f]+)\(s\);', intercept, suspension)
    if n != 8 or suspension.count('dispatch(s,target,0xf90e7u,false);') != 1:
        raise ValueError('F8BD0 child sites changed')
    suspension = suspension.replace('dispatch(s,target,0xf90e7u,false);', 'fixture_child(s,target,0xf90e7u);')
    selector = re.search(r'^std::uint32_t selected\(.*$', parent, re.M)[0]
    lines = [selector, misc.body(support,'1e15d0')[0], misc.body(support,'115ff0')[0],
             misc.body(support,'1e5160')[0],
             fixture_reference(view), suspension]
    for start, site, end in SITES:
        a = owner.index(f'if(s.services.instruction){{s.services.instruction(0x{start:x}u);')
        b = owner.index(f'if(s.services.instruction){{s.services.instruction(0x{end:x}u);', a)
        lines.append(f'void site_{site:x}(VehicleState &s) {{\n' + owner[a:b] + '}')
    (work/'vehicle_calls.inc').write_text('\n'.join(lines))
    return dict(animation_direct=children(front), animation_dispatched=sorted(dispatched),
                suspension_direct=children(back))


def cases(image):
    rng = random.Random(0xf2340)
    for index in range(96):
        row, op = divmod(index, 3)
        start, site, end = SITES[op]
        pages = {p:bytearray(size) for p,size in REGIONS}
        pages[0x62000000][:] = rng.randbytes(0x2000)
        pages[0x46a000][:] = image.read(0x46a000,4096)
        def put(at, value, size=4):
            p = next(p for p,b in pages.items() if p <= at < p+len(b))
            struct.pack_into({1:'<B',2:'<H',4:'<I'}[size],pages[p],at-p,value)
        handle = 0x10240001
        put(TOP+0x1994, 0x10dd5d)
        put(TOP+0x20, 0x07000101)
        put(TOP+0x24, 0x07000101)
        put(TOP+0x28, rng.getrandbits(16))
        put(0x4ecbd0, SYSTEM)
        put(SYSTEM+0x44, SLOTS)
        put(SLOTS+0x14, UNIT)
        put(SLOTS+0x20, UNIT)
        put(0x4f0414, TAGS)
        put(TAGS+8, DEFINITION)
        put(UNIT, 0x10000)
        put(UNIT+0x14, 0xffffffff if row & 1 else 0x10240002)
        put(UNIT+0x12a, 0x400, 2)
        put(UNIT+0x33e, 0x700, 2)
        put(UNIT+0x346, 0x400, 2)
        put(UNIT+0x349, rng.getrandbits(8), 1)
        put(UNIT+0x112, 0x500, 2)
        put(UNIT+0x10e, 0x530, 2)
        put(UNIT+0x110, 32, 2)
        for i in range(4):
            put(UNIT+0x218+i*4, 0xffffffff if i&1 else handle)
        channel, pose = UNIT+0x400, UNIT+0x700
        put(channel, 2)
        put(channel+6, 3, 2)
        put(channel+0x11, 2, 1)
        put(channel+0x12, 1, 2)
        put(channel+0x16, 7, 2)
        put(channel+0x68, 6)
        put(channel+0x70, 0x07000101)
        put(channel+0x74, 1)
        put(channel+0x78, 2)
        put(channel+0x7c, (0x0a00001d,0x0800001c,0x0700005c,0x090006b2)[row%4])
        for off in (0x20,0x40,0x9c,0xbc,0xdc):
            address = (channel if off < 0x90 else pose)+off
            put(address,off)
            put(address+6,1,2)
            put(address+8,1)
            put(address+0x12,1,2)
            put(address+0x16,2,2)
        put(channel+0x36, 0, 2)
        put(pose+0x2c, 0xffffffff)
        # 115FF0 visits all five 1E15D0 timer records. Exercise active,
        # inactive and elapsed records before the activity is resolved.
        for i in range(5):
            put(pose+0x80+4*i, (row+i)%4 | (i<<8) | (((row+i)%4)<<24))
        put(DEFINITION+0x254, 2, 2)
        put(DEFINITION+0xbc, 2)
        put(DEFINITION+0x1cc, 0x10003800)
        put(0x1000383e, 0xffff, 2)
        put(0x10003414, 4, 2)
        put(0x474d04, 0x10003c00)
        put(0x56e1dc, handle)
        enabled = op != 2 and (row & 1)
        point = enabled and (row & 2)
        put(DEFINITION+0x2ac, 0 if enabled else 1, 1)
        put(DEFINITION+0x288, 0xffffffff)
        # The -1 short at +6 selects the 1E5160 branch skipping 1E5C80.
        put(TAGS+6*16+8, 0x10003000)
        put(0x1000303c, int(bool(point)))
        put(0x10003040, 0x10003900)
        put(0x10003904, 0xffffffff)
        put(0x10003908, 0x090006b2)
        put(UNIT+0x398, 0xff if row&4 else 0x80, 1)
        gp = [rng.getrandbits(32) for _ in range(8)]
        gp[4], gp[5] = TOP, handle
        if op == 2:
            gp[1] = TOP+0x20
        if op==2:
            stop = 0x1115d0 if row & 1 else 0x115ff0
        else:
            stop = 0xbad60 if point else end+0xf20
        yield dict(id=index, name=f'vehicle-{index}', op=op, caller=site, entry=start+0xf20,
                   stop_before_entries=[stop], max_steps=320, gp=gp, eflags=0x202|(rng.getrandbits(32)&0x8d5),
                   xmm=[[rng.getrandbits(32) for _ in range(4)] for _ in gp], live_x87=[], matrix=0, source=0,
                   before_fp=[(0x7f,0x27f,0x37f)[row%3]|((row%4)<<10),index&63,
                              0x1f80|((row%4)<<13)|(index&63)|(0x8040 if row&4 else 0)],
                   banks=[dict(address=p,before=b.hex()) for p,b in pages.items()])


def physical(xbe, work):
    image = Xbe(xbe)
    rows = list(cases(image))
    result, proof = physical_original(image, rows, work, entries=(0xf2340,0xf8bd0,0x113d30,0x115ff0,0x1e15d0,0x1e5160),
                                      regions=REGIONS, capture_boundary_x87=True)
    stores = 0
    for row, end in zip(rows,result['cases'],strict=True):
        if (not end['completed'] or end['id']!=row['id'] or
            end['stopped_at']!=row['stop_before_entries'][0] or end['boundary_x87']):
            raise ValueError('Wrong controller boundary')
        row.update(final_gp=end['boundary_gp'],final_xmm=end['boundary_xmm'],final_fp=end['after_fp'],
                   final_eflags=end['boundary_eflags'],
                   writes=[[w[k] for k in ('instruction','address','before','written')] for w in end['writes']])
        stores += len(row['writes'])
    proof.update(ordered_stores=stores,cases_sha256=hashlib.sha256(json.dumps(rows,sort_keys=True).encode()).hexdigest(),
                 boundary_cases={hex(pc):sum(row['stop_before_entries']==[pc] for row in rows)
                                 for pc in sorted({row['stop_before_entries'][0] for row in rows})})
    return rows,proof


def mutations():
    support, parent = SUPPORT.read_text(), PARENT.read_text()
    if not animation.vehicle_marker(support) or 'f1420' not in vehicle.install(parent,parent)[1]:
        raise ValueError('Controller was not enabled')
    rejected = []
    for before,after in [('0xf8bd6u','0xf8bd7u'), ('0x113db2u','0x113db3u'),
                         ('case 0xf8bd0u:run_f8bd0','case 0xf8bd0u:run_f8bd1'),
                         ('case 0x113d30u:run_113d30','case 0x113d30u:run_113d31')]:
        changed = support.replace(before, after)
        if changed == support or animation.vehicle_marker(changed):
            raise ValueError('Unpinned child or route ' + before)
        rejected.append(before)
    for before in ('0xf164du','0xf1733u','0xf1c9bu','return 0x113d30u;', 'return 0xf8bd0u;'):
        changed = parent.replace(before,before+' ')
        if changed == parent or vehicle.install(changed,changed)[1]:
            raise ValueError('Unpinned caller ' + before)
        rejected.append(before)
    return rejected


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report', type=Path, required=True)
    parser.add_argument('--xbe', type=Path, required=True)
    parser.add_argument('--compiler', default='c++')
    parser.add_argument('--sanitizers', action='store_true')
    args = parser.parse_args()
    if sha(args.xbe) != PIN:
        raise ValueError('Expected the original English TU1.5 executable')
    files = [Path(__file__), TEST, TEST.with_name('native_tu15_motion_transfer_common.hpp'), SUPPORT, PARENT,
             ROOT / 'src/runtime/source_runtime_write_protection.inc', ROOT / 'tools/validate_native_tu15_prt_helpers.py',
             ROOT / 'tools/validate_native_animation_request_tu15.py', ROOT / 'src'/animation.HEADER,
             Path(vehicle.__file__), Path(misc.__file__), Path(animation.__file__), *STORAGE,
             RUNTIME/'physics_instruction_remap_tu15.hpp', VEHICLES/'native_tu15_frame_steering_power.hpp',
             VEHICLES/'native_tu15_vehicle_controller.hpp', VEHICLES/'native_tu15_vehicle_registers.hpp']
    files.extend(RUNTIME / ('native_tu15_' + name + '.hpp') for name in (
        'vehicle_suspension_update', 'vehicle_suspension_update_systems', 'frame_inputs', 'frame_steering_power_scope',
        'frame_tick', 'frame_live_state', 'frame_vehicle_calls', 'frame_vehicle_calls_kernel',
        'frame_vehicle_calls_entry', 'object_tick', 'required_owner_policy'))
    def hashes():
        return {str(p.relative_to(ROOT)): sha(p) for p in files}
    with tempfile.TemporaryDirectory(dir=os.environ['HALO2_TEST_SCRATCH']) as tmp:
        work = Path(tmp)
        report = dict(source_sha256=hashes(), scratch=tmp, xbe_sha256=PIN, sanitizers=args.sanitizers,
                      retained_large_artifacts=[], modes={})
        report['children'] = extract(work)
        report['rejected_mutations'] = mutations()
        rows, report['physical'] = physical(args.xbe, work)
        binary, fixture = work / 'check', work / 'cases.json'
        fixture.write_text(json.dumps(rows))
        command = [args.compiler, '-std=c++20', '-DHALO2_NATIVE_FRAME_TICK=1', '-DNDEBUG',
                   '-O1' if args.sanitizers else '-O3', '-fno-fast-math', '-frounding-math', '-ffp-contract=off',
                   '-ffunction-sections', '-fdata-sections', '-Wl,--gc-sections', '-pthread', '-Wno-ignored-attributes',
                   '-I' + str(ROOT / 'include'), '-I' + str(ROOT / 'src'), '-I' + tmp, str(TEST),
                   *map(str, STORAGE), '-o', str(binary)]
        if args.sanitizers:
            command.extend(('-fsanitize=address,undefined', '-fno-sanitize-recover=all',
                            '-fno-omit-frame-pointer', '-fno-pie', '-no-pie'))
        report['command'] = command
        subprocess.run(command, check=True, timeout=480)
        clean = {k: v for k, v in os.environ.items() if not k.startswith('HALO2_')}
        controls = {
            '': 'direct',
            'REFERENCE_FRAME_VEHICLE_CALLS': 'off',
            'REFERENCE_FRAME_STEERING_POWER': 'off',
            'REFERENCE_NATIVE_FRAME_TICK': 'off',
            'REFERENCE_PHANTOM_REMAP': 'off',
            'REFERENCE_VEHICLE_CONTROLLER': 'off',
            'CENSUS_NATIVE_BRIDGES': 'off',
            'REFERENCE_ANIMATION_REQUEST': 'suspension',
            'REFERENCE_VEHICLE_SUSPENSION_UPDATE': 'animation',
            'VERIFY_VEHICLE_SUSPENSION_UPDATE': 'animation',
        }
        for switch,mode in controls.items():
            env = {**clean, 'HALO2_NATIVE_FRAME_TICK_STATS': '1'}
            if switch:
                env['HALO2_' + switch] = '1'
            run = subprocess.run([binary, fixture, mode], timeout=180, capture_output=True, text=True, env=env)
            if run.returncode:
                raise ValueError(f'{switch or "direct"}: {run.stderr[-2000:]}')
            report['modes'][switch or 'direct'] = json.loads(run.stdout)
        if hashes() != report['source_sha256']:
            raise ValueError('Vehicle inputs changed during comparison')
        print(report['modes']['direct'])
    report['passed'] = True
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(report, indent=2) + '\n')


if __name__ == '__main__':
    main()
