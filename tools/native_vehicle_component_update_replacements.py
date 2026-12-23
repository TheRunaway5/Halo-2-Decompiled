"""Compose TU1.5 component updates with the existing vehicle frame owners."""
from native_physics_wake_replacements import bind_relocated

INCLUDE = '#include "physics/vehicles/native_tu15_vehicle_component_updates.hpp"\n'
METHODS = {
    '115600': 'Vehicle.check_object(run_1105e0)',
    'bc910': 'Object.mark(run_bbe70, run_b8250, run_bd6a0)',
    'f2960': 'Vehicle.driving_mode()',
    'baa80': 'Object.set_active(run_b8250, dispatch)',
    'b86c0': 'Object.velocities(run_b8630, run_1c8430, run_baa80, run_b8250, run_bc910)',
    'f1d00': 'Vehicle.reset_rows()',
    'f11a0': 'Vehicle.check_inputs()',
    '1105e0': 'Vehicle.check_secondary(run_e7e30)',
    'e7e30': 'Vehicle.check_primary()',
    '208ed0': 'VectorPair.copy()',
}
# Pin the relocation map plus each unmodified and specialized body. Other
# vehicle owners have already been installed by the time this hook runs.
UNITS = {
    'VehicleState': (
        '1ad94227d3a1fefcce67499652d13611b97df348eef749f2bb19c323da59196a',
        {
            '115600': ('cf10331eeec582fc9a9eba57e89225a1379534e0a989c73a5417a4cab0e998c9',
                        '3754b32760f21ae4abfacb94865fa65412c0652a7112e2dce359f80a83305c09'),
            'bc910': ('41c87ad2f1f1b7de83abb457d5b240fb9e3762ea94d9adf9a537833775c8af8d',
                       '13ba085e0ee81868eb18b67596e23672626bccb08cd384300bde2fe804a3e4d6'),
            'f2960': ('1785141e1c9b35cc274a6359510e671c302add705be213f9574b999baf11d692',
                       '3343eda495d1eb47c52ca593d7269efe9b0475860b697d6be4cacf39f24dd20c'),
            'baa80': ('2b530344a4bc724c64de0266ee71ccc2d7578e0c6f85e7c387a9d8c5fcd35f09',
                       '174b67b41e12966dbbdd232bc133a283e22a7e9607ea713ad02ec93f8ab1a44c'),
            'b86c0': ('576dc61bd237c967d19ac0832294603e021c3a8eb12497c09ab686e1958dad78',
                       'fa2a1cd34bf83c58f8da7dadbac0c4b2d30ed553bd68f892ee773ec9cf9461cd'),
            'f1d00': ('1593557bef6bc1cf316a9be21bee76697e4768e90806bf4be272620627f3a2bc',
                       '525406c1bab31a7f0bd9ac41901ae6b61b37a8adb3012286371a5257fab127b2'),
            'f11a0': ('13f050cc72ace80ff3a72c3c203c4eb82ec436f177af1196643c15e908d45234',
                       'b0ca35629f2559f2d55cd507c32fa5ac9474be326b4af781254930c113e4b947'),
            '1105e0': ('235a17095137719d19f0e25b968671bfb7c3ed51dae0b5870b484140cf6b5ab1',
                        'f776e27d398a180cbc81a673a16fe27112d96e3e691607543dc8869742eb5b94'),
            'e7e30': ('1e05822b02ebe455168938fafc89c2d9a0c79737cfcedbdafef32398a02c1684',
                       '4fa863061d9ca7d2ddd787394e8eb01f0ca328529770ae10ef3869954678e567'),
            '208ed0': ('954c40d2289598dbc4b6271847884397b4ed9fa74383123c8d14176a9940c07d',
                        'cda0e5f6d4ce0ec50a6a73fef94a41dc55f1d44a076b509d1762f0f9bc302c42'),
        })
}


def prefix(state, entry):
    owner, call = METHODS[entry].split('.', 1)
    return ('\n    if(halo2::native_vehicle_component_updates::admitted(s.image))\n'
            f'        return halo2::native_vehicle_component_updates::{owner}{{{{s}}}}.{call};')


def install(canonical, output):
    return bind_relocated(canonical, output, INCLUDE, UNITS, prefix)
