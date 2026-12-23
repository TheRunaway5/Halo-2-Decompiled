Word lightmap_interpolation(Case& c,std::mt19937& rng,Word n) {
    // A missing 1E/1F match still consumes the last descriptor as floats.
    // Include both orders when more than one matching stream is present.
    struct Scan { Word count,slot,format; };
    constexpr Scan scans[]={
        {3,3,0},{4,3,0x1e},{4,3,0x1f},{6,5,0x1e},
        {7,6,0x1f},{7,6,0},{4,3,0},{0xffffffffu,3,0},
        {0,3,0},{7,3,0x1f},{7,3,0x1e},{0x80000000u,3,0},
        {7,5,0x1f},{6,4,0x1e},{7,6,0x1e},{6,5,0x1f}
    };
    const auto scan=scans[n%std::size(scans)];
    const bool packed=scan.format==0x1f;
    // A saved register can replace a scale before the packed reads.
    const Word sp=n%37==25 ? 0x46a160+16 : stack+n%16;
    random_abi(rng,c,sp);
    c.full_observation=true;
    auto& m=c.memory;
    for (Word i=sp-32;i<sp+32;i+=4) m.put(i,rng());
    m.put(0x46a11c,0x40000000);
    m.put(0x46a0d0,0x3f800000);
    m.put(0x46a160,0x37800080);

    const Word streams=0x66000000+n%4,indices=0x67000ffdu+n%4;
    const Word tri=n%7==2 ? 0xffffffffu : n%7==3 ? 0x80000000u : n%23;
    const Word section=root+n%4;
    m.put(sp+4,section);
    m.put(sp+8,tri);
    m.put(section+0x38,scan.count);
    m.put(section+0x3c,streams);
    m.put(section+0x24,indices);
    const auto data=[&](Word slot) { return 0x68000ffbu+slot*0x100000u+n%4; };
    for (Word i=3;i<=6;++i) {
        m.put(streams+32*i,i<scan.slot ? 0x30 : i==scan.slot ? scan.format : packed ? 0x1e : 0x1f,1);
        m.put(streams+32*i+12,data(i));
    }

    // Distinct signed/quiet NaNs, denormals, infinities, signed zero and
    // finite coordinate/weight combinations exercise SSE operand order.
    constexpr Word samples[]={
        0x3f800000u,0x3e800000u,0x3f000000u,0xbf800000u,
        0x7f812345u,0xffc00456u,0x7fcabcdeu,0xff812330u,
        0u,0x80000000u,1u,0x807fffffu,
        0x7f800000u,0xff800000u,0x3effffffu,0x7f7fffffu
    };
    constexpr Word shorts[]={0x8000,0x7fff,0xffff,0,1,0x4000,0xc000,0x1234};
    const Word overlap=n/16%8;
    const bool replace_pointer=overlap==6 && !packed;
    m.put(sp+12,replace_pointer ? 0x3e800000u : n<128 ? samples[n%16] : rng());
    m.put(sp+16,replace_pointer ? 0x3f000000u : n<128 ? samples[(n+3)%16] : rng());
    Word vertices[3];
    for (Word i=0;i<3;++i) {
        const Word index=n%5==0 ? 2 : n%5==1 ? 0xffffu-i : n%5==2 ? 0x8000u+i : i;
        m.put(indices+6*tri+2*i,index,2);
        vertices[i]=data(scan.slot)+(packed ? 4 : 8)*index;
        if (packed) {
            m.put(vertices[i],n<128 ? shorts[(n+2*i)%8] : rng(),2);
            m.put(vertices[i]+2,n<128 ? shorts[(n+2*i+1)%8] : rng(),2);
        } else {
            m.put(vertices[i],replace_pointer ? 0x3f800000u : n<128 ? samples[(n+5*i)%16] : rng());
            m.put(vertices[i]+4,n<128 ? samples[(n+5*i+2)%16] : rng());
        }
    }
    Word uout=output+n%4,vout=uout+4;
    m.put(uout,rng());
    m.put(vout,rng());
    switch (overlap) {
        case 1: case 2: case 3:
            uout=vertices[overlap-1]+(packed ? 0 : 4);
            break;
        case 4: uout=sp-16; vout=sp-4; break;
        case 5: vout=uout; break;
        case 6:
            // The float U value 1.0 supplies the new V pointer. Packed
            // UVs have already loaded both destinations before this store.
            uout=sp+24;
            m.put(0x3f800000,rng());
            break;
        case 7: uout=sp-8; vout=sp-12; break;
    }
    m.put(sp+20,uout);
    m.put(sp+24,vout);
    if (overlap==2 && n%3==0) m.write_clear_dword_addr=uout;
    if (n>=128 && n%31==7) m.denied_write=vout;
    const Word misses[]={section,streams,indices+6*tri,vertices[0],vertices[2],uout,vout,
                         packed ? 0x46a160u : sp};
    return misses[n%std::size(misses)];
}
