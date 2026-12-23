// An object whose definition and model have distinct salted handles.
// The two providers enter the same lookup with different live registers.
struct ProbeModel {
    Word sp,owner,body,model,render,collision;
};

ProbeModel seed_probe_model(Case& c,std::mt19937& rng,Word n) {
    const Word sp=n%19==3 ? (stack&~4095u)+0xffa : stack+n%16;
    random_abi(rng,c,sp);
    c.full_observation=true;
    auto& m=c.memory;
    for (Word at=sp-32;at<sp+36;at+=4) m.put(at,rng());
    m.put(output+16,rng());
    for (Word at=output+0xff6;at<output+0x1010;at+=4) m.put(at,rng());
    const Word owner=n%11==5 ? 0x8000ffffu : rng();
    const Word mode=n%9;
    const Word body=n%16==5 ? 0xfffffdb0u : 0x65000fffu+n%5;
    constexpr Word definition=0x66000ffau,model=0x67000ff6u;
    constexpr Word render=0x68000ff8u,collision=0x69000000u;
    constexpr Word render_handle=0xba44ffffu;
    m.put(0x4ecbd0,directory);
    m.put(directory+0x44,row);
    m.put(row+12*(owner&0xffff)+8,body);
    m.put(body,0x12340001);
    m.put(0x4f0414,root);
    m.put(root+16+8,definition);
    m.put(definition+0x38,mode==1 ? ~0u : 0x43210002);
    m.put(root+32+8,model);
    m.put(model+4,mode==2 ? ~0u : render_handle);
    m.put(model+12,mode==3 ? ~0u : 0x91230003);
    m.put(root+16*0xffff+8,render);
    m.put(root+48+8,collision);
    m.put(render+0x74,mode==4 ? 0u : mode==5 ? ~0u : 1u);
    m.put(render+0x7c,mode==6 ? 0u : mode==7 ? 0x80000000u : 0x7fffffffu);
    return {sp,owner,body,model,render,collision};
}

Word probe_model_pair(Case& c,std::mt19937& rng,Word n) {
    const auto p=seed_probe_model(c,rng,n);
    c.abi.gp[1]=p.owner;
    auto& m=c.memory;
    const Word alias=n/9%8;
    const Word first=alias==1 ? p.model+12 : alias==2 ? p.sp-4 :
                     alias==3 ? p.sp+8 : alias==4 ? p.sp : output+0xffe;
    const Word second=alias==5 ? first+1 : alias==6 ? p.sp-4 : alias==7 ? p.sp+4 : output+16;
    m.put(p.sp+4,first);
    m.put(p.sp+8,second);
    // The first result may replace the second pointer before its load.
    if (alias==3) m.put(0xba44ffffu,rng());
    const Word misses[]{0x4ecbd0,directory,p.body,root,p.model,p.render+0x7c,second,p.sp};
    return misses[(n/11)%std::size(misses)];
}

Word probe_context(Case& c,std::mt19937& rng,Word n) {
    const auto p=seed_probe_model(c,rng,n);
    auto& m=c.memory;
    m.put(p.sp+4,p.owner);
    const Word alias=n/9%8;
    c.abi.gp[6]=alias==1 ? p.sp-16 : alias==2 ? p.sp-4 : alias==3 ? p.model :
                alias==4 ? p.body+0x110 : alias==5 ? p.sp-8 : output+0xff6+n%4;
    constexpr Word offsets[]{0x8000,0x7fff,0xffff,0x110,0x8001,0x1,0};
    m.put(p.body+0x116,n<128 ? offsets[n%7] : rng(),2);
    m.put(p.body+0x11a,n<128 ? offsets[(n/7)%7] : rng(),2);
    const Word misses[]{0x4ecbd0,directory,p.body+0x116,p.body+0x11a,root,p.model,
                        c.abi.gp[6]+12,p.sp};
    return misses[(n/11)%std::size(misses)];
}

Word probe_shape(Case& c,std::mt19937& rng,Word n) {
    const Word sp=stack+n%16;
    random_abi(rng,c,sp);
    c.full_observation=true;
    auto& m=c.memory;
    const Word key=n%7==0 ? ~0u : n%7==1 ? 0u : rng();
    const Word first=(key>>24)*12,second=((key>>16)&255)*20;
    const Word collision=n%7==2 ? sp-4-0x20 : row+0xffe;
    const Word groups=n%7==3 ? sp-12-first : 0x71000ffbu;
    const Word subgroups=n%7==4 ? sp-12-second : 0x72000ffbu;
    m.put(sp,rng());
    m.put(sp+4,output);
    m.put(sp+8,key);
    m.put(output+8,collision);
    m.put(collision+0x20,groups);
    m.put(groups+first+8,subgroups);
    m.put(subgroups+second+8,n%5 ? rng() : 0xfffffff0u);
    // PUSH ESI overwrites the live pointer before one of the three reads.
    if (n%7==2) {c.abi.gp[6]=root; m.put(root+first+8,subgroups);}
    if (n%7==3) {c.abi.gp[6]=root; m.put(root+second+8,rng());}
    const Word misses[]{sp,output+8,collision+0x20,groups+first+8,subgroups+second+8};
    return misses[(n/11)%std::size(misses)];
}
