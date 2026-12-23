#!/usr/bin/env python3
"""Extract authenticated TU1.5 object passes and contact functions into the test build."""
import hashlib
import re
from pathlib import Path
import sys
import tempfile


def resource_query(source):
    import native_live_support_leaves_replacements as leaves
    import native_resource_busy_replacements as busy

    root = source.parent.parent
    caller = child = bound = None
    for path in (source, root / 'rendering/source_geometry_cache_frame_tu15_generated.cpp',
                 root / 'rendering/models/source_model_render_tu15_generated.cpp',
                 root / 'runtime/source_map_world_support_tu15_generated.cpp'):
        text = path.read_text()
        if not leaves.admitted(text, '22a790'):
            raise ValueError(f'Changed TU1.5 resource scan in {path.name}')
        found = leaves.body(text, '22a790')
        plain = leaves.CALL.sub(r'\1u', found[0])
        if caller is not None and plain != caller:
            raise ValueError('TU1.5 resource callers differ')
        if path == source:
            start = plain.index('{\n') + 2
            prefix = leaves.prefix('22a790', leaves.kernel_for(text, '22a790'), found)
            bound = (plain[:start] + prefix + plain[start:]).replace('run_22a790(', 'bound_scan(', 1)
        caller = plain
    for name in ('death_cycle_runtime_tu15_generated.cpp', 'source_combat_action_tu15_generated.cpp'):
        text = (root / 'gameplay/units' / name).read_text()
        raw = busy.canonical_body(leaves.body(text, '4057f0')[0], '4057f0')
        busy.authenticate(text, raw, '4057f0')
        plain = leaves.CALL.sub(r'\1u', raw)
        if child is not None and plain != child:
            raise ValueError('TU1.5 resource queries differ')
        child = plain
    return [text.encode() for text in (child, caller, bound)]


def slots(source):
    import native_frame_misc_replacements as frame
    from specialize_native_operands import CALL, CASE, MAPPING

    root = source.parent.parent
    paths = {
        'rendering/effects/source_effect_particle_frame_tu15_generated.cpp': ('16ea60', '179df0'),
        'rendering/effects/source_effect_light_view_tu15_generated.cpp': ('16ea60',),
        'campaign/ai/source_ai_frame_tu15_generated.cpp': ('16ea60',),
        'gameplay/units/source_combat_action_tu15_generated.cpp': ('16ea60',),
        'physics/physics_live_support_tu15_generated.cpp': ('1a8e50',),
        'gameplay/units/death_cycle_runtime_tu15_generated.cpp': ('1a8e50',),
        'gameplay/multiplayer/source_ctf_player_iterator_tu15_generated.cpp': ('1a8f10',),
        'rendering/source_geometry_cache_frame_tu15_generated.cpp': ('130720',),
        'rendering/effects/source_contrail_geometry_tu15_generated.cpp': ('17ead0',),
        'rendering/effects/source_effect_particle_draw_tu15_generated.cpp': ('1770c0',),
        'rendering/shadows/source_shadow_frame_tu15_generated.cpp': ('179a40',),
        'rendering/effects/source_lens_flare_tu15_generated.cpp': ('179a40',),
    }
    copies = {}
    bodies = []
    for path, names in paths.items():
        text = (root / path).read_text()
        if '179df0' in names:
            if hashlib.sha256(text.encode()).hexdigest() != 'e00ad4d9bace419d712d7536c98796612a709e9758308126e1f4f57ba7b398ae':
                raise ValueError('Recheck the TU1.5 effect update and occupied slot scan')
            start = text.index('std::uint32_t sign_extend(')
            bodies.append(text[start:text.index('\n}', start) + 2])
        addresses = {int(k, 16): int(v, 16) for k, v in CASE.findall(MAPPING.search(text)['cases'])}
        for name in names:
            found = frame.body(text, name, complete_cfg=True)
            raw = found[0]
            literal = raw[:raw.index('{') + 1] + '\n' + raw[raw.index('if(s.services.instruction)'):]
            for match in CALL.finditer(literal):
                address = int(match[1], 16)
                if addresses.get(address) != address:
                    raise ValueError(f'Remapped slot operand {address:#x} in {path}')
            body = CALL.sub(r'\1u', literal)
            if name not in ('16ea60', '179df0') and not frame.admitted(text, name):
                raise ValueError(f'Changed TU1.5 slot caller in {path}')
            # Lens has a direct 17C710. Shadow takes the same child via
            # dispatch. Exercise each original against the installed bridge.
            label = name + ('_lens' if name == '179a40' and 'lens_flare' in path else '')
            if label in copies:
                if copies[label] != body:
                    raise ValueError(f'TU1.5 slot copies differ for {name} in {path}')
                continue
            copies[label] = body
            bodies.append(body.replace(f'run_{name}(', f'run_{label}(', 1))
            if name not in ('16ea60', '179df0'):
                invoke = frame.bridge(name, found).format(reference=f'run_{label}')
                bodies.append(f'static void bound_{label}(WorldState &s) {{\n'
                              f'    if (!{invoke}) run_{label}(s);\n}}')
    return [body.encode() for body in bodies]


def pair_cache(source, simplex=False):
    import native_collision_pair_2f88d0_replacements as pair

    support = source.read_text()
    world = (source.parent / 'runtime/physics_world_runtime_generated.cpp').read_text()
    if hashlib.sha256(world.encode()).hexdigest() != '9555c06267c7d7c4ededc539dda324ab9fc5f782b2b4d9552e8889016356a29c':
        raise ValueError('Recheck TU1.5 collision cache, shape owners and virtual dispatch')
    if hashlib.sha256(support.encode()).hexdigest() != '03215d994704c27fae6d0a4dcae04b5873dec9fd3c600cdca61b79d993e2e022':
        raise ValueError('Recheck TU1.5 sphere, box and shape owner bodies')
    selected = dict(re.findall(r'case (0x[0-9a-f]+u):return (0x[0-9a-f]+u);',
                               world.split('std::uint32_t selected(', 1)[1].split('\n', 1)[0]))
    start = world.index('std::uint32_t canonical_branch(')
    bodies = [world[start:world.index('\n', start)]]
    swept = ('2e22a0', '2e22b0', '3037c0', '3037f0', '2e42a0')
    shapes = ('306750', '306790', '2e8d20')
    groups = (
            (world, 'ObservedWorldState', ('2e0a60', '9ddc0', '2e0ba0', '2e0c70', '2e0cc0', '2e4360',
                                           '1f1d20', '253ee0', '305560', '309860', '1f3320', '1f2420',
                                           'a0120', 'a47b0', *swept)),
            (support, 'WorldState', ('2e8d70', 'ad740', '303800', '2e9140', 'ad710', '31cae0', '315990', *shapes)))
    if simplex:
        groups = ((world, 'ObservedWorldState', ('1f1d20', '30ae40', *swept)),
                  (support, 'WorldState', shapes))
    start = world.index('std::uint32_t sign_extend(')
    bodies.append(world[start:world.index('\n}', start)+2])
    for unit, state, entries in groups:
        for name in entries:
            start = unit.index(f'static void run_{name}({state} &s) {{')
            literal = unit.index('\nif(s.services.instruction)', start)
            body = unit[start:unit.index('\n', start)] + unit[literal:unit.index('\n}', literal)+2]
            body = re.sub(r'world_observation_pc\(0x[0-9a-f]+u,(0x[0-9a-f]+u),s\)', r'\1', body)
            body = re.sub(r'selected\((0x[0-9a-f]+u),s.image\)', lambda m: selected[m[1]], body)
            if simplex and unit is support:
                body = body.replace('(WorldState &s)', '(ObservedWorldState &s)')
            # The native polygon hook precedes the body. Its arithmetic helpers
            # keep TU1.5 operand order in the retained body as well.
            for op in ('mul_ps', 'add_ps', 'sub_ps'):
                body = body.replace(f'_mm_{op}(', f'oracle_{op}(')
            if name in swept:
                body = body.replace('_mm_add_ss(', 'oracle_add_ss(')
            body = body.replace('r(s.memory,', 'record_read(s.memory,')
            body = body.replace('v(s.memory,', 'record_vector(s.memory,')
            body = body.replace('s.pop()', 'record_pop(s)')
            if name == '1f2420':
                for callee in ('2e5bc0', '1f26b0', '1f2db0'):
                    body = body.replace(f'run_{callee}(s);', f'query_callback(s,{selected[f"0x{callee}u"]});')
            if name in ('1f3320', '2e9140'):
                body = body.replace('dispatch(s,', 'mopp_dispatch(s,')
                for callee, site in (('1f2db0', '1f7c1c'), ('1f16f0', '1f7c5b'), ('27f9f0', '1f7cc3')):
                    body = body.replace(f'run_{callee}(s);',
                                        f'mopp_dispatch(s,{selected[f"0x{callee}u"]},0x{site}u,false);')
            if name == '30ae40':
                # Stop at each actual continuation. Both first-shape
                # attempts have their own return and blocked branch.
                bodies.append(body[:body.index('L30af10:')].replace('goto L30af10;', 'return;') + '}')
                for label, pc, site, branch, blocked, candidate in (
                        ('first_support', '30ee84', '30b3be', '30b784', 'second_support', 'first_candidate'),
                        ('support', '30f274', '30b822', '30b968', 'last_first', 'second_candidate'),
                        ('last_support', '30f458', '30b99e', '30bae7', 'finalize', 'first_candidate')):
                    start = body.index(f'if(s.services.instruction){{s.services.instruction(0x{pc}u);')
                    end = body.index('\n', body.index(f'dispatch(s,target,0x{site}u,false);', start))
                    stage = body[start:end].replace(f'goto L{branch};', f'return Next::{blocked};')
                    bodies.append(f'static Next {label}(ObservedWorldState &s) {{\n' + stage +
                                  f'\nreturn Next::{candidate};\n}}')
                start = body.index('L30b91b: ') + len('L30b91b: ')
                end = body.index('goto L30af10;', start)
                bodies.append('static Next transform(ObservedWorldState &s) {\n' +
                              body[start:end] + 'return Next::iteration;\n}')
                for label, pc, end, rejected in (
                        ('first_candidate', '30eeb1', '30b4b5', '30b784'),
                        ('second_candidate', '30f315', '30b91b', '30b968'),
                        ('last_candidate', '30f491', '30ba91', '30bae7')):
                    start = body.index(f'if(s.services.instruction){{s.services.instruction(0x{pc}u);')
                    stage = body[start:body.index(f'L{end}:', start)]
                    stage = stage.replace('goto L30af10;', 'return true;').replace('_mm_add_ss(', 'oracle_add_ss(')
                    if pc == '30f315':
                        stage += 'L30b91b: return true;\n'
                    bodies.append(f'static bool {label}(ObservedWorldState &s) {{\n' + stage +
                                  f'L{rejected}: return false;\n}}')
            else:
                bodies.append(body)
    if simplex:
        return [body.encode() for body in bodies]
    death = (source.parent.parent / 'gameplay/units/death_cycle_runtime_tu15_generated.cpp').read_text()
    if hashlib.sha256(death.encode()).hexdigest() != 'd7539dd9ba2f1f9e13131c1cef6c4779d5e816e416a8029978b84bf74bc4b8fa':
        raise ValueError('Recheck MOPP 30AA70 and sphere bounds 2E8D90')
    mapping = dict(re.findall(r'case (0x[0-9a-f]+u):return (0x[0-9a-f]+u);',
                              death.split('std::uint32_t selected(', 1)[1].split('\n', 1)[0]))
    for name in ('std::uint32_t native_single_spill(', 'static void run_2e8d90(WorldState &s) {'):
        start = death.index(name)
        body = death[start:death.index('\n}', start) + 2]
        body = re.sub(r'selected\((0x[0-9a-f]+u),s.image\)', lambda m: mapping[m[1]], body)
        # The prepared TU1.5 sphere owner pins ADDPS operand order too.
        bodies.append(body.replace('_mm_add_ps(', 'oracle_add_ps('))
    for label, first, after in (('mopp_shape', '30b624', '30b637'), ('mopp_collector', '30b671', '30b699')):
        start = death.index(f'if(s.services.instruction){{s.services.instruction(0x{first}u);')
        end = death.index(f'if(s.services.instruction){{s.services.instruction(0x{after}u);', start)
        body = re.sub(r'selected\((0x[0-9a-f]+u),s.image\)', lambda m: mapping[m[1]], death[start:end])
        bodies.append(f'static void {label}(WorldState &s) {{\n' +
                      body.replace('dispatch(s,', 'mopp_dispatch(s,') + '}')
    parent = pair.original(support)
    start = parent.index('L2f8950: ') + len('L2f8950: ')
    end = parent.index('L2f8964:', start)
    bodies.append('static void call_site(WorldState &s) {\n' + parent[start:end] + '}')
    # Preserve both the original pushes and the dispatch. Stop on the
    # first instruction after each call to inspect the live return state.
    for label, first, last in (('relative_site', '2f8909', '2f892e'),
                               ('shape_site', '2f892e', '2f8935'),
                               ('contact_site', '2f899c', '2f89ba'),
                               ('normal_site', '2f89ba', '2f89d2')):
        start = parent.index(f'if(s.services.instruction){{s.services.instruction(0x{first}u);')
        end = parent.index(f'if(s.services.instruction){{s.services.instruction(0x{last}u);', start)
        bodies.append(f'static void {label}(WorldState &s) {{\n' + parent[start:end] + '}')
    start = support.index('L2f49e3: ') + len('L2f49e3: ')
    end = support.index('if(s.services.instruction){s.services.instruction(0x2f4a00u);', start)
    bodies.append('static void collection_site(WorldState &s) {\n' + support[start:end] + '}')
    for label, first, after in (('bounds_call', '2f4a00', '2f4a18'),
                                ('query_call', '2f4a18', '2f4a59'),
                                ('filter_call', '2f4ac5', '2f4ae1'),
                                ('shape_call', '2f4ae3', '2f4af7')):
        start = support.index(f'if(s.services.instruction){{s.services.instruction(0x{first}u);')
        end = support.index(f'if(s.services.instruction){{s.services.instruction(0x{after}u);', start)
        bodies.append(f'static void {label}(WorldState &s) {{\n' + support[start:end] + '}')
    # 304130 reloads both arguments before testing a contact and its flag.
    start = world.index('if(s.services.instruction){s.services.instruction(world_observation_pc(0x300690u,0x304170u,s));}')
    end = world.index('if(s.services.instruction){s.services.instruction(world_observation_pc(0x3006aeu,0x30418eu,s));}', start)
    call = re.sub(r'world_observation_pc\(0x[0-9a-f]+u,(0x[0-9a-f]+u),s\)', r'\1', world[start:end])
    call = re.sub(r'selected\((0x[0-9a-f]+u),s.image\)', lambda m: selected[m[1]], call)
    bodies.append('static void weld_call(WorldState &s) {\n' + call + '}')
    bodies.extend((pair.reference(support, replay=False), pair.reference(support)))
    return [body.encode() for body in bodies]


def main(source, target):
    data = source.read_bytes()
    if hashlib.sha256(data).hexdigest() != '03215d994704c27fae6d0a4dcae04b5873dec9fd3c600cdca61b79d993e2e022':
        raise ValueError('TU1.5 frame reference changed. Recheck the instruction and child contracts.')
    bodies = []
    groups = {
        'tick_reference.inc': ('10dd10', 'be4a0', 'b8f40', 'b9090', 'b9180'),
        'slide_reference.inc': ('30bd0', '1fb120', '1fad40'),
        'motion_reference.inc': ('30bd0', '1f9720', '1f8b30'),
        'support_reference.inc': ('1fa1a0',),
        'marker_reference.inc': (),
        'reset_reference.inc': (),
        'trigger_reference.inc': (),
        'search_reference.inc': ('1e5810',),
        'descriptor_nodes_reference.inc': ('1e3270', '1e5af0', '1e5c80', '1e3150',
                                           '1cee60', '1cf700', '1cec60', '1ce810', '1ce950'),
        'resource_query_reference.inc': (),
        'geometry_read_reference.inc': ('130eb0',),
        'item_detach_reference.inc': ('1d9f10',),
        'slots_reference.inc': (),
        'pair_cache_reference.inc': (),
        'simplex_reference.inc': (),
    }
    if target.name == 'item_detach_reference.inc':
        # The item notification caller is in the support unit. Both child
        # bodies and the TU1.5 address selector come from the scene unit.
        scene = (source.parent.parent / 'rendering/renderer/source_scene_device_constructor_tu15_generated.cpp').read_bytes()
        if hashlib.sha256(scene).hexdigest() != 'f517aae9c1e5581dda02dd7d81509f9f1845e4b49e0f71a90739ca802233f61a':
            raise ValueError('Recheck the TU1.5 item detach owners and address selector')
        start = scene.index(b'std::uint32_t selected(')
        bodies.append(scene[start:scene.index(b'\n', start)])
        for name in ('3165d0', '315cb0'):
            start = scene.index(f'static void run_{name}(WorldState &s) {{'.encode())
            bodies.append(scene[start:scene.index(b'\n}', start)+2])
    if target.name == 'resource_query_reference.inc':
        bodies.extend(resource_query(source))
    if target.name == 'geometry_read_reference.inc':
        # Compile the exact production job and checked World callback into
        # the test owner, alongside the retained 130EB0 instruction body.
        world = (source.parent / 'physics_live_world_tu15.cpp').read_bytes()
        at = world.index(b'    std::uint32_t submit_geometry_read(')
        helper = world[at:world.index(b'\n    }', at) + 6]
        at = world.index(b'        if(c.instruction==0x130f68u && c.target==0x1a3b70u && !c.tail) {')
        callback = world[at:world.index(b'\n        }', at) + 10]
        bodies.extend([b'#ifdef HALO2_GEOMETRY_TEST_OWNER', helper,
                       b'void checked(SourcePhysicsContactMemory& m, const SourcePhysicsContactRuntimeCall& c,',
                       b'             SourcePhysicsWorldRuntimeAbi& a) {', callback,
                       b'throw std::logic_error("wrong geometry callback"); }', b'#else'])
    if target.name == 'slots_reference.inc':
        bodies.extend(slots(source))
    if target.name == 'pair_cache_reference.inc':
        bodies.extend(pair_cache(source))
    if target.name == 'simplex_reference.inc':
        bodies.extend(pair_cache(source, simplex=True))
    if target.name in ('reset_reference.inc','trigger_reference.inc'):
        effects = (source.parent.parent / 'gameplay/units/death_cycle_runtime_tu15_generated.cpp').read_bytes()
        if hashlib.sha256(effects).hexdigest() != 'd7539dd9ba2f1f9e13131c1cef6c4779d5e816e416a8029978b84bf74bc4b8fa':
            raise ValueError('Recheck the effect reset and trigger paths')
        for helper in ('sign_extend', 'native_single_spill'):
            start = effects.index(f'std::uint32_t {helper}('.encode())
            bodies.append(effects[start:effects.index(b'\n}', start)+2])
        start = effects.index(b'std::uint32_t selected(')
        bodies.append(effects[start:effects.index(b'\n', start)])
        for name in (('108040',) if target.name == 'trigger_reference.inc' else ('17aab0', '17b130', '17dc60')):
            signature = f'static void run_{name}(WorldState &s) {{'.encode()
            start = effects.index(signature)
            # Bypass the installed dispatcher, retain the complete Xbox body.
            literal = effects.index(f'\nif(s.services.instruction){{s.services.instruction(0x{name}u);'.encode(), start)
            bodies.append(signature + effects[literal:effects.index(b'\n}', literal)+2])
    if target.name == 'marker_reference.inc':
        vehicle = (source.parent / 'vehicles/physics_vehicle_motion_generated.cpp').read_bytes()
        if hashlib.sha256(vehicle).hexdigest() != '2aedab2ca8c33ffc6b63e8d2ac11eb2f163f5f36a3b3b2b7d12bc296da0fde8a':
            raise ValueError('Recheck the TU1.5 vehicle owner and its address map')
        selected = vehicle.index(b'std::uint32_t selected(')
        bodies.append(vehicle[selected:vehicle.index(b'\n', selected)])
        start = vehicle.index(b'Lb9b90: if(')
        bodies.append(b'void parent(MotionState &s) {\n' + vehicle[start:vehicle.index(b'\n}', start)+2])
        sites = re.findall(rb's.services.instruction\((0x[0-9a-f]+u)\)', bodies[-1])
        if len(sites) != 44:
            raise ValueError('Unexpected TU1.5 parent site count')
        bodies.append(b'constexpr std::array sites{' + b','.join(sites) + b'};')
    if target.name in ('support_reference.inc', 'descriptor_nodes_reference.inc'):
        start = data.index(b'std::uint32_t sign_extend(')
        bodies.append(data[start:data.index(b'\n}', start) + 2])
    if target.name == 'motion_reference.inc':
        planar = (source.parent.parent / 'gameplay/multiplayer/source_multiplayer_engines_tu15_generated.cpp').read_bytes()
        if hashlib.sha256(planar).hexdigest() != '1caff100ae59ec016c8546e6163359f0e0ec9afc673097048a78ac8c863c3f22':
            raise ValueError('TU1.5 planar normalization reference changed')
        for signature in (b'std::uint32_t native_single_spill(', b'static void run_2b3e0(WorldState &s) {'):
            start = planar.index(signature)
            bodies.append(planar[start:planar.index(b'\n}', start) + 2])
        bodies.append(b'void dispatch(WorldState&,std::uint32_t,std::uint32_t,bool);')
        for op in ('fsin', 'fcos'):
            start = data.index(f'long double native_{op}('.encode())
            bodies.append(data[start:data.index(b'\n}', start) + 2])
    for name in groups[target.name]:
        start = data.index(f'static void run_{name}(WorldState &s) {{'.encode())
        end = data.index(b'\n}', start) + 2
        body = data[start:end]
        if target.name == 'descriptor_nodes_reference.inc':
            # Run the complete source functions, bypassing the pre-existing
            # descriptor, lifecycle, resource and record lookup adapters.
            literal = body.index(f'\nif(s.services.instruction){{s.services.instruction(0x{name}u);'.encode())
            body = body[:body.index(b'\n')] + body[literal:]
        if name == '1e5810':
            prefix = b'\n    if(halo2::native_record_search_detail::bridge(s))return;'
            if body.count(prefix) != 1:
                raise ValueError('Unexpected native record search adapter')
            body = body.replace(prefix, b'')
        bodies.append(body)
    if target.name == 'geometry_read_reference.inc':
        # Include just the complete resident return. A miss is outside
        # this comparison and must keep the normal 130980 controller.
        start = data.index(b'if(s.services.instruction){s.services.instruction(0x130980u);')
        stop = data.index(b'\nL1309b3:', start)
        resident = data[start:stop]
        if resident.count(b'goto L1309b3;') != 1 or b'0x1309b2u' not in resident:
            raise ValueError('Unexpected resident resource exit')
        bodies.extend([b'static void resident(WorldState &s) {',
                       resident.replace(b'goto L1309b3;', b'throw std::logic_error("not resident");'),
                       b'}'])
        bodies.append(b'#endif')
    with tempfile.TemporaryDirectory(dir=target.parent) as work:
        include = Path(work) / target.name
        include.write_bytes(b'\n'.join(bodies) + b'\n')
        include.replace(target)


if __name__ == '__main__':
    main(*map(Path, sys.argv[1:]))
