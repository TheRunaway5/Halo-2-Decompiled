"""Install the complete observed BSP contact visit in both configured owners."""

import hashlib
import re


INCLUDE = '#include "physics/runtime/native_bsp_contact_visit.hpp"\n'
BRANCH_INCLUDE = '#include "physics/runtime/native_bsp_contact_branch.hpp"\n'
CALLBACK = re.compile(r'if\(s\.services\.instruction\)\{s\.services\.instruction\((0x[0-9a-f]+u)\);\}')
OWNERS = {
    "source_run_physics_live_support_tu15": (
        "tu15", "WorldState", "1e6570", "1e64d0",
        "a1f02e396af763f84b07355230f1363d14ab4d2843d4267cb48fa91927078211",
        "ca252d511e07a2d3989bd2dc3db2557a7cc9fd833e032086fbd9452b319d4b6a",
    ),
    "source_run_death_startup_bodies_1_1": (
        "map_pack", "State", "1e1cb0", "1e1c10",
        "4c675c561a2a20fac9d3dd504850138f298f3cfca5674379b1b809b23fa875b6",
        "72455278e588bad4f3b76f705b5f1257862fbd5f9faac4d65fabc9e8e79c6306",
    ),
}


def digest(text):
    return hashlib.sha256(text.encode()).hexdigest()


def occurrence(text, pattern, description):
    matches = list(re.finditer(pattern, text, re.M | re.S))
    if len(matches) != 1:
        raise ValueError(f"Expected one {description}")
    return matches[0][0]


def owner_body(text, entry, state):
    return occurrence(text,
        rf'^(?:\[\[gnu::noinline\]\] )?static void run_{entry}\({state} &s\) \{{.*?'
        r'^throw std::runtime_error\("Original (?:solver|animation) fell outside authenticated CFG"\);\n}',
        f"BSP contact visit body {entry}")


def install(canonical, prepared, *, literal):
    names = [name for name in OWNERS if f"void {name}(" in canonical]
    if len(names) != 1 or INCLUDE in prepared:
        raise ValueError("Expected one configured BSP contact visit owner")
    name = names[0]
    image, state, entry, caller, entry_pin, caller_pin = OWNERS[name]
    original = owner_body(canonical, entry, state)
    current = owner_body(prepared, entry, state)
    original_caller = owner_body(canonical, caller, state)
    current_caller = owner_body(prepared, caller, state)
    expected = CALLBACK.sub(r's.instruction_literal(\1);', original) if literal else original
    expected_caller = CALLBACK.sub(r's.instruction_literal(\1);', original_caller) if literal else original_caller
    if literal and image == "tu15":
        from specialize_native_operands import group_literal_stack_pops
        expected, _ = group_literal_stack_pops(expected)
        expected_caller, _ = group_literal_stack_pops(expected_caller)
    if digest(original) != entry_pin or len(CALLBACK.findall(original)) != 242:
        raise ValueError(f"{entry} canonical BSP contact visit body changed")
    if digest(original_caller) != caller_pin or len(CALLBACK.findall(original_caller)) != 52:
        raise ValueError(f"{entry} canonical BSP contact visit caller changed")
    if current != expected or current_caller != expected_caller or (literal and image == "map_pack"):
        mismatch = "body" if current != expected else "caller" if current_caller != expected_caller else "image"
        raise ValueError(f"{entry} prepared BSP contact visit {mismatch} changed")

    for source in (canonical, prepared):
        public = occurrence(source, rf'^void {name}\(.*?^}}', name)
        dispatch = occurrence(source, rf'^static void dispatch\({state} &s,[^\n]+\{{[^\n]+', "BSP dispatcher")
        if public.count(f"case 0x{entry}u:run_{entry}(s);break;") != 1:
            raise ValueError(f"{entry} public BSP dispatch changed")
        if public.count(f"case 0x{caller}u:run_{caller}(s);break;") != 1:
            raise ValueError(f"{caller} public BSP dispatch changed")
        if image == "tu15":
            if ("constexpr auto image=SourcePhysicsContactImage::TitleUpdate15;" not in public or
                    dispatch.count("case 0x1e6570u:run_1e6570(s);return;") != 1):
                raise ValueError(f"{entry} TU1.5 BSP dispatch changed")
        elif ("SourcePhysicsContactImage::MapPack11},animation(owners)" not in source or
              "0x11fd00u" in dispatch or "s.required(site,target,tail);" not in dispatch):
            raise ValueError(f"{entry} MapPack11 required child route changed")

    tag = "true" if literal else "false"
    invoke = ("[](auto &active, auto, auto) { run_120fa0(active); }" if image == "tu15" else
              "[](auto &active, auto target, auto site) { dispatch(active, target, site, false); }")
    opening = current[:current.index("{") + 1]
    replacement = (
        f'{opening}\n'
        f'    halo2::native_bsp_contact_visit_detail::visit<{tag},\n'
        f'        halo2::native_bsp_contact_visit_detail::{image}>(s,\n'
        f'        {invoke});\n'
        '}')
    prepared = prepared.replace(current, replacement, 1)
    opening = current_caller[:current_caller.index("{") + 1]
    branch = (f'{opening}\n'
              f'    halo2::native_bsp_contact_visit_detail::visit_projected_tree<{tag},\n'
              f'        halo2::native_bsp_contact_visit_detail::{image}>(s,\n'
              f'        [](auto &active) {{ run_{entry}(active); }});\n'
              '}')
    return BRANCH_INCLUDE + INCLUDE + prepared.replace(current_caller, branch, 1), {
        entry: dict(image=image, caller=caller, owner=name, original_body_sha256=entry_pin,
                    original_caller_sha256=caller_pin, observation_sites=242,
                    literal_callbacks=literal, reference_body_retained=False),
        caller: dict(image=image, child=entry, owner=name, original_body_sha256=caller_pin,
                     observation_sites=52, literal_callbacks=literal, reference_body_retained=False),
    }
