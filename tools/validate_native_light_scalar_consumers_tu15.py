#!/usr/bin/env python3
"""Trace uses of the active light factory's dead registers and child stack in TU1.5."""
import argparse
import collections
import copy
import hashlib
import json
import os
from pathlib import Path
import tempfile

from capstone.x86_const import X86_OP_MEM

import validate_native_light_scalar_transfer_tu15 as light
import validate_native_object_scalar_transfer_tu15 as scalar
from validate_native_tu15_prt_helpers import PIN, physical_original

MODEL = 'src/rendering/models/source_model_render_tu15_generated.cpp'
REGIONS = tuple(sorted((*scalar.BANKS[:-1], (0x4c2000, 4096), (0x4c6000, 4096), (0x4ce000, 4096),
                        (0x4cd000, 4096), (0x4f3000, 4096), (0x61004000, 16384), (0x62000000, 32768))))
ROOTS = (0x41970, 0x41c10, 0x41c70, 0x40e80)
ENTRIES = (*ROOTS, 0xd7230, 0x32a660, 0xbad60, 0xbacd0, 0xbcd80, 0xc0700, 0xbcb70,
           0x10de40, 0x10fb70, 0x3e9b0, 0x2db80, 0x42840, 0x42990, 0x44ab0)


def cases(image):
    fixtures = light.cases(image)
    rows = []
    for root in ROOTS:
        # Named one and zero, authored fallback and a cached variable.
        for n in (0, 1, 128, 144):
            row = copy.deepcopy(fixtures[n])
            banks = {b['address']: bytearray.fromhex(b['before']) for b in row['banks']}
            for base, size in REGIONS:
                banks.setdefault(base, bytearray(size))
            banks[0x62000000] = bytearray(32768)

            def put(at, value, width=4):
                for base, size in REGIONS:
                    if base <= at <= base + size - width:
                        banks[base][at-base:at-base+width] = value.to_bytes(width, 'little')
                        return
                raise ValueError(f'Undeclared light input at {at:x}')

            obj, key, _ = row['function']
            g = row['gp']
            g[4] = 0x62007000 + n % 8
            row['eflags'] &= ~0x400  # DF clear for BAD60's REP MOVSD.
            row.update(id=len(rows), name=f'light-{root:x}-{n}', entry=root, matrix=0,
                       source=obj, stack_arguments=[0], max_steps=6000, strict_writes=True)
            context, objects = 0x61004020, 0x61004100
            if root == 0x40e80:
                g[0] = 0
                row['stop_before_entries'] = [0x179a40]
            elif root == 0x41c70:
                g[7], g[3] = context, 0
            put(0x4cd3a0, context)
            put(context + 0x14, objects)
            put(context + 0x2a78, 0)
            put(objects + 4, 1, 2)
            put(objects + 8, objects + 0x20)
            put(objects + 12, objects + 0x30)
            put(objects + 0x20, 0)
            put(objects + 0x30, obj)
            body, tag, functions = 0x61001500, 0x61001b00, 0x61002600
            for offset in (0xc, 0x10, 0x14, 0xdc):
                put(body + offset, 0xffffffff)
            put(body + 0x124, 0)
            put(body + 0x116, 0x240, 2)
            for i in range(13):
                put(body + 0x240 + 4 * i, 0x3f800000 if i in (0, 1, 5, 9) else 0)
            put(tag + 0x38, 0xffffffff)
            put(tag + 0x94, 4)
            put(tag + 0x98, functions)
            put(0x474c70, 0x61002e00)
            for offset in range(0, 12, 4):
                put(0x61002e00 + offset, 0x3f800000)
            put(0x4c2aa8, 0x61005000)
            put(0x4c66f8, 0xffffffff)
            put(0x4c66f4, 1)
            put(0x4f3218, 0x61004400)
            put(0x61001a18, 0x61002b00)
            for offset in range(0, 0x60, 4):
                put(0x61002b00 + offset, 0)
            put(0x61002b18, 0x3f800000)
            put(0x46a26c, int.from_bytes(image.read(0x46a26c, 4), 'little'))
            # Absent named marker, lens, light volume and TDTL. The
            # latter three call the original color and submission routines.
            for i, group in enumerate((0x6c656e73, 0x6c656e73, 0x4d475332, 0x7464746c)):
                address = functions + 24 * i
                put(address, group)
                put(address + 4, 1)
                put(address + 8, 0 if i else 0x12345678)
                put(address + 12, i)
                put(address + 16, key)
            if root != 0x41970:
                # Re-enter the caller with an actual child and a deeper
                # frame, leaving the prior stack's physical bytes intact.
                banks[0x61000000][0x3000:0x3300] = banks[0x61000000][0x1500:0x1800]
                put(body + 0x10, obj + 2)
                put(0x61001220, 0x61003000)
            row['banks'] = [dict(address=base, before=banks[base].hex()) for base, _ in REGIONS]
            rows.append(row)
    return rows


def check_case(row, end, sites, code):
    if (end['id'] != row['id'] or not end['completed'] or not end['live_x87_unchanged'] or
            (row['entry'] == 0x40e80 and end['stopped_at'] != 0x179a40) or
            end['original_instructions'] != len(end['calls'])):
        raise ValueError('Unfinished original trace ' + row['name'])
    reads = collections.deque(end['reads'])
    writes = collections.deque(end['writes'])
    scratch, xmm, overwrites = set(), set(), collections.Counter()
    eax, child, returned, checked_bytes = False, None, None, 0
    for step in end['calls']:
        pc = step['entry']
        ins = code.at(pc)
        if pc == 0xbcb70:
            if child:
                raise ValueError('Unexpected nested child')
            child, child_stores = step, set()
        if pc == 0xc075b:
            top = step['gp'][4]
            if not child or child['gp'][4] + 16 != top:
                raise ValueError('Unexpected C0756 return')
            dead = {at for at in child_stores if at < top}
            if not dead or min(dead) < top - 256:
                raise ValueError('Unexpected BCB70 frame')
            scratch.update(dead)
            checked_bytes += len(dead)
            child = None
            # Mark all potential differences even when the values happen
            # to agree, or when an earlier attachment left the same bytes.
            xmm.update(('xmm2', 'xmm3', 'xmm4'))
            eax = True
        if pc == 0x41a36:
            returned = step['xmm'][0][0]
        rr, rw = ins.regs_access()
        used = {ins.reg_name(r) for r in rr}
        changed = {ins.reg_name(r) for r in rw}
        zero = (ins.mnemonic in ('xorps', 'xor', 'pxor') and
                ins.op_str.split(', ')[0] == ins.op_str.split(', ')[-1])
        if eax:
            if used.intersection(('eax', 'ah', 'ax')) and not zero:
                raise ValueError(f'Read of returned EAX at {pc:x}')
            if 'eax' in changed:
                if pc != 0x41a36:
                    raise ValueError(f'Changed EAX replacement at {pc:x}')
                eax = False
                overwrites[pc] += 1
        if xmm.intersection(used) and not zero:
            raise ValueError(f'Read of returned XMM at {pc:x} {ins.mnemonic} {ins.op_str}')
        if xmm.intersection(changed):
            if (zero or ins.mnemonic in ('movaps', 'movups', 'movdqa', 'movdqu') or
                    (ins.mnemonic == 'movss' and ins.operands[1].type == X86_OP_MEM)):
                xmm.difference_update(changed)
                overwrites[pc] += 1
            else:
                raise ValueError(f'Unknown XMM replacement at {pc:x}')
        # Replay the observer's two ordered streams in actual instruction
        # order. Include implicit stack accesses and consume every event.
        ops = sites[pc]['operands']
        nr = sum(op['read'] for op in ops) + int(ins.mnemonic in ('pop', 'ret'))
        nw = sum(op['write'] for op in ops) + int(ins.mnemonic in ('call', 'push'))
        for _ in range(nr):
            r = reads.popleft()
            if pc != r['instruction'] or scratch.intersection(range(r['address'], r['address'] + r['bytes'])):
                raise ValueError(f'Unexpected read or dead stack use at {pc:x}')
        for _ in range(nw):
            w = writes.popleft()
            if pc != w['instruction']:
                raise ValueError(f'Unexpected write at {pc:x}')
            if pc == 0x41a56:
                if (returned is None or w['address'] != step['gp'][4] + 0x20 or
                        w['written'] != returned.to_bytes(4, 'little').hex()):
                    raise ValueError('Attachment did not consume the actual returned scale')
                returned = None
            area = range(w['address'], w['address'] + len(w['written']) // 2)
            if child:
                child_stores.update(area)
            scratch.difference_update(area)
    if child or eax or reads or writes or returned is not None:
        raise ValueError('Incomplete consumer trace')
    return checked_bytes, overwrites


def physical(image, rows, directory):
    original = scalar.original
    initial, entries = original.metadata, original.ENTRIES
    code = original._Code(image, '.text')
    sites = {}

    def metadata(image):
        result = initial(image)
        for item in result['sites']:
            pc = item['instruction']
            if code.at(pc).mnemonic == 'test':
                for op in item['operands']:
                    if op['write']:
                        raise ValueError('Unexpected TEST store')
                    op['read'] = True
            # physical_original adds implicit accesses to its own copy.
            sites[pc] = copy.deepcopy(item)
        return result

    try:
        original.metadata = metadata
        original.ENTRIES = ENTRIES
        metadata(image)
        trace = [dict(entry=pc, arguments=0, gp=True, xmm=pc == 0x41a36) for pc in sorted(sites)]
        observed, proof = physical_original(image, rows, directory, entries=ENTRIES, regions=REGIONS,
            trace_calls=trace, preserve_x87_prefix=True, capture_boundary_x87=True)
    finally:
        original.ENTRIES, original.metadata = entries, initial
    tracked, overwrites, calls = 0, collections.Counter(), collections.Counter()
    for row, end in zip(rows, observed['cases'], strict=True):
        count, changed = check_case(row, end, sites, code)
        tracked += count
        overwrites.update(changed)
        calls.update(s['entry'] for s in end['calls'])
    expected = {0x41c51: 12, 0x41970: 28, 0xc0756: 112, 0xbcb70: 112, 0x41a36: 112, 0x41a56: 112,
                0x2db80: 28, 0x42840: 28, 0x42990: 28, 0x44ab0: 4}
    if any(calls[k] != n for k, n in expected.items()):
        raise ValueError('Missing linked attachment coverage')
    proof.update(occurrences={hex(k): calls[k] for k in expected},
                 overwritten_before_read={hex(k): n for k, n in sorted(overwrites.items())},
                 reads=sum(len(end['reads']) for end in observed['cases']),
                 writes=sum(len(end['writes']) for end in observed['cases']),
                 retired_child_bytes_checked=tracked, consumed_before_overwrite=0,
                 complete_roots=['41970', '41c10', '41c70'], prefix='40e80 through 44ab0 before 179a40')
    return proof


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report', type=Path)
    parser.add_argument('--xbe', type=Path, required=True)
    args = parser.parse_args()
    if scalar.sha(args.xbe) != PIN:
        raise ValueError('Expected the original TU1.5 executable')
    image = scalar.Xbe(args.xbe)
    with tempfile.TemporaryDirectory(dir=os.environ.get('HALO2_TEST_SCRATCH')) as work:
        report = dict(scratch=work, retained_large_artifacts=[])
        for source in (MODEL, light.SHADOW):
            unit = (scalar.ROOT / source).read_text()
            owners = {}
            for name in ('41970', '41c10', '41c70'):
                body = scalar.binding.body(unit, name, complete_cfg=True)[0]
                if 's.xmm[2]' in body or 's.xmm[3]' in body or 's.xmm[4]' in body:
                    raise ValueError(f'New generated XMM access in {name}')
                owners[name] = hashlib.sha256(body.encode()).hexdigest()
            report[source] = owners
        report['physical'] = physical(image, cases(image), Path(work))
        report['source_sha256'] = {p.name: scalar.sha(p) for p in
            (Path(__file__), Path(light.__file__), Path(scalar.__file__), Path(scalar.original.__file__))}
        report['passed'] = True
        if args.report:
            args.report.parent.mkdir(parents=True, exist_ok=True)
            args.report.write_text(json.dumps(report, indent=2) + '\n')
        print(json.dumps({k: report['physical'][k] for k in ('original_instructions', 'reads', 'writes',
                          'retired_child_bytes_checked', 'occurrences', 'overwritten_before_read')}))


if __name__ == '__main__':
    main()
