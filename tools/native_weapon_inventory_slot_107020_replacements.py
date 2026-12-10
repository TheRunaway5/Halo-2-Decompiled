"""Bind the rifle's private TU1.5 inventory-slot query in Sandbox dispatch."""

from native_model_marker_lookup_replacements import digest, function
from native_selected_operand_binding import require_selected_identity


ENTRY = '107020'
ORIGINAL_BODY_SHA256 = 'e4345d84c6161af05e350d7b192e16a11b877b7ffe7b35a52edac4ee12c28a03'
INCLUDE = '#include "gameplay/weapons/native_tu15_weapon_inventory_slot.hpp"\n'
RESOLVER = '0fddb23fd6f15344aa915c1c50b845847dd34460782d49467474e9e1cfed5fed'
DISPATCH = '961134517848136bf248393b533a030ae2607735d71fec8f570e0332e5ce4bc6'
CALLERS = {
    'b1f00': ('2af0a8ce664873486236c6c7db02d431870606e36139c5db41e6efc02151ba85', 'b1f4c', 'b1f51'),
    'b1f80': ('8bfa91c554d91607ff41e8c1c2e578ef48985be5d2ebccb4beafbfec9ea5530b', 'b2007', 'b200c'),
}
DECLARATION = 'static void dispatch(WorldState &s,std::uint32_t target,std::uint32_t site,bool tail){'
NATIVE = ('\n    if(target==0x107020u) {\n'
          '        halo2::native_tu15_weapon_inventory_slot::resolve(s);\n'
          '        return;\n'
          '    }\n')


def install(canonical, output):
    if digest(function(canonical, 'dispatch')) != DISPATCH:
        raise ValueError('Canonical Sandbox inventory-slot router changed')
    for entry, (pin, site, continuation) in CALLERS.items():
        original = function(canonical, 'run_' + entry)
        if digest(original) != pin or original.count(
                f'target=selected(0x107020u,s.image);s.push(0x{site}u,selected(0x{continuation}u,s.image));'
                f'dispatch(s,target,0x{site}u,false);') != 1:
            raise ValueError(f'Canonical Sandbox inventory-slot caller {entry} changed')
        require_selected_identity(canonical, original, {RESOLVER})
    if output.count(DECLARATION + NATIVE) == 1 and output.count(INCLUDE) == 1:
        return output, [ENTRY]
    if output.count(DECLARATION) != 1 or NATIVE in output or INCLUDE in output:
        raise ValueError('Prepared Sandbox inventory-slot router changed')
    return INCLUDE + output.replace(DECLARATION, DECLARATION + NATIVE, 1), [ENTRY]
