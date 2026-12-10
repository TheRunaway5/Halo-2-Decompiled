#!/usr/bin/env python3
"""Compare the native save timer and its actual caller prefix with offline physical i386."""
import argparse
import copy
import hashlib
import json
import os
import struct
import subprocess
from pathlib import Path

from capstone import CS_AC_READ, CS_AC_WRITE
from capstone.x86_const import X86_OP_MEM

from oracle_smg_firing_1_1 import ROOT, Xbe, _Code
from research_mp_sandbox_update_functions import NEW_DEFAULT, NEW_PIN
from validate_native_geometry_tu15 import SP, STACK, STOP, physical

TIMER = 0x22CC70
PARENT = 0x22CB90
NEXT = 0x22CBAA
TIMER_RETURN = 0x22CBA2
TIMER_BINDING = 0x52D688
CLOCK_BINDING = 0x51DF54
DIAGNOSTIC = 0x47C914
TIMER_SECONDS = 0x46A110
INPUTS = 0x1000000
TIMESTAMP = INPUTS + 0x100
CLOCK = INPUTS + 0x200
SOURCE = ROOT / 'src/campaign/ai/native_campaign_ai_save_timer_tu15.cpp'
HEADER = ROOT / 'include/halo2/native_campaign_ai_save_timer_tu15.hpp'
NATIVE_TEST = ROOT / 'tests/native_campaign_ai_save_timer_tu15_tests.cpp'
OBSERVER = ROOT / 'tools/observe_native_campaign_ai_awareness_callers_tu15.cpp'
AUDIT = ROOT / 'build/test-results/native-campaign-save-admission-20261126/original-builtin-owner.json'
PROOF_INPUTS = (SOURCE, HEADER, NATIVE_TEST, OBSERVER, Path(__file__).resolve(),
    ROOT / 'src/campaign/ai/native_campaign_ai_behavior_score_frame_tu15.hpp',
    ROOT / 'src/physics/runtime/native_tu15_raw_x87_scope.hpp',
    ROOT / 'src/physics/runtime/physics_contact_runtime_internal.hpp',
    ROOT / 'src/physics/runtime/physics_world_runtime_internal.hpp',
    ROOT / 'include/halo2/detail/physics_scalar_memory.hpp')


def digest(path):
    with path.open('rb') as stream:
        return hashlib.file_digest(stream, 'sha256').hexdigest()


def run(command):
    result = subprocess.run([str(arg) for arg in command], text=True, capture_output=True, timeout=180)
    if result.returncode:
        raise RuntimeError((result.stdout + result.stderr)[:6000])
    return result.stdout.strip()


def metadata(image):
    code = _Code(image, '.text')
    registers = {name: n for n, name in enumerate(('eax', 'ecx', 'edx', 'ebx', 'esp', 'ebp', 'esi', 'edi'))}
    result = {'sites': [], 'stop': STOP, 'required_owners': {str(NEXT): 'actor safety continuation'}}
    owner_pins = json.loads(AUDIT.read_text())['owners'] if AUDIT.exists() else {
        hex(PARENT): {'sha256': 'b4082c2357f74199b29062de1d8e287bb8ac768d974a551de9db3fbcd43cd167'},
        hex(TIMER): {'sha256': '0902a8939e4da9e619e884cc4e84c2615d0ce70678e21e56fc49aece15c74201'},
    }
    for first, end in ((PARENT, 0x22CC67), (TIMER, 0x22CCCC)):
        position = first
        original = bytearray()
        while position < end:
            ins = code.at(position)
            operands = []
            for operand in ins.operands:
                if operand.type != X86_OP_MEM:
                    continue
                base, index = ins.reg_name(operand.mem.base), ins.reg_name(operand.mem.index)
                read = bool(operand.access & CS_AC_READ)
                write = bool(operand.access & CS_AC_WRITE)
                if ins.mnemonic == 'fistp':
                    read, write = False, True
                operands.append(dict(base=registers.get(base, -1), index=registers.get(index, -1),
                    scale=operand.mem.scale, displacement=operand.mem.disp & 0xFFFFFFFF,
                    bytes=operand.size, read=read, write=write))
            if ins.mnemonic in ('push', 'call', 'pop', 'ret'):
                pushes = ins.mnemonic in ('push', 'call')
                operands.append(dict(base=4, index=-1, scale=1, displacement=0xFFFFFFFC if pushes else 0,
                    bytes=4, read=not pushes, write=pushes))
            result['sites'].append(dict(instruction=position, bytes=ins.bytes.hex(), operands=operands))
            original.extend(ins.bytes)
            position += ins.size
        assert position == end
        assert hashlib.sha256(original).hexdigest() == owner_pins[hex(first)]['sha256']
    return result


def build_reference(image, description, scratch):
    original = image.section('.text')
    (scratch / 'text.bin').write_bytes(image.section_bytes(original))
    (scratch / 'metadata.json').write_text(json.dumps(description))
    ranges = {
        'clock': (CLOCK_BINDING & ~4095, 4096),
        'timer': (TIMER_BINDING & ~4095, 4096),
        'diagnostic': (DIAGNOSTIC & ~4095, 4096),
        'inputs': (INPUTS, 4096),
        'stack': (STACK, 65536),
    }
    assembly = f'.code32\n.section .original,"ax"\n.incbin "{scratch / "text.bin"}"\n'
    assembly += ''.join(f'.section .{name},"aw"\n.space {size}\n' for name, (_, size) in ranges.items())
    constant = image.read(TIMER_SECONDS, 4)
    assert constant.hex() == '00002041'
    assembly += '.section .constant,"a"\n.byte ' + ','.join(str(value) for value in constant) + '\n'
    assembly += '.section .stop,"ax"\nint3\n.section .bridge,"ax"\n.globl _start\n_start:\nfninit\nint3\njmp _start\n'
    layout = f'ENTRY(_start)\nSECTIONS {{.original 0x{original.va:x}:{{*(.original)}} '
    layout += ''.join(f'.{name} 0x{address:x}:{{*(.{name})}} ' for name, (address, _) in ranges.items())
    layout += f'.constant 0x{TIMER_SECONDS:x}:{{*(.constant)}} .stop 0x{STOP:x}:{{*(.stop)}} .bridge 0x70000000:{{*(.bridge)}}}}\n'
    (scratch / 'original.s').write_text(assembly)
    (scratch / 'link.ld').write_text(layout)
    run(['as', '--32', scratch / 'original.s', '-o', scratch / 'original.o'])
    run(['ld', '-melf_i386', '-T', scratch / 'link.ld', scratch / 'original.o', '-o', scratch / 'reference'])
    run(['c++', '-std=c++20', '-O2', OBSERVER, '-o', scratch / 'observer'])
    return constant


def inputs():
    rows = []

    def append(name, entry, stamp, rate, now, alias=None):
        n = len(rows)
        sp = SP - (n % 4) * 4
        stack_address = sp - 32
        stack = bytearray((23 + n * 3 + k * 19) & 255 for k in range(64))
        return_pc = STOP if entry == PARENT else TIMER_RETURN
        struct.pack_into('<I', stack, sp - stack_address, return_pc)
        datum = struct.pack('<I', (0xE2370024 + n) & 0xFFFFFFFF)
        stamp_address = TIMESTAMP
        if alias == 'float_spill':
            stamp_address = sp - (16 if entry == PARENT else 8)
            struct.pack_into('<I', stack, stamp_address - stack_address, stamp & 0xFFFFFFFF)
        elif alias == 'diagnostic':
            stamp_address = DIAGNOSTIC
        banks = dict([(stack_address, stack), (DIAGNOSTIC, datum), (TIMER_BINDING, struct.pack('<I', stamp_address)),
            (CLOCK_BINDING, struct.pack('<I', CLOCK)), (TIMESTAMP, struct.pack('<I', stamp & 0xFFFFFFFF)),
            (CLOCK, struct.pack('<HHII', 0x1201, rate & 0xFFFF, 0x3D088889, now & 0xFFFFFFFF))])
        gp = [0x74160031 + n * 1271 + k * 3113 for k in range(8)]
        gp[4] = sp
        fps = [0x7F | ((0, 2, 3)[n % 3] << 8) | ((n % 4) << 10),
            ((n % 8) << 11) | ((n * 0x100) & 0x4700) | (n * 3 % 64),
            0x1F80 | ((n % 4) << 13) | (0, 0x40, 0x8000, 0x8040)[(n // 4) % 4] | (n * 7 % 64)]
        live = [struct.pack('<QH', 0x8000000000000000 + (k << 58), 0x3FFF + k % 3).hex()
            for k in range((n // 3) % 8)]
        rows.append(dict(id=n, name=name, entry=entry, return_pc=return_pc, gameplay_entry=TIMER,
            gp=gp, eflags=0x202 | (0x8D5 if n % 2 else 0), before_fp=fps, live_x87=live,
            banks=[dict(address=address, before=data.hex()) for address, data in sorted(banks.items())]))

    for entry in (TIMER, PARENT):
        append(f'unset_{entry:x}', entry, -1, 30, 999)
        for stamp in (-0x80000000, -300, 0, 100, 0x7FFFFFFF):
            for rate in (-32768, -30, 0, 1, 30, 32767):
                for relative in (-1, 0, 1):
                    name = f'boundary_{entry:x}_{stamp}_{rate}_{relative}'
                    append(name, entry, stamp, rate, stamp + rate * 10 + relative)
        append(f'aliased_timestamp_{entry:x}', entry, 100, 30, 401, 'float_spill')
        append(f'fault_seed_{entry:x}', entry, 100, 30, 400)
    append('diagnostic_doubles_as_timestamp', PARENT, 100, 30, 0, 'diagnostic')
    return rows


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report', type=Path, required=True)
    args = parser.parse_args()
    scratch = Path(os.environ['HALO2_TEST_SCRATCH']).resolve()
    source_hashes = {str(path.relative_to(ROOT)): digest(path) for path in PROOF_INPUTS}
    image = Xbe(NEW_DEFAULT)
    assert digest(NEW_DEFAULT) == NEW_PIN
    description = metadata(image)
    constant = build_reference(image, description, scratch)
    rows = physical(scratch, inputs(), 'complete')
    prefixes = []
    for seed in (row for row in rows if row['name'].startswith('fault_seed_')):
        for phase, events in (('before_read', seed['reads']), ('before_write', seed['writes']), ('after_write', seed['writes'])):
            for ordinal in range(len(events)):
                row = copy.deepcopy(seed)
                row.update(id=len(rows) + len(prefixes), name=f'{row["name"]}_{phase}_{ordinal}', fault=dict(phase=phase, ordinal=ordinal))
                prefixes.append(row)
    physical(scratch, prefixes, 'prefix')
    native_input = scratch / 'timer-comparisons.json'
    native_input.write_text(json.dumps(dict(timer_seconds_bytes=constant.hex(), cases=rows + prefixes)))
    outputs = {}
    for label, flags in (('optimized', ['-O2']), ('sanitizers', ['-O1', '-fsanitize=address,undefined', '-fno-omit-frame-pointer'])):
        executable = scratch / f'native-{label}'
        run(['c++', '-std=c++20', *flags, '-fno-fast-math', '-ffp-contract=off', '-frounding-math',
            '-I', ROOT / 'include', '-I', ROOT / 'src', NATIVE_TEST, SOURCE, '-o', executable])
        outputs[label] = run([executable, native_input])
        print(outputs[label], flush=True)
    visited = set().union(*(set(row['executed_sites']) for row in rows))
    if source_hashes != {str(path.relative_to(ROOT)): digest(path) for path in PROOF_INPUTS}:
        raise RuntimeError('Timer comparison source changed during validation')
    report = dict(passed=True, original_image_sha256=NEW_PIN, reference='offline physical unchanged i386',
        instruction_patches=[], supplied_original_outcomes=False, whole_timer_calls=sum(row['entry'] == TIMER for row in rows),
        whole_parent_vetoes=sum(row['entry'] == PARENT and row['completed'] for row in rows),
        parent_actor_boundaries=sum(row['entry'] == PARENT and not row['completed'] for row in rows),
        fault_prefixes=len(prefixes), timer_sites=sum(pc >= TIMER for pc in visited),
        parent_sites=sum(pc < TIMER for pc in visited), native_results=outputs,
        receipt_source_sha256=source_hashes,
        owned_scratch=str(scratch), retained_large_artifacts=[], full_safety_predicate=False, production_binding=False)
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(report, indent=2) + '\n')


if __name__ == '__main__':
    main()
