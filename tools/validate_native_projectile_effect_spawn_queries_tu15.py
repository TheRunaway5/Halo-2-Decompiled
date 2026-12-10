#!/usr/bin/env python3
"""Compare the emitted rifle impact creation queries to authenticated Xbox TU1.5."""

import argparse
from collections import Counter
import json
import os
from pathlib import Path
import struct
import subprocess
import sys

from unicorn import x86_const as uc

from native_model_marker_lookup_replacements import function
from native_projectile_impact_presentation_replacements import NATIVE_MODE, NATIVE_PROXIMITY, install
from validate_native_impact_presentation_tu15 import FRAME, StockTrace, register_snapshot, word
from validate_native_projectile_response_selector_tu15 import (
    CPP, INITIAL_GP, INITIAL_XMM, NEW_DEFAULT, NEW_PIN, POOL, ROW,
    Xbe, create_hardware_probe, original_case, sha,
)


LIVE = 'src/physics/physics_live_support_tu15_generated.cpp'
MODE = (0x165b00, 0x165b24, 0x178ebf)
PROXIMITY = (0x1790a0, 0x1791b4, 0x178e4c)
VIEW_CODE = (0x172200, 0x172220)
MODE_HEADER = 'src/gameplay/weapons/native_tu15_projectile_impact_presentation.hpp'
PROXIMITY_HEADER = 'src/gameplay/weapons/native_tu15_effect_spawn_proximity.hpp'
VIEW_HEADER = 'src/gameplay/objects/native_tu15_indexed_record.hpp'
OWNERS = {MODE: NATIVE_MODE, PROXIMITY: NATIVE_PROXIMITY}


def mode_inputs():
    for capability in (0, 1, 0x80000000, 0xffffffff):
        for flag in (0, 1, 0x80, 0x81, 0xff):
            gp = list(INITIAL_GP)
            gp[4] = FRAME
            capability_index = (ROW - 0x56dfa0) // 4
            name = f'mode_{capability}_{flag}'
            yield name, [(FRAME, word(MODE[2])), (POOL + 0xc10, bytes([flag])),
                         (POOL + 0xc14, word(capability_index)), (ROW, word(capability))], gp


def proximity_inputs():
    for tag, location, cluster, busy, lower, upper, point in (
        (-1, True, 7, 0, 2., 8., (0., 0., 0.)), (1, False, 7, 0, 2., 8., (0., 0., 0.)),
        (1, True, -1, 0, 2., 8., (0., 0., 0.)), (1, True, 7, 1, 2., 8., (0., 0., 0.)),
        (1, True, 7, 0, 0., 8., (0., 0., 0.)), (1, True, 7, 0, -2., 8., (0., 0., 0.)),
        (1, True, 7, 0, 2., 0., (0., 0., 0.)), (1, True, 7, 0, 2., -8., (0., 0., 0.)),
        (1, True, 7, 0, float('nan'), 8., (0., 0., 0.)), (1, True, 7, 0, 2., float('nan'), (0., 0., 0.)),
        (1, True, 7, 0, 2., 8., (0., 0., 0.)), (1, True, 3, 0, 2., 8., (1., 1., 0.)),
        (1, True, 7, 0, 2., 8., (2., 0., 0.)), (1, True, 3, 0, 2., 8., (2., 0., 0.)),
        (1, True, 7, 0, 2., 8., (4., 0., 0.)), (1, True, 3, 0, 2., 8., (4., 0., 0.)),
        (1, True, 7, 0, 2., 8., (8., 0., 0.)), (1, True, 3, 0, 2., 8., (8., 0., 0.)),
        (1, True, 7, 0, 2., 8., (10., 0., 0.)), (1, True, 3, 0, 2., 8., (60., 0., 0.)),
        (1, True, 7, 0, 2., 8., (19., 21., 0.)), (1, True, 7, 0, 2., 8., (float('nan'), 0., 0.)),
    ):
        gp = list(INITIAL_GP)
        gp[4], gp[7] = FRAME, ROW
        name = f'proximity_{tag}_{location}_{cluster}_{busy}_{lower}_{upper}_{point}'
        yield name, [(FRAME, word(PROXIMITY[2])), (ROW + 4, word(tag)),
                     (ROW + 0x5c, word(POOL + 0x100 if location else 0)),
                     (POOL + 0x108, struct.pack('<3f', *point)), (POOL + 0x120, struct.pack('<h', cluster)),
                     (POOL + 0x205, bytes([busy])), (POOL + 0x308 + tag * 16, word(POOL + 0x400)),
                     (POOL + 0x428, struct.pack('<2f', lower, upper))], gp


def physical_cases(image, work, bounds, constants, inputs, parts=None):
    work.mkdir()
    start, end, exit = bounds
    commands = create_hardware_probe(image, work, start, end, (exit,), constants, parts=parts)
    rows = []
    for name, initial, gp in inputs:
        expected = original_case(image, work, initial, name, start, end, (exit,), constants,
                                 gp, INITIAL_XMM, instruction_limit=410, parts=parts)
        records = [(address, list(data)) for address, data in (*constants, *initial)]
        rows.append(dict(name=name, initial=records, gp=gp, xmm=INITIAL_XMM, flags=0x202,
                         mxcsr=0x1f80, x87_status=0, exact_mxcsr=True, expected=expected))
    return rows, commands


class EffectTrace(StockTrace):
    def __init__(self, name, bounds):
        super().__init__(name)
        self.entry, _, self.exit = bounds
        self.authored_effect = None

    def at(self, cpu, pc):
        if pc == 0x1790a0:
            effect = cpu.reg_read(uc.UC_X86_REG_EDI)
            self.authored_effect, = struct.unpack('<I', cpu.mem_read(effect + 4, 4))
        if pc == self.entry:
            assert self.start is None and cpu.reg_read(uc.UC_X86_REG_FPTAG) == 0xffff
            self.start = register_snapshot(cpu)
            self.enabled = True
        if self.enabled and pc == self.exit:
            self.enabled = False
            self.expected = dict(register_snapshot(cpu), trace=self.trace, stores=self.stores, route=pc)
            self.outcome = self.expected['gp'][0] & 255
            cpu.emu_stop()
        if self.enabled:
            self.trace.append(pc)


def authored_cases(report, bounds):
    receipt = json.loads(report.read_text())
    probe = report.with_name('original-flight-probe.py')
    assert sha(probe.read_bytes()) == receipt['source_sha256'] and receipt['original_xbe_sha256'] == NEW_PIN
    body, possible_cases = probe.read_text().split('\nscenarios=', 1)
    before = '''  elif a==0x1027d0:
   calls.append(("material presentation lookup",hex(a),r(gp(UC_X86_REG_ESP)+12)))
   skip(28)
  elif a==0x178e30:
   calls.append(("effect allocation unavailable",hex(a)));skip(4,-1)
'''
    assert body.count(before) == 1
    body = body.replace(before, '').replace('  trace.append(hex(a))', '  trace.append(hex(a))\n  capture.at(g,a)')
    body = body.replace(' w(0x4f0414,tags)', ''' w(0x4f0414,tags)
 views=0x2109000
 w(0x4f54f0,views)
 for i in range(4): w(views+0xc+4*i,0x12340000 if i==0 else -1)
 h(0x474c24,1)
 vf(0x4f655c,(8.,6.,0.))
 f(0x4f655c+0x50,1.)
 mode=0x210a000
 w(0x4f63b8,mode)
 g.mem_write(mode+0xc10,bytes((mode_flag,)))
 w(0x56dfa0,capability)
 effects=0x210b000
 w(0x4f720c,effects)
 w(effects+0x20,16)
 w(effects+0x24,0x190)
 h(effects+0x40,0x1234)
 w(effects+0x44,0x210c000)
 w(effects+0x48,0x2110000)
''')
    body = body.replace(' g.hook_add(UC_HOOK_CODE,hook)', ''' g.hook_add(UC_HOOK_CODE,hook)
 g.hook_add(UC_HOOK_MEM_READ,capture.read)
 g.hook_add(UC_HOOK_MEM_WRITE,capture.write)''')
    body = body.replace('assert gp(UC_X86_REG_EIP)==end,', f'assert gp(UC_X86_REG_EIP)=={bounds[2]:#x},')
    runner = compile(body + '\nscenarios=' + possible_cases.split('\ncases=', 1)[0], str(probe), 'exec')
    rows, observed = [], Counter()
    for capability, flag in (((0, 0), (1, 0), (1, 1)) if bounds == MODE else ((0, 0),)):
        context = dict(capability=capability, mode_flag=flag)
        exec(runner, context)
        for case in receipt['cases']:
            rifle, scenario = case['rifle'], case['scenario']
            capture = EffectTrace(f'{rifle}_{scenario}_{capability}_{flag}', bounds)
            context['capture'] = capture
            context['run'](rifle, context['scenarios'][scenario])
            assert capture.outcome == (flag if bounds == MODE else 1)
            observed[f'{capture.authored_effect:#x}/{capture.outcome}'] += 1
            rows.append(capture.case())
    return rows, dict(observed), sha(probe.read_bytes())


def compare(work, prepared, bounds, cases):
    start, _, exit = bounds
    owner = f'run_{start:x}'
    body = function(prepared, owner)
    assert body == OWNERS[bounds]
    definitions = [body]
    if bounds == PROXIMITY:
        definitions[:0] = [function(prepared, 'native_frame_misc_reference_172200'), function(prepared, 'run_172200')]
    headers = '\n'.join(f'#include "{path.removeprefix("src/")}"'
                        for path in (MODE_HEADER, PROXIMITY_HEADER, VIEW_HEADER))
    cpp = CPP.replace('#include "gameplay/weapons/native_tu15_projectile_response_selector.hpp"', headers)
    definitions.insert(0, 'using namespace halo2::physics_step_detail;')
    cpp = cpp.replace('static std::uint32_t prepared_branch', '\n'.join(definitions) + '\nstatic std::uint32_t prepared_branch')
    cpp = cpp.replace('seed.eflags = 0x202u;', 'seed.eflags = row.at("flags"); seed.x87_status = row.at("x87_status");')
    cpp = cpp.replace('{0x027fu, 0x1f80u};', '{0x027fu, row.at("mxcsr")};')
    cpp = cpp.replace('after.floating_point->mxcsr != expected.at("mxcsr")',
                      '((after.floating_point->mxcsr ^ expected.at("mxcsr").get<unsigned>()) & '
                      '(row.value("exact_mxcsr", false) ? ~0u : ~63u))')
    cpp = cpp.replace('@BOUND@', f'{owner}(s); return {exit:#x}u;').replace('@EXITS@', '')
    source, binary, data = work / 'verify.cpp', work / 'verify', work / 'cases.json'
    work.mkdir()
    source.write_text(cpp)
    data.write_text(json.dumps(dict(cases=cases, constants=[])))
    command = ['c++', '-std=c++20', '-O2', '-frounding-math', '-ffp-contract=off', '-Iinclude', '-Isrc',
               str(source), '-o', str(binary)]
    subprocess.run(command, check=True)
    subprocess.run([binary, data], check=True)
    return command


def summary(cases):
    return dict(cases=len(cases), instructions=sum(len(row['expected']['trace']) for row in cases),
                stores=sum(len(row['expected']['stores']) for row in cases))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--original-flight', type=Path, required=True)
    parser.add_argument('--report', type=Path, required=True)
    args = parser.parse_args()
    scratch = Path(os.environ['HALO2_TEST_SCRATCH'])
    image = Xbe(NEW_DEFAULT)
    assert sha(image.data) == NEW_PIN
    prepared_path = scratch / 'live-support.cpp'
    prepare = [sys.executable, '-B', 'tools/specialize_native_operands.py', '--source', LIVE, '--output', str(prepared_path)]
    subprocess.run(prepare, stdout=subprocess.DEVNULL, check=True)
    prepared = prepared_path.read_text()
    assert install(Path(LIVE).read_text(), prepared) == (prepared, ['1027d0', '165b00', '1790a0'])

    results = {}
    for bounds in (MODE, PROXIMITY):
        start, end, exit = bounds
        label = f'{start:x}'
        physical, commands = [], []
        if bounds == MODE:
            physical, command = physical_cases(image, scratch / 'mode', bounds, [(0x4f63b8, word(POOL))], mode_inputs())
            commands.append(command)
        else:
            points = bytearray(0x358 * 4)
            for i, point in enumerate(((0., 0., 0.), (20., 20., 0.), (-20., -20., 0.), (30., 0., 0.))):
                struct.pack_into('<3f', points, 0x358 * i, *point)
            for view in (1, 0xffff):
                constants = [(0x51df50, word(POOL + 0x200)), (0x4f0414, word(POOL + 0x300)),
                             (0x45695c, image.read(0x45695c, 4)), (0x474c24, struct.pack('<H', view)),
                             (0x4f655c, bytes(points)), (0x4d1ee0, word(1 << 7))]
                added, command = physical_cases(image, scratch / f'view-{view}', bounds, constants,
                                                proximity_inputs(), parts=(VIEW_CODE, (start, end)))
                physical.extend(added)
                commands.append(command)
        authored, outcomes, flight_pin = authored_cases(args.original_flight, bounds)
        command = compare(scratch / f'compiled-{label}', prepared, bounds, [*physical, *authored])
        results[label] = dict(original_bytes_sha256=sha(image.read(start, end - start)), exit=exit,
                              physical=summary(physical), stock=summary(authored), stock_effect_results=outcomes,
                              stock_view_calls=sum(row['expected']['trace'].count(VIEW_CODE[0]) for row in authored),
                              hardware_commands=commands, compiler=command)

    sources = (LIVE, MODE_HEADER, PROXIMITY_HEADER, VIEW_HEADER, 'tools/native_projectile_impact_presentation_replacements.py',
               'tools/validate_native_projectile_effect_spawn_queries_tu15.py')
    report = dict(passed=True, original_xbe_sha256=NEW_PIN, original_flight_probe_sha256=flight_pin,
                  source_sha256={path: sha(Path(path).read_bytes()) for path in sources}, results=results,
                  prepared_sha256=sha(prepared.encode()), prepare=prepare, scratch=str(scratch), retained_large_artifacts=[],
                  stock_scope='Both stock rifles and authored Coagulation effect tags. Supplied lower collision records and declared near-view, mode and effect-pool storage. Execute the genuine creation path to each query return.')
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(report, indent=2) + '\n')
    for name, result in results.items():
        print(f'{name}: {result["physical"]["cases"]} physical cases and {result["stock"]["cases"]} stock replays matched')


if __name__ == '__main__':
    main()
