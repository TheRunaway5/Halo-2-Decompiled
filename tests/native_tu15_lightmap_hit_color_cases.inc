// D49BD..D4E6D uses three independent child contracts. The child entry
// hash includes the registers and the return PC. Fold the submitted RGB
// into the controlled pack result so even a temporary bad store is visible.
void hit_color_child(WorldState& s,Word entry,Word ret) {
    switch (entry) {
    case 0x1349e0: {
        const Word color=r(s.memory,s.gp[4]+4,4);
        Word packed=0x80402010u;
        for (Word i=0;i<3;++i) packed=Word(mix(packed,r(s.memory,color+4*i,4)));
        child(s,entry,0,packed);
        return;
    }
    case 0x24570: {
        const Word bits=r(s.memory,object_inputs+(ret==0xd4afc ? 56 : 60),4);
        child(s,entry,0,0x51000000u|ret);
        // Three quarters of an ulp above one exercises FSTP rounding
        // and C1, including faults between the store and the x87 pop.
        s.fp.push(bits==0x3f800001 ? 0x1.0000018p0L : ext(f(bits)));
        return;
    }
    case 0x30bd0: {
        const Word direction=s.gp[0];
        child(s,entry,0,direction);
        if (r(s.memory,object_inputs+64,4)) {
            constexpr std::array<Word,3> replacement{0,0xbf800000u,0};
            s.memory.write(direction,std::as_bytes(std::span(replacement)));
        }
        return;
    }
    default:
        throw std::runtime_error("Unexpected light probe color child");
    }
}

void seed_object_hit(Case& c,std::mt19937& rng,Word n) {
    auto& m=c.memory;
    // TU1.5 luminance coefficients, minimum weight/length, clamp and
    // no-sample direction. All remain live reads from the guest image.
    m.put(0x46a7a0,0x3de147ae);
    m.put(0x46a79c,0x3f170a3d);
    m.put(0x456918,0x3e99999a);
    m.put(0x46a0ec,0x38d1b717);
    m.put(0x46a0d0,0x3f800000);
    m.put(0x474d10,0x44ac40);
    m.put(0x44ac40,0);
    m.put(0x44ac44,0);
    m.put(0x44ac48,0x3f800000);

    // Neither, vertex only, texture only, both with one dim sample in
    // either position, and the full blend. Rotate one negative channel
    // among two bright channels so its luminance still passes the test.
    const Word mode=n%6,phase=n/6;
    m.put(object_inputs,mode==1 || mode>=3);
    m.put(object_inputs+4,mode>=2);
    constexpr Word special[]{0,0x3f800000u,0x80000000u,0x7fc01234u,0xff812345u,
                             0xff800000u,0x7f800000u,1,0x807fffffu};
    for (Word i=0;i<3;++i) {
        Word a=0x3e800000,b=0x3e000000;
        if (phase<3) {
            a=phase==i ? 0xbe800000u : 0x40000000u;
            b=phase==i ? 0xbe000000u : 0x3fc00000u;
        } else if (phase>=4 && phase<=6) {
            a=special[3*(phase-4)+i];
            b=special[3*(phase-4)+2-i];
        } else if (n>=128 && phase%2) {
            a=rng(); b=rng();
        }
        const Word dim=phase==7 ? 0x7fc0cafeu : phase==8 ? 0x80000000u : 0;
        m.put(object_inputs+8+4*i,mode==3 ? dim : a);
        m.put(object_inputs+20+4*i,mode==4 ? dim : b);
        m.put(object_inputs+32+4*i,phase<4 ? u(float(i+1)) : rng());
        m.put(object_inputs+44+4*i,phase<4 ? u(-float(3-i)) : rng());
    }
    constexpr Word lengths[][2]{
        {0x3f800001,0x3f800001},{0,0x40800000},{0x40000000,0},{0,0},
        {0x38d1b717,0x38d1b718},{0x38d1b716,0x38d1b717},{0x7fc03123,0x3f800000},
        {0x40000000,0x7fc05432},{0x40400000,0x40000000},{0x3f800000,0x40400000}
    };
    const auto& pair=lengths[phase%std::size(lengths)];
    m.put(object_inputs+56,pair[0]);
    m.put(object_inputs+60,pair[1]);
    m.put(object_inputs+64,phase&1);
}

Word hit_color(Case& c,std::mt19937& rng,Word n) {
    seed_object_lookup(c,rng,n,true);
    seed_object_hit(c,rng,n);
    auto& m=c.memory;
    const Word sp=c.abi.gp[4],frame=sp-0xa0,mode=n%6,phase=n/6;
    if (n==5) c.abi.floating_point->x87_control_word=0x37f;
    if (phase%7==1) {
        // The packed color can replace a direction word or the second
        // length. The no-sample route reloads an already cleared word.
        if (mode==0) m.put(0x474d10,output+4);
        else if (mode==1 || mode==4) m.put(sp+8,frame+0x50);
        else m.put(sp+8,frame+(mode==5 ? 0x10 : 0x28));
    }
    if (phase%7==2 && mode==5) m.put(sp+8,frame+0x40);
    if (phase%7==3 && mode==5) m.write_clear_dword_addr=frame+0x48;
    if (n>=128 && n%31==7) c.policy=~0u;
    const Word misses[]{0x46a7a0,0x456918,0x474d10,0x44ac40,object_inputs,frame,output};
    return misses[(n/11)%std::size(misses)];
}
