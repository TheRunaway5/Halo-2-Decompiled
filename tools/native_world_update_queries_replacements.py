"""Bind the pinned TU1.5 object, contact and scene helpers to native World frames."""

from hashlib import sha256
import re

INCLUDE = '#include "physics/runtime/native_tu15_update_queries_frame.hpp"\n'
CALLS = {
    '306200': 'next_index()',
    '306220': 'table_word()',
    'a3850': 'zero_result()',
    'b8760': 'valid_pair()',
    '186c10': 'root_link()',
    '2e8fc0': 'init_link()',
    '2e9640': 'invoke_aligned(run_30a020)',
    '305b60': 'dispatch_record(dispatch)',
    '31cae0': 'type_result<0x31cae0, 9>()',
    '1e27f0': 'invalidate_slot()',
    'c1600': 'unit_slot()',
    'ad390': 'type_result<0xad390, 8>()',
    '315cb0': 'detach(run_3165d0, run_316d40)',
    '3165d0': 'remove_member(run_283450, dispatch)',
}

# Each relocation map has its own canonical and operand-specialized body hashes.
PROVIDERS = {
    'src/physics/physics_live_support_tu15_generated.cpp': (
        '1d97a2827ec4426bdd7077b006ea21a2adf19d9020e35fe91ade4be3f357bdb4',
        {
            '306200': ('b2552b7eef59a095fed92aba3cf54c4e2a2f121c4fdc01c9fdc98fd636d19f6f',
                        'db8a80929fe453cc4939ae49efa22c3112c09842fac1145d8bcde6e578f0a8d8'),
            '306220': ('5630042c5d34ab7552528cb4cec1ba466254e0c0264b08d51b2463b2b0d47431',
                        '6e0acdd5d1b44f694c618a0a0a130a54d43fb9de05cff73673d030a1a3020d1a'),
            'a3850': ('5b37456461f7a72b3e5098711d1cbb2997b3bef36d13b16bd391e6374427dbbb',
                       '5a91fc44ffd34708c14c5f0e0807182179dabaeaf1a96e7b76ae5140d4c9e5f7'),
            'b8760': ('985f03f923e93b63e61cff6579cc5a226a85e6db909da82714f30b93d5b83de2',
                       '9d191450d4ed45502731318e3b638bb0ce689502d372e2bea51867bb36d8003c'),
            '186c10': ('1c304c7e4b64a098befd8524fff74a559544bcc1041b54f179cb00bf051d3ca7',
                        'f24154eb02d92595f764eee7225210a319aa6fe32b234fb64612d9b3924158aa'),
            '2e8fc0': ('bc8f8ceaa2fb0d769df44fac6d027f0cfe6030299e8144f9227380d1c2ffe89a',
                        'e8e5fda1e51e8d4dd635459591bc0e220f82e192199ec72181788079496d8518'),
            '2e9640': ('7eb009cb40ccbcf5b46499dd1b03be62659f1fc61b821eec78e76338a34373a8',
                        'ff2f58c0c15e017699dae9eb3cae365a5ded959191857a6105311565ad5a3c6a'),
            '305b60': ('2cd2fbd8781489e7c381269e21dbb37b2a265cbd36b7f7bdf5920b64bc804019',
                        '78d61d603152d13221aecbc4532e2650952e33925a8f95c0a7e406fb2d6faa18'),
            '31cae0': ('4ffc00d6474747b78eb02c366beb726bdc52c3e2f6158e5f8bacb074147e3833',
                        '11b059afb0add89704714e45f0e46b2f56a082049e0d4d82a28b9ee6a21484f0'),
        }),
    'src/gameplay/units/death_cycle_runtime_tu15_generated.cpp': (
        'cc3118fc8d131fc3d8beb8e314827a9412e84288f99b72509be63ff966688b61',
        {
            '1e27f0': ('3e7b9051868baed24e63995ad617e1e5b4b3e9aa15bf562a41d3d9d27e6d7cb7',
                        '91a55a91e202c90d95426d93d6f7e4eb9129b22d6f5035527f2ff3948bfac1e4'),
            'c1600': ('6f48e76519245d09232e8e739a8220aedc8799ca5e89586d78956da2a74d0341',
                       '6910665d8577b3f420fa525fd15d07201928f695f97cb024facb3e918970eeec'),
            '2e8fc0': ('0d05cbd49d561bd55a3b8dff34bb5cc3f4b85183990a42dcf7124d2f9ee00090',
                        'e8e5fda1e51e8d4dd635459591bc0e220f82e192199ec72181788079496d8518'),
        }),
    'src/gameplay/multiplayer/source_multiplayer_engines_tu15_generated.cpp': (
        'e7d8ae1ea95894ab0a4afe1e4d990a80f72af70011188b15594ec84bf575dbda',
        {
            'ad390': ('fd10792225223815c674a6de36f0340cb652054e8ad7b26be5a040144bbcc1f9',
                       '1aca1d60cabb12ca254fe721d660f21c3783f1c3f5b78129a4745af92185718e'),
        }),
    'src/rendering/renderer/source_scene_device_constructor_tu15_generated.cpp': (
        '618bc56800beb42be63e189783dd7cf9a98d7b904e56fa92de6523bf86490d7a',
        {
            '315cb0': ('db13d69dbf3edafb28f37f091a1c05522c2eac9757a0bdc4a1f3d9a0b7796327',
                        'b677bd9217661991c9836ef29acc435d637244f3c8bce386825099ba18dda14b'),
            '3165d0': ('11dfd3ab02d0ecb24b5835544846d716e6079f5e212794237d232c8816a827c7',
                        '9f99f9c1efb7a05c68489fffef6c99b6bf66d64d70ec4c203aa4cc8485bfdd60'),
        }),
}


def prefix(state, entry):
    return f'\n    halo2::native_update_queries::Update<{state}>{{{{s}}}}.{CALLS[entry]};'


def _frame(text, entry):
    # This provider emits unindented functions and standalone closing braces.
    # Both the complete definition and its prepared form are still pinned.
    head = f'\nstatic void run_{entry}(WorldState &s) {{\n'
    at = text.find(head)
    if at < 0 or text.find(head, at + len(head)) != -1:
        return None
    end = text.find('\n}', at + len(head))
    if end < 0:
        return None
    return at + len(head) - 1, end, sha256(text[at + 1:end + 2].encode()).hexdigest()


def bind_fixed_tu15(canonical, output, include, providers, invoke):
    """Replace complete bodies only behind the original fixed-image entry."""
    fixed = '    constexpr auto image=SourcePhysicsContactImage::TitleUpdate15;'
    if include in output or canonical.count(fixed) != 1 or output.count(fixed) != 1:
        return output, []
    route = re.search(r'^std::uint32_t selected\([^\n]+', canonical, re.M)
    if not route or output.count(route[0] + '\n') != 1:
        return output, []
    selector = sha256(route[0].encode()).hexdigest()
    for route_hash, pins in providers.values():
        if selector != route_hash:
            continue
        edits = []
        for entry, (original, prepared) in pins.items():
            ref = _frame(canonical, entry)
            current = ref if output is canonical else _frame(output, entry)
            if not ref or not current or ref[2] != original or current[2] not in (original, prepared):
                return output, []
            edits.append((current[0], current[1], invoke('WorldState', entry)))
        chunks, cursor = [include], 0
        for start, end, call in sorted(edits):
            chunks.extend((output[cursor:start], call))
            cursor = end
        chunks.append(output[cursor:])
        return ''.join(chunks), list(pins)
    return output, []


def install(canonical, output):
    return bind_fixed_tu15(canonical, output, INCLUDE, PROVIDERS, prefix)
