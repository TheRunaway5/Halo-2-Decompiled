#include "halo2/source_runtime_host_physical_memory.hpp"
#include "halo2/detail/source_model_writes.hpp"
#include <array>
#include <fstream>
#include <iostream>
#include <sstream>
#include <stdexcept>

using namespace halo2;
namespace {
void check(bool value,const char *message){if(!value)throw std::runtime_error(message);}
bool host_writable(std::uint64_t address){
  std::ifstream maps("/proc/self/maps");std::string line;
  while(std::getline(maps,line)){
    std::istringstream row(line);std::string range,permissions;row>>range>>permissions;
    const auto split=range.find('-');
    if(split!=std::string::npos && address>=std::stoull(range.substr(0,split),nullptr,16) &&
       address<std::stoull(range.substr(split+1),nullptr,16))return permissions.size()>1 && permissions[1]=='w';
  }
  throw std::runtime_error("Native physical mapping is unavailable");
}
void large(){
  SourceRuntimeMemory memory;constexpr auto resident=20u*1024u*1024u;
  memory.reserve(0x20000000u,resident,4096,"actual live source data");
  std::array<std::byte,4096> page;
  for(std::uint32_t at=0;at<resident;at+=page.size()){
    for(unsigned i=0;i<page.size();++i){auto v=(at+i)*0x9e3779b9u;v^=v>>16;page[i]=std::byte(v>>24);}
    memory.commit(0x20000000u+at,page);
  }
  std::cout<<"Ready: actual 20 MiB nonuniform source data committed\n";
  SourceRuntimeHostPhysicalMemory physical(memory);
  constexpr std::uint32_t extent=0x30e4000u;
  const auto base=physical.allocate({extent,0x61000u,0x61000u+extent-1u,4096,4});
  check(base==0x80061000u,"Original physical first-fit token differs");
  const auto bytes=memory.view(base,extent);
  for(auto byte:bytes)check(byte==std::byte{},"Fresh physical allocation is not zero-filled");
  memory.write(base+extent-1,std::array{std::byte{0xa7}});
  check(memory.view(base+extent-1,1)[0]==std::byte{0xa7},"Physical last-byte access changed");
  std::cout<<"PASS original-size physical allocation with existing live source data\n";
}
void protection(){
  SourceRuntimeMemory memory;SourceRuntimeHostPhysicalMemory physical(memory);
  const auto base=physical.allocate({0x3000,0x61000,0x63fff,4096,4});
  const auto native=memory.native_address(base,0x3000);
  check(native.value%4096==0,"Source physical bytes are copied away from actual host pages");
  check(host_writable(native.value),"Fresh physical mapping is not writable");
  physical.protect(base+0xfff,2,2);
  check(!host_writable(native.value) && !host_writable(native.value+4096),
        "Physical protection misses actual source backing pages");
  bool rejected=false;try{memory.mutable_view(base+0x1000,1);}catch(const std::exception&){rejected=true;}
  check(rejected,"Read-only physical bytes accepted a mutable view");
  physical.protect(base,0x2000,4);
  check(host_writable(native.value) && host_writable(native.value+4096),"Physical unprotection differs");
  std::cout<<"PASS actual physical/native address and page protection identity\n";
}
void model_writes_on_physical_pages(){
  SourceRuntimeMemory bank;
  SourceRuntimeHostPhysicalMemory first(bank),second(bank);
  const auto a=first.allocate({0x2000,0x2f31000,0x2f32fff,4096,4});
  const auto b=second.allocate({0x2000,0x2f35000,0x2f36fff,4096,4});
  check(a==0x82f31000u && b==0x82f35000u,"Model physical allocation tokens differ");
  SourceRuntimeWriteSerial serial(bank,SourceRuntimeWriteSerial::Visibility::CallBoundary);
  const std::array word{std::byte{0x51},std::byte{0x42},std::byte{0x33},std::byte{0x24}};
  const SourceRuntimeNativeWriteRange record{a+3,0xa5},crossing{b+0xffc,8};
  // Orientation writes cover private stack residue and a physical pair
  // of vectors. No part of the transaction may escape on a refused tail.
  constexpr auto local=0x600e8000u;
  bank.mount(local,std::vector<std::byte>(0x100),SourceRuntimeMemory::Access::ReadWrite,"scratch");
  const std::array mixed{SourceRuntimeNativeWriteRange{local,0x44},record,crossing};
  const auto check_mixed=[&](bool valid) {
    const auto before=serial.load();
    {
      using Window=SourceRuntimeNativeWriteWindow;
      Window window(bank,mixed,serial,{},Window::PinPhysicalPages{});
      check(bool(window)==valid,"Mixed stack and physical window policy differs");
      check(window.store(local,word)==valid && window.store(record.address,word)==valid &&
            window.store(crossing.address+4,word)==valid,"Mixed permissions were split");
      check(!window.store(local+0x42,word),"Mixed window crossed a checked extent");
    }
    check(serial.load()==before+(valid?3:0),"Mixed window store count differs");
  };
  check_mixed(true);
  {
    SourceRuntimeNativeWriteWindow ordinary(bank,std::span(&record,1),serial);
    check(!ordinary,"An ordinary window bypassed physical protection");
  }
  const auto permitted=[&](SourceRuntimeNativeWriteRange range){
    const auto before=serial.load();
    const auto last=range.address+std::uint32_t(range.bytes)-4;
    model_writes::Counts counts;
    {
      model_writes::Scope scope;
      scope.borrow(bank,range,serial,nullptr,counts);
      check(counts.windows==1 && !counts.refusals,"Writable physical model range refused");
      check(scope.store(range.address,word) && scope.store(last,word),"Physical model write left its window");
      check(bank.view(range.address,4)[0]==word[0] && bank.view(last,4)[3]==word[3],
            "Native model writes did not reach live physical bytes");
    }
    check(counts.stores==2 && serial.load()==before+2,"Physical model store count differs");
  };
  const auto denied=[&](SourceRuntimeNativeWriteRange range){
    const auto before=serial.load();
    model_writes::Counts counts;
    model_writes::Scope scope;
    scope.borrow(bank,range,serial,nullptr,counts);
    check(counts.refusals==1 && !counts.windows,"Unsafe physical model range admitted");
    check(!scope.store(range.address,word) && serial.load()==before,"Refused model range performed a write");
  };
  permitted(record);
  permitted(crossing);
  denied({a+0x1ffc,8}); // An owned first word cannot authorize an unbacked tail.
  second.protect(b+0x1000,1,2);
  check_mixed(false);
  denied(crossing);
  denied({b+0x1000,4});
  permitted(record);
  second.protect(b+0x1000,1,4);
  first.protect(a,1,2);
  check_mixed(false);
  denied(record);
  permitted(crossing);
  first.protect(a,1,4);
  check_mixed(true);
  permitted(record);

  // Neither a third-party observer nor an unrelated guard may be bypassed
  // by physical admission. Only the ordinary fallback should call it.
  unsigned calls{};
  const auto callback=[&](std::uint32_t at,std::size_t n){
    check(at==record.address && n==word.size(),"Physical admission invoked a callback for the whole range");
    ++calls;
  };
  const auto fallback=[&]{
    const auto before=serial.load();
    calls=0;
    denied(record);
    check(!calls,"Refused model borrow invoked an ordinary callback");
    bank.write(record.address,word);
    check(calls==1 && serial.load()==before+1,"Physical fallback lost a callback or write");
  };
  source_runtime_register_write_observer(bank,&calls,callback);
  fallback();
  source_runtime_unregister_write_observer(bank,&calls);
  source_runtime_register_write_guard(bank,&calls,callback);
  fallback();
  source_runtime_unregister_write_guard(bank,&calls);
  {
    SourceRuntimeWriteSerial every_store(bank);
    check_mixed(false);
    denied(record);
  }
  permitted(record);
  std::cout<<"PASS checked physical model windows, multiple owners, protection and observer fallback\n";
}
}
int main(int argc,char **argv)try{
  std::cout<<std::unitbuf;
#if !defined(__linux__)
  return 77;
#endif
  check(argc==2,"Select large or protection physical backing case");
  if(std::string_view(argv[1])=="large")large();else{
    check(std::string_view(argv[1])=="protection","Unknown physical backing case");
    protection();
    model_writes_on_physical_pages();
  }
  return 0;
}catch(const std::exception &error){std::cerr<<error.what()<<'\n';return 1;}
