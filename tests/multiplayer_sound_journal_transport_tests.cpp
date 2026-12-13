// Declared TU1.5 audio requests through the production snapshot codec and
// acknowledged delta stream. Sound selection and mixing run on the client.
#include "../src/network/multiplayer_network.cpp"
#include "halo2/source_execution_calls.hpp"
#include "multiplayer_sound_request_fixture.hpp"
#include <fstream>
#include <nlohmann/json.hpp>

using namespace halo2;
namespace {
void check(bool condition,const char *message) {
  if(!condition)throw FormatError(message);
}
void rejects(auto call) {
  try {call();} catch(const FormatError &) {return;}
  throw FormatError("Malformed native sound snapshot was accepted");
}
Packet encode(const MultiplayerState &state,unsigned version=native_multiplayer_protocol,
              SnapshotBodyLayout *layout=nullptr) {
  Packet bytes;encode_state(bytes,state,{},layout,version);return bytes;
}
MultiplayerState decode(const Packet &bytes,unsigned version=native_multiplayer_protocol) {
  Reader r{bytes};auto state=decode_state(r,{},version);r.end();return state;
}
MultiplayerSoundEventTu15 sound(unsigned index,bool spatial=true) {
  MultiplayerSoundEventTu15 event{};
  event.serial=0x100000000ull+index;event.tick=index;event.sound=0x12340000u+index;
  const auto word=[&](unsigned at,std::uint32_t value) {
    for(unsigned i=0;i<4;++i)event.raw[at+i]=std::byte(value>>(8*i));
  };
  word(0,spatial?5:0x40d);word(0x10,std::bit_cast<std::uint32_t>(1.f));word(0x14,std::bit_cast<std::uint32_t>(-2.5f));
  if(spatial) {
    event.raw[15]=std::byte{1};
    word(0x18,std::bit_cast<std::uint32_t>(float(index)+.125f));
    word(0x1c,0x80000000u);word(0x20,std::bit_cast<std::uint32_t>(-3.75f));
    word(0x28,std::bit_cast<std::uint32_t>(2.125f));
  } else {
    word(0x50,0xabcd0007u);word(0x9c,0x00040002u);
  }
  return event;
}
}
int main(int argc,char **argv)try {
  MultiplayerState state;state.tick=100;state.devices.tick=state.tick;
  state.source_game_type=2;state.source_engine=2;state.source_round_lifecycle_available=true;
  state.round_phase=1;state.round_index=0;state.round_countdown=0;
  const auto empty=state;
  check(argc==2,"Supply the captured multiplayer sound requests");
  const auto fixture=nlohmann::json::parse(std::ifstream(argv[1]));
  unsigned calls{};
  for(const auto &entry:fixture.at("cases")) {
    auto captured=empty;
    for(const auto &request:entry.at("requests")) {
      if(request.at("name").get<std::string>().starts_with("sound_remastered\\"))continue;
      const auto payload=multiplayer_sound_payload_tu15(test::sound_request_bytes(request.at("request_hex").get<std::string>()));
      check(payload.has_value(),"Dropped captured Classic world request");
      captured.source_sound_events.push_back({++calls,captured.tick,request.at("sound").get<std::uint32_t>(),*payload});
    }
    check(decode(encode(captured)).source_sound_events==captured.source_sound_events,
        "Live snapshot codec changed a captured Classic request");
  }
  check(calls==16,"Incomplete Classic request coverage");
  state.source_sound_events={sound(1),sound(2,false)};
  for(unsigned version=110;version<125;++version) {
    const auto old=encode(state,version);
    check(old==encode(empty,version) && decode(old,version).source_sound_events.empty(),
          "World audio changed a legacy snapshot");
  }
  auto old_header=header(snapshot);old_header[4]=std::byte{124};old_header[5]=std::byte{};
  rejects([&]{Reader r{old_header};(void)r.type();});
  const auto bytes=encode(state,125);
  const auto restored=decode(bytes,125);
  check(restored.source_sound_events==state.source_sound_events && encode(restored,125)==bytes,
        "World audio request bits or serials changed in transit");
  check(source_execution_state_result(state)!=source_execution_state_result(empty),
        "Complete state seal omitted world audio");
  rejects([&]{decode(bytes,124);});
  rejects([&]{decode(encode(state,124),125);});
  const auto count=encode(empty,124).size();
  check(bytes.at(count)==std::byte{2} && encode(empty,125).size()==count+1,
        "Unexpected sound journal extent");
  auto malformed=bytes;malformed[count]=std::byte(multiplayer_sound_event_capacity+1);
  rejects([&]{decode(malformed,125);});
  malformed=bytes;malformed.pop_back();rejects([&]{decode(malformed,125);});
  const auto first=count+1;
  malformed=bytes;std::fill_n(malformed.begin()+first,8,std::byte{});
  rejects([&]{decode(malformed,125);});
  malformed=bytes;std::fill_n(malformed.begin()+first+12,4,std::byte{0xff});
  rejects([&]{decode(malformed,125);});
  // A present zero must be rejected even if the reconstructed payload
  // would be identical to a valid, canonical request.
  auto one=state;one.source_sound_events.resize(1);malformed=encode(one,125);
  malformed.at(first+16+4)|=std::byte{0x80};put(malformed,0,4);
  rejects([&]{decode(malformed,125);});
  auto bad=state;bad.source_sound_events.back().serial=bad.source_sound_events.front().serial;
  rejects([&]{encode(bad);});
  bad=state;bad.source_sound_events.back().tick=state.tick+1;rejects([&]{encode(bad);});
  bad=state;bad.source_sound_events.front().raw[0x70]=std::byte{1};rejects([&]{encode(bad);});

  state.source_sound_events.clear();
  for(unsigned i=1;i<=multiplayer_sound_event_capacity;++i)state.source_sound_events.push_back(sound(i));
  bad=state;bad.source_sound_events.push_back(sound(multiplayer_sound_event_capacity+1));
  rejects([&]{encode(bad);});
  SnapshotStreamSender sender(1292,80);SnapshotStreamReceiver receiver(1292);
  MultiplayerSoundCursorTu15 cursor;
  std::vector<Packet> dropped;
  for(unsigned sequence=1;sequence<=4;++sequence) {
    if(sequence>1) {
      state.source_sound_events.erase(state.source_sound_events.begin());
      state.source_sound_events.push_back(sound(multiplayer_sound_event_capacity+sequence-1));
      ++state.tick;state.devices.tick=state.tick;
    }
    SnapshotBodyLayout layout;const auto body=encode(state,native_multiplayer_protocol,&layout);
    check(body.size()-encode(empty).size()<multiplayer_sound_event_capacity*72,
          "Sparse world audio requests exceeded the expected body extent");
    const auto now=std::uint64_t(sequence)*1000;
    const SnapshotStreamSender::Frame frame{body,layout.floats,layout.anchor_offsets,layout.anchor_keys,
        layout.poses,state.tick,sequence,now,{},{},{}};
    const auto emission=sender.encode(frame);
    check(emission && emission->emitted,"Sound journal stream omitted a publication");
    if(sequence==2){dropped=emission->packets;continue;}
    if(sequence==4)check(emission->packets.size()==1,"One new sound retransmitted the retained bank");
    bool delivered{};
    for(auto it=emission->packets.rbegin();it!=emission->packets.rend();++it) {
      bool failed{};auto got=receiver.push(*it,now,failed);check(!failed,"Sound journal stream refused a fragment");
      if(!got)continue;
      const auto received=decode(got->body);
      check(received.source_sound_events==state.source_sound_events,
            "Delta delivery changed or lost a retained sound request");
      const auto pending=cursor.consume(received.source_sound_events);
      check(pending.size()==(sequence==1?0u:sequence==3?2u:1u) && !cursor.missing_prefix &&
            cursor.consume(received.source_sound_events).empty(),
            "Join, loss or repeated snapshot delivered a sound more or less than once");
      check(receiver.commit(got->sequence),"Sound journal delivery did not commit");delivered=true;
    }
    check(delivered,"Sound journal never completed");
    if(sequence==3)for(const auto &packet:dropped) {
      bool failed{};check(!receiver.push(packet,now,failed) && !failed,"Late sound history replaced current requests");
    }
    sender.ack(receiver.ack(),now+1);
  }
  std::cout<<"PASS TU1.5 sound journal snapshot, legacy versions, malformed input and delta recovery\n";
  return 0;
}catch(const std::exception &error){std::cerr<<error.what()<<'\n';return 1;}
