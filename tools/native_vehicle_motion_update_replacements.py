"""Compose TU1.5 motion updates with the existing vehicle frame owners."""
from native_physics_wake_replacements import bind_relocated

INCLUDE = '#include "physics/vehicles/native_tu15_vehicle_motion_updates.hpp"\n'
METHODS = {
    '143860': 'Matrix.basis()',
    '321070': 'Inertia.reciprocal()',
    '1d3580': 'Component.set_bounds(run_1d1c00, run_3115f0)',
    '1d34b0': 'Component.set_transform(dispatch)',
    '1d4510': 'Component.inertia(dispatch)',
    '1d45a0': 'Component.mass()',
    '3115f0': 'Bounds.publish(dispatch)',
    '3210d0': 'Inertia.diagonal()',
    '2b3e0': 'Direction.normalize_pair()',
    'a8380': 'Velocity.clamp()',
    '1442f0': 'Matrix.transpose()',
    'bb050': 'Placement.world(run_143860, run_1441d0)',
    'f7650': 'Suspension.select(dispatch)',
    'f8210': 'Suspension.update()',
    'f32c0': 'Contact.copy_contact()',
    'f73b0': 'Contact.recent()',
    'f2b30': 'Contact.ratio()',
    'f7440': 'Contact.weight()',
    'f7520': 'Contact.update_time(run_f73b0)',
    'f7230': 'Contact.update_reverse(dispatch, run_30bd0)',
    'f2d80': 'Gear.select()',
    'f2f90': 'Gear.update(run_f73b0, run_f2b30, run_f2b80)',
}
# Pin the relocation map plus each unmodified and specialized body. Other
# vehicle owners have already been installed by the time this hook runs.
UNITS = {
    'MotionState': (
        '771300930484d824648b4efc363e270e680eae6c45ec6ff73b04312731cab022',
        {
            '143860': ('82694d4a20e4547d95a40ae911acba1182be728910d4b2915ac1f850bb9f36a8',
                        'ae5cd709e21e1069b77be78f98a2a0dac3717a51037db66dcf06a496803feee1'),
            '321070': ('fceaae7bc711e620d6eef070fbcd60614cf5e6432aee3804ecca5fc4172977ed',
                        '47dab848a8d7a5283191ea80a9d6b2158d85daea6c2c74a13e4016a604f5f5c5'),
            '1d3580': ('42988761eb5aec57408afafe0c5761439ed5433211ff559286dcf3d37340d3e4',
                        '5cb4f24f1468dcbb8e08858c7428bdb91d4f3859fccf6dc807b3cba3d13b6143'),
            '1d34b0': ('05512dd65afaeeeb1dcb466b75db6b65a29a77cd3f7d4cda8a87b35d5db41419',
                        '8b67d35485373f9a5cf655a1246d587cb74113e3f3432b637dc375574672b308'),
            '1d4510': ('baaf5e16cec249fd0de8d4bf14341af4f814241fb3370aa1890a92fee1798057',
                        '8c90c2adf9501d874c1a536fb2339c757c6819fb132eda39526784b55cbe08f0'),
            '1d45a0': ('a05024afca4d8cf7bed000bd8142ddfd2d7c90e796bb57fba84aa9ca95c3a99c',
                        'a40cb44867af16b12485efc326d5355da9d8ead8e4aa63e5b553600088a7331f'),
            '3115f0': ('6d7da9959576c32dd6a517e2b6f00d5b78697ab4236f98c1e4ad99ab76d4009f',
                        'f34138d69ee1c676c095d93ffde170518391089979f244e5b9320f9b3bbecec3'),
            '3210d0': ('6ffb5f0d6127a421d6ad8f78f93d3d3aa92c67e1ded9dbde7d21f031ced2fd36',
                        '95d40bf301f517a7ddbf8310a71fa504e8515757cdb6dc22c9cc18b990d4ac87'),
            '2b3e0': ('fd1f94857c88ca7d7eeb3a0024fb7e2768fd845e6b2eef6b549755f3ccd76d3c',
                       '3c00e9800e70a93937cc6947b4191fa4fc30c63cff928276b4ff164641a64ca6'),
            'a8380': ('92add1f46416bc08f37fabad9b3328ce53434b60667ff45a3aeba8ab6f6c1d6d',
                       'db63888d38a07eb5fa6e4b0fe4002195b93bbdf8bc5b262fb0fbd76f3cf00c12'),
            '1442f0': ('61de8903b2a2a7e5dfa0e4aa4650082e112ea8a1e4b40fdd6a33dee49ecbe174',
                        '0c8c883147373c20bd1a4f10427884703cff8eb4731b982f8af7b24f78b9061d'),
            'bb050': ('f2f99795a1d16b0e801bdefaa563ef3cb2b9ed214da8be5ecbfd5802ac5ac6b4',
                       '892565055fd422f98a6bc126e71b04e13bbfc05ea1d85e3a0db804d9bc78e694'),
            'f7650': ('7ce56f1d9b5e9b479ccc5d53ad495d2b0d2fc7ac737b4ee3c930e2eaa41f1301',
                       '8e10ce38d61ff678eec35c56dcc9da0150f3bf825021fbd361cbf1e185ffbbbf'),
            'f8210': ('2e7680d02b1f6f629b6b7455b665388d97c80c9721cf26a9d769c5d7d8fe835a',
                       '29c9206ad49b75199121a49d4e9877cbccb79e8f88f8db3e40fdc00f0071c359'),
            'f32c0': ('be9c4186550cf978753e5d82e8212d8eb51f8dbecbd453a64f16c2098a69f0b8',
                       'da7a75d37b73e2e0a9cde209ffae7218c93c4606203e89c34a0a6f8cd68ecd41'),
            'f73b0': ('8d57345d7a443fefe8f19dd87cf44a3c176cec57dba10b404c7317d22c8c596e',
                       'df9756bf42626f7868c35b382a2a189223b4dbb5dd8ec3288525419332c6780d'),
            'f2b30': ('1fd1a752ef2d946d8216b24a6e08741c176ebb5b311d33aed212d6cd6bcc1ac9',
                       '4664f9091cb0ffcfecfa5232bbfedc538e69208f3c476c4589e3367ce2c76a77'),
            'f7440': ('0a0ee1aa235eee3ca7d77e198b939a37212fc4ba4fc99d009e8da7afa5f4ca9a',
                       'ba6ea9c3c3f994f884596c866e99a69609793d8268912e8f6ae06dda63f71a23'),
            'f7520': ('e001fe56b20f4343b0fc3f340ba6936d859aed206963fdeba64dff740ddc6a32',
                       'e1c10919f0709fcec530a21bcd76c88e9e57cc846f640312df0ee8dc0797a45d'),
            'f7230': ('4a3751f563012e88d1e721e1e4889ba91815c5970e03ff12bb66197210b50b42',
                       '909e4106d48abcee9f1dbaa8089acf1b3dbef5114b2bea7a07b98b289ad55c00'),
            'f2d80': ('f7dd64ed8e205b8477b6c8f3476fe56b6cec62ea4af70151d246cf4e72af86cb',
                       '5f6c3640390e4034a05bd7dbde2b551d1498b03bb4363a14263c6141f8dfda1e'),
            'f2f90': ('39c5fbf0e3bee44848d3a14a0519249def576a178b2b688f7a109d2958ba64a2',
                       'f44a66af9a0910599ddcb14feeeb269ecff18493064300f75a2b5cb61eb9e5eb'),
        })
}


def prefix(state, entry):
    owner, call = METHODS[entry].split('.', 1)
    return ('\n    if(halo2::native_vehicle_motion_updates::admitted(s.image))\n'
            f'        return halo2::native_vehicle_motion_updates::{owner}{{{{s}}}}.{call};')


def install(canonical, output):
    return bind_relocated(canonical, output, INCLUDE, UNITS, prefix)
