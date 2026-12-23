"""Bind original TU1.5 World contact owners and retain their map-pack fallback."""

from native_physics_wake_replacements import bind_relocated

INCLUDE = '#include "physics/runtime/native_tu15_contact_creation_frame.hpp"\n'
FUNCTIONS = {'31f1b0': 'create', '31e8b0': 'world', '31e7d0': 'constraint', '31c2e0': 'body'}
UNITS = {'ObservedWorldState': (
    '20de37b96fc56e19b3ec67f5a2e7aedebe84b001436654380330b4704430f0f2',
    {
        '31f1b0': ('e2a1bd81dae791ab492727f3eee0eb6433d9a3067a6265d2c6ac2eec04a73eef',
                   'de3c6924c58640e5273e80e00def82abaf458a093882bce0df1e053ce4f1e29a'),
        '31e8b0': ('7e9ff7b972147937a9e48981628d5c856d21410df73b0cc41c26ce5658c55f73',
                   '3c5eabaa27e4ecdc623f3de3c6bc0a4a36d5bd665165f60934f1753a0d88f20c'),
        '31e7d0': ('78f247207684b5b64091bc9630c427c6b028afd444a49af4fa9f9b9f954af646',
                   '99142b67c1bb73d3955f72426c4cf4c3c1490b30ba5b20bc990569930189574f'),
        '31c2e0': ('b4ab16a897f164a893180fa6223291a507204237973c92354009884f0735b170',
                   'b27356e678593546f75c38d98dd098283b1af06988cdc692d64b0529b8d49272'),
    })}


def prefix(state, entry):
    name = FUNCTIONS[entry]
    guard = '\n    if(halo2::native_contact_creation::admitted(s.image))\n'
    if name == 'create':
        # The original five direct calls already select their callees. Only
        # the virtual slots have a runtime target to resolve.
        return guard + """        return halo2::native_contact_creation::create(s,
            [](ObservedWorldState &child, std::uint32_t target, std::uint32_t site, bool tail) {
                switch (site) {
                case 0x31f21bu: return run_313800(child);
                case 0x31f22du: return run_322410(child);
                case 0x31f336u: return run_31e8b0(child);
                case 0x31f34fu:
                case 0x31f368u: return run_31c2e0(child);
                default: return dispatch(child, target, site, tail);
                }
            });"""
    fn = 'notify<halo2::native_contact_creation::List::' + name + '>'
    return guard + f'        return halo2::native_contact_creation::{fn}(s, dispatch);'


def install(canonical, output):
    return bind_relocated(canonical, output, INCLUDE, UNITS, prefix)
