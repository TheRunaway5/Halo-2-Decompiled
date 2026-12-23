"""Differential validation of fixed-image TU1.5 World updates."""

import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import subprocess
import tempfile

import native_physics_wake_replacements as wake
import native_tu15_sse_test_oracle as sse
import specialize_native_operands as operands
import validate_native_physics_wake_tu15 as frames

ROOT = frames.ROOT


def memory_arithmetic(source, image, sites, expected):
    # Verify the original displacement and base. Address the same value
    # through host memory with an explicit destination for NaN payloads.
    def replace(match):
        pc, left, operation, right, offset, base = match.groups()
        assert pc not in sites and left == right
        lane = int(left)
        operand = int(offset, 16)
        raw = bytes.fromhex('f30f59' if operation == 'mul' else 'f30f58')
        if base is None:
            raw += bytes([8 * lane + 5]) + operand.to_bytes(4, 'little')
        else:
            raw += bytes([0x40 + 8 * lane + int(base)])
            if base == '4':
                raw += b'\x24'
            raw += operand.to_bytes(1, 'little', signed=True)
        assert image.read(int(pc, 16), len(raw)) == raw, pc
        sites[pc] = raw.hex()
        address = offset + 'u' + (f'+s.gp[{base}]' if base is not None else '')
        return (match[0].split(' s.xmm', 1)[0] + f' {{const auto rhs=r(s.memory,{address},4);'
                f' asm volatile("{operation}ss %1,%0" : "+x"(s.xmm[{lane}]) : "m"(rhs));}}')

    changed, count = re.subn(
        r'instruction\(0x([0-9a-f]+)u\);\} s.xmm\[(\d)\]=_mm_(mul|add)_ss'
        r'\(s.xmm\[(\d)\],_mm_set_ss\(f\(r\(s.memory,\((0x[a-f0-9]+)u(?:\+s.gp\[(\d)\])?\),4\)\)\)\);',
        replace, source)
    assert count == expected, (count, expected)
    return changed


def provider_prefix(binding, path, entry):
    if path == getattr(binding, 'GAMEPLAY', None) and hasattr(binding, 'gameplay_prefix'):
        return binding.gameplay_prefix('WorldState', entry)
    return binding.prefix('WorldState', entry)


def check_prepared(binding_module, path, text, bodies):
    """Pin compiler input after operand folding and before grouping adjacent pops."""
    mapping = operands.MAPPING.search(text)
    pairs = dict(operands.CASE.findall(mapping['cases']))

    def fold(match):
        address, image = match.groups()
        if address not in pairs:
            return match[0]
        if address == pairs[address]:
            return address + 'u'
        return f'({image}==SourcePhysicsContactImage::MapPack11?{address}u:{pairs[address]}u)'

    edits = []
    for entry, raw in bodies.items():
        specialized = operands.INSTRUCTION.sub(r's.instruction_literal(\1);', operands.CALL.sub(fold, raw))
        assert binding_module.PROVIDERS[path][1][entry][1] == hashlib.sha256(specialized.encode()).hexdigest(), entry
        begin = text.index(raw)
        edits.append((begin, begin + len(raw), specialized))
    parts, cursor = [], 0
    for begin, end, specialized in sorted(edits):
        parts.extend((text[cursor:begin], specialized))
        cursor = end
    prepared = ''.join(parts) + text[cursor:]
    installed, owners = binding_module.install(text, prepared)
    assert owners == list(bodies)
    for entry, raw in bodies.items():
        replaced = wake.body(installed, 'WorldState', entry)[0]
        assert replaced == raw.split('{', 1)[0] + '{' + provider_prefix(binding_module, path, entry) + '\n}'


def make_fixture(binding, units, image, arithmetic, operations, prepare=None):
    content = []
    # Two callers can contain the same routine. Verify each against the
    # physical instructions separately and require identical operand maps.
    verified_arithmetic = {}
    for path, unit in units.items():
        text = (ROOT / path).read_text()
        generated, entries = binding.install(text, text)
        assert entries == list(binding.PROVIDERS[path][1])
        assert binding.install(text, generated) == (generated, [])
        route = re.search(r'^std::uint32_t selected\([^\n]+', text, re.M)[0]
        bodies = {entry: wake.body(text, 'WorldState', entry)[0] for entry in entries}
        check_prepared(binding, path, text, bodies)
        content.append('namespace ' + unit + ' {')
        if any('canonical_branch(' in body for body in bodies.values()):
            content.append(re.search(r'^std::uint32_t canonical_branch\([^\n]+', text, re.M)[0])
        operands = sorted(set(re.findall(r'selected\(0x([a-f0-9]+)u', ''.join(bodies.values()))))
        if operands:
            cases = re.findall(r'case 0x(?:' + '|'.join(operands) + r')u:return 0x[a-f0-9]+u;', route)
            assert len(cases) == len(operands)
            content.append('Word selected(Word p,SourcePhysicsContactImage) {switch(p){' +
                           ''.join(cases) + '} throw std::runtime_error("Unknown operand address");}')
        for entry in entries:
            content.append(f'static void run_{entry}(WorldState &);')
            content.append(f'void update_{entry}(WorldState &);')
        for entry, raw in bodies.items():
            prefix = provider_prefix(binding, path, entry)
            installed = wake.body(generated, 'WorldState', entry)[0]
            assert installed == raw.split('{', 1)[0] + '{' + prefix + '\n}'
            # Compare whole parent paths through the newly bound children.
            for key in entries:
                prefix = prefix.replace(f'run_{key}', f'update_{key}')
            reference = raw
            sites = {}
            if entry in operations:
                reference = sse.original_arithmetic(raw, image, sites, operations[entry])
            if prepare:
                reference = prepare(entry, reference, image, sites)
            if entry in verified_arithmetic:
                assert verified_arithmetic[entry] == sites, (path, entry)
            else:
                assert arithmetic.keys().isdisjoint(sites), (path, entry)
                verified_arithmetic[entry] = sites
                arithmetic.update(sites)
            content += [reference, f'void update_{entry}(WorldState &s) {{' + prefix +
                        '\n}']
            damaged = text.replace(raw, raw.replace('&s)', '&s )', 1))
            assert damaged != text and binding.install(damaged, damaged) == (damaged, [])
            assert binding.install(text, damaged) == (damaged, [])
        changed = text.replace(route, route + ' ', 1)
        assert binding.install(changed, changed) == (changed, [])
        assert binding.install(text, changed) == (changed, [])
        wrong_image = text.replace('constexpr auto image=SourcePhysicsContactImage::TitleUpdate15;',
                                   'constexpr auto image=SourcePhysicsContactImage::MapPack11;')
        assert wrong_image != text and binding.install(wrong_image, wrong_image) == (wrong_image, [])
        assert binding.install(text, wrong_image) == (wrong_image, [])
        content.append('}')
    return '\n'.join(content)


def _bindings(directory, units, entries, state):
    verified = {}
    for path in units:
        cpp = directory / Path(path).relative_to('src')
        receipt = json.loads(cpp.with_suffix('.operands.json').read_text())
        assert receipt['canonical_sha256'] == hashlib.sha256((ROOT / path).read_bytes()).hexdigest()
        assert receipt['specialized_sha256'] == hashlib.sha256(cpp.read_bytes()).hexdigest()
        content = cpp.read_text()
        expected = entries(path)
        for entry, wrapper in expected.items():
            assert wrapper == wake.body(content, state, entry)[0], (path, entry)
            assert (entry in receipt.get('native_spatial_owners', []) or
                    entry in receipt.get('native_frame_owners', {})), (path, entry)
        verified[path] = dict(sha256=receipt['specialized_sha256'], entries=list(expected))
    return verified


def validate(description, script, test, binding, units, code, sites, mutation, *,
             constants=(), headers=(), operations=None, prepare=None, custom=None, entries=None,
             state='WorldState'):
    """Check authenticated code, both dispatch modes, faults and an optional bad store."""
    if not __debug__:
        raise RuntimeError('Validation requires Python assertions')
    parser = argparse.ArgumentParser(description=description)
    parser.add_argument('--cases', type=int, default=4096)
    parser.add_argument('--xbe', type=Path, required=True)
    parser.add_argument('--negative-control', action='store_true')
    parser.add_argument('--sanitize', action='store_true')
    parser.add_argument('--compiler', default=os.environ.get('CXX', 'c++'))
    parser.add_argument('--native-operands', type=Path, help='Check the actual CMake compiler inputs and receipts')
    parser.add_argument('--report', type=Path)
    args = parser.parse_args()
    if args.cases < 2:
        parser.error('At least two cases are needed')
    dependencies = [Path(script), Path(__file__), ROOT / test, ROOT / 'src' / mutation[0],
                    ROOT / 'tools/native_world_update_queries_replacements.py',
                    ROOT / 'cmake/NativeOperandSpecialization.cmake',
                    *(ROOT / path for path in (*units, *headers)),
                    *(Path(mod.__file__) for mod in (frames, binding, sse, wake, operands))]

    def inputs():
        return frames.inputs() | {str(p.relative_to(ROOT)): hashlib.sha256(p.read_bytes()).hexdigest()
                                  for p in dependencies}

    before = inputs()
    image = sse.authenticated_image(args.xbe)
    for pc, value in constants:
        b = bytes.fromhex(value)
        assert image.read(pc, len(b)) == b, hex(pc)
    for entry, ranges in code.items():
        if isinstance(ranges, str):
            b = bytes.fromhex(ranges)
            assert image.read(int(entry, 16), len(b)) == b, entry
            continue
        assert ranges[0][0] == int(entry, 16)
        for first, size, digest in ranges:
            assert hashlib.sha256(image.read(first, size)).hexdigest() == digest, entry
    arithmetic = {}
    if custom:
        original = custom(image, arithmetic)
    else:
        assert set(code) == set(binding.CALLS)
        original = make_fixture(binding, units, image, arithmetic, operations or {}, prepare)

        def entries(path):
            return {k: f'static void run_{k}(WorldState &s) {{' + provider_prefix(binding, path, k) + '\n}'
                    for k in binding.PROVIDERS[path][1]}

    checked = _bindings(args.native_operands, units, entries, state) if args.native_operands else {}
    flags = ['-std=c++20', '-O2', '-fno-fast-math', '-ffp-contract=off', '-frounding-math', '-Wno-ignored-attributes']
    if args.sanitize:
        flags += ['-fsanitize=address,undefined', '-fno-sanitize-recover=all', '-fno-omit-frame-pointer']
    with tempfile.TemporaryDirectory(dir=os.environ['HALO2_TEST_SCRATCH']) as private:
        scratch = Path(private)
        (scratch / 'observed.inc').write_text(original)
        # This directory is also a C++ include root. Keep the executable
        # distinct from the standard <compare> header on subsequent compiles.
        binary = scratch / 'tu15-frame-check'
        command = [args.compiler, *flags, '-I' + str(scratch), '-Iinclude', '-Isrc', str(test), '-o', str(binary)]
        subprocess.run(command, cwd=ROOT, check=True)
        result = json.loads(subprocess.check_output([str(binary), str(args.cases)], text=True, cwd=scratch))
        if args.negative_control:
            relative, needle, changed = mutation
            copy = scratch / relative
            copy.parent.mkdir(parents=True)
            text = (ROOT / 'src' / relative).read_text()
            assert changed != needle and text.count(needle) == 1
            copy.write_text(text.replace(needle, changed))
            subprocess.run(command, cwd=ROOT, check=True)
            rejected = subprocess.run([str(binary), '128'], cwd=scratch, capture_output=True, text=True)
            assert rejected.returncode and 'mismatch' in rejected.stderr, rejected.stderr[:500]
            result['rejected_changed_store'] = True
    assert before == inputs()
    assert result['compared'] >= args.cases * 2 * sum(len(entries(path)) for path in units)
    assert result['faults'] and result['children']
    if args.cases >= 512:
        assert result['sites'] == sites, result
    if args.report:
        args.report.write_text(json.dumps(dict(inputs=before, cases=args.cases, compiler=args.compiler, flags=flags,
                                               result=result, image=sse.IMAGE_SHA256, instructions=code,
                                               arithmetic=arithmetic, bindings=checked), indent=2) + '\n')
    print(result)
