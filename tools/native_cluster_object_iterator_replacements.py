"""Bind LiveSupport's TU1.5 cluster object-list iterator."""

from native_model_marker_lookup_replacements import digest, function


INCLUDE = '#include "physics/runtime/native_tu15_cluster_object_iterator.hpp"\n'
ENTRIES = (
    ('ba970', 'begin', 'b81d391b5c985d676c8c03568232fbe8c6fac9048bd5230b4d1fe4db574a5626',
     'af33e6c8b1297f97e89398df5746f3b008aad2b932f661413315ac33412372b0'),
    ('ba9e0', 'next', '13279004973ad04670f1645d518483b494d1bfe12192d4fc4c734cfd40f9c9c1',
     '40a1dd66a5105e59f555208378b710c0bae5f30aad87f0efa58081cb37300473'),
)


def install(canonical, prepared):
    installed = prepared.count(INCLUDE) == 1
    entries = []
    for entry, method, source_pin, prepared_pin in ENTRIES:
        owner = 'run_' + entry
        if digest(function(canonical, owner)) != source_pin:
            raise ValueError(f'Canonical TU1.5 cluster iterator {entry} changed')
        current = function(prepared, owner)
        native = (f'static void {owner}(WorldState &s) {{\n'
                  f'    halo2::native_tu15_cluster_object_iterator::Iterator{{s}}.{method}();\n'
                  '}')
        if installed:
            if current != native:
                raise ValueError(f'TU1.5 cluster iterator {entry} is partially bound')
        else:
            if digest(current) != prepared_pin or prepared.count(current) != 1 or INCLUDE in prepared:
                raise ValueError(f'Prepared TU1.5 cluster iterator {entry} changed')
            prepared = prepared.replace(current, native, 1)
        entries.append(entry)
    return (prepared if installed else INCLUDE + prepared), entries
