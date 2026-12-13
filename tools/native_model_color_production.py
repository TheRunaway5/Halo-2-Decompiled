"""Seal the authenticated RGB conversion leaves in configured compiler inputs."""

import re

from native_frame_misc_replacements import PARTITIONED_NATIVE_OWNER_END
from native_model_marker_lookup_replacements import digest, function


INCLUDE = '#include "rendering/models/native_tu15_model_color_observed.hpp"\n'
OWNERS = {
    'physics_live_support': {
        'resolver': '1d97a2827ec4426bdd7077b006ea21a2adf19d9020e35fe91ade4be3f357bdb4',
        '1346c0': 'fac93c3b00d9865b119052b9defcc61cb76bff1f98bfc980c2f105775def64c0',
        '1349e0': '38a93ac85b22d766c1ba62e39aada03f8f641777cdbbc14ce4f901c7023266f4',
    },
    'lens_draw': {
        'resolver': 'c46e4119795ccb58f93b2bf923c7c0e418cd3d270ab6a48eee974724e624dce4',
        '1346c0': '4f89696375c473563b7fc3741c51e58db132f8279b2da14861a15a136ace7e6c',
    },
    'model_render': {
        'resolver': '57359239fb680e03adea12fc0ce9e509fad6bef6ce05f9c03a9a37e7012d16db',
        '1346c0': 'd26e6547b7b0f8e8ddbb6c3e6d6b91db90100f6c057174b04b848a501b62e8eb',
        '1349e0': '5202e231f7d2b8b0c54b8743f06e8560fbaa28bceb395d79bbdbd919d538f178',
    },
}
CALLBACK = re.compile(r'if\(s\.services\.instruction\)\{s\.services\.instruction\((0x[0-9a-f]+u)\);\}')
SELECTED = re.compile(r'selected\((0x[0-9a-f]+u),s\.image\)')


def install(canonical, output, *, owner, literal):
    pins = OWNERS[owner]
    selected = function(canonical, 'selected')
    if digest(selected) != pins['resolver'] or INCLUDE in output:
        raise ValueError(f'{owner} RGB image resolver or native binding changed')
    addresses = dict(re.findall(r'case (0x[0-9a-f]+u):return (0x[0-9a-f]+u);', selected))
    public_name = f'source_run_{owner}_tu15'
    if any('constexpr auto image=SourcePhysicsContactImage::TitleUpdate15;' not in function(text, public_name)
           for text in (canonical, output)):
        raise ValueError(f'{owner} RGB public image changed')
    raw_dispatch = function(canonical, 'dispatch')
    prepared_dispatch = function(output, 'dispatch')
    entries = {}
    for entry, operation, sites in (('1346c0', 'unpack', 31), ('1349e0', 'pack', 27)):
        if entry not in pins:
            continue
        symbol = 'run_' + entry
        address = '0x' + entry + 'u'
        raw = function(canonical, symbol)
        current = function(output, symbol)
        expected = raw
        if literal:
            if any(addresses.get(operand) != operand for operand in SELECTED.findall(raw)):
                raise ValueError(f'{owner} RGB {entry} has a nonidentity operand')
            expected = CALLBACK.sub(r's.instruction_literal(\1);', SELECTED.sub(r'\1', raw))
        public = f'case {address}:{symbol}(s);break;'
        route = f'case {address}:{symbol}(s);return;'
        if owner == 'physics_live_support':
            expected_route = route
        else:
            route = f'if(target==selected({address},s.image)){{{symbol}(s);return;}}'
            expected_route = f'if(target=={address}){{{symbol}(s);return;}}' if literal else route
        if (digest(raw) != pins[entry] or current != expected or len(CALLBACK.findall(raw)) != sites or
                addresses.get(address) != address or raw_dispatch.count(route) != 1 or
                prepared_dispatch.count(expected_route) != 1 or
                any(function(text, public_name).count(public) != 1 for text in (canonical, output))):
            raise ValueError(f'{owner} RGB {entry} body or route changed')
        tag = 'true' if literal else 'false'
        replacement = (f'static void {symbol}(WorldState &s) {{\n'
                       f'    halo2::model_color_detail::{operation}_observed<{tag}>(s);\n'
                       + PARTITIONED_NATIVE_OWNER_END)
        output = output.replace(current, replacement, 1)
        entries[entry] = dict(owner=owner, image='TitleUpdate15', observation_sites=sites,
                              original_body_sha256=pins[entry], prepared_body_sha256=digest(current),
                              literal_callbacks=literal, reference_body_retained=False)
    return INCLUDE + output, entries
