"""Bind two object-sound calls to their original TU1.5 map and model owners."""

import hashlib
import re

import native_frame_misc_replacements as bindings
from model_light_source_native_replacements import prefix as channel_prefix

MAP = 'c58972060af9e3dff6d32c3bb35314494e6e55e6d761d8536fefcf475915d1ec'
MODEL = '02e9f3dc4cb6cbfc8f168bd18ae508b376ed9ba8a46839589944b5e1f820a113'
INCLUDE = '#include "audio/native_tu15_object_sound_transfer.hpp"\n'
STATE = '    using physics_world_runtime_detail::WorldState::WorldState;'
MEMBER = {'1902e0': 'native_object_sound_transfer::RelationEntry initial_relation{};',
          'bc200': 'const native_object_sound_transfer::ChannelInputs *initial_channel{};'}
EXPORT = """void native_object_sound_transfer::{name}(Memory &m, Abi &abi, SourcePhysicsFactoryFloatingPoint fp,
    const Services &services, const Observer &observe, {kind}Inputs inputs) {{
    FpScope scope(fp);
    LiveState s{{m,observe,services,SourcePhysicsContactImage::TitleUpdate15}};
    s.load(abi);
    s.initial_{field}=&inputs;
    try {{run_{entry}(s);}} catch(...) {{abi=s.save();throw;}}
    abi=s.save();
}}
"""


def install(canonical, prepared):
    pin = hashlib.sha256(canonical.encode()).hexdigest()
    if pin == MAP:
        owner, caller, entry = 'map_world_support', '18fd66', '1902e0'
        name, kind, field = 'map_relation', 'Relation', 'relation.initial'
        dispatch = re.search(r'^static void dispatch\(WorldState &s,.*', prepared, re.M)
        if (not bindings.admitted(canonical, entry) or not dispatch or
                not dispatch[0].endswith('s.required(site,target,tail);}') or
                any(child in dispatch[0] for child in ('0x158290u', '0xbcfe0u'))):
            raise ValueError('Unexpected TU1.5 map support relation children')
        expected = bindings.prefix(entry, bindings.body(canonical, entry))
        frame = 'FpScope scope(fp);LiveState s{m,observe,services,image};s.load(abi);'
    elif pin == MODEL:
        owner, caller, entry = 'model_render', '18fd33', 'bc200'
        name, kind, field = 'model_channel', 'Channel', 'channel'
        expected = channel_prefix(0xbc200)
        # BitmapInstructions::for_model only routes 3DAF0 and D3D90.
        frame = ('FpScope scope(fp);\n'
                 '    const auto* binding=private_cpu_bitmap::BitmapInstructions::for_model(m,services,entry);\n'
                 '    LiveState s{m,observe,binding ? binding->routed() : services,image};\n'
                 '    s.load(abi);')
    else:
        raise ValueError('Changed TU1.5 object-sound source')

    public = f'void source_run_{owner}_tu15(M &m,std::uint32_t entry,'
    body = bindings.body(prepared, entry)
    if (not body or expected not in body[0] or INCLUDE in prepared or
            any(prepared.count(token) != 1 for token in (
                STATE, public, frame, f'case 0x{entry}u:run_{entry}(s);break;',
                '} catch(...) {abi=s.save();throw;}'))):
        raise ValueError('Unexpected TU1.5 object-sound ABI or owner ' + entry)

    # Keep a single copy of each owner, including accounting and every
    # continuation. The one-shot input belongs to the private entry state.
    export = EXPORT.format(name=name, kind=kind, field=field, entry=entry)
    prepared = prepared.replace(STATE, STATE + '\n    ' + MEMBER[entry])
    prepared = INCLUDE + prepared.replace(public, export + public)
    return prepared, dict(caller=caller, entry=entry,
                          original=bindings.digest(bindings.body(canonical, entry)),
                          specialized=bindings.digest(body))
