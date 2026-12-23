"""Bind the complete 313BB0 collision search to its authenticated LiveSupport entry."""
from hashlib import sha256
import re

from native_solver_hull_facets_replacements import ACCESS, SITE, body, prepared

INCLUDE = '#include "physics/runtime/native_tu15_solver_hull_retained_owner.hpp"\n'
ENTRY = '313bb0'
PIN = '1abb6dc85a3bafd9a84eeb77188384091e10a8389419162c6b7b719f543f232a'
OPERAND = re.compile(r'r\(s\.memory,\([^)]*\),[14]\)|s\.pop\(\)')


def overlay(source):
    lines = source.splitlines()
    cases = ['    case 0: break;', '    case 1: return;']
    children = []
    for index, line in enumerate(lines):
        if ('source_estimate(' not in line and not ACCESS.search(line)) or 'return;' in line:
            continue
        match = SITE.search(line)
        site = match[1]
        action = line[match.end():].strip()
        child = re.search(r'run_([0-9a-f]+)\(s\);', action)
        if child:
            children.append(f'        case 0x{site}u: return run_{child[1]}(state);')
        elif 'dispatch(s,' in action:
            children.append(f'        case 0x{site}u: return dispatch(state,target,site,false);')
        # Integer assignments are outside the IO adapter. Finish the
        # enclosing instruction using its saved operand before resuming.
        complete = ''
        if action.startswith(('s.set(', 's.flags.minus(', 'switch(canonical_branch(')):
            complete, matches = OPERAND.subn('resume.value', action)
            if matches != 1:
                raise ValueError(f'Unexpected hull load at {site}')
            complete += ' '
        label = 'L_hull_after_' + site
        lines[index] = line + '\n' + label + ':'
        cases.append(f'    case 0x{site}u: {complete}goto {label};')
    lines[1:1] = [
        '    switch (const auto resume = halo2::native_solver_hull_retained::run(s,',
        '        [](auto& state, auto target, auto site) { switch (site) {',
        *children,
        '        default: throw std::logic_error("Unknown TU1.5 hull child"); } },',
        '        [](auto& state, auto value) { return source_estimate(state,value); },',
        '        [](auto& state, auto value) { return canonical_branch(value,state.image); }); resume.site) {',
        *cases,
        '    default: throw std::logic_error("Unknown TU1.5 hull continuation");',
        '    }',
    ]
    return '\n'.join(lines)


def install(canonical, output):
    if INCLUDE in output:
        return output, []
    source = body(canonical, ENTRY)
    current = body(output, ENTRY)
    if (not source or not current or sha256(source[0].encode()).hexdigest() != PIN or
            current[0] != prepared(source[0])):
        return output, []
    return INCLUDE + output[:current.start()] + overlay(current[0]) + output[current.end():], [ENTRY]
