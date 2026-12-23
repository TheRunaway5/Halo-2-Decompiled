"""Bind TU1.5 fixed results, contact material, property and table queries while retaining the original child boundaries."""

from native_physics_wake_replacements import bind_relocated

INCLUDE = '#include "physics/runtime/native_tu15_object_queries_frame.hpp"\n'
# The existing constant-query binder owns 9B560, 9D5A0 and 9D900.
FUNCTIONS = {'229490': 'current_entry', '253ee0': 'invalid_index', '2e4360': 'copy_endpoint', '2e22a0': 'resolve_child', '3126f0': 'get_field', '1f1de0': 'surface_word', '1d2c70': 'find_property'}
UNITS = {'ObservedWorldState': (
    '20de37b96fc56e19b3ec67f5a2e7aedebe84b001436654380330b4704430f0f2',
    {
        '229490': ('ed57cfa259c473c9de99c4f3f39ddef74609ac909ca143de979415413663ffd1',
                   'e1d8f88ae02227eaeb5d9acbd892f7a9b5f140015e8eddeea00fd2b7afdc2efd'),
        '253ee0': ('af8d10adf3f7539c6a309ba4e32ab789426dd92a8e2a5d938d50a483462b6e06',
                   'af8d10adf3f7539c6a309ba4e32ab789426dd92a8e2a5d938d50a483462b6e06'),
        '2e4360': ('e4d88c64855e99b15097b660fbabc1a8c7ef41b86cb2a352abf26c741bf7a4aa',
                   'e4d88c64855e99b15097b660fbabc1a8c7ef41b86cb2a352abf26c741bf7a4aa'),
        '2e22a0': ('6e85ad8e4266611bf23de2a88a239612d0d5b872707ee6a6ca209eaedc93dbc4',
                   '6e85ad8e4266611bf23de2a88a239612d0d5b872707ee6a6ca209eaedc93dbc4'),
        '3126f0': ('36cfd2a3f4de5901033b76d42a9c0038b48ff62747e9e095a894b53cb03783dc',
                   '36cfd2a3f4de5901033b76d42a9c0038b48ff62747e9e095a894b53cb03783dc'),
        '1f1de0': ('5f4ad659db06457bdf72799b624b859907d8f5ee47aaf54a6600531286f3898c',
                   '021d9e5d65ff2f42b139fe12970ca17ee3150e6c2792679ac85c74a4c165dd0b'),
        '1d2c70': ('26ac6aada0592261c0e84ddbccc2a2996923e1976a7449c7d63c032740c538c8',
                   '26ac6aada0592261c0e84ddbccc2a2996923e1976a7449c7d63c032740c538c8'),
    })}


def prefix(state, entry):
    owner, invoke = {
        '229490': ('Top', 'top_entry()'),
        '253ee0': ('Fixed', 'run<0x253ee0, 0x1cb030>()'),
        '2e4360': ('End', 'endpoint()'),
        '2e22a0': ('Child', 'child(dispatch)'),
        '3126f0': ('Field', 'member()'),
        '1f1de0': ('Material', 'material()'),
        '1d2c70': ('Property', 'property()'),
    }[entry]
    return ('\n    if(halo2::native_object_queries::admitted(s.image))\n'
            f'        return halo2::native_object_queries::{owner}<{state}>{{{{s}}}}.{invoke};')


def install(canonical, output):
    return bind_relocated(canonical, output, INCLUDE, UNITS, prefix)
