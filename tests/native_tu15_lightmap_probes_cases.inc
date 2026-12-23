Word lightmap_probes(Case& c,std::mt19937& rng,Word n) {
    const Word sp=n%19==17 ? (stack&~4095u)+0x78 : stack+n%16;
    random_abi(rng,c,sp);
    c.full_observation=true;
    auto& m=c.memory;
    for (Word i=sp-0x90;i<sp+40;i+=4) m.put(i,rng());
    // AL masks for the primary trace, secondary trace, object lookup,
    // object hit and surface hit are 1, 2, 4, 8 and 16 respectively.
    // Case 14 takes the secondary trace on each of the three attempts.
    constexpr Word policies[]{0,0,0,0,0,0,0,17,1,13,5,1,1,19,3,5};
    const Word path=n%16;
    c.policy=n>=128 && n%37==0 ? ~0u : policies[path];
    c.abi.gp[0]=(rng()&~255u)|((n/8)%2 ? 0x80 : 0);

    m.put(0x46a444,0x3ca3d70a);
    m.put(0x4ecc14,path==0 ? 0 : root);
    m.put(root+0x80,path==1 ? 0 : path==2 ? 0x80000000u : 1);
    m.put(root+0x84,directory);
    m.put(0x4ecc18,path==3 ? 0 : row);
    m.put(directory+0x1c,path==4 ? ~0u : 0x98760003u);
    m.put(directory+4,0x12345678);
    m.put(row+8,path==5 ? 0xabcd5678 : 0x12345678);

    // Seed the fields supplied by 16C620. A missing object routes directly
    // to 14D790. Type 6 requires the definition's 16-bit field to equal 2.
    constexpr Word objects=0x65000000,slots=objects+0x1000,datum=objects+0x2000;
    constexpr Word tags=objects+0x3000,definition=objects+0x4000;
    m.put(sp-0x1c,path==7 || path==8 ? ~0u : 0xeabc0003u);
    m.put(sp-4,(rng()&~1u)|(path==8 || path==15 ? 0 : 1));
    m.put(0x4ecbd0,objects);
    m.put(objects+0x44,slots);
    m.put(slots+3*12+8,datum);
    m.put(datum+0xaa,path==10 || path==15 ? 5 : 6,1);
    m.put(datum,0xddee0007u);
    m.put(0x4f0414,tags);
    m.put(tags+7*16+8,definition);
    m.put(definition+0xc0,path==12 ? 0x102 : 2,2);
    // CombatAction calls C19D0 directly. Seed its real model and render
    // rows, including the path with no model. Model uses the service fixture.
    constexpr Word model=objects+0x5000,render=objects+0x6000;
    m.put(definition+0x38,c.policy&4 ? 0xe6540008u : ~0u);
    m.put(tags+8*16+8,model);
    m.put(model+4,0xa3430009u);
    m.put(model+12,0xd214000au);
    m.put(tags+9*16+8,render);
    m.put(render+0x74,1);
    m.put(render+0x7c,1);

    Word source=0x66000ffc,origin=0x67000ffc,direction=0x68000ffc,result=0x69000ffc;
    switch ((n/16)%8) {
    case 1: source=origin-4; break;
    case 2: direction=origin-4; break;
    case 3: result=sp-0x64; break; // The output aliases the saved mask.
    case 4: result=sp+16; break;   // The output aliases the result byte.
    case 5: origin=sp+16; break;
    case 6: direction=sp-0x64; break;
    case 7: source=sp-0x70; break;
    }
    constexpr Word values[]{
        0,0x80000000,0x40400000,0xbf800000,1,0x807fffff,
        0x7f800000,0xff800000,0x7fc01234,0xff812345,0x7f7fffff
    };
    for (Word i=0;i<5;++i) m.put(result+4*i,rng());
    for (Word i=0;i<3;++i) {
        m.put(origin+4*i,rng());
        m.put(source+4*i,n<128 ? values[(n+i)%std::size(values)] : rng());
        m.put(direction+4*i,n<128 ? values[(n+5+i)%std::size(values)] : rng());
    }
    c.abi.gp[1]=source;
    c.abi.gp[7]=origin;
    m.put(sp+4,direction);
    m.put(sp+8,rng());
    m.put(sp+12,1);
    m.put(sp+16,result);
    if (n>=128 && n%17==9) {
        m.denied_write=origin;
        m.writes_before_denial=1;
    }
    const Word misses[]{root,source+4,direction+4,origin+4,result+12,0x46a444,row,
                        directory,0x4ecc14,sp-0x8c,slots,datum,tags,definition};
    return misses[(n/11)%std::size(misses)];
}
