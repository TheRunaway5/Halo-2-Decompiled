"""Authenticated TU1.5 World pressure, sweep and multiplayer command owners."""

import hashlib
import re
from dataclasses import dataclass


@dataclass(frozen=True)
class Owner:
    entry: str
    state: str
    source: str
    prepared: str
    routes: int
    sites: int
    description: str
    delegate: str


WORLD = 'ObservedWorldState'
SESSION = 'WorldState'
SELECTOR = '20de37b96fc56e19b3ec67f5a2e7aedebe84b001436654380330b4704430f0f2'
OWNERS = {
    '148360': Owner(
        '1496f0', WORLD,
        '8210f426d71489993fa06022936bb8ea596fe60d2434e3d29e0a53785c5afb94',
        'cbb7e41d64dcc42c2418d4b18fb41dde2f4fe2aa5f01d1b2e7561c7ea9e1a38e',
        10, 123, 'TU1.5 World pressure drain, including guarded recursion, reclamation and cache refresh',
        'Pressure<ObservedWorldState>{{s},run_148740,run_1c5ff0,run_1482f0,dispatch}.run()'),
    '27f920': Owner(
        '283380', WORLD,
        'bfe40409fdbc6fecb6512bbdf93fb74d220c78424de57adbdad95bdc23403184',
        '4859276ab6ac35b26be38e0f6a0bc84bae2235af8751d0d2ddb5ee1cddc54ff8',
        4, 68, 'TU1.5 World sweep property and owner exclusion scan',
        'may_sweep(s)'),
    '25c290': Owner(
        '25c290', SESSION,
        '7fdac2f974b379471015e5053c2172851a0c8163b66816ff85f7f81c7ca50d1a',
        '73878b3fb10240dff1acf8ffe02ba2c5de3e02739c1bbbe660ccb3019832b421',
        2, 96, 'TU1.5 multiplayer session snapshot and dirty fields',
        'Update<WorldState>{{s}}.run()'),
}
HEADERS = {
    WORLD: 'physics/runtime/native_tu15_world_command.hpp',
    SESSION: 'gameplay/multiplayer/native_tu15_command_fields.hpp',
}


def digest(text):
    return hashlib.sha256(text.encode()).hexdigest()


def body(text, symbol):
    signature = f'static void run_{symbol}({OWNERS[symbol].state} &s) {{\n'
    if text.count(signature) != 1:
        raise ValueError('Missing or repeated command owner ' + symbol)
    start = text.index(signature)
    return text[start:text.index('\n}', start) + 2]


def hook(owner):
    ns = 'halo2::native_world_command' if owner.state == WORLD else 'halo2::native_command_fields'
    return f'    if({ns}::enabled(s))return {ns}::{owner.delegate};\n'


def verify_routes(text, symbol, owner, canonical=False):
    if (text.count(f'case 0x{symbol}u:run_{symbol}(s);break;') != 1 or
            text.count(f'run_{symbol}(s);') != owner.routes):
        raise ValueError('Command routes changed for ' + symbol)
    if owner.state == SESSION:
        route = f'case 0x{symbol}u:run_{symbol}(s);return;'
    elif canonical:
        route = f'if(target==selected(0x{symbol}u,s.image))' + '{run_' + symbol + '(s);return;}'
    else:
        route = (f'if(target==(s.image==SourcePhysicsContactImage::MapPack11?0x{symbol}u:0x{owner.entry}u))'
                 '{run_' + symbol + '(s);return;}')
    if text.count(route) != 1:
        raise ValueError('Command dispatcher changed for ' + symbol)


def authenticate(canonical, symbol):
    owner = OWNERS[symbol]
    original = body(canonical, symbol)
    if digest(original) != owner.source:
        raise ValueError('Command body changed for ' + symbol)
    verify_routes(canonical, symbol, owner, True)
    if owner.state == WORLD:
        selector = re.search(r'^std::uint32_t selected\([^\n]+', canonical, re.M)
        if not selector or digest(selector[0]) != SELECTOR:
            raise ValueError('World image relocation changed')
        sites = re.findall(r'\.instruction\(world_observation_pc\(0x([0-9a-f]+)u,0x([0-9a-f]+)u,s\)\)', original)
        delta = int(owner.entry, 16) - int(symbol, 16)
        if any(int(b, 16) - int(a, 16) != delta for a, b in sites):
            raise ValueError('World observation offsets changed for ' + symbol)
        markers = [int(b, 16) for _, b in sites]
    else:
        markers = [int(pc, 16) for pc in re.findall(r'\.instruction\(0x([0-9a-f]+)u\)', original)]
    if len(markers) != owner.sites:
        raise ValueError('Observation sites changed for ' + symbol)
    return set(markers)


def install(canonical, prepared):
    if 'static void run_148360(ObservedWorldState &s) {' in canonical:
        state = WORLD
    elif 'void source_run_multiplayer_engines_tu15(' in canonical:
        state = SESSION
    else:
        raise ValueError('Unexpected TU1.5 command unit')
    include = f'#include "{HEADERS[state]}"\n'
    installed = include in prepared
    if prepared.count(include) > 1:
        raise ValueError('Repeated command header')
    labels = {}
    for symbol, owner in OWNERS.items():
        if owner.state != state:
            continue
        authenticate(canonical, symbol)
        verify_routes(prepared, symbol, owner)
        code = body(prepared, symbol)
        prefix = hook(owner)
        if installed and not code.split('\n', 1)[1].startswith(prefix):
            raise ValueError('Missing command bridge for ' + symbol)
        original = code.replace(prefix, '', 1) if installed else code
        valid = (owner.source, owner.prepared) if state == SESSION else (owner.prepared,)
        if digest(original) not in valid:
            raise ValueError('Prepared command body changed for ' + symbol)
        if not installed:
            prepared = prepared.replace(code, code.replace('{\n', '{\n' + prefix, 1), 1)
        labels[owner.entry] = owner.description
    return (prepared if installed else include + prepared), labels
