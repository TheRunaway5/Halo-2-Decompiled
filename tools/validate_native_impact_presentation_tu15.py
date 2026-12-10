#!/usr/bin/env python3
"""Replay original stock contact presentation and compare installed query leaves."""

import argparse
from collections import Counter
import json
import os
from pathlib import Path
import struct
import subprocess
import sys

from unicorn import x86_const as uc

from native_impact_presentation_replacements import install
from native_model_marker_lookup_replacements import function
from validate_native_projectile_response_selector_tu15 import (
    CANDIDATE, CPP, GP, INITIAL_GP, INITIAL_XMM, NEW_DEFAULT, NEW_PIN, POOL, ROW, STACK, XMM,
    Xbe, create_hardware_probe, original_case, sha,
)


OWNER = 'src/physics/vehicles/physics_vehicle_environment_state_tu15_generated.cpp'
BINDER = 'tools/native_surface_reference_11e850_replacements.py'
INSTALLER = 'tools/native_impact_presentation_replacements.py'
QUERIES = 'src/physics/vehicles/native_tu15_impact_presentation_queries.hpp'
SELECTION = 'src/physics/vehicles/native_tu15_impact_presentation_selection.hpp'
MATERIAL = 'src/physics/vehicles/native_tu15_impact_effect_material.hpp'
FRAME = STACK + 0x800
CAMERA = 0x4f655c
CAMERAS = ((8., 6., 0., 1.), (-8., 20., 0., .5), (0., 0., 0., 2.), (38., 20., -4., 1.5))
PROVIDERS = ('18add0', '18ae80', '18af20', '18b0c0', '18b160', '1755b0', '18b1d0')
LEAVES = {'18b160': (0x18b160, 0x18b19f), '1755b0': (0x1755b0, 0x17569f),
          '18ae80': (0x18ae80, 0x18aefb), '18add0': (0x18add0, 0x18ae7c)}
LEAF_RETURNS = {'18b160': 0x18b1d0, '1755b0': 0x17569f, '18ae80': 0x18af20, '18add0': 0x18ae7c}


def word(value):
    return struct.pack('<I', value & 0xffffffff)


def radius_cases():
    for kind in (*range(24), 0xffffffff, 0x80000000):
        gp = list(INITIAL_GP)
        gp[0], gp[4] = kind, FRAME
        yield f'radius_{kind}', [(FRAME, word(LEAF_RETURNS['18b160']))], gp, INITIAL_XMM


def cameras():
    data = bytearray(0x358 * 4)
    for i, (x, y, z, scale) in enumerate(CAMERAS):
        struct.pack_into('<3f', data, i * 0x358, x, y, z)
        struct.pack_into('<f', data, i * 0x358 + 0x50, scale)
    return bytes(data)


def proximity_cases():
    for mask in (0, 1, 2, 5, 8, 15):
        for scaled in (0, 1):
            for radius, point in ((0., (8., 6., 0.)), (1., (-8., 20., 0.)),
                                  (10., (12., 6., 0.)), (10., (18., 6., 0.)),
                                  (20., (38., 20., -4.)), (15., (400., 600., 0.)),
                                  (float('nan'), (8., 6., 0.))):
                gp = list(INITIAL_GP)
                gp[0], gp[4], gp[7] = scaled, FRAME, ROW
                xmm = [lane[:] for lane in INITIAL_XMM]
                xmm[0][0], = struct.unpack('<I', struct.pack('<f', radius))
                players = b''.join(word(0x12400000 + i if mask & (1 << i) else -1) for i in range(4))
                yield (f'camera_{mask}_{scaled}_{radius}_{point}',
                       [(FRAME, word(0x17569f)), (POOL + 0xc, players), (ROW, struct.pack('<3f', *point))], gp, xmm)


def category_cases():
    bank = ROW + 0x200
    for kind in (-1, 0, 13, 14, 15, 16, 17, 18, 19, 20, 21):
        for mode, populated in ((0, -1), (0, kind), (1, 14), (1, 19)):
            gp = list(INITIAL_GP)
            gp[1], gp[2], gp[4], gp[7] = 0x12340000, kind & 0xffffffff, FRAME, mode
            rows = bytearray(21 * 24)
            if 0 <= populated < 21:
                rows[populated * 24 + (16 if mode else 8)] = 1
            initial = [(FRAME, word(0x18af20)), (POOL + 8, word(ROW)), (ROW, word(21) + word(bank)),
                       (bank, bytes(rows))]
            yield f'category_{kind}_{mode}_{populated}', initial, gp, INITIAL_XMM


def material_cases():
    events, rows, candidates = ROW, POOL + 0x200, ROW + 0x400
    for mode in (0, 1):
        for material, count, first, second in ((-1, 2, 0, 1), (-2, 1, 0, 1), (0, 0, 0, 1),
                                                (0, 2, 2, 1), (2, 2, 0, 1), (1, 2, 1, 0),
                                                (3, 2, 0, 1), (0, 2, 2, 2), (0, 2, 0, 1)):
            gp = list(INITIAL_GP)
            gp[2], gp[4] = mode, FRAME
            row_bytes = bytearray(3 * 0xb4)
            for index, parent in enumerate((-1, 0, 1)):
                struct.pack_into('<h', row_bytes, index * 0xb4 + 8, parent)
            candidate_bytes = bytearray(48)
            struct.pack_into('<h', candidate_bytes, 0x14, first)
            struct.pack_into('<h', candidate_bytes, 24 + 0x14, second)
            initial = [(FRAME, word(0x18ae7c) + word(events) + word(material)),
                       (events + 8, word(count) + word(candidates) + word(count) + word(candidates)),
                       (POOL + 0x150, word(3) + word(rows)), (rows, bytes(row_bytes)),
                       (candidates, bytes(candidate_bytes))]
            yield f'material_{mode}_{material}_{count}_{first}_{second}', initial, gp, INITIAL_XMM


def register_snapshot(cpu):
    return dict(gp=[cpu.reg_read(reg) for reg in GP],
                xmm=[list(struct.unpack('<4I', cpu.reg_read(reg).to_bytes(16, 'little'))) for reg in XMM],
                flags=cpu.reg_read(uc.UC_X86_REG_EFLAGS), mxcsr=cpu.reg_read(uc.UC_X86_REG_MXCSR),
                x87_status=cpu.reg_read(uc.UC_X86_REG_FPSW))


class StockTrace:
    def __init__(self, name):
        self.name = name
        self.initial = {}
        self.written = set()
        self.stores = []
        self.trace = []
        self.start = None
        self.expected = None
        self.outcome = None
        self.enabled = False

    def snapshot_range(self, address, values):
        for pointer, value in enumerate(values, address):
            if pointer not in self.written:
                self.initial.setdefault(pointer, value)

    def read(self, cpu, _, address, width, __, ___):
        if self.enabled:
            self.snapshot_range(address, bytes(cpu.mem_read(address, width)))

    def write(self, cpu, _, address, width, value, __):
        if self.enabled:
            before = bytes(cpu.mem_read(address, width))
            self.snapshot_range(address, before)
            self.written.update(range(address, address + width))
            self.stores.append([cpu.reg_read(uc.UC_X86_REG_EIP), address, list(before),
                                list((value & ((1 << (8 * width)) - 1)).to_bytes(width, 'little'))])

    def at(self, cpu, pc):
        if pc == 0x18b1d0:
            assert self.start is None and cpu.reg_read(uc.UC_X86_REG_FPTAG) == 0xffff
            self.start = register_snapshot(cpu)
            self.enabled = True
        if self.enabled and pc == 0x102855:
            self.enabled = False
            self.expected = dict(register_snapshot(cpu), trace=self.trace, stores=self.stores, route=pc)
            cpu.emu_stop()
            return
        if self.enabled:
            self.trace.append(pc)
            if pc in (0x175698, 0x17569e):
                self.outcome = pc == 0x17569e

    def case(self):
        assert self.expected is not None and self.outcome is not None and not self.enabled, self.name
        return dict(name=self.name, initial=[[pointer, [byte]] for pointer, byte in self.initial.items()],
                    expected=self.expected, **self.start)


def original_stock_replays(report):
    receipt = json.loads(report.read_text())
    source = report.with_name('original-flight-probe.py')
    assert sha(source.read_bytes()) == receipt['source_sha256'] and receipt['original_xbe_sha256'] == NEW_PIN
    body, tail = source.read_text().split('\nscenarios=', 1)
    before = '''  elif a==0x1027d0:
   calls.append(("material presentation lookup",hex(a),r(gp(UC_X86_REG_ESP)+12)))
   skip(28)
'''
    assert body.count(before) == 1
    body = body.replace(before, '''  elif a==0x1027d0:
   count[0]+=1
   if count[0]!=contact:skip(28)
''')
    body = body.replace('  trace.append(hex(a))', '  trace.append(hex(a))\n  capture.at(g,a)')
    body = body.replace(' w(0x4f0414,tags)', ''' w(0x4f0414,tags)
 views=0x2009000
 w(0x4f54f0,views)
 for i in range(4):w(views+0xc+4*i,0x12340000 if camera_mode!='empty' and i==0 else -1)
 h(0x474c24,1)
 vf(0x4f655c, (8,6,0) if camera_mode=='near' else (400,600,0))
 f(0x4f655c+0x50,1.)
''')
    body = body.replace(' g.hook_add(UC_HOOK_CODE,hook)', ''' g.hook_add(UC_HOOK_CODE,hook)
 g.hook_add(UC_HOOK_MEM_READ,capture.read)
 g.hook_add(UC_HOOK_MEM_WRITE,capture.write)''')
    body = body.replace('assert gp(UC_X86_REG_EIP)==end,', 'assert gp(UC_X86_REG_EIP)==0x102855,')
    code = compile(body + '\nscenarios=' + tail.split('\ncases=', 1)[0], str(source), 'exec')
    cases, outcomes = [], Counter()
    for kind in ('near', 'far', 'empty'):
        globals_ = {'camera_mode': kind}
        exec(code, globals_)
        for source_case in receipt['cases']:
            scenario, rifle = source_case['scenario'], source_case['rifle']
            contacts = sum(service[1] == '0x1027d0' for service in source_case['services'])
            for contact in range(1, 1 + contacts):
                capture = StockTrace(f'{kind}_{rifle}_{scenario}_{contact}')
                globals_.update(contact=contact, count=[0], capture=capture)
                globals_['run'](rifle, globals_['scenarios'][scenario])
                cases.append(capture.case())
                outcomes[kind, capture.outcome] += 1
    assert outcomes['near', True] and outcomes['far', False] == outcomes['empty', False] == 12, outcomes
    return cases, {f'{mode}_{result}': count for (mode, result), count in sorted(outcomes.items())}, sha(source.read_bytes())


def driver(prepared, entry, exit, stock=False):
    cpp = CPP.replace(CANDIDATE.removeprefix('src/'), QUERIES.removeprefix('src/'))
    owners = (*PROVIDERS,) if stock else (entry,)
    definitions = ['using MathState = WorldState;', 'using namespace halo2::physics_step_detail;']
    if stock:
        definitions.append(function(prepared, 'sign_extend'))
        cpp = cpp.replace('seed.eflags = 0x202u;', '''seed.eflags = row.at("flags");
    seed.x87_status = row.at("x87_status");''')
        cpp = cpp.replace('{0x027fu, 0x1f80u};', '{0x027fu, row.at("mxcsr")};')
        # Unicorn supplies the original stock route and memory. The separate
        # physical leaf tests also check native SIMD sticky exception bits.
        cpp = cpp.replace('after.floating_point->mxcsr != expected.at("mxcsr")',
                          '(after.floating_point->mxcsr & ~63u) != (expected.at("mxcsr").get<unsigned>() & ~63u)')
    definitions.extend(function(prepared, f'run_{name}') for name in owners)
    cpp = cpp.replace('static std::uint32_t prepared_branch', '\n'.join(definitions) + '\nstatic std::uint32_t prepared_branch')
    return ('#include "physics/runtime/physics_world_runtime_internal.hpp"\n'
            f'#include "{SELECTION.removeprefix("src/")}"\n'
            f'#include "{MATERIAL.removeprefix("src/")}"\n' +
            cpp.replace('@BOUND@', f'    run_{entry}(s);\n    return {exit:#x}u;').replace('@EXITS@', ''))


def verify(work, prepared, entry, exit, constants, cases, stock=False):
    cpp, binary, data = work / 'verify.cpp', work / 'verify', work / 'cases.json'
    cpp.write_text(driver(prepared, entry, exit, stock))
    data.write_text(json.dumps(dict(cases=cases, constants=[(k, list(v)) for k, v in constants])))
    command = ['c++', '-std=c++20', '-O2', '-frounding-math', '-ffp-contract=off', '-Iinclude', '-Isrc',
               str(cpp), '-o', str(binary)]
    subprocess.run(command, check=True)
    subprocess.run([binary, data], check=True)
    return dict(cases=len(cases), instructions=sum(len(row['expected']['trace']) for row in cases),
                stores=sum(len(row['expected']['stores']) for row in cases), compiler=command)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--original-flight', required=True, type=Path)
    parser.add_argument('--report', required=True, type=Path)
    args = parser.parse_args()
    scratch = Path(os.environ['HALO2_TEST_SCRATCH'])
    image = Xbe(NEW_DEFAULT)
    assert sha(image.data) == NEW_PIN
    sources = (OWNER, BINDER, INSTALLER, QUERIES, SELECTION, MATERIAL, str(Path(__file__).relative_to(Path.cwd())))
    pins = {path: sha(Path(path).read_bytes()) for path in sources}
    output = scratch / 'prepared.cpp'
    command = [sys.executable, '-B', BINDER, '--source', OWNER, '--output', str(output)]
    subprocess.run(command, check=True)
    prepared = output.read_text()
    assert install(prepared) == prepared

    results = {}
    for name, (start, end) in LEAVES.items():
        work = scratch / name
        work.mkdir()
        if name == '18b160':
            constants = [(0x18b1a0, image.read(0x18b1a0, 41))]
            constants.extend((pc, image.read(pc, 4)) for pc in (0x46a110, 0x46a1a8, 0x46a108, 0x46a1a4, 0x46a118))
            records = radius_cases()
            parts = ((start, end), (0x18b1a0, 0x18b1c9))
        elif name == '1755b0':
            constants = [(0x4f54f0, word(POOL)), (0x474c24, b'\x01\0'), (CAMERA, cameras())]
            records = proximity_cases()
            parts = None
        elif name == '18ae80':
            constants = [(0x18aefc, image.read(0x18aefc, 32)), (0x4f0414, word(POOL))]
            records = category_cases()
            parts = ((start, end), (0x18aefc, 0x18af1c))
        else:
            constants = [(0x4ecc1c, word(POOL))]
            records = material_cases()
            parts = None
        exit = LEAF_RETURNS[name]
        commands = create_hardware_probe(image, work, start, end, (exit,), constants[1:] if parts else constants, parts=parts)
        cases = []
        for label, initial, gp, xmm in records:
            expected = original_case(image, work, initial, label, start, end, (exit,), constants, gp, xmm,
                                     instruction_limit=350)
            cases.append(dict(name=label, initial=[(k, list(v)) for k, v in initial], gp=gp, xmm=xmm, expected=expected))
        results[name] = dict(original_range=[start, end], original_bytes_sha256=sha(image.read(start, end-start)),
                             hardware_commands=commands, **verify(work, prepared, name, exit, constants, cases))

    cases, outcomes, flight_pin = original_stock_replays(args.original_flight)
    assert len(cases) == 36
    work = scratch / 'stock'
    work.mkdir()
    stock = verify(work, prepared, '18b1d0', 0x102855, (), cases, stock=True)
    stock['provider_entries'] = {entry: sum(row['expected']['trace'].count(int(entry, 16)) for row in cases)
                                 for entry in PROVIDERS}
    assert all(sha(Path(path).read_bytes()) == digest for path, digest in pins.items())
    report = dict(passed=True, original_xbe_sha256=NEW_PIN, source_sha256=pins,
                  original_flight_probe_sha256=flight_pin, prepared_sha256=sha(output.read_bytes()),
                  prepare=command, physical_leaves=results, stock=stock, stock_proximity=outcomes,
                  stock_scope='Original stock weapon tags and supplied collision records, three declared view layouts, '
                              'all genuine 18B1D0 providers and original return to 102855. Effect publication follows separately.',
                  scratch=str(scratch), retained_large_artifacts=[])
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(report, indent=2) + '\n')
    print(f'{sum(row["cases"] for row in results.values())} physical leaf cases and {stock["cases"]} stock replay contacts matched')


if __name__ == '__main__':
    main()
