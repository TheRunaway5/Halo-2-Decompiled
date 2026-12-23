#include "halo2/source_bsp_accelerator.hpp"
#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <optional>
#if defined(__SSE__) || defined(_M_X64)
#include <xmmintrin.h>
#endif

namespace halo2 {
namespace {
float add(float a,float b) {const volatile float result=a+b;return result;}
float sub(float a,float b) {const volatile float result=a-b;return result;}
float mul(float a,float b) {const volatile float result=a*b;return result;}
// TU1.5 2E79AC/2E7A12 and 2E6290's integer bounds use x87, independently
// of the SSE plane/classification arithmetic. A double/SSE substitute can
// produce the same bounds while publishing exceptions in the wrong FP bank.
float inverse_scale(float scale) {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    float out;asm volatile("fld1; fdivs %1; fstps %0":"=m"(out):"m"(scale):"st","memory");return out;
#else
    return float(1./double(scale));
#endif
}
float x87_product(float a,float b) {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    float out;asm volatile("flds %1; fmuls %2; fstps %0":"=m"(out):"m"(a),"m"(b):"st","memory");return out;
#else
    return float(double(a)*double(b));
#endif
}
float integer_coordinate(std::uint32_t value,float inverse) {
    const auto integer=std::bit_cast<std::int32_t>(value);
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    float out;asm volatile("fildl %1; fmuls %2; fstps %0":"=m"(out):"m"(integer),"m"(inverse):"st","memory");return out;
#else
    return float(double(integer)*double(inverse));
#endif
}
#if !defined(__SSE__) && !defined(_M_X64)
bool negative(float value) {return (std::bit_cast<std::uint32_t>(value)>>31)!=0;}
#endif
struct Code {
    std::span<const std::byte> bytes;
    unsigned byte(std::size_t at)const {
        if(at>=bytes.size())throw FormatError("BSP accelerator bytecode outside supplied tree");
        return std::to_integer<unsigned>(bytes[at]);
    }
    std::uint32_t be(std::size_t at,unsigned count)const {
        std::uint32_t out=0;for(unsigned i=0;i<count;++i)out=(out<<8)|byte(at+i);return out;
    }
};
bool terminal(unsigned op) {return op>=0x30&&op<=0x53;}
bool branch(unsigned op) {return (op>=0x10&&op<=0x1c)||(op>=0x20&&op<=0x25);}
unsigned size(unsigned op) {
    if(op==0||(op>=0x30&&op<=0x4f))return 1;
    if(op>=0x50&&op<=0x53)return op-0x50+2;
    if(op>=1&&op<=4)return 4;
    if(op>=5&&op<=7)return op-5+2;
    if(op==9)return 2;if(op==10)return 3;if(op==11)return 5;
    if(op>=0x10&&op<=0x1c)return 4;
    if(op>=0x20&&op<=0x22)return 3;
    if(op>=0x23&&op<=0x25)return 7;
    if(op>=0x26&&op<=0x28)return 3;
    if(op>=0x29&&op<=0x2b)return 7;
    if(op>=0x60&&op<=0x63)return 2;
    if(op>=0x64&&op<=0x67)return 3;
    if(op>=0x68&&op<=0x6b)return 5;
    throw FormatError("unsupported original BSP accelerator opcode "+std::to_string(op));
}
std::array<std::size_t,2> children(const Code&c,std::size_t pc,unsigned op) {
    if(op>=0x23&&op<=0x25)return {pc+7+c.be(pc+3,2),pc+7+c.be(pc+5,2)};
    const unsigned length=op>=0x20?3:4;
    return {pc+length,pc+length+c.byte(pc+length-1)};
}
void validate_stream(const Code&c) {
    // One visited bit per bytecode offset, reused across queries. Offsets past
    // the tree are never revisited: their first byte read throws.
    thread_local std::vector<std::uint64_t> seen;
    thread_local std::vector<std::size_t> pending;
    seen.assign(c.bytes.size()/64+1,0);pending.assign(1,0);
    std::size_t visited=0;
    const auto first_visit=[&](std::size_t pc) {
        if(pc>=c.bytes.size())return true;
        auto &word=seen[pc/64];const auto bit=std::uint64_t{1}<<(pc%64);
        if(word&bit)return false;
        word|=bit;return true;
    };
    while(!pending.empty()) {
        auto pc=pending.back();pending.pop_back();
        while(first_visit(pc)) {
            if(++visited>1000000)throw FormatError("BSP accelerator instruction budget exceeded");
            const auto op=c.byte(pc),length=size(op);(void)c.byte(pc+length-1);
            if(op==0||terminal(op))break;
            if(branch(op)) {
                const auto next=children(c,pc,op);pending.push_back(next[1]);pc=next[0];
            } else if(op>=5&&op<=7)pc+=length+c.be(pc+1,length-1);
            else pc+=length;
        }
    }
}
void validate(const Code& c) {
    // Both query kinds validate every reachable branch, including branches a
    // particular view will reject. Keep that proof only for the identical
    // byte stream. The caller can edit or recycle its storage between calls.
    static const bool reference=[] {
        const auto* p=std::getenv("HALO2_REFERENCE_BSP_CULL_REUSE");return p&&*p&&*p!='0';
    }();
    if(reference || c.bytes.size()<32 || c.bytes.size()>16384)return validate_stream(c);
    thread_local std::array<std::vector<std::byte>,256> streams;
    const auto address=reinterpret_cast<std::uintptr_t>(c.bytes.data());
    auto& saved=streams[((address>>4)^(address>>12)^(address>>20))%streams.size()];
    if(saved.size()==c.bytes.size()&&!std::memcmp(saved.data(),c.bytes.data(),saved.size()))return;
    validate_stream(c);
    saved.assign(c.bytes.begin(),c.bytes.end());
}
struct State {
    std::uint32_t key{},property{};
    std::array<std::uint32_t,3> offset{};
    std::uint32_t shift=16;
};
struct Box {ShaderVector lower{},upper{};};
enum class Classification {outside,inside,partial};
#if defined(__SSE__) || defined(_M_X64)
struct PlaneGroup {
    __m128 nx,ny,nz,d,ax,ay,az;
};
#else
struct Plane {ShaderVector normal{},absolute{};float distance{};};
#endif
struct Visitor {
    Code code;
    float inverse{};
#if defined(__SSE__) || defined(_M_X64)
    std::array<PlaneGroup,8> groups;
    unsigned group_count{};
#else
    std::vector<Plane> planes;
#endif
    std::optional<ShaderVector> sphere;
    std::vector<std::uint32_t> direct,ranges;
    std::size_t direct_capacity{},range_capacity{};
    unsigned steps{};
    explicit Visitor(Code input):code(input){}
    void set_planes(std::span<const ShaderVector> source,const ShaderVector& info) {
        // TU1.5 repeats the first plane of the last group in its spare lanes.
        // Pack once per query so every visited box uses the original SSE
        // groups, including all lanes of a group rejected by MOVMSKPS.
        for(std::size_t first=0;first<source.size();first+=4) {
#if defined(__SSE__) || defined(_M_X64)
            __m128 rows[4];
#endif
            const auto count=std::min<std::size_t>(4,source.size()-first);
            for(unsigned lane=0;lane<count;++lane) {
                const auto& p=source[first+lane];
                for(float value:p)if(!std::isfinite(value))throw FormatError("nonfinite BSP accelerator plane");
                const auto d=add(add(add(mul(p[0],info[0]),mul(p[1],info[1])),mul(p[2],info[2])),p[3]);
#if defined(__SSE__) || defined(_M_X64)
                rows[lane]=_mm_set_ps(add(d,d),p[2],p[1],p[0]);
#else
                Plane plane;plane.normal=p;plane.distance=add(d,d);
                for(unsigned i=0;i<3;++i)plane.absolute[i]=std::bit_cast<float>(std::bit_cast<std::uint32_t>(p[i])&0x7fffffffu);
                planes.push_back(plane);
#endif
            }
#if defined(__SSE__) || defined(_M_X64)
            for(auto lane=count;lane<4;++lane)rows[lane]=rows[0];
            _MM_TRANSPOSE4_PS(rows[0],rows[1],rows[2],rows[3]);
            const auto sign=_mm_set1_ps(-0.f);
            groups[group_count++]={rows[0],rows[1],rows[2],rows[3],_mm_andnot_ps(sign,rows[0]),
                _mm_andnot_ps(sign,rows[1]),_mm_andnot_ps(sign,rows[2])};
#endif
        }
    }
    void step() {
        if(++steps>1000000)throw FormatError("BSP accelerator traversal budget exceeded");
    }
    float coordinate(std::uint32_t value)const {
        return integer_coordinate(value,inverse);
    }
    float bound(const State&s,unsigned axis,unsigned value)const {
        return coordinate((std::uint32_t(value)<<(s.shift&31u))+s.offset[axis]);
    }
    void append(std::vector<std::uint32_t>&bank,std::size_t capacity,std::uint32_t key) {
        if(bank.size()>=capacity)throw FormatError("BSP accelerator requires original hkArray allocation");
        bank.push_back(key);
    }
    Classification classify(const Box&box)const {
        if(sphere) {
            std::array<float,3> closest,farthest;
            for(unsigned i=0;i<3;++i) {
                const auto extent=sub(box.upper[i],box.lower[i]);
                const auto distance=std::bit_cast<float>(std::bit_cast<std::uint32_t>(
                    sub(add(box.lower[i],box.upper[i]),(*sphere)[i]))&0x7fffffffu);
                closest[i]=sub(std::min(distance,extent),distance);
                farthest[i]=add(distance,extent);
            }
            const auto square_sum=[](const auto &p) {
                return add(mul(p[2],p[2]),add(mul(p[1],p[1]),mul(p[0],p[0])));
            };
            //2DD20B/2DD2E2/2DD4B8 retain the doubled radius squared on
            // the PC53 x87 stack, while all three coordinate products and
            // sums round as SSE floats. Tangency is intersecting, not inside.
            const double radius_squared=double((*sphere)[3])*double((*sphere)[3]);
            if(double(square_sum(closest))>radius_squared)return Classification::outside;
            return double(square_sum(farthest))<radius_squared?
                Classification::inside:Classification::partial;
        }
        std::array<float,3> center,radius;
        for(unsigned i=0;i<3;++i){center[i]=add(box.lower[i],box.upper[i]);radius[i]=sub(box.upper[i],box.lower[i]);}
        bool inside=true;
#if defined(__SSE__) || defined(_M_X64)
        const auto dot=[](__m128 x,__m128 y,__m128 z,__m128 d,const auto& xyz) {
            return _mm_add_ps(_mm_add_ps(_mm_mul_ps(x,_mm_set1_ps(xyz[0])),_mm_mul_ps(y,_mm_set1_ps(xyz[1]))),
                              _mm_add_ps(_mm_mul_ps(z,_mm_set1_ps(xyz[2])),d));
        };
        for(unsigned i=0;i<group_count;++i) {
            const auto& p=groups[i];
            const auto extent=dot(p.ax,p.ay,p.az,_mm_setzero_ps(),radius);
            const auto distance=dot(p.nx,p.ny,p.nz,p.d,center);
            if(_mm_movemask_ps(_mm_sub_ps(distance,extent))!=15)return Classification::outside;
            // The inside test can still raise an SSE exception after an
            // earlier group found a partial box. Never short-circuit it.
            const volatile int signs=_mm_movemask_ps(_mm_add_ps(distance,extent));
            inside&=signs==15;
        }
#else
        for(std::size_t first=0;first<planes.size();first+=4) {
            // 2DC642..2DC69E /2DC7A0..2DC7FC /2DC9E0..2DCA3C.
            // MOVMSKPS observes the sign bit, including negative zero.
            // Every SSE lane executes before the group's rejection branch.
            // The final packed group repeats its first plane in spare lanes.
            std::array<float,4> extent,distance;
            for(unsigned lane=0;lane<4;++lane) {
                const auto& p=planes[first+lane<planes.size()?first+lane:first];
                extent[lane]=add(add(mul(p.absolute[0],radius[0]),mul(p.absolute[1],radius[1])),
                    add(mul(p.absolute[2],radius[2]),0.f));
                distance[lane]=add(add(mul(p.normal[0],center[0]),mul(p.normal[1],center[1])),
                    add(mul(p.normal[2],center[2]),p.distance));
            }
            bool outside=false;
            for(unsigned lane=0;lane<4;++lane)outside|=!negative(sub(distance[lane],extent[lane]));
            if(outside)return Classification::outside;
            for(unsigned lane=0;lane<4;++lane)if(!negative(add(distance[lane],extent[lane])))inside=false;
        }
#endif
        return inside?Classification::inside:Classification::partial;
    }
    void key_or_property(std::size_t&pc,State&s,bool&local,unsigned op) {
        const auto length=size(op);
        if(op>=9&&op<=11) {
            const auto value=code.be(pc+1,length-1);
            if(op==11)s.key=value;else s.key+=value;
        } else {
            const unsigned property=(op-0x60)%4;
            const auto value=code.be(pc+1,length-1);
            // Literal scratch alias in2DCC20..2DCCAB: when the state is
            // already local, properties1..3 overwrite its integer offsets.
            // Before its first copy those writes are overwritten; only the
            // property0 scratch word is retained, never consumed by query0.
            if(property==0)s.property=value;
            else if(local)s.offset[property-1]=value;
        }
        local=true;pc+=length;
    }
    void bounds(std::size_t&pc,const State&s,Box&box) {
        for(;;) {
            const auto op=code.byte(pc);if(op<0x26||op>0x2b)return;
            step();const auto axis=op>=0x29?op-0x29:op-0x26;
            if(op>=0x29){box.lower[axis]=coordinate(code.be(pc+1,3));box.upper[axis]=coordinate(code.be(pc+4,3));}
            else {box.lower[axis]=bound(s,axis,code.byte(pc+1));box.upper[axis]=bound(s,axis,code.byte(pc+2));}
            pc+=size(op);
        }
    }
    void endpoint(std::size_t pc,State s,bool last) {
        for(;;) {
            step();const auto op=code.byte(pc),length=size(op);
            if(op==0)return;
            if(terminal(op)) {
                const auto key=op<0x50?op-0x30:code.be(pc+1,length-1);
                append(ranges,range_capacity,s.key+key);return;
            }
            if(branch(op)){pc=children(code,pc,op)[last];continue;}
            if(op>=5&&op<=7){pc+=length+code.be(pc+1,length-1);continue;}
            if(op>=9&&op<=11) {
                const auto value=code.be(pc+1,length-1);
                if(op==11)s.key=value;else s.key+=value;
            }
            pc+=length;
        }
    }
    void accept(std::size_t pc,const State&s) {endpoint(pc,s,false);endpoint(pc,s,true);}
    void walk(std::size_t pc,State s,Box box,unsigned depth=0) {
        if(depth>256)throw FormatError("BSP accelerator recursion budget exceeded");
        bool local=false;
        for(;;) {
            step();const auto op=code.byte(pc),length=size(op);
            if(op==0)return;
            if(terminal(op)) {
                const auto key=op<0x50?op-0x30:code.be(pc+1,length-1);
                append(direct,direct_capacity,s.key+key);return;
            }
            if(op>=1&&op<=4) {
                for(unsigned i=0;i<3;++i)s.offset[i]+=std::uint32_t(code.byte(pc+1+i))<<(s.shift&31u);
                s.shift-=op;local=true;pc+=4;continue;
            }
            if(op>=5&&op<=7){pc+=length+code.be(pc+1,length-1);continue;}
            if((op>=9&&op<=11)||(op>=0x60&&op<=0x6b)){key_or_property(pc,s,local,op);continue;}
            if(op>=0x13&&op<=0x1c) {
                // Query0 does not use diagonal split projections. It visits
                // left recursively with a copied box, then right unchanged.
                const auto next=children(code,pc,op);walk(next[0],s,box,depth+1);pc=next[1];continue;
            }
            if(branch(op)) {
                const unsigned axis=op>=0x23?op-0x23:op>=0x20?op-0x20:op-0x10;
                auto right=box;
                if(op>=0x20&&op<=0x22) {
                    // TU15 2E63A1..2E63BB evaluates the right lower bound
                    // before the left upper bound. C1 belongs to the latter.
                    right.lower[axis]=bound(s,axis,code.byte(pc+1));
                    box.upper[axis]=bound(s,axis,code.byte(pc+1)+1);
                } else {
                    box.upper[axis]=bound(s,axis,code.byte(pc+1));
                    right.lower[axis]=bound(s,axis,code.byte(pc+2));
                }
                auto next=children(code,pc,op);
                // 2E643E..2E661D consumes the left child's bound prefix,
                // then the right child's. Their rounded stores update C1.
                bounds(next[0],s,box);bounds(next[1],s,right);
                const auto right_result=classify(right);
                if(right_result==Classification::inside)accept(next[1],s);
                const auto left_result=classify(box);
                if(left_result==Classification::inside)accept(next[0],s);
                if(right_result==Classification::partial) {
                    if(left_result==Classification::partial){walk(next[1],s,right,depth+1);pc=next[0];}
                    else {pc=next[1];box=right;}
                } else if(left_result==Classification::partial)pc=next[0];
                else return;
                continue;
            }
            if(op>=0x26&&op<=0x2b) {
                bounds(pc,s,box);const auto result=classify(box);
                if(result==Classification::outside)return;
                if(result==Classification::inside){accept(pc,s);return;}
                continue;
            }
            throw FormatError("unsupported BSP accelerator traversal state");
        }
    }
};
} // namespace
SourceBspAcceleratorResult source_bsp_accelerator_query0(
    std::span<const std::byte> tree,std::span<const ShaderVector> planes,
    std::vector<std::uint32_t>& direct,std::vector<std::uint32_t>& ranges,
    std::size_t direct_capacity,std::size_t range_capacity) {
    try {
        if(planes.size()>32)throw FormatError("BSP accelerator exceeds original32-plane stack bank");
        if(direct_capacity>0x7fffffffu||range_capacity>0x7fffffffu)
            throw FormatError("BSP accelerator capacity exceeds original low31-bit bank");
        if(direct.size()>direct_capacity||ranges.size()>range_capacity)
            throw FormatError("BSP accelerator input list exceeds source capacity");
        if(ranges.size()%2)throw FormatError("BSP accelerator input range endpoint bank is odd");
        const Bytes raw(tree);raw.require(0,0x30);ShaderVector info;
        for(unsigned i=0;i<4;++i){info[i]=raw.f32(i*4);if(!std::isfinite(info[i]))throw FormatError("nonfinite BSP accelerator header");}
        if(!(info[3]>0))throw FormatError("BSP accelerator scale is not positive");
        const Code code{tree.subspan(0x30)};validate(code);
        Visitor visitor{code};visitor.inverse=inverse_scale(info[3]);
        if(!std::isfinite(visitor.inverse))throw FormatError("BSP accelerator inverse scale overflows");
        visitor.direct=direct;visitor.ranges=ranges;
        visitor.direct_capacity=direct_capacity;visitor.range_capacity=range_capacity;
        visitor.set_planes(planes,info);
        Box box;box.upper.fill(x87_product(visitor.inverse,16777216.f));
        visitor.walk(0,{},box);
        if(visitor.ranges.size()%2)throw FormatError("BSP accelerator produced incomplete range endpoint pair");
        direct=std::move(visitor.direct);ranges=std::move(visitor.ranges);return {true,{}};
    } catch(const FormatError&error) {return {false,error.what()};}
}
SourceBspAcceleratorResult source_bsp_accelerator_sphere(
    std::span<const std::byte> tree,Vec3 center,float radius,
    std::vector<std::uint32_t>& direct,std::vector<std::uint32_t>& ranges,
    std::size_t direct_capacity,std::size_t range_capacity) {
    try {
        if(direct_capacity>0x7fffffffu||range_capacity>0x7fffffffu ||
           direct.size()>direct_capacity||ranges.size()>range_capacity || ranges.size()%2)
            throw FormatError("BSP sphere accelerator input bank is incomplete");
        const Bytes raw(tree);raw.require(0,0x30);ShaderVector info;
        for(unsigned i=0;i<4;++i){info[i]=raw.f32(i*4);if(!std::isfinite(info[i]))throw FormatError("nonfinite BSP sphere accelerator header");}
        if(!(info[3]>0))throw FormatError("BSP sphere accelerator scale is not positive");
        const Code code{tree.subspan(0x30)};validate(code);
        Visitor visitor{code};visitor.inverse=inverse_scale(info[3]);
        if(!std::isfinite(visitor.inverse))throw FormatError("BSP sphere accelerator inverse scale overflows");
        ShaderVector sphere{center.x,center.y,center.z,radius};
        for(unsigned i=0;i<4;++i) {
            if(!std::isfinite(sphere[i]))throw FormatError("nonfinite BSP sphere accelerator query");
            const auto value=i<3?sub(sphere[i],info[i]):sphere[i];sphere[i]=add(value,value);
        }
        visitor.sphere=sphere;visitor.direct=direct;visitor.ranges=ranges;
        visitor.direct_capacity=direct_capacity;visitor.range_capacity=range_capacity;
        Box box;box.upper.fill(x87_product(visitor.inverse,16777216.f));
        visitor.walk(0,{},box);
        if(visitor.ranges.size()%2)throw FormatError("BSP sphere accelerator produced incomplete endpoint pair");
        direct=std::move(visitor.direct);ranges=std::move(visitor.ranges);return {true,{}};
    } catch(const FormatError&error) {return {false,error.what()};}
}
} // namespace halo2
