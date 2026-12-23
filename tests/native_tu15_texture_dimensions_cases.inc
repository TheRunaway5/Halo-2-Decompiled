Word texture_dimensions(Case& c,std::mt19937& rng,Word n) {
    // Cover both layouts and all pitch branches first, then every byte
    // of the authenticated 40DB30 prefix. Higher indices are synthetic.
    constexpr Word formats[]={12,14,15,13,1,65,255,6};
    constexpr Word mips[]={0,1,2,4,8,15,16,31,32,~0u,0x80000000u,0x7fffffffu};
    constexpr Word sizes[]={1,0x00ffffff,0x01000000,0x20123045,0xfffffffe,~0u};
    const Word format=n<8 ? formats[n] : n<74 ? n-8 : n<128 ? formats[n%8] : rng()&255;
    const Word cell=0x40db30+format;
    const Word sp=n%61==21 ? cell+8 : stack+n%16;
    random_abi(rng,c,sp);
    c.full_observation=true;
    auto& m=c.memory;
    for (Word i=sp-32;i<sp+64;i+=4) m.put(i,rng());
    texture_layout_table(m);
    if (format>=66) m.put(cell,rng(),1);

    // Saved ESI may replace a table byte. With a stack descriptor the
    // EDI push supplies the size and the later EBX push changes the format.
    const Word texture=n%37==18 ? sp-28 : row+0xff2+n%4;
    const Word width=n<128 ? (3*n)%16 : rng()&15;
    const Word height=n<128 ? (5*n)%16 : rng()&15;
    const Word depth=n<128 ? (7*n)%16 : rng()&15;
    const Word size=n==7 || (n>=74 && n%3) ? (n<128 ? sizes[n/3%6] : rng()) : 0;
    c.abi.gp[0]=n<128 ? mips[n%std::size(mips)] : rng();
    c.abi.gp[1]=texture;
    if (texture==sp-28) c.abi.gp[7]=size;
    m.put(texture+12,(depth<<28)|(height<<24)|(width<<20)|(format<<8)|(rng()&0xf00ff));
    m.put(texture+16,size);

    Word dest[5];
    for (Word i=0;i<5;++i) {
        dest[i]=n%7==5 ? sp+32+4*i : output+n%4+4*i;
        m.put(dest[i],rng());
    }
    switch (n%17) {
        case 8: dest[3]=dest[1]; break; // pitch replaces height before the final product
        case 9: dest[2]=dest[1]; break;
        case 10: dest[4]=dest[0]; break;
        case 11: dest[0]=texture+13; break; // format reload follows this write
        case 12: dest[1]=sp+8; break; // overwrite the bits-per-texel spill
        case 13: dest[0]=sp-4; break;
        case 14: dest[2]=sp-8; break;
        case 15: dest[3]=sp-16; break;
        case 16: dest[0]=cell; break;
    }
    // An output can even supply a later destination pointer. Map the
    // resulting address for a successful store in both layouts.
    if (n==20) {
        c.abi.gp[0]=0;
        m.put(texture+12,(4u<<20)|(12u<<8));
        dest[3]=sp+20;
        m.put(32,rng());
    }
    if (n==80) {
        m.put(texture+16,0x0100401f);
        dest[0]=sp+12;
        m.put(32,rng());
    }
    for (Word i=0;i<5;++i) m.put(sp+4+4*i,dest[i]);
    if (n%33==10) m.write_clear_dword_addr=sp+8;
    if (n>=128 && n%13==4) m.denied_write=dest[3];
    const Word misses[]={cell,texture,texture+16,sp,dest[0],dest[4]};
    return misses[n%std::size(misses)];
}
