"""Physical LiveSupport checks against the unchanged TU1.5 .text section.

The existing campaign observer records each actual store. LiveSupport also
uses the exception chain at FS:0, so give the private i386 caller a real TLS
descriptor before it stops for initial register and memory setup.
"""
import hashlib
import json
from pathlib import Path
import subprocess

ROOT = Path(__file__).resolve().parents[1]
OBSERVER = ROOT / 'tools/observe_native_campaign_ai_vector_math_tu15.cpp'
FS = 0x20120008
STOP = 0x63000000
ANIMATION = (0x1e5c80, 0x1e3150, 0x1e30d0, 0x1e3100)
VIRTUAL = (0x124505, 0x124601, 0x331004, 0x331010, 0x331014, 0x331028, 0x198360, 0x1983a0)


def metadata(image, owners, *, extra=ANIMATION, virtual=VIRTUAL):
    """Collect physical instruction sites, child targets and packed stores.

    Additional linked entries describe code the caller will step through.
    A per-entry virtual target mapping can constrain the physical stops.
    """
    import oracle_native_campaign_screen_lifecycle_tu15 as common
    from capstone.x86_const import X86_OP_IMM

    entries = tuple(int(name, 16) for name in owners)
    original = common.ENTRIES
    try:
        common.ENTRIES = entries + extra
        info = common.metadata(image)
    finally:
        common.ENTRIES = original
    info['stop'] = STOP
    code = common._Code(image, '.text')
    stops, wide = {}, set()
    for name, pin in owners.items():
        entry = int(name, 16)
        body = common.complete_body(code, entry)
        if len(body.code) != pin['sites']:
            raise ValueError('Changed physical instruction count at ' + name)
        calls = [code.at(pc) for pc in body.code if code.at(pc).mnemonic == 'call']
        stops[entry] = sorted({ins.operands[0].imm for ins in calls if ins.operands[0].type == X86_OP_IMM})
        if any(ins.operands[0].type != X86_OP_IMM for ins in calls):
            stops[entry].extend(virtual[entry] if isinstance(virtual, dict) else virtual)
    for site in info['sites']:
        pc = site['instruction']
        ins = code.at(pc)
        operands = site['operands']
        if 'fs:' in ins.op_str:
            operand, = operands
            if operand['displacement'] != 0 or operand['base'] != -1 or operand['index'] != -1:
                raise ValueError('Unexpected LiveSupport TLS operand')
            operand['displacement'] = FS
        if ins.mnemonic in ('call', 'push'):
            operands.append(dict(base=4, index=-1, displacement=0xfffffffc, scale=1,
                                 bytes=4, read=False, write=True))
        if ins.mnemonic in ('fstp', 'fst', 'fistp'):
            for op in operands:
                op.update(read=False, write=True)
        if ins.mnemonic.startswith('rep'):
            site['repeat_ecx'] = True
        if any(op['write'] and op['bytes'] == 16 for op in operands):
            wide.add(pc)
    return info, stops, wide


def build(image, directory, rows):
    section = image.section('.text')
    (directory / 'text.bin').write_bytes(image.section_bytes(section))
    pages = sorted({bank['address'] & ~4095 for row in rows for bank in row['banks']})
    assembly = ['.code32', '.section .original,"ax"', '.incbin "text.bin"']
    linker = [f'ENTRY(_start)\nSECTIONS{{ .original 0x{section.va:x}:{{*(.original)}}']
    for i, page in enumerate(pages):
        assembly += [f'.section .bank{i},"aw"', '.space 4096']
        linker.append(f'.bank{i} 0x{page:x}:{{*(.bank{i})}}')
    assembly += [f"""
.section .stop,"ax"
int3
.section .tls_setup,"aw"
descriptor: .long 0xffffffff, {FS}, 0xfffff, 0x51
.section .bridge,"ax"
.globl _start
_start:
    mov $243,%eax
    mov $descriptor,%ebx
    int $0x80
    test %eax,%eax
    jnz failed
    mov (%ebx),%ecx
    shl $3,%ecx
    or $3,%ecx
    mov %cx,%fs
    fninit
    int3
failed:
    ud2
"""]
    linker.append('.stop 0x63000000:{*(.stop)} .tls_setup 0x64000000:{*(.tls_setup)} .bridge 0x70000000:{*(.bridge)} }')
    (directory / 'reference.s').write_text('\n'.join(assembly))
    (directory / 'link.ld').write_text('\n'.join(linker))
    for args in (['as', '--32', 'reference.s', '-o', 'reference.o'],
                 ['ld', '-melf_i386', '-T', 'link.ld', 'reference.o', '-o', 'reference'],
                 ['c++', '-std=c++20', '-O2', str(OBSERVER), '-o', 'observer']):
        subprocess.run(args, cwd=directory, check=True)


def original_writes(writes, wide):
    # LiveSupport observes the two halves of a packed store separately.
    # Only merge adjacent halves of an actual 16-byte store at this PC.
    out = []
    it = iter(writes)
    for store in it:
        if store['instruction'] in wide:
            tail = next(it)
            if (store['instruction'] != tail['instruction'] or store['address'] + 8 != tail['address'] or
                    any(len(item[k]) != 16 for item in (store, tail) for k in ('before', 'written'))):
                raise ValueError('Unpaired LiveSupport packed store')
            store = dict(store, before=store['before'] + tail['before'], written=store['written'] + tail['written'])
        out.append(store)
    return out


def compare(directory, image, owners, data):
    rows = [json.loads(line) for line in data.splitlines()]
    # No expected instruction outcome, stop PC or callee result comes from
    # the candidate. The stops are the located call targets and real return.
    results = [row.pop('result') for row in rows]
    info, stops, wide = metadata(image, owners)
    # 111E53 SHL ECX,4 leaves AF architecturally undefined. The source
    # model clears AF on shifts. No instruction reads AF before CMP CX,-1
    # defines it in 1E3150. Pin both sides of that one call. The linked
    # runs below compare the complete return including every eflags bit.
    suffix = bytes.fromhex('c1e1048b4c0108528bd1e8ee120d00')
    child = bytes.fromhex('8b4c2404c1e91033c06683f9ff')
    if image.read(0x111e53, len(suffix)) != suffix or image.read(0x1e3150, len(child)) != child:
        raise ValueError('Changed 111E53 flag lifetime')
    for row in rows:
        row['stop_before_entries'] = [] if row['linked'] else stops[row['entry']]
    build(image, directory, rows)
    (directory / 'metadata.json').write_text(json.dumps(info))
    (directory / 'inputs.json').write_text(json.dumps(rows, separators=(',', ':')))
    subprocess.run(['./observer', './reference', 'metadata.json', 'inputs.json', 'observed.json'],
                   cwd=directory, check=True, timeout=90)
    proof = json.loads((directory / 'observed.json').read_text())
    if proof['instruction_patches'] or proof['supplied_original_outcomes']:
        raise ValueError('Physical replay compromised TU1.5 execution')
    counts = {name: dict(returns=0, child_entries=0) for name in owners}
    linked = {'111e00': 0, '116ab0': 0}
    undefined_af = []
    seen, stores = set(), 0
    for row, candidate, original in zip(rows, results, proof['cases'], strict=True):
        name = f"{row['entry']:x}"
        if not original['completed'] or not original['live_x87_unchanged'] or row['id'] != original['id']:
            raise ValueError('Missed LiveSupport physical boundary at ' + name)
        candidate['writes'] = original_writes(candidate['writes'], wide)
        for key, value in candidate.items():
            expected = original[key]
            if value == expected:
                continue
            if (key == 'boundary_eflags' and name == '111e00' and not row['linked'] and
                    original['stopped_at'] == 0x1e3150 and (value ^ expected) == 0x10 and not value & 0x10):
                undefined_af.append(dict(id=row['id'], native=value, hardware=expected))
                continue
            pair = (value, expected)
            if key in ('banks', 'writes'):
                pair = next(((a, b) for a, b in zip(value, expected) if a != b), (len(value), len(expected)))
            raise ValueError(f"Original mismatch at {name} case {row['id']} in {key}: {str(pair)[:700]}")
        if row['linked']:
            if original['stopped_at'] != STOP:
                raise ValueError('Incomplete linked animation return')
            linked[name] += 1
        else:
            counts[name]['returns' if original['stopped_at'] == STOP else 'child_entries'] += 1
        seen.update(original['executed_sites'])
        stores += len(original['writes'])
    if (not all(sum(c.values()) == 24 for c in counts.values()) or set(linked.values()) != {24} or
            not (set(stops) | set(ANIMATION)).issubset(seen)):
        raise ValueError('Incomplete physical LiveSupport replay')
    return dict(cases=len(rows), by_owner=counts, linked_animation_returns=linked,
                undefined_shift_af=dict(caller='111e53', child='1e3150', next_defined='1e3159',
                                        count=len(undefined_af), differences=undefined_af),
                sites=len(seen), original_instructions=proof['original_instructions'],
                writes=stores, candidate_sha256=hashlib.sha256(data.encode()).hexdigest(),
                physical_sha256=hashlib.sha256((directory / 'observed.json').read_bytes()).hexdigest(),
                metadata_sha256=hashlib.sha256((directory / 'metadata.json').read_bytes()).hexdigest(),
                owners=info['owners'])
