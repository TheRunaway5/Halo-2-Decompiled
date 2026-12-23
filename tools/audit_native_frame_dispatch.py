#!/usr/bin/env python3
"""Join required World entries to original TU1.5 calls and flag potential stack inputs.

Run with tools/run_test.py and the project's Capstone environment. The counts are
real host dispatcher visits. The instruction and argument hints describe the
original image, not operations necessarily performed by the current host.
"""
import argparse
from collections import Counter
import hashlib
import json
import os
from pathlib import Path
import re

from capstone import CS_AC_READ
from native_frame_return_uses import ReturnUses, lane_review
from native_execution_report import (GP_ORDER, decoded_dispatch_links, observe_stack,
                                     register_bytes, register_counts, stack_report,
                                     summarize_dispatch_links)

from analyze_call_site_liveness_tu15 import Image, PIN, X
from research_mp_sandbox_update_functions import NEW_DEFAULT

ROOT = Path(__file__).resolve().parents[1]
UNITS = ('src/physics/runtime/physics_world_runtime_generated.cpp',
         'src/gameplay/units/source_damage_delivery_runtime_generated.cpp')
PHASES = {'command', 'display', 'effects', 'late', 'move', 'placement', 'update'}
# The entry blocks at 179230 and 1D65A0 reach 131 and 141 instructions.
BLOCK_LIMIT = 256


def digest(path):
    with path.open('rb') as stream:
        return hashlib.file_digest(stream, 'sha256').hexdigest()


def remaps():
    # Both owners report the canonical (pre-update) site to the dispatcher
    # while the instruction cursor sees the selected TU1.5 instruction.
    result = {}
    for unit in UNITS:
        text = (ROOT / unit).read_text()
        for a, b in re.findall(r'(?:world|damage)_observation_pc\(0x([0-9a-f]+)u,0x([0-9a-f]+)u', text):
            site, selected = int(a, 16), int(b, 16)
            if result.setdefault(site, selected) != selected:
                raise ValueError(f'Conflicting instruction mappings at {site:#x}')
    return result


def resolve(image, mapping, site, target, tail):
    if site == target and not tail:
        # The engine also uses the target itself when entering an owner.
        return None, 'entry'
    candidates = []
    for pc in dict.fromkeys((mapping.get(site, site), site)):
        try:
            insn = image.insn(pc)
        except (KeyError, StopIteration):
            continue
        if insn.mnemonic != ('jmp' if tail else 'call'):
            continue
        operand = insn.operands[0]
        if operand.type == X.X86_OP_IMM:
            if operand.imm == target:
                return pc, 'direct'
        elif operand.type in (X.X86_OP_REG, X.X86_OP_MEM):
            candidates.append(pc)
    if len(candidates) == 1:
        return candidates[0], 'indirect'
    raise ValueError(f'Unresolved or ambiguous transfer {site:#x} -> {target:#x}, tail={tail}')


def original_reads(op):
    """Return explicit reads, accounting for disassembler operand direction errors."""
    # Memory forms of TEST only read the operand. Some releases report
    # TEST [esp+...],reg as a write. FST/FIST and status saves go the other way.
    if op.mnemonic in ('lea', 'fstp', 'fst', 'fist', 'fistp', 'fisttp', 'fnstcw', 'fnstsw',
                       'fstcw', 'fstsw', 'fnstenv', 'fnsave', 'stmxcsr'):
        return []
    return [operand for operand in op.operands if operand.type == X.X86_OP_MEM
            and (op.mnemonic == 'test' or operand.access & CS_AC_READ)]


def cursor_kind(image, targets, row):
    """What does the recorded PC actually say about this address?"""
    site, target, tail, cursor, offset, width, kind, count = row
    if kind == 1:
        return 'view'
    if cursor == site and (site != target or tail):
        return 'transfer_pc'
    try:
        op = image.insn(cursor)
    except (KeyError, StopIteration):
        return 'unknown_pc'
    if op.mnemonic == 'ret':
        return 'ret_word' if offset == 0 and width == 4 else 'other_at_ret'
    reads = original_reads(op)
    if not reads:
        return 'no_explicit_read'
    if (cursor, offset, width) in targets[target]['original_block_reads']:
        return 'entry_block_slot'
    operands = [a.mem for a in reads if a.size == width]
    if not operands:
        return 'different_width'
    if len(operands) != 1:
        return 'multiple_operands'
    # Outside the known entry prefix EBP can point at a record and an
    # indexed ESP operand may belong to a child or to another caller.
    base = operands[0].base
    if base == X.X86_REG_ESP:
        return 'esp_relative'
    if base == X.X86_REG_EBP:
        return 'ebp_relative'
    return 'other_address'


def join_operands(image, targets, transfers, report):
    """Reconcile every address group with its independent per-route count."""
    if 'stack_operands' not in report:
        return {}
    table = report['stack_operands']
    counts = {}
    classes = []
    by_route = Counter()
    for row in table['rows']:
        category = cursor_kind(image, targets, row)
        field = ('return_' if row[4] < 4 else 'near_') + table['kinds'][row[6]]
        counts.setdefault(field, Counter())[category] += row[7]
        by_route[tuple(row[:3]), field] += row[7]
        classes.append(category)
    accesses = report['stack_accesses']
    expected = {tuple(row[:3]): dict(zip(accesses['fields'], row, strict=True))
                for row in accesses['rows']}
    if len(expected) != len(accesses['rows']):
        raise ValueError('Duplicate access route')
    if any(key not in expected for key, _ in by_route):
        raise ValueError('Unknown operand route')
    routes, visits = Counter(), Counter()
    forms = [('return_' + name, 'near_' + name) for name in table['kinds']]
    for site, target, tail, entries, _, _ in transfers:
        key = (site, target, tail)
        route = expected.pop(key, None)
        if route is None or route['entries'] != entries or any(
                by_route[key, field] != route[field] for pair in forms for field in pair):
            raise ValueError(f'Operand mismatch on {site:#x} to {target:#x}')
        if route['measured'] != entries:
            label = 'partial_coverage'
        elif route['near_reads'] or route.get('near_scalars', 0):
            label = 'near_reads_or_scalars'
        elif route['near_views']:
            label = 'near_views_only'
        elif any(route[field] for field, _ in forms):
            label = 'return_region_only'
        else:
            label = 'no_sample'
        routes[label] += 1
        visits[label] += entries
    if expected or any(counts.get(field, Counter()).total() != accesses['totals'].get(field, 0)
                       for pair in forms for field in pair):
        raise ValueError('Unmatched stack transfer or operand total')
    return dict(operand_review=dict(
        scope='Classes correspond in order to stack_operands.rows. The recorded PC can still name the caller '
              'or a prior instruction. The entry block requires an exact PC, stack displacement and size. '
              'No address class establishes argument ownership. Views are grants. Uninstrumented pointer loads are excluded. '
              'Route counts group all visits to each site by whether any visit had a nearby access.',
        route_counts=routes, visits_by_route=visits, totals=counts, classes=classes))


def prefix(image, target):
    """Inspect only the first straight-line block, before a child, branch or return."""
    offsets = {X.X86_REG_ESP: 0}
    stack = []
    cursor = target
    for _ in range(BLOCK_LIMIT):
        op = image.insn(cursor)
        if op.mnemonic in ('call', 'ret', 'jmp', 'int3') or op.mnemonic.startswith(('j', 'loop')):
            return stack, op.mnemonic
        operands = op.operands
        for operand in original_reads(op):
            mem = operand.mem
            if mem.index or mem.segment or mem.base not in offsets:
                continue
            relative = offsets[mem.base] + mem.disp
            if relative >= 4:
                stack.append((cursor, relative, operand.size))
        _, writes = op.regs_access()
        new = {}
        if op.mnemonic in ('push', 'pop', 'pushfd', 'popfd') and X.X86_REG_ESP in offsets:
            delta = 2 if 0x66 in op.prefix else 4
            new[X.X86_REG_ESP] = offsets[X.X86_REG_ESP] + (-delta if op.mnemonic.startswith('push') else delta)
            if op.mnemonic == 'pop' and operands[0].type == X.X86_OP_REG and operands[0].reg == X.X86_REG_ESP:
                del new[X.X86_REG_ESP]
        elif len(operands) == 2 and operands[0].type == X.X86_OP_REG:
            dst, src = operands[0].reg, operands[1]
            if dst in (X.X86_REG_ESP, X.X86_REG_EBP):
                if op.mnemonic == 'mov' and src.type == X.X86_OP_REG and src.reg in offsets:
                    new[dst] = offsets[src.reg]
                elif op.mnemonic == 'lea' and src.type == X.X86_OP_MEM and src.mem.base in offsets and not src.mem.index:
                    new[dst] = offsets[src.mem.base] + src.mem.disp
                elif op.mnemonic in ('add', 'sub') and dst in offsets and src.type == X.X86_OP_IMM:
                    new[dst] = offsets[dst] + (src.imm if op.mnemonic == 'add' else -src.imm)
        for reg in writes:
            offsets.pop(reg, None)
        offsets.update(new)
        cursor += op.size
    return stack, 'limit'


# Explicit saves must stay separate. PUSH can also pass an argument to
# another owner. Neither that case nor a store through a pointer establishes
# the original source-level calling convention by itself.
GP_NAMES = ('eax', 'ecx', 'edx', 'ebx', 'ebp', 'esi', 'edi')
GP_PARTS = {name: (name, 15) for name in GP_NAMES}
GP_PARTS.update({name[1:]: (name, 3) for name in GP_NAMES})
for _name in GP_NAMES[:4]:
    GP_PARTS[_name[1] + 'l'] = _name, 1
    GP_PARTS[_name[1] + 'h'] = _name, 2


def register_block(image, start):
    """Read-before-write evidence in the first basic block of the original image."""
    live = dict.fromkeys(GP_NAMES, 15)
    state = ReturnUses()
    operand_masks = [0, 0]
    first = {}
    pc = start
    stop = 'limit'
    for _ in range(BLOCK_LIMIT):
        op = image.insn(pc)
        m, args = op.mnemonic, op.operands
        state.accept(op)
        branch = m in ('call', 'jmp', 'ret', 'int3') or m.startswith(('j', 'loop'))

        def note(reg, kind):
            part = GP_PARTS.get(op.reg_name(reg))
            if part and (mask := part[1] & live[part[0]]):
                first.setdefault((part[0], kind), [pc, mask])
                operand_masks[int(kind == 'push')] |= mask << (4 * GP_ORDER.index(part[0]))

        # Some decoders omit the register input on TEST [memory], reg.
        # Index and base reads also precede an aliased destination write.
        reads, writes = op.regs_access()
        same = (len(args) == 2 and args[0].type == args[1].type == X.X86_OP_REG
                and args[0].reg == args[1].reg)
        if same and m in ('mov', 'xchg'):
            pc += op.size
            continue
        if m == 'lea' and len(args) == 2 and args[1].type == X.X86_OP_MEM:
            address = args[1].mem
            if args[0].reg == address.base and not address.disp and not address.index:
                pc += op.size
                continue
        cleared = same and m in ('xor', 'sub', 'sbb', 'cmp')
        if m in ('or', 'and') and len(args) == 2 and args[0].type == X.X86_OP_REG and args[1].type == X.X86_OP_IMM:
            mask = (1 << (8 * args[0].size)) - 1
            cleared = (args[1].imm & mask) == (mask if m == 'or' else 0)
        addresses = set()
        for arg in args:
            if arg.type == X.X86_OP_MEM and m != 'nop':
                for reg in (arg.mem.base, arg.mem.index):
                    if reg:
                        addresses.add(reg)
                        note(reg, 'address')
        if not cleared:
            kind = 'push' if m.startswith('push') else 'target' if m in ('jmp', 'call') else 'value'
            explicit = {arg.reg for arg in args if arg.type == X.X86_OP_REG and
                        (arg.access & CS_AC_READ or m == 'test')}
            for reg in sorted((set(reads) - addresses) | explicit):
                note(reg, kind)
        if branch:
            stop = m
            break
        # A conditional write does not guarantee the incoming value is dead.
        if not m.startswith(('cmov', 'cmpxchg')):
            for reg in writes:
                part = GP_PARTS.get(op.reg_name(reg))
                if part:
                    live[part[0]] &= ~part[1]
        pc += op.size
    return dict(stop=stop, operand_masks=operand_masks,
                state_masks=dict(state.reads), state_reads=state.sites,
                uses=[[name, kind, at, mask] for (name, kind), (at, mask) in sorted(first.items())])


def register_byte_review(changes, transfers, rows, blocks):
    """Join correlated GP deltas to byte reads on ordinary returns, without double counting."""
    if 'byte_rows' not in changes and 'byte_fields' not in changes:
        return {}
    calls = {(site, target, tail): n for site, target, tail, n, *_ in transfers}
    counts = register_counts(dict(register_fields=changes['fields'], register_rows=changes['rows']), calls)
    masks = register_bytes(changes, counts, '')
    by_call = {}
    for (site, target, tail, mask, unwound), n in masks.items():
        by_call.setdefault((site, target, tail), []).append((mask, unwound, n))
    totals = Counter()
    matches = []
    for (site, target, tail, n, *_), (_, resume, _, _) in zip(transfers, rows, strict=True):
        reads, pushes = blocks[resume]['operand_masks'] if resume is not None else (0, 0)
        group = Counter()
        for mask, unwound, count in by_call.pop((site, target, tail)):
            if unwound:
                kind = 'unwound'
            elif resume is None:
                kind = 'tail' if tail else 'entry'
            elif mask & reads:
                kind = 'used_bytes_changed'
            elif mask & pushes:
                kind = 'pushed_bytes_changed'
            else:
                kind = 'no_matching_change'
            group[kind] += count
        if sum(group.values()) != n:
            raise ValueError('Incomplete register byte review')
        totals.update(group)
        matches.append(dict(group))
    if by_call:
        raise ValueError('Unexpected register byte events')
    return dict(bytes_by_return=totals, byte_rows=matches,
                **lane_review(changes, counts, masks, transfers, rows, blocks),
                byte_scope='One row per transfer. The mask pairs in blocks combine GP bytes read as operands '
                           'and as explicit pushes, in that order. Changed operands take priority over pushes. '
                           'Masks exclude ESP. Only the first original block is considered. A changed byte '
                           'at a possible read does not establish a corresponding host read.')


def register_review(image, transfers, measured):
    changes = measured.get('register_changes')
    if not changes:
        return {}
    blocks = {}
    by_site = {tuple(row[:3]): dict(zip(changes['fields'], row, strict=True)) for row in changes['rows']}
    if len(by_site) != len(changes['rows']):
        raise ValueError('Duplicate register transfer')

    def block(pc):
        if pc not in blocks:
            blocks[pc] = register_block(image, pc)
            if blocks[pc]['stop'] == 'limit':
                raise ValueError(f'Incomplete register block at {pc:#x}')
        return blocks[pc]['uses']

    rows = []
    inputs, returns = Counter(), Counter()
    for site, target, tail, count, pc, _ in transfers:
        row = by_site.pop((site, target, tail), None)
        if not row or row['measured'] != count:
            raise ValueError('Incomplete register coverage')
        uses = block(target)
        label = ('value_or_address' if any(kind != 'push' for _, kind, *_ in uses)
                 else 'push_only' if uses else 'no_gp_evidence')
        inputs[label] += count
        resume = pc + image.insn(pc).size if pc is not None and not tail else None
        if resume is not None:
            registers = {name for name, *_ in block(resume)}
            changed = {name: row[name] for name in sorted(registers) if row[name]}
            after = 'possibly_consumed' if changed else 'no_overlap'
        else:
            changed = {}
            after = 'tail' if tail else 'entry'
        returns[after] += count
        rows.append([label, resume, after, changed])
    if by_site:
        raise ValueError('Unexpected register transfer')
    return dict(register_review=dict(
        scope='Rows follow transfers. GP excludes ESP. Each block shows the first potential use per kind '
              'before a definite definition, stopping at the first branch, call or return. Byte masks use '
              'bit 0 for AL and bit 1 for AH. Explicit pushes are separate. Possible overlap uses whole '
              'register change counts including nested work and unwinds. It does not prove byte use, '
              'source-level arguments, host reads or liveness after a control transfer.',
        fields=['input_evidence', 'resume_pc', 'caller_evidence', 'possible_output_counts'],
        use_fields=['register', 'kind', 'pc', 'live_byte_mask'], visits_by_input=inputs,
        **register_byte_review(changes, transfers, rows, blocks),
        visits_by_return=returns, rows=rows, blocks={hex(pc): block for pc, block in sorted(blocks.items())}))


def verified_calls(frame):
    if not (frame['passed'] and set(frame['active_phases']) == PHASES and
            not frame['translated_statements'] and not frame['unmarked']['literal_statements']):
        raise ValueError('Expected a complete matched native frame interval')
    recorded = frame['required_calls']
    owners = frame['owner_boundaries']
    expected = sum(row[owners['fields'].index('entries')] for row in owners['rows']
                   if row[owners['fields'].index('symbol')] == 'required_entry_original')
    routes = Counter()
    if recorded['fields'] != ['site', 'target', 'tail', 'entries']:
        raise ValueError('Unexpected required dispatch columns')
    for row in recorded['rows']:
        site, target, tail, count = row
        if (not all(type(value) is int for value in row) or tail not in (0, 1)
                or not min(site, target, count) > 0 or max(site, target) >= 1 << 32
                or (site, target, tail) in routes):
            raise ValueError('Invalid required dispatch row')
        routes[site, target, tail] = count
    if not expected == recorded['entries'] == routes.total():
        raise ValueError('Site counts differ from owner entry count')
    return routes


def audit(paths, xbe):
    image = Image(xbe)
    if hashlib.sha256(image.data).hexdigest() != PIN:
        raise ValueError('Expected the pinned TU1.5 image')
    mapping = remaps()
    sites, cases, inputs, reports = Counter(), set(), {}, {}
    linked, links = None, Counter()
    stack = dict(totals=Counter())
    for path in paths:
        raw = path.read_bytes()
        data = json.loads(raw)
        if not (data['passed'] and data['inputs_unchanged'] and data['require_native_execution']
                and data['require_native_frame'] and data['cases']
                and set(data['requested']) == set(data['cases'])):
            raise ValueError(f'Incomplete measured routes in {path.name}')
        if path.name in reports:
            raise ValueError('Duplicate report name')
        reports[path.name] = hashlib.sha256(raw).hexdigest()
        for key, value in data['input_sha256'].items():
            if inputs.setdefault(key, value) != value:
                raise ValueError(f'Changed input {key}')
        for name, case in data['cases'].items():
            if not case['passed'] or name in cases or not all(case['matches'].values()):
                raise ValueError(f'Duplicate or failed case {name}')
            cases.add(name)
            frame = case['runs'][-1]['execution']['frame_loop']
            calls = verified_calls(frame)
            if linked is None:
                linked = 'dispatch_links' in frame
            if linked != ('dispatch_links' in frame):
                raise ValueError('Mixed dispatcher identity coverage')
            if linked:
                links.update(decoded_dispatch_links(frame, calls))
            observe_stack(frame, calls, stack)
            sites.update(calls)
    targets, transfers, visits, kinds = {}, [], Counter(), Counter()
    for (site, target, tail), count in sites.most_common():
        pc, kind = resolve(image, mapping, site, target, tail)
        if target not in targets:
            reads, stop = prefix(image, target)
            targets[target] = dict(original_block_reads=reads, stopped_at=stop)
        label = kind + ('_tail' if tail else '_call') if pc is not None else kind
        for key in (label, 'all'):
            kinds[key] += 1
            visits[key] += count
        if pc is not None and pc != site:
            kinds['mapped'] += 1
            visits['mapped'] += count
        if targets[target]['original_block_reads']:
            kinds['original_stack_candidate'] += 1
            visits['original_stack_candidate'] += count
        transfers.append([site, target, tail, count, pc, kind])
    measured = stack_report(sites, stack)
    return dict(passed=True, reports=reports, cases=len(cases), image_sha256=PIN,
                audit_sha256=digest(Path(__file__)),
                operand_audit_sha256=digest(Path(__file__).with_name('native_frame_return_uses.py')),
                units={path: digest(ROOT / path) for path in UNITS}, sites=kinds, visits=visits,
                fields=['site', 'target', 'tail', 'entries', 'original_pc', 'kind'], transfers=transfers,
                targets={hex(t): row for t, row in sorted(targets.items())},
                read_fields=['pc', 'offset_from_entry_esp', 'bytes'],
                limits=['Only measured shared dispatcher sites. Same-address entries have no assumed caller.',
                        'Indirect targets come from runtime observations. Direct targets match original instructions.',
                        'Reads in the original initial block are candidates for source review. They do not prove '
                        'argument transport in the host or exclude later or aliased reads.'],
                retained_large_artifacts=[], **measured, **join_operands(image, targets, transfers, measured),
                **({'dispatch_links': summarize_dispatch_links(links)} if linked else {}),
                **register_review(image, transfers, measured))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('routes', type=Path, nargs='+')
    parser.add_argument('--xbe', type=Path, default=NEW_DEFAULT)
    parser.add_argument('--report', type=Path, required=True)
    args = parser.parse_args()
    if not os.environ.get('HALO2_TEST_SCRATCH'):
        parser.error('Use tools/run_test.py')
    result = audit(args.routes, args.xbe)
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(result, separators=(',', ':')) + '\n')
    print(json.dumps({key: result[key] for key in ('cases', 'sites', 'visits')}))


if __name__ == '__main__':
    main()
