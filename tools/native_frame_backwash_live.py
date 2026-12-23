"""Authenticate live TU1.5 object, trail and contact callbacks before binding."""
import re

from native_frame_scene_callbacks import SITE, binding, body, digest
from native_frame_update_callbacks import BRANCH, DISPATCH, SOURCE

PINS = {
    '17eed0': ('LiveSupportFrame', 'emission_intervals',
        'ec1a51ad67386569c1ee43b3e933bd08135c4ea3e90f47080069c43ee023d3d0',
        'bdc8bcea2e7452ec4e32e24e8ba63d9d36f931372f464e62b3427582759245ca'),
    '17ea60': ('LiveSupportFrame', 'advance_trail',
        'cde5fff5948ca5ff175d1039dc4ba4909203ca851d615b00be84c3f666748939',
        '0aafd7c0a21dd2510692de10832601f143856624298eb37b361028b43be2449d'),
    '2f6fc0': ('LiveSupportFrame', 'dispatch_shape_pair',
        '6fdfafc3ad55354cc654132defa01c0af7fdf5bd02f89c46d10ea2c0da2dd739',
        '84cf2724f095f20a7f4ae2d8ff973cc08d1b3ae435e708d2ce8e946902d6310b'),
    'bfc70': ('LiveSupportFrame', 'root_transform',
        '6af47eae3cd0efd8498ed33181d0544da481ce8f77ed48ff1a706fffe1da82d0',
        '9a2b6d7e887c0db02f81aceb4b36ca7ece06ad9fd9f9df3732a0ab1a4e1eaade'),
    '17f990': ('LiveSupportFrame', 'sprite_bounds',
        '8ff3ebf495ef320af5679cbb4a1d5e56aaffd8284ca5a511abba1ec6d2e5d3de',
        'c4912688050a53a124c4f5a665c4cc4772b41744331af76444cb3697be15c286'),
    '1cdb60': ('LiveSupportFrame', 'mark_component_activity',
        'cde9d461665c26e6221a49430daf5a1d6f5e5c409c650f84934e8ec753048c73',
        '2a0ca296cc54bd71340e25118996af156f2806e2ab0ed0abfe077110a56f3cf6'),
    '10e180': ('LiveSupportFrame', 'notify_object_types',
        '451de91dc1b2f0da4934288dafa906869fe5bc53f4307f350971256f8aecfac9',
        'cccf67a682637d97e64eb9c1bf50ea520a66a0905fec6fd3e964b33d1e12ae59'),
    '315ce0': ('LiveSupportFrame', 'queue_body',
        'fb5604a1537ad70687fa0c41dfe7da47a39d34281459234a7e3b944c8e9c62b8',
        '670fdcf6a9832b92b88fe40d7924e89f139ebafe73dcb41f5b4b489ce440ea1b'),
    '316c90': ('LiveSupportFrame', 'append_body',
        '30c3ad276d21cac542f90f46bf48b810e1934b5139a0c61975bae9a8b4fee166',
        '85fbb216dd589ea9de4a2133ea025712d80f33f03105ba06f9e7b50550606c35'),
    '13bd3f': ('LiveSupportFrame', 'refresh_game_value',
        '503796b1b995d74cf65ddad4636a75a2faf6f16d62d6cddc07aeb86bc645b399',
        'a61d712003362d8a30a0759109a1a710a76b8538f23624bf8ea189d06c0becb2'),
    'c15d0': ('LiveSupportFrame', 'has_object_link',
        '1f82fe69b7a3829cfa44f82d2f94e8d019535780caf543ac285f687ac2ee36d0',
        '4b4789f3615dae7ba3ddd5610b4140d8de39b6004166f2fa4d6934efef17474d'),
    'ad1d0': ('LiveSupportFrame', 'object_type_code',
        'be16529bea31c5567ddc9ccc7c015131cddb95cac431d2e6b4ff6e1554dfdafb',
        '51c7e1c65d53580f33a3c65dca6f4962780f67850990ce81eca03da8806dc866'),
    '2f8520': ('LiveSupportFrame', 'query_convex_pair',
        'debf69622e4049254f786dd8ac3b5f623f914e60e9d73bbd8cd80961bf5f5a10',
        'd465afebadbc45b98d2b01ed5b61bdf748d55d4a0d16a21210fd22d170d4ee5f'),
    '313790': ('LiveContactFrame', 'hull_basis',
        '929233cfbc4586134b4d9b0602b4b3738cfa21228f6ac73afc265dedf268f59b',
        '3a3e18bcc0d487c4605a92f44e0b184b717e003c78790dac6b5891417449198b'),
    '2f0f10': ('LiveContactFrame', 'process_wrapper_pair',
        'a5cf48eb325bc58b5f37fbddf04a73e58c16ded8556118a415f13e7bd317fa08',
        'f24d0ca5395cf2f6f46fc12c1f97e945b66b85be311365d02bd0949eebb0e2cc'),
    '2f8410': ('LiveContactFrame', 'query_cached_pair',
        'c6b8130abbac9ee2e789376ed8000c55afce39d3d7fb80270be5ec86696ad526',
        'c292e5f230f07470faf0151c662277bb9c715a035bcf9af81bb7e237f7394fe3'),
    '30ba80': ('LiveContactFrame', 'mark_hit',
        '5203f7580acfc47e6e2ca49c69151d8ead46fe76e0f26f3acdbce388f9ee48c3',
        '4b2b8b255ec7022a0c7ec266fefe66244369317b0b1c1aaefc49e4eb4af0a9ca'),
    '2f78c0': ('LiveContactFrame', 'allocate_agent',
        'e0dcbf55547c8968ebce565ca7e7615ebfd82e21e2e2da48c38a9ea2965b4949',
        '5fc7ccc1dae6736e1a03c83e6474dc771f7fecc42cc800c45d422e54dc1771ef'),
    '2f7820': ('LiveContactFrame', 'initialize_agent',
        '4a0648ce7b5d35d8593c85d84ff2b539a8634e8f03401cff19777aac56150f83',
        'd5326faea848e606e0a16acd6bf0d0efe8a5fdf42dc4e280bf0dba4ff9acdbb6'),
    '2f0df0': ('LiveContactFrame', 'initialize_wrapper',
        'ea802021f84b5c57bce297de5dfcf44868996bfd2b89ed318ca6388cffa69ac4',
        'ddbd8240c66c97aff8ff563a06d2e00e59a9d524f9a5d5ee2bd3c87286bb3434'),
    '102560': ('LiveObjectFrame', 'attach_object',
        '0bb562372da008595ada855c7450bf81a2d8686bd09c2cf776520cf695cf408c',
        '01a3da03e4b5aa3ed95ff18fd3d59e80466e06f64e3eea6c8c6d1f401e3209ac'),
    '308540': ('LiveObjectFrame', 'shape_type_code',
        'e789724ff3b321855e7e55d41ef6af539fdfc5f5849b8fd14d01f547db289a86',
        '54d496b80e1edd58138cc1aa3b456c7c3b662560fdc1b94b9ccf80f6487dc1ff'),
    '1da0f0': ('LiveObjectFrame', 'add_contact',
        '32cb509c51d877dfdeb0f6b3bba17346a20dd694eb4fb914fbeb94791c1334aa',
        'b78d015f41c5954528a0b6304dbcf25b5e14788b1b4f4ef1c5d0f708b70e2d7b'),
    '1d9fb0': ('LiveObjectFrame', 'accepts_contact',
        '112e80ebfdd6655c8b8c8df7ad0585ad846c407e740341ce85c2d5da603d70f3',
        '8e8c7117421521ba2515a63b0502c6a1fbf5d34a3157b98617b1988c01e9eaac'),
    '1f34d0': ('LiveObjectFrame', 'body_pair_added',
        'fe9a92607b0d14c0ea09a854cdeac78db8b6232791f1a0f1127099df81203692',
        'ea30b521cc85830bf7854ad5f4b3d53b326394e9371a5c62c3c326e6d08b0a5d'),
    '8eb50': ('LiveObjectFrame', 'empty_callback',
        '43f72b7e0282fb7dd7ffbbf7836a53ebb8909814db936d913eeeb269225f37f4',
        '92dadad25126651513092576f93507e2ca7974ee2bc92eb6e9ec580ec5d557c6'),
    '130eb0': ('LiveObjectFrame', 'queue_cache_read',
        'a0b0dd27f13f9d236a597375625468b2df9b1a7fcf18e7363d18882bda9d7991',
        'c7b3dab9b4cdbf3cc020eaf1018153987addbcb200d9fab8c3751dff9c3689e4'),
    'd3c10': ('LiveObjectFrame', 'sample_lighting',
        'fb90894ce330ee334197de01ed72fdf9d1a50ee7323723123b96044ba1237c0b',
        '9fd576f38e2894add125be34953b3d33d16cddba1a4495c29eaa39e603781502'),
    '111cd0': ('LiveObjectFrame', 'animation_name',
        'e68d4f0e956cd61315e918ce0faf0f3ba16dd3ce5bbe4a88b009608033eb71ec',
        '27b03ee4850e60498e918962f737e31cbd3dd9bf99f8f7bea88f59d7ec1d735d'),
    '111e00': ('LiveObjectFrame', 'animation_phase',
        '3d499b36ecc029544baa8aa31c8ed3edcb0f540b638b302936387dd252eeac34',
        '6a966e27e4e095759842be7e001a5505658660b2181d72bab42791fa834f63b5'),
    '116ab0': ('LiveObjectFrame', 'allow_transition',
        'f87eda8036e2d73e11bae2d466903f8dc87df1d457d4c92729c1ef40b890e667',
        '07ab2428003628b783149396dc28abc851913e5a39a893164ccd745d3e2463d6'),
}

INCLUDES = ('physics/runtime/native_tu15_backwash_contacts.hpp', 'physics/runtime/native_tu15_backwash_objects.hpp')


def service_returns(current):
    """Timer and reciprocal estimate services can replace the active trace."""
    sites = SITE.findall(current)
    return tuple(right[1] for left, right in zip(sites, sites[1:])
                 if 'timestamp_counter' in left[2] or 'source_estimate(' in left[2])


def bind(original, current, name, pin):
    result = binding(original, current, name, pin)
    for pc in service_returns(current):
        instruction, = (m for m in SITE.finditer(result) if m[2] == pc)
        if not instruction[1]:
            result = result[:instruction.start()] + f'L{pc}: ' + result[instruction.start():]
        fallback = '    case 0xffffffffu: break;'
        result = result.replace(fallback, f'    case 0x{pc}u: goto L{pc};\n' + fallback, 1)
    return result


def install(canonical, prepared):
    dispatch, = re.findall(r'^static void dispatch\([^\n]+', prepared, re.M)
    branch, = re.findall(r'^std::uint32_t canonical_branch\([^\n]+', prepared, re.M)
    if (digest(canonical), digest(dispatch), digest(branch)) != (SOURCE, DISPATCH, BRANCH):
        raise ValueError('Changed TU1.5 LiveSupport source, dispatch or branch selection')
    entries = {}
    for name, pin in PINS.items():
        original, current = body(canonical, name), body(prepared, name)
        if prepared.count(f'case 0x{name}u:run_{name}(s);break;') != 1:
            raise ValueError(f'Changed TU1.5 LiveSupport root at {name}')
        prepared = prepared.replace(current, bind(original, current, name, pin), 1)
        entries[name] = 'Native TU1.5 ' + pin[1].replace('_', ' ')
    return ''.join(f'#include "{header}"\n' for header in INCLUDES) + prepared, entries
