#!/usr/bin/env python3
"""Partition emitted native bodies for bounded-memory C++ compilation.

The generator's canonical source stays unchanged. Only C++ linkage changes:
one named detail namespace shares the state type, inline helpers share their
ODR state, and each recovered body has exactly one definition. Every byte
inside each body is checked against the canonical input before publication.
"""
import argparse
import hashlib
import json
import locale
import os
from pathlib import Path
import re


BODY_HEADER = r'^static void (run_[0-9a-f]+)\(WorldState &s\) \{\n'
BODY_START = re.compile(BODY_HEADER, re.M)
BODY = re.compile(BODY_HEADER +
    r'.*?^throw std::runtime_error\("Original solver fell outside authenticated CFG"\);\n}\n',
    re.M | re.S)
ACCOUNTED_NATIVE_WRAPPER_PROLOGUE = (
    r'static ::halo2::execution_accounting::Counter halo2_execution_counter_8ef3'
    r'\{&::halo2::execution_accounting::unit_[0-9a-f]{32},"[0-9a-f]+",0u,0u\};\n'
    r'::halo2::execution_accounting::Scope halo2_execution_scope_8ef3'
    r'\{halo2_execution_counter_8ef3,::halo2::execution_accounting::runtime_image\(s\)\};\n\n'
)
WEAPON_ACTIVITY_PROVIDER = (
    r'    auto provider = \[\]\(WorldState &value, std::uint32_t target, std::uint32_t site\) \{\n'
    r'        dispatch\(value, target, site, false\);\n'
    r'    \};\n'
    r'    halo2::native_tu15_weapon_player_activity::Activity\{s, provider\}\.'
)
NATIVE_WRAPPER = re.compile(
    BODY_HEADER + rf'(?:{ACCOUNTED_NATIVE_WRAPPER_PROLOGUE})?'
    rf'(?:    halo2::native_|{WEAPON_ACTIVITY_PROVIDER}).*?^}}\n',
    re.M | re.S)
HELPER = re.compile(
    r'^(?=(?:long double|__m128|void|float|double|bool|unsigned|int|(?:\w+::)+\w+)'
    r'\s+\w+\([^;\n]*\)\s*\{)',
    re.M)
NON_CODE = re.compile(
    r'//[^\n]*|/\*.*?\*/|(?:u8|u|U|L)?R"(?P<delimiter>[^\s()\\]{0,16})\('
    r'.*?\)(?P=delimiter)"|"(?:\\.|[^"\\])*"|\'(?:\\.|[^\'\\])*\'', re.S)
DIRECTIVE = re.compile(r'^[ \t]*#', re.M)
DIRECTIVE_TAIL = re.compile(r'(?:[^\n]*\\\r?\n)*[^\n]*')
STATIC_STATE = re.compile(
    r'^[ \t]*(?:static (?!void (?:run_[0-9a-f]+|dispatch)\()|thread_local )', re.M)


def namespace_static_state(prefix):
    """Find unowned state without mistaking an inline helper's local static.

    Accounting may embed an inline header before the generated namespace. Its
    function-local counters keep one ODR identity across partitions, just like
    local statics in the generated inline helpers. Namespace variables still
    require an explicit owner, including inside nested/indented namespaces.
    """
    blank = lambda match: re.sub(r'[^\n]', ' ', match[0])
    mask = NON_CODE.sub(blank, prefix)
    # Locate visible # tokens after masking comments/strings, but determine
    # continuations from the original bytes. A continued string in a macro
    # must not erase the backslash that owns the following directive line.
    for directive in reversed(list(DIRECTIVE.finditer(mask))):
        end = DIRECTIVE_TAIL.match(prefix, directive.end()).end()
        mask = mask[:directive.start()] + re.sub(r'[^\n]', ' ', prefix[directive.start():end]) + mask[end:]
    candidates = {match.start(): match for match in STATIC_STATE.finditer(mask)}
    scopes = []
    boundary = 0
    for index, char in enumerate(mask):
        if index in candidates and all(scopes):
            return candidates[index]
        if char == '{':
            statement = mask[boundary:index]
            namespace = bool(re.search(r'\bnamespace(?:\s+[A-Za-z_]\w*(?:::\w+)*)?\s*$', statement))
            linkage = bool(re.search(r'\bextern\s*$', statement))
            scopes.append(namespace or linkage)
            boundary = index + 1
        elif char == '}':
            if scopes:
                scopes.pop()
            boundary = index + 1
        elif char == ';':
            boundary = index + 1
    return None


def sha(value):
    return hashlib.sha256(value.encode()).hexdigest()


def write_if_changed(path, value):
    # Preserve source/header mtimes when only another recovered body changed.
    # Comparing bytes also preserves the platform's existing write_text output.
    encoded = value.replace('\n', os.linesep).encode(locale.getpreferredencoding(False))
    if path.exists() and path.read_bytes() == encoded:
        return
    path.write_bytes(encoded)


def split(source, directory, count):
    if not 1 <= count <= 128:
        raise ValueError('Native translation partition count must be 1..128')
    text = source.read_text()
    starts = [match.start() for match in BODY_START.finditer(text)]
    bodies = []
    for start, end in zip(starts, starts[1:] + [len(text)]):
        # The specializer may replace an entire emitted body with a native
        # wrapper. Bound each match by the following definition so its
        # recovered CFG sentinel cannot be attributed to this wrapper.
        body = BODY.match(text, start, end) or NATIVE_WRAPPER.match(text, start, end)
        if body is None:
            raise ValueError('Unsupported native body boundary')
        bodies.append(body)
    declarations = re.findall(r'^static void (run_[0-9a-f]+)\(WorldState &\);$', text, re.M)
    definitions = [match[1] for match in bodies]
    # C++ forward declarations need not follow definition order. Require a
    # unique bijection so appended recovered bodies remain fully owned.
    if (not bodies or len(set(declarations)) != len(declarations)
            or len(set(definitions)) != len(definitions)
            or set(declarations) != set(definitions)):
        raise ValueError('Unsupported native body/declaration correspondence')
    for a, b in zip(bodies, bodies[1:]):
        if text[a.end():b.start()].strip():
            raise ValueError('Unowned source text between recovered bodies')
    prefix, footer = text[:bodies[0].start()], text[bodies[-1].end():]
    if prefix.count('namespace {\n') != 1 or not footer.startswith('} // namespace\n'):
        raise ValueError('Unsupported native namespace boundary')
    if namespace_static_state(prefix):
        raise ValueError('Native partition has unowned namespace static state')
    module = 'native_split_' + re.sub(r'\W', '_', source.stem)
    prefix = prefix.replace('namespace {\n', 'namespace ' + module + ' {\n', 1)
    prefix = prefix.replace('static void run_', 'void run_')
    prefix = prefix.replace('static void dispatch(', 'inline void dispatch(')
    prefix = HELPER.sub('inline ', prefix)
    # Helpers are inline rather than separate TU-local copies: a helper's
    # function-local static must remain one object across all body partitions.
    common = '#pragma once\n' + prefix + '\n} // namespace detail\n} // namespace halo2\n'
    buckets, sizes = [[] for _ in range(count)], [0] * count
    rows = []
    for m in sorted(bodies, key=lambda m: (-len(m[0]), m.start())):
        index = min(range(count), key=lambda n: (sizes[n], n))
        body = m[0].removeprefix('static ')
        if body[body.index('\n'):] != m[0][m[0].index('\n'):]:
            raise ValueError('Recovered native instruction body changed')
        buckets[index].append((m.start(), body))
        sizes[index] += len(body)
        rows.append(dict(entry=m[1], chunk=index, body_sha256=sha(body[body.index('\n'):]),
                         original_bytes=len(m[0]), instruction_body_unchanged=True))
    directory.mkdir(parents=True, exist_ok=True)
    write_if_changed(directory/'common.hpp', common)
    for n, bucket in enumerate(buckets):
        value = '#include "common.hpp"\nnamespace halo2 { namespace ' + module + ' {\n'
        for _, body in sorted(bucket):
            value += body + '\n'
        value += '} }\n'
        write_if_changed(directory/f'body_{n:03d}.cpp', value)
    router = '#include "common.hpp"\nnamespace halo2 {\nusing namespace ' + module + ';\n'
    router += footer.removeprefix('} // namespace\n')
    write_if_changed(directory/'router.cpp', router)
    manifest = dict(schema='native-translation-partition-v1', source=str(source),
        source_sha256=sha(text), body_count=len(bodies), chunk_count=count,
        chunk_body_bytes=sizes, shared_prefix_bytes=len(common),
        body_bytes_unchanged=True, entries=sorted(rows, key=lambda r:r['entry']))
    write_if_changed(directory/'manifest.json', json.dumps(manifest, indent=2)+'\n')
    return manifest


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--source', type=Path, required=True)
    p.add_argument('--output', type=Path, required=True)
    p.add_argument('--count', type=int, default=32)
    a = p.parse_args()
    report = split(a.source, a.output, a.count)
    print(json.dumps({k:v for k,v in report.items() if k != 'entries'}))


if __name__ == '__main__':
    main()
