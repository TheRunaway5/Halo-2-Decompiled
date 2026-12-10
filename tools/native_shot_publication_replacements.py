"""Install the native publication phase within the TU1.5 108080 shot owner."""

import re

from native_model_marker_lookup_replacements import digest, function
from native_sandbox_dispatch_preservation import RESOLVER_PIN
from native_selected_operand_binding import require_selected_identity


ENTRY = '1085ae'
INCLUDE = '#include "gameplay/weapons/native_tu15_shot_publication.hpp"\n'
STAGE = re.compile(r'^[^\n]*0x1085aeu[^\n]*\n[\s\S]*?(?=^L10862f:)', re.M)
CANONICAL = '4552f0c8680331f2fac8765ba4c3f78f4d7dbc840a635c225f4652009902b8d6'
PREPARED = '78041867b1ceab93b09f5c06f40fa5ed9005884a55d77a7164b0b34138ec1239'
NATIVE = '    halo2::native_tu15_shot_publication::publish(s);\n'
FRAME_ENTRY = '10808a'
FRAME_INCLUDE = '#include "gameplay/weapons/native_tu15_shot_frame.hpp"\n'
FRAME_NATIVE = '    halo2::native_tu15_shot_frame::initialize(s);\n'
CALLBACK = r'(?:s\.instruction_literal|if\(s\.services\.instruction\)\{s\.services\.instruction)'
FRAME = re.compile(rf'^{CALLBACK}\(0x10808au\)[\s\S]*?(?=^{CALLBACK}\(0x108149u\))', re.M)
FRAME_CANONICAL = '27040cd098c608a478fef2f3393ffb9ef54c6c1b35a0fbf072d90e5f3ea593fd'
FRAME_PREPARED = 'b016f701353cdd4672328293cc901e559737c5789758c72d90e3240ca71b99e7'
EXTRAS_ENTRY = '10814e'
EXTRAS = re.compile(rf'^{CALLBACK}\(0x10814eu\)[\s\S]*?(?=^L108197:)', re.M)
EXTRAS_CANONICAL = 'df8ba9f97b642ba105432b9560219658173eb4ad3adfa9dd2b579531b81f52c0'
EXTRAS_PREPARED = '71d9f97d51cb9f44910f1587fcd78a22f6106e5e2eb5d5d5c5665a643e49838e'
EXTRAS_NATIVE = ('''    halo2::native_tu15_shot_frame::prepare_extra_shots(s,
        [](WorldState &value) { dispatch(value,0x32b199u,0x108171u,false); },
        [](WorldState &value) { dispatch(value,0x32cc0cu,0x108179u,false); }, native_double_spill);
''')
MAGAZINE_ENTRY = '108197'
MAGAZINE = re.compile(r'^L108197:[\s\S]*?(?=^L108200:)', re.M)
MAGAZINE_CANONICAL = '2aeb5015f4c404e370900cc02f14a17ee4c08aff029dc67340815680b50df9a2'
MAGAZINE_PREPARED = 'c189e858390235dcc564f42b377c3af000cd4fefc34845558712424b11e3932a'
MAGAZINE_NATIVE = '''L108197:
    switch (halo2::native_tu15_shot_frame::prepare_magazine(s)) {
    case halo2::native_tu15_shot_frame::MagazineRoute::energy: goto L108312;
    case halo2::native_tu15_shot_frame::MagazineRoute::denied: goto L10833d;
    case halo2::native_tu15_shot_frame::MagazineRoute::magazine: break;
    }
'''
MAGAZINE_COST = re.compile(r'^L108200:[\s\S]*?(?=^L108312:)', re.M)
MAGAZINE_COST_NATIVE = '''L108200:
    if (halo2::native_tu15_shot_frame::ShotCost{s,
        [](WorldState &value, std::uint32_t target, std::uint32_t site) {
            dispatch(value,target,site,false);
        }}.pay_magazine()) goto L108331;
    goto L10833d;
'''
ENERGY_COST = re.compile(r'^L108312:[\s\S]*?(?=^L108331:)', re.M)
ENERGY_COST_NATIVE = '''L108312:
    if (!halo2::native_tu15_shot_frame::ShotCost{s,
        [](WorldState &value, std::uint32_t target, std::uint32_t site) {
            dispatch(value,target,site,false);
        }}.energy_allows_shot()) goto L10833d;
'''
EFFECT_VARIANT = re.compile(r'^L108510:[\s\S]*?(?=^L1085a2:)', re.M)
EFFECT_VARIANT_NATIVE = '''L108510:
    halo2::native_tu15_shot_publication::select_effect_variant(s);
'''
CHOICE_INCLUDE = '#include "gameplay/weapons/native_tu15_shot_effect_choice.hpp"\n'
EFFECT_CHOICE = re.compile(r'^L10833d:[\s\S]*?(?=^L108471:)', re.M)
EFFECT_CHOICE_NATIVE = '''L10833d:
    if (!halo2::native_tu15_shot_effect_choice::Choice{s}.choose()) goto L1085a2;
'''
MISFIRE = re.compile(r'^L108471:[\s\S]*?(?=^L108510:)', re.M)
MISFIRE_NATIVE = '''L108471:
    halo2::native_tu15_shot_effect_choice::Choice{s}.prepare_misfire();
'''
BARREL_FEEDBACK = re.compile(r'^L10862f:[\s\S]*?(?=^L1086c2:)', re.M)
BARREL_FEEDBACK_NATIVE = '''L10862f:
    halo2::native_tu15_shot_publication::activate_barrel_feedback(s,
        [](WorldState &value) { dispatch(value,0x10b060u,0x108639u,false); });
'''
OWNER_NOTIFICATION = re.compile(r'^L1086c2:[\s\S]*?(?=^L10873f:)', re.M)
OWNER_NOTIFICATION_NATIVE = '''L1086c2:
    halo2::native_tu15_shot_publication::notify_weapon_owner(s,
        [](WorldState &value, std::uint32_t target, std::uint32_t site) {
            dispatch(value,target,site,false);
        });
'''
HEAT = re.compile(r'^L10873f:[\s\S]*?(?=^L1087ae:)', re.M)
HEAT_NATIVE = '''L10873f:
    halo2::native_tu15_shot_publication::record_heat(s,
        [](WorldState &value) { run_106e80(value); });
'''
COMPLETION_INCLUDE = '#include "gameplay/weapons/native_tu15_shot_completion.hpp"\n'
ENTER = re.compile(rf'^{CALLBACK}\(0x108080u\)[\s\S]*?(?=^{CALLBACK}\(0x10808au\))', re.M)
ENTER_NATIVE = '''    halo2::native_tu15_shot_completion::Completion completion{s,
        [](WorldState &value, std::uint32_t target, std::uint32_t site) {
            switch (target) {
            case 0xb1f00u: run_b1f00(value); return;
            case 0xc1c60u: run_c1c60(value); return;
            case 0xc95e0u: run_c95e0(value); return;
            case 0xd2920u: run_d2920(value); return;
            case 0xbcdf0u: run_bcdf0(value); return;
            case 0x17f8a0u: run_17f8a0(value); return;
            case 0x18a300u: run_18a300(value); return;
            case 0xcabc0u: value.required(site,target,false); return;
            case 0x109100u: run_109100(value); return;
            case 0x106be0u: run_106be0(value); return;
            case 0xbad60u: run_bad60(value); return;
            case 0x179800u: run_179800(value); return;
            default: dispatch(value,target,site,false); return;
            }
        }};
    completion.enter();
'''
OPTICAL_CONTEXT = re.compile(rf'^{CALLBACK}\(0x108149u\)[^\n]*\n', re.M)
OPTICAL_CONTEXT_NATIVE = '    completion.call(0x108149u, 0x10814eu, 0xb9390u);\n'
MARK_PREPARED = re.compile(r'^L108331:[\s\S]*?(?=^L10833d:)', re.M)
MARK_PREPARED_NATIVE = 'L108331:\n    completion.mark_prepared();\n'
PUBLICATION_GATE = re.compile(rf'^L1085a2:[\s\S]*?(?=^{CALLBACK}\(0x1085aeu\))', re.M)
PUBLICATION_GATE_NATIVE = 'L1085a2:\n    if (!completion.shot_prepared()) goto L1088ea;\n'
FIRE_STATE = re.compile(r'^L1087ae:[\s\S]*?(?=^L108840:)', re.M)
FIRE_STATE_NATIVE = 'L1087ae:\n    completion.finish_fire_state();\n'
OWNER_FEEDBACK = re.compile(r'^L108840:[\s\S]*?(?=^L1088ea:)', re.M)
OWNER_FEEDBACK_NATIVE = '    completion.apply_owner_feedback();\n'
OVERHEAT = re.compile(r'^L1088ea:[\s\S]*?(?=^L108956:)', re.M)
OVERHEAT_NATIVE = 'L1088ea:\n    completion.resolve_overheat();\n'
COMPLETE = re.compile(r'^L108956:[\s\S]*?(?=^throw )', re.M)
COMPLETE_NATIVE = '''    if (completion.needs_marker_fanout()) {
        completion.publish_marker_effect();
    } else {
        completion.publish_firing_effect();
        completion.leave(0x108a58u);
    }
    return;
'''
SHOT_CHILDREN = (
    ('b1f00', 'notify_game_mode',
     '[](WorldState &value, std::uint32_t target, std::uint32_t site) { dispatch(value,target,site,false); }',
     '2af0a8ce664873486236c6c7db02d431870606e36139c5db41e6efc02151ba85',
     'c3abac9915a417e87220680c20ce4f045a05013242e9ac43f11845495a5832bf'),
    ('c1c60', 'notify_owner_fired',
     '[](WorldState &value, std::uint32_t, std::uint32_t) { run_1d23e0(value); }',
     '1a45cb0e33695c0c71bb6c473e2936f0b9989b285d67901842009384da97e536',
     '41acbd05244679eadbca5f943baabd812b122eccafdaf959c1e2587cc076c242'),
    ('c95e0', 'resolve_effect_owner', 'nullptr',
     '5f036199d7dcb13bb78373f7e8ad7a8a6a40d154c48af66b6499bea45f296fb9',
     '9bd90bac35c845c33837b11b38f0500f34ed012ffd9fa0a4b9fca387a0cda23a'),
    ('d2920', 'publish_target_effect',
     '[](WorldState &value, std::uint32_t target, std::uint32_t site) { dispatch(value,target,site,false); }',
     '778ed6358837d7e94ab2cd5d2300de4e347255cafc019ff3837a9b5097f3d432',
     '1227628c4dfbcaada22b34318e341eb2c2ce5b46737934d5588ce55c7bd30a90'),
    ('1d23e0', 'publish_owner_state',
     '[](WorldState &value, std::uint32_t target, std::uint32_t site) { dispatch(value,target,site,false); }',
     'bc3b2a6019c34308055c0a0e8ee31aee9c151b1933914e15357fd213d2f99042',
     '7479a8bd509d134b0f164abf0ecb964e7d55e2fb347c4db4611c61b9602c7455'),
    ('106be0', 'select_firing_marker', 'nullptr',
     '69140b7a6f1ad41119e60ac63f96b816b233b087bda798b07782ed11f39b7499',
     '6fb43a8d44465aac4a7f05a5b2e20a2b5e23ec9973f4f855f37254e3e0ad5b00'),
    ('106e80', 'advance_weapon_age',
     '[](WorldState &value, std::uint32_t target, std::uint32_t site) { dispatch(value,target,site,false); }',
     '4d648f1098f123d119f928a508005a37a89324e38097108d2c0bb6b3efa59879',
     '335688dcdef7f0e54e125086c3e225f4a7b41a68df3f175619da8d0e0f203b30'),
    ('109100', 'detonate_weapon',
     '[](WorldState &value, std::uint32_t target, std::uint32_t site) { dispatch(value,target,site,false); }',
     '1175ad3c692079d2574de439261ee713d693f891e04be5f1d8af30015e012814',
     'cdf2dc9f158ec25d8b3874769de363e6086a59448b86cff81fbe71c497bb901c'),
)
INCLUDES = (FRAME_INCLUDE, CHOICE_INCLUDE, INCLUDE, COMPLETION_INCLUDE)
STAGES = (
    ('108080', ENTER, '28041a716c5412e4c37eed2fe1ba73b349ce6c47581e441a5a04846845c271a8',
     '1aa2b41d44daf95b5a8a35974fb01433301de4da465a0852eec381ea9e8a1106', ENTER_NATIVE),
    (FRAME_ENTRY, FRAME, FRAME_CANONICAL, FRAME_PREPARED, FRAME_NATIVE),
    ('108149', OPTICAL_CONTEXT, 'ab66abff70d47ad72b148596db4a0b6cba6154a63b67879ba61e257a00540e96',
     '66060f445d30b0b885ab1e6403fa39400a18687ebd394b511bfb2d9b9c6a9fb9', OPTICAL_CONTEXT_NATIVE),
    (EXTRAS_ENTRY, EXTRAS, EXTRAS_CANONICAL, EXTRAS_PREPARED, EXTRAS_NATIVE),
    (MAGAZINE_ENTRY, MAGAZINE, MAGAZINE_CANONICAL, MAGAZINE_PREPARED, MAGAZINE_NATIVE),
    ('108200', MAGAZINE_COST, 'c79698b8c125cd269c0fc6562ab73b601cc385ada9fba8d5905c8cf13aae6b54',
     '95b0df960008f243f85de9d0a69835f9caac374f2d85e461a684374b508ec08d', MAGAZINE_COST_NATIVE),
    ('108312', ENERGY_COST, '95d60cf874eb9f3013ce3cc182b4cb5e143eca1b831b005b4938807485138663',
     '81c9484d899002fc993735a4da7a4a0f84765d1234367c7472bb5e3ca3430601', ENERGY_COST_NATIVE),
    ('108331', MARK_PREPARED, 'a59405886b5177ceeb241e63d73f746779f79bcc04f974f227b7a04e243ca4ed',
     '11cb676f272f0396c36ac75cfff2c3b62e10537d4faf4f2f79f6d6d8681ae110', MARK_PREPARED_NATIVE),
    ('10833d', EFFECT_CHOICE, 'e954a7ea9352d0f75f440d9fb58ac649e5243780194038c71e46ad59fc824f7e',
     'ca9bdfa7c938e75030a1b972f643d832683d340c0edd15b274e5b4154355fdd6', EFFECT_CHOICE_NATIVE),
    ('108471', MISFIRE, 'f13219af1248694977ab9d4ea4683c1cb6ed1df4db3058907976a3239c57779b',
     '398cd82e021b9af783bbf142b90a82abf909aee7b1e6f56cd46fdfa83db497dc', MISFIRE_NATIVE),
    ('108510', EFFECT_VARIANT, '8641740f49764f3530624ed834761a3894ddccbb37789e0b2059b4743fd06f80',
     'a6d3c0ea9638aa5ced402b94f5b4587e423513bcfb4dbea2b9799b22cc47df50', EFFECT_VARIANT_NATIVE),
    ('1085a2', PUBLICATION_GATE, '996373b2afdf4378951235c3b03e665c964092de8a01587668a1e83cf41e60cc',
     'bd8dd3da4c111a8dd299e44be18fd3a08bd96f6bf018ee398f2c3888981a82c9', PUBLICATION_GATE_NATIVE),
    (ENTRY, STAGE, CANONICAL, PREPARED, NATIVE),
    ('10862f', BARREL_FEEDBACK, 'e5c0e1c9d75ed2ed4cf94f9501ae6e7d17498cec3c794f1b0b08c2df30ac777a',
     'c7638afa5dedb5bb50ff98ab3d13dbcc2e2dca084793cecdbe4329123601263a', BARREL_FEEDBACK_NATIVE),
    ('1086c2', OWNER_NOTIFICATION, 'eb5e48e14137fb1ac457cd3009c0f9947d1d9cf66c28ebb3e96fc40417d7f261',
     '7f583276345244b20b9d4381eb405466db54347982eb068a41bcde57904f7b1f', OWNER_NOTIFICATION_NATIVE),
    ('10873f', HEAT, '6d4cb5c12ea5ee58d465788923fdc43e4c6b03658c3be5bd02fc16bfaba61f92',
     'eed3e5249e4ed3afc74f7cb2880244d10d80b47edeb23a710f8c982769fb9686', HEAT_NATIVE),
    ('1087ae', FIRE_STATE, '679b2c95310d40ddb408d6e9b2c7da36a06b3bbf3d1afc853aca55464d6f924e',
     'bd8423b8a343989bddb9e9f51891991ebc5c11418ae8820337c731af2860cd58', FIRE_STATE_NATIVE),
    ('108840', OWNER_FEEDBACK, '7021747a1a5107648cce322d572f1f7274bade6d988e4250269aea458304081c',
     '3e1dcc2f8099e864eac6b793f443f58ab1ff0576892c3cf3cb4c1bc311d05383', OWNER_FEEDBACK_NATIVE),
    ('1088ea', OVERHEAT, '6bd6228e870fcc270c9aeaacd2eb848c2833c1ba83778f84fb77e8843b6ea4ab',
     'f1791b86a12b4c9d048ffd380aee6b47d72a680bccfd293ac02b6f9d0baae07d', OVERHEAT_NATIVE),
    ('108956', COMPLETE, '909f3fe42a0c4afa843428d99d11bc7ea3a4358162dcf6975108ca77dcfe7269',
     '4b3fe5ff4ce362518a77f8b605f95d3c315244db6521edfd22e5b73dadb07df2', COMPLETE_NATIVE),
)


def install(canonical, output):
    original_owner = function(canonical, 'run_108080')
    owner = function(output, 'run_108080')
    children = []
    for entry, method, dispatch, original_pin, prepared_pin in SHOT_CHILDREN:
        symbol = 'run_' + entry
        original = function(canonical, symbol)
        require_selected_identity(canonical, original, {RESOLVER_PIN})
        if digest(original) != original_pin:
            raise ValueError(f'Canonical TU1.5 shot child {entry} changed')
        native = f'''static void {symbol}(WorldState &s) {{
    halo2::native_tu15_shot_completion::Completion{{s,{dispatch}}}.{method}();
}}'''
        children.append((entry, function(output, symbol), prepared_pin, native))
    active = (all(output.count(include) == 1 for include in INCLUDES) and
              all(owner.count(native) == 1 for _, _, _, _, native in STAGES) and
              all(prepared == native for _, prepared, _, native in children))
    entries = [entry for entry, _, _, _ in children]
    for entry, pattern, original_pin, prepared_pin, native in STAGES:
        original, = pattern.findall(original_owner)
        require_selected_identity(canonical, original, {RESOLVER_PIN})
        if digest(original) != original_pin:
            raise ValueError(f'Canonical TU1.5 shot phase {entry} changed')
        interior_labels = set(re.findall(r'^(L[0-9a-f]+):', original, re.M)) - {'L' + entry}
        outer = original_owner.replace(original, '', 1)
        if any(f'goto {label};' in outer for label in interior_labels):
            raise ValueError(f'TU1.5 shot phase {entry} acquired another entry')
        entries.append(entry)
        if not active:
            prepared, = pattern.findall(owner)
            if digest(prepared) != prepared_pin or output.count(prepared) != 1:
                raise ValueError(f'Prepared TU1.5 shot phase {entry} changed')
            output = output.replace(prepared, native, 1)
    if active:
        return output, entries
    if any(include in output for include in INCLUDES):
        raise ValueError('TU1.5 shot phase binding was partially installed')
    for entry, prepared, prepared_pin, native in children:
        if digest(prepared) != prepared_pin or output.count(prepared) != 1:
            raise ValueError(f'Prepared TU1.5 shot child {entry} changed')
        output = output.replace(prepared, native, 1)
    return ''.join(INCLUDES) + output, entries
