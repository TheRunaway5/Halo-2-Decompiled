"""Replace authenticated TU1.5 live object motion helper bodies."""

from native_world_update_queries_replacements import bind_fixed_tu15

INCLUDE = '#include "physics/runtime/native_tu15_live_object_updates.hpp"\n'
CALLS = {
    # The material lookup installer authenticates this CALL and its return PC.
    '184920': 'group_model_nodes([](WorldState &s){s.push(0x184a12u,0x184a17u);run_184b90(s);})',
    '1eeb50': 'motion_record()',
    '1f47e0': 'movement_event(run_11ece0)',
    '1df5b0': 'replace_reference(run_1df6b0, dispatch)',
    '1edd10': 'contact_record(run_1f9c80, canonical_branch, dispatch)',
    '1d1e00': 'activity_bitmap(run_1ec970)',
    '1de810': 'group_bitmap(run_dda90)',
    '1ce720': 'initialize_pair()',
    '121e30': 'quantize_interval(run_32cc0c)',
    '12f620': 'select_threshold()',
    '184e20': 'expand_transform()',
    'c9c30': 'sample_curve()',
}
PROVIDERS = {
    'src/physics/physics_live_support_tu15_generated.cpp': (
        '1d97a2827ec4426bdd7077b006ea21a2adf19d9020e35fe91ade4be3f357bdb4',
        {
            '184920': ('6bfd953051677318b3da9b6ff8bc89da1fc3adc7b40bdd7dc6f33cabfd65e946',
                        '864485dc8fae1a8e3f4661bb6270a8317548c8f6a1c2e266b5e9c8107e1136c1'),
            '1eeb50': ('4f46006ca5d6ba97d25fdde5a93242bc2ad40792262218c2403f30fec1dbf90d',
                        'aa6d0b286fae0a168c5c6f9be973e60d6ebbbf82639bf65400802dab54c57678'),
            '1f47e0': ('83727ff70663dbda3d4dab25e23f49d0d35c0310671d06018b071eab2ddb5055',
                        '01affffb801880dc56c8ed53a27d6af37bb5b82e5e15c0ca5afe338d15013a06'),
            '1df5b0': ('fc2e1df4b87e03a1ca2da4ea2839043718614e897b962c45069b34a25065778b',
                        'c54774d80c2f10177a9a32da1fd43a14d9fb9a7f097e7dbd2aa45d46d5ff6da1'),
            '1edd10': ('d89f8a313c10ea7e8d56b04c6a4831a30a61393b2369c6fc55d83ef8115daf59',
                        'b442ba25f47c3712c3c6db040930015b9ed35c126016d23656b52eea8400b99b'),
            '1d1e00': ('bb6c133e1c87c3e64e65043c99dd96d1649d6f1c92fea87cf490adfa1c9f5a2b',
                        '1f48f8d48bf2b3bc00b98b97899d41cd77d32fac765eae52b1beb8d7b40d0186'),
            '1de810': ('60e808028b66ba546aecaf08783634f863a7ff92bef0ab20cc9c69c2ca67f5fb',
                        '7131dfba7053718088cb1d8e97d641ea2c8520f60b1bce5dd24d732380db604a'),
            '1ce720': ('2b89051f1a8c1206f9038041dd34fd47eba88997cbe9741a18215412787bc0ec',
                        '587e5d3ac5aaf550af128042028e096a074b3710ce3225a870dbb91765a9e9ff'),
            '121e30': ('3ec2f04b2bf42749ab4342c16422f15eecdd0a48bd598a614d47fdd710293bf7',
                        '6b775447fb0238b25fce6c7fb7a463d40fdd7714e9809a166c21695cfd1adfc6'),
            '12f620': ('1f0290fdf9fac7eaffe2406d80a7ec85c40efb596e6801db55714b02c01f82ef',
                        'ba4f2dea896d723b577afa2f4ece626a2d35fcbf3cd40f7d6138beadc6b49881'),
            '184e20': ('bd120d64a34891b9faa1c950c235a6bd6396d66a14b406d39c3b89a388f31280',
                        '3f76df81beb50ed3270e2a95d082568413209492707f2d669ee375b150df91a0'),
            'c9c30': ('b9ec4a483be4bf2285171071f62853a35f95ec82f172ac41fa850193f2ad17a4',
                       '1c71903bd07e22c2cea51f718e770f9d6054b0018b6866b9b9e29a47be586396'),
        }),
}


def prefix(state, entry):
    return f'\n    halo2::native_live_object::Update<{state}>{{{{s}}}}.{CALLS[entry]};'


def install(canonical, output):
    return bind_fixed_tu15(canonical, output, INCLUDE, PROVIDERS, prefix)
