Word lightmap_uv(Case& c,std::mt19937& rng,Word n) {
    const Word sp=stack+n%16;
    random_abi(rng,c,sp);
    c.full_observation=true;
    auto& m=c.memory;
    for (Word i=sp-16;i<sp+160;i+=4) m.put(i,rng());
    m.put(0x46a11c,0x40000000);
    m.put(0x46a0d0,0x3f800000);
    m.put(0x46a160,0x37800080);
    m.put(0x46a460,0xc47a0000);
    m.put(0x46a1dc,0x447a0000);

    const bool floats=(n&1)==0;
    const Word scenario=n<12 ? 0 : (n/2)%16;
    const Word stream=scenario==1 ? sp-12 : directory+0xff5;
    const Word indices=scenario==2 ? sp-6 : row+0xffd;
    const Word data=0x65000ffbu;
    const Word triangle=n<12 ? n : rng(), offset=rng();
    c.abi.gp[0]=triangle;
    c.abi.gp[1]=root;
    m.put(root+0x3c,stream-32);
    m.put(root+0x24,indices-6*triangle);
    m.put(stream,floats ? 0x18 : n%3 ? 0x19 : 0xff,1);
    m.put(stream+12,data-offset);
    m.put(stream+8,scenario==1 ? ~offset : offset);
    if (scenario==1) c.abi.gp[6]=offset; // PUSH ESI replaces the stream offset.

    const Word ids[]{0,0x8000,scenario==3 ? 0u : 0xffffu};
    for (Word i=0;i<3;++i) m.put(indices+2*i,ids[i],2);
    if (scenario==2) {
        // The push supplies the second and third indices.
        m.put(indices+2,0x12345678);
        c.abi.gp[6]=ids[1]|(ids[2]<<16);
    }
    constexpr Word values[]{
        0x3e800000,0x3f000000,0xbf000000,0x3f800000,0x80000000,0,
        1,0x80000001,0x7f7fffff,0xff800000,0x7f800000,0x7fc12345,0xff812345
    };
    constexpr Word packed[]{0,1,0xffff,0x7fff,0x8000,0x8001,0x4000,0xc000};
    m.put(sp+4,n<12 ? values[0] : n<128 ? values[(n/2)%std::size(values)] : rng());
    m.put(sp+8,n<12 ? values[1] : n<128 ? values[(n/4+3)%std::size(values)] : rng());
    const Word stride=floats ? 8 : 4;
    for (Word i=0;i<3;++i) {
        const Word vertex=data+stride*ids[i];
        if (floats && n<12) {
            // Force each side of both COMISS bounds, including equality,
            // signed zero and unordered. All three vertices agree here.
            constexpr float u[]{0.25f,-2000.f,2000.f,-1000.f,-0.f,0.f};
            constexpr float v[]{0.5f,2000.f,-2000.f,1000.f,0.f,0.f};
            m.put(vertex,n==10 ? 0x7fc12345u : std::bit_cast<Word>(u[n/2]));
            m.put(vertex+4,n==10 ? 0xff812345u : std::bit_cast<Word>(v[n/2]));
        } else if (floats) {
            m.put(vertex,n<128 ? values[(n+2*i)%std::size(values)] : rng());
            m.put(vertex+4,n<128 ? values[(n+2*i+1)%std::size(values)] : rng());
        } else {
            m.put(vertex,n<128 ? packed[(n/2+i)%std::size(packed)] : rng(),2);
            m.put(vertex+2,n<128 ? packed[(n/2+3+i)%std::size(packed)] : rng(),2);
        }
    }

    Word u=output+1,v=output+9;
    m.put(u,rng());
    m.put(v,rng());
    switch (scenario) {
    case 4: u=data+(floats ? 4 : 0); break; // The first float V load follows the U store.
    case 5: v=u; break;
    case 6: u=sp-4; break; // Provisional U becomes the saved ESI.
    case 7: v=sp-4; break;
    case 8: u=0x46a460; break;
    case 9: v=0x46a1dc; break;
    case 10: v=u+2; break;
    case 11: m.write_clear_dword_addr=u; break;
    case 12: m.write_clear_dword_addr=v; break;
    case 13: u=sp+0x70; v=sp+0x94; break; // D4583 caller
    case 14: u=sp+0x5c; v=sp+0x60; break; // D4E87 caller
    case 15: u=data+stride*ids[2]+(floats ? 4 : 0); break;
    }
    c.abi.gp[3]=u;
    c.abi.gp[7]=v;
    if (n>=128 && n%7==2) {
        m.denied_write=n&2 ? u : v;
        m.writes_before_denial=1; // Reject a final store after interpolation.
    }
    const Word misses[]{root,stream,indices,data,data+stride*ids[1],data+stride*ids[2],
                        u,v,sp,0x46a460};
    return misses[n%std::size(misses)];
}
