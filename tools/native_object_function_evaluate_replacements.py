"""Bind TU1.5 LiveSupport's complete BC8F0 frame in prepared source."""

import hashlib
import re


ENTRY = 'bc8f0'
HEADER = 'static void run_bc8f0(WorldState &s) {'
OWNER = 'native_object_function_evaluate_owner_detail'
BASENAME = 'native_tu15_object_function_evaluate_source_owner.hpp'
INCLUDE = f'#include "gameplay/objects/{BASENAME}"\n'
BODY = re.compile(r'^' + re.escape(HEADER) +
                  r'.*?^throw std::runtime_error\("Original solver fell outside authenticated CFG"\);\n\}',
                  re.M | re.S)
DIRECT = re.compile(r'if\(s\.services\.instruction\)\{s\.services\.instruction\((0x[0-9a-f]+u)\);\}')
LITERAL = re.compile(r's\.instruction_literal\((0x[0-9a-f]+u)\);')
POP = re.compile(r'^    s\.instruction_literal\((0x[0-9a-f]+)u\); s\.set\(([0123567]),s\.pop\(\),4,0\);$', re.M)
POP_GROUP = re.compile(r'^if\(!s\.try_pop_registers<([0123567](?:,[0123567]){1,4})>\((0x[0-9a-f]+)u\)\)\{\n'
                       r'((?:    s\.instruction_literal\([^\n]+\n){2,5})\}', re.M)
RAW = 'a2f1ff4e780537a669cb84b4369ece02a6e36a8b57f581d82165b9581da30e20'
PREPARED = '8f3e051088d9fa8268e466f5499e889d29b6f3bee61bc8104f77f731974d6698'
CALLS = (('bc957', 'bc95c', '10fb70'), ('bc979', 'bc97e', '10de40'),
         ('bc9bc', 'bc9c1', '13e670'), ('bca52', 'bca57', '13e670'),
         ('bca75', 'bca7a', 'bcb70'), ('bcaf7', 'bcafc', '10de40'))
BRIDGE = (f'\n    if (halo2::{OWNER}::bridge<true>(s, halo2::{OWNER}::Children{{\n'
          '            [](auto& frame) { run_10fb70(frame); },\n'
          '            [](auto& frame) { run_10de40(frame); },\n'
          '            [](auto& frame) { run_13e670(frame); },\n'
          '            [](auto& frame) { run_bcb70(frame); }})) return;')


def digest(body):
    return hashlib.sha256(body.encode()).hexdigest()


def body(text):
    matches = list(BODY.finditer(text))
    if len(matches) != 1:
        raise ValueError('Expected a single complete LiveSupport BC8F0 body')
    return matches[0][0]


def strip(text):
    if OWNER not in text and BASENAME not in text:
        return text
    if (not text.startswith(INCLUDE) or text.count(OWNER) != 2 or text.count(BASENAME) != 1 or
            text.count(INCLUDE) != 1 or text.count(HEADER + BRIDGE) != 1 or
            text.count(BRIDGE) != 1):
        raise ValueError('Unexpected BC8F0 bridge placement')
    unbound = text.removeprefix(INCLUDE).replace(HEADER + BRIDGE, HEADER, 1)
    if digest(body(unbound)) != PREPARED:
        raise ValueError('Prepared BC8F0 body changed under its downstream bridge')
    return unbound


def earlier_prepared_view(text):
    """Reconstruct the spelling audited by the upstream BCB70 verifier."""
    text = strip(text)

    def restore(match):
        registers, last, fallback = match.groups()
        captured = POP.findall(fallback)
        addresses = [int(pc, 16) for pc, _ in captured]
        if (len(captured) != len(fallback.splitlines()) or
                ','.join(reg for _, reg in captured) != registers or
                addresses != list(range(int(last, 16) - len(captured) + 1, int(last, 16) + 1))):
            raise ValueError('Prepared LiveSupport stack-pop fallback changed')
        return '\n'.join(line[4:] for line in fallback.splitlines())

    return POP_GROUP.sub(restore, text)


def install(canonical, prepared):
    signature = 'void source_run_physics_live_support_tu15('
    if canonical.count(signature) != 1 or prepared.count(signature) != 1:
        raise ValueError('BC8F0 binding requires its LiveSupport owner')
    original = body(canonical)
    if (digest(original) != RAW or len(DIRECT.findall(original)) != 201 or
            any(original.count(f's.push(0x{pc}u,0x{returned}u);run_{child}(s);') != 1
                for pc, returned, child in CALLS)):
        raise ValueError('Original BC8F0 body or child boundary changed')
    unbound = strip(prepared)
    literal = body(unbound)
    if digest(literal) != PREPARED or LITERAL.findall(literal) != DIRECT.findall(original):
        raise ValueError('Prepared BC8F0 callback or body changed')
    if prepared != unbound:
        return prepared, [ENTRY]
    return INCLUDE + prepared.replace(HEADER, HEADER + BRIDGE, 1), [ENTRY]
