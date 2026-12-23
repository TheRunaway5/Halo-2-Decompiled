constexpr Word bsp_section=0x65000000;

// Control the individual children by their authenticated return sites.
// Child output pointers come from the live ABI so a changed call frame
// changes both the call log and the bytes consumed by the parent.
void bsp_hit_child(WorldState& s,Word entry,Word ret) {
    const Word path=policy&15,sp=s.gp[4];
    const auto answer=[&](Word target,Word cleanup,Word result) {
        if (entry!=target) throw std::runtime_error("Unexpected BSP hit child");
        child(s,entry,cleanup,result);
    };
    const auto write=[&](Word at,Word value) {
        s.memory.write(at,std::as_bytes(std::span(&value,1)));
    };
    const auto color=[&](Word at,Word phase) {
        constexpr Word values[]{
            0xbf800000,0x40000000,0x3e800000,0x80000000,0x7fc00123,0xff800000,
            0x7f800000,0x7f812345,0,0x3f800000,1,0x807fffff
        };
        for (Word i=0;i<3;++i) write(at+4*i,values[(policy+phase+i)%std::size(values)]);
    };
    switch (ret) {
    case 0xd4389: {
        const Word dest=r(s.memory,sp+4,4);
        answer(0xd42b0,4,0x5a000000u|(path!=0));
        if (path) write(dest,bsp_section);
        return;
    }
    case 0xd43ad: return answer(0x1404d0,0,path==1 || path==2);
    case 0xd448d: return answer(0x140510,0,path==7 ? ~0u : 0xecfe0023u);
    case 0xd4506: {
        const Word u=r(s.memory,sp+20,4),v=r(s.memory,sp+24,4);
        answer(0xd5130,24,0);
        write(u,0x3e800000);
        write(v,0x3f400000);
        return;
    }
    case 0xd4523:
        answer(0xd54d0,20,policy%3);
        color(s.gp[3],4);
        return;
    case 0xd4538: return answer(0xd5ae0,4,path==6 ? 0 : 0x6b001000);
    case 0xd4557:
        answer(0xd5b70,12,1);
        color(s.gp[3],8);
        return;
    case 0xd4588:
        answer(0xd5300,8,0);
        write(s.gp[3],0x3f100000);
        write(s.gp[7],0x3e200000);
        return;
    case 0xd45aa:
        answer(0xd5610,12,0xa5000000u|(path!=7));
        if (path!=7) color(s.gp[7],0);
        return;
    case 0xd45e1:
        answer(0xd5700,12,path&1);
        if (path&1) color(s.gp[6],2);
        return;
    case 0xd46aa:
    case 0xd46be: {
        // 1349E0 is caller-clean and preserves the parent's ECX. Fold the
        // three actual clamped words into a controlled packed return value.
        const Word ecx=s.gp[1],src=r(s.memory,sp+4,4);
        Word result=ret;
        for (Word i=0;i<3;++i) result=Word(mix(result,r(s.memory,src+4*i,4)));
        answer(0x1349e0,0,result);
        s.gp[1]=ecx;
        return;
    }
    default: throw std::runtime_error("Unexpected BSP hit return site");
    }
}

Word bsp_hit(Case& c,std::mt19937& rng,Word n) {
    const Word sp=n%23==17 ? (stack&~4095u)+0x88 : stack+n%16;
    const Word frame=sp-0xa0,path=n%16;
    random_abi(rng,c,sp);
    c.full_observation=true;
    c.policy=n>=128 && n%37==0 ? ~0u : n;
    auto& m=c.memory;
    for (Word i=frame-0x20;i<sp+32;i+=4) m.put(i,rng());

    // Original TU1.5 default vectors, referenced indirectly in D4491..D44E0.
    m.put(0x46a0cc,0x3f000000);
    m.put(0x46a0d0,0x3f800000);
    m.put(0x46a0dc,0xbf800000);
    m.put(0x474d10,0x44ac40);
    m.put(0x474c94,0x44ab6c);
    m.put(0x474c8c,0x44ab4c);
    constexpr Word vectors[][3]{
        {0,0,0x3f800000}, {0x3f800000,0x3ed1eb85,0x3f333333}, {0x3f800000,0x3f800000,0}
    };
    for (Word i=0;i<3;++i) {
        m.put(0x44ac40+4*i,vectors[0][i]);
        m.put(0x44ab6c+4*i,vectors[1][i]);
        m.put(0x44ab4c+4*i,vectors[2][i]);
    }

    constexpr Word hit=0x66000ffc,parts=0x67000000,instances=0x68000000;
    constexpr Word cluster_map=0x69000000,instance_map=0x69001000;
    const bool special=path==5 || path==6 || path==13 || path==14;
    m.put(hit,3);
    m.put(hit+4,path%4==3 ? ~0u : 2);
    m.put(hit+8,~0u);
    m.put(hit+0x20,5);
    m.put(hit+0x28,rng());
    m.put(hit+0x30,rng());
    m.put(hit+0x34,rng());
    m.put(bsp_section+4,parts);
    m.put(parts+5*72,path==1 || path==2 ? 4 : 1,2);
    m.put(parts+5*72+4,n&8 ? 0x8001 : 3,2);
    m.put(0x4ecc14,root);
    m.put(root+0x84,directory);
    m.put(directory+0x2c,cluster_map);
    m.put(directory+0x4c,instance_map);
    m.put(cluster_map+3*4,0x0ffe8001);
    m.put(instance_map+2*4,0x807f0003);
    m.put(0x4ecc18,row);
    m.put(row+0x144,instances);
    m.put(row+0xa8,0x6a000000);
    m.put(instances+2*0x58+0x56,special ? 0x100 : 0,2);

    Word dest=output+0xffc;
    switch ((n/16)%8) {
    case 1: dest=frame+0x60; break; // Packed stores overlap the direction.
    case 2: dest=frame+0x28; break; // First packed store changes the second input.
    case 3: dest=frame; break;      // Stores overlap saved registers.
    case 4: dest=frame+0x1c; break; // Direction Z replaces the return status.
    case 5: m.put(0x474c94,frame+0x10); break;
    case 6: m.put(0x474c8c,frame+0x14); break;
    case 7: dest=hit+0x28; break;
    }
    for (Word i=0;i<5;++i) m.put(dest+4*i,rng());
    m.put(sp+4,hit);
    m.put(sp+8,dest);
    m.put(sp+12,rng());
    m.put(sp+16,path==1 ? 0x80000000u : 0x80u);
    if (path==13) {
        m.write_clear_addr=frame+0x13;
        m.write_clear_mask=1;
    }
    if (n>=128 && n%17==9) {
        m.denied_write=frame+0x24;
        m.writes_before_denial=2;
    }
    const Word misses[]{hit,hit+0x34,root,row,bsp_section,parts,instances,cluster_map,
                        instance_map,0x46a0d0,0x474c94,0x44ab6c,dest+12,frame-0x1c};
    return misses[(n/11)%std::size(misses)];
}
