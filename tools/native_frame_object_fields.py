"""Bind the TU1.5 combat node index and damage-delivery camouflage update."""
from hashlib import sha256
import re

INCLUDE = '#include "gameplay/units/native_tu15_frame_object_fields.hpp"\n'
SIGNATURES = {
    'b87d0': ('void source_run_combat_action_tu15(', 'WorldState', 'b87d0',
              'Native TU1.5 bounded signed object node index',
              '7b1e3e35e2876b19b074a87b5235526135a7effaaa31c63b2e86450091613d75',
              '349e139f6ec6018923bdb606299571cf922bfb07a5b9707ed2a06d497c008ef3',
              'ed23b54d88493e390f24711b3ffe2bc51e6fe8b36a126b784e2bce2a4417ddf7'),
    'd2310': ('void source_run_damage_delivery_runtime(', 'ObservedDamageState', 'd33a0',
              'Native TU1.5 unit camouflage reduction, timer transition and attachment notification',
              '682e06da08e85507ffd39c8b5dacaf6fb18dd748c191059636b02ada342dd668',
              '42463b7563987f58fd50e0fb971354b015770aaddbbb406fbc22646c01f1f070',
              'd45d4b2c7a5228c4ca5dc2009c8ddc0b2bf6aec65774c92baa9ea76286cb6141'),
}
BRIDGES = {
    'b87d0': '    if (halo2::native_frame_object_fields::node_index(s)) return;\n',
    'd2310': '''    switch (halo2::native_frame_object_fields::reduce_camouflage(s, run_c6aa0, run_b6760)) {
    case 0: return;
    case 0xd233e: goto Ld233e;
    }
''',
}


def digest(text):
    return sha256(text.encode()).hexdigest()


def body(unit, name, state):
    signature = f'static void run_{name}({state} &s) {{'
    if unit.count(signature) != 1:
        raise ValueError(f'Changed TU1.5 object-field signature at {name}')
    start = unit.index(signature)
    return unit[start:unit.index('\n}', start)+2]


def observed_state(unit):
    start = unit.index('struct ObservedDamageState')
    return unit[start:unit.index('// END authenticated damage', start)]


def install(canonical, prepared):
    name, = [name for name, rule in SIGNATURES.items() if rule[0] in canonical]
    _, state, entry, description, selector_hash, raw_hash, fixed_hash = SIGNATURES[name]
    original = body(canonical, name, state)
    current = body(prepared, name, state)
    selector = re.search(r'^std::uint32_t selected\([^\n]+', canonical, re.M)[0]
    route = (f'0x{entry}u' if name == 'b87d0' else
             f'(s.image==SourcePhysicsContactImage::MapPack11?0x{name}u:0x{entry}u)')
    if (INCLUDE in prepared or digest(selector) != selector_hash or prepared.count(selector) != 1 or
            digest(original) != raw_hash or digest(current) != fixed_hash or
            prepared.count(f'case 0x{name}u:run_{name}(s);break;') != 1 or
            canonical.count(f'if(target==selected(0x{name}u,s.image)){{run_{name}(s);return;}}') != 1 or
            prepared.count(f'if(target=={route}){{run_{name}(s);return;}}') != 1 or
            f'case 0x{name}u:return 0x{entry}u;' not in selector):
        raise ValueError(f'Changed TU1.5 object-field preimage or dispatcher at {entry}')
    if name == 'd2310':
        if (digest(observed_state(prepared)) != '9d389e33e4c88c7955c839f8159d62901fa121e1eedda31d111a1997df6fd3b7'
                or current.count('Ld233e: ') != 1):
            raise ValueError('Changed TU1.5 camouflage observation policy or transition resume')
        sites = re.findall(r'\.instruction\(damage_observation_pc\(0x([0-9a-f]+)u,0x([0-9a-f]+)u,s\)\)', current)
        if len(sites) != 48 or any(int(b, 16) - int(a, 16) != 0x1090 for a, b in sites):
            raise ValueError('Changed TU1.5 camouflage observation map')
    patched = current.replace('{\n', '{\n' + BRIDGES[name], 1)
    return INCLUDE + prepared.replace(current, patched, 1), {entry: description}
