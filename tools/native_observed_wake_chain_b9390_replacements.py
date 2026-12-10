"""Bind the complete observed SceneDevice TU1.5 object wake chain."""

from native_model_marker_lookup_replacements import digest, function
from native_selected_operand_binding import require_selected_identity


ENTRY = 'b9390'
INCLUDE = '#include "gameplay/objects/native_tu15_observed_wake_chain.hpp"\n'
CANONICAL = 'b7a8a52c4858bfee550be73d46e75262fd60113e27ecc35ec2a70b22eca805db'
PREPARED = '411a96f3dcc94380291800ee9f18c1f2d49c1479c59a1f132d26add480b6e49a'
RESOLVER = '618bc56800beb42be63e189783dd7cf9a98d7b904e56fa92de6523bf86490d7a'
BRIDGE_END = '    // END native frame misc b9390\n'
NATIVE_WAKE = '''    if (!halo2::native_wake_chain_detail::reference_mode()) {
        halo2::native_tu15_observed_wake_chain::wake(s);
        return;
    }
'''


def install(canonical, output):
    name = 'run_' + ENTRY
    original = function(canonical, name)
    prepared = function(output, name)
    if digest(original) != CANONICAL:
        raise ValueError('Canonical SceneDevice TU1.5 wake chain changed')
    require_selected_identity(canonical, original, {RESOLVER})
    if output.count(INCLUDE) == 1 and prepared.count(NATIVE_WAKE) == 1:
        return output, [ENTRY]
    if digest(prepared) != PREPARED or INCLUDE in output or prepared.count(BRIDGE_END) != 1:
        raise ValueError('Prepared SceneDevice TU1.5 wake chain changed')
    updated = prepared.replace(BRIDGE_END, BRIDGE_END + NATIVE_WAKE, 1)
    return INCLUDE + output.replace(prepared, updated, 1), [ENTRY]
