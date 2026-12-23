"""Authenticate TU1.5 callback closures shared by scene, game and sandbox units."""
from hashlib import sha256
import re

UNITS = {
    'source_run_scene_device_constructor_tu15': ('Scene',
        'rendering/renderer/native_tu15_frame_scene_callbacks.hpp',
        'f517aae9c1e5581dda02dd7d81509f9f1845e4b49e0f71a90739ca802233f61a',
        '30d34d2c58b7adae1e2a3132d26e1da47e7278086c1e5ad7904fdfb58626241f'),
    'source_run_multiplayer_engines_tu15': ('Engine',
        'gameplay/multiplayer/native_tu15_frame_engine_callbacks.hpp',
        '1caff100ae59ec016c8546e6163359f0e0ec9afc673097048a78ac8c863c3f22',
        '073627f25efd9244cefb5605adab76ae6ba1cbe099d3e98d6e55abc0042b47e4'),
    'source_run_sandbox_special_tu15': ('Sandbox',
        'gameplay/objects/native_tu15_frame_sandbox_callbacks.hpp',
        '371ca2b82b0d79ae8aaaa98cd503bc9b5e484e25c8e6f28341cc4f889cd1d9d0',
        '0d47f4f78a3b0290547fd7d220f892641ef1b3e10bd154a77655dbfef9ca0736'),
}
PINS = {
    # Scene
    '283450': ('Scene', 'static_reference',
        '98520a39443cd44961147642bc7711cff98bba760bb06bd2fd97fc2360ff5706',
        '36ecbf1e61748d1f92dcbfddec40522479be17434a759e5307f549fe795932df'),
    '2e4650': ('Scene', 'transform',
        '8a278708d9a4db02f3affd2d9eee7a7f408fad377004526eaa2beeae7cbd2dab',
        '8b4e9152fa2739ec06fc291d27fb131c181f0fa329da114df5f5b3dc19d5e54b'),
    '10ca30': ('Scene', 'effect',
        'fb1651ac1123f3a424e1763781242774dfaca19380db55dab996b1d7bd1bdba5',
        '3a4e10684477bfc3b2643f7fbbbea937f249edef18df3b6d26ac68f767d8f5a1'),
    '121890': ('Scene', 'step<native_single_spill>',
        '6c757bb9d030907df582580ba3eb6130db7ae74d6965f1580de53f7a6d7cad0b',
        'ff60dfc4398da3effba790bfa46dc6ab4fd8f4ab00b1073597019295fa68254e'),
    '316d40': ('Scene', 'activate',
        'cc721708f71a2aea7d258ae5052ddf2c92b032eda83c14327d81cdd2776222b8',
        '2ec37e985137af8641757a36810273310003c57860c0125b7b0fb14523caebc2'),
    '322660': ('Scene', 'notify',
        'a92d3b86fbfc6604d4e4940d6caae738cc7ea00aaef89baa7c41e750cff6c14f',
        '42042ad423eff4f9143236d69b6f8057434ed7ec156318e46b4322deb05b297f'),
    # Engine
    'cf080': ('Engine', 'collect_equipment',
        '0966f87c31dceafb079f6bcc0f90a8153f844eede85c4f51f93b7266429c9fd9',
        '7f512a7b595c156fa6224768c5aa8498704b71f46a89d9a676c8005d3b07cee9'),
    'b2b80': ('Engine', 'queue_equipment',
        'ade05e2d3e6db7966825406347439c8253318c7a2a6663741c6d63229388d74c',
        '08d1ac75397a9f8a38ee245054ec71217430c63179948a3803750265ca970d0a'),
    '197e11': ('Engine', 'equipment_message',
        'bfdf08f8c2e6e3cc43d61f20f4bdcf85441c44abae57aec943bc26a3bbd8db75',
        'de14d7875217ab8b4939bd12e008b76f2d0dbbe67d8c144b0dc02409773cc56f'),
    '1f1320': ('Engine', 'stamp_player_slot',
        '117184289b5b001d4131e49d2dc54f181c36fde4d542f9f24827ea30acc666e9',
        'b673d85fddeb6e5d85f71305f1a37472dfe3f604854cb618c1627a0a6637decf'),
    '153850': ('Engine', 'allow_pickup',
        'a33687fc8dbeefc89ca77a94a3e4e70ac5a40802b96162649bc00de2ac1bfeec',
        '682a4369ceef955599a578a278483c035e1f08525d399ed4ec8002ec87b92f18'),
    '161320': ('Engine', 'notify_pickup',
        '095215752829a33459c1626608c8b75caf18c14552d36283b22fefad712b16b0',
        'ef3690db9207d6bbfc810f457af1dd6b5774d5f694e422243453c429323496e7'),
    '15d670': ('Engine', 'spawn_delay',
        '23cfcac14c99172d81490230f69bab3da5566f52c27645979a7ba7d395ba26d0',
        '65dd5eadabc99154f23fa9e332e6cbbd3e77823bc2a9697b624a94a7880d6059'),
    '18c500': ('Engine', 'sound_request',
        '3509fb7fc71482705908368cc7029f92ca1aa1a4374031b543f49a8ecd85023e',
        'd833833237a0175258ec17d5ac041d374852f3481d3d7d682774d69b39946c46'),
    '208a73': ('Engine', 'announcement<native_single_spill>',
        'fa017b3ce034ed1ad3ca1fa6dcf94019dd9515e63c989e3f3d3880d0890068b0',
        '128a1b87ab91fc7e3184e53ccaade7ffbae532cde93e2ed73a3a4b91f8afcf46'),
    'b1c60': ('Engine', 'notify_owner',
        '6071fe4b3328aa2232059b6bfca1718dcd5fbd9e857801f427bdbbce03c0f838',
        'd8949e0da373628c6dad4db904ebe68f4b43acc0c396b059d6448aa222fb48e2'),
    # Sandbox
    '1cc310': ('Sandbox', 'reset_component',
        'c2047ca1f078b007e1120ef0c81a9bbb613f8137119164c84f3c08975ae9684f',
        'e76be5b77fddc721154cdcdb2e630d8e497e25b67528b425be512db485d72bde'),
    '30b980': ('Sandbox', 'reverse_cast',
        '6e769e84fe1c0336997c07aa4b8f41e3a987c9265eb08940f849b052c8562a7e',
        'd641007733592b90e8729977d52542dac3350cef92770885c9c6518212ea7c2b'),
}
SITE = re.compile(r'^(?:L(\w+): )?[ \t]*s\.instruction_literal\(0x(\w+)u\); (.*)$', re.M)
ACTIVE = {'Scene', 'Engine', 'Sandbox'}


def digest(text):
    return sha256(text.encode()).hexdigest()


def body(unit, name):
    signature = f'static void run_{name}(WorldState &s) {{'
    terminal = 'throw std::runtime_error("Original solver fell outside authenticated CFG");\n}'
    if unit.count(signature) != 1:
        raise ValueError(f'Changed callback signature at {name}')
    start = unit.index(signature)
    return unit[start:unit.index(terminal, start) + len(terminal)]


def routes(current):
    for _, site, line in SITE.findall(current):
        if 'dispatch(' not in line and 'run_' not in line:
            continue
        push = re.search(rf's.push\(0x{site}u,0x(\w+)u\);', line)
        if not push:
            if site == '180470' and line == 'run_243dc0(s);return;':
                yield site, None, 'run_243dc0(s);'
                continue
            # A terminal dispatch passes the current frame directly to
            # the child. A dynamic target has already been read through
            # the typed owner and must not be fetched a second time.
            tail = re.fullmatch(rf'dispatch\(s,(.+),0x{site}u,true\);return;', line)
            if not tail:
                raise ValueError(f'Changed callback at {site}')
            target = tail[1] if re.fullmatch('0x[0-9a-f]+u', tail[1]) else 'target'
            yield site, None, f'dispatch(s,{target},0x{site}u,true);'
            continue
        action = line[push.end():].removesuffix('}')
        literal = re.search(r'const auto target=(0x\w+u);', line)
        if literal:
            action = action.replace('target', literal[1])
        yield site, push[1], action


def binding(original, current, name, pin=None):
    kind, method, canonical, prepared = PINS[name] if pin is None else pin
    if (digest(original), digest(current)) != (canonical, prepared):
        raise ValueError(f'Changed callback body at {name}')
    sites = SITE.findall(current)
    if sites[0][1] != name:
        raise ValueError(f'Changed callback entry at {name}')
    last = sites[-1][1]
    edges, labels = [], []
    for site, resume, action in routes(current):
        edges.append(f'            case 0x{site}u: {action} return;')
        if resume is None:
            continue
        labels.append(f'    case 0x{resume}u: goto L{resume};')
        instruction, = (m for m in SITE.finditer(current) if m[2] == resume)
        if not instruction[1]:
            current = current[:instruction.start()] + f'L{resume}: ' + current[instruction.start():]
    # This alias is the same LiveState supplied by the registered owner.
    # Retain the original object across children, including private MMX state.
    prefix = [
        f'    switch (halo2::native_frame_callbacks::run(s, 0x{name}u, 0x{last}u,',
        '        [](halo2::physics_world_runtime_detail::WorldState& base, std::uint32_t pc, std::uint32_t target) {',
        '            auto& s = static_cast<WorldState&>(base);',
        '            switch (pc) {',
        *edges,
        '            default: throw std::logic_error("Unbound TU1.5 callback");',
        '            }',
        f'        }}, &halo2::native_frame_callbacks::{kind}::{method})) {{',
        '    case 0: return;',
        *labels,
        '    case 0xffffffffu: break;',
        '    default: throw std::logic_error("Unbound TU1.5 callback continuation");',
        '    }',
    ]
    return current.replace('{\n', '{\n' + '\n'.join(prefix) + '\n', 1)


def scene_allocation_observations(prepared):
    # The standalone 16E6A0 ABI reports physical single-step PCs. The scene
    # interpreter's nested REP trace also reports the terminal zero-count
    # iteration. Execute its original loops for observable nested calls so
    # that changing/throwing observers see the right registers and stores.
    state = 'struct LiveState : physics_world_runtime_detail::WorldState {\n'
    root = 'LiveState s{m,observe,services,image};s.load(abi);'
    bridge = 'static void run_16e6a0(WorldState &s) {\n    // BEGIN native TU1.5 datum allocator\n'
    guard = 'if(s.image==SourcePhysicsContactImage::TitleUpdate15) {'
    if any(prepared.count(site) != 1 for site in (state, root, bridge)) or not all(
            prepared.count(f'--s.gp[1];if(s.services.instruction)s.services.instruction(0x{pc}u);') == 1
            for pc in ('16e733', '16e73a')):
        raise ValueError('Changed scene allocator observation protocol')
    current = body(prepared, '16e6a0')
    if current.count(guard) != 1:
        raise ValueError('Changed scene allocator bridge')
    prepared = prepared.replace(state, state + '''    bool standalone_datum{};
    bool use_datum_bridge() const {
        if(standalone_datum || (!services.instruction && !observe))return true;
        const auto *cursor=immutable_cursor.cursor;
        return cursor && (!observe || cursor->observation_only_stores) &&
            !(cursor->first_trace && *cursor->first_trace) &&
            !(cursor->second_trace && *cursor->second_trace);
    }
''', 1)
    prepared = prepared.replace(root, root + 's.standalone_datum=entry==0x16e6a0u;', 1)
    return prepared.replace(current, current.replace(guard, guard.replace(') {', ' && s.use_datum_bridge()) {')), 1)


def install(canonical, prepared):
    unit, = (entry for symbol, entry in UNITS.items() if 'void ' + symbol + '(' in canonical)
    kind, header, original_hash, dispatch_hash = unit
    if kind not in ACTIVE:
        return prepared, {}
    dispatcher, = re.findall(r'^static void dispatch\([^\n]+', prepared, re.M)
    if (digest(canonical), digest(dispatcher)) != (original_hash, dispatch_hash):
        raise ValueError(f'Changed {kind} image or callback map')
    if kind == 'Scene':
        prepared = scene_allocation_observations(prepared)
    entries = {}
    for name, (signature, method, _, _) in PINS.items():
        if signature != kind:
            continue
        raw, current = body(canonical, name), body(prepared, name)
        if prepared.count(f'case 0x{name}u:run_{name}(s);break;') != 1:
            raise ValueError(f'Changed {kind} callback root at {name}')
        prepared = prepared.replace(current, binding(raw, current, name), 1)
        entries[name] = 'Native TU1.5 ' + kind.lower() + ' ' + method.split('<')[0].replace('_', ' ')
    return f'#include "{header}"\n' + prepared, entries
