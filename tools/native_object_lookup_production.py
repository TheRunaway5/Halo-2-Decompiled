#!/usr/bin/env python3
"""Bind the authenticated BCDF0 and BBCB0 owners to the native lookup."""

import argparse
import json
from pathlib import Path
import re

import native_object_body_replacements as unit_view
import native_object_lookup_canonical_replacements as canonical
import native_object_lookup_copies_replacements as copies
import native_object_material_lookup_replacements as material


HEADER = 'static void run_bcdf0(WorldState &s) {'
BODY = re.compile(r'^' + re.escape(HEADER) + r'.*?^}', re.M | re.S)
OWNERS = {*copies.PINS, 'unit_view_reset', 'object_material', 'model_render'}
CANONICAL_OWNERS = {
    'source_direct_damage_runtime_generated.cpp': 'direct_damage',
    'source_vitality_runtime_generated.cpp': 'vitality',
    'source_damage_delivery_runtime_generated.cpp': 'damage_delivery',
    'unit_object_runtime_generated.cpp': 'unit_object',
}
CANONICAL_BODY = re.compile(r'^(?:\[\[gnu::noinline\]\] )?static void run_bbcb0\(\w+ &s\) \{.*?^}', re.M | re.S)
DELIVERY_BODY_PIN = '3fc0edbe1b41885bda16b78fcf75a91b8efc900c4452e30b748acb6700c87851'
DELIVERY_SITE_PIN = 'd14855014ecb75333da871b349a5d016b2e034f531886778a2988481057a9d53'
UNIT_OBJECT_BODY_PIN = 'db635487bb5c9337ddc2b0f811f0957d040df0fe8c03e42a05afc45fc0dbed10'
NATIVE_INCLUDE = '#include "gameplay/objects/native_tu15_object_body_raw_frame.hpp"\n'
LITERAL_REFERENCE_PIN = unit_view.PINS['body']
MODEL_PREFIX = ('\n    if(!prt_helpers_detail::reference()) {\n'
                '        model_lighting_leaves_detail::bridge(s,0xbcdf0u);return;\n'
                '    }')
DIRECT_CALL = 'halo2::native_object_body_detail::run_raw_frame'


def canonical_reference_body(source, owner, *, prepared):
    bodies = list(CANONICAL_BODY.finditer(source))
    if len(bodies) != 1:
        raise ValueError(f'Expected one complete {owner} BBCB0 body')
    match = bodies[0]
    reference = match[0]
    if owner == 'unit_object':
        if 'physics_contact_runtime_detail::State{m,o,shared,SourcePhysicsContactImage::MapPack11}' not in source:
            raise ValueError('The unit object graph must select MapPack11')
        if unit_view.digest(reference) != UNIT_OBJECT_BODY_PIN:
            raise ValueError('The MapPack11 object lookup body drifted')
        return match, reference, ''

    if owner == 'damage_delivery':
        policy = unit_view.one(source, r'^std::uint32_t damage_observation_pc\(.*?^}', 'damage observation policy')
        if unit_view.digest(policy) != DELIVERY_SITE_PIN:
            raise ValueError('The damage lookup PC policy drifted')
        projected = reference.replace(
            '(s.image==SourcePhysicsContactImage::MapPack11?0x4e78d0u:0x4ecbd0u)',
            'selected(0x4e78d0u,s.image)', 1,
        ) if prepared else reference
        if unit_view.digest(projected) != DELIVERY_BODY_PIN:
            raise ValueError('The damage delivery BBCB0 body drifted')
        include = ''
    else:
        found = canonical.authenticate(source)
        if found is None or found[0] != owner:
            raise ValueError(f'Mismatched canonical lookup owner for {owner}')
        reference = found[2]
        include = canonical.INCLUDE

    resolver = unit_view.one(source, r'^std::uint32_t selected\([^\n]+', owner + ' resolver')
    if ('if(image==SourcePhysicsContactImage::MapPack11)return p;' not in resolver or
            'case 0x4e78d0u:return 0x4ecbd0u;' not in resolver):
        raise ValueError(f'{owner} BBCB0 must retain both original object-table roots')
    return match, reference, include


def reference_body(source, owner, *, prepared=False):
    """Authenticate the exact source body and its image ownership."""
    if owner in CANONICAL_OWNERS.values():
        return canonical_reference_body(source, owner, prepared=prepared)
    bodies = list(BODY.finditer(source))
    if len(bodies) != 1:
        raise ValueError(f'Expected one complete {owner} BCDF0 body')
    match = bodies[0]
    public = unit_view.one(source, r'^void source_run_' + owner + r'_tu15\(.*?^}', owner + ' public entry')
    if 'constexpr auto image=SourcePhysicsContactImage::TitleUpdate15;' not in public:
        raise ValueError(f'{owner} must select the authenticated TU1.5 image')

    helper = {'unit_view_reset': unit_view, 'object_material': material}.get(owner)
    if owner in copies.PINS:
        helper = copies
    include = helper.INCLUDE if helper else ''
    reference = match[0]
    if helper:
        if prepared:
            # The specializer already checked the installed overlay before
            # folding the rest of the translation unit. Recheck the complete
            # projected lookup and its exact overlay in the final output.
            unit_view.validate_source_overlay(source, reference, helper.PREFIX, 'run_bcdf0')
            reference = helper.original_body(reference)
        else:
            binding = helper.authenticate(source)
            if binding is None or (helper is copies and binding[0] != owner):
                raise ValueError(f'Mismatched lookup source owner for {owner}')
            reference = binding[-1]
    else:
        if reference.startswith(HEADER + MODEL_PREFIX):
            reference = reference.replace(MODEL_PREFIX, '', 1)

    # The two source spellings have one identical TU1.5 operand projection.
    operands = set(re.findall(r'selected\((0x[0-9a-f]+u),s\.image\)', reference))
    if operands:
        resolver = unit_view.one(source, r'^std::uint32_t selected\([^\n]+', owner + ' resolver')
        resolved = dict(re.findall(r'case (0x[0-9a-f]+u):return (0x[0-9a-f]+u);', resolver))
        if any(resolved.get(operand) != operand for operand in operands):
            raise ValueError(f'{owner} BCDF0 has a nonidentity TU1.5 operand')
    projected = re.sub(r'selected\((0x[0-9a-f]+u),s\.image\)', r'\1', reference)
    if unit_view.digest(unit_view.retained_literal_projection(projected)) != LITERAL_REFERENCE_PIN:
        raise ValueError(f'{owner} BCDF0 differs from the qualified source lookup')
    return match, reference, include


def bind_lookup(source, owner, *, prepared):
    is_canonical = owner in CANONICAL_OWNERS.values()
    if (owner not in OWNERS and not is_canonical) or NATIVE_INCLUDE in source or DIRECT_CALL in source:
        raise ValueError(f'Unexpected object lookup source for {owner}')
    match, reference, old_include = reference_body(source, owner, prepared=prepared)
    # The selected-address DamageDelivery callback remains a direct call
    # even in the prepared translation unit.
    literal = prepared and owner != 'damage_delivery'
    if owner != 'damage_delivery' and unit_view.callback_format(reference) != literal:
        raise ValueError(f'{owner} lookup callback format disagrees with the compiler input')
    tag = 'true' if literal else 'false'
    header = match[0].split('\n', 1)[0]
    addresses = ''
    image = 'TitleUpdate15'
    if is_canonical:
        pc = 'damage_observation_pc(pc - 0x1140u, pc, state)' if owner == 'damage_delivery' else 'pc - 0x1140u'
        argument = 'state' if owner == 'damage_delivery' else ''
        root = 'state.image == SourcePhysicsContactImage::MapPack11 ? 0x4e78d0u : 0x4ecbd0u'
        image = 'MapPack11/TitleUpdate15'
        if owner == 'unit_object':
            root = '0x4e78d0u'
            image = 'MapPack11'
        root_argument = '' if owner == 'unit_object' else 'state'
        addresses = (', native_object_body_detail::ObjectLookupAddresses{\n'
                     f'        [](const auto &{argument}, std::uint32_t pc) {{ return {pc}; }},\n'
                     f'        [](const auto &{root_argument}) {{ return {root}; }}\n'
                     '    }')
    replacement = f'{header}\n    {DIRECT_CALL}<{tag}>(s{addresses});\n}}'
    output = source[:match.start()] + replacement + source[match.end():]
    if old_include:
        output = output.replace(old_include, '', 1)
    return NATIVE_INCLUDE + output, dict(
        owner=owner, entry='bbcb0' if is_canonical else 'bcdf0', image=image, observation_sites=35,
        original_body_sha256=unit_view.digest(reference), literal_callbacks=literal,
    )


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--source', type=Path, required=True)
    parser.add_argument('--output', type=Path, required=True)
    parser.add_argument('--specialize', action='store_true')
    args = parser.parse_args()
    if args.source.resolve() == args.output.resolve():
        parser.error('The lookup compiler input must be a separate build-local file')
    name = args.source.name
    owner = CANONICAL_OWNERS.get(name)
    if owner is None:
        owner = name.removeprefix('source_').removesuffix('_tu15_generated.cpp')
        if owner not in OWNERS or name != f'source_{owner}_tu15_generated.cpp':
            parser.error('Expected an authenticated object lookup source owner')
    source = args.source.read_text()
    _, original_reference, _ = reference_body(source, owner)
    receipt = {'canonical_sha256': unit_view.digest(source)}
    if args.specialize:
        from specialize_native_operands import specialize
        source, receipt = specialize(source)
    output, lookup = bind_lookup(source, owner, prepared=args.specialize)
    lookup['original_body_sha256'] = unit_view.digest(original_reference)
    receipt['native_object_lookup'] = lookup
    receipt['specialized_sha256'] = unit_view.digest(output)
    args.output.parent.mkdir(parents=True, exist_ok=True)
    for path, content in ((args.output, output),
                          (args.output.with_suffix('.operands.json'), json.dumps(receipt, indent=2) + '\n')):
        if not path.is_file() or path.read_text() != content:
            path.write_text(content)
    print(json.dumps(lookup))


if __name__ == '__main__':
    main()
