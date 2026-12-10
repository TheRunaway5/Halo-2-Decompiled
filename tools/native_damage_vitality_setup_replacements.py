"""Install paired native vitality setup while retaining its exact continuations."""

import hashlib
import re

from native_damage_attribution_replacements import LOCATION, SELECTOR, UNIT

HEADER = 'src/gameplay/units/native_tu15_damage_vitality_setup.hpp'
LANE_HEADER = 'src/gameplay/units/native_tu15_damage_lane.hpp'
PUBLISH_HEADER = 'src/gameplay/units/native_tu15_damage_attribution_publish.hpp'
EXPANSION_HEADER = 'src/gameplay/units/native_tu15_damage_expansion.hpp'
ANCESTOR_HEADER = 'src/gameplay/units/native_tu15_damage_ancestor_amount.hpp'
SHIELD_HEADER = 'src/gameplay/units/native_tu15_damage_shield.hpp'
VITALITY_DISPATCH_HEADER = 'src/gameplay/units/native_tu15_damage_vitality_dispatch.hpp'
BODY_DISPATCH_HEADER = 'src/gameplay/units/native_tu15_damage_body_dispatch.hpp'
REPORTING_SETUP_HEADER = 'src/gameplay/units/native_tu15_damage_reporting_setup.hpp'
REPORTING_AFTERMATH_HEADER = 'src/gameplay/units/native_tu15_damage_reporting_aftermath.hpp'
REPORT_DISPATCH_HEADER = 'src/gameplay/units/native_tu15_damage_report_dispatch.hpp'
REPORT_DELIVERY_HEADER = 'src/gameplay/units/native_tu15_damage_report_delivery.hpp'
ITERATION_FINISH_HEADER = 'src/gameplay/units/native_tu15_damage_iteration_finish.hpp'
EPILOGUE_HEADER = 'src/gameplay/units/native_tu15_damage_epilogue.hpp'
INCLUDE = ('// BEGIN native damage vitality setup include\n'
           '#include "gameplay/units/native_tu15_damage_vitality_setup.hpp"\n'
           '// END native damage vitality setup include\n')
LANE_INCLUDE = ('// BEGIN native damage lane include\n'
                '#include "gameplay/units/native_tu15_damage_lane.hpp"\n'
                '// END native damage lane include\n')
PUBLISH_INCLUDE = ('// BEGIN native damage attribution publication include\n'
                   '#include "gameplay/units/native_tu15_damage_attribution_publish.hpp"\n'
                   '// END native damage attribution publication include\n')
EXPANSION_INCLUDE = ('// BEGIN native damage expansion include\n'
                     '#include "gameplay/units/native_tu15_damage_expansion.hpp"\n'
                     '// END native damage expansion include\n')
ANCESTOR_INCLUDE = ('// BEGIN native damage ancestor amount include\n'
                    '#include "gameplay/units/native_tu15_damage_ancestor_amount.hpp"\n'
                    '// END native damage ancestor amount include\n')
SHIELD_INCLUDE = ('// BEGIN native damage shield include\n'
                  '#include "gameplay/units/native_tu15_damage_shield.hpp"\n'
                  '// END native damage shield include\n')
VITALITY_DISPATCH_INCLUDE = ('// BEGIN native vitality dispatch include\n'
                             '#include "gameplay/units/native_tu15_damage_vitality_dispatch.hpp"\n'
                             '// END native vitality dispatch include\n')
BODY_DISPATCH_INCLUDE = ('// BEGIN native body dispatch include\n'
                         '#include "gameplay/units/native_tu15_damage_body_dispatch.hpp"\n'
                         '// END native body dispatch include\n')
REPORTING_SETUP_INCLUDE = ('// BEGIN native damage reporting setup include\n'
                           '#include "gameplay/units/native_tu15_damage_reporting_setup.hpp"\n'
                           '// END native damage reporting setup include\n')
REPORTING_AFTERMATH_INCLUDE = ('// BEGIN native damage reporting aftermath include\n'
                               '#include "gameplay/units/native_tu15_damage_reporting_aftermath.hpp"\n'
                               '// END native damage reporting aftermath include\n')
REPORT_DISPATCH_INCLUDE = ('// BEGIN native damage report dispatch include\n'
                           '#include "gameplay/units/native_tu15_damage_report_dispatch.hpp"\n'
                           '// END native damage report dispatch include\n')
REPORT_DELIVERY_INCLUDE = ('// BEGIN native damage report delivery include\n'
                           '#include "gameplay/units/native_tu15_damage_report_delivery.hpp"\n'
                           '// END native damage report delivery include\n')
ITERATION_FINISH_INCLUDE = ('// BEGIN native damage iteration finish include\n'
                            '#include "gameplay/units/native_tu15_damage_iteration_finish.hpp"\n'
                            '// END native damage iteration finish include\n')
EPILOGUE_INCLUDE = ('// BEGIN native damage epilogue include\n'
                    '#include "gameplay/units/native_tu15_damage_epilogue.hpp"\n'
                    '// END native damage epilogue include\n')
OPEN = 'static void run_d9180(ObservedDamageState &s) {\n'
ORIGINAL_BODY_PIN = '654d2f6a3271d4cbffab22d5a9ef13840f1698b758602e09d3e07db22c8517f0'
POLICY_START = 'Ld9229: '
BACKEDGE = 'Ld9262: '
TARGET_START = 'Ld9270: '
TARGET_END = 'Ld9321: '
LANE_CONTINUE = 'Ld94d7: '
LANE_REPORT = 'Ld9827: '
PUBLISH_CONTINUE = 'Ld9552: '
EXPANSION_CONTINUE = 'Ld95e8: '
ANCESTOR_CONTINUE = 'Ld960e: '
SHIELD_CONTINUE = 'Ld9687: '
VITALITY_DISPATCH_CONTINUE = 'Ld9731: '
BODY_DISPATCH_CONTINUE = 'Ld978d: '
REPORTING_AFTERMATH_CONTINUE = 'Ld985b: '
REPORT_DISPATCH_CONTINUE = 'if(s.services.instruction){s.services.instruction(damage_observation_pc(0xd9876u,0xda7c6u,s));}'
REPORT_DELIVERY_CONTINUE = 'if(s.services.instruction){s.services.instruction(damage_observation_pc(0xd9897u,0xda7e7u,s));}'
ITERATION_FINISH_CONTINUE = 'Ld98cc: '
EPILOGUE_CONTINUE = 'throw std::runtime_error("Original solver fell outside authenticated CFG");\n'
POLICY = '''Ld9229:
    if (!native_tu15_damage_vitality_setup::DamageVitalitySetup{s, [&](auto canonical, auto actual) {
        return damage_observation_pc(canonical, actual, s);
    }}.begin([](auto &value) { run_d7160(value); })) goto Ld98cc;
    goto Ld9270;
#if 0  // Retained source reference for the paired observation audit.
'''
TARGET = '''Ld9270:
    native_tu15_damage_vitality_setup::DamageVitalitySetup{s, [&](auto canonical, auto actual) {
        return damage_observation_pc(canonical, actual, s);
    }}.prepare_target();
#if 0  // Retained source reference for the paired observation audit.
'''
LANE = '''Ld9321:
    if (!native_tu15_damage_lane::DamageLane{s, [&](auto canonical, auto actual) {
        return damage_observation_pc(canonical, actual, s);
    }}.admits_vitality([](auto &value) { run_15e3f0(value); })) goto Ld9827;
#if 0  // Retained source reference for the paired observation audit.
'''
PUBLISH = '''Ld94d7:
    native_tu15_damage_attribution_publish::DamageAttributionPublish{s, [&](auto canonical, auto actual) {
        return damage_observation_pc(canonical, actual, s);
    }}.apply([](auto &value) { run_1e2f50(value); });
#if 0  // Retained source reference for the paired observation audit.
'''
EXPANSION = '''Ld9552:
    native_tu15_damage_expansion::DamageExpansion{s, [&](auto canonical, auto actual) {
        return damage_observation_pc(canonical, actual, s);
    }}.apply([](auto &value) { run_cd460(value); }, [](auto &value) { run_1e2f50(value); });
#if 0  // Retained source reference for the paired observation audit.
'''
ANCESTOR = '''Ld95e8:
    native_tu15_damage_ancestor_amount::DamageAncestorAmount{s, [&](auto canonical, auto actual) {
        return damage_observation_pc(canonical, actual, s);
    }, damage_mulss}.apply([](auto &value) { run_dd830(value); });
#if 0  // Retained source reference for the paired observation audit.
'''
SHIELD = '''Ld960e:
    native_tu15_damage_shield::DamageShield{s, [&](auto canonical, auto actual) {
        return damage_observation_pc(canonical, actual, s);
    }}.apply([](auto &value) { run_d8070(value); }, [](auto &value) { run_d7e00(value); });
#if 0  // Retained source reference for the paired observation audit.
'''
VITALITY_DISPATCH = '''Ld9687:
    native_tu15_damage_vitality_dispatch::DamageVitalityDispatch{s, [&](auto canonical, auto actual) {
        return damage_observation_pc(canonical, actual, s);
    }}.apply([](auto &value) { run_da710(value); }, [](auto &value) { run_dc810(value); });
#if 0  // Retained source reference for the paired observation audit.
'''
BODY_DISPATCH = '''Ld9731:
    native_tu15_damage_body_dispatch::DamageBodyDispatch{s, [&](auto canonical, auto actual) {
        return damage_observation_pc(canonical, actual, s);
    }}.apply([](auto &value) { run_d98e0(value); }, [](auto &value) { run_da2b0(value); });
#if 0  // Retained source reference for the paired observation audit.
'''
REPORTING_SETUP = '''Ld978d:
    native_tu15_damage_reporting_setup::DamageReportingSetup{s, [&](auto canonical, auto actual) {
        return damage_observation_pc(canonical, actual, s);
    }}.apply([](auto &value) { run_b8250(value); });
#if 0  // Retained source reference for the paired observation audit.
'''
REPORTING_AFTERMATH = '''Ld9827:
    native_tu15_damage_reporting_aftermath::DamageReportingAftermath{s, [&](auto canonical, auto actual) {
        return damage_observation_pc(canonical, actual, s);
    }}.apply([](auto &value) { run_dd280(value); });
#if 0  // Retained source reference for the paired observation audit.
'''
REPORT_DISPATCH = '''Ld985b:
    native_tu15_damage_report_dispatch::DamageReportDispatch{s, [&](auto canonical, auto actual) {
        return damage_observation_pc(canonical, actual, s);
    }}.apply([](auto &value) { run_daa90(value); });
#if 0  // Retained source reference for the paired observation audit.
'''
REPORT_DELIVERY = '''    native_tu15_damage_report_delivery::DamageReportDelivery{s, [&](auto canonical, auto actual) {
        return damage_observation_pc(canonical, actual, s);
    }}.apply([](auto &value) { run_dac40(value); });
#if 0  // Retained source reference for the paired observation audit.
'''
ITERATION_FINISH = '''    if (native_tu15_damage_iteration_finish::DamageIterationFinish{s, [&](auto canonical, auto actual) {
        return damage_observation_pc(canonical, actual, s);
    }}.advance([](auto &value) { run_b9430(value); })) goto Ld9262;
#if 0  // Retained source reference for the paired observation audit.
'''
EPILOGUE = '''Ld98cc:
    native_tu15_damage_epilogue::DamageEpilogue{s, [&](auto canonical, auto actual) {
        return damage_observation_pc(canonical, actual, s);
    }}.finish();
    return;
#if 0  // Retained source reference for the paired observation audit.
'''
REFERENCE_END = '#endif\n'


def owner(source):
    return re.search(r'^' + re.escape(OPEN) + r'.*?^\}', source, re.M | re.S)


def check_routing(source):
    markers = (LOCATION, SELECTOR, 'case 0xd9180u:run_d9180(s);break;',
               'case 0xd9180u:return 0xda0d0u;', 'case 0xd7160u:return 0xd80a0u;')
    if any(source.count(marker) != 1 for marker in markers):
        raise ValueError('Paired damage route or model dependency changed')


def strip(source):
    optional = ((LANE, LANE_INCLUDE), (PUBLISH, PUBLISH_INCLUDE), (EXPANSION, EXPANSION_INCLUDE),
                (ANCESTOR, ANCESTOR_INCLUDE), (SHIELD, SHIELD_INCLUDE),
                (VITALITY_DISPATCH, VITALITY_DISPATCH_INCLUDE), (BODY_DISPATCH, BODY_DISPATCH_INCLUDE),
                (REPORTING_SETUP, REPORTING_SETUP_INCLUDE), (REPORTING_AFTERMATH, REPORTING_AFTERMATH_INCLUDE),
                (REPORT_DISPATCH, REPORT_DISPATCH_INCLUDE), (REPORT_DELIVERY, REPORT_DELIVERY_INCLUDE),
                (ITERATION_FINISH, ITERATION_FINISH_INCLUDE), (EPILOGUE, EPILOGUE_INCLUDE))
    markers = (INCLUDE, POLICY, TARGET, *(marker for pair in optional for marker in pair))
    if not any(marker in source for marker in markers):
        return source
    found = owner(source)
    if not found:
        raise ValueError('Paired vitality dispatcher missing')
    hooks = (POLICY, TARGET, *(hook for hook, _ in optional if hook in found[0]))
    if (source.count(INCLUDE) != 1 or
            any(source.count(include) != int(hook in hooks) for hook, include in optional) or
            any(found[0].count(hook) != 1 for hook in hooks)):
        raise ValueError('Paired vitality setup hook changed')
    restored = found[0]
    for hook in hooks:
        start = restored.index(hook)
        end = restored.index(REFERENCE_END, start + len(hook))
        restored = restored[:start] + restored[start + len(hook):end] + restored[end + len(REFERENCE_END):]
    if hashlib.sha256(restored.encode()).hexdigest() != ORIGINAL_BODY_PIN:
        raise ValueError('Retained paired vitality setup reference changed')
    raw = source[:found.start()] + restored + source[found.end():]
    for include in (INCLUDE, *(include for _, include in optional)):
        raw = raw.replace(include, '')
    return raw


def install(source):
    check_routing(source)
    baseline = strip(source)
    if INCLUDE in source:
        return source
    found = owner(baseline)
    if not found or hashlib.sha256(found[0].encode()).hexdigest() != ORIGINAL_BODY_PIN:
        raise ValueError('Original damage dispatcher owner changed')
    original = found[0]
    start, backedge, target, end = (original.index(marker) for marker in
                                    (POLICY_START, BACKEDGE, TARGET_START, TARGET_END))
    if not start < backedge < target < end:
        raise ValueError('Original vitality setup branch order changed')
    installed = (original[:start] + POLICY + original[start:backedge] + REFERENCE_END +
                 original[backedge:target] + TARGET + original[target:end] + REFERENCE_END + original[end:])
    result = baseline[:found.start()] + installed + baseline[found.end():]
    return result.replace(LOCATION, LOCATION + INCLUDE)


def install_lane(source):
    setup = install(source)
    if LANE_INCLUDE in setup:
        return setup
    if setup.count('case 0x15e3f0u:return 0x15f7d0u;') != 1:
        raise ValueError('Paired damage counter dependency changed')
    found = owner(setup)
    original = found[0]
    start, end, report = (original.index(marker) for marker in (TARGET_END, LANE_CONTINUE, LANE_REPORT))
    if not start < end < report:
        raise ValueError('Original damage lane continuations changed')
    installed = original[:start] + LANE + original[start:end] + REFERENCE_END + original[end:]
    return (setup[:found.start()] + installed + setup[found.end():]).replace(LOCATION, LOCATION + LANE_INCLUDE)


def install_attribution_publish(source):
    setup = install_lane(source)
    if PUBLISH_INCLUDE in setup:
        return setup
    if setup.count('case 0x1e2f50u:return 0x1e7810u;') != 1:
        raise ValueError('Paired damage team-policy dependency changed')
    found = owner(setup)
    original = found[0]
    start, end = (original.index(marker) for marker in (LANE_CONTINUE, PUBLISH_CONTINUE))
    if start >= end:
        raise ValueError('Original damage attribution continuation changed')
    installed = original[:start] + PUBLISH + original[start:end] + REFERENCE_END + original[end:]
    return (setup[:found.start()] + installed + setup[found.end():]).replace(LOCATION, LOCATION + PUBLISH_INCLUDE)


def install_expansion(source):
    setup = install_attribution_publish(source)
    if EXPANSION_INCLUDE in setup:
        return setup
    if setup.count('case 0xcd460u:return 0xce4f0u;') != 1:
        raise ValueError('Paired damage-direction dependency changed')
    found = owner(setup)
    original = found[0]
    start, end = (original.index(marker) for marker in (PUBLISH_CONTINUE, EXPANSION_CONTINUE))
    if start >= end:
        raise ValueError('Original damage expansion continuation changed')
    installed = original[:start] + EXPANSION + original[start:end] + REFERENCE_END + original[end:]
    return (setup[:found.start()] + installed + setup[found.end():]).replace(LOCATION, LOCATION + EXPANSION_INCLUDE)


def install_ancestor_amount(source):
    setup = install_expansion(source)
    if ANCESTOR_INCLUDE in setup:
        return setup
    if setup.count('case 0xdd830u:return 0xde780u;') != 1:
        raise ValueError('Paired damage ancestor amount dependency changed')
    found = owner(setup)
    original = found[0]
    start, end = (original.index(marker) for marker in (EXPANSION_CONTINUE, ANCESTOR_CONTINUE))
    if start >= end:
        raise ValueError('Original ancestor amount continuation changed')
    installed = original[:start] + ANCESTOR + original[start:end] + REFERENCE_END + original[end:]
    return (setup[:found.start()] + installed + setup[found.end():]).replace(LOCATION, LOCATION + ANCESTOR_INCLUDE)


def install_shield(source):
    setup = install_ancestor_amount(source)
    if SHIELD_INCLUDE in setup:
        return setup
    if any(setup.count(edge) != 1 for edge in ('case 0xd8070u:return 0xd8fc0u;',
                                                 'case 0xd7e00u:return 0xd8d50u;')):
        raise ValueError('Paired shield or vitality provider changed')
    found = owner(setup)
    original = found[0]
    start, end = (original.index(marker) for marker in (ANCESTOR_CONTINUE, SHIELD_CONTINUE))
    if start >= end:
        raise ValueError('Original shield continuation changed')
    installed = original[:start] + SHIELD + original[start:end] + REFERENCE_END + original[end:]
    return (setup[:found.start()] + installed + setup[found.end():]).replace(LOCATION, LOCATION + SHIELD_INCLUDE)


def install_vitality_dispatch(source):
    setup = install_shield(source)
    if VITALITY_DISPATCH_INCLUDE in setup:
        return setup
    if any(setup.count(edge) != 1 for edge in ('case 0xda710u:return 0xdb660u;',
                                                 'case 0xdc810u:return 0xdd760u;')):
        raise ValueError('Paired vitality or passenger provider changed')
    found = owner(setup)
    original = found[0]
    start, end = (original.index(marker) for marker in (SHIELD_CONTINUE, VITALITY_DISPATCH_CONTINUE))
    if start >= end:
        raise ValueError('Original vitality dispatch continuation changed')
    installed = original[:start] + VITALITY_DISPATCH + original[start:end] + REFERENCE_END + original[end:]
    return (setup[:found.start()] + installed + setup[found.end():]).replace(LOCATION, LOCATION + VITALITY_DISPATCH_INCLUDE)


def install_body_dispatch(source):
    setup = install_vitality_dispatch(source)
    if BODY_DISPATCH_INCLUDE in setup:
        return setup
    if any(setup.count(edge) != 1 for edge in ('case 0xd98e0u:return 0xda830u;',
                                               'case 0xda2b0u:return 0xdb200u;')):
        raise ValueError('Paired damage region or body provider changed')
    found = owner(setup)
    original = found[0]
    start, end = (original.index(marker) for marker in (VITALITY_DISPATCH_CONTINUE, BODY_DISPATCH_CONTINUE))
    if start >= end:
        raise ValueError('Original body dispatch continuation changed')
    installed = original[:start] + BODY_DISPATCH + original[start:end] + REFERENCE_END + original[end:]
    return (setup[:found.start()] + installed + setup[found.end():]).replace(LOCATION, LOCATION + BODY_DISPATCH_INCLUDE)


def install_reporting_setup(source):
    setup = install_body_dispatch(source)
    if REPORTING_SETUP_INCLUDE in setup:
        return setup
    if setup.count('case 0xb8250u:return 0xb9390u;') != 1:
        raise ValueError('Paired damage marking provider changed')
    found = owner(setup)
    original = found[0]
    start, end = (original.index(marker) for marker in (BODY_DISPATCH_CONTINUE, LANE_REPORT))
    if start >= end:
        raise ValueError('Original reporting setup continuation changed')
    installed = original[:start] + REPORTING_SETUP + original[start:end] + REFERENCE_END + original[end:]
    return (setup[:found.start()] + installed + setup[found.end():]).replace(LOCATION, LOCATION + REPORTING_SETUP_INCLUDE)


def install_reporting_aftermath(source):
    setup = install_reporting_setup(source)
    if REPORTING_AFTERMATH_INCLUDE in setup:
        return setup
    if setup.count('case 0xdd280u:return 0xde1d0u;') != 1:
        raise ValueError('Paired damage aftermath provider changed')
    found = owner(setup)
    original = found[0]
    start, end = (original.index(marker) for marker in (LANE_REPORT, REPORTING_AFTERMATH_CONTINUE))
    if start >= end:
        raise ValueError('Original reporting aftermath continuation changed')
    installed = original[:start] + REPORTING_AFTERMATH + original[start:end] + REFERENCE_END + original[end:]
    return (setup[:found.start()] + installed + setup[found.end():]).replace(LOCATION, LOCATION + REPORTING_AFTERMATH_INCLUDE)


def install_report_dispatch(source):
    setup = install_reporting_aftermath(source)
    if REPORT_DISPATCH_INCLUDE in setup:
        return setup
    if setup.count('case 0xdaa90u:return 0xdb9e0u;') != 1:
        raise ValueError('Paired damage report construction provider changed')
    found = owner(setup)
    original = found[0]
    start, end = (original.index(marker) for marker in (REPORTING_AFTERMATH_CONTINUE, REPORT_DISPATCH_CONTINUE))
    if start >= end:
        raise ValueError('Original damage report dispatch continuation changed')
    installed = original[:start] + REPORT_DISPATCH + original[start:end] + REFERENCE_END + original[end:]
    return (setup[:found.start()] + installed + setup[found.end():]).replace(LOCATION, LOCATION + REPORT_DISPATCH_INCLUDE)


def original_report_dispatch(continuation):
    continuation = original_report_delivery(continuation)
    before, wrapper, marked = continuation.partition(REPORT_DISPATCH)
    if not wrapper:
        return continuation
    raw, tail = marked.split(REFERENCE_END, 1)
    if not raw.startswith(REPORTING_AFTERMATH_CONTINUE) or not tail.startswith(REPORT_DISPATCH_CONTINUE):
        raise ValueError('Paired damage report reference changed')
    return before + raw + tail


def install_report_delivery(source):
    setup = install_report_dispatch(source)
    if REPORT_DELIVERY_INCLUDE in setup:
        return setup
    if setup.count('case 0xdac40u:return 0xdbb90u;') != 1:
        raise ValueError('Paired damage delivery provider changed')
    found = owner(setup)
    original = found[0]
    start, end = (original.index(marker) for marker in (REPORT_DISPATCH_CONTINUE, REPORT_DELIVERY_CONTINUE))
    if start >= end:
        raise ValueError('Original damage report delivery continuation changed')
    installed = original[:start] + REPORT_DELIVERY + original[start:end] + REFERENCE_END + original[end:]
    return (setup[:found.start()] + installed + setup[found.end():]).replace(LOCATION, LOCATION + REPORT_DELIVERY_INCLUDE)


def original_report_delivery(continuation):
    continuation = original_iteration_finish(continuation)
    before, wrapper, marked = continuation.partition(REPORT_DELIVERY)
    if not wrapper:
        return continuation
    raw, tail = marked.split(REFERENCE_END, 1)
    if not raw.startswith(REPORT_DISPATCH_CONTINUE) or not tail.startswith(REPORT_DELIVERY_CONTINUE):
        raise ValueError('Paired damage delivery reference changed')
    return before + raw + tail


def install_iteration_finish(source):
    setup = install_report_delivery(source)
    if ITERATION_FINISH_INCLUDE in setup:
        return setup
    if setup.count('case 0xb9430u:return 0xba570u;') != 1:
        raise ValueError('Paired death-start provider changed')
    found = owner(setup)
    original = found[0]
    start, end = (original.index(marker) for marker in (REPORT_DELIVERY_CONTINUE, ITERATION_FINISH_CONTINUE))
    if original.count(BACKEDGE) != 1 or start >= end:
        raise ValueError('Original damage iteration continuation changed')
    installed = original[:start] + ITERATION_FINISH + original[start:end] + REFERENCE_END + original[end:]
    return (setup[:found.start()] + installed + setup[found.end():]).replace(LOCATION, LOCATION + ITERATION_FINISH_INCLUDE)


def original_iteration_finish(continuation):
    continuation = original_damage_epilogue(continuation)
    before, wrapper, marked = continuation.partition(ITERATION_FINISH)
    if not wrapper:
        return continuation
    raw, tail = marked.split(REFERENCE_END, 1)
    if not raw.startswith(REPORT_DELIVERY_CONTINUE) or not tail.startswith(ITERATION_FINISH_CONTINUE):
        raise ValueError('Paired damage iteration reference changed')
    return before + raw + tail


def install_epilogue(source):
    setup = install_iteration_finish(source)
    if EPILOGUE_INCLUDE in setup:
        return setup
    found = owner(setup)
    original = found[0]
    start = original.index(ITERATION_FINISH_CONTINUE)
    end = original.rindex(EPILOGUE_CONTINUE)
    if start >= end:
        raise ValueError('Original damage return continuation changed')
    installed = original[:start] + EPILOGUE + original[start:end] + REFERENCE_END + original[end:]
    return (setup[:found.start()] + installed + setup[found.end():]).replace(LOCATION, LOCATION + EPILOGUE_INCLUDE)


def original_damage_epilogue(continuation):
    before, wrapper, marked = continuation.partition(EPILOGUE)
    if not wrapper:
        return continuation
    raw, tail = marked.split(REFERENCE_END, 1)
    if not raw.startswith(ITERATION_FINISH_CONTINUE) or not tail.startswith(EPILOGUE_CONTINUE):
        raise ValueError('Paired damage epilogue reference changed')
    return before + raw + tail
