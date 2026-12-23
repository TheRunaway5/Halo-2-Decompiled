"""Bind the TU1.5 contact notifications on the observed World provider."""

from native_physics_wake_replacements import bind_relocated

INCLUDE = '#include "physics/runtime/native_tu15_contact_notifications.hpp"\n'
METHODS = {
    '31c350': ('0x3b90', 'notify<false>(dispatch)'),
    '31e940': ('0x3b90', 'notify<true>(dispatch)'),
    '31f400': ('0x3b70', 'removed(run_31e940, run_31c350, run_322220, run_312f20)'),
    '31c520': ('0x3b90', 'accumulate()'),
    '2297d0': ('0x4900', 'eligible()'),
    '208fb0': ('0x4900', 'packet()'),
    '2ef680': ('0x3ac0', 'select_pair(dispatch)'),
    '2f48a0': ('0x3a60', 'construct(dispatch, run_2e0a60, run_305560)'),
    '2e13b0': ('0x3b00', 'allocate(dispatch, run_2f48a0)'),
    '27e4a0': ('0x3a70', 'test_pair(dispatch, run_1d2c70)'),
    '1d2cf0': ('0x48c0', 'property_2002()'),
    '1d40b0': ('0x48c0', 'remove_row(run_2298b0, run_1dc1a0)'),
}
UNITS = {'ObservedWorldState': (
    '20de37b96fc56e19b3ec67f5a2e7aedebe84b001436654380330b4704430f0f2',
    {
        '31c350': ('b6aa4b3ebf9f5457f069d7e9b8d3f03a8363bd08adfabd37500faed23822c68d',
                    '675d7fedb5808f1c5e9008fd2dd3223946f2224461166bf4ea35a4c04ce80348'),
        '31e940': ('f5ee34d214190d9cd4f4c4897a3af1af0207eba89971491f742052d26c1afc5d',
                    '40664e45d04388b6eb631ab1bffa793b184f226f2f7c851effa7f102606d9f74'),
        '31f400': ('93e7a48f19ef19a5903dc4e994b9342f59f9a70f3a69e8d1eb8858bc337ab97c',
                    '74bdafea2b6de576a33fb84cdc40fa8e2dec226478bf7ec3639796830ba961a2'),
        '31c520': ('8ad1b465dea0ca011e302a00779b263bf1d55db1eae54d1dad0cbfb7ae9dc70d',
                    '8ad1b465dea0ca011e302a00779b263bf1d55db1eae54d1dad0cbfb7ae9dc70d'),
        '2297d0': ('d1cbd9e2259c35cfb70f48129b3683f8b40b8bbd15c9aec8d746aab2dc854df9',
                    '60ccc02a5e788972a0034e1056066fc41f78f41828a04963258e7a18ddc3201d'),
        '208fb0': ('4f74cd283576f40cd468e7c131ae26a3f2343715ac2fe5c7873ba28fd34d53e8',
                    '4f74cd283576f40cd468e7c131ae26a3f2343715ac2fe5c7873ba28fd34d53e8'),
        '2ef680': ('8bae77d1aa1c2e449dd4f539c962dc0e165189d02cf5d8a7228a8c1621217df1',
                    'aa82a81907180e3cf0cb4d46ac144ae4446945e2e397d8a194523bef8c788c0e'),
        '2f48a0': ('c4f8dfbe395190d9f67cb15d2beed9628376c3435f1b1aeb606c4152b1a0a444',
                    '90be4eed913853418934c2103cd0ad9b028378016e4e16f74a2524aa78deaeaa'),
        '2e13b0': ('616cf15cad416432880b039d819393e2035621994c06349ff648de6650eb78ca',
                    '7cd91dc8732fce829c12596a3b101d2e0941c3390a2a197753cea041d04bf3bc'),
        '27e4a0': ('751a2fcb9f86b1cc518c0e3ccfe4846121effce14c345b31a8c8a1ed49d9945a',
                    'e251a697a8f287ac8c2a884a21f5156ffd7998f28b1329c122d25417625eeab7'),
        '1d2cf0': ('bf8f809efe80c59d39548b9504cbcdae1152908e2c867e0a9cfb83544f5f04b2',
                    'bf8f809efe80c59d39548b9504cbcdae1152908e2c867e0a9cfb83544f5f04b2'),
        '1d40b0': ('75d770b0e9355b8fb35c9e985d4e35680d3fb94b6676cc13cf77dd4f04379168',
                    'cdf8f0f610fa3183f80d4f29969cbd025c437fa1fc500c5fcfd7b7fa7e5510bf'),
    })}


def prefix(state, entry):
    delta, invoke = METHODS[entry]
    return ('\n    if(halo2::native_contact_notifications::admitted(s.image))\n'
            f'        return halo2::native_contact_notifications::Contacts<{state}, {delta}>{{{{s}}}}.{invoke};')


def install(canonical, output):
    return bind_relocated(canonical, output, INCLUDE, UNITS, prefix)
