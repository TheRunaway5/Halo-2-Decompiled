"""Bind the TU1.5 Phantom surface-reference query in the emitted build copy."""

import argparse
from hashlib import sha256
import json
from pathlib import Path

from native_frame_misc_replacements import PARTITIONED_NATIVE_OWNER_END
from native_model_marker_lookup_replacements import function
from native_selected_operand_binding import require_selected_identity


OWNER = 'run_11e850'
INCLUDE = '#include "physics/vehicles/native_tu15_surface_reference_11e850.hpp"\n'
CANONICAL = 'caa1d1c9fe533e6037a9a186a77ae1aafaf67c823f43904ef2ae684cd7505937'
NATIVE = ('void run_11e850(MathState &s) {\n'
          '    halo2::native_surface_reference_tu15::query(s);\n}')
AI_CANONICAL = '4158a23229414bf34875145a4b6894e1781412200fcd6d77e75563a07d320c0c'
AI_PREPARED = '224000ef8e6a02c12ac59a1f0e5628235d0bbf3db870447009de71b76e74b3b8'
AI_RESOLVER = '5eab69b03c4be4556290b5ba3e7765897c12d0064ea5b20267317b365ea4a657'
AI_NATIVE = ('static void run_11e850(WorldState &s) {\n'
             '    halo2::native_surface_reference_tu15::query<true>(s);\n'
             + PARTITIONED_NATIVE_OWNER_END)


def install(source):
    body = function(source, OWNER)
    public = function(source, 'source_run_physics_vehicle_environment_state_runtime')
    if (public.count('case 0x11e850u:run_11e850(s);break;') != 1 or
            public.count('if(call.target==0x11e850u){source_run_physics_vehicle_environment_state_runtime(') != 1):
        raise ValueError('TU1.5 Phantom surface-reference routing changed')
    if body == NATIVE and source.count(INCLUDE) == 1:
        return source
    if INCLUDE in source or sha256(body.encode()).hexdigest() != CANONICAL:
        raise ValueError('Authenticated TU1.5 Phantom surface-reference query changed')
    return INCLUDE + source.replace(body, NATIVE, 1)


def install_ai(canonical, output):
    source = function(canonical, OWNER)
    prepared = function(output, OWNER)
    public = function(canonical, 'source_run_ai_frame_tu15')
    if public.count('case 0x11e850u:run_11e850(s);break;') != 1:
        raise ValueError('TU1.5 AI surface-reference routing changed')
    if sha256(source.encode()).hexdigest() != AI_CANONICAL:
        raise ValueError('Canonical TU1.5 AI surface-reference query changed')
    require_selected_identity(canonical, source, {AI_RESOLVER})
    if output.count(INCLUDE) == 1 and prepared == AI_NATIVE:
        return output, ['11e850']
    if INCLUDE in output or sha256(prepared.encode()).hexdigest() != AI_PREPARED:
        raise ValueError('Prepared TU1.5 AI surface-reference query changed')
    return INCLUDE + output.replace(prepared, AI_NATIVE, 1), ['11e850']


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--source', type=Path, required=True)
    parser.add_argument('--output', type=Path, required=True)
    parser.add_argument('--without-selected-queries', action='store_true')
    args = parser.parse_args()
    if args.source.resolve() == args.output.resolve():
        parser.error('The bound source must be a separate build-local file')
    from native_impact_presentation_replacements import install as install_impact_presentation
    from native_observed_bsp_point_leaf_replacements import install as install_point_leaf
    from native_observed_location_from_point_replacements import install_vehicle as install_point_location
    from native_observed_partition_removal_replacements import install_vehicle_datum_copy
    canonical = args.source.read_text()
    queries = canonical if args.without_selected_queries else install_impact_presentation(install(canonical))
    output, datum = install_vehicle_datum_copy(canonical,queries)
    output, location = install_point_location(canonical,output)
    output, leaf = install_point_leaf(canonical,output,'source_run_physics_vehicle_environment_state_runtime',literal=False)
    receipt = dict(canonical_sha256=sha256(canonical.encode()).hexdigest(),
                   specialized_sha256=sha256(output.encode()).hexdigest(), native_observed_datum_delete_entries=datum,
                   native_observed_location_from_point_entries=location, native_observed_bsp_point_leaf_entries=leaf)
    args.output.parent.mkdir(parents=True, exist_ok=True)
    for path,content in ((args.output,output),(args.output.with_suffix('.operands.json'),json.dumps(receipt,indent=2)+'\n')):
        if not path.exists() or path.read_text()!=content:
            path.write_text(content)


if __name__ == '__main__':
    main()
