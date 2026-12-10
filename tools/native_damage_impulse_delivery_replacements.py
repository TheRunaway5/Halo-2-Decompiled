"""Install native impulse selection and the paired biped effect call frame."""

from dataclasses import dataclass
import hashlib

from native_damage_attribution_replacements import LOCATION

HEADER = 'src/gameplay/units/native_tu15_damage_impulse_delivery.hpp'
INCLUDE = ('// BEGIN native damage impulse delivery include\n'
           '#include "gameplay/units/native_tu15_damage_impulse_delivery.hpp"\n'
           '// END native damage impulse delivery include\n')
REFERENCE_START = '#if 0  // Retained source reference for the paired observation audit.\n'
REFERENCE_END = '#endif\n'


@dataclass(frozen=True)
class Stage:
    start: str
    end: str
    wrapper: str
    pin: str


DISPATCH = Stage(
    'if(s.services.instruction){s.services.instruction(damage_observation_pc(0xdafa1u,0xdbef1u,s));}', 'Ldb003: ',
    '''    switch (canonical_branch(native_tu15_damage_impulse_delivery::DamageImpulseDispatch{s,
        [&](auto canonical, auto actual) { return damage_observation_pc(canonical, actual, s); }, damage_mulss}.target(), s.image)) {
    case 0xdb003u: goto Ldb003;
    case 0xdb039u: goto Ldb039;
    case 0xdb048u: goto Ldb048;
    case 0xdb05du: goto Ldb05d;
    case 0xdb06eu: goto Ldb06e;
    case 0xdb07cu: goto Ldb07c;
    default: throw std::runtime_error("Required original solver dispatch target unavailable");
    }
''' + REFERENCE_START, '85d900f24ac426e4e9fcab1ec52ed131a67e5c6796a17d210eed271f7e328f39')

BIPED = Stage(
    'Ldfeee: ', 'if(s.services.instruction){s.services.instruction(damage_observation_pc(0xdff1eu,0xe0e3eu,s));}',
    '''Ldfeee:
    native_tu15_damage_impulse_delivery::DamageBipedImpulse{s, [&](auto canonical, auto actual) {
        return damage_observation_pc(canonical, actual, s);
    }}.apply([](auto &value) { run_bacc0(value); }, [](auto &value) {
        dispatch(value, selected(0xb8770u, value.image), 0xdff19u, false);
    });
''' + REFERENCE_START, '7ba569e165bf9c769d9fe45ccf3956dcda88d14f2c5e1ed5528635b853aec718')


def verify_raw(stage, raw):
    if not raw.startswith(stage.start) or hashlib.sha256(raw.encode()).hexdigest() != stage.pin:
        raise ValueError('Original paired biped impulse source changed')


def installed_wrapper(source, stage):
    literal = stage.wrapper.replace('selected(0xb8770u, value.image)',
                                    '(value.image==SourcePhysicsContactImage::MapPack11?0xb8770u:0xb98b0u)')
    wrappers = {stage.wrapper, literal}
    found = [wrapper for wrapper in wrappers if source.count(wrapper) == 1]
    if len(found) != 1:
        raise ValueError('Impulse delivery wrapper changed')
    return found[0]


def strip(source, *, check_raw=True):
    if INCLUDE not in source:
        if any(stage.wrapper in source for stage in (DISPATCH, BIPED)):
            raise ValueError('Impulse delivery owner has no include')
        return source
    if source.count(INCLUDE) != 1:
        raise ValueError('Impulse delivery include changed')
    for stage in (DISPATCH, BIPED):
        wrapper = installed_wrapper(source, stage)
        if check_raw and wrapper != stage.wrapper:
            raise ValueError('Impulse delivery wrapper changed')
        before, archived = source.split(wrapper, 1)
        raw, tail = archived.split(REFERENCE_END, 1)
        if not raw.startswith(stage.start) or not tail.startswith(stage.end):
            raise ValueError('Impulse delivery continuation changed')
        if check_raw:
            verify_raw(stage, raw)
        source = before + raw + tail
    return source.replace(INCLUDE, '')


def install(source):
    if source != strip(source):
        return source
    if source.count(LOCATION) != 1:
        raise ValueError('Impulse delivery include location changed')
    for stage in (DISPATCH, BIPED):
        if any(source.count(marker) != 1 for marker in (stage.start, stage.end)):
            raise ValueError('Impulse delivery neighbors changed')
        start, end = source.index(stage.start), source.index(stage.end)
        raw = source[start:end]
        verify_raw(stage, raw)
        source = source[:start] + stage.wrapper + raw + REFERENCE_END + source[end:]
    return source.replace(LOCATION, LOCATION + INCLUDE)
