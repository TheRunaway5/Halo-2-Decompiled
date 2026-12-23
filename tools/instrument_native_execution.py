#!/usr/bin/env python3
"""Instrument disposable post-binding aliases without changing service admission."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import subprocess
import sys
from tempfile import TemporaryDirectory

ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'tools'))
from generated_routine_ownership import function_bodies,literal_callbacks,masked,CANONICAL_ONLY_CALLBACK_SOURCES
from perf_4k60.census_common import callback_image_scope,EXPRESSION,HEX
from native_service_observations import native_service_observation

NON_CODE=re.compile(r'//[^\n]*|/\*.*?\*/|"(?:\\.|[^"\\])*"|\'(?:\\.|[^\'\\])*\'',re.S)
CALL_RECEIVER=r'(?:[A-Za-z_]\w*(?:\(\))?\.)*instruction(?:_literal)?'
GUARD=re.compile(r'\bif\s*\(\s*(?P<predicate>s\.gp\[1\]\s*&&\s*)?(?P<receiver>'+CALL_RECEIVER+r')\s*\)\s*(?P<brace>\{\s*)?(?P=receiver)\s*\(')
# A retained instruction may preserve host FP around its service callback.
# Own the complete guard, so an absent callback still counts the translated
# instruction. Additional lambda statements or an else remain unsupported.
SCOPED_GUARD=re.compile(r'\bif\s*\(\s*(?P<receiver>(?:s\.)?services\.instruction)\s*\)\s*'
    r'[A-Za-z_]\w*\.io\s*\(\s*\[&\]\s*\{\s*(?P=receiver)\s*\(\s*'
    r'0x[0-9a-fA-F]+[uU]?\s*\)\s*;\s*\}\s*\)\s*;')
LITERAL=re.compile(r'\b'+CALL_RECEIVER+r'\s*\(')
SERVICE=re.compile(r'\b(?:s\.)?services\.instruction\s*\(')
LITERAL_PC=re.compile(rf'(?:{EXPRESSION}|\(s\.image==SourcePhysicsContactImage::MapPack11\?{HEX}:{HEX}\))')
INCLUDE='#include "halo2/native_execution_accounting.hpp"\n'
SCOPE='halo2_execution_scope_8ef3'
# The name only identifies a possible canonical owner. Admission also
# requires reproducing the complete prepared unit byte for byte.
SPECIALIZED_REFERENCE=re.compile(r'native_[a-z0-9_]+_reference_([0-9a-f]+)(?:_[a-z][a-z0-9_]*)?')
LIVE_SUPPORT='src/physics/physics_live_support_tu15_generated.cpp'
GENERATED_NATIVE_WRAPPER=re.compile(
    r'^(?:\[\[gnu::noinline\]\] )?static void run_[0-9a-f]+\((?:ObservedWorldState|WorldState|State) &s\) \{')
PRODUCTION_OPERANDS={
    LIVE_SUPPORT: ('--bind-live-support-native-entries','--bind-bsp-contact-visit','--bind-tu15-crc32-external-parent'),
    'src/rendering/effects/source_effect_particle_frame_tu15_generated.cpp': ('--bind-tu15-crc32-external-parent',),
    'src/gameplay/units/source_combat_action_tu15_generated.cpp': ('--bind-combat-native-entries',),
    'src/campaign/ai/source_campaign_ai_actor_behavior_tu15_generated.cpp': ('--bind-actor-behavior-crt-entries',),
    'src/rendering/effects/source_lens_query_tu15_generated.cpp': ('--bind-stock-hostility-children',),
    'src/rendering/effects/source_lens_flare_tu15_generated.cpp': (),
    'src/gameplay/multiplayer/source_multiplayer_engines_tu15_generated.cpp':
        ('--bind-stock-hostility-children','--bind-file-seek'),
    'src/gameplay/vehicles/source_vehicle_director_tu15_generated.cpp': ('--bind-vehicle-magnification',),
    'src/gameplay/units/death_object_phases_generated.cpp': ('--bind-mappack-related-object',),
    'src/physics/runtime/physics_world_runtime_generated.cpp': ('--bind-crt-allocation',),
    'src/physics/runtime/physics_contact_runtime_generated.cpp': (),
    'src/physics/vehicles/physics_vehicle_motion_generated.cpp': (),
    'src/gameplay/units/death_world_scheduler_generated.cpp': ('--bind-object-heap-pressure',),
    'src/physics/collision/source_segment_collision_generated.cpp': ('--bind-mappack-segment-sphere',),
    'src/gameplay/units/death_startup_runtime_generated.cpp': ('--bind-crt-allocation','--bind-bsp-contact-visit'),
    'src/network/source_network_session_startup_tu15_generated.cpp': ('--bind-file-seek',),
    'src/assets/source_cache_startup_tu15_generated.cpp': ('--bind-cache-language',),
    'src/runtime/source_map_world_support_tu15_generated.cpp': ('--bind-map-world-crt','--bind-tu15-crc32-initializer'),
    'src/campaign/source_campaign_cinematic_tu15_generated.cpp': ('--bind-tu15-crc32-initializer',),
    'src/rendering/effects/source_lens_draw_tu15_generated.cpp': ('--bind-tu15-crc32-initializer',),
    'src/rendering/renderer/source_renderer_tail_storage_tu15_generated.cpp': ('--bind-tu15-crc32-initializer',),
    'src/gameplay/units/source_player_departure_tu15_generated.cpp': ('--bind-full-stack-probe',),
    'src/rendering/shadows/source_shadow_frame_tu15_generated.cpp': ('--bind-full-stack-probe',),
    'src/physics/physics_pool_startup_runtime_generated.cpp': ('--bind-legacy-crt-bounded-bytes',),
    'src/campaign/source_campaign_completion_tu15_generated.cpp': ('--bind-reverse-byte-search',),
    'src/campaign/source_campaign_dof_recipe_tu15_generated.cpp': ('--bind-crt-pow',),
    **{name: ('--bind-bounded-bytes','--bind-tu15-crc32-initializer') for name in (
        'src/campaign/scripting/source_recorded_animation_tu15_generated.cpp',
        'src/platform/source_final_startup_storage_tu15_generated.cpp',
        'src/rendering/renderer/source_render_object_startup_tu15_generated.cpp',
        'src/ui/source_ui_script_startup_tu15_generated.cpp',
    )},
    **{name: ('--bind-bounded-bytes',) for name in (
        'src/audio/source_startup_sound_storage_tu15_generated.cpp',
        'src/campaign/source_level_handles_new_map_tu15_generated.cpp',
        'src/rendering/renderer/source_renderer_debug_storage_tu15_generated.cpp',
        'src/rendering/renderer/source_renderer_transparent_storage_tu15_generated.cpp',
    )},
}
RAW_OPERANDS={
    'src/gameplay/units/death_object_phases_generated.cpp',
    'src/gameplay/units/death_world_scheduler_generated.cpp',
    'src/physics/collision/source_segment_collision_generated.cpp',
    'src/gameplay/units/death_startup_runtime_generated.cpp',
    'src/network/source_network_session_startup_tu15_generated.cpp',
}
LOOKUP_OPERANDS={
    'src/campaign/ai/source_ai_frame_tu15_generated.cpp',
    'src/gameplay/objects/source_object_material_tu15_generated.cpp',
    'src/gameplay/objects/source_sandbox_special_tu15_generated.cpp',
    'src/gameplay/units/source_unit_view_reset_tu15_generated.cpp',
    'src/gameplay/units/source_damage_delivery_runtime_generated.cpp',
    'src/rendering/effects/source_effect_particle_draw_tu15_generated.cpp',
    'src/rendering/models/source_model_render_tu15_generated.cpp',
    'src/rendering/renderer/source_scene_device_constructor_tu15_generated.cpp',
}
RAW_LOOKUP_OPERANDS={
    'src/gameplay/units/source_direct_damage_runtime_generated.cpp',
    'src/gameplay/units/source_vitality_runtime_generated.cpp',
    'src/gameplay/units/unit_object_runtime_generated.cpp',
}
PRODUCTION_REGISTRATIONS={
    LIVE_SUPPORT: 'native_live_support_entries',
    'src/physics/runtime/physics_world_runtime_generated.cpp': 'native_crt_allocation_entries',
    'src/gameplay/units/death_startup_runtime_generated.cpp': 'native_crt_allocation_entries',
}
DSP_SERVICE_OWNER='src/audio/dsp/native_tu15_sound_dsp_image_load_effects.hpp'
DSP_SERVICE_SYMBOL='deliver_publish_service_site'
DSP_SERVICE_CALL='this->s.services.instruction(0x38846eu);'


def sha(value):return hashlib.sha256(value.encode() if isinstance(value,str) else value).hexdigest()


def close_parenthesis(mask,opening):
    depth=0
    for index in range(opening,len(mask)):
        if mask[index]=='(':depth+=1
        elif mask[index]==')':
            depth-=1
            if not depth:return index+1
    raise ValueError('Unclosed instruction callback argument')


def after_space(mask,index):
    while index<len(mask) and mask[index].isspace():index+=1
    return index


def production_preparations(name):
    """Allowed post-binding preparations from NativeOperandSpecialization.cmake."""
    if name in PRODUCTION_OPERANDS:
        flags = PRODUCTION_OPERANDS[name]
        if name not in RAW_OPERANDS:
            yield 'specialize_native_operands.py', flags
        yield 'specialize_native_operands.py', (*flags,'--without-operand-specialization')
    elif name in LOOKUP_OPERANDS|RAW_LOOKUP_OPERANDS:
        if name in LOOKUP_OPERANDS:
            yield 'native_object_lookup_production.py', ('--specialize',)
        yield 'native_object_lookup_production.py', ()


def replay_preparation(canonical_text,name,script,flags):
    # Derive provenance from a fresh run over the canonical bytes. The input
    # alias and its neighboring receipt cannot authorize their own contents.
    with TemporaryDirectory(dir=os.environ.get('HALO2_TEST_SCRATCH')) as folder:
        directory=Path(folder)
        source=directory/Path(name).name
        output=directory/'prepared.cpp'
        source.write_text(canonical_text)
        command=[sys.executable,'-B',str(Path(__file__).with_name(script)),
                 '--source',str(source),'--output',str(output),*flags]
        result=subprocess.run(command,capture_output=True,text=True,check=False)
        if result.returncode:
            raise ValueError(f'{script} {" ".join(flags)} exited {result.returncode}: {result.stderr[-1800:]}')
        return output.read_text(), json.loads(output.with_suffix('.operands.json').read_text())


def instrument(text,canonical_text,canonical_name,*,embedded=False):
    if INCLUDE in text or SCOPE in text:raise ValueError('Execution accounting input is already instrumented')
    input_sha,canonical_sha=sha(text),sha(canonical_text)
    unit_key=sha(canonical_name+'\0'+canonical_sha+'\0'+input_sha)[:32]
    unit='::halo2::execution_accounting::unit_'+unit_key
    scope=callback_image_scope(canonical_text)
    edits=[];rows=[]
    canonical={match[1]:body for match,body in function_bodies(canonical_text)}
    prepared_receipt=None
    preparation=None

    def verified_specialization(kind,symbol):
        nonlocal prepared_receipt,preparation
        if prepared_receipt is not None:
            return prepared_receipt
        from specialize_native_operands import specialize
        failures=[]
        if canonical_name not in RAW_OPERANDS|RAW_LOOKUP_OPERANDS:
            try:
                expected,receipt=specialize(canonical_text)
                if expected==text:
                    prepared_receipt=receipt
                    preparation='specialize_native_operands.py'
                    return receipt
            except ValueError as error:
                failures.append(str(error))
        for script,flags in production_preparations(canonical_name):
            try:
                expected,receipt=replay_preparation(canonical_text,canonical_name,script,flags)
                if expected==text:
                    if receipt.get('canonical_sha256')!=canonical_sha or receipt.get('specialized_sha256')!=input_sha:
                        raise ValueError('Replayed production receipt does not match the canonical and prepared digests')
                    prepared_receipt=receipt
                    preparation=' '.join((script,*flags))
                    return receipt
            except ValueError as error:
                failures.append(str(error))
        diagnostic='; '.join(failures)
        raise ValueError(f'Alias {kind} failed complete operand specialization check: {symbol}'
                         + (f' ({diagnostic})' if diagnostic else ''))

    for match,body in function_bodies(text):
        symbol=match[1]
        origin=symbol
        introduced=False
        if symbol not in canonical:
            reference=SPECIALIZED_REFERENCE.fullmatch(symbol)
            if reference and reference[1] in canonical:
                verified_specialization('reference',symbol)
                origin=reference[1]
            elif (canonical_name in PRODUCTION_REGISTRATIONS and GENERATED_NATIVE_WRAPPER.match(body)
                  and 'halo2::native_' in body):
                # Whole-file replay and a per-owner registration are both
                # required to account for a wrapper with no canonical body.
                receipt=verified_specialization('native wrapper',symbol)
                registered=receipt.get(PRODUCTION_REGISTRATIONS[canonical_name],{})
                spatial=(receipt.get('native_spatial_owners',[]).count(symbol)==1
                         and canonical_name==LIVE_SUPPORT
                         and 'void source_run_physics_live_support_tu15(' in canonical_text)
                if (receipt.get('canonical_sha256')!=canonical_sha or receipt.get('specialized_sha256')!=input_sha
                        or not (symbol in registered or spatial)):
                    raise ValueError('Alias native wrapper has no exact specializer registration: '+symbol)
                introduced=True
            else:
                raise ValueError('Alias function is absent from canonical source: '+symbol)
        mask=NON_CODE.sub(lambda m:' '*len(m.group()),body)
        if introduced and LITERAL.search(mask):
            raise ValueError('Alias native wrapper contains an instruction callback: '+symbol)
        covered=[];sites=[];forwarders=[];predicates={}
        for guard in SCOPED_GUARD.finditer(mask):
            following=after_space(mask,guard.end())
            if re.match(r'else\b',mask[following:]):raise ValueError('Scoped instruction callback guard has an unsupported else clause')
            sites.append((guard.start(),guard.end()));covered.append((guard.start(),guard.end()))
        for guard in GUARD.finditer(mask):
            closed=close_parenthesis(mask,guard.end()-1)
            if not LITERAL_PC.fullmatch(mask[guard.end():closed-1].strip()):
                continue
            end=after_space(mask,closed)
            if end>=len(mask) or mask[end]!=';':raise ValueError('Instruction guard has no statement boundary')
            end+=1
            if guard['brace']:
                end=after_space(mask,end)
                if end>=len(mask) or mask[end]!='}':raise ValueError('Instruction guard owns additional statements')
                end+=1
            following=after_space(mask,end)
            if re.match(r'else\b',mask[following:]):raise ValueError('Instruction callback guard has an unsupported else clause')
            sites.append((guard.start(),end));covered.append((guard.start(),end))
            if guard['predicate']:predicates[guard.start()]='s.gp[1]'
        dsp_service=(canonical_name==DSP_SERVICE_OWNER and symbol==DSP_SERVICE_SYMBOL and
                     native_service_observation(canonical_name,canonical_sha,symbol))
        if dsp_service:
            # The native DSP adapter surrounds this one actual service call
            # with state publication and reload. Count at the invocation and
            # leave its admission checks and surrounding statements intact.
            if mask.count(DSP_SERVICE_CALL)!=1 or text!=canonical_text:
                raise ValueError('Native DSP service callback differs from the audited source')
            start=mask.index(DSP_SERVICE_CALL)
            span=(start,start+len(DSP_SERVICE_CALL))
            sites.append(span);covered.append(span)
        for callback in SERVICE.finditer(mask):
            if not any(a<=callback.start()<b for a,b in covered):
                closed=close_parenthesis(mask,callback.end()-1)
                if LITERAL_PC.fullmatch(mask[callback.end():closed-1].strip()):
                    raise ValueError(f'Unowned literal service instruction call in{canonical_name}:run_{symbol}')
                forwarders.append(body[callback.start():closed])
        for callback in LITERAL.finditer(mask):
            if any(a<=callback.start()<b for a,b in covered):continue
            closed=close_parenthesis(mask,callback.end()-1)
            if not LITERAL_PC.fullmatch(mask[callback.end():closed-1].strip()):
                forwarders.append(body[callback.start():closed]);continue
            end=after_space(mask,closed)
            if end>=len(mask) or mask[end]!=';':raise ValueError('Literal instruction call is not a statement')
            sites.append((callback.start(),end+1))
        sites.sort()
        if any(b>c for (a,b),(c,d) in zip(sites,sites[1:])):raise ValueError('Overlapping literal instrumentation sites')
        for start,end in sites:
            original=body[start:end]
            count=(('if('+predicates[start]+')') if start in predicates else '')+'::halo2::execution_accounting::record_literal(halo2_execution_counter_8ef3);'
            edits.append((match.start()+start,match.start()+end,'{'+count+original+'}'))
        image=('::halo2::execution_accounting::runtime_image(this->s)' if dsp_service else
               '::halo2::execution_accounting::runtime_image(s)' if match.state_type else
               '1u' if scope=='tu15' else '0u' if scope=='map-pack11' else '2u')
        forwarders=sorted(set(forwarders))
        declaration=(f'\nstatic ::halo2::execution_accounting::Counter halo2_execution_counter_8ef3'
                     f'{{&{unit},"{symbol}",{len(sites)}u,{len(forwarders)}u}};\n'
                     f'::halo2::execution_accounting::Scope {SCOPE}'
                     '{halo2_execution_counter_8ef3,'+image+'};\n')
        edits.append((match.end(),match.end(),declaration))
        semantics=('generated_native_wrapper' if introduced else
            'specialized_reference_sites' if origin!=symbol else
            'native_service_observation_sites'if native_service_observation(canonical_name,canonical_sha,symbol)else
            'retained_generated_body_sites' if canonical_name.endswith('_generated.cpp') else
            'instruction_shape_candidate_requires_review' if len(sites)>=3 and re.search(r'\b\w+\.(?:gp\s*\[|reg\s*\(|set\s*\(|flags\.)|iterator_flags\(',mask) else
            'literal_observer_or_instruction_shape_unclassified')
        rows.append(dict(symbol=symbol,function_name=match.function_name,state_type=match[2],
                         canonical_body_sha256=None if introduced else sha(canonical[origin]),
                         input_body_sha256=sha(body),literal_sites=len(sites),
                         source_body_semantics=semantics,
                         dynamic_instruction_forwarders=forwarders))
        if origin!=symbol:rows[-1]['canonical_reference_owner']=origin
    # The configured graph deliberately retains some _generated.cpp filenames
    # after all direct instruction-shaped bodies move to native providers.
    # Preserve the exact unchanged unit and still inspect its local headers.
    # function_bodies() above has already refused any orphan literal site.
    if not rows and (embedded or text!=canonical_text or not canonical_name.endswith('_generated.cpp')):
        raise ValueError('No generated function definitions to instrument')
    pieces=[];cursor=0
    for start,end,replacement in sorted(edits):
        if start<cursor:raise ValueError('Overlapping generated source edits')
        pieces.extend((text[cursor:start],replacement));cursor=end
    pieces.append(text[cursor:]);text=''.join(pieces)
    identity=(f'namespace halo2::execution_accounting {{ inline constexpr UnitIdentity unit_{unit_key}'
              '{'+','.join(json.dumps(value) for value in (canonical_name,canonical_sha,input_sha,scope))+'}; }\n')
    if not embedded and rows:text=INCLUDE+identity+text
    manifest=dict(schema='native-execution-instrumentation-v1',canonical_source=canonical_name,
        canonical_sha256=canonical_sha,input_sha256=input_sha,output_sha256=sha(text),
        callback_image_scope=scope,functions=rows,function_count=len(rows),
        callback_address_identity=('canonical-only; production remapper unauthenticated'if canonical_name in CANONICAL_ONLY_CALLBACK_SOURCES else 'literal source observation namespace'),
        runtime_state_image_proves_actual_pc_mapping=False,
        source_filename_scope='generated' if canonical_name.endswith('_generated.cpp') else 'nongenerated',
        literal_sites=sum(row['literal_sites'] for row in rows),
        function_entry_scope_before_native_prefix=True,service_callbacks_replaced=False,
        native_admission_state_modified=False,canonical_source_modified=False,
        counter_semantics='literal callback/statement sites, including repeated-string observations; nongenerated observer boundaries require semantic review',
        native_closure_proved=False)
    if preparation:
        manifest['verified_preparation']=preparation
    return text,manifest


def unit_declaration(canonical_name,canonical_text,input_text):
    key=sha(canonical_name+'\0'+sha(canonical_text)+'\0'+sha(input_text))[:32]
    values=(canonical_name,sha(canonical_text),sha(input_text),callback_image_scope(canonical_text))
    return 'namespace halo2::execution_accounting { inline constexpr UnitIdentity unit_'+key+'{'+','.join(json.dumps(value)for value in values)+'}; }\n'


QUOTED_INCLUDE=re.compile(r'^[ \t]*#[ \t]*include[ \t]+"([^"\n]+)"[^\n]*',re.M)


def instrument_translation(text,canonical_text,canonical_name,root):
    """Inline accounted local headers at their original inclusion boundary.

    Header functions retain their own canonical source/hash identity. Global
    identity declarations precede all original namespaces; lambda captures and
    service callbacks are untouched. Only the disposable CPP is rewritten.
    """
    root=Path(root).resolve();dependencies=set();embedded={};declarations={};active=set()
    def includes(value,source):
        mask=masked(value);edits=[]
        for match in QUOTED_INCLUDE.finditer(value):
            if not mask[match.start():match.end()].lstrip().startswith('#'):continue
            path=next((p.resolve()for p in (source.parent/match[1],root/'src'/match[1],root/'include'/match[1])if p.is_file()),None)
            if path is None or not path.is_relative_to(root/'src'):continue
            dependencies.add(path)
            if path in active:continue
            active.add(path);original=path.read_text();rewritten,children=includes(original,path);active.remove(path)
            relative=str(path.relative_to(root));own=any(literal_callbacks(masked(original)))
            if own:
                rewritten,receipt=instrument(original,original,relative,embedded=True)
                rewritten,_=includes(rewritten,path)
                declarations[relative]=unit_declaration(relative,original,original)
                receipt['embedded_in']=canonical_name;embedded[relative]=receipt
            if not own and not children:continue
            # Preserve pragma-once semantics when a header is embedded into the
            # containing CPP, including repeated includes from another header.
            if re.search(r'^\s*#\s*pragma\s+once\s*$',rewritten,re.M):
                guard='HALO2_ACCOUNTED_HEADER_'+sha(relative)[:24].upper()
                rewritten=re.sub(r'^\s*#\s*pragma\s+once\s*$',f'#ifndef {guard}\n#define {guard}',rewritten,count=1,flags=re.M)+'\n#endif\n'
            if own:embedded[relative]['output_sha256']=sha(rewritten)
            marker=sha(relative)[:24]
            replacement=f'// HALO2_ACCOUNTED_HEADER_BEGIN {marker}\n'+rewritten+f'\n// HALO2_ACCOUNTED_HEADER_END {marker}'
            edits.append((match.start(),match.end(),replacement))
        for start,end,replacement in reversed(edits):value=value[:start]+replacement+value[end:]
        return value,bool(edits)
    generated,manifest=instrument(text,canonical_text,canonical_name)
    generated,_=includes(generated,root/canonical_name)
    if declarations:generated=INCLUDE+''.join(declarations[key]for key in sorted(declarations))+generated
    manifest['embedded_units']=[embedded[key]for key in sorted(embedded)]
    manifest['output_sha256']=sha(generated)
    manifest['include_dependencies']=[str(path.relative_to(root))for path in sorted(dependencies)]
    return generated,manifest,dependencies


def encode_manifest(manifest):
    encoded=json.dumps(manifest,indent=2,sort_keys=True)+'\n'
    if len(encoded.encode())>1_048_576:
        encoded=json.dumps(manifest,separators=(',',':'),sort_keys=True)+'\n'
    if len(encoded.encode())>1_048_576 and manifest.get('schema')=='native-execution-instrumentation-v1':
        # Large units retain a reference body alongside each new native
        # admission. Store the shared field names once, preserving order,
        # optional keys, body hashes and all callback evidence.
        rows=manifest['functions']
        if rows:
            columns=sorted(set.intersection(*(set(row) for row in rows)))
            packed=dict(manifest,schema='native-execution-instrumentation-v2',function_columns=columns)
            packed['functions']=[[*(row[k] for k in columns),
                                  {k:v for k,v in row.items() if k not in columns}] for row in rows]
            encoded=json.dumps(packed,separators=(',',':'),sort_keys=True)+'\n'
    if len(encoded.encode())>1_048_576:raise ValueError('Instrumentation manifest exceeds bounded report size')
    return encoded


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--source',type=Path,required=True)
    parser.add_argument('--canonical',type=Path,required=True)
    parser.add_argument('--root',type=Path,default=ROOT)
    parser.add_argument('--output',type=Path,required=True)
    parser.add_argument('--manifest',type=Path,required=True)
    parser.add_argument('--depfile',type=Path)
    args=parser.parse_args()
    source,canonical,output=args.source.resolve(),args.canonical.resolve(),args.output.resolve()
    if output in (source,canonical):parser.error('Instrument a separate disposable alias, never canonical/input source')
    owner=os.environ.get('HALO2_TEST_SCRATCH')
    if not owner or not output.is_relative_to(Path(owner).resolve()) or not args.manifest.resolve().is_relative_to(Path(owner).resolve()):
        parser.error('Instrumentation outputs require the enclosing HALO2_TEST_SCRATCH owner')
    relative=str(canonical.relative_to(args.root.resolve()))
    generated,manifest,dependencies=instrument_translation(source.read_text(),canonical.read_text(),relative,args.root)
    manifest.update(generator='tools/instrument_native_execution.py',generator_sha256=sha(Path(__file__).read_bytes()))
    encoded=encode_manifest(manifest)
    output.parent.mkdir(parents=True,exist_ok=True);output.write_text(generated)
    args.manifest.parent.mkdir(parents=True,exist_ok=True)
    args.manifest.write_text(encoded)
    if args.depfile:
        depfile=args.depfile.resolve()
        if not depfile.is_relative_to(Path(owner).resolve()):parser.error('Depfile requires the enclosing scratch owner')
        escape=lambda path:str(path).replace('\\','\\\\').replace(' ','\\ ').replace('#','\\#').replace('$','$$')
        depfile.parent.mkdir(parents=True,exist_ok=True)
        depfile.write_text(escape(output)+': '+' '.join(escape(path)for path in sorted(dependencies|{source,canonical}))+'\n')
    print(json.dumps({key:manifest[key] for key in ('canonical_source','function_count','literal_sites','output_sha256')}))
    return 0


if __name__=='__main__':raise SystemExit(main())
