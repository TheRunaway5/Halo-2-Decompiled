"""Bind the retained facet controllers to their exact TU1.5 LiveSupport bodies."""

from hashlib import sha256
import re

INCLUDE = '#include "physics/runtime/native_tu15_solver_hull_facets_source_owner.hpp"\n'
PINS = {
    '3148e0': '1784902fe0c372d89787a718641f780a71e377f7e1ccd902babcd2cc87890c58',
    '314c40': 'cf064e4ddf5197668cf787167332cdae868d3559178c9b348cdb509ddbb3f3d0',
    '314cb0': 'db500d7108e70c9325320d23a97da4795d63910556c4f18e0ff99b9baad0ea70',
    '3149b0': '85b1cc15045aec36596f828a6d6c0c48b390e036766a4e9f02ac19b37fea1a1c',
    '314d80': 'aea4f9f90a0cf403578341309ffd367b0525925dcf6992033df9fdeace7e43b0',
    '313ab0': '0358c7d8b74e3fd8d07d191d1a8db448b8e260ff9722732900e5d0e340dc0d83',
}
CALLS = {
    '3148e0': ('3147d0', '3148e0'), '314c40': ('3147d0', '3148e0'),
    '314cb0': ('314a30', '314870'), '3149b0': (),
    '314d80': ('314a30', '314a30'), '313ab0': ('314d80',),
}
CALLBACK = re.compile(r'if\(s\.services\.instruction\)\{s\.services\.instruction\((0x[\da-f]+u)\);\}')
SITE = re.compile(r's\.instruction_literal\(0x([0-9a-f]+)u\);')
ACCESS = re.compile(r'\b(?:(?:r|w|v|vw)\(s\.memory|s\.(?:push|pop)\()')


def body(source, entry):
    return re.search(r'^static void run_' + entry + r'\(WorldState &s\) \{.*?^\}', source, re.M | re.S)


def prepared(raw):
    return CALLBACK.sub(r's.instruction_literal(\1);', raw)


def overlay(entry, source):
    if entry == '314d80':
        # TU1.5 314E4F is 0F 59 C1. Keep that destination on the
        # traced/resumed path too. Compilers can commute _mm_mul_ps,
        # exposing the other operand's payload when both lanes are NaN.
        anchor = 's.instruction_literal(0x314e4fu); s.xmm[0]=_mm_mul_ps(s.xmm[0],s.xmm[1]);'
        if source.count(anchor) != 1:
            raise ValueError('Hull seed operand order drift')
        source = source.replace(anchor, '\n'.join((
            's.instruction_literal(0x314e4fu);',
            '#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)',
            'asm volatile("mulps %1,%0":"+x"(s.xmm[0]):"x"(s.xmm[1]):"memory");',
            '#else', 's.xmm[0]=_mm_mul_ps(s.xmm[0],s.xmm[1]);', '#endif')))
    lines = source.splitlines()
    children = CALLS[entry]
    if tuple(re.findall(r'run_([0-9a-f]+)\(s\);', source)) != children:
        raise ValueError('Facet child routes changed')
    callback = 'nullptr'
    if children:
        branches = ''.join(f'case 0x{child}u: return run_{child}(state);' for child in dict.fromkeys(children))
        callback = ('[](auto& state, auto target, auto) {switch(target) {' + branches +
                    'default: throw std::logic_error("Unknown TU1.5 facet child");}}')
    cases = ['    case 0: break;', '    case 1: return;']
    for index, line in enumerate(lines):
        # Only completed IO can revoke the instruction cursor. A RET has
        # already finished and needs no continuation. Cover child calls by
        # their return-address push, after the child has actually returned.
        if not ACCESS.search(line) or 'return;' in line:
            continue
        site = SITE.search(line)[1]
        label = 'L_facet_after_' + site
        lines[index] = line + '\n' + label + ':'
        cases.append(f'    case 0x{site}u: goto {label};')
    lines[1:1] = [f'    switch (halo2::native_solver_hull_facets::run<0x{entry}u>(s, {callback})) {{',
                  *cases, '    default: throw std::logic_error("Unknown TU1.5 facet continuation");', '    }']
    return '\n'.join(lines)


def install(canonical, output):
    if INCLUDE in output:
        return output, []
    changes = []
    for entry, pin in PINS.items():
        source = body(canonical, entry)
        current = body(output, entry)
        if (not source or not current or sha256(source[0].encode()).hexdigest() != pin or
                current[0] != prepared(source[0])):
            return output, []
        changes.append((current.start(), current.end(), overlay(entry, current[0])))
    for start, end, code in sorted(changes, reverse=True):
        output = output[:start] + code + output[end:]
    return INCLUDE + output, list(PINS)
