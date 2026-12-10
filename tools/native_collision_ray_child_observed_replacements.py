"""Bind the observed BSP segment setup and dynamic-object type filter."""

from native_model_marker_lookup_replacements import digest, function


INCLUDE = '#include "physics/runtime/native_tu15_observed_bsp_segment.hpp"\n'
SPHERE_INCLUDE = '#include "physics/runtime/native_tu15_observed_segment_sphere.hpp"\n'
LIFETIME_INCLUDE = '#include "physics/runtime/native_tu15_observed_instanced_lifetime.hpp"\n'
SETUP = '1e68e0'
TYPE_FILTER = '16e360'
INSTANCES = '24dc90'
SPHERE = '120fa0'
SETUP_CANONICAL = '568f064e50f39a2cbd6d0c18c8220171ee934869fc5665e2b364c174621c61c9'
FILTER_CANONICAL = '549d77c2f995b1148b0d30d2399e1f2c838089eab42cff6df69a27f4c2fb1233'
INSTANCES_CANONICAL = 'd5adcc99ff1b92b20f86ca409340e9c404174eff3c609277aa4471ee4757d1b5'
SPHERE_CANONICAL = '59747b6502f375e38a174ff998b58af9fe6939077ef7cc8f2fd0ac1f82079451'
SETUP_PREPARED = {'165437d81082406f9bb07f84d7fa107acfa1db53a3ecc9c5fc9d8e8acd50fd80',
                  'e853f06417a20a20dc04533f9e6fcb10d169d21e7126eb279db90b487d731a7a'}
FILTER_PREPARED = {'d3aa60b5d598f3b8f061eb153c6625f25812e7f1205ec4494604ad1f64bf768c',
                   '7da21721620840e690f103caecd5cb8a551f43646c1cb6e7ca0567d64a239e61'}
INSTANCES_PREPARED = {'53d12eb9c3979c9fa696de70b84d01b60657f61d6a20dd01723650f8b83533fa',
                      '5fd5a8f68a9194ae11a1c780bab5a9f31cd73b3619c712d2505e7f6d01755f18'}
SPHERE_PREPARED = {'dc44859db2ae0e2dd5742d7504872a9ed7c17951a0fc07aef07830219c177590',
                   'e3997c5cc6b71c0f86e8f1a4567a0247d4bba94c2900faf82b8f62a8d8829350'}
SETUP_BRIDGE = ('    if(halo2::native_bsp_segment_setup_detail::bridge(s,[](auto&state,std::uint32_t target,'
                'std::uint32_t site,bool tail){dispatch(state,target,site,tail);}))return;\n')
SPHERE_BRIDGE = '    if(halo2::native_segment_sphere_detail::bridge(s))return;\n'
OBSERVED_SETUP = '''    if (!halo2::native_bsp_segment_setup_detail::reference_mode() &&
        !halo2::native_collision_ray_detail::bypass()) {
        halo2::native_tu15_observed_bsp_segment::setup(s, [](auto &v) { run_1e6980(v); });
        return;
    }
'''
OBSERVED_FILTER = '''    if (!halo2::native_collision_ray_detail::reference_mode() &&
        !halo2::native_collision_ray_detail::bypass()) {
        halo2::native_tu15_observed_bsp_segment::map_object_types(s);
        return;
    }
'''
OBSERVED_INSTANCES = '''    if (!halo2::native_collision_ray_detail::reference_mode() &&
        !halo2::native_collision_ray_detail::bypass()) {
        if (halo2::native_tu15_observed_bsp_segment::has_instanced_collision_tree(s))
            halo2::native_tu15_observed_bsp_segment::query_instanced_geometry(s,
                [](auto &v) { dispatch(v, 0x2e9790u, 0x24dceeu, false); },
                [](auto &v) { run_2e9750(v); },
                [](auto &v) { run_2e96b0(v); },
                [](auto &v) { dispatch(v, 0x2e12a0u, 0x24dea1u, false); });
        return;
    }
'''
OBSERVED_SPHERE = '''#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    if (!halo2::native_segment_sphere_detail::reference() &&
        !halo2::native_collision_ray_detail::bypass()) {
        halo2::native_tu15_observed_segment_sphere::test(s);
        return;
    }
#endif
'''


def _include(output):
    return output if INCLUDE in output else INCLUDE + output


def install_setup(canonical, output):
    original = function(canonical, 'run_' + SETUP)
    prepared = function(output, 'run_' + SETUP)
    if digest(original) != SETUP_CANONICAL:
        raise ValueError('Canonical LiveSupport TU1.5 BSP segment setup changed')
    if INCLUDE in output and OBSERVED_SETUP in prepared:
        return output, [SETUP]
    if digest(prepared) not in SETUP_PREPARED or prepared.count(SETUP_BRIDGE) != 1:
        raise ValueError('Prepared LiveSupport TU1.5 BSP segment setup changed')
    bound = prepared.replace(SETUP_BRIDGE, SETUP_BRIDGE + OBSERVED_SETUP, 1)
    return _include(output.replace(prepared, bound, 1)), [SETUP]


def install_filter(canonical, output):
    original = function(canonical, 'run_' + TYPE_FILTER)
    prepared = function(output, 'run_' + TYPE_FILTER)
    if digest(original) != FILTER_CANONICAL:
        raise ValueError('Canonical LiveSupport TU1.5 dynamic-object type filter changed')
    if INCLUDE in output and OBSERVED_FILTER in prepared:
        return output, [TYPE_FILTER]
    if digest(prepared) not in FILTER_PREPARED:
        raise ValueError('Prepared LiveSupport TU1.5 dynamic-object type filter changed')
    first, tail = prepared.split('\n', 1)
    return _include(output.replace(prepared, first + '\n' + OBSERVED_FILTER + tail, 1)), [TYPE_FILTER]


def install_instances(canonical, output):
    original = function(canonical, 'run_' + INSTANCES)
    prepared = function(output, 'run_' + INSTANCES)
    if digest(original) != INSTANCES_CANONICAL:
        raise ValueError('Canonical LiveSupport TU1.5 instanced collision query changed')
    if INCLUDE in output and OBSERVED_INSTANCES in prepared:
        return output, [INSTANCES]
    if digest(prepared) not in INSTANCES_PREPARED:
        raise ValueError('Prepared LiveSupport TU1.5 instanced collision query changed')
    first, tail = prepared.split('\n', 1)
    return _include(output.replace(prepared, first + '\n' + OBSERVED_INSTANCES + tail, 1)), [INSTANCES]


def install_sphere(canonical, output):
    original = function(canonical, 'run_' + SPHERE)
    prepared = function(output, 'run_' + SPHERE)
    if digest(original) != SPHERE_CANONICAL:
        raise ValueError('Canonical LiveSupport TU1.5 segment sphere query changed')
    if SPHERE_INCLUDE in output and OBSERVED_SPHERE in prepared:
        return output, [SPHERE]
    if digest(prepared) not in SPHERE_PREPARED or prepared.count(SPHERE_BRIDGE) != 1:
        raise ValueError('Prepared LiveSupport TU1.5 segment sphere query changed')
    bound = prepared.replace(SPHERE_BRIDGE, SPHERE_BRIDGE + OBSERVED_SPHERE, 1)
    return SPHERE_INCLUDE + output.replace(prepared, bound, 1), [SPHERE]


SHAPE_CONSTRUCTOR = '2e9790'
CODE_REFERENCE = '30aa40'
SHAPE_DESTRUCTOR = '2e96b0'
CACHE_CONSTRUCTOR = '2e96a0'
CODE_RELEASE = '30aa50'
COLLECTION_RELEASE = '1f3600'
INITIALIZE_SHAPE = '''    halo2::native_tu15_observed_instanced_lifetime::initialize_shape(s,
        [](auto &v) { run_30aa40(v); });
'''
ADD_CODE_REFERENCE = '''    halo2::native_tu15_observed_instanced_lifetime::add_code_reference(s);
'''
DESTROY_SHAPE = '''    halo2::native_tu15_observed_instanced_lifetime::destroy_shape(s,
        [](auto &v) { run_30aa50(v); },
        [](auto &v) { run_1f3600(v); });
'''
INITIALIZE_CACHE = '''    halo2::native_tu15_observed_instanced_lifetime::initialize_cache(s);
'''
RELEASE_CODE = '''    halo2::native_tu15_observed_instanced_lifetime::release_code_reference(s,
        [](auto &v, auto target, auto site) { dispatch(v, target, site, false); });
'''
RELEASE_COLLECTION = '''    halo2::native_tu15_observed_instanced_lifetime::release_collection(s,
        [](auto &v) { dispatch(v, 0x283450u, 0x1f3618u, false); },
        [](auto &v, auto target, auto site) { dispatch(v, target, site, false); },
        [](auto &v) { dispatch(v, 0x2e12a0u, 0x1f3651u, false); });
'''
LIFETIME_PINS = {
    SHAPE_CONSTRUCTOR: (
        '7b7cab038505361762ae76688224f406b26774b3044a8b6c3b4b5bfc998d1094',
        '1c98b5ce2052dc961c50ee5d9c93413778c0460c1ca1bbad9a697304fc4d5f81',
        '0246f6385135258318f7ddcad79d6005bbb465cd09c423abb74f75d63f630dbd',
        INITIALIZE_SHAPE,
    ),
    CODE_REFERENCE: (
        '19b19e18f9556c2f40fbb368b0d8fa06176c13d12cf0d9d280441f20987350bf',
        '5a2585f052043587e7b5f3ba34dffea70ca43cd691bd7977fcb682e3ee9599c1',
        '5376d25dc3c23ea302347dadfc8d98de24104c6b242ed9c4e8802db68e8463b0',
        ADD_CODE_REFERENCE,
    ),
    SHAPE_DESTRUCTOR: (
        '95316280ace78899a6b9e4cad64e83e36b3feba0004895fa347351d885a04960',
        'c839a514e8d97c97d51b865482aaff415eb5845a6b3aa6c68b0eeb250041424d',
        '3033a94d24bbc39367bfb0d14432ef4584c984c3ea7b52d286846a3899a11279',
        DESTROY_SHAPE,
    ),
    CACHE_CONSTRUCTOR: (
        '437ea5300e26ecece5baf703357d5305bcb25bc5325c591c41be225e9738ccdc',
        '36adcba4fe65ab807f944fd4681b555fb0ab00a06bfea2606fac85af00d59036',
        '12f44fcf09976454dc52df7e43ec33d6b7e5b298d611003481456d5f2fc3c21a',
        INITIALIZE_CACHE,
    ),
    CODE_RELEASE: (
        '6fcc2edd161e0d9390d8fe683d4897795d1dbe753bca27b112610597f0ffc236',
        '42f81fdad0b633d20bbac4b91b960c90d80142e3df4b068535039d64cb62f237',
        '1456e62524a2e495136747ce58ad8e5543f19531c60a5d6e4b38d411c465f929',
        RELEASE_CODE,
    ),
    COLLECTION_RELEASE: (
        '93aff87b8d773e7ce7c3379663155c64fb2f81d8a4e02cbf650d6af0624d5559',
        '07b9a9b2bca013402da58270cf9eb10cd18aeb5a48e61ec4394dc69bd95a2894',
        '56aaff55a8d65550f8f5dbea231a87a0d0394a693f4b49a8cb387c0323ba0d47',
        RELEASE_COLLECTION,
    ),
}


def install_lifetime(canonical, output, entry):
    canonical_sha, prepared_sha, split_sha, implementation = LIFETIME_PINS[entry]
    original = function(canonical, 'run_' + entry)
    prepared = function(output, 'run_' + entry)
    if digest(original) != canonical_sha:
        raise ValueError('Canonical TU1.5 instanced ray lifetime owner changed: ' + entry)
    first = prepared.split('\n', 1)[0]
    bound = first + '\n' + implementation + '}'
    if LIFETIME_INCLUDE in output and prepared == bound:
        return output, [entry]
    if digest(prepared) not in (prepared_sha, split_sha):
        raise ValueError('Prepared TU1.5 instanced ray lifetime owner changed: ' + entry)
    if LIFETIME_INCLUDE not in output:
        output = LIFETIME_INCLUDE + output
    return output.replace(prepared, bound, 1), [entry]
