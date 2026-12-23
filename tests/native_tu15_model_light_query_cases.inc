Word model_light_query(Case& c,std::mt19937& rng,Word n) {
    const Word sp=n%23==16 ? (stack&~4095u)+32 : stack+n%16;
    random_abi(rng,c,sp);
    c.full_observation=true;
    auto& m=c.memory;
    lightmap_sample_tables(m);
    for (Word i=sp-224;i<sp+128;i+=4) m.put(i,rng());

    // Mode bits choose the two independent sources of a flagged sample.
    // The real D4F90 loop reads the flagged or ordinary result through its
    // shading child. A flagged result of 2 visits all five directions.
    struct Path { Word mode,flagged,ordinary,type,selector,object_result; };
    constexpr Path paths[]{
        {0,0,0,0,0,0}, {0,0,1,1,3,1}, {0,0,2,1,4,1}, {0,0,3,0,0,0},
        {1,1,1,0,2,2}, {2,2,2,0,1,3}, {3,3,3,12,1,3}, {1,1,0,12,1,3},
        {2,1,0,12,0,4}, {0,0,1,7,0,0}, {0,0,1,0,2,0}, {3,2,1,1,5,1},
        {0,0,2,1,35,2}, {1,1,4,0,2,4}, {2,0,1,1,3,2}, {1,3,2,12,1,1}
    };
    const auto& path=paths[n<6 ? 0 : (n-6)%std::size(paths)];
    c.policy=0x20000000u|path.ordinary|(path.flagged<<4)|(path.object_result<<8)|
             ((path.selector&15)<<12);
    if (n>=128 && n%23==11) c.policy=~0u;
    switch (n%37) {
    case 0: m.put(0x4ecc14,0); break;
    case 1: m.put(root+0x80,0); break;
    case 2: m.put(root+0x80,0x80000000u); break;
    case 3: m.put(0x4ecc18,0); break;
    case 4: m.put(directory+0x1c,~0u); break;
    case 5: m.put(row+8,0x1235); break;
    }

    const Word alias=n<22 ? 0 : n%13;
    const Word handle=(rng()&0xffff0000u)|(n%7==0 ? 0xffff : n&0xffff);
    const Word tag=(rng()&0xffff0000u)|(0x8010u+n%32);
    const Word pool=alias==1 ? sp-12-0x44 : 0x66000000;
    const Word rows=0x67000000;
    const Word object_slot=rows+12*(handle&0xffff)+8;
    const Word object=alias==2 ? sp-8 : output+0xfce;
    const Word tags=alias==3 ? sp-16-16*(tag&0xffff)-8 : 0x68000000;
    const Word tag_slot=tags+16*(tag&0xffff)+8;
    const Word definition=alias==4 ? sp-8 : 0x69000ffe;
    c.abi.gp[7]=handle;
    m.put(0x4ecbd0,pool);
    m.put(pool+0x44,rows);
    m.put(object_slot,object);
    m.put(object,tag);
    m.put(object+4,(rng()&~0x2000u)|((path.mode&1)<<13));
    for (Word i=0;i<12;i+=4) m.put(object+0x30+i,rng());
    m.put(object+0x3dc,path.selector&15,1);
    m.put(0x4f0414,tags);
    m.put(tag_slot,definition);
    m.put(definition,path.type,2);
    m.put(definition+2,(rng()&~2u)|(path.mode&2),1);
    m.put(definition+0x1f0,path.selector,1);
    m.put(definition+0xd4,(rng()&~16u)|((path.selector&1)<<4));
    m.put(sp+4,n%3 ? 1u : rng());
    m.put(sp+8,n%3 ? sp+24 : output);

    if (alias==1) {
        // Saved EBP supplies the object pool's row pointer.
        m.put(pool+0x44,0);
        c.abi.gp[5]=rows;
    } else if (alias==2) {
        // The mode spill replaces the object's tag. A subsequent type
        // test resolves the new definition through tag 0 or 1.
        const Word replacement=0x6a000000;
        m.put(tags+8,replacement);
        m.put(tags+24,replacement);
        m.put(replacement+0x1f0,5,1);
        m.put(replacement+0xd4,16);
    } else if (alias==3) {
        m.put(tag_slot,0);
        c.abi.gp[3]=definition; // The EBX push supplies the tag slot.
    } else if (alias==5) {
        m.write_clear_dword_addr=sp-8;
    }
    if (n>=128 && n%17==6) {
        // Stop after a committed prefix of the result or mode writes.
        m.denied_write=n&1 ? sp+4 : sp-8;
        m.writes_before_denial=1;
    }
    const Word misses[]{0x4ecc14,root,row,directory,pool,object_slot,object,0x4f0414,
                        tag_slot,definition,definition+2,sp,0x44a7cc,0x46a180,sp-96};
    return misses[(n/11)%std::size(misses)];
}
