void lightmap_sample_tables(Memory& m) {
    // TU1.5 44A7CC is the default probe. The following five probes start
    // at 44A7D8 and are read in order while the result stays at status 2.
    constexpr Word probes[]{
        0,0,0xc1200000u, 0xc1200000u,0,0, 0x41200000u,0,0,
        0,0xc1200000u,0, 0,0x41200000u,0, 0,0,0xc2200000u
    };
    for (Word i=0;i<std::size(probes);++i) m.put(0x44a7cc+4*i,probes[i]);
    m.put(0x46a180,0x3a83126f);
    m.put(0x4ecc14,root);
    m.put(root+0x80,1);
    m.put(root+0x84,directory);
    m.put(directory+0x1c,0xe1230000u);
    m.put(directory+4,0x1234);
    m.put(0x4ecc18,row);
    m.put(row+8,0x1234);
}

Word lightmap_sample(Case& c, std::mt19937& rng, Word n) {
    const Word sp=n%29==17 ? (stack&~4095u)+0x60 : stack+n%16;
    random_abi(rng,c,sp);
    c.full_observation=true;
    // Trace returns AL=policy&1, and the shading child returns bits 1..2.
    // Case 14 rejects each occurrence across five successful traces.
    c.policy=n>=128 && n%37==0 ? ~0u : n==14 ? 5 : (n/8)%8;
    auto& m=c.memory;
    lightmap_sample_tables(m);
    for (Word i=sp-0x80;i<sp+32;i+=4) m.put(i,rng());
    const Word mode=n==14 ? 5 : n%8;
    Word point=output+0xffc,direction=output+0x140;
    switch (n%32) {
    case 0: m.put(0x4ecc14,0); break;
    case 1: m.put(root+0x80,0); break;
    case 2: m.put(root+0x80,0x80000000u); break;
    case 3: m.put(0x4ecc18,0); break;
    case 4: m.put(directory+0x1c,~0u); break;
    case 5: m.put(row+8,0x1235); break;
    case 6: m.write_clear_dword_addr=sp+20; break;
    case 12: point=sp-0x54; break; // The X spill becomes the point's Y.
    case 20: direction=sp-0x58; break; // The X spill becomes direction Z.
    case 28: direction=sp+20; break; // The count overwrites direction X.
    }
    constexpr Word values[]{
        0x3f800000,0xc0400000,0x41200000,0,0x80000000,1,0x807fffff,
        0x7f800000,0xff800000,0x7fc01234,0xff812345,0x7f7fffff
    };
    for (Word i=0;i<3;++i) {
        m.put(point+4*i,n<128 ? values[(n+i)%std::size(values)] : rng());
        m.put(direction+4*i,n<128 ? values[(n+5+i)%std::size(values)] : rng());
    }
    c.abi.gp[3]=point;
    m.put(sp+4,(rng()&~7u)|mode);
    m.put(sp+8,rng());
    m.put(sp+12,n%3 ? rng() : 0x80000000u);
    m.put(sp+16,output+64);
    m.put(sp+20,direction);
    if (n>=128 && n%17==7) {
        // Alter both float payloads to make the MULSS operand order visible.
        m.put(0x46a180,0x7fc12345);
        m.put(mode&1 ? 0x44a7d8 : mode&4 ? direction : 0x44a7cc,0xffc54321);
    }
    if (n>=128 && n%17==9) {
        m.denied_write=sp-0x54;
        m.writes_before_denial=1;
    }
    const Word misses[]{root,point+4,0x46a180,row,0x44a7cc,directory,0x4ecc14,sp-0x74,point,direction};
    return misses[(n/11)%std::size(misses)];
}
