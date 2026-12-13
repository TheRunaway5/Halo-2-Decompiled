"""Replace complete observed TU1.5 LiveSupport attachment and hierarchy bodies."""

import hashlib
import re

import native_frame_misc_replacements as frame_misc
import native_object_hierarchy_root_replacements as hierarchy
import native_object_subtree_replacements as subtree

CALLBACK = re.compile(r'if\(s\.services\.instruction\)\{s\.services\.instruction\((0x[0-9a-f]+u)\);\}')


INCLUDES = ('#include "physics/runtime/native_tu15_object_subtree.hpp"\n',
            '#include "rendering/native_observed_object_hierarchy_root.hpp"\n',
            '#include "physics/runtime/native_tu15_partition_unlink.hpp"\n')
OWNERS = {
    'bbd10': ('12431dc93389ec265834e077e6334e892efafcec64e89d4e12abeb4d9251b3c9', 19, 8),
    'c0f60': ('5b203fe918639cff5d9b065f2ab5679c842a312bf11bbb53777c5da27a5748ff', 97, 19),
    'c5250': ('1ecaa4ed8263d0d2dbc65f5f3c70d9d5f9360c2b3ef55101655db934d4462571', 20, 4),
}


def digest(text):
    return hashlib.sha256(text.encode()).hexdigest()


def install(canonical, prepared, *, literal):
    from specialize_native_operands import group_literal_stack_pops

    public_owner = 'source_run_physics_live_support_tu15'
    if f'void {public_owner}(' not in canonical or INCLUDES[1] in prepared:
        raise ValueError('Expected an unbound TU1.5 LiveSupport attachment owner')
    if any(prepared.count(f'case 0x{child}u:run_{child}(s);return;') != 1
           for child in ('c5250', 'c3750')):
        raise ValueError('TU1.5 attachment child route changed')

    tag = 'true' if literal else 'false'
    wrappers = {
        'bbd10': f'    halo2::native_observed_object_hierarchy_root::run<{tag}>(s);',
        'c0f60': (
            f'    halo2::native_object_subtree_detail::run_observed_attachment_refresh<{tag}>(s,\n'
            '        [](auto &active) { run_bbd10(active); },\n'
            '        [](auto &active) { run_c5250(active); },\n'
            '        [](auto &active) { active.required(0xc100fu, 0xc4d30u, false); },\n'
            '        [](auto &active) { run_c3750(active); },\n'
            '        [](auto &active) { run_c0f60(active); });'
        ),
        'c5250': (f'    halo2::native_partition_unlink_detail::run_observed<{tag}>(s,\n'
                  '        [](auto &active) { run_1d30f0(active); });'),
    }
    replacements, receipts = [], {}
    for entry, (pin, sites, calls) in OWNERS.items():
        raw = frame_misc.body(canonical, entry, complete_cfg=True)
        body = frame_misc.body(prepared, entry, complete_cfg=True)
        if not raw or not body or digest(raw[0]) != pin or len(CALLBACK.findall(raw[0])) != sites:
            raise ValueError(f'Canonical TU1.5 attachment body changed at {entry}')
        for source in (canonical, prepared):
            if (source.count(f'case 0x{entry}u:run_{entry}(s);break;') != 1 or
                    source.count(f'case 0x{entry}u:run_{entry}(s);return;') != 1 or
                    source.count(f'run_{entry}(s);') != calls):
                raise ValueError(f'TU1.5 attachment caller or dispatch changed at {entry}')
        expected = raw[0]
        if literal:
            opening = expected.index('{') + 1
            prefix = {'bbd10': lambda: hierarchy.PREFIX,
                      'c0f60': lambda: subtree.prefix(entry),
                      'c5250': lambda: frame_misc.prefix(entry, raw)}[entry]()
            expected = expected[:opening] + prefix + expected[opening:]
            expected = CALLBACK.sub(r's.instruction_literal(\1);', expected)
            expected, _ = group_literal_stack_pops(expected)
        if body[0] != expected:
            raise ValueError(f'Prepared TU1.5 attachment body changed at {entry}')
        replacements.append((body[0], body[0].split('\n', 1)[0] + '\n' + wrappers[entry] + '\n}'))
        receipts[entry] = dict(owner=public_owner, original_body_sha256=pin, observation_sites=sites,
                               literal_callbacks=literal, reference_body_retained=False)

    if literal:
        # The verifier copies are emitted after literal-callback substitution.
        reference = subtree.reference(subtree.body(canonical, 'c0f60'), 'c0f60')
        if prepared.count(reference) != 1:
            raise ValueError('Prepared TU1.5 attachment refresh reference changed')
        prepared = prepared.replace(reference, '', 1)
        begin, end, _, _ = frame_misc.markers('c5250')
        unlink_reference = frame_misc.reference('c5250', frame_misc.body(canonical, 'c5250'))
        block = begin + unlink_reference + end
        if prepared.count(block) != 1:
            raise ValueError('Prepared TU1.5 attachment unlink reference changed')
        prepared = prepared.replace(block, '', 1)
    elif re.search(r'\bnative_(?:object_subtree_reference_c0f60|frame_misc_reference_c5250)\b', prepared):
        raise ValueError('Raw TU1.5 attachment unexpectedly retained a translated reference')
    for original, wrapper in replacements:
        prepared = prepared.replace(original, wrapper, 1)
    prepared, receipts['ba7e0'] = install_disconnect(canonical, prepared, literal=literal)
    prepared, receipts['c3750'] = install_placement(canonical, prepared, literal=literal)
    return ''.join(include for include in INCLUDES if include not in prepared) + prepared, receipts


def install_disconnect(canonical, prepared, *, literal):
    from specialize_native_operands import group_literal_stack_pops

    entry = 'ba7e0'
    raw = frame_misc.body(canonical, entry, complete_cfg=True)
    body = frame_misc.body(prepared, entry, complete_cfg=True)
    sites = 37
    if not raw or not body or not frame_misc.admitted(canonical, entry) or len(CALLBACK.findall(raw[0])) != sites:
        raise ValueError('Canonical TU1.5 disconnect body changed')
    if any(source.count(f'case 0x{entry}u:run_{entry}(s);{end};') != 1
           for source in (canonical, prepared) for end in ('break', 'return')):
        raise ValueError('TU1.5 disconnect dispatch changed')
    expected = raw[0]
    if literal:
        begin, end, prefix_begin, _ = frame_misc.markers(entry)
        if prefix_begin in body[0]:
            opening = expected.index('{') + 1
            expected = expected[:opening] + frame_misc.prefix(entry, raw) + expected[opening:]
            reference = begin + frame_misc.reference(entry, raw) + end
            if prepared.count(reference) != 1:
                raise ValueError('Prepared TU1.5 disconnect reference changed')
            prepared = prepared.replace(reference, '', 1)
        expected = CALLBACK.sub(r's.instruction_literal(\1);', expected)
        expected, _ = group_literal_stack_pops(expected)
    if body[0] != expected:
        raise ValueError(f'Prepared TU1.5 disconnect body changed: {digest(body[0])}')
    tag = 'true' if literal else 'false'
    wrapper = (body[0].split('\n', 1)[0] + '\n'
               f'    halo2::native_object_disconnect_detail::run_observed<{tag}>(s,\n'
               '        [](auto &active) { run_c0f60(active); },\n'
               '        [](auto &active) { run_1d30f0(active); });\n}')
    include = frame_misc.OWNERS[entry]['include']
    prepared = prepared.replace(body[0], wrapper, 1)
    if include not in prepared:
        prepared = include + prepared
    return prepared, dict(owner='source_run_physics_live_support_tu15', original_body_sha256=digest(raw[0]),
                          observation_sites=sites, literal_callbacks=literal, reference_body_retained=False)


def install_placement(canonical, prepared, *, literal):
    from specialize_native_operands import group_literal_stack_pops

    entry = 'c3750'
    raw = frame_misc.body(canonical, entry, complete_cfg=True)
    found = frame_misc.body(prepared, entry, complete_cfg=True)
    sites = 73
    if (not raw or not found or not frame_misc.admitted(canonical, entry) or
            len(CALLBACK.findall(raw[0])) != sites):
        raise ValueError('Canonical TU1.5 attachment placement sweep changed')
    if any(source.count(f'case 0x{entry}u:run_{entry}(s);{end};') != 1
           for source in (canonical, prepared) for end in ('break', 'return')):
        raise ValueError('TU1.5 attachment placement dispatch changed')
    expected = raw[0]
    if literal:
        begin, end, _, _ = frame_misc.markers(entry)
        opening = expected.index('{') + 1
        expected = expected[:opening] + frame_misc.prefix(entry, raw) + expected[opening:]
        expected = CALLBACK.sub(r's.instruction_literal(\1);', expected)
        expected, _ = group_literal_stack_pops(expected)
        reference = begin + frame_misc.reference(entry, raw) + end
        if prepared.count(reference) != 1:
            raise ValueError('Prepared TU1.5 attachment placement reference changed')
        prepared = prepared.replace(reference, '', 1)
    if found[0] != expected:
        raise ValueError('Prepared TU1.5 attachment placement body changed')
    tag = 'true' if literal else 'false'
    wrapper = (found[0].split('\n', 1)[0] + '\n'
               f'    halo2::native_object_partition_detach_detail::run_observed<{tag}>(s,\n'
               '        [](auto &active) { run_1d30f0(active); },\n'
               '        [](auto &active) { active.required(0xc3810u, 0xc4d30u, false); });\n}')
    include = frame_misc.OWNERS[entry]['include']
    prepared = prepared.replace(found[0], wrapper, 1)
    if include not in prepared:
        prepared = include + prepared
    return prepared, dict(owner='source_run_physics_live_support_tu15', original_body_sha256=digest(raw[0]),
                          observation_sites=sites, literal_callbacks=literal, reference_body_retained=False)
