"""Authenticated LiveSupport children of the TU1.5 unit movement pass."""

import re

# A child may turn on tracing or change its parent's instruction service.
# Return to that operation's first unexecuted instruction in the retained CFG.
RESUME = {
    'e54f0': ('e5574', 'e5583', 'e5592'),
    'e5610': ('e56b2', 'e56d8', 'e5771', 'e5797', 'e57c2', 'e57cf', 'e57f3', 'e58bf'),
    'e6bd0': ('e6c6c', 'e6c80'),
}


def resume_labels(text, name):
    if text.startswith('static void run_'):
        for pc in RESUME[name]:
            instruction = (rf'(?=(?:if\(s\.services\.instruction\)\{{s\.services\.instruction'
                           rf'|s\.instruction_literal|s\.instruction)\(0x{pc}u\);)')
            # E57F3 and E58BF are also destinations of existing branches.
            text, count = re.subn(rf'^(?:L{pc}: )?' + instruction, f'L{pc}: ', text, flags=re.M)
            if count != 1:
                raise ValueError(f'{name} movement continuation {pc} changed')
    return text


def _owner(entry, pin, direct, dispatched=()):
    # Preserve the unit's direct calls, including both BBE00 call sites.
    # Only the four original external edges may enter required dispatch.
    cases = ''.join(f'case 0x{child}u:run_{child}(v);return;' for child in direct)
    if dispatched:
        cases += ''.join(f'case 0x{child}u:' for child in dispatched)
        cases += 'dispatch(v,target,site,false);return;'
    site = 'site' if dispatched else ''
    return dict(
        pin=pin,
        unit='void source_run_physics_live_support_tu15(',
        include='#include "physics/runtime/native_tu15_move_unit.hpp"\n',
        bridge=(f'halo2::native_move_unit::bridge<0x{entry}u>(s,'
                '[](auto &v){{{reference}(v);}},\n'
                f'        [](auto &v,std::uint32_t target,std::uint32_t {site})'
                '{{switch(target){{'
                + cases + '}}throw std::logic_error("Unexpected TU1.5 movement child");}})'),
        direct=direct, dispatched=dispatched, continuations=RESUME[entry])


def owners():
    return {
        'e54f0': _owner('e54f0', '503ca79c7d9c8c11c016731499c5749bc2161d10a1bfb3b15503ced13cbab104',
                        ('1d1eb0',), ('bcdf0', '2039b0')),
        'e5610': _owner('e5610', '329008eb2104f355fcf297800feb13c419275a1cca197d664133dfbbb1c133b6',
                        ('1494f0', 'bbe00', '16c620', 'bc200', '117240'), ('e04b0', '1ea360')),
        'e6bd0': _owner('e6bd0', 'ae7f46895e49fe6ecafdefd2304085ea37b7fa588c5cb88359b4b202b057cf13',
                        ('e65a0', 'e6cc0')),
    }
