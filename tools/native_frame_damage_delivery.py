"""Authenticate the two damage-delivery images and install native TU1.5 frame owners."""
from hashlib import sha256
import re

from native_frame_object_fields import observed_state

INCLUDE = '#include "gameplay/units/native_tu15_frame_damage.hpp"\n'
MARKER_INCLUDE = '#include "gameplay/weapons/native_tu15_frame_marker.hpp"\n'
MARKER_PINS = ('2efc545ac60e661694437d2811a2480a1e4344d26a39536540aab63d89b2c004',
               '8cda111b6a988229e74ee51f886a16a7a9caba75cd0079d1cd6b6a3ce6c56983')
MARKER_FORWARD = '        if(s.services.required_owner)services.required_owner=[&](auto &memory,const auto &call,auto &state,const auto &){'
MARKER_BOUND = '''        if(s.selected_observation_pcs && s.services.required_owner && !s.observe &&
           halo2::native_frame_marker::DamageCall::enabled())
            services.required_owner=halo2::native_frame_marker::DamageCall{s,&services};
        else ''' + MARKER_FORWARD.lstrip()
STATE = 'ObservedDamageState'
METHODS = {
    'cac00': ('directional_reaction', 'directional response, timers and motion'),
    'a8ed0': ('publish_event', 'damage event eligibility and packing'),
    '111700': ('play_reaction', 'animation response and fallback selection'),
    '11e3b0': ('signed_angle', 'signed horizontal reaction angle'),
    'dd280': ('detach', 'region masks and detached object placement'),
    'd7e00': ('deplete', 'section depletion and ejection'),
    'dc710': ('occupied', 'nested attachment occupancy'),
    'da2b0': ('body_damage', 'body reserve, fatal transition and timer'),
    'da710': ('shield_damage', 'shield absorption, transfer and timer'),
    '115c60': ('voice_sound', 'voice sound lookup'),
    '115ce0': ('voice_priority', 'voice priority decision'),
    '115fa0': ('damage_voice', 'voice choice and cooldown timers'),
    'caa10': ('reaction_level', 'reaction thresholds'),
    'caad0': ('reaction_kind', 'unit reaction selection'),
    'cb1d0': ('prepare_reaction', 'reaction eligibility and animation gates'),
    'dc810': ('attached_damage', 'attachment propagation'),
    'da620': ('material_scale', 'material coefficient'),
    'dd830': ('seat_scale', 'seat damage multiplier lookup'),
    'd8070': ('disable_shield', 'shield depletion and effect service'),
    'dc460': ('finish_section', 'zero-threshold response and pending timer'),
    'dc690': ('scale_section', 'section modifier'),
    'db360': ('response_effect', 'marker and response effect dispatch'),
    'd1ad0': ('begin_units', 'unit iterator setup'),
    'd1b40': ('next_unit', 'attached unit iteration'),
    '15f520': ('player_scale', 'player damage scaling'),
    'cb410': ('unit_feedback', 'unit feedback, damage voice and timers'),
    'dac40': ('deliver_report', 'health, impulse and feedback delivery'),
    'a9140': ('report_response', 'response publication'),
    'b97d0': ('spatial_record', 'spatial record fields'),
    'b9a60': ('notify_spatial', 'spatial publication'),
    '1ce7e0': ('notify_chain', 'notification linked list'),
    '110b00': ('query_animation', 'unit animation result'),
    'daa90': ('prepare_report', 'report fields and ordered unit dispatch'),
    'd90e0': ('owner_chain', 'validated unit and ancestor owner lookup'),
    '14f5d0': ('owner', 'single unit owner lookup'),
    'db710': ('section_response', 'authored section response and attachment delivery'),
    'dc0a0': ('section_damage', 'section accumulator, response gates and timer'),
    'd98e0': ('distribute_regions', 'region falloff, distribution and child delivery'),
    '25980': ('random', 'scaled random draw'),
    'a87e0': ('object_event', 'object event handle and conditional notification'),
    '139ff0': ('deferred_session', 'session mode comparison'),
    '1ed0b0': ('difficulty', 'difficulty parameter and team remap'),
    'd7320': ('maximum<false>', 'maximum body vitality'),
    'd7380': ('maximum<true>', 'maximum shield vitality'),
    '20f3d0': ('response_index', 'response mapping'),
}
HASHES = {
    'a87e0': ('47f609ab56066244bf8ba2cb5e62b444b44b26f8b315606694e288bdad744812',
              '0c1dd41170342b24ec0193fe6851481333cac4c151de40c1d2051a7bb6e47f39'),
    '139ff0': ('2cc1da45b428fd34234271228c02688a22a7ebc3421b461189231c886556c5e7',
               '40c9d9457dc5c0e1f1d606310ff04e1ec7f01e4730d25330c756536cd3c8df50'),
    'dd830': ('6b70ac871a71f084ab8935a36f2a423f5b6854003c3c8094103869a57e900d7a',
              '7e8896d07043b06face4b0ab852e4c268bb346c91d849c12cf8ed446f013fb53'),
    'd1b40': ('3f1042b0a04cab45496b28ff153d6cc4ce9aefec5007125b4e598a0c41827e31',
               '71d7476eec3b8063f1ad436e9906935dd39975277a5b4bf11b558f20f1330091'),
    'dc460': ('00ce436e18fd90ab89a2f91bcfb4233ed0af08603f23d16dc3f9ebb1c4a0e744',
               'eb32d1f3f98c23de9576878ab6c6df5303da52d06c4592fe2c42bf7c1a09996b'),
    'd1ad0': ('f10bc17959d7cd8754c20eb2990a830f9351392e6419bb05e9ce5b71b5c69a17',
               '6d430aa4337737ab5bcc0cf14cb91a280a2aaaa967bc99511113b9235f448bf3'),
    '14f5d0': ('0fa356c4b5aa0eea0659b4b8de7fcf27944bd167cd84223dccc0c29ecbc43218',
               '374d279662ae874e86c7fc8fe058cff3e8e90b7364d679b2d39125a2e667a732'),
    '110b00': ('0cedb489e7309f5c9a647d79a787b61fd849c4b467e360f844a7238d1a49d16f',
               '37b24d1a0c3719d8f9afe55c436a468499a0a99ce04bdfa1d30b7f02ee2a369e'),
    '111700': ('28aa777b147a035eebc2fd3d8d9771350d20da955e122c710d07ba9a5dfb7557',
               'ab243df3e31bfd822a25b50e7fbacf564bdad5d05d9cbab0cf62b4351330ce53'),
    '115c60': ('d8ce9720b5c99ee8248b2c21a16bedc85c0f34d65c9c0692e10183017e69afcc',
               'cc1853f3be7211f01dbca7e3121cce7b275f7d5f4c31b1b799c2729a1630129c'),
    '115ce0': ('058b6e468a4cda353f34333dc30f00c8fc7a79525d53aaf318761c9290160949',
               '1062a050d0ec6dd567d5cd21f606b7140ef839f1cc606bd8c6a01df97950cf5a'),
    '115fa0': ('a44db4f6ee3329c6ff78e32912e06bf0fcb0701f9aaffdc1ebf8195d851c0b0e',
               '1d39ad110cef9e6399f8c229acab8557b6da8bee4641744cf2023883476282f9'),
    '11e3b0': ('976d771a89971ac1d2590c2f443d44b935fa4794d56ab088ab4091e6552907ce',
               'd8d5a83382da42dd92d846ad3305e26c2545457d84e38628f3381583f3c694e9'),
    '15f520': ('09f7e0dc75ee2ecfc4c32acf3f32d7d6c35fccf126258d87f4364f20ca0689c9',
               'a20b5fef8ef28a87d91172270a8a19aa70d2b375b13644409462469793398de9'),
    '1ce7e0': ('6918b4ec4aa4bf2f5d4c6c108400e41c2d9cdde7282a1aaf4b4c09aa6577ab10',
               'a760047a2cd8e6be3079d10e57d259462e6ad883f8f90d2b24087435e7efd055'),
    '1ed0b0': ('b9d19031010c5bc023360ddbbab9edb586976b9d0b9eef531b2a16ff6efe3e11',
               'edf0c72f4516012eeeff39ac4f1e2d7e47c3779bbeb8bac6b31c9ddb512d6b0e'),
    '20f3d0': ('c51a276b7df3902e4cfe618955d4d0d5e225134aceeb919ac35189035a7a3578',
               '2b78d26e7a8a5d0b317fa0717e7afa5da1829de32bc9c7dad0553f8e3c235f89'),
    '25980': ('d0b7d844a269e3b6876e514a1f23166c16882dce1b016a2cedb2c0be102bfe0e',
               '39620e0e5c2b059e86e8e30f5cc3c65447bcb14b527ee727ce7e656bd6a9d8c0'),
    'a8ed0': ('424569afd0e68d001395ab1f8bc139cb011eb6b6dbc0b4a06149aa366bc2000e',
               '21ef892acc1a81e176efdbe16605d22362d5e475d8db1c8b17b2e5c17c09ffdb'),
    'a9140': ('61d1baefd8e5c4dc8b3f03c8ab4d72136240fa42d6a3303ee9be8114dfb071f4',
               '65e1fd4bf391d775a91168cd36efdf431f645cf9b64039365869b09515e398a5'),
    'b97d0': ('7ed04da049c8908cffd4ce5b610a38e6595241a924288c75f879d9192bdefbef',
               'ebf25c18a18b7e59a18688dac8acabfeef370fd4ff290d16ce9182792334ef76'),
    'b9a60': ('8f903f5210078f0ac37b2f1d2cefe86c65ee30d124088231c1c9b538e6a12bca',
               '697b6d3d43dcc97aab80f47850884459ff4ce5ce3120f1be0508e05bb13a5801'),
    'caa10': ('6d901f25794013853d2a62b5fa80032f8205ec2067f3260dcdc7d2a10537b143',
               'a7d7a00e073b158d66a6ccf5f9707b14c3818a03c157373706182188b7885f30'),
    'caad0': ('d9ae32b5c1bae0c783b3a2117d2118a7739f5e8d35ec1fb6f2cbf5184b570f45',
               '05ad09755d92161bfd75d53a628ee46a47d95c7cee2536f0fb06994693fdcf2b'),
    'cac00': ('c1a8d512caea2ef5bc7327755b74e4720c05b119b68b2223c8b3877d93a9932d',
               'a3f74862055bc405d28677d418c3425af9a67a8dd4de49af640d6fbdc12adc76'),
    'cb1d0': ('45a1c66e647656dd044271e8407c310d90aad55275b52c35aac842b135118279',
               '841fc2152bf89aaca89460068ad9ce368269d167c9c2c150a58a8f7d2685c8e5'),
    'cb410': ('34b689f937d6c4f6c7a03617374fd3aa50b073d3f4c41b4019801dc8e90713b1',
               '0814d623e8cf36a7dd1a246972745d2b9f152987a161c0fdcad28d5ea4a6eb21'),
    'd7320': ('80c1a5f7dcc25b9bf5235c1a046b19f64a3162967dd35ec54b5f1e75ec6278fa',
               'f64e19aac9f7542583a5d2027c48e9de23a6564b3402960964941a17a4fb4576'),
    'd7380': ('ec881c354eb17f59e5aacacb2915ecbfb09a11c9f8dd0ab5767e7714b4933bf7',
               '77574eed8ee81d41265632ac77ef4815f17a36e45b0aeefd7e37cf5a3d9582e9'),
    'd7e00': ('e311f5c8d1670688549238ed9f2dbdc9af6aea3a3f5d479487f07fbf97a1dbca',
               'e5043703c808e27a6e9bbbe88d4fc6a09b8ebe9d42a52c715e1ccd2bb38d9cd2'),
    'd8070': ('6d9a671c364be9b8d8af39cf0a284acedff3f06467b55c082e96447a93eafdc5',
               'd7cccf359bd2a5bb1ab960f9d5d198293f7ac768dbf920510d064327c8874ced'),
    'd90e0': ('4e60664cd273362d26ee22a6fc8d69544802b95d723164ff098125905118cb06',
               'fdb8c4b6034cf2539fd6d0ed75babc657b85f051c2b3f1ecde77090e456d5415'),
    'd98e0': ('0e545492567fbe4b96316994252c4de9897fae74681aa28ad19aa4d2f1bcde92',
               '92997cca8121bd4556c3570d61dd126e392faae83aac46c29391e1365bfaede4'),
    'da2b0': ('becfa628d5a2005f494acd1826bde1b26fe80eddbc465207050060f718835698',
               'bd1ac138b9f74fd18c1aa15833ecafdd25a7780a84288d4f9459f34f39388085'),
    'da620': ('b4ccfb146e1c287bc245a303219086fe3391a23149cc2d96338bec1e6ef906a9',
               'bc7576faff3dd58a978c7928411347d281dafe7c5a1375e4b1d2ee77ea048b0c'),
    'da710': ('5f5ed197320ad16e98b8841d503b50e43d7e2abfbbb09ad39b5c94e45adaff96',
               '87d08610ef1843639bc855c6912afb799c9d0c4c5a719fe84176ecec9c4b9c77'),
    'daa90': ('56e475005e076c3a48a3a0658aab2849b6991f0cc4a91790f86b56d726f09364',
               '5503b49db2776aa5bea9f1817a467c41aad2780d8cf85ddd305d37868acf0b7b'),
    'dac40': ('1b8189edb2fb508494e9ebfdd24933c2498de832d750941e3fe73b29a1905fcb',
               'df2d73768de335bc69daf334bd5c2161219d7ff2625b0badc8130b552463259c'),
    'db360': ('7d4af71afeb9a08ddb51ad10ef2203bce72ca817bcdd7e58095458bc77a0e134',
               '3f1b31624efdbd593046727f796e3966b9f2d7013ed9aa14b144e4062cbc3477'),
    'db710': ('d149ea59b920d80f3da94f975da5984b17c04f24ffb85203ade61a2b6af95fb8',
               '245971133bb391deb108c35ff3d289d2361ad7cfd5e62833054bb3d3dd4cd186'),
    'dc0a0': ('fa55732a935d6b97641cfdee731e81d378c5fd2f3358a1b8baf96f4fa2d6d071',
               '37d8f82f9e77fdce1beb8c2f7011621b0fb36dd2d30bc9f17b5434b53e90b02a'),
    'dc690': ('5f5dcc2107b5ea2a9544ca10f5142eeca4fcabd18e6a2d6f65230f0cd1af7234',
               'b9abc4ac47e46bcbcf0afe47afcf5fc31bd120220e897dd0682172a2f046a0eb'),
    'dc710': ('66f070e667112828923d31d20d464a8e26f4eee7215724ec68ff096da5d78bbf',
               '733e0738f8455eae8c59557420e7f27f6a4dfbe284be365891f099bc7db63c0b'),
    'dc810': ('027d1001ece04ae58b07064ef36bb98bcc45bde8f3cba12279c7d937398248aa',
               'cbbcd373df3553b87502dc304e2e7954fa00577e52749e55afc3e761b723a7b6'),
    'dd280': ('f0951e897e64f9500c84ab7016d3343612924c5cd2a69dd5289e5fa9c19f9357',
               'ccb4a6202511168308a640b81345de7a62257c658281ebdb56f793b5f797dc4e'),
}
SELECTOR = '682e06da08e85507ffd39c8b5dacaf6fb18dd748c191059636b02ada342dd668'
BRANCH = 'fd41232c2bb822bcb7d3250b52ec10f47893d9cc4664f0c8d7972228a35e8ef3'
OBSERVED = '9d389e33e4c88c7955c839f8159d62901fa121e1eedda31d111a1997df6fd3b7'
DISPATCH = ('3e678740b41bca175413cce5a694b22e76de19cc7f3d0cd8f535ea9dd2c92407',
            '9dc5c5396ce6354dd8a44008bbf15774b18ff7045d2f751a9de7beb021c062ee')
SITE = re.compile(r'^(?:L(\w+): )?(?:s\.require_x87\(\);)?if\(s.services.instruction\)\{'
                  r's.services.instruction\(damage_observation_pc\(0x(\w+)u,0x(\w+)u,s\)\);\} (.*)$', re.M)


def digest(text):
    return sha256(text.encode()).hexdigest()


def body(unit, name, state):
    signature = f'static void run_{name}({state} &s) {{'
    terminal = 'throw std::runtime_error("Original solver fell outside authenticated CFG");\n}'
    if unit.count(signature) != 1:
        raise ValueError(f'Changed damage-delivery signature at {name}')
    start = unit.index(signature)
    return unit[start:unit.index(terminal, start) + len(terminal)]


def authenticate(canonical, prepared):
    if INCLUDE in prepared:
        raise ValueError('Duplicate frame damage installation')
    for unit, dispatch in zip((canonical, prepared), DISPATCH):
        selector, = re.findall(r'^std::uint32_t selected\([^\n]+', unit, re.M)
        branch, = re.findall(r'^std::uint32_t canonical_branch\([^\n]+', unit, re.M)
        route, = re.findall(r'^static void dispatch\([^\n]+', unit, re.M)
        if (digest(selector), digest(branch), digest(observed_state(unit)), digest(route)) != (
                SELECTOR, BRANCH, OBSERVED, dispatch):
            raise ValueError('Changed TU1.5 damage-delivery image, observation or call map')
    return dict(re.findall(r'case 0x(\w+)u:return 0x(\w+)u;', selector))


def children(raw, selected):
    """Use the authenticated call edges, leaving all external service sites canonical."""
    for _, disc, site, line in SITE.findall(raw):
        if 's.push(' not in line or 'selected(' not in line:
            continue
        width = 2 if site == 'dcce0' else 5
        resume = f'{int(disc, 16) + width:x}'
        if site in {'d9016', 'db8b9'}:
            # These two required-owner sites are explicitly selected in the source.
            action = (f'if (s.services.required_owner) s.required(0x{site}u, 0x179610u, false); '
                      'else run_1781f0(s);')
        else:
            if (f',selected(0x{resume}u,s.image));' not in line or
                    int(selected[resume], 16) != int(site, 16) + width):
                raise ValueError(f'Changed TU1.5 damage call continuation at {site}')
            if site == 'cc93d':
                action = ('source_damage_voice_request_tu15(s.memory, 0xcc93du, s.gp[3], s.gp[5], s.gp[6]); '
                          'run_115fa0(s);')
            elif site == 'cc95d':
                action = 's.required(0xcb7ddu, 0xcabc0u, false);'
            elif site == 'dcce0':
                action = 'dispatch(s, target, 0xdbd90u, false);'
            elif 'dispatch(' in line:
                direct, literal = re.match(r'\{const auto target=(?:selected\(0x(\w+)u,s.image\)|0x(\w+)u);', line).groups()
                target = selected[direct] if direct else literal
                action = f'dispatch(s, 0x{target}u, 0x{disc}u, false);'
            else:
                action = re.search(r'run_\w+\(s\);$', line)[0]
        yield site, resume, action


def binding(name, raw, current, selected):
    if (digest(raw), digest(current)) != HASHES[name]:
        raise ValueError(f'Changed TU1.5 damage-delivery body at {name}')
    sites = SITE.findall(raw)
    first = selected[name]
    delta = int(first, 16) - int(name, 16)
    if sites[0][1] != name or any(int(actual, 16) - int(disc, 16) != delta for _, disc, actual, _ in sites):
        raise ValueError(f'Changed damage observation map at {name}')
    last = max((tu for _, _, tu, _ in sites), key=lambda tu: int(tu, 16))
    route, labels = [], []
    for site, resume, action in children(raw, selected):
        route.append(f'            case 0x{site}u: {action} return;')
        labels.append(f'    case 0x{resume}u: goto L{resume};')
        # The paired references at these sites are under #if 0. Resume
        # in the live helper, including its real normalization callback.
        if site in {'db33a', 'dbe9c', 'dbeec'}:
            anchor = {
                'db33a': '    native_tu15_damage_body_health::apply(s,',
                'dbe9c': '    native_tu15_damage_report_impulse::DamageReportImpulse{s,',
                'dbeec': '    switch (canonical_branch(native_tu15_damage_impulse_delivery::DamageImpulseDispatch{s,',
            }[site]
            if current.count(anchor) != 1:
                raise ValueError(f'Changed damage impulse continuation at {site}')
            current = current.replace(anchor, f'L{resume}:\n' + anchor, 1)
            continue
        instruction, = (m for m in SITE.finditer(current) if m[2] == resume)
        if not instruction[1]:
            current = current[:instruction.start()] + f'L{resume}: ' + current[instruction.start():]
    method, _ = METHODS[name]
    prefix = [
        f'    switch (halo2::native_frame_damage::run(s, 0x{name}u, 0x{first}u, 0x{last}u,',
        f'        &halo2::native_frame_damage::Delivery<ObservedDamageState>::{method},',
        '        [](ObservedDamageState& s, std::uint32_t pc, std::uint32_t target) {',
        '            switch (pc) {',
        *route,
        '            default: throw std::logic_error("Unbound damage-delivery child");',
        '            }',
        '        }, canonical_branch)) {',
        '    case 0: return;',
        *labels,
        '    case 0xffffffffu: break;',
        '    default: throw std::logic_error("Unbound damage-delivery continuation");',
        '    }',
    ]
    return current.replace('{\n', '{\n' + '\n'.join(prefix) + '\n', 1)


def bind_marker(canonical, prepared):
    """Keep damage's real fallback and authenticate both versions of the whole paired owner."""
    raw = body(canonical, 'b9c20', STATE)
    current = body(prepared, 'b9c20', STATE)
    if ((digest(raw), digest(current)) != MARKER_PINS or current.count(MARKER_FORWARD) != 1 or
            MARKER_INCLUDE in prepared or prepared.count('case 0xb9c20u:run_b9c20(s);break;') != 1):
        raise ValueError('Changed damage marker BAD60 owner or forwarding contract')
    bound = current.replace(MARKER_FORWARD, MARKER_BOUND, 1)
    return MARKER_INCLUDE + prepared.replace(current, bound, 1)


def install(canonical, prepared):
    selected = authenticate(canonical, prepared)
    owners = {}
    for name, (_, description) in METHODS.items():
        raw, current = body(canonical, name, STATE), body(prepared, name, STATE)
        if prepared.count(f'case 0x{name}u:run_{name}(s);break;') != 1:
            raise ValueError(f'Changed TU1.5 damage-delivery root at {name}')
        prepared = prepared.replace(current, binding(name, raw, current, selected), 1)
        owners[selected[name]] = 'Native TU1.5 damage ' + description
    return INCLUDE + bind_marker(canonical, prepared), owners
