#include "halo2/sound_object_request.hpp"
#include <algorithm>
#include <bit>
#include <fstream>
#include <iostream>
#include <map>
#include <sstream>

namespace {
using namespace halo2;
using Buffer=std::vector<std::byte>;
void check(bool v,const std::string &why){if(!v)throw std::runtime_error(why);}
std::uint32_t hex(std::istringstream &r){std::uint32_t v;check(bool(r>>std::hex>>v),"Incomplete source sound-owner fixture");return v;}
Buffer bytes(std::istringstream &r){std::string s;check(bool(r>>s)&&s.size()%2==0,"Incomplete source memory");Buffer v;for(std::size_t i=0;i<s.size();i+=2)v.push_back(std::byte(std::stoul(s.substr(i,2),nullptr,16)));return v;}
template<std::size_t N> std::array<std::byte,N> packet(std::istringstream &r){const auto v=bytes(r);check(v.size()==N,"Incorrect source packet extent");std::array<std::byte,N> q;std::copy(v.begin(),v.end(),q.begin());return q;}
std::uint32_t word(std::span<const std::byte> v,std::size_t p,unsigned n=4){check(p<=v.size()&&n<=v.size()-p,"Truncated source operand");std::uint32_t q=0;for(unsigned i=0;i<n;++i)q|=std::to_integer<std::uint32_t>(v[p+i])<<(i*8);return q;}
Vec3 vector(std::span<const std::byte> v){return {std::bit_cast<float>(word(v,0)),std::bit_cast<float>(word(v,4)),std::bit_cast<float>(word(v,8))};}
struct Local {std::uint32_t player,unit;std::int32_t mode;};
struct Case {
  unsigned id;std::string name;std::uint32_t owner,sound;std::uint16_t fpcw;bool expected;
  std::array<std::uint32_t,4> roots;std::array<Local,4> locals;
  std::map<std::uint32_t,Buffer> memory;
  std::array<std::byte,20> definition;std::array<std::byte,92> sound_class;
  std::array<std::byte,40> marker;std::array<std::byte,48> before,after;
  std::vector<SoundObjectRequestStore> stores;
  std::vector<std::pair<std::array<std::byte,12>,std::array<std::byte,8>>> points;
};
struct Compression {std::array<std::byte,12> input;std::uint16_t fpcw;std::uint32_t output;};
struct Fixture {SoundObjectRequestConstants constants;std::vector<Case> cases;std::vector<Compression> compress;};
Fixture load(const char *path) {
  std::ifstream in(path);check(bool(in),"Original sound-owner fixture unavailable");Fixture f;
  for(std::string line;std::getline(in,line);) {
    if(line.empty()||line[0]=='#')continue;
    std::istringstream r(line);std::string kind;r>>kind;
    if(kind=="CONSTANTS")f.constants={hex(r),hex(r),hex(r),hex(r),packet<12>(r)};
    else if(kind=="CASE") {Case c{};r>>c.id>>c.name;c.owner=hex(r);c.sound=hex(r);c.fpcw=std::uint16_t(hex(r));unsigned v;r>>std::dec>>v;c.expected=v;f.cases.push_back(std::move(c));}
    else if(kind=="ROOTS") {for(auto &v:f.cases.back().roots)v=hex(r);}
    else if(kind=="LOCAL") {unsigned v;r>>v;auto p=hex(r),u=hex(r),m=hex(r);f.cases.back().locals.at(v)={p,u,std::bit_cast<std::int32_t>(m)};}
    else if(kind=="DEFINITION") {check(hex(r)==f.cases.back().sound,"Definition identity differs");f.cases.back().definition=packet<20>(r);f.cases.back().sound_class=packet<92>(r);}
    else if(kind=="MEM") {const auto p=hex(r);auto v=bytes(r);check(f.cases.back().memory.emplace(p,std::move(v)).second,"Duplicate source backing");}
    else if(kind=="MARKER")f.cases.back().marker=packet<40>(r);
    else if(kind=="BEFORE")f.cases.back().before=packet<48>(r);
    else if(kind=="AFTER")f.cases.back().after=packet<48>(r);
    else if(kind=="STORE") {auto ip=hex(r);std::size_t p;unsigned n;r>>std::dec>>p>>n;auto before=hex(r),after=hex(r);f.cases.back().stores.push_back({ip,p,n,before,after});}
    else if(kind=="POINT") {auto v=packet<12>(r);auto result=packet<8>(r);f.cases.back().points.emplace_back(v,result);}
    else if(kind=="COMPRESS") {auto input=packet<12>(r);auto cw=std::uint16_t(hex(r));f.compress.push_back({input,cw,hex(r)});}
    else check(kind=="ENDCASE","Unknown sound-owner fixture row");
  }
  return f;
}
std::span<const std::byte> read(const Case &c,std::uint32_t p,std::size_t n) {
  auto it=c.memory.upper_bound(p);
  check(it!=c.memory.begin(),"Missing source backing at "+std::to_string(p));--it;
  const auto offset=std::size_t(p-it->first);
  check(offset<=it->second.size()&&n<=it->second.size()-offset,
        "Missing source backing extent at "+std::to_string(p)+" size"+std::to_string(n));
  return std::span<const std::byte>(it->second).subspan(offset,n);
}
SoundObjectRequestServices services(const Case &c) {
  SoundObjectRequestServices s;
  s.memory={c.roots[0],c.roots[1],c.roots[2],c.roots[3],
    [&](auto p,auto n){return read(c,p,n);}};
  s.associations.sound_definition=[&](auto d){check(d==c.sound,"Unrecorded source definition");return c.definition;};
  s.associations.sound_class=[&](auto i){check(i==std::bit_cast<std::int8_t>(c.definition[2]),"Unrecorded source class");return c.sound_class;};
  s.associations.local_player=[&](auto v){return c.locals.at(v).player;};
  s.associations.player_current_unit=[&](auto p){for(const auto &l:c.locals)if(l.player==p)return l.unit;throw std::runtime_error("Unrecorded original player");};
  s.associations.camera_mode=[&](auto v){return c.locals.at(v).mode;};
  return s;
}
void attached_script_location() {
  constexpr SoundObjectRequestConstants constants{0x3f800000,0xbf800000,0x43ffc000,0x447fe000,{}};
  constexpr std::uint32_t pool_address=0x1000,header_address=0x2000,body_address=0x3000;
  Case c{};
  c.owner=0x00010000;
  c.sound=0x1c02;
  c.fpcw=0x027f;
  c.roots[0]=pool_address;
  for(auto &local:c.locals)local.player=0xffffffffu;
  const auto put=[](auto &data,std::size_t offset,std::uint32_t value,unsigned size=4) {
    for(unsigned i=0;i<size;++i)data[offset+i]=std::byte(value>>(8*i));
  };
  const auto put_float=[&](auto &data,std::size_t offset,float value) {
    put(data,offset,std::bit_cast<std::uint32_t>(value));
  };
  auto &pool=c.memory[pool_address];
  pool.resize(0x48);
  put(pool,0x24,12);
  put(pool,0x38,1);
  put(pool,0x44,header_address);
  auto &header=c.memory[header_address];
  header.resize(12);
  put(header,0,1,2);
  put(header,8,body_address);
  auto &body=c.memory[body_address];
  body.resize(0x300);
  put(body,0x14,0xffffffffu);
  put(body,0x28,8208);
  put(body,0x2c,23,2);
  put(body,0x2e,2,2);
  put_float(body,0x88,1.5f);
  put_float(body,0x8c,-2.f);
  put_float(body,0x90,0.25f);
  put(body,0xb4,0xffffffffu);
  constexpr std::size_t node=0x180,animation=0x240;
  put(body,0x116,node,2);
  put(body,0x12a,animation,2);
  // A rotated node makes the marker's local and world transforms distinguishable.
  put_float(body,node,1.f);
  put_float(body,node+8,1.f);
  put_float(body,node+0x10,-1.f);
  put_float(body,node+0x24,1.f);
  put_float(body,node+0x28,100.f);
  put_float(body,node+0x2c,200.f);
  put_float(body,node+0x30,300.f);
  put(c.definition,0,0x1c02,2);
  c.definition[2]=std::byte{48};
  put(c.sound_class,0xa,0x288,2);
  std::array<std::byte,0x70> marker{};
  put_float(marker,8,1.f);
  put_float(marker,0x2c,2.f);
  put_float(marker,0x30,3.f);
  put_float(marker,0x34,4.f);
  put_float(marker,0x60,999.f);
  auto s=services(c);
  unsigned queries=0;
  s.point_location=[&](Vec3 position) {
    ++queries;
    check(position.x==97.f && position.y==202.f && position.z==304.f,
          "Attached script point query used the wrong marker space");
    std::array<std::byte,8> result{};
    put(result,0,8209);
    put(result,4,24,2);
    put(result,6,2,2);
    return result;
  };
  // 18CEFC outgoing bytes from both original TU1.5 c03_1080_mrs controls.
  std::istringstream root_reference(
      "000800110000803f000000000000c24200004a430000984300fc3f800000c03f000000c00000803e10200000170002000000000000000000000000000000000000000000");
  std::istringstream point_reference(
      "000800110000803f000000000000c24200004a430000984300fc3f800000c03f000000c00000803e11200000180002000000000000000000000000000000000000000000");
  const auto root=source_attached_sound_location_tu15(c.owner,c.sound,marker,1.f,0,constants,c.fpcw,s);
  check(root && root->location==packet<68>(root_reference) && root->marker && queries==0,
      "Original attached root location or retained marker differs");
  put(body,animation+0x7c,0x0e0000c2u);
  const auto point=source_attached_sound_location_tu15(c.owner,c.sound,marker,1.f,0,constants,c.fpcw,s);
  check(point && point->location==packet<68>(point_reference) && point->marker==root->marker && queries==1,
      "Original attached marker location differs");
  auto refreshed=root->location;
  check(source_sound_object_request(c.owner,c.sound,*root->marker,std::span(refreshed).first<48>(),constants,c.fpcw,s) &&
      refreshed==point->location && queries==2,"Retained descriptor did not update all authored location bytes");
  const auto rejected=source_attached_sound_location_tu15(0x00020000,c.sound,marker,1.f,0,constants,c.fpcw,s);
  check(!rejected && queries==2,"Rejected attached owner admitted a spatial request");

  put_float(body,node+4,1.f);
  put_float(body,node+8,0.f);
  put_float(body,node+0x10,0.f);
  put_float(body,node+0x14,1.f);
  put_float(body,node+0x28,140.f);
  put_float(body,node+0x2c,170.f);
  put_float(body,node+0x30,280.f);
  put_float(body,0x88,9.5f);
  put_float(body,0x8c,1.25f);
  put_float(body,0x90,-7.5f);
  s.point_location=[&](Vec3 position) {
    ++queries;
    check(position.x==142.f && position.y==173.f && position.z==284.f,
          "Retained node-local marker did not follow the moved object");
    std::array<std::byte,8> result{};
    put(result,0,8209);
    put(result,4,24,2);
    put(result,6,2,2);
    return result;
  };
  // Captured before original 224040 phase 1 after 18F040/18F1A0 returned.
  std::istringstream moved_reference(
      "000800110000803f0000000000000e4300002d4300008e43ff072080000018410000a03f0000f0c011200000180002000000000000000000000000000000000000000000");
  check(source_sound_object_request(c.owner,c.sound,*root->marker,std::span(refreshed).first<48>(),constants,c.fpcw,s) &&
      refreshed==packet<68>(moved_reference) && queries==3,"Original phase-1 moving descriptor differs");
  std::cout<<"Original attached admission and moving phase-1 descriptor matched all 68 bytes; stale owner rejected\n";
}
void run(const Fixture &f) {
  std::size_t stores=0,positive=0,points=0;
  for(const auto &c:f.cases) {
    auto s=services(c);auto location=c.before;std::vector<SoundObjectRequestStore> observed;
    const auto original_memory=c.memory;
    s.point_location=[&](Vec3 p) {
      check(points<c.points.size(),"Unrecorded source point query");
      const auto &q=c.points[points++];const auto expect=vector(q.first);
      check(std::bit_cast<std::uint32_t>(p.x)==std::bit_cast<std::uint32_t>(expect.x)&&
            std::bit_cast<std::uint32_t>(p.y)==std::bit_cast<std::uint32_t>(expect.y)&&
            std::bit_cast<std::uint32_t>(p.z)==std::bit_cast<std::uint32_t>(expect.z),"Source point-query input differs");
      return q.second;
    };
    const auto result=source_sound_object_request(c.owner,c.sound,c.marker,location,f.constants,c.fpcw,s,
                                                [&](const auto &q){observed.push_back(q);});
    check(result==c.expected,"Original AL differs: "+c.name);
    check(location==c.after,"Full original48-byte location differs: "+c.name);
    check(observed==c.stores,"Ordered original location stores differ: "+c.name);
    check(c.memory==original_memory,"Read-only sound owner modified source memory");
    check(points==c.points.size(),"Missing source point query");points=0;
    positive+=result;stores+=observed.size();
  }
  for(const auto &c:f.compress)check(source_sound_compressed_forward(vector(c.input),f.constants,c.fpcw)==c.output,"Original18A800 output differs");
  // Required ownership can fail only as unavailable, never become an original
  // rejection or a replacement node/velocity. This is a native boundary check.
  auto found=std::find_if(f.cases.begin(),f.cases.end(),[](const auto &c){return c.expected;});
  check(found!=f.cases.end(),"No original positive owner case");
  auto s=services(*found);s.memory.read={};auto location=found->before;bool failed=false;
  try {source_sound_object_request(found->owner,found->sound,found->marker,location,f.constants,found->fpcw,s);}
  catch(const FormatError &){failed=true;}
  check(failed&&location==found->before,"Unavailable object provider fabricated sound admission");
  std::cout<<"Original sound object requests: "<<f.cases.size()<<" cases, "<<positive<<" accepted, "
           <<stores<<" exact ordered stores, "<<f.compress.size()<<" compression controls; missing-owner boundary passed\n";
}
}
int main(int argc,char **argv) {
  if(argc!=2){std::cerr<<"usage: sound_object_request_tests literal-fixtures.tsv | --attached-script\n";return 2;}
  try {
    if(std::string_view(argv[1])=="--attached-script")attached_script_location();
    else run(load(argv[1]));
    return 0;
  }catch(const std::exception &e){std::cerr<<e.what()<<'\n';return 1;}
}
