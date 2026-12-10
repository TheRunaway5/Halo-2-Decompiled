"""Bind the native World and MapPack11 allocation phases.

Retained reference statements reconstruct the pinned World provider for
offline comparison and regeneration.
"""
from hashlib import sha256
import re

INCLUDE = '#include "halo2/detail/native_world_heap_allocation.hpp"\n'
MARKER = 'namespace halo2 {\nnamespace {\nusing namespace physics_world_runtime_detail;\n'
LEGACY_MARKER = 'namespace halo2 {\nnamespace {\nusing namespace physics_contact_runtime_detail;\n'
SIGNATURE = 'static void run_2dac5e(ObservedWorldState &s) {\n'
LEGACY_SIGNATURE = '[[gnu::noinline]] static void run_2dac5e(State &s) {\n'
CLEANUP_SIGNATURE = 'static void run_2db3c6(ObservedWorldState &s) {\n'
END = 'throw std::runtime_error("Original solver fell outside authenticated CFG");\n}\n'
OBSERVATION_OFFSET = 0x3ab0
BODY_PIN = '098258c732f224c54ba4498e7b6bc47d61cb4d5c4809231bf98629207fb2d276'
CLEANUP_PIN = 'c2b579a0d017d4aaa69d7b8b988bcb29ab3029317401f8ce900357f0e4439319'
LEGACY_BODY_PIN = '4fc0c31ae4347dc2e8b99022bfa5a9a7c223321707eca54d440aaf3d3da869be'

ENTRY = '''\
2dac5e s.push(@pc@,0x180u);
2dac63 s.push(@pc@,selected(0x4181a0u,s.image));
2dac68 s.push(@pc@,selected(0x2dac6du,s.image));run_326b74(s);
2dac6d s.set(6,r(s.memory,(0x8u+s.gp[5]),4),4,0);
2dac70 s.set(3,s.reg(6,4,0),4,0);
2dac72 w(s.memory,s.observe,@pc@,(0xffffff78u+s.gp[5]),4,s.reg(3,4,0));
2dac78 w(s.memory,s.observe,@pc@,(0xffffffe6u+s.gp[5]),1,0x0u);
2dac7c s.set(1,r(s.memory,(0xcu+s.gp[5]),4),4,0);
2dac7f s.set(1,s.flags.logic((s.reg(1,4,0))|(r(s.memory,(0x18u+s.gp[6]),4)),4),4,0);
2dac82 w(s.memory,s.observe,@pc@,(0xcu+s.gp[5]),4,s.reg(1,4,0));
2dac85 s.set(0,r(s.memory,(0x10u+s.gp[5]),4),4,0);
2dac88 s.flags.logic((s.reg(0,4,0))&(s.reg(0,4,0)),4);
2dac8a if(!s.flags.zf)goto L2dac8d;
2dac8c s.set(0,s.flags.increment(s.reg(0,4,0),4,false),4,0);
L2dac8d: 2dac8d s.set(0,s.flags.plus(s.reg(0,4,0),0x1fu,4),4,0);
2dac90 s.set(0,s.flags.logic((s.reg(0,4,0))&(0xfffffff0u),4),4,0);
2dac93 w(s.memory,s.observe,@pc@,(0xffffffe0u+s.gp[5]),4,s.reg(0,4,0));
2dac96 s.set(7,s.reg(0,4,0),4,0);
2dac98 s.set(7,s.flags.right(s.reg(7,4,0),0x4u,4,false),4,0);
2dac9b w(s.memory,s.observe,@pc@,(0xffffffd8u+s.gp[5]),4,s.reg(7,4,0));
2dac9e w(s.memory,s.observe,@pc@,(0xfffffffcu+s.gp[5]),4,s.flags.logic((r(s.memory,(0xfffffffcu+s.gp[5]),4))&(0x0u),4));
2daca2 s.flags.logic((s.reg(1,1,0))&(0x1u),1);
2daca5 if(!s.flags.zf)goto L2dacb7;
2daca7 s.push(@pc@,r(s.memory,(0x580u+s.gp[6]),4));
2dacad {const auto target=r(s.memory,(selected(0x417be0u,s.image)),4);s.push(@pc@,selected(0x2dacb3u,s.image));dispatch(s,target,0x2dacadu,false);}
2dacb3 w(s.memory,s.observe,@pc@,(0xffffffe6u+s.gp[5]),1,0x1u);
L2dacb7: 2dacb7 s.flags.minus(s.reg(7,4,0),0x80u,4);
2dacbd if(!s.flags.cf)goto L2dae54;
2dacc3 s.set(0,(0x180u+s.gp[6]+s.gp[7]*8u),4,0);
2dacca w(s.memory,s.observe,@pc@,(0xffffffd4u+s.gp[5]),4,s.reg(0,4,0));
2daccd s.flags.minus(r(s.memory,(0x0u+s.gp[0]),4),s.reg(0,4,0),4);
2daccf if(s.flags.zf)goto L2dad59;
2dacd5 s.set(0,r(s.memory,(0x4u+s.gp[0]),4),4,0);
2dacd8 s.set(0,s.flags.minus(s.reg(0,4,0),0x8u,4),4,0);
2dacdb w(s.memory,s.observe,@pc@,(0xffffffccu+s.gp[5]),4,s.reg(0,4,0));
2dacde s.set(2,r(s.memory,(0x5u+s.gp[0]),1),1,0);
2dace1 w(s.memory,s.observe,@pc@,(0xffffffe7u+s.gp[5]),1,s.reg(2,1,0));
2dace4 s.set(1,r(s.memory,(0x8u+s.gp[0]),4),4,0);
2dace7 w(s.memory,s.observe,@pc@,(0xfffffee0u+s.gp[5]),4,s.reg(1,4,0));
2daced s.set(7,r(s.memory,(0xcu+s.gp[0]),4),4,0);
2dacf0 w(s.memory,s.observe,@pc@,(0xfffffec4u+s.gp[5]),4,s.reg(7,4,0));
2dacf6 w(s.memory,s.observe,@pc@,(0x0u+s.gp[7]),4,s.reg(1,4,0));
2dacf8 w(s.memory,s.observe,@pc@,(0x4u+s.gp[1]),4,s.reg(7,4,0));
2dacfb s.flags.minus(s.reg(1,4,0),s.reg(7,4,0),4);
2dacfd if(!s.flags.zf)goto L2dad35;
2dacff s.set(1,r(s.memory,(0x0u+s.gp[0]),2),4,0);
2dad02 s.set(7,s.reg(1,4,0),4,0);
2dad04 s.set(7,s.flags.right(s.reg(7,4,0),0x3u,4,false),4,0);
2dad07 w(s.memory,s.observe,@pc@,(0xffffff70u+s.gp[5]),4,s.reg(7,4,0));
2dad0d s.set(1,s.flags.logic((s.reg(1,4,0))&(0x7u),4),4,0);
2dad10 s.set(7,s.flags.logic((s.reg(7,4,0))^(s.reg(7,4,0)),4),4,0);
2dad12 s.set(7,s.flags.increment(s.reg(7,4,0),4,false),4,0);
2dad13 s.set(7,s.flags.shift(s.reg(7,4,0),s.reg(1,1,0),4),4,0);
2dad15 w(s.memory,s.observe,@pc@,(0xffffff10u+s.gp[5]),4,s.reg(7,4,0));
2dad1b s.set(1,r(s.memory,(0xffffff70u+s.gp[5]),4),4,0);
2dad21 s.set(1,(0x160u+s.gp[1]+s.gp[6]*1u),4,0);
2dad28 w(s.memory,s.observe,@pc@,(0xffffffb4u+s.gp[5]),4,s.reg(1,4,0));
2dad2b s.set(1,r(s.memory,(0x0u+s.gp[1]),1),4,0);
2dad2e s.set(1,s.flags.logic((s.reg(1,4,0))^(s.reg(7,4,0)),4),4,0);
2dad30 s.set(7,r(s.memory,(0xffffffb4u+s.gp[5]),4),4,0);
2dad33 w(s.memory,s.observe,@pc@,(0x0u+s.gp[7]),1,s.reg(1,1,0));
L2dad35: 2dad35 s.set(1,r(s.memory,(0xffffffd8u+s.gp[5]),4),4,0);
2dad38 w(s.memory,s.observe,@pc@,(0x30u+s.gp[6]),4,s.flags.minus(r(s.memory,(0x30u+s.gp[6]),4),s.reg(1,4,0),4));
2dad3b w(s.memory,s.observe,@pc@,(0xffffffc8u+s.gp[5]),4,s.reg(0,4,0));
2dad3e s.set(2,s.flags.logic((s.reg(2,4,0))&(0x10u),4),4,0);
2dad41 s.set(2,s.flags.logic((s.reg(2,1,0))|(0x1u),1),1,0);
2dad44 w(s.memory,s.observe,@pc@,(0x5u+s.gp[0]),1,s.reg(2,1,0));
2dad47 s.set(1,r(s.memory,(0xffffffe0u+s.gp[5]),4),4,0);
2dad4a s.set(1,s.flags.minus(s.reg(1,4,0),r(s.memory,(0x10u+s.gp[5]),4),4),4,0);
2dad4d w(s.memory,s.observe,@pc@,(0x6u+s.gp[0]),1,s.reg(1,1,0));
2dad50 w(s.memory,s.observe,@pc@,(0x7u+s.gp[0]),1,0x0u);
2dad54 goto L2db249;
'''

BITMAP_SELECTION = '''\
L2dad59: 2dad59 s.set(1,r(s.memory,(0xffffffd8u+s.gp[5]),4),4,0);
2dad5c s.set(2,s.reg(1,4,0),4,0);
2dad5e s.set(2,s.flags.right(s.reg(2,4,0),0x5u,4,false),4,0);
2dad61 w(s.memory,s.observe,@pc@,(0xffffff60u+s.gp[5]),4,s.reg(2,4,0));
2dad67 s.set(7,(0x160u+s.gp[6]+s.gp[2]*4u),4,0);
2dad6e w(s.memory,s.observe,@pc@,(0xffffffd0u+s.gp[5]),4,s.reg(7,4,0));
2dad71 s.set(1,s.flags.logic((s.reg(1,4,0))&(0x1fu),4),4,0);
2dad74 s.set(0,s.flags.logic((s.reg(0,4,0))^(s.reg(0,4,0)),4),4,0);
2dad76 s.set(0,s.flags.increment(s.reg(0,4,0),4,false),4,0);
2dad77 s.set(0,s.flags.shift(s.reg(0,4,0),s.reg(1,1,0),4),4,0);
2dad79 s.set(0,s.flags.increment(s.reg(0,4,0),4,true),4,0);
2dad7a s.set(0,~(s.reg(0,4,0)),4,0);
2dad7c s.set(0,s.flags.logic((s.reg(0,4,0))&(r(s.memory,(0x0u+s.gp[7]),4)),4),4,0);
2dad7e w(s.memory,s.observe,@pc@,(0xffffffc0u+s.gp[5]),4,s.reg(0,4,0));
2dad81 s.set(7,s.flags.plus(s.reg(7,4,0),0x4u,4),4,0);
2dad84 w(s.memory,s.observe,@pc@,(0xffffffd0u+s.gp[5]),4,s.reg(7,4,0));
2dad87 s.set(2,s.flags.minus(s.reg(2,4,0),0x0u,4),4,0);
2dad8a if(s.flags.zf)goto L2dad9a;
2dad8c s.set(2,s.flags.increment(s.reg(2,4,0),4,true),4,0);
2dad8d if(s.flags.zf)goto L2dadb1;
2dad8f s.set(2,s.flags.increment(s.reg(2,4,0),4,true),4,0);
2dad90 if(s.flags.zf)goto L2dadc8;
2dad92 s.set(2,s.flags.increment(s.reg(2,4,0),4,true),4,0);
2dad93 if(s.flags.zf)goto L2daddf;
2dad95 goto L2dae5d;
L2dad9a: 2dad9a s.flags.logic((s.reg(0,4,0))&(s.reg(0,4,0)),4);
2dad9c if(s.flags.zf)goto L2dada6;
2dad9e s.set(7,(0x180u+s.gp[6]),4,0);
2dada4 goto L2dade9;
L2dada6: 2dada6 s.set(0,r(s.memory,(0x0u+s.gp[7]),4),4,0);
2dada8 w(s.memory,s.observe,@pc@,(0xffffffc0u+s.gp[5]),4,s.reg(0,4,0));
2dadab s.set(7,s.flags.plus(s.reg(7,4,0),0x4u,4),4,0);
2dadae w(s.memory,s.observe,@pc@,(0xffffffd0u+s.gp[5]),4,s.reg(7,4,0));
L2dadb1: 2dadb1 s.flags.logic((s.reg(0,4,0))&(s.reg(0,4,0)),4);
2dadb3 if(s.flags.zf)goto L2dadbd;
2dadb5 s.set(7,(0x280u+s.gp[6]),4,0);
2dadbb goto L2dade9;
L2dadbd: 2dadbd s.set(0,r(s.memory,(0x0u+s.gp[7]),4),4,0);
2dadbf w(s.memory,s.observe,@pc@,(0xffffffc0u+s.gp[5]),4,s.reg(0,4,0));
2dadc2 s.set(7,s.flags.plus(s.reg(7,4,0),0x4u,4),4,0);
2dadc5 w(s.memory,s.observe,@pc@,(0xffffffd0u+s.gp[5]),4,s.reg(7,4,0));
L2dadc8: 2dadc8 s.flags.logic((s.reg(0,4,0))&(s.reg(0,4,0)),4);
2dadca if(s.flags.zf)goto L2dadd4;
2dadcc s.set(7,(0x380u+s.gp[6]),4,0);
2dadd2 goto L2dade9;
L2dadd4: 2dadd4 s.set(0,r(s.memory,(0x0u+s.gp[7]),4),4,0);
2dadd6 w(s.memory,s.observe,@pc@,(0xffffffc0u+s.gp[5]),4,s.reg(0,4,0));
2dadd9 s.set(7,s.flags.plus(s.reg(7,4,0),0x4u,4),4,0);
2daddc w(s.memory,s.observe,@pc@,(0xffffffd0u+s.gp[5]),4,s.reg(7,4,0));
L2daddf: 2daddf s.flags.logic((s.reg(0,4,0))&(s.reg(0,4,0)),4);
2dade1 if(s.flags.zf)goto L2dae5d;
2dade3 s.set(7,(0x480u+s.gp[6]),4,0);
L2dade9: 2dade9 w(s.memory,s.observe,@pc@,(0xffffffd4u+s.gp[5]),4,s.reg(7,4,0));
2dadec s.set(1,s.reg(0,4,0),4,0);
2dadee {const auto target=selected(0x2dd1d0u,s.image);s.push(@pc@,selected(0x2dadf3u,s.image));dispatch(s,target,0x2dadeeu,false);}
2dadf3 s.set(0,sign_extend(s.reg(0,1,0),1),4,0);
2dadf6 s.set(0,(0x0u+s.gp[7]+s.gp[0]*8u),4,0);
2dadf9 w(s.memory,s.observe,@pc@,(0xffffffd4u+s.gp[5]),4,s.reg(0,4,0));
2dadfc s.set(0,r(s.memory,(0x4u+s.gp[0]),4),4,0);
2dadff s.set(0,s.flags.minus(s.reg(0,4,0),0x8u,4),4,0);
2dae02 w(s.memory,s.observe,@pc@,(0xffffffccu+s.gp[5]),4,s.reg(0,4,0));
2dae05 s.set(1,r(s.memory,(0x8u+s.gp[0]),4),4,0);
2dae08 w(s.memory,s.observe,@pc@,(0xfffffed0u+s.gp[5]),4,s.reg(1,4,0));
2dae0e s.set(2,r(s.memory,(0xcu+s.gp[0]),4),4,0);
2dae11 w(s.memory,s.observe,@pc@,(0xffffff58u+s.gp[5]),4,s.reg(2,4,0));
2dae17 w(s.memory,s.observe,@pc@,(0x0u+s.gp[2]),4,s.reg(1,4,0));
2dae19 w(s.memory,s.observe,@pc@,(0x4u+s.gp[1]),4,s.reg(2,4,0));
2dae1c s.flags.minus(s.reg(1,4,0),s.reg(2,4,0),4);
2dae1e if(!s.flags.zf)goto L2daed8;
2dae24 s.set(1,r(s.memory,(0x0u+s.gp[0]),2),4,0);
2dae27 s.set(2,s.reg(1,4,0),4,0);
2dae29 s.set(2,s.flags.right(s.reg(2,4,0),0x3u,4,false),4,0);
2dae2c w(s.memory,s.observe,@pc@,(0xffffff08u+s.gp[5]),4,s.reg(2,4,0));
2dae32 s.set(1,s.flags.logic((s.reg(1,4,0))&(0x7u),4),4,0);
2dae35 s.set(7,s.flags.logic((s.reg(7,4,0))^(s.reg(7,4,0)),4),4,0);
2dae37 s.set(7,s.flags.increment(s.reg(7,4,0),4,false),4,0);
2dae38 s.set(7,s.flags.shift(s.reg(7,4,0),s.reg(1,1,0),4),4,0);
2dae3a w(s.memory,s.observe,@pc@,(0xffffff50u+s.gp[5]),4,s.reg(7,4,0));
2dae40 s.set(6,(0x160u+s.gp[2]+s.gp[6]*1u),4,0);
2dae47 s.set(1,s.flags.logic((s.reg(1,4,0))^(s.reg(1,4,0)),4),4,0);
2dae49 s.set(1,r(s.memory,(0x0u+s.gp[6]),1),1,0);
2dae4b s.set(1,s.flags.logic((s.reg(1,4,0))^(s.reg(7,4,0)),4),4,0);
2dae4d w(s.memory,s.observe,@pc@,(0x0u+s.gp[6]),1,s.reg(1,1,0));
2dae4f goto L2daed8;
'''

THRESHOLD = '''\
L2dae54: 2dae54 s.flags.minus(s.reg(7,4,0),r(s.memory,(0x1cu+s.gp[6]),4),4);
2dae57 if(!s.flags.cf&&!s.flags.zf)goto L2db298;
'''

SORTED_SELECTION = '''\
L2dae5d: 2dae5d s.set(2,(0x180u+s.gp[6]),4,0);
2dae63 w(s.memory,s.observe,@pc@,(0xffffffd4u+s.gp[5]),4,s.reg(2,4,0));
2dae66 s.set(0,r(s.memory,(0x4u+s.gp[2]),4),4,0);
2dae69 w(s.memory,s.observe,@pc@,(0xffffffbcu+s.gp[5]),4,s.reg(0,4,0));
2dae6c s.flags.minus(s.reg(2,4,0),s.reg(0,4,0),4);
2dae6e if(s.flags.zf)goto L2daead;
2dae70 s.set(0,s.flags.plus(s.reg(0,4,0),0xfffffff8u,4),4,0);
2dae73 w(s.memory,s.observe,@pc@,(0xffffffccu+s.gp[5]),4,s.reg(0,4,0));
2dae76 s.set(0,r(s.memory,(0x0u+s.gp[0]),2),4,0);
2dae79 s.flags.minus(s.reg(0,4,0),r(s.memory,(0xffffffd8u+s.gp[5]),4),4);
2dae7c if(s.flags.cf)goto L2daead;
2dae7e s.set(1,r(s.memory,(0x0u+s.gp[2]),4),4,0);
L2dae80: 2dae80 w(s.memory,s.observe,@pc@,(0xffffffbcu+s.gp[5]),4,s.reg(1,4,0));
2dae83 s.flags.minus(s.reg(2,4,0),s.reg(1,4,0),4);
2dae85 if(s.flags.zf)goto L2daead;
2dae87 s.set(0,(0xfffffff8u+s.gp[1]),4,0);
2dae8a w(s.memory,s.observe,@pc@,(0xffffffccu+s.gp[5]),4,s.reg(0,4,0));
2dae8d s.set(6,r(s.memory,(0x0u+s.gp[0]),2),4,0);
2dae90 s.flags.minus(s.reg(6,4,0),r(s.memory,(0xffffffd8u+s.gp[5]),4),4);
2dae93 if(s.flags.cf)goto L2daea9;
2dae95 s.set(1,r(s.memory,(0x8u+s.gp[0]),4),4,0);
2dae98 w(s.memory,s.observe,@pc@,(0xffffff6cu+s.gp[5]),4,s.reg(1,4,0));
2dae9e s.set(2,r(s.memory,(0xcu+s.gp[0]),4),4,0);
2daea1 w(s.memory,s.observe,@pc@,(0xffffff48u+s.gp[5]),4,s.reg(2,4,0));
2daea7 goto L2daed3;
L2daea9: 2daea9 s.set(1,r(s.memory,(0x0u+s.gp[1]),4),4,0);
2daeab goto L2dae80;
L2daead: 2daead s.push(@pc@,r(s.memory,(0xffffffe0u+s.gp[5]),4));
2daeb0 s.push(@pc@,s.reg(3,4,0));
2daeb1 {const auto target=selected(0x2da409u,s.image);s.push(@pc@,selected(0x2daeb6u,s.image));dispatch(s,target,0x2daeb1u,false);}
2daeb6 w(s.memory,s.observe,@pc@,(0xffffffccu+s.gp[5]),4,s.reg(0,4,0));
2daeb9 s.flags.logic((s.reg(0,4,0))&(s.reg(0,4,0)),4);
2daebb if(s.flags.zf)goto L2db28c;
2daec1 s.set(1,r(s.memory,(0x8u+s.gp[0]),4),4,0);
2daec4 w(s.memory,s.observe,@pc@,(0xffffff00u+s.gp[5]),4,s.reg(1,4,0));
2daeca s.set(2,r(s.memory,(0xcu+s.gp[0]),4),4,0);
2daecd w(s.memory,s.observe,@pc@,(0xffffff40u+s.gp[5]),4,s.reg(2,4,0));
L2daed3: 2daed3 w(s.memory,s.observe,@pc@,(0x0u+s.gp[2]),4,s.reg(1,4,0));
2daed5 w(s.memory,s.observe,@pc@,(0x4u+s.gp[1]),4,s.reg(2,4,0));
'''

SPLIT = '''\
L2daed8: 2daed8 s.set(1,r(s.memory,(0x5u+s.gp[0]),1),1,0);
2daedb w(s.memory,s.observe,@pc@,(0xffffffe7u+s.gp[5]),1,s.reg(1,1,0));
2daede s.set(1,r(s.memory,(0x0u+s.gp[0]),2),4,0);
2daee1 w(s.memory,s.observe,@pc@,(0x30u+s.gp[3]),4,s.flags.minus(r(s.memory,(0x30u+s.gp[3]),4),s.reg(1,4,0),4));
2daee4 w(s.memory,s.observe,@pc@,(0xffffffc8u+s.gp[5]),4,s.reg(0,4,0));
2daee7 w(s.memory,s.observe,@pc@,(0x5u+s.gp[0]),1,0x1u);
2daeeb s.set(2,r(s.memory,(0x0u+s.gp[0]),2),4,0);
2daeee s.set(1,r(s.memory,(0xffffffd8u+s.gp[5]),4),4,0);
2daef1 s.set(2,s.flags.minus(s.reg(2,4,0),s.reg(1,4,0),4),4,0);
2daef3 w(s.memory,s.observe,@pc@,(0xffffff98u+s.gp[5]),4,s.reg(2,4,0));
2daef6 w(s.memory,s.observe,@pc@,(0x0u+s.gp[0]),2,s.reg(1,2,0));
2daef9 s.set(1,r(s.memory,(0xffffffe0u+s.gp[5]),4),4,0);
2daefc s.set(1,s.flags.minus(s.reg(1,4,0),r(s.memory,(0x10u+s.gp[5]),4),4),4,0);
2daeff w(s.memory,s.observe,@pc@,(0x6u+s.gp[0]),1,s.reg(1,1,0));
2daf02 w(s.memory,s.observe,@pc@,(0x7u+s.gp[0]),1,0x0u);
2daf06 s.flags.logic((s.reg(2,4,0))&(s.reg(2,4,0)),4);
2daf08 if(s.flags.zf)goto L2db237;
2daf0e s.flags.minus(s.reg(2,4,0),0x1u,4);
2daf11 if(!s.flags.zf)goto L2daf2c;
2daf13 s.set(1,s.flags.logic((s.reg(1,4,0))^(s.reg(1,4,0)),4),4,0);
2daf15 s.set(1,r(s.memory,(0x0u+s.gp[0]),2),2,0);
2daf18 s.set(1,s.flags.increment(s.reg(1,4,0),4,false),4,0);
2daf19 w(s.memory,s.observe,@pc@,(0x0u+s.gp[0]),2,s.reg(1,2,0));
2daf1c s.set(1,s.flags.logic((s.reg(1,4,0))^(s.reg(1,4,0)),4),4,0);
2daf1e s.set(1,r(s.memory,(0x6u+s.gp[0]),1),1,0);
2daf21 s.set(1,s.flags.plus(s.reg(1,4,0),0x10u,4),4,0);
2daf24 w(s.memory,s.observe,@pc@,(0x6u+s.gp[0]),1,s.reg(1,1,0));
2daf27 goto L2db237;
L2daf2c: 2daf2c s.set(6,r(s.memory,(0xffffffd8u+s.gp[5]),4),4,0);
2daf2f s.set(6,s.flags.shift(s.reg(6,4,0),0x4u,4),4,0);
2daf32 s.set(6,s.flags.plus(s.reg(6,4,0),s.reg(0,4,0),4),4,0);
2daf34 w(s.memory,s.observe,@pc@,(0xfffffec0u+s.gp[5]),4,s.reg(6,4,0));
2daf3a s.set(1,r(s.memory,(0xffffffe7u+s.gp[5]),1),1,0);
2daf3d w(s.memory,s.observe,@pc@,(0x5u+s.gp[6]),1,s.reg(1,1,0));
2daf40 s.set(7,r(s.memory,(0xffffffd8u+s.gp[5]),2),2,0);
2daf44 w(s.memory,s.observe,@pc@,(0x2u+s.gp[6]),2,s.reg(7,2,0));
2daf48 s.set(0,r(s.memory,(0x4u+s.gp[0]),1),1,0);
2daf4b w(s.memory,s.observe,@pc@,(0x4u+s.gp[6]),1,s.reg(0,1,0));
2daf4e w(s.memory,s.observe,@pc@,(0x0u+s.gp[6]),2,s.reg(2,2,0));
2daf51 s.flags.logic((s.reg(1,1,0))&(0x10u),1);
2daf54 if(s.flags.zf)goto L2db015;
2daf5a s.set(0,s.flags.logic((s.reg(0,4,0))^(s.reg(0,4,0)),4),4,0);
2daf5c s.set(0,r(s.memory,(0x5u+s.gp[6]),1),1,0);
2daf5f s.set(0,s.flags.logic((s.reg(0,4,0))&(0x10u),4),4,0);
2daf62 w(s.memory,s.observe,@pc@,(0x5u+s.gp[6]),1,s.reg(0,1,0));
2daf65 s.flags.minus(s.reg(2,2,0),0x80u,2);
2daf6a if(!s.flags.cf)goto L2dafca;
2daf6c s.set(0,s.reg(2,2,0),4,0);
2daf6f s.set(7,(0x180u+s.gp[3]+s.gp[0]*8u),4,0);
2daf76 w(s.memory,s.observe,@pc@,(0xffffff38u+s.gp[5]),4,s.reg(7,4,0));
2daf7c s.flags.minus(r(s.memory,(0x0u+s.gp[7]),4),s.reg(7,4,0),4);
2daf7e if(!s.flags.zf)goto L2dafb6;
2daf80 s.set(1,r(s.memory,(0x0u+s.gp[6]),2),4,0);
2daf83 s.set(0,s.reg(1,4,0),4,0);
2daf85 s.set(0,s.flags.right(s.reg(0,4,0),0x3u,4,false),4,0);
2daf88 w(s.memory,s.observe,@pc@,(0xffffff7cu+s.gp[5]),4,s.reg(0,4,0));
2daf8e s.set(1,s.flags.logic((s.reg(1,4,0))&(0x7u),4),4,0);
2daf91 s.set(0,s.flags.logic((s.reg(0,4,0))^(s.reg(0,4,0)),4),4,0);
2daf93 s.set(0,s.flags.increment(s.reg(0,4,0),4,false),4,0);
2daf94 s.set(0,s.flags.shift(s.reg(0,4,0),s.reg(1,1,0),4),4,0);
2daf96 w(s.memory,s.observe,@pc@,(0xfffffef8u+s.gp[5]),4,s.reg(0,4,0));
2daf9c s.set(1,r(s.memory,(0xffffff7cu+s.gp[5]),4),4,0);
2dafa2 s.set(1,(0x160u+s.gp[1]+s.gp[3]*1u),4,0);
2dafa9 w(s.memory,s.observe,@pc@,(0xffffff9cu+s.gp[5]),4,s.reg(1,4,0));
2dafac s.set(1,r(s.memory,(0x0u+s.gp[1]),1),4,0);
2dafaf s.set(1,s.flags.logic((s.reg(1,4,0))|(s.reg(0,4,0)),4),4,0);
2dafb1 s.set(0,r(s.memory,(0xffffff9cu+s.gp[5]),4),4,0);
2dafb4 w(s.memory,s.observe,@pc@,(0x0u+s.gp[0]),1,s.reg(1,1,0));
L2dafb6: 2dafb6 w(s.memory,s.observe,@pc@,(0xffffff30u+s.gp[5]),4,s.reg(7,4,0));
2dafbc s.set(1,r(s.memory,(0x4u+s.gp[7]),4),4,0);
2dafbf w(s.memory,s.observe,@pc@,(0xfffffed8u+s.gp[5]),4,s.reg(1,4,0));
2dafc5 goto L2db1c7;
L2dafca: 2dafca s.set(1,(0x180u+s.gp[3]),4,0);
2dafd0 w(s.memory,s.observe,@pc@,(0xffffff28u+s.gp[5]),4,s.reg(1,4,0));
2dafd6 s.set(0,r(s.memory,(0x0u+s.gp[1]),4),4,0);
L2dafd8: 2dafd8 w(s.memory,s.observe,@pc@,(0xffffff84u+s.gp[5]),4,s.reg(0,4,0));
2dafdb s.flags.minus(s.reg(1,4,0),s.reg(0,4,0),4);
2dafdd if(s.flags.zf)goto L2daff1;
2dafdf s.set(7,(0xfffffff8u+s.gp[0]),4,0);
2dafe2 w(s.memory,s.observe,@pc@,(0xfffffef0u+s.gp[5]),4,s.reg(7,4,0));
2dafe8 s.flags.minus(s.reg(2,2,0),r(s.memory,(0x0u+s.gp[7]),2),2);
2dafeb if(s.flags.cf||s.flags.zf)goto L2daff1;
2dafed s.set(0,r(s.memory,(0x0u+s.gp[0]),4),4,0);
2dafef goto L2dafd8;
L2daff1: 2daff1 w(s.memory,s.observe,@pc@,(0xffffff20u+s.gp[5]),4,s.reg(0,4,0));
2daff7 s.set(7,r(s.memory,(0x4u+s.gp[0]),4),4,0);
2daffa w(s.memory,s.observe,@pc@,(0xfffffec8u+s.gp[5]),4,s.reg(7,4,0));
L2db000: 2db000 s.set(1,(0x8u+s.gp[6]),4,0);
2db003 w(s.memory,s.observe,@pc@,(0x0u+s.gp[1]),4,s.reg(0,4,0));
2db005 w(s.memory,s.observe,@pc@,(0xcu+s.gp[6]),4,s.reg(7,4,0));
2db008 w(s.memory,s.observe,@pc@,(0x0u+s.gp[7]),4,s.reg(1,4,0));
2db00a w(s.memory,s.observe,@pc@,(0x4u+s.gp[0]),4,s.reg(1,4,0));
L2db00d: 2db00d w(s.memory,s.observe,@pc@,(0x30u+s.gp[3]),4,s.flags.plus(r(s.memory,(0x30u+s.gp[3]),4),s.reg(2,4,0),4));
2db010 goto L2db21c;
L2db015: 2db015 s.set(0,s.reg(2,4,0),4,0);
2db017 s.set(0,s.flags.shift(s.reg(0,4,0),0x4u,4),4,0);
2db01a s.set(0,s.flags.plus(s.reg(0,4,0),s.reg(6,4,0),4),4,0);
2db01c w(s.memory,s.observe,@pc@,(0xffffff18u+s.gp[5]),4,s.reg(0,4,0));
2db022 s.set(1,r(s.memory,(0x5u+s.gp[0]),1),1,0);
2db025 s.flags.logic((s.reg(1,1,0))&(0x1u),1);
2db028 if(s.flags.zf)goto L2db0dd;
2db02e w(s.memory,s.observe,@pc@,(0x2u+s.gp[0]),2,s.reg(2,2,0));
2db032 s.set(0,s.flags.logic((s.reg(0,4,0))^(s.reg(0,4,0)),4),4,0);
2db034 s.set(0,r(s.memory,(0x5u+s.gp[6]),1),1,0);
2db037 s.set(0,s.flags.logic((s.reg(0,4,0))&(0x10u),4),4,0);
2db03a w(s.memory,s.observe,@pc@,(0x5u+s.gp[6]),1,s.reg(0,1,0));
2db03d s.flags.minus(s.reg(2,2,0),0x80u,2);
2db042 if(!s.flags.cf)goto L2db0a2;
2db044 s.set(0,s.reg(2,2,0),4,0);
2db047 s.set(7,(0x180u+s.gp[3]+s.gp[0]*8u),4,0);
2db04e w(s.memory,s.observe,@pc@,(0xfffffee8u+s.gp[5]),4,s.reg(7,4,0));
2db054 s.flags.minus(r(s.memory,(0x0u+s.gp[7]),4),s.reg(7,4,0),4);
2db056 if(!s.flags.zf)goto L2db08e;
2db058 s.set(1,r(s.memory,(0x0u+s.gp[6]),2),4,0);
2db05b s.set(0,s.reg(1,4,0),4,0);
2db05d s.set(0,s.flags.right(s.reg(0,4,0),0x3u,4,false),4,0);
2db060 w(s.memory,s.observe,@pc@,(0xffffff94u+s.gp[5]),4,s.reg(0,4,0));
2db063 s.set(1,s.flags.logic((s.reg(1,4,0))&(0x7u),4),4,0);
2db066 s.set(0,s.flags.logic((s.reg(0,4,0))^(s.reg(0,4,0)),4),4,0);
2db068 s.set(0,s.flags.increment(s.reg(0,4,0),4,false),4,0);
2db069 s.set(0,s.flags.shift(s.reg(0,4,0),s.reg(1,1,0),4),4,0);
2db06b w(s.memory,s.observe,@pc@,(0xffffff68u+s.gp[5]),4,s.reg(0,4,0));
2db071 s.set(1,r(s.memory,(0xffffff94u+s.gp[5]),4),4,0);
2db074 s.set(1,(0x160u+s.gp[1]+s.gp[3]*1u),4,0);
2db07b w(s.memory,s.observe,@pc@,(0xffffff74u+s.gp[5]),4,s.reg(1,4,0));
2db081 s.set(1,r(s.memory,(0x0u+s.gp[1]),1),4,0);
2db084 s.set(1,s.flags.logic((s.reg(1,4,0))|(s.reg(0,4,0)),4),4,0);
2db086 s.set(0,r(s.memory,(0xffffff74u+s.gp[5]),4),4,0);
2db08c w(s.memory,s.observe,@pc@,(0x0u+s.gp[0]),1,s.reg(1,1,0));
L2db08e: 2db08e w(s.memory,s.observe,@pc@,(0xffffff64u+s.gp[5]),4,s.reg(7,4,0));
2db094 s.set(1,r(s.memory,(0x4u+s.gp[7]),4),4,0);
2db097 w(s.memory,s.observe,@pc@,(0xffffff5cu+s.gp[5]),4,s.reg(1,4,0));
2db09d goto L2db1c7;
L2db0a2: 2db0a2 s.set(1,(0x180u+s.gp[3]),4,0);
2db0a8 w(s.memory,s.observe,@pc@,(0xffffff54u+s.gp[5]),4,s.reg(1,4,0));
2db0ae s.set(0,r(s.memory,(0x0u+s.gp[1]),4),4,0);
L2db0b0: 2db0b0 w(s.memory,s.observe,@pc@,(0xffffff8cu+s.gp[5]),4,s.reg(0,4,0));
2db0b3 s.flags.minus(s.reg(1,4,0),s.reg(0,4,0),4);
2db0b5 if(s.flags.zf)goto L2db0c9;
2db0b7 s.set(7,(0xfffffff8u+s.gp[0]),4,0);
2db0ba w(s.memory,s.observe,@pc@,(0xffffff4cu+s.gp[5]),4,s.reg(7,4,0));
2db0c0 s.flags.minus(s.reg(2,2,0),r(s.memory,(0x0u+s.gp[7]),2),2);
2db0c3 if(s.flags.cf||s.flags.zf)goto L2db0c9;
2db0c5 s.set(0,r(s.memory,(0x0u+s.gp[0]),4),4,0);
2db0c7 goto L2db0b0;
L2db0c9: 2db0c9 w(s.memory,s.observe,@pc@,(0xffffff44u+s.gp[5]),4,s.reg(0,4,0));
2db0cf s.set(7,r(s.memory,(0x4u+s.gp[0]),4),4,0);
2db0d2 w(s.memory,s.observe,@pc@,(0xffffff3cu+s.gp[5]),4,s.reg(7,4,0));
2db0d8 goto L2db000;
L2db0dd: 2db0dd w(s.memory,s.observe,@pc@,(0x5u+s.gp[6]),1,s.reg(1,1,0));
2db0e0 s.set(1,r(s.memory,(0x8u+s.gp[0]),4),4,0);
2db0e3 w(s.memory,s.observe,@pc@,(0xffffff34u+s.gp[5]),4,s.reg(1,4,0));
2db0e9 s.set(7,r(s.memory,(0xcu+s.gp[0]),4),4,0);
2db0ec w(s.memory,s.observe,@pc@,(0xffffff2cu+s.gp[5]),4,s.reg(7,4,0));
2db0f2 w(s.memory,s.observe,@pc@,(0x0u+s.gp[7]),4,s.reg(1,4,0));
2db0f4 w(s.memory,s.observe,@pc@,(0x4u+s.gp[1]),4,s.reg(7,4,0));
2db0f7 s.flags.minus(s.reg(1,4,0),s.reg(7,4,0),4);
2db0f9 if(!s.flags.zf)goto L2db135;
2db0fb s.set(1,r(s.memory,(0x0u+s.gp[0]),2),2,0);
2db0fe s.flags.minus(s.reg(1,2,0),0x80u,2);
2db103 if(!s.flags.cf)goto L2db135;
2db105 s.set(1,s.reg(1,2,0),4,0);
2db108 s.set(7,s.reg(1,4,0),4,0);
2db10a s.set(7,s.flags.right(s.reg(7,4,0),0x3u,4,false),4,0);
2db10d w(s.memory,s.observe,@pc@,(0xffffffb0u+s.gp[5]),4,s.reg(7,4,0));
2db110 s.set(1,s.flags.logic((s.reg(1,4,0))&(0x7u),4),4,0);
2db113 s.set(7,s.flags.logic((s.reg(7,4,0))^(s.reg(7,4,0)),4),4,0);
2db115 s.set(7,s.flags.increment(s.reg(7,4,0),4,false),4,0);
2db116 s.set(7,s.flags.shift(s.reg(7,4,0),s.reg(1,1,0),4),4,0);
2db118 w(s.memory,s.observe,@pc@,(0xffffff24u+s.gp[5]),4,s.reg(7,4,0));
2db11e s.set(1,r(s.memory,(0xffffffb0u+s.gp[5]),4),4,0);
2db121 s.set(1,(0x160u+s.gp[1]+s.gp[3]*1u),4,0);
2db128 w(s.memory,s.observe,@pc@,(0xffffffa0u+s.gp[5]),4,s.reg(1,4,0));
2db12b s.set(1,r(s.memory,(0x0u+s.gp[1]),1),4,0);
2db12e s.set(1,s.flags.logic((s.reg(1,4,0))^(s.reg(7,4,0)),4),4,0);
2db130 s.set(7,r(s.memory,(0xffffffa0u+s.gp[5]),4),4,0);
2db133 w(s.memory,s.observe,@pc@,(0x0u+s.gp[7]),1,s.reg(1,1,0));
L2db135: 2db135 s.set(1,r(s.memory,(0x0u+s.gp[0]),2),4,0);
2db138 w(s.memory,s.observe,@pc@,(0x30u+s.gp[3]),4,s.flags.minus(r(s.memory,(0x30u+s.gp[3]),4),s.reg(1,4,0),4));
2db13b s.set(0,r(s.memory,(0x0u+s.gp[0]),2),4,0);
2db13e s.set(2,s.flags.plus(s.reg(2,4,0),s.reg(0,4,0),4),4,0);
2db140 w(s.memory,s.observe,@pc@,(0xffffff98u+s.gp[5]),4,s.reg(2,4,0));
2db143 s.flags.minus(s.reg(2,4,0),0xff00u,4);
2db149 if(!s.flags.cf&&!s.flags.zf)goto L2db214;
2db14f w(s.memory,s.observe,@pc@,(0x0u+s.gp[6]),2,s.reg(2,2,0));
2db152 s.flags.logic((r(s.memory,(0x5u+s.gp[6]),1))&(0x10u),1);
2db156 if(!s.flags.zf)goto L2db162;
2db158 s.set(0,s.reg(2,4,0),4,0);
2db15a s.set(0,s.flags.shift(s.reg(0,4,0),0x4u,4),4,0);
2db15d w(s.memory,s.observe,@pc@,(0x2u+s.gp[0]+s.gp[6]*1u),2,s.reg(2,2,0));
L2db162: 2db162 s.set(0,s.flags.logic((s.reg(0,4,0))^(s.reg(0,4,0)),4),4,0);
2db164 s.set(0,r(s.memory,(0x5u+s.gp[6]),1),1,0);
2db167 s.set(0,s.flags.logic((s.reg(0,4,0))&(0x10u),4),4,0);
2db16a w(s.memory,s.observe,@pc@,(0x5u+s.gp[6]),1,s.reg(0,1,0));
2db16d s.flags.minus(s.reg(2,2,0),0x80u,2);
2db172 if(!s.flags.cf)goto L2db1d9;
2db174 s.set(0,s.reg(2,2,0),4,0);
2db177 s.set(7,(0x180u+s.gp[3]+s.gp[0]*8u),4,0);
2db17e w(s.memory,s.observe,@pc@,(0xffffff1cu+s.gp[5]),4,s.reg(7,4,0));
2db184 s.flags.minus(r(s.memory,(0x0u+s.gp[7]),4),s.reg(7,4,0),4);
2db186 if(!s.flags.zf)goto L2db1b8;
2db188 s.set(1,r(s.memory,(0x0u+s.gp[6]),2),4,0);
2db18b s.set(0,s.reg(1,4,0),4,0);
2db18d s.set(0,s.flags.right(s.reg(0,4,0),0x3u,4,false),4,0);
2db190 w(s.memory,s.observe,@pc@,(0xffffff90u+s.gp[5]),4,s.reg(0,4,0));
2db193 s.set(1,s.flags.logic((s.reg(1,4,0))&(0x7u),4),4,0);
2db196 s.set(0,s.flags.logic((s.reg(0,4,0))^(s.reg(0,4,0)),4),4,0);
2db198 s.set(0,s.flags.increment(s.reg(0,4,0),4,false),4,0);
2db199 s.set(0,s.flags.shift(s.reg(0,4,0),s.reg(1,1,0),4),4,0);
2db19b w(s.memory,s.observe,@pc@,(0xffffff14u+s.gp[5]),4,s.reg(0,4,0));
2db1a1 s.set(1,r(s.memory,(0xffffff90u+s.gp[5]),4),4,0);
2db1a4 s.set(1,(0x160u+s.gp[1]+s.gp[3]*1u),4,0);
2db1ab w(s.memory,s.observe,@pc@,(0xffffff88u+s.gp[5]),4,s.reg(1,4,0));
2db1ae s.set(1,r(s.memory,(0x0u+s.gp[1]),1),4,0);
2db1b1 s.set(1,s.flags.logic((s.reg(1,4,0))|(s.reg(0,4,0)),4),4,0);
2db1b3 s.set(0,r(s.memory,(0xffffff88u+s.gp[5]),4),4,0);
2db1b6 w(s.memory,s.observe,@pc@,(0x0u+s.gp[0]),1,s.reg(1,1,0));
L2db1b8: 2db1b8 w(s.memory,s.observe,@pc@,(0xffffff0cu+s.gp[5]),4,s.reg(7,4,0));
2db1be s.set(1,r(s.memory,(0x4u+s.gp[7]),4),4,0);
2db1c1 w(s.memory,s.observe,@pc@,(0xffffff04u+s.gp[5]),4,s.reg(1,4,0));
L2db1c7: 2db1c7 s.set(0,(0x8u+s.gp[6]),4,0);
2db1ca w(s.memory,s.observe,@pc@,(0x0u+s.gp[0]),4,s.reg(7,4,0));
2db1cc w(s.memory,s.observe,@pc@,(0xcu+s.gp[6]),4,s.reg(1,4,0));
2db1cf w(s.memory,s.observe,@pc@,(0x0u+s.gp[1]),4,s.reg(0,4,0));
2db1d1 w(s.memory,s.observe,@pc@,(0x4u+s.gp[7]),4,s.reg(0,4,0));
2db1d4 goto L2db00d;
L2db1d9: 2db1d9 s.set(1,(0x180u+s.gp[3]),4,0);
2db1df w(s.memory,s.observe,@pc@,(0xfffffefcu+s.gp[5]),4,s.reg(1,4,0));
2db1e5 s.set(0,r(s.memory,(0x0u+s.gp[1]),4),4,0);
L2db1e7: 2db1e7 w(s.memory,s.observe,@pc@,(0xffffff80u+s.gp[5]),4,s.reg(0,4,0));
2db1ea s.flags.minus(s.reg(1,4,0),s.reg(0,4,0),4);
2db1ec if(s.flags.zf)goto L2db200;
2db1ee s.set(7,(0xfffffff8u+s.gp[0]),4,0);
2db1f1 w(s.memory,s.observe,@pc@,(0xfffffef4u+s.gp[5]),4,s.reg(7,4,0));
2db1f7 s.flags.minus(s.reg(2,2,0),r(s.memory,(0x0u+s.gp[7]),2),2);
2db1fa if(s.flags.cf||s.flags.zf)goto L2db200;
2db1fc s.set(0,r(s.memory,(0x0u+s.gp[0]),4),4,0);
2db1fe goto L2db1e7;
L2db200: 2db200 w(s.memory,s.observe,@pc@,(0xfffffeecu+s.gp[5]),4,s.reg(0,4,0));
2db206 s.set(7,r(s.memory,(0x4u+s.gp[0]),4),4,0);
2db209 w(s.memory,s.observe,@pc@,(0xfffffee4u+s.gp[5]),4,s.reg(7,4,0));
2db20f goto L2db000;
L2db214: 2db214 s.push(@pc@,s.reg(2,4,0));
2db215 s.push(@pc@,s.reg(6,4,0));
2db216 s.push(@pc@,s.reg(3,4,0));
2db217 {const auto target=selected(0x2d9d19u,s.image);s.push(@pc@,selected(0x2db21cu,s.image));dispatch(s,target,0x2db217u,false);}
L2db21c: 2db21c w(s.memory,s.observe,@pc@,(0xffffffe7u+s.gp[5]),1,0x0u);
2db220 s.flags.logic((r(s.memory,(0x5u+s.gp[6]),1))&(0x10u),1);
2db224 if(s.flags.zf)goto L2db237;
2db226 s.set(0,r(s.memory,(0x4u+s.gp[6]),1),4,0);
2db22a s.set(0,r(s.memory,(0x60u+s.gp[3]+s.gp[0]*4u),4),4,0);
2db22e w(s.memory,s.observe,@pc@,(0xfffffedcu+s.gp[5]),4,s.reg(0,4,0));
2db234 w(s.memory,s.observe,@pc@,(0x40u+s.gp[0]),4,s.reg(6,4,0));
L2db237: 2db237 s.flags.logic((r(s.memory,(0xffffffe7u+s.gp[5]),1))&(0x10u),1);
2db23b if(s.flags.zf)goto L2db249;
2db23d s.set(0,r(s.memory,(0xffffffc8u+s.gp[5]),4),4,0);
2db240 s.set(1,r(s.memory,(0x5u+s.gp[0]),1),1,0);
2db243 s.set(1,s.flags.logic((s.reg(1,1,0))|(0x10u),1),1,0);
2db246 w(s.memory,s.observe,@pc@,(0x5u+s.gp[0]),1,s.reg(1,1,0));
'''

COMPLETION = '''\
L2db249: 2db249 s.set(6,r(s.memory,(0xffffffc8u+s.gp[5]),4),4,0);
2db24c s.set(6,s.flags.plus(s.reg(6,4,0),0x10u,4),4,0);
2db24f w(s.memory,s.observe,@pc@,(0xffffffc4u+s.gp[5]),4,s.reg(6,4,0));
2db252 s.flags.minus(r(s.memory,(0xffffffe6u+s.gp[5]),1),0x0u,1);
2db256 if(s.flags.zf)goto L2db268;
2db258 s.push(@pc@,r(s.memory,(0x580u+s.gp[3]),4));
2db25e {const auto target=r(s.memory,(selected(0x417bdcu,s.image)),4);s.push(@pc@,selected(0x2db264u,s.image));dispatch(s,target,0x2db25eu,false);}
2db264 w(s.memory,s.observe,@pc@,(0xffffffe6u+s.gp[5]),1,0x0u);
L2db268: 2db268 s.flags.logic((r(s.memory,(0xcu+s.gp[5]),1))&(0x8u),1);
2db26c if(s.flags.zf)goto L2db380;
2db272 s.set(1,r(s.memory,(0x10u+s.gp[5]),4),4,0);
2db275 s.set(0,s.flags.logic((s.reg(0,4,0))^(s.reg(0,4,0)),4),4,0);
2db277 s.set(7,s.reg(6,4,0),4,0);
2db279 s.set(2,s.reg(1,4,0),4,0);
2db27b s.set(1,s.flags.right(s.reg(1,4,0),0x2u,4,false),4,0);
2db27e while(s.gp[1]){w(s.memory,s.observe,@pc@,s.gp[7],4,s.gp[0]);const auto delta=(s.other_flags&1024u)?4294967292u:4u;s.gp[7]+=delta;--s.gp[1];if(s.services.instruction)s.services.instruction(@pc@);}
2db280 s.set(1,s.reg(2,4,0),4,0);
2db282 s.set(1,s.flags.logic((s.reg(1,4,0))&(0x3u),4),4,0);
2db285 while(s.gp[1]){w(s.memory,s.observe,@pc@,s.gp[7],1,s.gp[0]);const auto delta=(s.other_flags&1024u)?4294967295u:1u;s.gp[7]+=delta;--s.gp[1];if(s.services.instruction)s.services.instruction(@pc@);}
2db287 goto L2db380;
L2db28c: 2db28c w(s.memory,s.observe,@pc@,(0xffffffb8u+s.gp[5]),4,0xc0000017u);
2db293 goto L2db33d;
L2db298: 2db298 s.flags.logic((r(s.memory,(0x14u+s.gp[6]),1))&(0x2u),1);
2db29c if(s.flags.zf)goto L2db336;
2db2a2 w(s.memory,s.observe,@pc@,(0xffffffdcu+s.gp[5]),4,s.flags.logic((r(s.memory,(0xffffffdcu+s.gp[5]),4))&(0x0u),4));
2db2a6 w(s.memory,s.observe,@pc@,(0xffffffe0u+s.gp[5]),4,s.flags.plus(r(s.memory,(0xffffffe0u+s.gp[5]),4),0x20u,4));
2db2aa s.push(@pc@,0x4u);
2db2ac s.set(0,r(s.memory,(0xcu+s.gp[5]),4),4,0);
2db2af s.set(0,s.flags.shift(s.reg(0,4,0),0x14u,4),4,0);
2db2b2 s.set(0,~(s.reg(0,4,0)),4,0);
2db2b4 s.set(0,s.flags.logic((s.reg(0,4,0))&(0x800000u),4),4,0);
2db2b9 s.set(0,s.flags.logic((s.reg(0,4,0))|(0x1000u),4),4,0);
2db2be s.push(@pc@,s.reg(0,4,0));
2db2bf s.set(0,(0xffffffe0u+s.gp[5]),4,0);
2db2c2 s.push(@pc@,s.reg(0,4,0));
2db2c3 s.push(@pc@,0x0u);
2db2c5 s.set(0,(0xffffffdcu+s.gp[5]),4,0);
2db2c8 s.push(@pc@,s.reg(0,4,0));
2db2c9 {const auto target=r(s.memory,(selected(0x417c34u,s.image)),4);s.push(@pc@,selected(0x2db2cfu,s.image));dispatch(s,target,0x2db2c9u,false);}
2db2cf w(s.memory,s.observe,@pc@,(0xffffffb8u+s.gp[5]),4,s.reg(0,4,0));
2db2d2 s.flags.logic((s.reg(0,4,0))&(s.reg(0,4,0)),4);
2db2d4 if(s.flags.sf!=s.flags.of)goto L2db33d;
2db2d6 s.push(@pc@,0xcu);
2db2d8 s.set(1,s.pop(),4,0);
2db2d9 s.set(0,s.flags.logic((s.reg(0,4,0))^(s.reg(0,4,0)),4),4,0);
2db2db s.set(7,r(s.memory,(0xffffffdcu+s.gp[5]),4),4,0);
2db2de while(s.gp[1]){w(s.memory,s.observe,@pc@,s.gp[7],4,s.gp[0]);const auto delta=(s.other_flags&1024u)?4294967292u:4u;s.gp[7]+=delta;--s.gp[1];if(s.services.instruction)s.services.instruction(@pc@);}
2db2e0 s.set(0,r(s.memory,(0xffffffe0u+s.gp[5]),4),4,0);
2db2e3 s.set(0,s.flags.minus(s.reg(0,4,0),r(s.memory,(0x10u+s.gp[5]),4),4),4,0);
2db2e6 s.set(1,r(s.memory,(0xffffffdcu+s.gp[5]),4),4,0);
2db2e9 w(s.memory,s.observe,@pc@,(0x20u+s.gp[1]),2,s.reg(0,2,0));
2db2ed s.set(0,r(s.memory,(0xffffffdcu+s.gp[5]),4),4,0);
2db2f0 w(s.memory,s.observe,@pc@,(0x25u+s.gp[0]),1,0xbu);
2db2f4 s.set(0,r(s.memory,(0xffffffe0u+s.gp[5]),4),4,0);
2db2f7 s.set(1,r(s.memory,(0xffffffdcu+s.gp[5]),4),4,0);
2db2fa w(s.memory,s.observe,@pc@,(0x18u+s.gp[1]),4,s.reg(0,4,0));
2db2fd s.set(0,r(s.memory,(0xffffffdcu+s.gp[5]),4),4,0);
2db300 s.set(1,r(s.memory,(0xffffffe0u+s.gp[5]),4),4,0);
2db303 w(s.memory,s.observe,@pc@,(0x1cu+s.gp[0]),4,s.reg(1,4,0));
2db306 s.set(6,s.flags.plus(s.reg(6,4,0),0x58u,4),4,0);
2db309 w(s.memory,s.observe,@pc@,(0xfffffed4u+s.gp[5]),4,s.reg(6,4,0));
2db30f s.set(0,r(s.memory,(0x4u+s.gp[6]),4),4,0);
2db312 w(s.memory,s.observe,@pc@,(0xfffffeccu+s.gp[5]),4,s.reg(0,4,0));
2db318 s.set(1,r(s.memory,(0xffffffdcu+s.gp[5]),4),4,0);
2db31b w(s.memory,s.observe,@pc@,(0x0u+s.gp[1]),4,s.reg(6,4,0));
2db31d s.set(1,r(s.memory,(0xffffffdcu+s.gp[5]),4),4,0);
2db320 w(s.memory,s.observe,@pc@,(0x4u+s.gp[1]),4,s.reg(0,4,0));
2db323 s.set(1,r(s.memory,(0xffffffdcu+s.gp[5]),4),4,0);
2db326 w(s.memory,s.observe,@pc@,(0x0u+s.gp[0]),4,s.reg(1,4,0));
2db328 s.set(0,r(s.memory,(0xffffffdcu+s.gp[5]),4),4,0);
2db32b w(s.memory,s.observe,@pc@,(0x4u+s.gp[6]),4,s.reg(0,4,0));
2db32e s.set(6,r(s.memory,(0xffffffdcu+s.gp[5]),4),4,0);
2db331 s.set(6,s.flags.plus(s.reg(6,4,0),0x30u,4),4,0);
2db334 goto L2db37d;
L2db336: 2db336 w(s.memory,s.observe,@pc@,(0xffffffb8u+s.gp[5]),4,0xc0000023u);
L2db33d: 2db33d s.flags.logic((r(s.memory,(0xcu+s.gp[5]),1))&(0x4u),1);
2db341 if(s.flags.zf)goto L2db37b;
2db343 w(s.memory,s.observe,@pc@,(0xfffffe70u+s.gp[5]),4,0xc0000017u);
2db34d w(s.memory,s.observe,@pc@,(0xfffffe78u+s.gp[5]),4,s.flags.logic((r(s.memory,(0xfffffe78u+s.gp[5]),4))&(0x0u),4));
2db354 w(s.memory,s.observe,@pc@,(0xfffffe80u+s.gp[5]),4,0x1u);
2db35e w(s.memory,s.observe,@pc@,(0xfffffe74u+s.gp[5]),4,s.flags.logic((r(s.memory,(0xfffffe74u+s.gp[5]),4))&(0x0u),4));
2db365 s.set(0,r(s.memory,(0xffffffe0u+s.gp[5]),4),4,0);
2db368 w(s.memory,s.observe,@pc@,(0xfffffe84u+s.gp[5]),4,s.reg(0,4,0));
2db36e s.set(0,(0xfffffe70u+s.gp[5]),4,0);
2db374 s.push(@pc@,s.reg(0,4,0));
2db375 {const auto target=r(s.memory,(selected(0x417bf8u,s.image)),4);s.push(@pc@,selected(0x2db37bu,s.image));dispatch(s,target,0x2db375u,false);}
L2db37b: 2db37b s.set(6,s.flags.logic((s.reg(6,4,0))^(s.reg(6,4,0)),4),4,0);
L2db37d: 2db37d w(s.memory,s.observe,@pc@,(0xffffffc4u+s.gp[5]),4,s.reg(6,4,0));
L2db380: 2db380 w(s.memory,s.observe,@pc@,(0xfffffffcu+s.gp[5]),4,s.flags.logic((r(s.memory,(0xfffffffcu+s.gp[5]),4))|(0xffffffffu),4));
2db384 s.push(@pc@,selected(0x2db389u,s.image));run_2db3c6(s);
2db389 s.flags.logic((s.reg(6,4,0))&(s.reg(6,4,0)),4);
2db38b if(s.flags.zf)goto L2db3b3;
2db38d w(s.memory,s.observe,@pc@,(0xffffffa4u+s.gp[5]),4,s.reg(6,4,0));
2db390 s.set(0,r(s.memory,(0x10u+s.gp[5]),4),4,0);
2db393 w(s.memory,s.observe,@pc@,(0xffffffa8u+s.gp[5]),4,s.reg(0,4,0));
2db396 w(s.memory,s.observe,@pc@,(0xffffffacu+s.gp[5]),4,s.flags.logic((r(s.memory,(0xffffffacu+s.gp[5]),4))&(0x0u),4));
2db39a s.set(0,r(s.memory,(0x20u+s.fs_base),4),4,0);
2db3a0 s.set(0,r(s.memory,(0x250u+s.gp[0]),4),4,0);
2db3a6 s.flags.logic((s.reg(0,4,0))&(s.reg(0,4,0)),4);
2db3a8 if(s.flags.zf)goto L2db3b3;
2db3aa s.set(1,(0xffffffa4u+s.gp[5]),4,0);
2db3ad s.push(@pc@,s.reg(1,4,0));
2db3ae s.push(@pc@,0xau);
2db3b0 {const auto target=r(s.memory,(0x14u+s.gp[0]),4);s.push(@pc@,selected(0x2db3b3u,s.image));dispatch(s,target,0x2db3b0u,false);}
L2db3b3: 2db3b3 s.set(0,s.reg(6,4,0),4,0);
2db3b5 s.push(@pc@,selected(0x2db3bau,s.image));run_326baf(s);
2db3ba s.pop();s.gp[4]+=12u;return;
'''

CLEANUP = '''\
2db3c6 s.flags.minus(r(s.memory,(0xffffffe6u+s.gp[5]),1),0x0u,1);
2db3ca if(s.flags.zf)goto L2db3d8;
2db3cc s.push(@pc@,r(s.memory,(0x580u+s.gp[3]),4));
2db3d2 {const auto target=r(s.memory,(selected(0x417bdcu,s.image)),4);s.push(@pc@,selected(0x2db3d8u,s.image));dispatch(s,target,0x2db3d2u,false);}
L2db3d8: 2db3d8 s.pop();s.gp[4]+=0u;return;
'''


NATIVE_WORLD = SIGNATURE + """    const auto resolve = [&](auto operand) { return selected(operand, s.image); };
    const auto call_owner = [](auto &state, auto target, auto site) { dispatch(state, target, site, false); };
    if (s.selected_observation_pcs && s.image == SourcePhysicsContactImage::TitleUpdate15)
        halo2::native_world_heap_allocation::allocate<0x3ab0u>(s, resolve, call_owner);
    else
        halo2::native_world_heap_allocation::allocate<0>(s, resolve, call_owner);
}
"""
NATIVE_LEGACY = LEGACY_SIGNATURE + """    const auto call_owner = [](auto &state, auto target, auto site) { dispatch(state, target, site, false); };
    halo2::native_world_heap_allocation::allocate<0>(s, std::identity{}, call_owner);
}
"""
NATIVE_CLEANUP = CLEANUP_SIGNATURE + """    const auto resolve = [&](auto operand) { return selected(operand, s.image); };
    const auto call_owner = [](auto &state, auto target, auto site) { dispatch(state, target, site, false); };
    if (s.selected_observation_pcs && s.image == SourcePhysicsContactImage::TitleUpdate15)
        halo2::native_world_heap_allocation::leave_allocation_lock<0x3ab0u>(s, resolve, call_owner);
    else
        halo2::native_world_heap_allocation::leave_allocation_lock<0>(s, resolve, call_owner);
}
"""


def expand_reference(records):
    result = []
    for line in records.splitlines():
        label, site, statement = re.fullmatch(r'(L[0-9a-f]+: )?([0-9a-f]+) (.*)', line).groups()
        pc = f'world_observation_pc(0x{site}u,0x{int(site, 16) + OBSERVATION_OFFSET:x}u,s)'
        result.append(f'{label or ""}if(s.services.instruction){{s.services.instruction({pc});}} '
                      + statement.replace('@pc@', pc) + '\n')
    return ''.join(result)


def exact_body(source, signature):
    matches = re.findall(re.escape(signature) + r'.*?^\}\n', source, re.M | re.S)
    if len(matches) != 1:
        raise ValueError(f'Missing or ambiguous World allocation body {signature.strip()}')
    return matches[0]


def authenticate(body, pin):
    if sha256(body.encode()).hexdigest() != pin:
        raise ValueError(f'World allocation reference body changed at {pin}')


def install_legacy_heap_allocation(source):
    if source.count(LEGACY_MARKER) != 1 or INCLUDE in source:
        raise ValueError('Unexpected MapPack11 allocation include boundary')
    old = exact_body(source, LEGACY_SIGNATURE)
    authenticate(old, LEGACY_BODY_PIN)
    return source.replace(old, NATIVE_LEGACY, 1).replace(LEGACY_MARKER, INCLUDE + LEGACY_MARKER, 1)


def install_world_heap_allocation(source):
    if source.count(MARKER) != 1 or INCLUDE in source:
        raise ValueError('Unexpected World allocation include boundary')
    old = exact_body(source, SIGNATURE)
    cleanup = exact_body(source, CLEANUP_SIGNATURE)
    authenticate(old, BODY_PIN)
    authenticate(cleanup, CLEANUP_PIN)
    source = source.replace(old, NATIVE_WORLD, 1)
    source = source.replace(cleanup, NATIVE_CLEANUP, 1)
    return source.replace(MARKER, INCLUDE + MARKER, 1)


def remove_world_heap_allocation(source):
    if INCLUDE not in source:
        if NATIVE_WORLD in source or NATIVE_CLEANUP in source:
            raise ValueError('Incomplete native World allocation binding')
        return source
    if any(source.count(piece) != 1 for piece in (INCLUDE, NATIVE_WORLD, NATIVE_CLEANUP)):
        raise ValueError('Ambiguous native World allocation binding')
    reference = (SIGNATURE + expand_reference(ENTRY) + expand_reference(BITMAP_SELECTION)
                 + expand_reference(THRESHOLD) + expand_reference(SORTED_SELECTION)
                 + expand_reference(SPLIT) + expand_reference(COMPLETION) + END)
    cleanup = CLEANUP_SIGNATURE + expand_reference(CLEANUP) + END
    authenticate(reference, BODY_PIN)
    authenticate(cleanup, CLEANUP_PIN)
    return source.replace(NATIVE_WORLD, reference, 1).replace(NATIVE_CLEANUP, cleanup, 1).replace(INCLUDE, '', 1)
