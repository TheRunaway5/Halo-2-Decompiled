#include "halo2/native_tu15_object_detachment.hpp"
#include "halo2/native_tu15_object_spatial_packet.hpp"
#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <stdexcept>
#include <vector>

namespace {
using namespace halo2;
using Word=std::uint32_t;
constexpr Word none=~0u,object=0x82a30000u,first=0xff120000u;
constexpr Word globals=0x4ec000u,root=0x1191u,outer=0x2020u,inner=0x2220u;
constexpr Word heads=0x3007u,head=0x3109u,outer_rows=0x4100u;
constexpr Word objects=0x7000u,headers=0x7805u,body=0x8123u,child=0x8801u;
constexpr Word attachment_pool=0x9800u,attachment=0x9a01u;
enum class Operation { packet, packet_store, copy, update, remove, detach, tree };
enum class Step { read,write,observe,bytes,source,key,head,unlink,erase,children,complete };
struct Stop {};
struct Event {
    Step step;
    Word at,width,value,before,site;
    bool operator==(const Event&) const=default;
};
Word decode(std::span<const std::byte> bytes) {
    Word out{};
    for(unsigned i=0;i<bytes.size();++i)out|=std::to_integer<Word>(bytes[i])<<(i*8);
    return out;
}

// Both lanes agree about which reads can have side effects. Only one
// publishes the page table. Revoke a page after a callback or write to
// catch cached pointers which outlive a single original scalar operand.
struct Bank final:SourcePhysicsContactMemory {
    SourceDirectPageIndex pages;
    std::array<std::byte,65536> storage{};
    mutable std::vector<Event> events;
    mutable Word reads{};
    Word eligible{},failure{},seed{},rows{},input{};
    NativeTu15ObjectSpatialPacketData packet{};
    NativeTu15SpatialRemovalStats removal{};
    NativeTu15ObjectSpatialPacketStats spatial{};
    NativeTu15ObjectDetachmentStats detach{};
    NativeTu15PhysicsFrameFp fp{};
    bool stopped{};
    explicit Bank(bool direct) {
        if(direct)direct_pages_=&pages;
        pages.blocks[0]=std::make_unique<SourceDirectPageIndex::Block>();
        pages.blocks[1]=std::make_unique<SourceDirectPageIndex::Block>();
    }
    static Word offset(Word at) {
        if((at&~4095u)==globals)return 0xf000u+(at&4095u);
        if(at>=0xf000u)throw std::runtime_error("Unexpected spatial address");
        return at;
    }
    void put(Word at,Word value,unsigned width=4) {
        for(unsigned i=0;i<width;++i)storage.at(offset(at+i))=std::byte(value>>(i*8));
    }
    void map(Word mask) {
        eligible=mask;
        for(Word i=0;i<16;++i) {
            auto& page=i==15?(*pages.blocks[1])[0xec]:(*pages.blocks[0])[i];
            page.bytes=(mask&(1u<<i))?storage.data()+i*4096:nullptr;
        }
    }
    void event(Step step,Word at=0,Word width=0,Word value=0,Word before=0,Word site=0) const {
        events.push_back({step,at,width,value,before,site});
        if(events.size()==failure)throw Stop{};
    }
    void read(Word at,std::span<std::byte> dest) const override {
        ++reads;
        if(!(eligible&(1u<<(offset(at)>>12))) || dest.size()>4096-(at&4095u))
            event(Step::read,at,Word(dest.size()));
        for(unsigned i=0;i<dest.size();++i)dest[i]=storage.at(offset(at+i));
    }
    void write(Word at,std::span<const std::byte> bytes) override {
        event(Step::write,at,Word(bytes.size()),decode(bytes));
        for(unsigned i=0;i<bytes.size();++i)storage.at(offset(at+i))=bytes[i];
        if(seed&1)map(eligible&~((1u<<(input>>12))|(1u<<(at>>12))|(1u<<(body>>12))));
    }
    void pool(Word base,Word entries,Word stride,Word count) {
        put(base+0x24,stride);
        put(base+0x2a,(seed&2)?8:0,1);
        put(base+0x34,count);
        put(base+0x38,count);
        put(base+0x3c,count);
        put(base+0x44,entries);
        put(base+0x48,base+0x100);
        put(base+0x100,(1u<<count)-1u);
        for(Word i=0;i<count;++i)put(entries+i*stride,0x9001u+i,2);
    }
    void setup(Word n) {
        seed=n;
        constexpr Word masks[]{0xffff,0xffff,0xffdf,0xffef,0xfdff,0xfffb,0x7eff,0};
        map(masks[(n>>2)%std::size(masks)]);
        // The matched row and source can be misaligned, split across
        // pages or overlap in either direction.
        rows=(n&4)?0x5fd1u:0x5103u;
        const auto destination=rows+32u+12u;
        input=std::array{0xb03du,0xbffeu,destination-4u,destination+1u}[n%4];
        pool(outer,outer_rows,12,2);
        pool(inner,rows,32,3);
        for(const auto partition:{root,0x4ecbe0u}) {
            put(partition,heads);put(partition+4,inner);put(partition+8,outer);
        }
        put(head,first);put(heads,0x90010000u);put(heads+4,0x90030002u);
        put(outer_rows+4,0);put(outer_rows+8,first+1u);
        put(outer_rows+16,1);put(outer_rows+20,none);
        // A stale generation shares this object's low slot.
        put(rows+4,object^0x10000u);put(rows+8,0x90020001u);
        put(rows+36,object);put(rows+40,none);
        put(rows+68,object);put(rows+72,none);
        for(unsigned i=0;i<20;++i) {
            put(rows+44u+i,i+1,1);
            if(input>=0xb000)put(input+i,0x92+i,1);
        }
        put(0x4ecbdcu,attachment_pool);put(attachment_pool+0x44,attachment);
        put(attachment+2,(n&8)?8:10,1);put(attachment+0x10,first);
        put(0x4ecbd0u,objects);put(objects+0x44,headers);
        put(headers+8,body);put(headers+20,child);
        put(body+4,0x80500250u);put(body+12,none);put(body+16,object+1);
        put(child+12,none);put(child+16,none);
        put(body+0x11c,8,2);put(body+0x11e,0x190,2);put(body+0x194,object);
        put(body+0xaa,(n&4)?11:0,1);
        put(body+0x10a,4,1);put(body+0x348,8,1);put(body+0x12c,2);
        put(body+0x40,0x11223344);put(body+0x44,0xff8000ff);
        put(body+0x48,0x80000000);put(body+0x4c,0x12345678);
    }
    void run(Operation operation,Word fault) {
        failure=fault;
        try {
            SourcePhysicsContactRecordObserver observe;
            if(!(seed&32))observe=[&](const SourcePhysicsContactRecordStore& e) {
                event(Step::observe,e.address,Word(e.written.size()),decode(e.written),decode(e.before),e.instruction);
                if(seed&16) {
                    map(0);
                    put(body+0x44,0x12340000u+Word(events.size()));
                }
            };
            const auto size=[&] {
                event(Step::bytes);
                return std::array{0u,19u,20u,17u}[(seed>>1)%4];
            };
            const auto key=[&]{event(Step::key);return object;};
            switch(operation) {
            case Operation::packet:
                packet=native_tu15_build_object_spatial_packet(*this,object,&spatial);
                break;
            case Operation::packet_store:
                native_tu15_write_object_spatial_packet(*this,object,body+0x40,observe,&spatial);
                break;
            case Operation::copy: {
                const auto match=native_tu15_update_spatial_record(*this,heads,object,inner,
                    {size,[&]{event(Step::source);return input;}},observe,&spatial);
                if(match!=rows+32u)throw std::runtime_error("Selected the stale spatial row");
                break;
            }
            case Operation::update:
                native_tu15_update_object_spatial_chain(*this,root,first,input,{key,size},observe,&spatial);
                break;
            case Operation::remove: {
                unsigned count{};
                native_tu15_remove_spatial_chain(*this,root,
                    NativeTu15SpatialRemovalParameters{key,[&]{event(Step::head);return head+4u*count++;}},
                    observe,&removal);
                if(count!=2 || removal.inner_deletions!=2)throw std::runtime_error("Lost spatial removal");
                break;
            }
            case Operation::detach:
                native_tu15_detach_light_attachment(*this,object,observe,&removal);
                break;
            case Operation::tree: {
                NativeTu15ObjectDetachmentServices services;
                services.detach_attachment=[&](Word value,auto&) {
                    event(Step::unlink,value);
                    put(body+0x194,value+1);
                    if(seed&1)map(0);
                };
                services.delete_attachment=[&](Word value,auto&) {
                    event(Step::erase,value);
                    if(value!=object+1)throw std::runtime_error("Descriptor failed to reload");
                };
                services.detach_children=[&](Word owner,Word unlink,Word remove,auto&) {
                    event(Step::children,owner,unlink,remove);
                };
                native_tu15_detach_object_tree(*this,{object,1,1,0,1},fp,services,observe,&detach);
                if(detach.objects!=2 || detach.attachment_deletes!=1)
                    throw std::runtime_error("Lost spatial descendant");
                break;
            }
            }
            event(Step::complete);
        } catch(Stop&) {stopped=true;}
    }
    auto counts() const {
        return std::array{spatial.flag_queries,spatial.packets,spatial.chain_updates,spatial.chain_rows,
            spatial.record_searches,spatial.searched_rows,spatial.matched_rows,spatial.missing_rows,
            spatial.word_copies,spatial.byte_copies,spatial.zero_copies,removal.calls,removal.outer_rows,
            removal.inner_rows,removal.outer_deletions,removal.inner_deletions,removal.head_clears,
            removal.attachment_calls,removal.inactive_attachments,removal.attachment_flag_clears,
            detach.calls,detach.objects,detach.guard_skips,detach.descriptor_queries,
            detach.attachment_detaches,detach.attachment_deletes,detach.children_detaches,
            detach.recursions,detach.sibling_steps,detach.unbound_services};
    }
};
}

int main() try {
    unsigned checks{},faults{},saved{};
    for(const auto operation:{Operation::packet,Operation::packet_store,Operation::copy,
            Operation::update,Operation::remove,Operation::detach,Operation::tree}) {
        unsigned bypassed{};
        for(unsigned n=0;n<64;++n) {
            const auto compare=[&](unsigned fault) {
                Bank reference(false),direct(true);
                reference.setup(n);direct.setup(n);
                reference.run(operation,fault);direct.run(operation,fault);
                if(direct.events!=reference.events || direct.stopped!=bool(fault) ||
                   direct.stopped!=reference.stopped || direct.storage!=reference.storage ||
                   direct.packet.bytes!=reference.packet.bytes || direct.counts()!=reference.counts() ||
                   direct.reads>reference.reads || direct.eligible!=reference.eligible) {
                    std::cerr<<"op="<<int(operation)<<" case="<<n<<" failure="<<fault<<'\n';
                    throw std::runtime_error("Direct spatial page execution changed the original prefix");
                }
                bypassed+=reference.reads-direct.reads;
                ++checks;
                if(fault)++faults;
                return reference.events.size()-1;
            };
            const auto events=compare(0);
            for(unsigned i=1;i<=events;++i)compare(i);
        }
        if(!bypassed)throw std::runtime_error("No direct reads exercised for spatial operation");
        saved+=bypassed;
    }
    std::cout<<checks<<" spatial comparisons, "<<faults<<" ordered faults and "
             <<saved<<" direct page reads passed\n";
} catch(const std::exception& e) {
    std::cerr<<e.what()<<'\n';
    return 1;
}
