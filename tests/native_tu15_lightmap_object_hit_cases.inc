// HitColor supplies its own vector and x87 inputs in bytes 0..67.
constexpr Word object_inputs=0x6d000000u;
void seed_object_hit(Case& c,std::mt19937& rng,Word n);

void object_hit_child(WorldState& s,Word entry,Word ret) {
    const auto input=[&](Word offset) { return r(s.memory,object_inputs+offset,4); };
    const auto argument=[&](Word offset) { return r(s.memory,s.gp[4]+offset,4); };
    const auto vector=[&](Word dest,Word offset) {
        const std::array values{input(offset),input(offset+4),input(offset+8)};
        s.memory.write(dest,std::as_bytes(std::span(values)));
    };
    switch (ret) {
    case 0xd4742:
        child(s,entry,0,input(68));
        return;
    case 0xd4963: {
        const Word color=argument(28),direction=s.gp[0],ok=input(0);
        child(s,entry,28,ok);
        if (ok) { vector(color,8); vector(direction,44); }
        return;
    }
    case 0xd4999: {
        const Word dest=argument(20),ok=input(72);
        child(s,entry,20,ok);
        if (ok) vector(dest,20);
        return;
    }
    case 0xd49b3: {
        const Word dest=s.gp[6],ok=input(4);
        child(s,entry,12,ok);
        if (ok) vector(dest,32);
        return;
    }
    case 0xd4e8c: {
        const Word u=input(96),v=input(100);
        child(s,entry,8,0x10723456);
        s.memory.write(s.gp[3],std::as_bytes(std::span(&u,1)));
        s.memory.write(s.gp[7],std::as_bytes(std::span(&v,1)));
        return;
    }
    case 0xd4eac:
        child(s,entry,0,input(92));
        return;
    case 0xd4ec4: {
        const Word ok=input(76);
        child(s,entry,12,ok);
        if (ok) vector(s.gp[7],80);
        return;
    }
    case 0xd4f4d:
        child(s,entry,0,input(104));
        return;
    default:
        throw std::runtime_error("Unexpected object light probe child");
    }
}

void seed_object_lookup(Case& c,std::mt19937& rng,Word n,bool complete_query) {
    constexpr Word tags=0x66000000,sections=0x67000000,stream=0x68000000;
    constexpr Word indices=0x69000ffd,vertices=0x6a000ffb,parts=0x6b000000;
    const Word sp=n%23==8 ? (stack&~4095u)+0x60 : stack+n%16;
    const Word frame=sp-0xa0;
    random_abi(rng,c,sp);
    c.full_observation=true;
    c.policy=n;
    auto& m=c.memory;
    for (Word i=sp-256;i<sp+48;i+=4) m.put(i,rng());
    for (Word i=0;i<20;i+=4) m.put(output+i,rng());
    const Word path=complete_query ? 6 : n%16;
    const Word alias=complete_query || n<32 ? 0 : n%11;
    const Word section=path==0 ? ~0u : n<128 ? n%9 : Word(rng()&0x7fffffff);
    const Word tag=(rng()&0xffff0000u)|0xe017u;
    const Word start=rng(),part=rng();
    m.put(sp+4,root);
    m.put(sp+8,alias==1 ? frame+0x18 : output);
    m.put(sp+12,rng());
    m.put(sp+16,rng());
    m.put(root+8,0x87abcdefu);
    m.put(root+12,tag);
    m.put(root+0x14,section);
    m.put(root+0x1c,rng());
    m.put(root+0x20,part);
    m.put(root+0x24,start);
    m.put(root+0x28,rng());
    m.put(root+0x2c,rng());
    m.put(root+0x30,rng());
    m.put(root+0x34,rng());
    m.put(0x4f0414,tags);
    m.put(tags+16*(tag&0xffff)+8,directory);
    m.put(directory+0x28,sections);
    m.put(directory+0x64,0x6c000000);
    m.put(directory+0x74,path==1 ? 0u : path==2 ? 0x80000000u : 1u);
    m.put(directory+0x78,stream);
    m.put(sections+0x5c*section+0x34,row);
    m.put(row+0x24,indices-2*start);
    m.put(row+4,parts-72*part);
    constexpr Word materials[]{0,1,0x7fff,0x8000,0xffff};
    m.put(parts+4,materials[n%5],2);
    m.put(0x46a0d0,0x3f800000);
    m.put(0x46a160,0x37800080);
    m.put(0x46a11c,0x40000000);

    // The five signed words can overlap the output of a preceding
    // conversion. Vary the third index and exercise wrapped stream bases.
    const bool packed=(n&1)==0;
    const Word stride=packed ? 10 : 20;
    const Word data=alias==2 ? frame+0x8c-10 : alias==3 ? frame+0x34-20 : vertices;
    const Word offset=rng();
    m.put(stream,packed ? 0x39 : 0x38,1);
    m.put(stream+4,offset);
    m.put(stream+12,data-offset);
    constexpr Word words[]{0,1,0xffff,0x7fff,0x8000,0x8001,0x4000,0xc000};
    for (Word i=0;i<3;++i) {
        const Word index=i==2 && data==vertices ? 0xffff : i;
        m.put(indices+2*i,index,2);
        for (Word j=0;j<5;++j) {
            if (packed) m.put(data+stride*index+2*j,n<128 ? words[(n+i+j)%8] : rng(),2);
            else if (data==vertices) m.put(data+stride*index+4*j,rng());
        }
    }
    m.put(object_inputs+68,path==3 ? 0 : stream);
    m.put(object_inputs+72,path==7 ? 0 : 1);
    m.put(object_inputs+76,path==8 ? 0 : 1);
    constexpr Word channels[]{0xbf800000,0x40000000,0x3f000000,0,0x80000000,
                              0x3f800000,0x7f812345,0x7fc01234,0xff800000,0x7f800000,1};
    for (Word i=0;i<3;++i)
        m.put(object_inputs+80+4*i,n<128 ? channels[(n+i)%std::size(channels)] : rng());
    m.put(object_inputs+92,rng());
    m.put(object_inputs+96,rng());
    m.put(object_inputs+100,rng());
    m.put(object_inputs+104,rng());
}

Word object_hit(Case& c,std::mt19937& rng,Word n) {
    seed_object_lookup(c,rng,n,false);
    seed_object_hit(c,rng,n);
    auto& m=c.memory;
    if (n%16==4) m.put(object_inputs,0);
    if (n%16==5) m.put(object_inputs,1);
    if (n%16==6) m.put(object_inputs+4,0);
    if (n%16==9) m.put(object_inputs+4,1);
    if (n>=128 && n%29==13) c.policy=~0u;
    const Word frame=c.abi.gp[4]-0xa0;
    if (n>=128 && n%17==7) {
        m.denied_write=frame+0x24;
        m.writes_before_denial=1;
    }
    const Word misses[]{root,0x4f0414,directory,row,0x69000ffd,0x6a000ffb,
                        0x46a11c,frame,output,0x6b000000,object_inputs};
    return misses[(n/11)%std::size(misses)];
}
