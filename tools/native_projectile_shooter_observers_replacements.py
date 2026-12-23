"""Bind native shooter queries in Sandbox's observed projectile launch path."""

from native_frame_misc_replacements import PARTITIONED_NATIVE_OWNER_END
from native_model_marker_lookup_replacements import digest, function
from native_sandbox_dispatch_preservation import RESOLVER_PIN
from native_selected_operand_binding import require_selected_identity


SURFACE = '10eeb0'
SURFACE_INCLUDE = '#include "gameplay/weapons/native_tu15_shooter_surface_velocity.hpp"\n'
SURFACE_CANONICAL = 'c640c5425e6ed12054d1fabe11968c6af75b782f2c06bee8cc3bbe641591d7ae'
SURFACE_PREPARED = '5910182b5599a5f79224e7fb8cad50e4a9130707101058c3b88be1b82f3ab7e5'
SURFACE_BEGIN = 'static void run_10eeb0(WorldState &s) {\n'
SURFACE_ADMIT = '    if (!halo2::native_tu15_shooter_surface_velocity::admit(s)) return;\n'
SURFACE_CONTINUE = 'L10ef1e: '
SURFACE_FINISH = 'L10f078: '
NATIVE_FINISH = 'L10f078:\n    halo2::native_tu15_shooter_surface_velocity::finish(s);\n'

ROOT = 'bcf70'
ROOT_INCLUDE = '#include "gameplay/objects/native_tu15_observed_attachment_root.hpp"\n'
ROOT_CANONICAL = 'ec0dceb9a4f95388fef6306d6bcb488964f022fa3bcd81412f1fa278bad96fd1'
ROOT_PREPARED = '38a0bc087137729f304251b53a2a92a7a1559b259e31e8175ac41b74269ab760'
ROOT_BRIDGE_END = '    // END native frame misc bcf70\n'
ROOT_OBSERVED = '''    if (!halo2::native_attachment_root_detail::reference_mode()) {
        halo2::native_tu15_observed_attachment_root::find(s);
        return;
    }
'''

EYE = 'cd4a0'
EYE_INCLUDE = '#include "gameplay/units/native_tu15_observed_biped_eye.hpp"\n'
EYE_CANONICAL = 'bbf2b697b06f1da4142c2625b0a016eff8f08ec0a619f14a8475e7bdb67c2cf4'
# Sandbox routes the sealed CD5B9 call to the native LiveSupport correction.
EYE_PREPARED = '16cfbf1ea5fd638938539b327f905fb50375d46b50b7fc7404863909b8e8b582'
LIVE_EYE_CANONICAL = '05fe26759161faa58781500768ee00fe0f54a50a528215befb5161afc386b067'
# The live CD4A0 bridge passes its original E18D0 children to the frame
# owner. Keep this full-body check independent of the bridge generator.
LIVE_EYE_PREPARED = {'b901590279484e0da792678b2b6eb1a6e002c7d8b4ad06ce1f9830249cbf02e4',
                     '134f471ab603ced4330c7b78088f5f7605e41b5629f2f4c00c459ca2726f41a7'}
EYE_BRIDGE_END = '    // END native frame misc cd4a0\n'
EYE_RAYS = 's.instruction_literal(0xcd606u);'
EYE_OBSERVED = '''    if (!halo2::native_unit_camera_position_detail::reference_mode()) {
        using halo2::native_tu15_observed_biped_eye::Route;
        switch (halo2::native_tu15_observed_biped_eye::resolve(s,
            [](auto &v, std::uint32_t target, std::uint32_t site) {
                if (target == 0x30bd0u) run_30bd0(v);
                else dispatch(v,target,site,false);
            })) {
        case Route::complete: return;
        case Route::seat: goto Lcd861;
        case Route::marker: goto Lcd7e1;
        case Route::rays: goto L_native_biped_eye_rays;
        }
    }
'''
LIVE_EYE_OBSERVED = EYE_OBSERVED.replace('                if (target == 0x30bd0u) run_30bd0(v);\n'
                                        '                else dispatch(v,target,site,false);', '''                switch (target) {
                case 0xbbe00u: run_bbe00(v); return;
                case 0xe3310u: run_e3310(v); return;
                case 0x11fa50u: run_11fa50(v); return;
                case 0xe18d0u: run_e18d0(v); return;
                case 0x30bd0u: run_30bd0(v); return;
                default: throw std::logic_error("Unbound LiveSupport biped eye child");
                }''').replace('std::uint32_t site)', 'std::uint32_t)')

MUZZLE = 'ca770'
MUZZLE_INCLUDE = '#include "gameplay/weapons/native_tu15_projectile_muzzle.hpp"\n'
MUZZLE_CANONICAL = 'c305d855fadb506337c9e2ece3da7d26a01abb11ada3029962d42f1fdb3c5da0'
MUZZLE_PREPARED = 'be2e6e051309e06aecb4721cb2a73618bfdde42741b6ac07e92983ada05481ca'
NATIVE_MUZZLE = '''static void run_ca770(WorldState &s) {
    halo2::native_tu15_projectile_muzzle::resolve(s,
        [](auto &v, std::uint32_t target, std::uint32_t site) {
            switch (target) {
            case 0xcd4a0u: run_cd4a0(v); return;
            case 0x30bd0u: run_30bd0(v); return;
            case 0xbcf70u: run_bcf70(v); return;
            case 0x16d620u: run_16d620(v); return;
            default: dispatch(v,target,site,false); return;
            }
        });
''' + PARTITIONED_NATIVE_OWNER_END


def install_surface(canonical, output):
    original = function(canonical, 'run_' + SURFACE)
    prepared = function(output, 'run_' + SURFACE)
    if digest(original) != SURFACE_CANONICAL:
        raise ValueError('Canonical Sandbox TU1.5 surface velocity owner changed')
    require_selected_identity(canonical, original, {RESOLVER_PIN})
    if (output.count(SURFACE_INCLUDE) == 1 and prepared.startswith(SURFACE_BEGIN + SURFACE_ADMIT)
            and prepared.endswith(NATIVE_FINISH + PARTITIONED_NATIVE_OWNER_END)):
        return output, [SURFACE]
    if digest(prepared) != SURFACE_PREPARED or SURFACE_INCLUDE in output:
        raise ValueError('Prepared Sandbox TU1.5 surface velocity owner changed')
    surface_table = prepared[prepared.index(SURFACE_CONTINUE) + len(SURFACE_CONTINUE):prepared.index(SURFACE_FINISH)]
    bound = SURFACE_BEGIN + SURFACE_ADMIT + surface_table + NATIVE_FINISH + PARTITIONED_NATIVE_OWNER_END
    return SURFACE_INCLUDE + output.replace(prepared, bound, 1), [SURFACE]


def install_root(canonical, output):
    original = function(canonical, 'run_' + ROOT)
    prepared = function(output, 'run_' + ROOT)
    if digest(original) != ROOT_CANONICAL:
        raise ValueError('Canonical Sandbox TU1.5 attachment root changed')
    require_selected_identity(canonical, original, {RESOLVER_PIN})
    if output.count(ROOT_INCLUDE) == 1 and prepared.count(ROOT_OBSERVED) == 1:
        return output, [ROOT]
    if digest(prepared) != ROOT_PREPARED or ROOT_INCLUDE in output or prepared.count(ROOT_BRIDGE_END) != 1:
        raise ValueError('Prepared Sandbox TU1.5 attachment root changed')
    bound = prepared.replace(ROOT_BRIDGE_END, ROOT_BRIDGE_END + ROOT_OBSERVED, 1)
    return ROOT_INCLUDE + output.replace(prepared, bound, 1), [ROOT]


def install_eye(canonical, output, *, live_support=False):
    original = function(canonical, 'run_' + EYE)
    prepared = function(output, 'run_' + EYE)
    expected = LIVE_EYE_CANONICAL if live_support else EYE_CANONICAL
    permitted = LIVE_EYE_PREPARED if live_support else {EYE_PREPARED}
    native = LIVE_EYE_OBSERVED if live_support else EYE_OBSERVED
    if digest(original) != expected:
        raise ValueError('Canonical TU1.5 unit eye owner changed')
    require_selected_identity(canonical, original, {RESOLVER_PIN})
    if output.count(EYE_INCLUDE) == 1 and prepared.count(native) == 1:
        return output, [EYE]
    if (digest(prepared) not in permitted or EYE_INCLUDE in output
            or prepared.count(EYE_BRIDGE_END) != 1 or prepared.count(EYE_RAYS) != 1):
        raise ValueError('Prepared TU1.5 unit eye owner changed')
    bound = prepared.replace(EYE_BRIDGE_END, EYE_BRIDGE_END + native, 1)
    bound = bound.replace(EYE_RAYS, 'L_native_biped_eye_rays: ' + EYE_RAYS, 1)
    return EYE_INCLUDE + output.replace(prepared, bound, 1), [EYE]


def install_muzzle(canonical, output):
    original = function(canonical, 'run_' + MUZZLE)
    prepared = function(output, 'run_' + MUZZLE)
    if digest(original) != MUZZLE_CANONICAL:
        raise ValueError('Canonical Sandbox TU1.5 projectile muzzle owner changed')
    require_selected_identity(canonical, original, {RESOLVER_PIN})
    if output.count(MUZZLE_INCLUDE) == 1 and prepared == NATIVE_MUZZLE:
        return output, [MUZZLE]
    if digest(prepared) != MUZZLE_PREPARED or MUZZLE_INCLUDE in output:
        raise ValueError('Prepared Sandbox TU1.5 projectile muzzle owner changed')
    return MUZZLE_INCLUDE + output.replace(prepared, NATIVE_MUZZLE, 1), [MUZZLE]
