"""Bind the stock TU1.5 player lifetime phase before the scoreboard gate."""

from native_frame_misc_replacements import body, digest


PIN = 'ee532d8ce33b79f982d7229aece755899ed61230c1c7fe2b9c487437f53261b3'
INCLUDE = '#include "gameplay/multiplayer/native_tu15_player_lifetime.hpp"\n'
JOIN = 'L15e6bc: source_observe_player_scoreboard_gate_tu15(s.memory,s.save());'
HOOK = '''
    if (halo2::native_player_lifetime::run(s, [](auto &player, std::uint32_t target, std::uint32_t site) {
        if (site == 0x15e5d2u)
            run_b1c60(player);
        else
            dispatch(player, target, site, false);
    }))
        goto L15e6bc;
'''


def install(canonical, prepared):
    original, active = body(canonical, '15e540'), body(prepared, '15e540')
    if (not original or not active or active[1] != 'WorldState'
            or digest(original) != PIN or original[0].count(JOIN) != 1
            or canonical.count('case 0x15e540u:run_15e540(s);break;') != 1
            or canonical.count('constexpr auto image=SourcePhysicsContactImage::TitleUpdate15;') != 1
            or active[0].count(JOIN) != 1):
        raise ValueError('TU1.5 player lifetime body, export, or scoreboard continuation changed')
    if prepared.count(INCLUDE) == 1 and active[0].count(HOOK) == 1:
        return prepared
    if INCLUDE in prepared or HOOK in active[0]:
        raise ValueError('Incomplete TU1.5 player lifetime binding')
    start = active.start() + active[0].index('\n') + 1
    return INCLUDE + prepared[:start] + HOOK + prepared[start:]
