"""TU1.5 display resource maintenance and predicted geometry requests."""
import re

PREDICTION = '\n    SourceGeometryScheduleTu15::Prediction prediction(s.memory,s.gp[6]);'
RESUME = {
    '12f110': ('12f115', '12f11a', '12f11f', '12f124', '12f131', '12f140'),
    '1307c0': ('130838', '13084f', '13086f', '13087c'),
}


def resume_labels(text, name):
    if text.startswith('static void run_'):
        for pc in RESUME[name]:
            anchor = (rf'^(?:L{pc}: )?(?=(?:if\(s\.services\.instruction\)\{{s\.services\.instruction'
                      rf'|s\.instruction_literal|s\.instruction)\(0x{pc}u\);)')
            text, count = re.subn(anchor, f'L{pc}: ', text, flags=re.MULTILINE)
            if count != 1:
                raise ValueError(f'Lost {name} display continuation {pc}')
    return text


def _entry(name, pin, unit, children, prologue=''):
    calls = ','.join('[](auto &v){{run_' + pc + '(v);}}' for pc in children)
    return dict(pin=pin, unit=unit, direct=children, dispatched=(), prologue=prologue,
                selected_identity=name == '12f110', continuations=RESUME[name],
                include='#include "rendering/native_tu15_display_resources.hpp"\n',
                bridge=f'halo2::native_display_resources::run<0x{name}u>(s,' + calls + ')')


def owners():
    return {
        '12f110': _entry('12f110', '547fc5354ae56688c0f5443f0ece761deb64a1b13412e067ffe4df0a1df2c89d',
                         '#include "halo2/source_combat_action_tu15.hpp"',
                         ('12ef10', '12ef60', '12f0c0', '33b590', '12edf0')),
        '1307c0': _entry('1307c0', 'ce36c415465c91a6ab66ef015b64d8ec3f9c90b801d9b6b864af46a320ac43a9',
                         'void source_run_physics_live_support_tu15(',
                         ('130980', '16e6a0', '33b590'), PREDICTION),
    }
