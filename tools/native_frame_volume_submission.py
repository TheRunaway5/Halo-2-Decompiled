"""Authenticate the scene's TU1.5 light-volume output and shadow portal comparator."""
from native_model_marker_lookup_replacements import digest, function
from native_selected_operand_binding import require_selected_identity

HEADER = '#include "rendering/native_tu15_frame_volume_submission.hpp"\n'
# Entries, selected operand resolver, canonical and prepared dispatch,
# canonical and prepared public entry.
CONTEXTS = {
    'source_run_scene_device_constructor_tu15': (
        ('42840', 'a9be0'),
        '618bc56800beb42be63e189783dd7cf9a98d7b904e56fa92de6523bf86490d7a',
        '1a68d583722bac0a950594a436cbb9f1b28b09624517589c9ee8ad507712f605',
        '30d34d2c58b7adae1e2a3132d26e1da47e7278086c1e5ad7904fdfb58626241f',
        '6d590b75f644574c52984ae3abd22643e4f2c2041b3512d7de67dd2d41ebdd29',
        '9677702135084d41abfa01891194bc8e277890927f8ba338ee2143a09ad6fc2f'),
    'source_run_shadow_frame_tu15': (
        ('176240',),
        'dd420e389ace10e043973198d59268c875bebb8a0e7ed2d2f2d04ea2f4f46981',
        'fcd36d731dfe0e477cc47f7fb3b63973620fc1db2aab5ad558cdd10e326d2e7e',
        'f4173cc280c10731be2223ca4125cfab0596610d7a77dd77e1eb6f2af97cfc3b',
        '1163f96ebf1972f2af38ed4383edc5de5fdef6b530827dcce25c540877d1282f',
        '1163f96ebf1972f2af38ed4383edc5de5fdef6b530827dcce25c540877d1282f'),
}
OWNERS = {
    '42840': ('submit', 'Submit light volume and preserve depth ordering',
               '75f195f25e6a850c21e3e299788b2ecf40c7380da33cd0be602662c6d2e1afe1',
               '1d3f3acd055440b45cfbaa4ab4ccd35bde46e2ce6eb5067ea326b3fe3b0973d1'),
    'a9be0': ('object_type', 'Scene object type',
               '16cac76fd65899c73c53c2277e014045dbedec9da8185af89b5a58cd5fb9a05c',
               '094ef097c86a12c53ea9c4bc7f10264a4719e8f4bff9e1c841821a82d5760a1b'),
    '176240': ('compare_portals', 'Compare signed portal sort keys',
               'b87050c608bdd446132c0b675eff050beedf00fb047d8f6d01eecb4a10b1359d',
               'cd0a8c54e1ceb38c5ba473c5c8a12bba5ed10d2b4d7d768aa1ec701d3cd543ab'),
}


def install(canonical, prepared):
    contexts = [entry for entry in CONTEXTS if f'void {entry}(' in canonical]
    if len(contexts) != 1:
        raise ValueError('Unknown TU1.5 volume unit')
    public = contexts[0]
    entries, resolver, route, bound_route, raw_public, bound_public = CONTEXTS[public]
    for src, routing, start in ((canonical, route, raw_public), (prepared, bound_route, bound_public)):
        if digest(function(src, public)) != start or digest(function(src, 'dispatch')) != routing:
            raise ValueError('Changed TU1.5 volume routing')
    installed = HEADER in prepared
    if prepared.count(HEADER) > 1:
        raise ValueError('Duplicate TU1.5 volume owner')
    for entry in entries:
        operation, _, before, after = OWNERS[entry]
        name = 'run_' + entry
        original = function(canonical, name)
        if digest(original) != before:
            raise ValueError('Changed canonical TU1.5 volume owner at ' + entry)
        require_selected_identity(canonical, original, {resolver})
        current = function(prepared, name)
        signature = f'static void {name}(WorldState &s) {{\n'
        hook = f'    if (halo2::native_frame_volume::Frame<WorldState>{{s}}.{operation}()) return;\n'
        expected = signature + (hook if installed else '')
        if not current.startswith(expected) or digest(signature + current[len(expected):]) != after:
            raise ValueError('Changed prepared TU1.5 volume owner at ' + entry)
        if not installed:
            prepared = prepared.replace(current, signature + hook + current[len(signature):], 1)
    return (prepared if installed else HEADER + prepared), {pc: OWNERS[pc][1] for pc in entries}
