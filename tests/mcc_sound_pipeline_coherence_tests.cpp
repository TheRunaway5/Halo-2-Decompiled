#include "halo2/cache.hpp"
#include "halo2/content.hpp"
#include "halo2/mcc_runtime_delivery.hpp"
#include "halo2/mcc_sound_timing_reference.hpp"
#include "halo2/mcc_sound_stored_time_reference.hpp"
#include "../src/audio/mcc_sound_stored_time_apply.hpp"
#include "../src/audio/mcc_sound_stored_time_reference_profile.hpp"
#include "../src/audio/mcc_sound_class_qualified.hpp"
#include "../src/audio/mcc_sound_geometry_apply.hpp"
#include "../src/audio/mcc_sound_permutation_time_reference_profile.hpp"
#include "../src/audio/mcc_sound_vanilla_reference_profile.hpp"
#include <openssl/evp.h>
#include <algorithm>
#include <fstream>
#include <iostream>
#include <map>
#include <nlohmann/json.hpp>
using namespace halo2;
using J=nlohmann::json;
unsigned checks{},negatives{};
void check(bool x,const char*m){++checks;if(!x)throw FormatError(m);}
MccSoundVanillaDigest sha(std::span<const std::byte>b){MccSoundVanillaDigest h;unsigned n;check(EVP_Digest(b.data(),b.size(),reinterpret_cast<unsigned char*>(h.data()),&n,EVP_sha256(),nullptr)==1&&n==32,"SHA failed");return h;}
std::string hex(std::span<const std::byte>b){std::string s;for(auto x:b){const auto n=std::to_integer<unsigned>(x);s+="0123456789abcdef"[n>>4];s+="0123456789abcdef"[n&15];}return s;}
void put(std::vector<std::byte>&b,std::size_t p,unsigned x){for(unsigned n=0;n<4;++n)b.at(p+n)=std::byte(x>>(8*n));}
J encode(const MccSoundRuntimePlan&p){J j={{"address",p.address},{"bytes",hex(p.bytes)}};for(const auto&b:p.blocks)j["blocks"].push_back({b.count,b.address});for(const auto&x:p.patches)j["patches"].push_back({x.owner.value,x.source_address,hex(x.before),hex(x.after)});for(const auto&g:p.gestalts)j["gestalts"].push_back({g.owner.value,g.first,g.count});for(const auto&c:p.chunks)j["chunks"].push_back({c.gestalt.value,c.source_address,c.native_address,c.source_index,c.file_offset,c.encoded_bytes,c.decoded_bytes,c.reset_after});for(const auto&s:p.sounds)j["sounds"].push_back({s.sound.value,s.gestalt.value,s.codec.sample_rate,s.codec.encoding,s.codec.compression,unsigned(s.file),s.remastered_index,hex(s.mcc_extension),s.source_root,s.native_root,s.source_flags,s.native_flags});for(const auto&u:p.unused_flag_indices){J users=J::array();for(const auto&x:u.users)users.push_back({x.sound.value,x.mcc_class.value,x.native_class.value,x.class_index,x.mcc_flags,x.native_flags});j["unused"].push_back({u.gestalt.value,u.range_index,u.encoded_index,users});}for(const auto h:p.native_pcm_duration)j["pcm"].push_back(h.value);j["authored_flags"]=bool(p.authored_flags);if(p.authored_flags){for(const auto&c:p.authored_flags->corrections)j["flags"].push_back({c.sound.value,c.gestalt.value,c.source_root,c.source_flags,c.native_before,c.native_after});for(const auto&o:p.authored_flags->owners)j["flag_owners"].push_back({o.gestalt.value,unsigned(o.status),o.reason});}return j;}

int main(int argc,char**argv)try{
 if(argc<2||!*argv[1]||!std::filesystem::exists(argv[1]))return 77;Cache cache(argv[1]);const auto source_sha=sha(cache.source_runtime_cache_bytes());std::optional<MccSoundRuntimePlan>owned;unsigned callbacks{};
 const auto delivery=MccRuntimeCacheDelivery::plan(cache,0x80061000,256u*1024*1024,[&](MccSoundRuntimePlan&&p){++callbacks;check(!owned,"Duplicate nativecapture");owned.emplace(std::move(p));});
 check(owned&&callbacks==1&&delivery.issues().empty(),"Actual qualified delivery did not publish exactly once");
 // The Cache stages facial geometry after class, permutation and stored
 // timing. The intermediate proofs below must see the original DAT offsets.
 const auto& delivered=*owned;
 const auto delivered_json=encode(delivered);
 const auto geometry=plan_mcc_sound_geometry_resources(cache);
 auto final=delivered;
 for(const auto& resource:geometry) {
  const auto owner=std::ranges::find(final.gestalts,resource.gestalt,&MccSoundRuntimeGestalt::owner);
  check(owner!=final.gestalts.end()&&resource.index<owner->count[10],"Missing facial geometry owner");
  const auto row=std::uint64_t(final.blocks[10].address)-final.address+
      (std::uint64_t(owner->first[10])+resource.index)*0x2cu;
  check(Bytes(final.bytes).u32(row+8)==resource.encoded_offset,"Published facial geometry token differs");
  put(final.bytes,row+8,resource.source_file_offset);
 }
 const auto final_json=encode(final);
 auto relocate=[&](unsigned a,std::size_t n){return delivery.runtime_address(a,n);};
 std::map<std::tuple<unsigned,unsigned,unsigned>,MccSoundVanillaPayload>payloads;
 const MccSoundVanillaSource actual{{cache.tags(),[&](auto a,auto n){return cache.read_tag_bytes(a,n);},[&](TagHandle h){return cache.mcc_sound_gestalt_owner(h).handle();},relocate},[&](auto id){return cache.string_id(id);},[&](TagHandle h,unsigned p,unsigned n){const auto key=std::tuple(h.value,p,n);auto i=payloads.find(key);if(i!=payloads.end())return i->second;const auto x=cache.load_sound(h.value,p,n);MccSoundVanillaPayload y{sha(x.data),x.data.size(),x.codec,x.sample_rate,x.channels,x.samples,x.sound_class,{}};for(const auto&c:x.packet_chunks)y.packets.push_back({c.bytes,c.pcm_bytes,c.reset_after});payloads.emplace(key,y);return y;}};
 const auto tags=mcc_sound_reference_detail::raw_globals_namespace(actual,cache.retained_tag_allocations());auto fingerprint=actual;fingerprint.metadata.tags=tags;const auto*matg=cache.find_tag(cache.globals_tag(),tag_groups::globals);check(matg&&tags[matg->handle().index()].address!=matg->address,"Focused fixture did not exercise moved matg");
 const auto class_final=mcc_sound_class_detail::stage(actual.metadata,final);check(class_final.reference.status==MccSoundClassReferenceStatus::AlreadyEquivalent&&class_final.reference.words.size()==48&&encode(class_final.native)==final_json,"Finalclass not exact/idempotent");
 const auto patch=std::ranges::find(final.patches,class_final.reference.owner,&MccSoundRuntimePatch::owner);check(patch!=final.patches.end(),"Missing Legacy patch");const auto at=Bytes(patch->after).u32(4)-final.address;
 auto PS=final;for(const auto&w:class_final.reference.words){check(Bytes(PS.bytes).u32(at+w.class_index*92+w.offset)==w.after_bits,"Class postimage word differs");put(PS.bytes,at+w.class_index*92+w.offset,w.before_bits);}
 unsigned class_bytes{};for(unsigned n=0;n<final.bytes.size();++n)class_bytes+=final.bytes[n]!=PS.bytes[n];check(class_bytes==70,"Classdelta not exact70B");
 auto only=final_json;only["bytes"]=encode(PS)["bytes"];check(only==encode(PS),"Classrollback changed nonbank fields");const auto class_rebuild=mcc_sound_class_detail::stage_qualified(actual.metadata,PS);check(encode(class_rebuild)==final_json,"Independent exactclass staging differs");
 auto CP=final;for(auto&p:CP.patches)if(p.after.size()==20)std::ranges::copy(std::span(p.before).subspan(16,4),p.after.begin()+16);
 auto C=CP;for(const auto&g:C.gestalts){const auto*t=cache.find_tag(g.owner,TagGroup::from_string("ugh!"));check(t,"Missing gestalt");const Bytes root(cache.read_tag_bytes(t->address,120));check(root.u32(48)==g.count[5],"Permutationowner count differs");for(unsigned i=0;i<g.count[5];++i){const auto raw=cache.read_tag_bytes(root.u32(52)+i*16,16);std::ranges::copy(raw.subspan(6,2),C.bytes.begin()+C.blocks[5].address-C.address+(g.first[5]+i)*16+6);}}
 auto B=C;for(const auto&w:class_final.reference.words)put(B.bytes,at+w.class_index*92+w.offset,w.before_bits);auto BS=B;for(unsigned n=0;n<BS.patches.size();++n)if(BS.patches[n].after.size()==20)std::ranges::copy(std::span(final.patches[n].after).subspan(16,4),BS.patches[n].after.begin()+16);
 const auto pproof=mcc_sound_permutation_time_detail::plan_class_qualified(actual,fingerprint,C);const std::map<std::string,unsigned>pc{{"lockout",417},{"01b_spacestation",9714},{"03a_oldmombasa",7719}},sc{{"lockout",1085},{"01b_spacestation",3300},{"03a_oldmombasa",2679}};check(pproof.corrections().size()==pc.at(cache.name()),"Qualifiedpermutation lost mandatory corrections");
 auto wrong_namespace=C;const auto before_wrong=encode(wrong_namespace);bool no{};try{mcc_sound_permutation_time_detail::apply(wrong_namespace,fingerprint.metadata,pproof);}catch(const FormatError&){no=true;}check(no&&encode(wrong_namespace)==before_wrong,"Wrong retained namespace accepted/partially published actualproof");++negatives;
 auto rebuilt=C;mcc_sound_permutation_time_detail::apply(rebuilt,actual.metadata,pproof);check(encode(rebuilt)==encode(CP),"Current namespace permutationpublication differs");
 const auto stored=mcc_sound_stored_time_detail::plan_class_qualified(actual,fingerprint,CP);check(stored.corrections().size()==sc.at(cache.name()),"Qualifiedstored lost mandatory corrections");mcc_sound_stored_time_detail::apply(rebuilt,actual.metadata,stored);check(encode(rebuilt)==final_json,"Class/P/Storedreconstruction not fullplan exact");
 mcc_sound_geometry_detail::apply(rebuilt,geometry);
 check(encode(rebuilt)==delivered_json,"Class, permutation, stored time and geometry reconstruction differs");
 const auto timing=build_mcc_sound_timing_reference(cache,delivered,relocate);const std::map<std::string,std::array<unsigned,4>>counts{{"lockout",{4506,4089,1359,4503}},{"01b_spacestation",{16210,6496,4178,16210}},{"03a_oldmombasa",{13824,6105,3389,13821}}};const auto expected=counts.at(cache.name());check(timing.permutation_references().size()==expected[0]&&timing.stored_references().size()==expected[2]&&timing.bindings().size()==expected[3]&&std::ranges::all_of(timing.owners(),[](const auto&o){return o.status==MccSoundVanillaOwnerStatus::Authenticated;}),"Timingclass-qualified final authority differs");
 const auto old_PS=build_mcc_sound_timing_reference(fingerprint,PS);check(old_PS.permutation_references().size()==expected[0]&&old_PS.stored_references().size()==expected[2]&&old_PS.bindings().size()==expected[3],"Generic PScontract lost because classdomain added");
 // Broad negative and legacy-domain matrix is performed once on the real
 // Lockout source; all3 real maps independently rebuild complete C/P/S.
 if(cache.name()=="lockout"){
  const auto old_B=build_mcc_sound_timing_reference(fingerprint,B),old_BS=build_mcc_sound_timing_reference(fingerprint,BS);check(old_B.permutation_references().size()==expected[1]&&old_BS.permutation_references().size()==expected[1]&&old_B.bindings().size()==expected[3]&&old_BS.bindings().size()==expected[3]&&old_BS.stored_references().size()==expected[2],"Generic B/BScontracts changed");
  // Supply valid geometry so a missing token cannot mask a timing error.
  const auto reject=[&](MccSoundRuntimePlan p){mcc_sound_geometry_detail::apply(p,geometry);const auto before=encode(p);const auto bad=build_mcc_sound_timing_reference(cache,p,relocate);check(bad.bindings().empty()&&bad.stored_references().empty()&&bad.permutation_references().empty()&&std::ranges::any_of(bad.gaps(),[](const auto&g){return g.kind==MccSoundTimingGapKind::InvalidNativeProjection;})&&encode(p)==before,"Strictclassdomain accepted omitted/mixed plan or mutated caller");++negatives;};
  reject(PS);reject(CP);auto CS=final;for(unsigned n=0;n<C.blocks[5].count;++n){const auto k=C.blocks[5].address-C.address+n*16+6;CS.bytes[k]=C.bytes[k];CS.bytes[k+1]=C.bytes[k+1];}reject(CS);auto partial=PS;const auto&w=class_final.reference.words.front();put(partial.bytes,at+w.class_index*92+w.offset,w.after_bits);reject(partial);auto mixed=final;mixed.bytes[at+class_final.reference.words.back().class_index*92+class_final.reference.words.back().offset]^=std::byte{1};reject(mixed);
  const auto atomicP=[&](auto mutate){auto target=C;auto callback_source=actual.metadata;unsigned reads{};const auto rawread=callback_source.read;callback_source.read=[&](unsigned a,std::size_t n){if(++reads==2)throw FormatError("injected Psource failure");return rawread(a,n);};mutate(target);const auto before=encode(target);bool rejected{};try{mcc_sound_permutation_time_detail::apply(target,callback_source,pproof);}catch(const FormatError&){rejected=true;}check(rejected&&encode(target)==before,"Ppublication failure changed nativeplan");++negatives;};atomicP([](auto&){});
  auto broken=C;broken.bytes.back()^=std::byte{1};const auto broken_before=encode(broken);no=false;try{mcc_sound_permutation_time_detail::apply(broken,actual.metadata,pproof);}catch(const FormatError&){no=true;}check(no&&encode(broken)==broken_before,"Late completePguard failed atomicity");++negatives;
  auto target=CP;auto fail=actual.metadata;const auto read=fail.read;unsigned reads{};fail.read=[&](unsigned a,std::size_t n){if(++reads==2)throw FormatError("injected Ssource failure");return read(a,n);};const auto before=encode(target);no=false;try{mcc_sound_stored_time_detail::apply(target,fail,stored);}catch(const FormatError&){no=true;}check(no&&encode(target)==before,"Storedsource failure partially published");++negatives;
  auto custom=actual.metadata;auto custom_tags=std::vector<Tag>(custom.tags.begin(),custom.tags.end());const auto cls=std::ranges::find(custom_tags,class_final.reference.owner,&Tag::handle);check(cls!=custom_tags.end(),"Customcontrol owner missing");cls->name="custom\\modified_classes";custom.tags=custom_tags;unsigned published{};no=false;try{const auto p=mcc_sound_class_detail::stage_qualified(custom,PS);++published;(void)p;}catch(const FormatError&){no=true;}check(no&&!published&&encode(PS)==only,"Unrecognizedclass source published or modified caller");++negatives;
  custom=actual.metadata;custom_tags.assign(custom.tags.begin(),custom.tags.end());auto foreign_matg=std::ranges::find(custom_tags,cache.globals_tag(),&Tag::handle);check(foreign_matg!=custom_tags.end(),"Foreignnamespace control missing globals");foreign_matg->datum^=0x10000u;custom.tags=custom_tags;no=false;try{(void)mcc_sound_class_detail::stage_qualified(custom,PS);}catch(const FormatError&){no=true;}check(no,"Foreignfullsalt matg classnamespace accepted");++negatives;
 }
 check(encode(final)==final_json&&encode(delivered)==delivered_json&&sha(cache.source_runtime_cache_bytes())==source_sha,"Coherent tests changed ownedfinal/rawCache");
 J out{{"map",cache.name()},{"checks",checks},{"negatives",negatives},{"moved_matg",true},{"class_words",48},{"class_bytes_only",class_bytes},{"current_namespace_publication",true},{"retained_namespace_publication_rejected",true},{"wholeplan_CPS_exact",true},{"generic_PS_preserved",true},{"generic_B_BS_matrix",cache.name()=="lockout"},{"permutation_corrections",pproof.corrections().size()},{"stored_corrections",stored.corrections().size()},{"permutation_catalog",timing.permutation_references().size()},{"stored_catalog",timing.stored_references().size()},{"encoded_bindings",timing.bindings().size()},{"raw_Cache_unchanged",true}};if(argc>2)std::ofstream(argv[2])<<out.dump(2)<<'\n';std::cout<<out.dump()<<'\n';
}catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}
