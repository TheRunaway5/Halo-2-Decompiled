"""Bind the authenticated TU1.5 LiveSupport component-tick caller."""

import hashlib
import re


INCLUDE = '#include "physics/runtime/native_tu15_object_component_tick.hpp"\n'
PREFIX = ('\n    if (native_object_component_tick::bridge(s, dispatch, run_fa430)) return;')
BODY = re.compile(r'^static void run_1d6fb0\(WorldState &s\) \{.*?\n\}', re.M | re.S)
VEHICLE = re.compile(r'^static void run_fa430\(WorldState &s\) \{.*?\n\}', re.M | re.S)
BODY_SHA256 = 'eee9b30b36a9c0520393dff99f203105323e030ab0b185910add990e34b057c7'
GENERATED_BODY_SHA256 = '7e41b31cb491dd8ef45f350f3c40831903b55c8afc9fb305ed4949da94d884ff'
VEHICLE_SHA256 = 'ed7e94172ab141e5394bc3ce9641c62f935f31baf1dacba05e2af0c1a857dade'


def canonical_body(body):
    opening = body.index('\n')
    if body.startswith(PREFIX, opening):
        return body[:opening] + body[opening + len(PREFIX):]
    return body


def _check_body(source, body):
    digest = hashlib.sha256(body.encode()).hexdigest()
    if digest == BODY_SHA256:
        return
    if digest != GENERATED_BODY_SHA256:
        raise ValueError('Complete TU1.5 component tick parent changed')
    # The current LiveSupport generator emits C1 at eight FLDs and two
    # FSTP ST(0)s, plus six status-aware FSTP m32 stores. Authenticate
    # the complete fresh body and the same helper used by the sphere path.
    # The projection checks the older pin only. Never emit it as source.
    from native_sphere_ray_cast_replacements import SINGLE_SPILL, SINGLE_SPILL_PIN
    helpers = SINGLE_SPILL.findall(source)
    if len(helpers) != 1 or hashlib.sha256(helpers[0].encode()).hexdigest() != SINGLE_SPILL_PIN:
        raise ValueError('TU1.5 component tick single-spill helper changed')
    projected = body.replace('s.fp.status&=~0x200u;', '').replace(
        'native_single_spill(s.fp.st(0),s.fp.status)', 'u(spill(s.fp.st(0)))')
    if hashlib.sha256(projected.encode()).hexdigest() != BODY_SHA256:
        raise ValueError('TU1.5 component tick differs beyond the C1 and spill sites')


def replace_object_component_tick(source):
    matches = list(BODY.finditer(source))
    vehicles = VEHICLE.findall(source)
    if len(matches) != 1 or len(vehicles) != 1 or source.count(INCLUDE) > 1:
        raise ValueError('TU1.5 component tick requires exactly one parent and its direct vehicle child')
    match = matches[0]
    body = canonical_body(match[0])
    _check_body(source, body)
    if hashlib.sha256(vehicles[0].encode()).hexdigest() != VEHICLE_SHA256:
        raise ValueError('Complete TU1.5 component tick direct vehicle child changed')
    opening = body.index('\n')
    result = source[:match.start()] + body[:opening] + PREFIX + body[opening:] + source[match.end():]
    return result if INCLUDE in result else INCLUDE + result
