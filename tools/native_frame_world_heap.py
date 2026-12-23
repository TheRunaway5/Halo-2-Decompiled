"""Bind the canonical-observation allocator path in the Phantom/World composition."""

from native_frame_world_queries import Owner
import native_frame_world_factory as factory

INCLUDE = '#include "physics/runtime/native_tu15_frame_world_heap.hpp"\n'
OWNERS = {
    '148a10': Owner('149da0', '149def', 33, 2, 'allocate()', 'allocate array through remapped heap services',
        'e8168cfe8c127f584fd54299682e1133be6f3c7546c80f22dbfd6fd832c350f8',
        'de16fdce2f358c2d7c3205f96703141ff39924e574d119833bd48fc1b6fa57bf'),
    '22e950': Owner('233250', '23340f', 125, 2, 'reserve()', 'allocate from remapped primary pool',
        'ed346d8b39a5604b8aa25472a14313679ae5e13f21bcc3f987ae4e41e5ef1b7b',
        '76d7b62711a230652ab6caaa1edff56225b1c6f1b310647fb2d8a175a96cf472'),
}
TAIL = {}
body = factory.body
links = factory.links


def bridge(name, source):
    return factory.bridge(name, source, OWNERS, TAIL, 'heap')


def install(canonical, prepared):
    return factory.install(canonical, prepared, owners=OWNERS, tail=TAIL, include=INCLUDE, scope='heap')
