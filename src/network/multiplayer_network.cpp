#include <cstdlib>
#include <cstdio>
#include "network/multiplayer_host_continuation_data.hpp"
#include "network/source_shadow_cut_data.hpp"
#include "halo2/source_admitted_camera.hpp"
#include "halo2/native_player_profile.hpp"
#include "halo2/native_request_protocol.hpp"
#include "halo2/lan_admission.hpp"
#include "halo2/lan_packet_auth.hpp"
#include "halo2/source_world_pose_wire.hpp"
#include "halo2/source_decal_frame_wire_tu15.hpp"
#include "halo2/source_object_loop_emitter_wire_tu15.hpp"
#include "halo2/multiplayer_sound_journal_tu15.hpp"
#include "halo2/multiplayer_object_runtime.hpp"
#include "halo2/multiplayer_theater.hpp"
#include "halo2/theater_film.hpp"
#include <zlib.h>
#include "halo2/source_camera.hpp"
#include "halo2/source_match_authority.hpp"
#include "halo2/source_authority_binding.hpp"
#include "halo2/source_authority_delta.hpp"
#include "halo2/source_player_departure.hpp"
#include "source_membership_validation.hpp"
#include "halo2/native_grenade_wire.hpp"
#include "halo2/snapshot_stream.hpp"
#include "halo2/system_link_state.hpp"
#include "halo2/online_postgame.hpp"
#include "halo2/nonhost_motion_adoption.hpp"
#include "halo2/multiplayer_object_runtime.hpp"
#include <openssl/rand.h>
#include <algorithm>
#include <array>
#include <bit>
#include <chrono>
#include <cmath>
#include <cstring>
#include <fstream>
#include <iostream>
#include <random>
#include <set>
#include <vector>
#include <thread>
#include <limits>
#include <mutex>
#include <deque>
#include <type_traits>
#include <openssl/sha.h>
#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
#else
#include <arpa/inet.h>
#include <fcntl.h>
#include <netdb.h>
#include <sys/socket.h>
#include <unistd.h>
#endif
namespace halo2 {
namespace {
constexpr unsigned packet_limit = 1400;
// Species-aware consumers are required even though the complete profile was
// already carried: older clients render every received participant as Spartan.
constexpr unsigned protocol_version = native_multiplayer_protocol;
constexpr unsigned parent_frame_pose_protocol = 117;
constexpr unsigned ordinary_player_camera_protocol = 120;
constexpr unsigned player_world_model_protocol = 122;
// This is the native port's transport, not the Xbox System Link wire format.
// Keep every datagram below the existing limit and publish complete snapshots
// atomically instead of omitting state to fit a single datagram.
constexpr unsigned snapshot_header = 35;
constexpr unsigned snapshot_chunk = packet_limit - snapshot_header - LanPacketAuth::overhead;
// Detached corpses share the source's2048-object lifetime pool. Wider native
// fragment headers retain complete banks across respawns and repeated deaths.
constexpr unsigned snapshot_limit = 8*1024*1024;
// Ordinary broadcasts use the acknowledged delta stream (Rust netcode): this
// native header (magic, version, type, nonce, cookie) precedes each payload.
constexpr unsigned delta_header = 23;
constexpr unsigned delta_chunk = packet_limit - delta_header - 8 - LanPacketAuth::overhead;
// Wire bytes outside each payload for budget accounting: native header,
// established compact authentication and UDP/IPv4.
constexpr unsigned delta_overhead = delta_header + LanPacketAuth::compact_overhead + 28;
void validate_objective_presentation(const SourceObjectivePresentationTu15& value,std::int32_t engine) {
  if(value.waypoints.size()>64 || value.goals.size()>18 ||
      ((engine!=1 && engine!=9) && (!value.waypoints.empty() || !value.goals.empty())))
    throw FormatError("Invalid original objective presentation owner/capacity");
  for(const auto& waypoint:value.waypoints) {
    const auto count=Bytes(waypoint.bytes).u32(0x44);
    if(count>2 || waypoint.bytes[2]!=std::byte{} || waypoint.bytes[3]!=std::byte{} ||
        std::any_of(waypoint.bytes.begin()+0x48+std::ptrdiff_t(count)*0x24,waypoint.bytes.end(),[](auto b){return b!=std::byte{};}))
      throw FormatError("Original waypoint contains absent regions or undefined caller bytes");
  }
  for(const auto& goal:value.goals) {
    if(goal.designator < -9 || goal.designator>8 || goal.shader==null_datum ||
        !std::isfinite(goal.radius) || goal.radius<0 || goal.radius>1e6f ||
        !std::isfinite(goal.distance_scale) || goal.distance_scale<=0 || goal.distance_scale>1e6f)
      throw FormatError("Invalid authored objective goal");
    for(const auto v:{goal.center,goal.color})for(float f:{v.x,v.y,v.z})if(!std::isfinite(f) || std::abs(f)>1e6f)
      throw FormatError("Invalid authored objective goal vector");
  }
}
enum Type : unsigned {
  hello = 1,
  input = 2,
  snapshot = 3,
  leave = 4,
  reject = 5,
  session_query = 6,
  session_info = 7,
  admission_challenge = 8,
  admission_request = 9,
  secure_hello = 10,
  secure_query = 15,
  // 11-13 are ONLINE common-cut, snapshot-candidate and survivor controls
  // sharing this header; the delta stream uses the next free kind.
  system_link_publication = 16,
  system_link_ack = 17,
  source_shadow_transport = 18,
  team_change_request = 19,
  team_change_result = 20,
  snapshot_delta = 14
};
constexpr unsigned session_header=31,session_chunk=packet_limit-session_header-LanPacketAuth::overhead;
constexpr unsigned session_limit=65536;
using Packet = std::vector<std::byte>;
using Clock = std::chrono::steady_clock;
#ifdef _WIN32
using Socket = SOCKET;
constexpr auto invalid_socket = INVALID_SOCKET;
void close_socket(Socket s) { closesocket(s); }
#else
using Socket = int;
constexpr auto invalid_socket = -1;
void close_socket(Socket s) { close(s); }
#endif
struct Udp {
  Socket fd = invalid_socket;
  std::shared_ptr<MultiplayerDatagrams> relay;
  explicit Udp(std::shared_ptr<MultiplayerDatagrams> transport) : relay(std::move(transport)) {}
  explicit Udp(unsigned port) {
    if (port > 65535)
      throw FormatError("Invalid LAN port");
#ifdef _WIN32
    static const bool started = [] {
      WSADATA data;
      return WSAStartup(MAKEWORD(2, 2), &data) == 0;
    }();
    if (!started)
      throw FormatError("Could not initialize Winsock");
#endif
    fd = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (fd == invalid_socket)
      throw FormatError("Could not create LAN UDP socket");
    // Full source-world snapshots can exceed the platform's small default
    // queue before the receiver reassembles them. Reserve bounded queue space;
    // operating systems may clamp this request to their configured cap.
    const int receive_buffer=int(snapshot_limit*2u);
    if(setsockopt(fd,SOL_SOCKET,SO_RCVBUF,reinterpret_cast<const char*>(&receive_buffer),sizeof(receive_buffer))!=0) {
      close_socket(fd);fd=invalid_socket;
      throw FormatError("Could not reserve LAN snapshot receive buffer");
    }
    sockaddr_in at{};
    at.sin_family = AF_INET;
    at.sin_addr.s_addr = htonl(INADDR_ANY);
    at.sin_port = htons(port);
    if (bind(fd, reinterpret_cast<sockaddr *>(&at), sizeof(at)) != 0) {
      close_socket(fd);
      fd = invalid_socket;
      throw FormatError("Could not bind LAN port " + std::to_string(port));
    }
#ifdef _WIN32
    u_long mode = 1;
    ioctlsocket(fd, FIONBIO, &mode);
#else
    fcntl(fd, F_SETFL, fcntl(fd, F_GETFL, 0) | O_NONBLOCK);
#endif
  }
  ~Udp() {
    if (fd != invalid_socket)
      close_socket(fd);
  }
  void send(const Packet &p, const sockaddr_in &to) {
    if (relay) { relay->send(p, ntohl(to.sin_addr.s_addr)-1); return; }
    sendto(fd, reinterpret_cast<const char *>(p.data()), int(p.size()), 0,
           reinterpret_cast<const sockaddr *>(&to), sizeof(to));
  }
  bool receive(Packet &p, sockaddr_in &from) {
    if (relay) {
      unsigned peer{}; if (!relay->receive(p, peer)) return false;
      from={}; from.sin_family=AF_INET; from.sin_addr.s_addr=htonl(peer+1); return true;
    }
    p.resize(packet_limit + 1);
#ifdef _WIN32
    int size = sizeof(from);
#else
    socklen_t size = sizeof(from);
#endif
    const auto n =
        recvfrom(fd, reinterpret_cast<char *>(p.data()), int(p.size()), 0,
                 reinterpret_cast<sockaddr *>(&from), &size);
    if (n <= 0)
      return false;
    p.resize(n);
    return true;
  }
  unsigned port() const {
    if (relay) return 0;
    sockaddr_in at{};
#ifdef _WIN32
    int size = sizeof(at);
#else
    socklen_t size = sizeof(at);
#endif
    if (getsockname(fd, reinterpret_cast<sockaddr *>(&at), &size))
      throw FormatError("Could not read LAN port");
    return ntohs(at.sin_port);
  }
};
bool same(sockaddr_in a, sockaddr_in b) {
  return a.sin_addr.s_addr == b.sin_addr.s_addr && a.sin_port == b.sin_port;
}
std::uint64_t random_id() {
  std::random_device random;
  return (std::uint64_t(random()) << 32) | random();
}
std::uint64_t random_cookie(){std::uint64_t value{};while(!value)value=random_id();return value;}
void put(Packet &p, std::uint64_t n, unsigned bytes) {
  for (unsigned i = 0; i < bytes; ++i)
    p.push_back(std::byte(n >> (8 * i)));
}
// Schema hints recorded while a snapshot body is serialized: float offsets
// (coded as numeric residuals) and keyed list/entry anchors (re-aligning the
// baseline after variable-length changes). Null outside that window.
struct SnapshotBodyLayout {
  std::vector<std::uint32_t> floats,anchor_offsets;
  std::vector<std::uint64_t> anchor_keys;
  std::optional<std::pair<std::size_t,std::size_t>> poses;
};
thread_local SnapshotBodyLayout *body_layout=nullptr;
void put_float(Packet &p, float f) {
  if(body_layout)body_layout->floats.push_back(std::uint32_t(p.size()));
  put(p, std::bit_cast<std::uint32_t>(f), 4);
}
enum class Anchor : std::uint64_t {
  player=1,weapon,vehicle,projectile,prop_removal,prop_region,device,device_event,rumble,grenade,
  detonation,impact,melee,damage_effect,engine_event,weapon_effect,damage_voice,corpse,scene_root,
  dynamic_object,contrail,source_bound,decal_frame,decal_record,decal_allocation,decal_head,
  object_loop_emitters,object_loop_emitter,physics_impulse,gameplay_fade,gameplay_fade_frame,weapon_zoom_audio,
  source_sound_journal,source_sound_event
};
void anchor(const Packet &p,Anchor section,std::uint64_t id=0xffffffffu) {
  if(!body_layout)return;
  body_layout->anchor_offsets.push_back(std::uint32_t(p.size()));
  body_layout->anchor_keys.push_back((std::uint64_t(section)<<40)|(id&0xffffffffffu));
}
std::uint64_t stream_milliseconds() {
  return std::uint64_t(std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now().time_since_epoch()).count());
}
Packet header(Type t) {
  Packet p;
  put(p, 0x324e3248, 4);
  put(p, protocol_version, 2);
  put(p, t, 1);
  return p;
}
struct Reader {
  const Packet &p;
  std::size_t at{};
  std::uint64_t get(unsigned n) {
    if (n > 8 || at + n > p.size())
      throw FormatError("Truncated LAN packet");
    std::uint64_t v = 0;
    for (unsigned i = 0; i < n; ++i)
      v |= std::uint64_t(std::to_integer<unsigned>(p[at++])) << (8 * i);
    return v;
  }
  int integer() { return std::bit_cast<std::int32_t>(std::uint32_t(get(4))); }
  float real() {
    const float f = std::bit_cast<float>(std::uint32_t(get(4)));
    if (!std::isfinite(f))
      throw FormatError("Non-finite LAN value");
    return f;
  }
  Type type() {
    if (p.size() > packet_limit || get(4) != 0x324e3248 || get(2) != protocol_version)
      throw FormatError("Unknown LAN protocol");
    return Type(get(1));
  }
  void end() {
    if (at != p.size())
      throw FormatError("Trailing LAN packet data");
  }
};
bool newer(std::uint32_t a, std::uint32_t b) {
  return std::bit_cast<std::int32_t>(a - b) > 0;
}
// Preflight one complete reserved group before feeding unchanged packets into
// the ordinary decoder. A partial group cannot advance the receive baseline.
std::vector<std::span<const std::byte>> candidate_packets(std::span<const std::byte> archive,
    std::uint64_t nonce,std::uint64_t cookie,std::uint32_t previous){
  std::size_t at{};
  const auto read=[&](unsigned n){
    if(n>8||at>archive.size()||n>archive.size()-at)throw FormatError("Truncated candidate packet archive");
    std::uint64_t value{};for(unsigned i=0;i<n;++i)value|=std::uint64_t(std::to_integer<unsigned>(archive[at++]))<<(8*i);
    return value;
  };
  if(archive.size()>9ull*1024*1024||read(4)!=0x31534348u||read(2)!=1)throw FormatError("Invalid candidate packet archive");
  const auto count=unsigned(read(2));
  if(!count||count>(snapshot_limit+snapshot_chunk-1)/snapshot_chunk)throw FormatError("Invalid candidate fragment count");
  std::vector<std::span<const std::byte>> result(count);
  std::uint32_t selected{};unsigned extent{};
  for(unsigned i=0;i<count;++i){
    const auto bytes=read(2);
    if(bytes<snapshot_header||bytes>packet_limit||at>archive.size()||bytes>archive.size()-at)
      throw FormatError("Invalid archived native packet extent");
    const auto packet=archive.subspan(at,bytes);at+=bytes;
    Packet copy(packet.begin(),packet.end());Reader native{copy};
    if(native.type()!=snapshot||native.get(8)!=nonce||native.get(8)!=cookie)throw FormatError("Candidate has a foreign native connection");
    const auto sequence=std::uint32_t(native.get(4));const auto index=unsigned(native.get(2));
    const auto fragments=unsigned(native.get(2)),total=unsigned(native.get(4));
    if(!total||total>snapshot_limit||fragments!=count||count!=(total+snapshot_chunk-1)/snapshot_chunk||index>=count||
        packet.size()-native.at!=std::min(snapshot_chunk,total-index*snapshot_chunk)||!newer(sequence,previous)||
        (i&&(sequence!=selected||total!=extent))||!result[index].empty())
      throw FormatError("Candidate is not one complete future native snapshot");
    selected=sequence;extent=total;result[index]=packet;
  }
  if(at!=archive.size())throw FormatError("Trailing candidate packet archive data");
  return result;
}
Packet encode_session_variant(const UiVariant &variant,std::string_view map={}) {
  if(variant.name.size()>1024 || variant.values.size()>4096)
    throw FormatError("Native session configuration exceeds its transport bounds");
  Packet out;put(out,variant.name.size(),2);
  for(unsigned char c:variant.name)put(out,c,1);
  put(out,variant.engine,4);put(out,variant.values.size(),4);
  for(const auto &[parameter,value]:variant.values) {
    put(out,parameter,4);put(out,std::uint32_t(value),4);
  }
  put(out,variant.source_settings.has_value(),1);
  if(variant.source_settings) {
    if(!source_game_variant_valid(source_game_variant(variant)))throw FormatError("Invalid hopper option buffer");
    for(auto byte:variant.source_settings->bytes)put(out,byte,1);
  }
  if(map.size()>128 || map.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789_-")!=std::string::npos)throw FormatError("Invalid native session scenario leaf");
  put(out,map.size(),1);for(unsigned char c:map)put(out,c,1);
  return out;
}
UiVariant decode_session_variant(const Packet &bytes,std::string* scenario=nullptr) {
  Reader r{bytes};const auto length=r.get(2);
  if(length>1024)throw FormatError("Native session title exceeds its transport bounds");
  UiVariant out;out.name.clear();
  for(unsigned n=0;n<length;++n)out.name.push_back(char(r.get(1)));
  const auto engine=r.get(4),count=r.get(4);
  if(engine>std::numeric_limits<unsigned>::max() || count>4096)
    throw FormatError("Invalid native session configuration");
  out.engine=unsigned(engine);
  for(unsigned n=0;n<count;++n) {
    const auto parameter=unsigned(r.get(4));const auto value=r.integer();
    out.values.append(parameter,value);
  }
  const auto full_settings=r.get(1);
  if(full_settings>1)throw FormatError("Invalid hopper option presence");
  if(full_settings) {
    out.source_settings.emplace();
    for(auto &byte:out.source_settings->bytes)byte=std::uint8_t(r.get(1));
    if(!source_game_variant_valid(source_game_variant(out)))throw FormatError("Invalid hopper option buffer");
  }
  const auto map_size=r.get(1);std::string map;for(unsigned i=0;i<map_size;++i)map+=char(r.get(1));
  if(map.size()>128 || map.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789_-")!=std::string::npos)throw FormatError("Invalid native session scenario leaf");
  if(scenario)*scenario=std::move(map);r.end();return out;
}
// Bounded authenticated session publication, independent of gameplay snapshots.
// A revision is acknowledged only after complete decoding (and, for results,
// independent comparison with the final native gameplay snapshot).
constexpr unsigned link_limit=128*1024,link_chunk=snapshot_chunk-5;
void encode_profile(Packet&,const std::optional<SourcePlayerConfiguration>&);
std::optional<SourcePlayerConfiguration> decode_profile(Reader&);
Packet encode_link_state(const SystemLinkState& state) {
  Packet p;put(p,unsigned(state.phase),1);put(p,state.generation,4);put(p,state.fingerprint,8);
  put(p,state.active_players,2);put(p,std::uint32_t(state.countdown),4);
  put(p,unsigned(state.netcode_mode),1);put(p,state.available_team_mask,1);
  if(state.map.empty() || state.map.size()>128 || state.map.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789_-")!=std::string::npos)
    throw FormatError("Invalid System Link scenario leaf");
  put(p,state.map.size(),1);for(unsigned char c:state.map)put(p,c,1);
  const auto variant=encode_session_variant(state.variant);put(p,variant.size(),4);p.insert(p.end(),variant.begin(),variant.end());
  if(state.roster.size()>16 || state.report.size()>vista_pcr_source_size)throw FormatError("System Link publication exceeds native capacity");
  put(p,state.roster.size(),1);
  for(const auto& row:state.roster) {
    if(row.slot>=16 || row.peer>=16 || row.team < -1 || row.team>7 || row.name.empty() || row.name.size()>255)
      throw FormatError("Invalid retained System Link participant");
    put(p,row.slot,1);put(p,row.peer,1);put(p,std::uint8_t(row.team),1);put(p,row.guest,1);
    for(auto b:row.identity)p.push_back(b);
    put(p,row.name.size(),1);for(unsigned char c:row.name)put(p,c,1);
    encode_profile(p,state.profiles[row.slot]);
  }
  put(p,state.report.size(),4);p.insert(p.end(),state.report.begin(),state.report.end());
  if(p.size()>link_limit)throw FormatError("System Link publication is too large");
  return p;
}
SystemLinkState decode_link_state(const Packet& p,std::uint32_t revision) {
  Reader r{p};SystemLinkState out;out.revision=revision;
  const auto phase=r.get(1);if(phase>unsigned(SystemLinkPhase::starting))throw FormatError("Invalid System Link phase");
  out.phase=SystemLinkPhase(phase);out.generation=r.get(4);out.fingerprint=r.get(8);out.active_players=r.get(2);out.countdown=r.integer();if(out.countdown < -1 || out.countdown>10)throw FormatError("Invalid native lobby countdown");
  const auto mode=netcode_mode_from_wire(unsigned(r.get(1)));if(!mode)throw FormatError("Invalid System Link netcode mode");
  out.netcode_mode=*mode;out.available_team_mask=r.get(1);
  const auto length=r.get(1);for(unsigned i=0;i<length;++i)out.map+=char(r.get(1));
  const auto size=r.get(4);if(size>session_limit || size>p.size()-r.at)throw FormatError("Invalid System Link variant extent");
  Packet variant(p.begin()+r.at,p.begin()+r.at+size);r.at+=size;out.variant=decode_session_variant(variant);
  const auto count=r.get(1);if(count>16)throw FormatError("Invalid System Link roster extent");
  unsigned mask{};std::set<std::array<std::byte,8>> identities;
  for(unsigned i=0;i<count;++i) {
    OnlineAdmission row;row.slot=r.get(1);row.peer=r.get(1);row.team=std::bit_cast<std::int8_t>(std::uint8_t(r.get(1)));
    const auto guest=r.get(1);if(guest>1)throw FormatError("Invalid System Link guest flag");row.guest=guest;
    for(auto& b:row.identity)b=std::byte(r.get(1));
    const auto name_size=r.get(1);for(unsigned n=0;n<name_size;++n)row.name+=char(r.get(1));
    if(row.slot>=16 || (mask&(1u<<row.slot)) || !identities.insert(row.identity).second ||
        std::ranges::all_of(row.identity,[](auto b){return b==std::byte{};}))throw FormatError("Repeated System Link participant identity");
    out.profiles[row.slot]=decode_profile(r);
    if(!out.profiles[row.slot] || native_player_configuration_name(*out.profiles[row.slot])!=row.name)throw FormatError("System Link profile differs from actual admission");
    mask|=1u<<row.slot;out.roster.push_back(std::move(row));
  }
  const auto report_size=r.get(4);if(report_size>vista_pcr_source_size || report_size>p.size()-r.at)throw FormatError("Invalid System Link report extent");
  out.report.assign(p.begin()+r.at,p.begin()+r.at+report_size);r.at+=report_size;r.end();
  if(!out.generation || out.active_players&~mask ||
      ((out.phase==SystemLinkPhase::reviewing || out.phase==SystemLinkPhase::postgame) && report_size!=vista_pcr_source_size))
    throw FormatError("Incomplete System Link publication");
  (void)encode_link_state(out);return out;
}
LanAdmission::Endpoint admission_endpoint(const sockaddr_in &from){
  LanAdmission::Endpoint result;std::memcpy(result.data(),&from.sin_addr.s_addr,4);
  std::memcpy(result.data()+4,&from.sin_port,2);return result;
}
Packet admission_envelope(const Packet &request,const LanAdmission::Cookie &cookie){
  auto packet=header(admission_request);
  for(auto b:cookie)put(packet,b,1);
  packet.insert(packet.end(),request.begin(),request.end());return packet;
}
LanPacketAuth::Context lan_handshake_context(std::uint64_t nonce,std::uint64_t fingerprint,
    std::span<const unsigned char,6> destination) {
  LanPacketAuth::Context result{};
  for(unsigned i=0;i<2;++i)result[i]=protocol_version>>(8*i);
  for(unsigned i=0;i<8;++i){result[2+i]=nonce>>(8*i);result[10+i]=fingerprint>>(8*i);}
  std::copy(destination.begin(),destination.end(),result.begin()+18);return result;
}
LanSessionDescription query_session(Udp &udp,sockaddr_in host,std::chrono::milliseconds timeout,const LanPacketAuth::Key *expected=nullptr) {
  if(timeout<=std::chrono::milliseconds::zero() || timeout>std::chrono::seconds(30))
    throw FormatError("Invalid native session query timeout");
  const auto nonce=random_id();const auto deadline=Clock::now()+timeout;
  auto next=Clock::now();std::uint64_t fingerprint{};unsigned total{},count{},received{};
  std::vector<Packet> fragments;std::vector<bool> present;
  LanAdmission::Cookie admission{};
  LanPacketAuth authentication;LanPacketAuth::Session session;
  const auto destination=admission_endpoint(host);
  if(!udp.relay){if(!expected)throw FormatError("Raw session query requires the independently exchanged host key");
    authentication.bind(session,*expected,false,lan_handshake_context(nonce,0,destination));}
  while(Clock::now()<deadline) {
    if(Clock::now()>=next) {
      auto request=header(session_query);put(request,nonce,8);
      if(!udp.relay){auto secured=header(secure_query);put(secured,nonce,8);put(secured,0,8);
        for(auto b:destination)put(secured,b,1);for(auto b:authentication.public_key())put(secured,b,1);
        secured.insert(secured.end(),request.begin(),request.end());request=std::move(secured);}
      udp.send(udp.relay?request:admission_envelope(request,admission),host);
      next=Clock::now()+std::chrono::milliseconds(250);
    }
    Packet p;sockaddr_in from{};
    for(unsigned packets=0;packets<256 && udp.receive(p,from);++packets) {
      if(!same(from,host))continue;
      bool authenticated=udp.relay!=nullptr;
      if(!udp.relay&&LanPacketAuth::packet(p)){if(!authentication.open(p,session,true))continue;authenticated=true;}
      Reader r{p};Type type;
      try{type=r.type();if(r.get(8)!=nonce)continue;}catch(const FormatError &){continue;}
      if(type==admission_challenge&&!udp.relay){
        if(p.size()!=31)continue;
        for(auto &b:admission)b=r.get(1);
        next=Clock::now();continue;
      }
      if(!authenticated)continue;
      if(type==reject) {
        std::string reason;while(r.at<p.size())reason.push_back(char(r.get(1)));
        throw FormatError("Native session query rejected: "+reason);
      }
      if(type!=session_info)continue;
      const auto identity=r.get(8);const auto index=unsigned(r.get(2));
      const auto parts=unsigned(r.get(2)),bytes=unsigned(r.get(4));
      if(!bytes || bytes>session_limit || parts!=(bytes+session_chunk-1)/session_chunk ||
          index>=parts || p.size()-r.at!=std::min(session_chunk,bytes-index*session_chunk))
        throw FormatError("Malformed native session fragment");
      if(fragments.empty()) {
        fingerprint=identity;total=bytes;count=parts;fragments.resize(parts);present.resize(parts);
      } else if(fingerprint!=identity || total!=bytes || count!=parts)
        throw FormatError("Native session configuration changed during its query");
      Packet payload(p.begin()+r.at,p.end());
      if(present[index]) {
        if(fragments[index]!=payload)throw FormatError("Conflicting native session fragments");
      }else {fragments[index]=std::move(payload);present[index]=true;++received;}
      if(received==count) {
        Packet body;body.reserve(total);
        for(const auto &fragment:fragments)body.insert(body.end(),fragment.begin(),fragment.end());
        LanSessionDescription description;description.fingerprint=fingerprint;description.variant=decode_session_variant(body,&description.map);return description;
      }
    }
    std::this_thread::sleep_for(std::chrono::milliseconds(2));
  }
  throw FormatError("Timed out reading the host's native session configuration");
}
void encode_profile(Packet& packet,const std::optional<SourcePlayerConfiguration>& profile) {
  put(packet,profile.has_value(),1);
  if(profile)for(auto byte:*profile)put(packet,byte,1);
}
std::optional<SourcePlayerConfiguration> decode_profile(Reader& reader) {
  const auto present=reader.get(1);
  if(present>1)throw FormatError("Invalid native profile presence byte");
  if(!present)return std::nullopt;
  SourcePlayerConfiguration profile;for(auto& byte:profile)byte=reader.get(1);
  return profile;
}
// Native host-input delivery counters, not original game action state. Repeat
// them in every newer packet so a real short press survives packet loss and
// latest-continuous-input coalescing. Source action admission remains unchanged.
using PressSerials=std::array<std::uint32_t,10>;
using InteractionDurations=std::array<std::uint16_t,2>;
using VehicleIntent=std::optional<SourcePlayerActionTarget>;
void encode_vehicle_intent(Packet &p,const VehicleIntent &intent) {
  put(p,intent.has_value(),1);
  if(intent) {put(p,std::uint16_t(intent->action),2);put(p,std::uint16_t(intent->index),2);put(p,intent->object,4);}
}
VehicleIntent native_vehicle_intent(const std::optional<NativeVehicleIntent> &value) {
  if(!value)return std::nullopt;
  SourcePlayerActionTarget target;
  target.action=value->action;target.index=value->index;target.object=value->object;
  return target;
}
struct WireControl {Controls control;PressSerials presses{};InteractionDurations completed{};VehicleIntent completed_vehicle;};
std::uint16_t control_flags(const Controls &c) {
  return std::uint16_t(c.jump | (c.crouch << 1) | (c.fire << 2) | (c.reload << 3) | (c.grenade << 4) | (c.pickup << 5) |
      (c.dual_wield << 6) | (c.switch_weapon << 7) | (c.fire_secondary << 8) | (c.melee << 9) | (c.switch_grenade << 10));
}
void encode_control(Packet &p, const Controls &c,const PressSerials &presses,
    const InteractionDurations &completed,const VehicleIntent &completed_vehicle) {
  put_float(p, c.forward);
  put_float(p, c.right);
  put_float(p, c.yaw);
  put_float(p, c.pitch);
  put(p, control_flags(c), 2);
  put(p,std::uint16_t(c.zoom),2);put(p,c.zoom_reset_serial,4);
  put(p,c.pickup_milliseconds,2);put(p,c.dual_wield_milliseconds,2);
  for(auto duration:completed)put(p,duration,2);
  for(auto serial:presses)put(p,serial,4);
  encode_vehicle_intent(p,c.vehicle_interaction_target);
  encode_vehicle_intent(p,completed_vehicle);
}
// Protocol 113 motion block: flags (bit0 present, bit1 grounded, bit2
// crouching), then age, 3 x i24 position and 3 x i16 velocity; absent is 0.
void encode_motion(Packet &p,const std::optional<NativeMotionReport> &m) {
  if(!m){put(p,0,1);return;}
  put(p,1u|(m->grounded?2u:0u)|(m->crouching?4u:0u),1);put(p,m->baseline_age,1);
  for(const auto value:m->position) {
    if(value<-native_motion_position_limit-1||value>native_motion_position_limit)
      throw FormatError("Motion position exceeds its 24-bit wire range");
    put(p,std::uint32_t(value)&0xffffffu,3);
  }
  for(const auto value:m->velocity)put(p,std::uint16_t(value),2);
}
bool same_real(float a,float b){return std::bit_cast<std::uint32_t>(a)==std::bit_cast<std::uint32_t>(b);}
// Item 5 repeat of one view: changed held fields relative to the next newer
// input (mask forward, right, yaw, pitch, flags, zoom). Motion travels only
// with the newest input.
void encode_repeat(Packet &p,const NativeRedundantControl &older,const NativeRedundantControl &newer) {
  const unsigned mask=(!same_real(older.forward,newer.forward)?1u:0u)|(!same_real(older.right,newer.right)?2u:0u)|
      (!same_real(older.yaw,newer.yaw)?4u:0u)|(!same_real(older.pitch,newer.pitch)?8u:0u)|
      (older.flags!=newer.flags?16u:0u)|(older.zoom!=newer.zoom?32u:0u);
  put(p,mask,1);
  if(mask&1)put_float(p,older.forward);
  if(mask&2)put_float(p,older.right);
  if(mask&4)put_float(p,older.yaw);
  if(mask&8)put_float(p,older.pitch);
  if(mask&16)put(p,older.flags,2);
  if(mask&32)put(p,std::uint16_t(older.zoom),2);
}
// Typed field adaptation only: the complete untrusted request was decoded in
// Rust. Native object legality and accepted sequence/seat ownership stay below.
WireControl native_control(const NativeInputControl &value) {
  WireControl wire;auto &c=wire.control;
  c.forward=value.forward;c.right=value.right;c.yaw=value.yaw;c.pitch=value.pitch;
  const auto flags=value.flags;
  c.jump = flags & 1;
  c.crouch = flags & 2;
  c.fire = flags & 4;
  c.reload = flags & 8;
  c.grenade = flags & 16;
  c.pickup=flags&32;c.dual_wield=flags&64;c.switch_weapon=flags&128;c.fire_secondary=flags&256;c.melee=flags&512;c.switch_grenade=flags&1024;
  c.zoom=value.zoom;c.zoom_reset_serial=value.zoom_reset_serial;
  c.pickup_milliseconds=value.pickup_milliseconds;c.dual_wield_milliseconds=value.dual_wield_milliseconds;
  wire.completed=value.completed;wire.presses=value.presses;
  c.vehicle_interaction_target=native_vehicle_intent(value.vehicle);
  wire.completed_vehicle=native_vehicle_intent(value.completed_vehicle);
  return wire;
}
void encode_fp_channel(Packet &p,const FirstPersonChannelState &s) {
  put(p,s.graph,4);put(p,s.animation_identifier,4);put(p,s.delay,1);put(p,s.flags,1);
  put(p,s.options,2);put(p,s.events,2);put(p,s.future_events,2);
  put_float(p,s.rate);put_float(p,s.frame);put(p,s.activity,4);put(p,std::uint16_t(s.fire_ticks),2);
}
FirstPersonChannelState decode_fp_channel(Reader &r) {
  FirstPersonChannelState s;
  s.graph=r.get(4);s.animation_identifier=r.get(4);s.delay=r.get(1);s.flags=r.get(1);
  s.options=r.get(2);s.events=r.get(2);s.future_events=r.get(2);
  s.rate=r.real();s.frame=r.real();s.activity=r.get(4);
  s.fire_ticks=std::bit_cast<std::int16_t>(std::uint16_t(r.get(2)));
  return s;
}
void encode_devices(Packet&p,const SourceDeviceWorldSnapshot&s,std::uint32_t tick){
  validate_source_device_world_snapshot(s);
  if(std::uint32_t(s.tick)!=tick)throw FormatError("native device bank belongs to a different snapshot tick");
  put(p,s.tick,8);put(p,s.groups.size(),4);
  const auto group=[&](const SourceDeviceGroup&g){put_float(p,g.value);put(p,g.flags,2);};
  for(const auto&g:s.groups)group(g);
  put(p,s.owners.size(),2);
  for(const auto&entry:s.owners){const auto&o=entry.state;
    anchor(p,Anchor::device,o.handle);
    put(p,entry.definition,4);put(p,o.handle,4);put(p,o.placement,4);put(p,o.created_tick,8);
    for(float f:{o.motion.position,o.motion.position_velocity,o.motion.power,o.motion.power_velocity})put_float(p,f);
    put(p,o.motion.flags,4);put(p,std::uint16_t(o.motion.delay_ticks),2);put(p,o.control_flags,4);
    put(p,o.door.flags,4);put(p,std::bit_cast<std::uint32_t>(o.door.open_ticks),4);
    group(o.private_power);group(o.private_position);
    put_float(p,o.root.scale);
    for(const auto&axis:o.root.basis)for(float f:{axis.x,axis.y,axis.z})put_float(p,f);
    for(float f:{o.root.position.x,o.root.position.y,o.root.position.z})put_float(p,f);
    put(p,unsigned(o.bsp_hidden)|(unsigned(o.visible)<<1),1);
  }
}
SourceDeviceWorldSnapshot decode_devices(Reader&r,std::uint32_t tick){
  SourceDeviceWorldSnapshot s;s.tick=r.get(8);
  if(std::uint32_t(s.tick)!=tick)throw FormatError("native device bank belongs to a different snapshot tick");
  const auto groups=r.get(4);if(groups>65536)throw FormatError("native device group capacity exceeded");
  const auto group=[&](){const auto value=r.real();return SourceDeviceGroup{value,std::uint16_t(r.get(2))};};
  for(unsigned i=0;i<groups;++i)s.groups.push_back(group());
  const auto owners=r.get(2);if(owners>2048)throw FormatError("native device owner capacity exceeded");
  for(unsigned i=0;i<owners;++i){
    SourceDeviceWorldSnapshot::Owner entry;auto&o=entry.state;
    entry.definition=r.get(4);o.handle=r.get(4);o.placement=r.get(4);o.created_tick=r.get(8);
    o.motion.position=r.real();o.motion.position_velocity=r.real();o.motion.power=r.real();o.motion.power_velocity=r.real();
    o.motion.flags=r.get(4);o.motion.delay_ticks=std::bit_cast<std::int16_t>(std::uint16_t(r.get(2)));o.control_flags=r.get(4);
    o.door.flags=r.get(4);o.door.open_ticks=std::bit_cast<std::int32_t>(std::uint32_t(r.get(4)));
    o.private_power=group();o.private_position=group();o.root.scale=r.real();
    for(auto&axis:o.root.basis)axis={r.real(),r.real(),r.real()};
    o.root.position={r.real(),r.real(),r.real()};
    const auto flags=r.get(1);if(flags&~3u)throw FormatError("invalid native device visibility flags");
    o.bsp_hidden=flags&1u;o.visible=flags&2u;s.owners.push_back(entry);
  }
  validate_source_device_world_snapshot(s);return s;
}
std::vector<SourceWorldPoseOwner> body_pose_owners(const MultiplayerState &s) {
  std::vector<SourceWorldPoseOwner> owners;
  for(const auto &p:s.players)if(p.connected)owners.push_back({p.dead?p.source_previous_unit:p.source_unit,!p.dead});
  for(const auto &p:s.players)if(p.connected && !p.dead)
    for(const auto weapon:{p.source_weapon,p.secondary_weapon.datum})if(weapon!=null_datum)owners.push_back({weapon,false});
  for(const auto &corpse:s.corpses)owners.push_back({corpse.object,true});
  for(const auto &weapon:s.world_weapons)owners.push_back({weapon.handle,false});
  for(const auto &vehicle:s.world_vehicles)owners.push_back({vehicle.handle,true});
  for(const auto &root:s.source_scene_roots)owners.push_back({root.object,root.has_world_nodes});
  for(const auto &object:s.source_dynamic_objects)owners.push_back({object.object,object.has_world_nodes});
  return owners;
}
void validate_player_world_models(const MultiplayerState &s) {
  if(!s.source_body_poses_authoritative) {
    if(std::any_of(s.source_body_poses.begin(),s.source_body_poses.end(),[](const auto &p){return p.model.has_value();}))
      throw FormatError("Native player model regions require their completed WORLD authority");
    return;
  }
  std::map<std::uint32_t,std::uint32_t> owners;
  for(const auto &p:s.players)if(p.connected && !p.dead) {
    if(p.source_unit!=null_datum)owners.emplace(p.source_unit,null_datum);
    if(p.source_weapon!=null_datum)owners.emplace(p.source_weapon,p.weapon);
    if(p.secondary_weapon.datum!=null_datum)owners.emplace(p.secondary_weapon.datum,p.secondary_weapon.definition);
  }
  for(const auto &pose:s.source_body_poses) {
    const auto owner=owners.find(pose.object);
    if(owner==owners.end()) {
      if(pose.model)throw FormatError("Native player model metadata escaped its roster/held-weapon owner");
      continue;
    }
    if(!pose.model || (owner->second!=null_datum && pose.model->definition!=owner->second))
      throw FormatError("Native player WORLD pose lost its actual model region owner");
  }
}
void validate_corpses(const MultiplayerState &s) {
  if(s.corpses.size()>2048)throw FormatError("Native corpse bank exceeds the source object pool");
  std::set<std::uint32_t> objects;
  for(const auto &corpse:s.corpses) {
    if(corpse.colors)for(const auto &color:*corpse.colors)for(float value:{color.x,color.y,color.z})
      if(!std::isfinite(value))throw FormatError("Invalid retained source corpse color");
    if(corpse.object==null_datum || !(corpse.object>>16) || (corpse.object&65535u)>=2048 ||
        !objects.insert(corpse.object).second || corpse.definition==null_datum ||
        corpse.player==null_datum || !(corpse.player>>16) || (corpse.player&65535u)>=multiplayer_capacity ||
        std::any_of(s.players.begin(),s.players.end(),[&](const auto &owner) {
          return owner.connected && !owner.dead && owner.source_unit==corpse.object;
        }) || corpse.death_tick==null_datum || newer(corpse.death_tick,s.tick))
      throw FormatError("Invalid retained native corpse identity or death clock");
  }
}
void validate_death_camera(const MultiplayerState::Player &player) {
  if(!player.source_death_camera)return;
  const auto &v=*player.source_death_camera;
  if(!player.dead || player.source_unit!=null_datum || !player.connected ||
      !(v.horizontal_fov>0 && v.horizontal_fov<3.14159265358979323846f) ||
      std::abs(length(v.forward)-1.f)>.01f || std::abs(length(v.up)-1.f)>.01f ||
      std::abs(dot(v.forward,v.up))>.01f)
    throw FormatError("Invalid native authoritative death camera owner or basis");
  for(float f:{v.position.x,v.position.y,v.position.z,v.forward.x,v.forward.y,v.forward.z,
      v.up.x,v.up.y,v.up.z,v.horizontal_fov,v.aim_displacement})
    if(!std::isfinite(f))throw FormatError("Non-finite native authoritative death camera");
}
void validate_vehicle_camera(const MultiplayerState::Player &player) {
  if(!player.source_vehicle_camera)return;
  const auto &v=*player.source_vehicle_camera;
  // The original observer continues through the authored exit handoff after
  // the unit has released its parent and seat. Its live player/unit still own
  // that camera; attachment is not a transport admission requirement.158790
  // switches to death mode when the current unit is released, so a dying unit
  // that still has its source player binding also retains this admission.
  if(!player.connected || player.source_unit==null_datum || player.source_player==null_datum ||
      (v.camera_mode!=0 && v.camera_mode!=1 && v.camera_mode!=3) ||
      !(v.horizontal_fov>0 && v.horizontal_fov<3.14159265358979323846f) ||
      std::abs(length(v.forward)-1.f)>.01f || std::abs(length(v.up)-1.f)>.01f ||
      std::abs(dot(v.forward,v.up))>.01f)
    throw FormatError("Invalid authoritative TU1.5 vehicle camera owner or basis");
  for(float value:{v.position.x,v.position.y,v.position.z,v.forward.x,v.forward.y,v.forward.z,
      v.up.x,v.up.y,v.up.z,v.horizontal_fov,v.aim_displacement})
    if(!std::isfinite(value))throw FormatError("Non-finite authoritative TU1.5 vehicle camera");
}
void validate_player_camera(const MultiplayerState::Player& player) {
  if(!player.source_player_camera)return;
  const auto& v=*player.source_player_camera;
  if(!player.connected || player.dead || player.source_unit==null_datum || player.source_player==null_datum ||
      player.source_parent!=null_datum || player.source_seat!=-1 ||
      player.source_vehicle_camera || player.source_death_camera || v.camera_mode!=0 ||
      !(v.horizontal_fov>0 && v.horizontal_fov<3.14159265358979323846f) ||
      std::abs(length(v.forward)-1.f)>.01f || std::abs(length(v.up)-1.f)>.01f ||
      std::abs(dot(v.forward,v.up))>.01f)
    throw FormatError("Invalid authoritative TU1.5 ordinary player camera owner or basis");
  for(float value:{v.position.x,v.position.y,v.position.z,v.forward.x,v.forward.y,v.forward.z,
      v.up.x,v.up.y,v.up.z,v.horizontal_fov,v.aim_displacement})
    if(!std::isfinite(value))throw FormatError("Non-finite authoritative TU1.5 ordinary player camera");
}
void encode_vehicle_hud(Packet &p,const VehicleWeaponHudStatus &hud) {
  put(p,unsigned(hud.ownership.seated)|(unsigned(hud.ownership.handheld_visible)<<1),1);
  put(p,hud.ownership.vehicle_weapon,4);put(p,hud.definition,4);
  put(p,hud.ownership.parent_hud,4);
  if(hud.ownership.vehicle_weapon==null_datum)return;
  const auto &w=hud.weapon;
  if(!hud.ownership.seated || !w.present || w.datum!=hud.ownership.vehicle_weapon || hud.definition==null_datum)
    throw FormatError("Invalid native vehicle weapon HUD ownership");
  for(auto n:{w.loaded,w.reserve,w.capacity,w.maximum_reserve})put(p,std::uint16_t(n),2);
  for(float f:{w.age,w.heat,w.charge,w.lock_progress,w.target_position.x,w.target_position.y,w.target_position.z})put_float(p,f);
  put(p,unsigned(bool(w.overheated))|(unsigned(bool(w.magazine_working))<<1)|
      (unsigned(bool(w.input_held))<<2)|(unsigned(bool(w.charging))<<3)|
      (unsigned(bool(w.target))<<4)|(unsigned(bool(w.locking))<<5)|(unsigned(bool(w.locked))<<6),1);
}
VehicleWeaponHudStatus decode_vehicle_hud(Reader &r) {
  VehicleWeaponHudStatus hud;const auto flags=r.get(1);
  if(flags>3u)throw FormatError("Invalid LAN vehicle HUD seat flags");
  hud.ownership.seated=flags&1u;hud.ownership.handheld_visible=flags&2u;
  hud.ownership.vehicle_weapon=r.get(4);hud.definition=r.get(4);
  hud.ownership.parent_hud=r.get(4);
  if(hud.ownership.vehicle_weapon==null_datum) {
    if(hud.definition!=null_datum || (!hud.ownership.seated && !hud.ownership.handheld_visible))
      throw FormatError("Invalid LAN empty vehicle HUD ownership");
    return hud;
  }
  if(!hud.ownership.seated || hud.definition==null_datum)throw FormatError("Invalid LAN vehicle weapon owner");
  auto &w=hud.weapon;w.datum=hud.ownership.vehicle_weapon;w.present=1;
  const auto short_word=[&] {return std::bit_cast<std::int16_t>(std::uint16_t(r.get(2)));};
  w.loaded=short_word();w.reserve=short_word();w.capacity=short_word();w.maximum_reserve=short_word();
  w.age=r.real();w.heat=r.real();w.charge=r.real();w.lock_progress=r.real();
  w.target_position={r.real(),r.real(),r.real()};const auto state=r.get(1);
  if(state>0x7fu)throw FormatError("Invalid LAN vehicle HUD weapon flags");
  w.overheated=bool(state&1u);w.magazine_working=bool(state&2u);w.input_held=bool(state&4u);
  w.charging=bool(state&8u);w.target=bool(state&0x10u);w.locking=bool(state&0x20u);w.locked=bool(state&0x40u);
  return hud;
}
enum class EngineSnapshotOwner:unsigned { bounded=0,original=1,defusal=2 };
bool original_engine_type(std::int32_t type) {
  return type==1 || type==2 || type==3 || type==4 || type==7 || type==8 || type==9;
}
EngineSnapshotOwner engine_snapshot_owner(const MultiplayerState& s) {
  if(!original_engine_type(s.source_engine) || (s.source_engine==4)!=s.king.has_value() ||
      s.defusal.has_value()!=s.defusal_rules.has_value() || (s.defusal && s.source_engine_entity))
    throw FormatError("Native snapshot has conflicting objective state owners");
  if(s.source_engine_entity) {
    const auto& entity=*s.source_engine_entity;
    if(s.source_game_type!=2 || entity.type!=s.source_engine ||
        entity.bytes.size()!=source_multiplayer_engine_entity_size_tu15(s.source_engine) ||
        (entity.type!=7 && entity.relationship_mask))
      throw FormatError("Native snapshot original engine entity has the wrong schema");
    return EngineSnapshotOwner::original;
  }
  if(s.defusal) {
    if(s.source_engine!=9)throw FormatError("Native custom Defusal snapshot has the wrong engine selector");
    return EngineSnapshotOwner::defusal;
  }
  if(s.source_engine!=2 && s.source_engine!=4)
    throw FormatError("Native snapshot requires its original engine entity owner");
  return EngineSnapshotOwner::bounded;
}
// Canonical requests contain many cleared optional fields. Carry their exact
// little-endian bits outside the pose/float codec. Serial anchors let the
// acknowledged stream reuse the retained rows as the oldest sounds expire.
constexpr unsigned sound_request_words = 40;
static_assert(sizeof(MultiplayerSoundEventTu15::raw)==sound_request_words*4);
static_assert(multiplayer_sound_event_capacity<=255);
void encode_sound_journal(Packet &p,const MultiplayerState &s) {
  validate_multiplayer_sound_events_tu15(s.source_sound_events,s.tick);
  anchor(p,Anchor::source_sound_journal);
  put(p,s.source_sound_events.size(),1);
  for(const auto &e:s.source_sound_events) {
    anchor(p,Anchor::source_sound_event,e.serial);
    put(p,e.serial,8);put(p,e.tick,4);put(p,e.sound,4);
    const Bytes request(e.raw);
    std::uint64_t mask{};
    for(unsigned i=0;i<sound_request_words;++i)
      if(request.u32(i*4))mask|=std::uint64_t{1}<<i;
    put(p,mask,sound_request_words/8);
    for(unsigned i=0;i<sound_request_words;++i)
      if(mask&(std::uint64_t{1}<<i))put(p,request.u32(i*4),4);
  }
}
void decode_sound_journal(Reader &r,MultiplayerState &s) {
  const auto count=r.get(1);
  if(count>multiplayer_sound_event_capacity)throw FormatError("Native sound journal exceeds retention");
  s.source_sound_events.reserve(count);
  for(unsigned n=0;n<count;++n) {
    MultiplayerSoundEventTu15 e{};
    e.serial=r.get(8);e.tick=r.get(4);e.sound=r.get(4);
    const auto mask=r.get(sound_request_words/8);
    for(unsigned i=0;i<sound_request_words;++i) {
      if(!(mask&(std::uint64_t{1}<<i)))continue;
      const auto word=r.get(4);
      if(!word)throw FormatError("Noncanonical zero word in native sound request");
      for(unsigned j=0;j<4;++j)e.raw[i*4+j]=std::byte(word>>(8*j));
    }
    s.source_sound_events.push_back(e);
  }
  validate_multiplayer_sound_events_tu15(s.source_sound_events,s.tick);
}
void encode_state(Packet &p, const MultiplayerState &s,std::span<const unsigned> local_ids,
    SnapshotBodyLayout *layout=nullptr,unsigned stream_version=protocol_version) {
  if(stream_version<110 || stream_version>protocol_version)throw FormatError("Unsupported native snapshot body version");
  struct LayoutScope {SnapshotBodyLayout *previous;~LayoutScope(){body_layout=previous;}} scope{body_layout};
  body_layout=layout;
  put(p, s.tick, 4);
  if(s.source_game_type!=1 && s.source_game_type!=2)throw FormatError("Native snapshot has an invalid source world kind");
  put(p,unsigned(s.source_game_type),1);
  const auto engine_owner=engine_snapshot_owner(s);
  put(p,std::uint32_t(s.source_engine),4);
  put(p,unsigned(engine_owner),1);
  if(s.king){put(p,std::uint32_t(s.king->hill),4);put(p,s.king->occupants,2);}
  if(s.source_engine_entity) {
    put(p,s.source_engine_entity->relationship_mask,2);
    put(p,s.source_engine_entity->changed,4);
    p.insert(p.end(),s.source_engine_entity->bytes.begin(),s.source_engine_entity->bytes.end());
  }
  if(s.defusal) {
    const auto &d=*s.defusal;const auto &rules=*s.defusal_rules;validate_bomb_defusal_state(d);
    put(p,unsigned(d.phase),1);put(p,unsigned(d.outcome),1);put(p,d.round,1);
    put(p,d.remaining,4);put(p,d.progress,4);put(p,d.attacking_team,1);
    put(p,std::uint8_t(d.winner),1);put(p,std::uint8_t(d.match_winner),1);put(p,std::uint8_t(d.site),1);
    for(auto score:d.scores)put(p,score,2);
    put(p,d.carrier,4);put(p,d.actor,4);
    for(auto v:{d.bomb_position.x,d.bomb_position.y,d.bomb_position.z})put_float(p,v);
    for(auto h:d.roster)put(p,h,4);
    put(p,d.sites.size(),1);
    for(const auto &site:d.sites) {
      put(p,site.marker,4);for(auto v:{site.position.x,site.position.y,site.position.z,site.radius})put_float(p,v);
    }
    for(auto ticks:{rules.round_ticks,rules.fuse_ticks,rules.plant_ticks,rules.defuse_ticks,
        rules.freeze_ticks,rules.intermission_ticks,rules.half_rounds,rules.wins_needed})put(p,ticks,4);
  }
  if(s.results_finalized && !s.finished)throw FormatError("Native final results require an ended match");
  put(p, s.finished, 1);
  put(p, s.results_finalized, 1);
  if(s.game_over_countdown<0 || s.game_over_countdown>210 ||
      (!s.finished && (s.game_over_countdown || s.game_over_fade_started)))
    throw FormatError("Invalid native postgame countdown");
  put(p,std::uint32_t(s.game_over_countdown),4);put(p,s.game_over_fade_started,1);
  put(p, std::uint32_t(s.winner), 4);
  put(p, std::uint32_t(s.score_limit), 4);
  if(s.round_mode<0 || s.round_mode>6)throw FormatError("Invalid native round selector");
  put(p,std::uint32_t(s.round_mode),4);
  if(stream_version>=111) {
    if(!s.source_round_lifecycle_available || s.round_phase<0 || s.round_phase>3 || s.round_index<0 || s.round_index>31)
      throw FormatError("Native snapshot lacks its actual source round lifecycle");
    put(p,std::uint16_t(s.round_phase),2);put(p,std::uint16_t(s.round_index),2);
    put(p,std::uint32_t(s.round_countdown),4);
  }
  // 113: host-selected netcode mode, so non-hosts agree on its rules.
  if(stream_version>=113)put(p,unsigned(s.netcode_mode),1);
  put(p,std::uint32_t(s.life_limit),4);
  put(p, s.time_ticks, 4);
  put(p, std::uint16_t(s.clock_seconds), 2);
  put(p, s.team_mode, 1);put(p, s.retained_team_mask, 1);put(p,s.team_changing,1);put(p,s.available_team_mask,1);
  put(p, std::uint8_t(s.winner_team), 1);
  for (auto score : s.team_scores) {
    if (score < -30000 || score > 30000)
      throw FormatError("Native LAN team statistic is outside the original short clamp");
    put(p, std::uint16_t(score), 2);
  }
  for(auto total:s.team_total_scores)put(p,std::uint16_t(total),2);
  for(auto wins:s.team_wins) {
    if(wins < -30000 || wins > 30000)throw FormatError("Native team wins outside original clamp");
    put(p,std::uint16_t(wins),2);
  }
  if (s.variant_name.size() > 32)
    throw FormatError("LAN variant name too long");
  for(const auto &team:s.team_statistics)for(const auto value:team)put(p,std::uint16_t(value),2);
  if(stream_version>=121) {
    put(p,s.result_accuracy.has_value(),1);
    if(s.result_accuracy) {
      if(!s.finished || !s.results_finalized)throw FormatError("Accuracy requires a completed native result");
      for(const auto &player:s.result_accuracy->players)for(const auto &weapon:player)for(auto value:weapon) {
        if(value>32767)throw FormatError("Native accuracy counter outside original range");
        put(p,value,2);
      }
    }
  }
  put(p, s.variant_name.size(), 1);
  for (unsigned char c : s.variant_name)
    put(p, c, 1);
  for (const auto &u : s.players) {
    anchor(p,Anchor::player,std::uint64_t(&u-s.players.data()));
    put(p, u.connected | (u.dead << 1) | (u.reload_empty << 2), 1);
    if (!u.connected)
      continue;
    for (float v : {u.position.x, u.position.y, u.position.z, u.yaw, u.pitch,
                    u.crouch, u.health, u.shield})
      put_float(p, v);
    for(const auto &recent:{u.damage_feedback.shield,u.damage_feedback.body}) {
      put_float(p,recent.visible);put_float(p,recent.accumulated);
      put(p,std::uint8_t(recent.ticks),1);
    }
    put(p,u.shield_recharging,1);
    for (auto v : {u.weapon, std::uint32_t(u.loaded), std::uint32_t(u.reserve)})
      put(p, v, 4);
    for (int value : {u.score, u.kills, u.deaths, u.assists, u.suicides}) {
      if (value < -30000 || value > 30000)
        throw FormatError("Native LAN statistic is outside the original short clamp");
      put(p, std::uint16_t(value), 2);
    }
    if(u.wins < -30000 || u.wins > 30000)throw FormatError("Native player wins outside original clamp");
    put(p,std::uint16_t(u.total_score),2);put(p,std::uint16_t(u.wins),2);
    put(p,std::uint32_t(u.source_respawn_countdown),4);
    put(p,std::uint32_t(u.source_respawn_seconds),4);
    put(p,u.source_status.has_value(),1);
    if(u.source_status) {
      put(p,std::uint32_t(u.source_status->status),4);
      put(p,std::uint16_t(u.source_status->lifecycle),2);
      put(p,u.source_status->special_mode,1);
      put(p,u.source_status->options_state,1);
      put(p,std::uint32_t(u.source_status->engine_status),4);
      put(p,u.source_status->scoreboard_gate.has_value(),1);
      if(u.source_status->scoreboard_gate) {
        const auto &gate=*u.source_status->scoreboard_gate;
        put(p,std::uint32_t(gate.tick),4);put(p,std::uint32_t(gate.respawn_seconds),4);
        put(p,std::uint32_t(gate.life_limit),4);put(p,gate.current_unit,4);
        put(p,gate.player_flags,2);put(p,std::uint16_t(gate.lives_remaining),2);
        put(p,std::uint16_t(gate.lifecycle),2);put(p,gate.options_state,1);
        put(p,std::uint32_t(gate.engine_status),4);put(p,gate.death_observer_excluded,1);
      }
    }
    put(p,std::uint16_t(u.source_lives_remaining),2);
    put(p,std::uint16_t(u.source_king_inside_ticks),2);
    const auto &objectives=u.source_hud_objectives;
    if(objectives.territory_count>8)throw FormatError("Native objective HUD exceeds original meter bank");
    if(!std::isfinite(objectives.charge_fraction))throw FormatError("Nonfinite native objective HUD charge");
    put(p,objectives.charge_visible,1);put_float(p,objectives.charge_fraction);
    put(p,objectives.territory_count,1);
    for(unsigned n=0;n<objectives.territory_count;++n) {
      if(!std::isfinite(objectives.territories[n].fraction))throw FormatError("Nonfinite native objective HUD progress");
      put(p,objectives.territories[n].color,4);put_float(p,objectives.territories[n].fraction);
    }
    put(p, u.shot_tick, 4);
    put(p, u.reload_tick, 4);
    put_float(p, u.reload_seconds);
    put(p,u.weapon_shader.item_flags,4);put(p,u.weapon_shader.weapon_flags,4);
    put(p,std::bit_cast<std::uint32_t>(u.weapon_shader.power_fraction),4);
    put(p,std::bit_cast<std::uint32_t>(u.weapon_shader.heat),4);put(p,std::uint32_t(u.ammunition_available),4);
    put(p,u.weapon_trigger.input_flags,2);put(p,std::uint16_t(u.weapon_trigger.ticks),2);put(p,u.weapon_trigger.mode,1);put(p,u.weapon_trigger.charge,1);
    put(p,unsigned(u.weapon_trigger.target_acquired)|(u.weapon_trigger.target_position?2u:0u),1);
    if(u.weapon_trigger.target_position)for(float v:*u.weapon_trigger.target_position)put_float(p,v);
    for(float v:{u.velocity.x,u.velocity.y,u.velocity.z})put_float(p,v);
    put_float(p,u.native_forward);put_float(p,u.native_right);
    put(p,u.native_grounded|(u.native_crouching<<1),1);put(p,u.native_support_material,2);
    put(p,u.melee_action.activity,4);put(p,u.melee_action.started,4);
    put(p,u.melee_action.modifiers,1);put(p,u.melee_action.speed_modifier,1);
    for(auto v:{u.melee_action.progress,u.melee_action.impact,u.melee_action.recovery,u.melee_action.duration})put(p,std::uint8_t(v),1);
    put(p,std::uint16_t(u.landing.kind),2);put(p,std::uint8_t(u.landing.elapsed),1);put(p,std::uint8_t(u.landing.duration),1);
    put(p,encode_native_grenades(u.grenades,u.grenade_current),1);
    for(auto b:u.grenade_action.source)put(p,std::to_integer<unsigned>(b),1);
    put(p,u.grenade_action.graph,4);put(p,u.grenade_action.clip,4);put(p,u.grenade_action.activity,4);
    put_float(p,u.grenade_action.frame);put(p,u.grenade_action.animation_active,1);
    if(u.name.size()>65535)throw FormatError("Native LAN player name exceeds transport bounds");
    put(p,u.name.size(),2);
    for(unsigned char c:u.name)put(p,c,1);
    put(p,u.source_player,4);put(p,u.source_unit,4);put(p,u.source_weapon,4);
    put(p,u.source_previous_unit,4);put(p,u.source_death_tick,4);
    validate_death_camera(u);put(p,u.source_death_camera.has_value(),1);
    if(u.source_death_camera) {
      const auto &v=*u.source_death_camera;
      for(float f:{v.position.x,v.position.y,v.position.z,v.forward.x,v.forward.y,v.forward.z,
          v.up.x,v.up.y,v.up.z,v.horizontal_fov,v.aim_displacement})put_float(p,f);
    }
    put(p,u.source_flags,2);put(p,std::uint16_t(u.source_membership),2);put(p,u.source_ffa_identity,1);
    put(p,u.source_teleport_serial,4);
    put(p,u.source_teleport_sound,4);
    validate_source_hud_messages(u.source_messages);
    for(const auto &row:u.source_messages.rows)for(const auto value:row)put(p,std::to_integer<unsigned>(value),1);
    validate_objective_presentation(u.source_objective_presentation,s.source_engine);
    put(p,u.source_objective_presentation.waypoints.size(),1);
    for(const auto& waypoint:u.source_objective_presentation.waypoints)
      for(const auto value:waypoint.bytes)put(p,std::to_integer<unsigned>(value),1);
    put(p,u.source_objective_presentation.goals.size(),1);
    for(const auto& goal:u.source_objective_presentation.goals) {
      put(p,goal.shader,4);put(p,std::bit_cast<std::uint32_t>(goal.designator),4);
      for(const auto v:{goal.center,goal.color})for(float f:{v.x,v.y,v.z})put_float(p,f);
      put_float(p,goal.radius);put_float(p,goal.distance_scale);
    }
    encode_profile(p,u.source_configuration);
    put(p,std::uint8_t(u.source_zoom.current),1);put(p,std::uint8_t(u.source_zoom.requested),1);
    put(p,u.source_zoom.motion,4);put(p,u.zoom_reset_serial,4);
    put(p,std::uint16_t(u.source_zoom_magazine_mode),2);
    put(p,u.source_parent,4);put(p,std::uint16_t(u.source_seat),2);put(p,u.source_action_word,4);put(p,u.source_unit_10a,1);
    validate_vehicle_camera(u);put(p,u.source_vehicle_camera.has_value(),1);
    if(u.source_vehicle_camera) {
      const auto &v=*u.source_vehicle_camera;
      for(float value:{v.position.x,v.position.y,v.position.z,v.forward.x,v.forward.y,v.forward.z,
          v.up.x,v.up.y,v.up.z,v.horizontal_fov,v.aim_displacement})put_float(p,value);
      put(p,v.camera_mode,1);
    }
    if(stream_version>=ordinary_player_camera_protocol) {
      const auto slot=unsigned(&u-s.players.data());
      const bool present=u.source_player_camera && std::find(local_ids.begin(),local_ids.end(),slot)!=local_ids.end();
      put(p,present,1);
      if(present) {
        validate_player_camera(u);const auto& v=*u.source_player_camera;
        for(float value:{v.position.x,v.position.y,v.position.z,v.forward.x,v.forward.y,v.forward.z,
            v.up.x,v.up.y,v.up.z,v.horizontal_fov,v.aim_displacement})put_float(p,value);
        put(p,v.camera_mode,1);
      }
    }
    put(p,std::uint16_t(u.action_prompt.target.action),2);put(p,std::uint16_t(u.action_prompt.target.index),2);
    put(p,u.action_prompt.target.object,4);put(p,u.action_prompt.definition,4);put(p,u.action_prompt.message,4);
    put_float(p,u.source_camouflage.primary);put_float(p,u.source_camouflage.secondary);
    put_float(p,u.source_camouflage.fade_speed);
    put(p,u.source_hud_zoom_mask,2);
    put(p,u.source_hud_target_flags,4);
    put(p,u.source_hud_autoaimed,1);
    encode_vehicle_hud(p,u.source_vehicle_hud);
    put(p,u.motion_sensor_control,1);
    put(p,u.first_person_clock.present,1);
    if(u.first_person_clock.present) {
      if(u.source_unit==null_datum || u.source_weapon==null_datum)
        throw FormatError("Native LAN first-person clock has no current object");
      encode_fp_channel(p,u.first_person_clock.origin);encode_fp_channel(p,u.first_person_clock.current);
    }
    const auto &offhand=u.secondary_weapon;
    put(p,offhand.definition,4);put(p,offhand.datum,4);
    put(p,std::uint32_t(offhand.loaded),4);put(p,std::uint32_t(offhand.reserve),4);
    put(p,offhand.shot_tick,4);put(p,offhand.reload_tick,4);put_float(p,offhand.reload_seconds);
    put(p,offhand.reload_empty,1);put(p,offhand.clock.present,1);
    put(p,offhand.shader.item_flags,4);put(p,offhand.shader.weapon_flags,4);
    put(p,std::bit_cast<std::uint32_t>(offhand.shader.power_fraction),4);
    put(p,std::bit_cast<std::uint32_t>(offhand.shader.heat),4);put(p,std::uint32_t(offhand.ammunition_available),4);
    put(p,std::uint16_t(offhand.magazine_mode),2);
    put(p,offhand.trigger.input_flags,2);put(p,std::uint16_t(offhand.trigger.ticks),2);put(p,offhand.trigger.mode,1);put(p,offhand.trigger.charge,1);
    put(p,unsigned(offhand.trigger.target_acquired)|(offhand.trigger.target_position?2u:0u),1);
    if(offhand.trigger.target_position)for(float v:*offhand.trigger.target_position)put_float(p,v);
    if(offhand.clock.present){encode_fp_channel(p,offhand.clock.origin);encode_fp_channel(p,offhand.clock.current);}
    const auto &effect=u.weapon_effect;
    for(auto word:{effect.serial,effect.tick,effect.unit,effect.weapon,effect.effect,effect.a_bits,effect.b_bits})
      put(p,word,4);
    if(stream_version>=115) {
      const auto slot=unsigned(&u-s.players.data());
      const bool assigned=std::find(local_ids.begin(),local_ids.end(),slot)!=local_ids.end();
      const bool present=assigned && u.first_person_pose.has_value();put(p,present,1);
      if(present) {
        const auto &pose=*u.first_person_pose;auto expected=pose.temporal.identity;
        expected.player=u.source_player;expected.unit=u.source_unit;
        expected.representation=source_session_player_representation(u.source_configuration,s.source_game_type);
        expected.weapons={u.source_weapon,u.secondary_weapon.datum};
        expected.weapon_definitions={u.source_weapon==null_datum?null_datum:u.weapon,u.secondary_weapon.definition};
        if(!u.connected || u.dead || u.source_unit==null_datum || pose.temporal.source_tick+1u!=s.tick)
          throw FormatError("Native LAN first-person packet has no completed recipient phase");
        const auto bytes=source_encode_first_person_packet_tu15(pose,expected);
        put(p,bytes.size(),2);p.insert(p.end(),bytes.begin(),bytes.end());
      }
    }
    if(stream_version>=116)put(p,u.native_physical_state,1);
  }
  // Validate the assignment independently of the complete roster identities.
  for(auto id:local_ids) {
    const auto &u=s.players.at(id);
    if(!u.connected || u.source_player==null_datum || (u.source_player&0xffffu)!=id ||
        (u.source_unit==null_datum && u.source_weapon!=null_datum))
      throw FormatError("Invalid assigned LAN binding identities");
  }
  if(s.world_weapons.size()>2048)throw FormatError("Native world weapon capacity exceeded");
  anchor(p,Anchor::weapon);put(p,s.world_weapons.size(),2);
  for(const auto &w:s.world_weapons) {
    anchor(p,Anchor::weapon,w.handle);put(p,w.handle,4);put(p,w.definition,4);
    for(float f:{w.position.x,w.position.y,w.position.z,w.forward.x,w.forward.y,w.forward.z,w.up.x,w.up.y,w.up.z})put_float(p,f);
    put(p,std::uint32_t(w.loaded),4);put(p,std::uint32_t(w.reserve),4);
    put(p,w.shader.item_flags,4);put(p,w.shader.weapon_flags,4);
    put(p,std::bit_cast<std::uint32_t>(w.shader.power_fraction),4);
    put(p,std::bit_cast<std::uint32_t>(w.shader.heat),4);
  }
  if(s.world_vehicles.size()>2048)throw FormatError("Native vehicle capacity exceeded");
  anchor(p,Anchor::vehicle);put(p,s.world_vehicles.size(),2);
  for(const auto &v:s.world_vehicles){anchor(p,Anchor::vehicle,v.handle);put(p,v.handle,4);put(p,v.placement,4);put_float(p,v.transform.scale);
    for(const auto point:{v.transform.position,v.transform.basis[0],v.transform.basis[1],v.transform.basis[2]})for(float f:{point.x,point.y,point.z})put_float(p,f);
    put(p,v.lighting_owner,4);put(p,v.lighting_definition,4);for(const auto point:{v.lighting_origin,v.lighting_velocity})for(float f:{point.x,point.y,point.z})put_float(p,f);
    put(p,v.lighting_flags,4);put(p,v.lighting_frozen,1);
    put(p,v.geometry_flags,4);put(p,v.geometry_control_flags,2);
    put(p,v.regions.has_value(),1);
    if(v.regions) {
      const auto &bank=*v.regions;const auto &selection=bank.selection;const auto count=selection.permutations.size();
      if(count>16 || selection.states.size()!=count || bank.looping_effects.size()!=count || !selection.resolved() || selection.variant_index < -1 || selection.variant_index>127)
        throw FormatError("Invalid native vehicle model region bank");
      put(p,std::uint32_t(selection.variant_index),4);put(p,count,1);
      for(unsigned i=0;i<count;++i){const auto &state=selection.states[i];
        put(p,selection.permutations[i],1);put(p,std::uint8_t(state.variant_permutation),1);
        put(p,state.damage,1);put(p,state.properties,1);put(p,bank.looping_effects[i],4);
      }
    }
  }
  // PROP_REMOVAL_BANK: persistent native authoritative scene lifetimes.
  if(s.weapon_projectiles.size()>1024)throw FormatError("Native projectile capacity exceeded");
  anchor(p,Anchor::projectile);put(p,s.weapon_projectiles.size(),2);
  std::set<std::uint32_t> projectile_handles;
  for(const auto &row:s.weapon_projectiles) {
    if(row.datum==null_datum || row.definition==null_datum || !projectile_handles.insert(row.datum).second)
      throw FormatError("Invalid native projectile identity");
    anchor(p,Anchor::projectile,row.datum);
    put(p,row.datum,4);put(p,row.definition,4);
    for(auto v:{row.position,row.velocity,row.forward,row.up})
      for(float f:{v.x,v.y,v.z})put_float(p,f);
    put_float(p,row.traveled);
  }
  if(s.prop_removals.size()>2048)throw FormatError("Native LAN prop removal bank exceeds scene capacity");
  anchor(p,Anchor::prop_removal);put(p,s.prop_removals.size(),2);
  std::set<std::uint32_t> prop_handles,prop_placements;
  for(const auto& row:s.prop_removals){
    anchor(p,Anchor::prop_removal,row.handle);
    if(row.handle==null_datum || !(row.handle>>16) || (row.handle&0xffff)>=2048 ||
        row.event_tick>s.tick ||
        !prop_handles.insert(row.handle).second || !prop_placements.insert(row.placement).second)
      throw FormatError("Invalid native LAN prop removal identity");
    put(p,row.handle,4);put(p,row.placement,4);put(p,row.definition,4);
    put(p,row.effect,4);put(p,row.event_tick,8);
    for(float f:{row.effect_position.x,row.effect_position.y,row.effect_position.z,
        row.effect_forward.x,row.effect_forward.y,row.effect_forward.z})put_float(p,f);
  }
  if(s.prop_regions.size()>2048)throw FormatError("Native prop region bank exceeds scene capacity");
  anchor(p,Anchor::prop_region);put(p,s.prop_regions.size(),2);std::set<std::uint32_t> region_handles,region_placements;
  for(const auto &row:s.prop_regions){const auto &bank=row.regions;const auto &selection=bank.selection;
    anchor(p,Anchor::prop_region,row.handle);
    const auto count=selection.permutations.size();
    if(row.handle==null_datum || !(row.handle>>16) || (row.handle&0xffff)>=2048 || row.definition==null_datum ||
        !region_handles.insert(row.handle).second || !region_placements.insert(row.placement).second ||
        count>16 || selection.states.size()!=count || bank.looping_effects.size()!=count || !selection.resolved() ||
        selection.variant_index < -1 || selection.variant_index>127)
      throw FormatError("Invalid native prop region bank");
    put(p,row.handle,4);put(p,row.placement,4);put(p,row.definition,4);
    put(p,std::uint32_t(selection.variant_index),4);put(p,count,1);
    for(unsigned i=0;i<count;++i){const auto &state=selection.states[i];
      put(p,selection.permutations[i],1);put(p,std::uint8_t(state.variant_permutation),1);
      put(p,state.damage,1);put(p,state.properties,1);put(p,bank.looping_effects[i],4);
    }
  }
  anchor(p,Anchor::device);encode_devices(p,s.devices,s.tick);
  validate_source_device_events(s.device_events,s.tick);
  anchor(p,Anchor::device_event);put(p,s.device_events.size(),1);
  for(const auto &e:s.device_events){
    anchor(p,Anchor::device_event,e.serial);
    put(p,e.serial,8);put(p,e.tick,8);put(p,e.handle,4);put(p,e.tag,4);
  }
  validate_rumble_journal(s.rumble_events,s.tick);anchor(p,Anchor::rumble);put(p,s.rumble_events.size(),1);
  for(const auto &row:s.rumble_events) {
    anchor(p,Anchor::rumble,row.serial);
    put(p,row.serial,8);put(p,row.tick,8);put(p,row.event.definition,4);put(p,std::uint8_t(row.event.owner+1),1);
    put(p,row.event.shielded,1);put_float(p,row.event.scale);
    put_float(p,row.event.flash_scale);put(p,row.event.seated,1);
  }
  if(s.grenade_projectiles.size()>1024)throw FormatError("Native LAN grenade bank exceeds capacity");
  anchor(p,Anchor::grenade);put(p,s.grenade_projectiles.size(),2);
  for(const auto&g:s.grenade_projectiles){
    anchor(p,Anchor::grenade,g.datum);
    for(auto word:{g.datum,g.definition,g.parent,g.player,g.unit,g.flags})put(p,word,4);
    put(p,std::uint16_t(g.designator),2);put(p,std::uint16_t(g.type),2);put(p,std::uint32_t(g.native_owner),4);
    put(p,std::uint16_t(g.state),2);put(p,std::uint16_t(g.age),2);
    for(float f:{g.position.x,g.position.y,g.position.z,g.velocity.x,g.velocity.y,g.velocity.z,
        g.forward.x,g.forward.y,g.forward.z,g.up.x,g.up.y,g.up.z,g.timer,g.timer_step,g.arming,g.arming_step,g.traveled})put_float(p,f);
  }
  if(s.grenade_detonations.size()>64)throw FormatError("Native LAN detonation bank exceeds retention");
  anchor(p,Anchor::detonation);put(p,s.grenade_detonations.size(),1);
  for(const auto&e:s.grenade_detonations){
    anchor(p,Anchor::detonation,e.serial);
    put(p,e.serial,8);put(p,e.tick,8);
    for(auto word:{e.projectile,e.definition,e.effect,e.player,e.unit})put(p,word,4);
    for(float f:{e.position.x,e.position.y,e.position.z,e.forward.x,e.forward.y,e.forward.z,e.up.x,e.up.y,e.up.z})put_float(p,f);
    if(e.source_locations.size()>32)throw FormatError("Source explosion location bank exceeds original capacity");
    put(p,e.colors.a,4);put(p,e.colors.b,4);
    put_float(p,e.controls.a);put_float(p,e.controls.b);
    put(p,e.replica_render.has_value(),1);
    if(e.replica_render) {
      const auto &render=*e.replica_render;validate_source_effect_replica_render_tu15(render);
      for(auto word:{render.identity,render.attached_owner,render.local_view})put(p,word,4);
      put(p,render.flags,2);
      for(float f:{render.color.x,render.color.y,render.color.z,render.velocity.x,render.velocity.y,render.velocity.z})put_float(p,f);
      put(p,render.root_owner,4);put(p,render.root_type,1);
    }
    put(p,e.source_locations.size(),1);
    for(const auto &location:e.source_locations) {
      put(p,location.name,4);const auto &t=location.frame;put_float(p,t.scale);
      for(float value:{t.position.x,t.position.y,t.position.z})put_float(p,value);
      for(const auto &axis:t.basis)for(float value:{axis.x,axis.y,axis.z})put_float(p,value);
    }
  }
  if(s.bullet_impacts.size()>64)throw FormatError("Native LAN impact bank exceeds retention");
  anchor(p,Anchor::impact);put(p,s.bullet_impacts.size(),1);
  for(const auto&e:s.bullet_impacts){
    anchor(p,Anchor::impact,e.serial);
    put(p,e.serial,8);put(p,e.tick,8);put(p,e.projectile,4);put(p,e.weapon,4);
    put(p,std::uint16_t(e.material),2);put(p,e.terrain,1);
    for(float f:{e.position.x,e.position.y,e.position.z,e.normal.x,e.normal.y,e.normal.z,e.incoming.x,e.incoming.y,e.incoming.z})put_float(p,f);
    put(p,e.presentation.has_value(),1);
    if(e.presentation){
      put(p,std::uint16_t(e.presentation->response),2);put(p,e.presentation->admitted,1);
      put_float(p,e.presentation->scale_a);put_float(p,e.presentation->scale_b);
    }
  }
  if(s.melee_impacts.size()>64)throw FormatError("Native LAN melee impact bank exceeds retention");
  anchor(p,Anchor::melee);put(p,s.melee_impacts.size(),1);
  for(const auto &e:s.melee_impacts){
    anchor(p,Anchor::melee,e.serial);
    put(p,e.serial,8);put(p,e.tick,8);put(p,e.attacker,4);put(p,e.weapon,4);put(p,e.damage,4);put(p,std::uint16_t(e.material),2);
    for(float f:{e.position.x,e.position.y,e.position.z,e.normal.x,e.normal.y,e.normal.z,
        e.forward.x,e.forward.y,e.forward.z,e.attacker_position.x,e.attacker_position.y,e.attacker_position.z})put_float(p,f);
  }
  validate_unit_damage_effect_events(s.unit_damage_effects,s.tick);
  anchor(p,Anchor::damage_effect);put(p,s.unit_damage_effects.size(),1);
  for(const auto &e:s.unit_damage_effects) {
    anchor(p,Anchor::damage_effect,e.serial);
    put(p,e.serial,8);put(p,e.tick,8);put(p,e.target,4);
    put(p,unsigned(e.effect.kind),1);put(p,e.effect.datum,4);
    put(p,e.owner.player,4);put(p,e.owner.unit,4);put(p,std::uint16_t(e.owner.designator),2);
    put(p,e.colors.a,4);put(p,e.colors.b,4);
    put_float(p,e.controls.a);put_float(p,e.controls.b);
  }
  validate_unit_damage_voice_events(s.unit_damage_voices,s.tick);
  if(s.source_engine_events.size()>64)throw FormatError("Source engine event journal exceeds retention");
  anchor(p,Anchor::engine_event);put(p,s.source_engine_events.size(),1);
  std::uint32_t previous_event{};
  for(const auto& event:s.source_engine_events) {
    anchor(p,Anchor::engine_event,event.serial);
    if(!event.serial || (previous_event && !newer(event.serial,previous_event)) || newer(event.tick,s.tick) ||
        event.mode>5 || event.words[0]>10 || event.words[0]==5 || event.words[0]==7)
      throw FormatError("Invalid source engine event publication");
    previous_event=event.serial;
    put(p,event.serial,4);put(p,event.tick,4);put(p,event.random_seed,4);
    for(auto value:event.words)put(p,value,4);
    put(p,event.data,2);put(p,event.mode,1);put(p,event.game_over,1);
    for(unsigned i=0;i<event.players.size();++i) {
      const auto& player=event.players[i];
      if(player.datum!=null_datum && (player.datum&65535u)!=i)
        throw FormatError("Source engine event player salt/slot differs");
      put(p,player.datum,4);put(p,player.flags,2);put(p,std::uint8_t(player.membership),1);
    }
  }
  if(s.weapon_effects.size()>64)throw FormatError("Weapon effect journal exceeds retention");
  anchor(p,Anchor::weapon_effect);put(p,s.weapon_effects.size(),1);
  for(const auto &effect:s.weapon_effects) {
    anchor(p,Anchor::weapon_effect,effect.serial);
    for(auto word:{effect.serial,effect.tick,effect.unit,effect.weapon,effect.effect,effect.a_bits,effect.b_bits,
        effect.colors.a,effect.colors.b,effect.source_instance})put(p,word,4);
    put(p,unsigned(effect.source_presentation)|(unsigned(effect.source_scheduled)<<1)|
        (unsigned(effect.source_locations_observed)<<2),1);
    for(float f:{effect.velocity.x,effect.velocity.y,effect.velocity.z})put_float(p,f);
    if(effect.source_locations.size()>512 || (!effect.source_locations_observed && !effect.source_locations.empty()))
      throw FormatError("Invalid source firing location bank");
    put(p,effect.source_locations.size(),2);
    for(const auto &location:effect.source_locations) {
      put(p,location.name,4);const auto &t=location.frame;put_float(p,t.scale);
      for(float value:{t.position.x,t.position.y,t.position.z})put_float(p,value);
      for(const auto &axis:t.basis)for(float value:{axis.x,axis.y,axis.z})put_float(p,value);
    }
  }
  if(stream_version>=124) {
    validate_native_weapon_zoom_audio_tu15(s.weapon_zoom_audio,s.tick);
    anchor(p,Anchor::weapon_zoom_audio);put(p,s.weapon_zoom_audio.size(),1);
    for(const auto &e:s.weapon_zoom_audio) {
      anchor(p,Anchor::weapon_zoom_audio,e.serial);put(p,e.serial,8);put(p,e.tick,4);
      put(p,e.unit,4);put(p,e.player,4);put(p,e.sound,4);put(p,e.control_bits,4);put(p,e.forced_reset,1);
      if(!e.forced_reset)for(auto byte:e.request)put(p,std::to_integer<unsigned>(byte),1);
    }
  }
  anchor(p,Anchor::damage_voice);put(p,s.unit_damage_voices.size(),1);
  for(const auto &e:s.unit_damage_voices) {
    anchor(p,Anchor::damage_voice,e.serial);
    put(p,e.serial,8);put(p,e.tick,8);put(p,e.target,4);put(p,e.definition,4);put(p,e.report_flags,4);
    for(const auto f:{e.position.x,e.position.y,e.position.z,e.recent_body,e.recent_shield,e.visible_body})put_float(p,f);
  }
  validate_corpses(s);
  anchor(p,Anchor::corpse);put(p,s.corpses.size(),2);
  for(const auto &corpse:s.corpses) {
    anchor(p,Anchor::corpse,corpse.object);
    put(p,corpse.object,4);put(p,corpse.definition,4);put(p,corpse.player,4);put(p,corpse.death_tick,4);
    encode_profile(p,corpse.configuration);
    put(p,corpse.colors.has_value(),1);
    if(corpse.colors)for(const auto &color:*corpse.colors)for(float value:{color.x,color.y,color.z})put_float(p,value);
    for(float value:{corpse.velocity.x,corpse.velocity.y,corpse.velocity.z})put_float(p,value);
    put(p,corpse.physical_state,1);put_float(p,corpse.health);put_float(p,corpse.shield);
    for(const auto &recent:{corpse.damage_feedback.shield,corpse.damage_feedback.body}) {
      put_float(p,recent.visible);put_float(p,recent.accumulated);put(p,std::uint8_t(recent.ticks),1);
    }
  }
  if(s.source_scene_roots.size()>2048 || (!s.source_scene_roots_authoritative && !s.source_scene_roots.empty()))
    throw FormatError("Invalid source scene authority or root count");
  anchor(p,Anchor::scene_root);put(p,s.source_scene_roots_authoritative,1);put(p,s.source_scene_roots.size(),2);
  for(const auto &root:s.source_scene_roots) {
    anchor(p,Anchor::scene_root,root.object);
    if(root.created_tick>s.tick)throw FormatError("Source scene creation follows its snapshot tick");
    if(!std::isfinite(root.velocity.x) || !std::isfinite(root.velocity.y) || !std::isfinite(root.velocity.z))
      throw FormatError("Non-finite source scene velocity");
    put(p,root.object,4);put(p,root.definition,4);put(p,root.placement,4);
    put(p,unsigned(root.visible)|(unsigned(root.has_world_nodes)<<1)|(unsigned(root.frozen)<<2),1);
    put_float(p,root.transform.scale);
    for(const auto &axis:root.transform.basis)for(float value:{axis.x,axis.y,axis.z})put_float(p,value);
    for(float value:{root.transform.position.x,root.transform.position.y,root.transform.position.z})put_float(p,value);
    put(p,root.runtime_flags,4);
    for(float value:{root.velocity.x,root.velocity.y,root.velocity.z})put_float(p,value);
    put(p,root.created_tick,8);
    if(root.render_clusters.size()>512)throw FormatError("Source scene cluster membership exceeds original BSP limit");
    put(p,root.render_clusters.size(),2);int previous_cluster=-1;
    for(const auto cluster:root.render_clusters) {
      if(cluster<=previous_cluster || cluster>=512)throw FormatError("Invalid source scene cluster membership");
      put(p,std::uint16_t(cluster),2);previous_cluster=cluster;
    }
    put(p,root.model_regions.has_value(),1);
    if(root.model_regions) {
      const auto &bank=*root.model_regions;const auto &selection=bank.selection;
      const auto count=selection.permutations.size();
      if(count>16 || selection.states.size()!=count || bank.looping_effects.size()!=count ||
          !selection.resolved() || selection.variant_index < -1 || selection.variant_index>127)
        throw FormatError("Invalid source scene model region bank");
      put(p,std::uint32_t(selection.variant_index),4);put(p,count,1);
      for(unsigned i=0;i<count;++i) {
        const auto &state=selection.states[i];
        put(p,selection.permutations[i],1);put(p,std::uint8_t(state.variant_permutation),1);
        put(p,state.damage,1);put(p,state.properties,1);put(p,bank.looping_effects[i],4);
      }
    }
    validate_source_attached_effects(root.attached_effects);
    put(p,root.attached_effects.size(),2);
    for(const auto &effect:root.attached_effects) {
      put(p,effect.slot,2);put(p,effect.flags,2);
      put(p,effect.instance,4);put(p,effect.definition,4);
      put_float(p,effect.scale_a);put_float(p,effect.scale_b);
      put(p,effect.colors[0],4);put(p,effect.colors[1],4);
      put(p,effect.render.has_value(),1);
      if(effect.render) {
        const auto &render=*effect.render;
        for(auto word:{render.identity,render.attached_owner,render.local_view})put(p,word,4);
        put(p,render.flags,2);
        for(float f:{render.color.x,render.color.y,render.color.z,render.velocity.x,render.velocity.y,render.velocity.z})put_float(p,f);
        put(p,render.root_owner,4);put(p,render.root_type,1);
        const auto &clock=effect.render_clock;
        put(p,clock.flags,2);put(p,std::uint16_t(clock.event),2);put(p,std::uint16_t(clock.previous),2);
        for(float f:{clock.elapsed,clock.target,clock.field_68})put_float(p,f);
      }
      put(p,effect.locations.size(),2);
      for(const auto &location:effect.locations) {
        put(p,location.name,4);put(p,std::uint16_t(location.node),2);
        put_float(p,location.local.scale);
        for(const auto &axis:location.local.basis)for(float f:{axis.x,axis.y,axis.z})put_float(p,f);
        for(float f:{location.local.position.x,location.local.position.y,location.local.position.z})put_float(p,f);
      }
    }
  }
  validate_source_dynamic_objects(s.source_dynamic_objects);
  if(!s.source_scene_roots_authoritative && !s.source_dynamic_objects.empty())
    throw FormatError("Source dynamic objects require the completed source scene authority");
  anchor(p,Anchor::dynamic_object);put(p,s.source_dynamic_objects.size(),2);
  for(const auto &o:s.source_dynamic_objects) {
    anchor(p,Anchor::dynamic_object,o.object);
    put(p,o.object,4);put(p,o.definition,4);put(p,o.parent,4);put(p,o.type,1);
    put(p,unsigned(o.visible)|(unsigned(o.frozen)<<1)|(unsigned(o.has_world_nodes)<<2),1);
    put_float(p,o.transform.scale);
    for(const auto &v:o.transform.basis)for(float f:{v.x,v.y,v.z})put_float(p,f);
    for(const auto v:{o.transform.position,o.velocity,o.sphere.center})for(float f:{v.x,v.y,v.z})put_float(p,f);
    put_float(p,o.sphere.radius);put(p,o.runtime_flags,4);put(p,o.control_flags,2);
    put_float(p,o.camouflage);
    const auto &s=o.regions.selection;put(p,std::bit_cast<std::uint32_t>(s.variant_index),4);put(p,s.permutations.size(),1);
    for(unsigned i=0;i<s.permutations.size();++i) {
      put(p,s.permutations[i],1);put(p,std::uint8_t(s.states[i].variant_permutation),1);
      put(p,s.states[i].damage,1);put(p,s.states[i].properties,1);put(p,o.regions.looping_effects[i],4);
    }
    put(p,o.colors.size(),1);for(auto v:o.colors)for(float f:{v.x,v.y,v.z})put_float(p,f);
  }
  // The bandwidth codec quantizes visual WORLD matrices and their proxy
  // bounds. Keep completed source coverage bounds in the lossless body: they
  // also belong to dynamic objects, lighting and shader selection, and must
  // not be replaced by the codec's rounded, inflated presentation sphere.
  put(p,s.source_body_poses.size(),2);
  for(const auto &pose:s.source_body_poses) {
    anchor(p,Anchor::source_bound,pose.object);put(p,pose.object,4);
    for(float f:{pose.sphere.center.x,pose.sphere.center.y,pose.sphere.center.z,pose.sphere.radius})put_float(p,f);
  }
  const auto poses=encode_source_world_poses(s.source_body_poses_authoritative,s.source_body_poses,body_pose_owners(s),
      stream_version>=parent_frame_pose_protocol?SourceWorldPoseWireFormat::parent_frame:SourceWorldPoseWireFormat::legacy);
  const auto pose_begin=p.size();
  p.insert(p.end(),poses.begin(),poses.end());
  if(layout)layout->poses=std::pair{pose_begin,p.size()};
  if(stream_version>=player_world_model_protocol) {
    validate_player_world_models(s);
    const auto models=encode_source_world_pose_models(s.source_body_poses);
    p.insert(p.end(),models.begin(),models.end());
  }
  validate_source_contrail_snapshot(s.source_contrails);
  anchor(p,Anchor::contrail);put(p,s.source_contrails.authoritative,1);put(p,s.source_contrails.slices.size(),4);
  for(const auto &slice:s.source_contrails.slices) {
    anchor(p,Anchor::contrail,slice.address);
    put(p,slice.address,4);put(p,slice.bytes.size(),4);
    p.insert(p.end(),slice.bytes.begin(),slice.bytes.end());
  }
  struct DecalWriter {
    Packet& bytes;
    void word(std::uint64_t value,unsigned width){put(bytes,value,width);}
    void real(float value){put_float(bytes,value);}
    void anchor(SourceDecalWireAnchorTu15 kind,std::uint32_t id) {
      halo2::anchor(bytes,Anchor(std::uint64_t(Anchor::decal_frame)+unsigned(kind)),id);
    }
  } decals{p};
  encode_source_decal_frame_wire_tu15(decals,s.source_decals);
  if(stream_version>=112) {
    struct EmitterWriter {
      Packet &bytes;
      void word(std::uint64_t value,unsigned width){put(bytes,value,width);}
      void real(float value){put_float(bytes,value);}
      void anchor(SourceObjectLoopEmitterWireAnchorTu15 kind,std::uint32_t id) {
        halo2::anchor(bytes,Anchor(std::uint64_t(Anchor::object_loop_emitters)+unsigned(kind)),id);
      }
    } emitters{p};
    encode_source_object_loop_emitters_wire_tu15(emitters,s.source_object_loop_emitters);
  }
  if(stream_version>=113) {
    // Presentation impulses: the newest serial, then 32 fixed slots by
    // serial mod 32. An empty slot is one zero byte; an occupied one holds
    // 1, the tick, the object and the published 4-byte linear and angular
    // root velocities.
    validate_physics_impulse_journal(s.physics_impulses,s.tick);
    anchor(p,Anchor::physics_impulse);
    put(p,s.physics_impulses.empty()?0u:s.physics_impulses.back().serial,4);
    std::array<const PhysicsImpulseEvent*,physics_impulse_journal_capacity> slots{};
    for(const auto &e:s.physics_impulses)slots[e.serial%physics_impulse_journal_capacity]=&e;
    for(unsigned slot=0;slot<slots.size();++slot) {
      anchor(p,Anchor::physics_impulse,slot);
      const auto *e=slots[slot];
      if(!e){put(p,0,1);continue;}
      put(p,1,1);put(p,e->tick,4);put(p,e->object,4);
      for(const auto v:{e->linear_velocity,e->angular_velocity})
        for(const auto b:physics_impulse_vector_bits(v))put(p,b,1);
    }
  }
  if(stream_version>=114) {
    anchor(p,Anchor::gameplay_fade);put(p,s.source_gameplay_fade.has_value(),1);
    if(s.source_gameplay_fade) {
      const auto bytes=encode_source_gameplay_fade_journal_tu15(*s.source_gameplay_fade);
      put(p,bytes.size(),4);
      // Fixed ring-slot anchors keep a new source frame from resending the
      // entire retained history through the ordinary acknowledged delta path.
      const auto header=source_gameplay_fade_journal_header_wire_tu15;
      if(bytes.size()!=header+s.source_gameplay_fade->slots.size()*source_gameplay_fade_frame_wire_tu15)
        throw FormatError("Original gameplay fade wire extent changed");
      p.insert(p.end(),bytes.begin(),bytes.begin()+header);
      for(unsigned slot=0;slot<s.source_gameplay_fade->slots.size();++slot) {
        anchor(p,Anchor::gameplay_fade_frame,slot);
        const auto begin=bytes.begin()+header+slot*source_gameplay_fade_frame_wire_tu15;
        p.insert(p.end(),begin,begin+source_gameplay_fade_frame_wire_tu15);
      }
    }
  }
  if(stream_version>=125)encode_sound_journal(p,s);
}
MultiplayerState decode_state(Reader &r,std::span<const unsigned> local_ids,unsigned stream_version=protocol_version) {
  if(stream_version<110 || stream_version>protocol_version)throw FormatError("Unsupported native snapshot body version");
  MultiplayerState s;
  s.tick = r.get(4);
  s.source_game_type=int(r.get(1));
  if(s.source_game_type!=1 && s.source_game_type!=2)throw FormatError("Native snapshot has an invalid source world kind");
  s.source_engine=r.integer();
  if(!original_engine_type(s.source_engine))
    throw FormatError("Native snapshot engine has no objective state owner");
  const auto engine_owner=r.get(1);
  if(engine_owner>unsigned(EngineSnapshotOwner::defusal))throw FormatError("Native snapshot has an unknown engine state owner");
  if(s.source_engine==4)s.king=MultiplayerState::KingObjective{r.integer(),std::uint16_t(r.get(2))};
  if(engine_owner==unsigned(EngineSnapshotOwner::original)) {
    auto& entity=s.source_engine_entity.emplace();entity.type=s.source_engine;
    entity.relationship_mask=std::uint16_t(r.get(2));entity.changed=std::uint32_t(r.get(4));
    entity.bytes.resize(source_multiplayer_engine_entity_size_tu15(s.source_engine));
    for(auto& byte:entity.bytes)byte=std::byte(r.get(1));
  }
  if(engine_owner==unsigned(EngineSnapshotOwner::defusal)) {
    auto &d=s.defusal.emplace();auto &rules=s.defusal_rules.emplace();
    d.phase=BombDefusalPhase(r.get(1));d.outcome=BombDefusalOutcome(r.get(1));d.round=unsigned(r.get(1));
    d.remaining=unsigned(r.get(4));d.progress=unsigned(r.get(4));d.attacking_team=int(r.get(1));
    d.winner=std::bit_cast<std::int8_t>(std::uint8_t(r.get(1)));
    d.match_winner=std::bit_cast<std::int8_t>(std::uint8_t(r.get(1)));
    d.site=std::bit_cast<std::int8_t>(std::uint8_t(r.get(1)));
    for(auto &score:d.scores)score=std::uint16_t(r.get(2));
    d.carrier=std::uint32_t(r.get(4));d.actor=std::uint32_t(r.get(4));
    d.bomb_position={r.real(),r.real(),r.real()};for(auto &h:d.roster)h=std::uint32_t(r.get(4));
    const auto count=r.get(1);if(count>16)throw FormatError("Too many replicated bomb sites");
    for(unsigned i=0;i<count;++i) {
      BombSite site;site.marker=std::uint32_t(r.get(4));site.position={r.real(),r.real(),r.real()};site.radius=r.real();d.sites.push_back(site);
    }
    for(auto *ticks:{&rules.round_ticks,&rules.fuse_ticks,&rules.plant_ticks,&rules.defuse_ticks,
        &rules.freeze_ticks,&rules.intermission_ticks,&rules.half_rounds,&rules.wins_needed})*ticks=unsigned(r.get(4));
    validate_bomb_defusal_state(d);
    if(rules.round_ticks<30 || rules.round_ticks>600*30 || !rules.plant_ticks || rules.plant_ticks>180*30 ||
        !rules.defuse_ticks || rules.defuse_ticks>180*30 || rules.fuse_ticks<=rules.defuse_ticks || rules.fuse_ticks>180*30 ||
        rules.freeze_ticks>30*30 || rules.intermission_ticks>30*30 || rules.half_rounds!=12 || rules.wins_needed!=13)
      throw FormatError("Invalid replicated Bomb Defusal rules");
  }
  if(unsigned(engine_snapshot_owner(s))!=engine_owner)throw FormatError("Native snapshot engine state owner differs");
  const auto finished = r.get(1);
  s.finished = finished;
  const auto finalized = r.get(1);s.results_finalized=finalized;
  if(finalized>1 || (finalized && !finished))throw FormatError("Invalid native LAN finalization state");
  s.game_over_countdown=r.integer();const auto fade_started=r.get(1);s.game_over_fade_started=fade_started;
  if(fade_started>1 || s.game_over_countdown<0 || s.game_over_countdown>210 ||
      (!finished && (s.game_over_countdown || fade_started)))
    throw FormatError("Invalid native LAN postgame countdown");
  s.winner = r.integer();
  s.score_limit = r.integer();
  s.round_mode=r.integer();
  if(s.round_mode<0 || s.round_mode>6)throw FormatError("Invalid native round selector");
  // Keep110's exact layout; its unavailable lifecycle is never mistaken for
  // the real phase0/index0/countdown0 required in a111 source publication.
  if(stream_version>=111) {
    s.round_phase=std::bit_cast<std::int16_t>(std::uint16_t(r.get(2)));
    s.round_index=std::bit_cast<std::int16_t>(std::uint16_t(r.get(2)));
    s.round_countdown=r.integer();s.source_round_lifecycle_available=true;
    if(s.round_phase<0 || s.round_phase>3 || s.round_index<0 || s.round_index>31)
      throw FormatError("Invalid native LAN source round lifecycle");
  }
  if(stream_version>=113) {
    const auto mode=netcode_mode_from_wire(unsigned(r.get(1)));
    if(!mode)throw FormatError("Invalid native snapshot netcode mode");
    s.netcode_mode=*mode;
  }
  s.life_limit=r.integer();
  s.time_ticks = r.get(4);
  s.clock_seconds = std::bit_cast<std::int16_t>(std::uint16_t(r.get(2)));
  const auto teams = r.get(1);s.team_mode = teams;
  s.retained_team_mask = r.get(1);
  const auto changing=r.get(1);s.team_changing=changing;s.available_team_mask=r.get(1);
  if(changing>1 || (!teams && (changing || s.available_team_mask)))throw FormatError("Invalid native team policy");
  s.winner_team = std::bit_cast<std::int8_t>(std::uint8_t(r.get(1)));
  for (auto &score : s.team_scores) {
    score = std::bit_cast<std::int16_t>(std::uint16_t(r.get(2)));
    if (score < -30000 || score > 30000) throw FormatError("Invalid native LAN team statistic");
  }
  for(auto& total:s.team_total_scores)total=std::bit_cast<std::int16_t>(std::uint16_t(r.get(2)));
  for(auto& wins:s.team_wins) {
    wins=std::bit_cast<std::int16_t>(std::uint16_t(r.get(2)));
    if(wins < -30000 || wins > 30000)throw FormatError("Invalid native LAN team wins");
  }
  if (teams > 1 || s.winner_team < -1 || s.winner_team > 7 ||
      (s.winner_team != -1 && (!s.finished || !s.team_mode ||
          !(s.retained_team_mask & (1u << unsigned(s.winner_team))))) ||
      (s.team_mode && s.winner != -1) ||
      (!s.team_mode && (s.retained_team_mask || s.winner_team != -1 ||
          std::any_of(s.team_scores.begin(),s.team_scores.end(),[](auto score){return score != 0;}))))
    throw FormatError("Invalid native LAN team state");
  for(auto &team:s.team_statistics)for(auto &value:team)
    value=std::bit_cast<std::int16_t>(std::uint16_t(r.get(2)));
  if(stream_version>=121) {
    const auto available=r.get(1);
    if(available>1 || (available && (!s.finished || !s.results_finalized)))
      throw FormatError("Invalid completed native accuracy publication");
    if(available) {
      s.result_accuracy.emplace();
      for(auto &player:s.result_accuracy->players)for(auto &weapon:player)for(auto &value:weapon) {
        value=std::uint16_t(r.get(2));
        if(value>32767)throw FormatError("Invalid native accuracy counter");
      }
    }
  }
  const auto name_length = r.get(1);
  if (!name_length || name_length > 32 || s.score_limit < 0 ||
      s.score_limit > 32767 || s.life_limit<0 || s.life_limit>32767 || s.time_ticks > 86400 * 30)
    throw FormatError("Invalid LAN match rules");
  s.variant_name.clear();
  for (unsigned i = 0; i < name_length; ++i) {
    const auto c = r.get(1);
    if (c < 32)
      throw FormatError("Invalid LAN variant name");
    s.variant_name += char(c);
  }
  if (finished > 1 || s.winner < -1 || s.winner >= int(multiplayer_capacity))
    throw FormatError("Invalid LAN match state");
  for (auto &u : s.players) {
    const auto flags = r.get(1);
    if (flags > 7)
      throw FormatError("Invalid LAN player flags");
    u.connected = flags & 1;
    u.dead = flags & 2;
    u.reload_empty = flags & 4;
    if (!u.connected)
      continue;
    u.position = {r.real(), r.real(), r.real()};
    u.yaw = r.real();
    u.pitch = r.real();
    u.crouch = r.real();
    u.health = r.real();
    u.shield = r.real();
    for(auto *recent:{&u.damage_feedback.shield,&u.damage_feedback.body}) {
      recent->visible=r.real();recent->accumulated=r.real();
      recent->ticks=std::bit_cast<std::int8_t>(std::uint8_t(r.get(1)));
    }
    const auto recharging=r.get(1);if(recharging>1)throw FormatError("Invalid shield recharge state");
    u.shield_recharging=bool(recharging);
    u.weapon = r.get(4);
    u.loaded = r.integer();
    u.reserve = r.integer();
    auto statistic = [&] {
      const auto value = std::bit_cast<std::int16_t>(std::uint16_t(r.get(2)));
      if (value < -30000 || value > 30000)
        throw FormatError("Invalid native LAN statistic");
      return int(value);
    };
    u.score = statistic(); u.kills = statistic(); u.deaths = statistic();
    u.assists = statistic(); u.suicides = statistic();
    u.total_score=std::bit_cast<std::int16_t>(std::uint16_t(r.get(2)));
    u.wins=std::int16_t(statistic());u.source_respawn_countdown=r.integer();
    u.source_respawn_seconds=r.integer();
    const auto status_present=r.get(1);
    if(status_present>1)throw FormatError("Invalid native player status presence");
    if(status_present) {
      SourcePlayerStatusStateTu15 status;
      status.status=r.integer();
      status.lifecycle=std::bit_cast<std::int16_t>(std::uint16_t(r.get(2)));
      const auto special=r.get(1);
      if(special>1)throw FormatError("Invalid native player status mode");
      status.special_mode=bool(special);
      status.options_state=std::uint8_t(r.get(1));status.engine_status=r.integer();
      const auto gate_present=r.get(1);
      if(gate_present>1)throw FormatError("Invalid native scoreboard gate presence");
      if(gate_present) {
        SourcePlayerScoreboardGateTu15 gate;
        gate.tick=r.integer();gate.respawn_seconds=r.integer();gate.life_limit=r.integer();
        gate.current_unit=r.get(4);gate.player_flags=std::uint16_t(r.get(2));
        gate.lives_remaining=std::bit_cast<std::int16_t>(std::uint16_t(r.get(2)));
        gate.lifecycle=std::bit_cast<std::int16_t>(std::uint16_t(r.get(2)));
        gate.options_state=std::uint8_t(r.get(1));gate.engine_status=r.integer();
        const auto excluded=r.get(1);
        if(excluded>1)throw FormatError("Invalid native scoreboard observer exclusion");
        gate.death_observer_excluded=bool(excluded);status.scoreboard_gate=gate;
      }
      u.source_status=status;
    }
    u.source_lives_remaining=std::bit_cast<std::int16_t>(std::uint16_t(r.get(2)));
    u.source_king_inside_ticks=std::bit_cast<std::int16_t>(std::uint16_t(r.get(2)));
    auto &objectives=u.source_hud_objectives;
    const auto charge_visible=r.get(1);
    if(charge_visible>1)throw FormatError("Invalid native objective HUD charge flag");
    objectives.charge_visible=charge_visible!=0;objectives.charge_fraction=r.real();
    objectives.territory_count=r.get(1);
    if(objectives.territory_count>8)throw FormatError("Invalid native objective HUD meter count");
    for(unsigned n=0;n<objectives.territory_count;++n)
      objectives.territories[n]={std::uint32_t(r.get(4)),r.real()};
    u.shot_tick = r.get(4);
    u.reload_tick = r.get(4);
    u.reload_seconds = r.real();
    u.weapon_shader={std::uint32_t(r.get(4)),std::uint32_t(r.get(4)),std::bit_cast<float>(std::uint32_t(r.get(4))),
        std::bit_cast<float>(std::uint32_t(r.get(4)))};u.ammunition_available=r.integer();
    u.weapon_trigger={std::uint16_t(r.get(2)),std::bit_cast<std::int16_t>(std::uint16_t(r.get(2))),std::uint8_t(r.get(1)),std::uint8_t(r.get(1))};
    const auto target_flags=r.get(1);
    if(target_flags>3u)throw FormatError("Invalid LAN weapon HUD target flags");
    u.weapon_trigger.target_acquired=target_flags&1u;
    if(target_flags&2u)u.weapon_trigger.target_position=std::array{r.real(),r.real(),r.real()};
    u.velocity={r.real(),r.real(),r.real()};
    u.native_forward=r.real();u.native_right=r.real();
    const auto support_flags=r.get(1);u.native_support_material=std::uint16_t(r.get(2));
    if(support_flags>3||std::abs(u.native_forward)>1||std::abs(u.native_right)>1)
      throw FormatError("Invalid native LAN presentation controls/support");
    u.native_grounded=support_flags&1;u.native_crouching=support_flags&2;
    u.melee_action.activity=r.get(4);u.melee_action.started=r.get(4);
    u.melee_action.modifiers=std::uint8_t(r.get(1));u.melee_action.speed_modifier=std::uint8_t(r.get(1));
    for(auto *v:{&u.melee_action.progress,&u.melee_action.impact,&u.melee_action.recovery,&u.melee_action.duration})
      *v=std::bit_cast<std::int8_t>(std::uint8_t(r.get(1)));
    if(u.melee_action.active() && (!valid_native_melee_activity(u.melee_action.activity) ||
        u.melee_action.progress<0 || u.melee_action.progress>=u.melee_action.duration || u.melee_action.started>s.tick))
      throw FormatError("Invalid native LAN melee animation");
    u.landing={std::bit_cast<std::int16_t>(std::uint16_t(r.get(2))),
        std::bit_cast<std::int8_t>(std::uint8_t(r.get(1))),std::bit_cast<std::int8_t>(std::uint8_t(r.get(1)))};
    if(u.landing.kind< -1 || u.landing.kind>1 || u.landing.elapsed<0 || u.landing.duration<0 ||
       (u.landing.kind==-1?(u.landing.elapsed!=0 || u.landing.duration!=0):
                          (u.landing.duration==0 || u.landing.elapsed>=u.landing.duration)))
      throw FormatError("Invalid native LAN landing state");
    const auto grenades=decode_native_grenades(std::uint8_t(r.get(1)));
    u.grenades=grenades.counts;u.grenade_current=grenades.selected;
    for(auto&b:u.grenade_action.source)b=std::byte(r.get(1));
    u.grenade_action.graph=r.get(4);u.grenade_action.clip=r.get(4);u.grenade_action.activity=r.get(4);
    u.grenade_action.frame=r.real();const auto grenade_active=r.get(1);
    if(grenade_active>1 || u.grenade_action.phase()>3 || u.grenade_action.frame<0 ||
        (grenade_active&&(u.grenade_action.graph==null_datum||u.grenade_action.clip==null_datum||
          (u.grenade_action.activity!=0x0d000021 && u.grenade_action.activity!=0x1000006c))))
      throw FormatError("Invalid native LAN grenade action");
    u.grenade_action.animation_active=grenade_active;
    const auto name_size=r.get(2);
    for(unsigned i=0;i<name_size;++i)u.name+=char(r.get(1));
    u.source_player=r.get(4);u.source_unit=r.get(4);u.source_weapon=r.get(4);
    u.source_previous_unit=r.get(4);u.source_death_tick=r.get(4);
    const auto camera_present=r.get(1);
    if(camera_present>1)throw FormatError("Invalid native death camera presence");
    if(camera_present) {
      NativeDeathCameraView camera;
      camera.position={r.real(),r.real(),r.real()};camera.forward={r.real(),r.real(),r.real()};
      camera.up={r.real(),r.real(),r.real()};camera.horizontal_fov=r.real();camera.aim_displacement=r.real();u.source_death_camera=camera;
      if(std::find(local_ids.begin(),local_ids.end(),unsigned(&u-s.players.data()))==local_ids.end())
        throw FormatError("Native death camera belongs to another peer");
      validate_death_camera(u);
    }
    u.source_flags=r.get(2);
    u.source_membership=std::bit_cast<std::int16_t>(std::uint16_t(r.get(2)));
    u.source_ffa_identity=r.get(1);
    u.source_teleport_serial=r.get(4);
    u.source_teleport_sound=r.get(4);
    for(auto &row:u.source_messages.rows)for(auto &value:row)value=std::byte(r.get(1));
    validate_source_hud_messages(u.source_messages);
    const auto waypoints=r.get(1);if(waypoints>64)throw FormatError("Excessive original objective waypoints");
    u.source_objective_presentation.waypoints.resize(waypoints);
    for(auto& waypoint:u.source_objective_presentation.waypoints)for(auto& value:waypoint.bytes)value=std::byte(r.get(1));
    const auto goals=r.get(1);if(goals>18)throw FormatError("Excessive authored objective goals");
    for(unsigned i=0;i<goals;++i) {
      SourceObjectiveGoalTu15 goal;goal.shader=r.get(4);goal.designator=std::bit_cast<std::int32_t>(std::uint32_t(r.get(4)));
      goal.center={r.real(),r.real(),r.real()};goal.color={r.real(),r.real(),r.real()};
      goal.radius=r.real();goal.distance_scale=r.real();u.source_objective_presentation.goals.push_back(goal);
    }
    validate_objective_presentation(u.source_objective_presentation,s.source_engine);
    u.source_configuration=decode_profile(r);
    if(u.source_membership==-1) {
      if(s.source_game_type!=2 || !detail::native_nonplaying_member_candidate(u))
        throw FormatError("Invalid nonplaying native LAN source participation");
    } else detail::validate_native_source_membership(s,u);
    u.source_zoom.current=std::bit_cast<std::int8_t>(std::uint8_t(r.get(1)));
    u.source_zoom.requested=std::bit_cast<std::int8_t>(std::uint8_t(r.get(1)));
    u.source_zoom.motion=r.get(4);u.zoom_reset_serial=r.get(4);
    u.source_zoom_magazine_mode=std::bit_cast<std::int16_t>(std::uint16_t(r.get(2)));
    u.source_parent=r.get(4);u.source_seat=std::bit_cast<std::int16_t>(std::uint16_t(r.get(2)));u.source_action_word=r.get(4);u.source_unit_10a=r.get(1);
    if(r.get(1)) {
      NativeDeathCameraView view;view.position={r.real(),r.real(),r.real()};
      view.forward={r.real(),r.real(),r.real()};view.up={r.real(),r.real(),r.real()};
      view.horizontal_fov=r.real();view.aim_displacement=r.real();view.camera_mode=r.get(1);u.source_vehicle_camera=view;
    }
    validate_vehicle_camera(u);
    if(stream_version>=ordinary_player_camera_protocol) {
      const auto present=r.get(1);
      if(present>1)throw FormatError("Invalid ordinary player camera presence");
      if(present) {
        if(std::find(local_ids.begin(),local_ids.end(),unsigned(&u-s.players.data()))==local_ids.end())
          throw FormatError("Ordinary player camera belongs to another peer");
        NativeDeathCameraView view;view.position={r.real(),r.real(),r.real()};
        view.forward={r.real(),r.real(),r.real()};view.up={r.real(),r.real(),r.real()};
        view.horizontal_fov=r.real();view.aim_displacement=r.real();view.camera_mode=r.get(1);
        u.source_player_camera=view;validate_player_camera(u);
      }
    }
    auto &prompt=u.action_prompt;
    prompt.target.action=std::bit_cast<std::int16_t>(std::uint16_t(r.get(2)));
    prompt.target.index=std::bit_cast<std::int16_t>(std::uint16_t(r.get(2)));
    prompt.target.object=r.get(4);prompt.definition=r.get(4);prompt.message=r.get(4);
    if((prompt.target.action<0 || prompt.target.action>8) ||
        (prompt.target.action==0 && (prompt.target.object!=null_datum || prompt.definition!=null_datum || prompt.message || prompt.target.index)) ||
        (prompt.target.action!=0 && (prompt.target.object==null_datum || prompt.definition==null_datum)) ||
        (prompt.target.action==3 && (!prompt.message || prompt.target.index)) ||
        ((prompt.target.action==2 || prompt.target.action==8) && (prompt.target.index || prompt.message)) ||
        (prompt.target.action>=4 && prompt.target.action<=6 && (prompt.target.index<0 || prompt.message)) ||
        ((prompt.target.action==1 || prompt.target.action==7) && (prompt.target.index<=0 || prompt.target.index>15 || prompt.message)))
      throw FormatError("Invalid native action prompt context");
    // Inactive disruption can leave negative primary until the next fade.
    // Preserve finite source values; rendering owns its separate clamp.
    u.source_camouflage.primary=r.real();u.source_camouflage.secondary=r.real();
    u.source_camouflage.fade_speed=r.real();
    u.source_hud_zoom_mask=r.get(2);
    u.source_hud_target_flags=r.get(4);
    const auto autoaimed=r.get(1);
    if(autoaimed>1u)throw FormatError("Invalid LAN source HUD autoaim input");
    u.source_hud_autoaimed=autoaimed;
    u.source_vehicle_hud=decode_vehicle_hud(r);
    u.motion_sensor_control=r.get(1);
    if(u.motion_sensor_control&~0x21u)throw FormatError("Invalid native radar control flags");
    const auto clock_present=r.get(1);
    if(clock_present>1 || (clock_present && (u.source_unit==null_datum || u.source_weapon==null_datum)))
      throw FormatError("Invalid native LAN first-person clock binding");
    u.first_person_clock.present=clock_present;
    if(clock_present) {
      u.first_person_clock.origin=decode_fp_channel(r);u.first_person_clock.current=decode_fp_channel(r);
    }
    auto &offhand=u.secondary_weapon;
    offhand.definition=r.get(4);offhand.datum=r.get(4);offhand.loaded=r.integer();offhand.reserve=r.integer();
    offhand.shot_tick=r.get(4);offhand.reload_tick=r.get(4);offhand.reload_seconds=r.real();
    const auto empty=r.get(1),present=r.get(1);
    offhand.shader={std::uint32_t(r.get(4)),std::uint32_t(r.get(4)),std::bit_cast<float>(std::uint32_t(r.get(4))),
        std::bit_cast<float>(std::uint32_t(r.get(4)))};offhand.ammunition_available=r.integer();
    offhand.magazine_mode=std::bit_cast<std::int16_t>(std::uint16_t(r.get(2)));
    offhand.trigger={std::uint16_t(r.get(2)),std::bit_cast<std::int16_t>(std::uint16_t(r.get(2))),std::uint8_t(r.get(1)),std::uint8_t(r.get(1))};
    const auto secondary_target_flags=r.get(1);
    if(secondary_target_flags>3u)throw FormatError("Invalid LAN secondary HUD target flags");
    offhand.trigger.target_acquired=secondary_target_flags&1u;
    if(secondary_target_flags&2u)offhand.trigger.target_position=std::array{r.real(),r.real(),r.real()};
    if(empty>1 || present>1 || offhand.loaded<0 || offhand.reserve<0 || offhand.reload_seconds<0 ||
        ((offhand.datum==null_datum)!=(offhand.definition==null_datum)) ||
        (offhand.datum!=null_datum && (u.source_unit==null_datum || offhand.datum==u.source_weapon)) ||
        (present && offhand.datum==null_datum))throw FormatError("Invalid LAN secondary weapon");
    offhand.reload_empty=empty;offhand.clock.present=present;
    if(present){offhand.clock.origin=decode_fp_channel(r);offhand.clock.current=decode_fp_channel(r);}
    auto &effect=u.weapon_effect;
    effect.serial=r.get(4);effect.tick=r.get(4);effect.unit=r.get(4);effect.weapon=r.get(4);
    effect.effect=r.get(4);effect.a_bits=r.get(4);effect.b_bits=r.get(4);
    if(stream_version>=115) {
      const auto present=r.get(1);const auto slot=unsigned(&u-s.players.data());
      if(present>1 || (present && std::find(local_ids.begin(),local_ids.end(),slot)==local_ids.end()))
        throw FormatError("Native LAN first-person packet is not recipient-local");
      if(present) {
        const auto bytes=r.get(2);
        if(!bytes || bytes>32768 || bytes>r.p.size()-r.at)throw FormatError("Native LAN first-person packet extent is invalid");
        auto decoded=source_decode_first_person_packet_tu15(std::span(r.p).subspan(r.at,bytes));
        if(decoded.consumed!=bytes)throw FormatError("Trailing native LAN first-person packet bytes");r.at+=bytes;
        auto &pose=decoded.packet;auto expected=pose.temporal.identity;
        expected.player=u.source_player;expected.unit=u.source_unit;
        expected.representation=source_session_player_representation(u.source_configuration,s.source_game_type);
        expected.weapons={u.source_weapon,u.secondary_weapon.datum};expected.weapon_definitions={u.source_weapon==null_datum?null_datum:u.weapon,u.secondary_weapon.definition};
        source_validate_first_person_packet_tu15(pose,expected);
        if(!u.connected || u.dead || u.source_unit==null_datum || pose.temporal.source_tick+1u!=s.tick)
          throw FormatError("Native LAN first-person packet has no completed recipient phase");
        u.first_person_pose=std::move(pose);
      }
    }
    if(stream_version>=116)u.native_physical_state=r.get(1);
    if(effect.serial && (effect.tick>s.tick || effect.unit==null_datum || effect.weapon==null_datum || effect.effect==null_datum))
      throw FormatError("Invalid native LAN weapon effect owner");
    if(u.source_hud_zoom_mask&~std::uint16_t(0x5c0))
      throw FormatError("Invalid LAN source zoom HUD mask");
    if(u.source_hud_target_flags&~0x1fu)throw FormatError("Invalid LAN source HUD aim flags");
    const auto slot=std::size_t(&u-s.players.data());
    if(u.source_player==null_datum || (u.source_player&0xffffu)!=slot ||
        (u.source_unit==null_datum && u.source_weapon!=null_datum))
      throw FormatError("Invalid LAN roster binding identities");
    if (u.loaded < 0 || u.reserve < 0 || u.kills < 0 || u.deaths < 0 ||
        u.assists < 0 || u.suicides < 0 ||
        std::abs(u.position.x) > 1e6 || std::abs(u.position.y) > 1e6 ||
        std::abs(u.position.z) > 1e6)
      throw FormatError("Invalid LAN player state");
  }
  for(auto id:local_ids) {
    auto &u=s.players.at(id);
    if(!u.connected || u.source_player==null_datum ||
        (u.source_unit==null_datum && u.source_weapon!=null_datum))
      throw FormatError("Invalid LAN current binding identities");
  }
  const auto world_count=r.get(2);if(world_count>2048)throw FormatError("Native world weapon capacity exceeded");
  std::set<std::uint32_t> world_handles;
  for(unsigned i=0;i<world_count;++i) {
    WorldWeaponPresentation w;w.handle=r.get(4);w.definition=r.get(4);
    w.position={r.real(),r.real(),r.real()};w.forward={r.real(),r.real(),r.real()};w.up={r.real(),r.real(),r.real()};
    w.loaded=r.integer();w.reserve=r.integer();
    w.shader={std::uint32_t(r.get(4)),std::uint32_t(r.get(4)),std::bit_cast<float>(std::uint32_t(r.get(4))),
        std::bit_cast<float>(std::uint32_t(r.get(4)))};
    if(w.handle==null_datum || w.definition==null_datum || w.loaded<0 || w.reserve<0 ||
        !world_handles.insert(w.handle).second)throw FormatError("Invalid LAN world weapon");
    s.world_weapons.push_back(w);
  }
  const auto vehicle_count=r.get(2);if(vehicle_count>2048)throw FormatError("Native vehicle capacity exceeded");
  std::set<std::uint32_t> vehicle_handles;
  for(unsigned i=0;i<vehicle_count;++i){WorldVehiclePresentation v;v.handle=r.get(4);v.placement=r.get(4);v.transform.scale=r.real();
    v.transform.position={r.real(),r.real(),r.real()};for(auto &b:v.transform.basis)b={r.real(),r.real(),r.real()};
    v.lighting_owner=r.get(4);v.lighting_definition=r.get(4);v.lighting_origin={r.real(),r.real(),r.real()};v.lighting_velocity={r.real(),r.real(),r.real()};
    v.lighting_flags=r.get(4);const auto frozen=r.get(1);if(frozen>1)throw FormatError("Invalid LAN vehicle lighting freeze flag");v.lighting_frozen=frozen!=0;
    v.geometry_flags=r.get(4);v.geometry_control_flags=r.get(2);
    const auto has_regions=r.get(1);if(has_regions>1)throw FormatError("Invalid native vehicle model region presence");
    if(has_regions) {
      v.regions.emplace();auto &bank=*v.regions;auto &selection=bank.selection;
      selection.variant_index=r.integer();const auto count=r.get(1);
      if(count>16 || selection.variant_index < -1 || selection.variant_index>127)throw FormatError("Invalid native vehicle model region bank");
      for(unsigned n=0;n<count;++n) {
        selection.permutations.push_back(r.get(1));SourceInitialModelRegionState state;
        state.variant_permutation=std::bit_cast<std::int8_t>(std::uint8_t(r.get(1)));state.damage=r.get(1);state.properties=r.get(1);
        selection.states.push_back(state);bank.looping_effects.push_back(r.get(4));
      }
    }
    if((v.lighting_owner==null_datum)!=(v.lighting_definition==null_datum))throw FormatError("Invalid LAN vehicle lighting owner");
    if(v.handle==null_datum || !vehicle_handles.insert(v.handle).second || !(v.transform.scale>0) || v.placement>=65536)throw FormatError("Invalid LAN vehicle identity");
    s.world_vehicles.push_back(v);}
  // PROP_REMOVAL_BANK: matching encoder block; later banks follow this one.
  const auto projectile_count=r.get(2);
  if(projectile_count>1024)throw FormatError("Native projectile capacity exceeded");
  std::set<std::uint32_t> projectile_handles;
  for(unsigned i=0;i<projectile_count;++i) {
    NativeWeaponProjectile row;row.datum=r.get(4);row.definition=r.get(4);
    row.position={r.real(),r.real(),r.real()};row.velocity={r.real(),r.real(),r.real()};
    row.forward={r.real(),r.real(),r.real()};row.up={r.real(),r.real(),r.real()};
    row.traveled=r.real();
    if(row.datum==null_datum || row.definition==null_datum || !projectile_handles.insert(row.datum).second)
      throw FormatError("Invalid native projectile identity");
    s.weapon_projectiles.push_back(row);
  }
  const auto prop_count=r.get(2);
  if(prop_count>2048)throw FormatError("Native LAN prop removal bank exceeds scene capacity");
  std::set<std::uint32_t> prop_handles,prop_placements;
  for(unsigned i=0;i<prop_count;++i){
    PropRemoval row{std::uint32_t(r.get(4)),std::uint32_t(r.get(4)),std::uint32_t(r.get(4))};
    row.effect=r.get(4);row.event_tick=r.get(8);
    row.effect_position={r.real(),r.real(),r.real()};row.effect_forward={r.real(),r.real(),r.real()};
    if(row.handle==null_datum || !(row.handle>>16) || (row.handle&0xffff)>=2048 ||
        row.event_tick>s.tick ||
        !prop_handles.insert(row.handle).second || !prop_placements.insert(row.placement).second)
      throw FormatError("Invalid native LAN prop removal identity");
    s.prop_removals.push_back(row);
  }
  const auto region_count=r.get(2);if(region_count>2048)throw FormatError("Native prop region bank exceeds scene capacity");
  std::set<std::uint32_t> region_handles,region_placements;
  for(unsigned n=0;n<region_count;++n){
    PropRegionSnapshot row{std::uint32_t(r.get(4)),std::uint32_t(r.get(4)),std::uint32_t(r.get(4))};
    auto &selection=row.regions.selection;selection.variant_index=std::bit_cast<std::int32_t>(std::uint32_t(r.get(4)));
    const auto count=r.get(1);
    if(row.handle==null_datum || !(row.handle>>16) || (row.handle&0xffff)>=2048 || row.definition==null_datum ||
        !region_handles.insert(row.handle).second || !region_placements.insert(row.placement).second ||
        count>16 || selection.variant_index < -1 || selection.variant_index>127)
      throw FormatError("Invalid native prop region bank");
    for(unsigned i=0;i<count;++i){selection.permutations.push_back(r.get(1));
      SourceInitialModelRegionState state;state.variant_permutation=std::bit_cast<std::int8_t>(std::uint8_t(r.get(1)));
      state.damage=r.get(1);state.properties=r.get(1);selection.states.push_back(state);
      row.regions.looping_effects.push_back(r.get(4));
    }
    s.prop_regions.push_back(std::move(row));
  }
  s.devices=decode_devices(r,s.tick);
  const auto device_events=r.get(1);
  if(device_events>64)throw FormatError("native device event journal exceeds retention");
  for(unsigned i=0;i<device_events;++i){
    SourceDeviceWorldEvent e;e.serial=r.get(8);e.tick=r.get(8);e.handle=r.get(4);e.tag=r.get(4);
    s.device_events.push_back(e);
  }
  validate_source_device_events(s.device_events,s.tick);
  const auto rumble_count=r.get(1);if(rumble_count>64)throw FormatError("Rumble journal exceeds retention");
  for(unsigned i=0;i<rumble_count;++i) {
    RumbleJournalEvent row;row.serial=r.get(8);row.tick=r.get(8);row.event.definition=r.get(4);row.event.owner=int(r.get(1))-1;
    const auto shielded=r.get(1);if(shielded>1)throw FormatError("Invalid rumble shield selector");row.event.shielded=shielded;row.event.scale=r.real();
    row.event.flash_scale=r.real();const auto seated=r.get(1);if(seated>1)throw FormatError("Invalid player effect seat selector");row.event.seated=seated;
    s.rumble_events.push_back(row);
  }
  validate_rumble_journal(s.rumble_events,s.tick);
  const auto grenade_count=r.get(2);if(grenade_count>1024)throw FormatError("Native LAN grenade bank exceeds capacity");
  std::set<std::uint32_t> grenade_datums;
  for(unsigned i=0;i<grenade_count;++i){
    NativeGrenadeProjectile g;
    g.datum=r.get(4);g.definition=r.get(4);g.parent=r.get(4);g.player=r.get(4);g.unit=r.get(4);g.flags=r.get(4);
    g.designator=std::bit_cast<std::int16_t>(std::uint16_t(r.get(2)));
    g.type=std::bit_cast<std::int16_t>(std::uint16_t(r.get(2)));g.native_owner=std::bit_cast<std::int32_t>(std::uint32_t(r.get(4)));
    g.state=std::bit_cast<std::int16_t>(std::uint16_t(r.get(2)));g.age=std::bit_cast<std::int16_t>(std::uint16_t(r.get(2)));
    g.position={r.real(),r.real(),r.real()};g.velocity={r.real(),r.real(),r.real()};
    g.forward={r.real(),r.real(),r.real()};g.up={r.real(),r.real(),r.real()};
    g.timer=r.real();g.timer_step=r.real();g.arming=r.real();g.arming_step=r.real();g.traveled=r.real();
    if(g.datum==null_datum||!(g.datum>>16)||(g.datum&0xffffu)>=2048||!grenade_datums.insert(g.datum).second||
        g.definition==null_datum||g.unit==null_datum||g.type<0||g.type>1||g.native_owner< -1||g.native_owner>14||
        g.state<0||g.state>2||g.timer<0||g.timer_step<0||g.arming<0||g.arming_step<0||g.traveled<0||
        std::abs(g.position.x)>1e6||std::abs(g.position.y)>1e6||std::abs(g.position.z)>1e6)
      throw FormatError("Invalid native LAN grenade projectile");
    s.grenade_projectiles.push_back(g);
  }
  const auto detonation_count=r.get(1);
  if(detonation_count>64)throw FormatError("Native LAN detonation bank exceeds retention");
  std::uint64_t previous_serial{};
  for(unsigned i=0;i<detonation_count;++i){
    NativeGrenadeDetonation e;e.serial=r.get(8);e.tick=r.get(8);
    // A remote presentation packet does not own this local native pool.
    e.source_effect_instance=null_datum;
    e.projectile=r.get(4);e.definition=r.get(4);e.effect=r.get(4);e.player=r.get(4);e.unit=r.get(4);
    e.position={r.real(),r.real(),r.real()};e.forward={r.real(),r.real(),r.real()};e.up={r.real(),r.real(),r.real()};
    e.colors={std::uint32_t(r.get(4)),std::uint32_t(r.get(4))};
    e.controls={r.real(),r.real()};
    const auto render_present=r.get(1);
    if(render_present>1)throw FormatError("Invalid LAN effect render presence");
    if(render_present) {
      auto &render=e.replica_render.emplace();
      render.identity=r.get(4);render.attached_owner=r.get(4);render.local_view=r.get(4);render.flags=r.get(2);
      render.color={r.real(),r.real(),r.real()};render.velocity={r.real(),r.real(),r.real()};
      render.root_owner=r.get(4);render.root_type=r.get(1);
      validate_source_effect_replica_render_tu15(render);
    }
    const auto locations=r.get(1);
    if(locations>32)throw FormatError("Source explosion location bank exceeds original capacity");
    for(unsigned n=0;n<locations;++n) {
      SourceEffectLocation location;location.name=r.get(4);auto &t=location.frame;t.scale=r.real();
      t.position={r.real(),r.real(),r.real()};for(auto &axis:t.basis)axis={r.real(),r.real(),r.real()};
      if(location.name==null_datum || std::abs(t.scale)>1e6 ||
          std::abs(t.position.x)>1e6 || std::abs(t.position.y)>1e6 || std::abs(t.position.z)>1e6)
        throw FormatError("Invalid LAN source explosion location");
      for(const auto &axis:t.basis)if(std::abs(axis.x)>2.f || std::abs(axis.y)>2.f || std::abs(axis.z)>2.f)
        throw FormatError("Invalid LAN source explosion location basis");
      e.source_locations.push_back(location);
    }
    if(!e.serial||e.serial<=previous_serial||e.tick>s.tick||e.projectile==null_datum||!(e.projectile>>16)||
        (e.projectile&0xffffu)>=2048||e.definition==null_datum||e.unit==null_datum||
        std::abs(e.position.x)>1e6||std::abs(e.position.y)>1e6||std::abs(e.position.z)>1e6)
      throw FormatError("Invalid native LAN grenade detonation");
    previous_serial=e.serial;s.grenade_detonations.push_back(e);
  }
  const auto impact_count=r.get(1);
  if(impact_count>64)throw FormatError("Native LAN impact bank exceeds retention");
  previous_serial=0;
  for(unsigned i=0;i<impact_count;++i){
    BulletImpact e;e.serial=r.get(8);e.tick=r.get(8);e.projectile=r.get(4);e.weapon=r.get(4);
    e.material=std::int16_t(r.get(2));const auto terrain=r.get(1);e.terrain=terrain;
    e.position={r.real(),r.real(),r.real()};e.normal={r.real(),r.real(),r.real()};e.incoming={r.real(),r.real(),r.real()};
    const auto presentation=r.get(1);
    if(presentation>1)throw FormatError("Invalid native LAN impact presentation presence");
    if(presentation){
      const auto response=std::int16_t(r.get(2));const auto admitted=r.get(1);
      const auto scale_a=r.real(),scale_b=r.real();
      if(admitted>1 || scale_a<0 || scale_a>1 || scale_b<0 || scale_b>1)
        throw FormatError("Invalid native LAN impact presentation");
      e.presentation=SourceProjectileImpactPresentation{response,scale_a,scale_b,bool(admitted)};
    }
    const auto squared=[](Vec3 v){return v.x*v.x+v.y*v.y+v.z*v.z;};
    if(!e.serial || e.serial<=previous_serial || e.tick>s.tick || e.weapon==null_datum || terrain>1 ||
        e.material < -1 || squared(e.normal)<.5f || squared(e.normal)>1.5f ||
        squared(e.incoming)<.5f || squared(e.incoming)>1.5f ||
        std::abs(e.position.x)>1e6 || std::abs(e.position.y)>1e6 || std::abs(e.position.z)>1e6)
      throw FormatError("Invalid native LAN bullet impact");
    previous_serial=e.serial;s.bullet_impacts.push_back(e);
  }
  const auto melee_count=r.get(1);previous_serial=0;
  if(melee_count>64)throw FormatError("Native LAN melee impact bank exceeds retention");
  for(unsigned i=0;i<melee_count;++i){
    MeleeImpact e;e.serial=r.get(8);e.tick=r.get(8);e.attacker=r.get(4);e.weapon=r.get(4);e.damage=r.get(4);e.material=std::int16_t(r.get(2));
    e.position={r.real(),r.real(),r.real()};e.normal={r.real(),r.real(),r.real()};e.forward={r.real(),r.real(),r.real()};e.attacker_position={r.real(),r.real(),r.real()};
    const auto squared=[](Vec3 v){return v.x*v.x+v.y*v.y+v.z*v.z;};
    if(!e.serial || e.serial<=previous_serial || e.tick>s.tick || e.attacker==null_datum || e.weapon==null_datum || e.material<0 ||
        squared(e.normal)<.5f || squared(e.normal)>1.5f || squared(e.forward)<.5f || squared(e.forward)>1.5f ||
        std::abs(e.position.x)>1e6 || std::abs(e.position.y)>1e6 || std::abs(e.position.z)>1e6 ||
        std::abs(e.attacker_position.x)>1e6 || std::abs(e.attacker_position.y)>1e6 || std::abs(e.attacker_position.z)>1e6)
      throw FormatError("Invalid native LAN melee impact");
    previous_serial=e.serial;s.melee_impacts.push_back(e);
  }
  const auto damage_effect_count=r.get(1);
  if(damage_effect_count>64)throw FormatError("Unit damage effect journal exceeds retention");
  for(unsigned i=0;i<damage_effect_count;++i) {
    UnitDamageEffectEvent e;e.serial=r.get(8);e.tick=r.get(8);e.target=r.get(4);
    e.effect.kind=UnitDamageEffectKind(r.get(1));e.effect.datum=r.get(4);
    e.owner.player=r.get(4);e.owner.unit=r.get(4);e.owner.designator=std::int16_t(r.get(2));
    e.colors={std::uint32_t(r.get(4)),std::uint32_t(r.get(4))};
    e.controls={r.real(),r.real()};
    s.unit_damage_effects.push_back(e);
  }
  validate_unit_damage_effect_events(s.unit_damage_effects,s.tick);
  const auto engine_event_count=r.get(1);
  if(engine_event_count>64)throw FormatError("Source engine event journal exceeds retention");
  std::uint32_t previous_engine_event{};
  for(unsigned n=0;n<engine_event_count;++n) {
    SourceMultiplayerEventTu15 event;event.serial=r.get(4);event.tick=r.get(4);event.random_seed=r.get(4);
    for(auto& value:event.words)value=r.get(4);
    event.data=std::uint16_t(r.get(2));event.mode=std::uint8_t(r.get(1));const auto over=r.get(1);
    if(!event.serial || (previous_engine_event && !newer(event.serial,previous_engine_event)) || newer(event.tick,s.tick) ||
        event.mode>5 || over>1 || event.words[0]>10 || event.words[0]==5 || event.words[0]==7)
      throw FormatError("Invalid source engine event publication");
    event.game_over=over!=0;
    for(unsigned i=0;i<event.players.size();++i) {
      auto& player=event.players[i];player.datum=r.get(4);player.flags=std::uint16_t(r.get(2));
      player.membership=std::bit_cast<std::int8_t>(std::uint8_t(r.get(1)));
      if(player.datum!=null_datum && (player.datum&65535u)!=i)
        throw FormatError("Source engine event player salt/slot differs");
    }
    previous_engine_event=event.serial;s.source_engine_events.push_back(std::move(event));
  }
  const auto weapon_effect_count=r.get(1);
  if(weapon_effect_count>64)throw FormatError("Weapon effect journal exceeds retention");
  std::uint32_t previous_effect{};
  for(unsigned i=0;i<weapon_effect_count;++i) {
    NativeWeaponEffectEvent e;e.serial=r.get(4);e.tick=r.get(4);e.unit=r.get(4);e.weapon=r.get(4);
    e.effect=r.get(4);e.a_bits=r.get(4);e.b_bits=r.get(4);e.colors.a=r.get(4);e.colors.b=r.get(4);
    e.source_instance=r.get(4);const auto observed=r.get(1);e.source_presentation=observed&1u;e.source_scheduled=(observed&2u)!=0;
    e.velocity={r.real(),r.real(),r.real()};e.source_locations_observed=(observed&4u)!=0;
    const auto locations=r.get(2);
    if(locations>512 || (!e.source_locations_observed && locations))throw FormatError("Invalid source firing location bank");
    for(unsigned n=0;n<locations;++n) {
      SourceEffectLocation location;location.name=r.get(4);auto &t=location.frame;t.scale=r.real();
      t.position={r.real(),r.real(),r.real()};for(auto &axis:t.basis)axis={r.real(),r.real(),r.real()};
      if(location.name==null_datum || std::abs(t.scale)>1e6 ||
          std::abs(t.position.x)>1e6 || std::abs(t.position.y)>1e6 || std::abs(t.position.z)>1e6)
        throw FormatError("Invalid LAN source firing location");
      for(const auto &axis:t.basis)if(std::abs(axis.x)>2.f || std::abs(axis.y)>2.f || std::abs(axis.z)>2.f)
        throw FormatError("Invalid LAN source firing location basis");
      e.source_locations.push_back(location);
    }
    if(!e.serial || (previous_effect && !newer(e.serial,previous_effect)) || newer(e.tick,s.tick) || observed>7 ||
        e.unit==null_datum || e.weapon==null_datum || e.effect==null_datum ||
        !std::isfinite(e.velocity.x) || !std::isfinite(e.velocity.y) || !std::isfinite(e.velocity.z))
      throw FormatError("Invalid retained weapon effect request");
    previous_effect=e.serial;s.weapon_effects.push_back(e);
    for(auto &player:s.players)if(player.weapon_effect.serial==e.serial)player.weapon_effect=e;
  }
  if(stream_version>=124) {
    const auto count=r.get(1);if(count>64)throw FormatError("Native zoom audio journal exceeds retention");
    for(unsigned n=0;n<count;++n) {
      NativeWeaponZoomAudioEventTu15 e;e.serial=r.get(8);e.tick=r.get(4);e.unit=r.get(4);e.player=r.get(4);
      e.sound=r.get(4);e.control_bits=r.get(4);const auto reset=r.get(1);
      if(reset>1)throw FormatError("Invalid native zoom audio kind");e.forced_reset=reset!=0;
      if(!e.forced_reset)for(auto &byte:e.request)byte=std::byte(r.get(1));
      s.weapon_zoom_audio.push_back(e);
    }
    validate_native_weapon_zoom_audio_tu15(s.weapon_zoom_audio,s.tick);
  }
  const auto voice_count=r.get(1);
  if(voice_count>64)throw FormatError("Unit damage voice journal exceeds retention");
  for(unsigned n=0;n<voice_count;++n) {
    UnitDamageVoiceEvent e;e.serial=r.get(8);e.tick=r.get(8);e.target=r.get(4);e.definition=r.get(4);e.report_flags=r.get(4);
    e.position={r.real(),r.real(),r.real()};e.recent_body=r.real();e.recent_shield=r.real();e.visible_body=r.real();
    s.unit_damage_voices.push_back(e);
  }
  validate_unit_damage_voice_events(s.unit_damage_voices,s.tick);
  const auto corpse_count=r.get(2);
  if(corpse_count>2048)throw FormatError("Native corpse bank exceeds the source object pool");
  for(unsigned n=0;n<corpse_count;++n) {
    MultiplayerState::Corpse corpse;
    corpse.object=r.get(4);corpse.definition=r.get(4);corpse.player=r.get(4);corpse.death_tick=r.get(4);
    corpse.configuration=decode_profile(r);
    const auto has_colors=r.get(1);if(has_colors>1)throw FormatError("Invalid corpse color presence");
    if(has_colors)for(auto &color:corpse.colors.emplace())color={r.real(),r.real(),r.real()};corpse.velocity={r.real(),r.real(),r.real()};
    corpse.physical_state=r.get(1);corpse.health=r.real();corpse.shield=r.real();
    for(auto *recent:{&corpse.damage_feedback.shield,&corpse.damage_feedback.body}) {
      recent->visible=r.real();recent->accumulated=r.real();
      recent->ticks=std::bit_cast<std::int8_t>(std::uint8_t(r.get(1)));
    }
    s.corpses.push_back(std::move(corpse));
  }
  validate_corpses(s);
  const auto scene_authority=r.get(1),scene_count=r.get(2);
  if(scene_authority>1 || scene_count>2048 || (!scene_authority && scene_count))
    throw FormatError("Invalid source scene authority or root count");
  s.source_scene_roots_authoritative=scene_authority;
  std::set<std::uint32_t> scene_objects,scene_placements;
  for(unsigned n=0;n<scene_count;++n) {
    SourceSceneRoot root;root.object=r.get(4);root.definition=r.get(4);root.placement=r.get(4);
    const auto flags=r.get(1);root.visible=flags&1u;root.has_world_nodes=flags&2u;root.frozen=flags&4u;
    root.transform.scale=r.real();for(auto &axis:root.transform.basis)axis={r.real(),r.real(),r.real()};
    root.transform.position={r.real(),r.real(),r.real()};
    root.runtime_flags=r.get(4);root.velocity={r.real(),r.real(),r.real()};
    root.created_tick=r.get(8);
    const auto cluster_count=r.get(2);
    if(cluster_count>512)throw FormatError("Source scene cluster membership exceeds original BSP limit");
    int previous_cluster=-1;
    for(unsigned i=0;i<cluster_count;++i) {
      const auto cluster=r.get(2);
      if(cluster>=512 || int(cluster)<=previous_cluster)throw FormatError("Invalid source scene cluster membership");
      root.render_clusters.push_back(std::int16_t(cluster));previous_cluster=int(cluster);
    }
    const auto has_regions=r.get(1);
    if(has_regions>1)throw FormatError("Invalid source scene model region presence");
    if(has_regions) {
      auto &bank=root.model_regions.emplace();auto &selection=bank.selection;
      selection.variant_index=r.integer();const auto count=r.get(1);
      if(count>16 || selection.variant_index < -1 || selection.variant_index>127)
        throw FormatError("Invalid source scene model region bank");
      for(unsigned i=0;i<count;++i) {
        selection.permutations.push_back(r.get(1));SourceInitialModelRegionState state;
        state.variant_permutation=std::bit_cast<std::int8_t>(std::uint8_t(r.get(1)));
        state.damage=r.get(1);state.properties=r.get(1);
        selection.states.push_back(state);bank.looping_effects.push_back(r.get(4));
      }
    }
    const auto effect_count=r.get(2);
    if(effect_count>4095)throw FormatError("Source effect attachment bank exceeds signed body extent");
    for(unsigned i=0;i<effect_count;++i) {
      SourceAttachedEffect effect;effect.slot=r.get(2);effect.flags=r.get(2);
      effect.instance=r.get(4);effect.definition=r.get(4);
      effect.scale_a=r.real();effect.scale_b=r.real();
      effect.colors={std::uint32_t(r.get(4)),std::uint32_t(r.get(4))};
      const auto render_present=r.get(1);
      if(render_present>1)throw FormatError("Invalid attached effect render presence");
      if(render_present) {
        auto &render=effect.render.emplace();
        render.identity=r.get(4);render.attached_owner=r.get(4);render.local_view=r.get(4);render.flags=r.get(2);
        render.color={r.real(),r.real(),r.real()};render.velocity={r.real(),r.real(),r.real()};
        render.root_owner=r.get(4);render.root_type=r.get(1);
        auto &clock=effect.render_clock;clock.flags=r.get(2);
        clock.event=std::bit_cast<std::int16_t>(std::uint16_t(r.get(2)));
        clock.previous=std::bit_cast<std::int16_t>(std::uint16_t(r.get(2)));
        clock.elapsed=r.real();clock.target=r.real();clock.field_68=r.real();
      }
      const auto location_count=r.get(2);
      if(location_count>512)throw FormatError("Source effect locations exceed their original pool");
      for(unsigned j=0;j<location_count;++j) {
        SourceAttachedEffectLocation location;location.name=r.get(4);
        location.node=std::bit_cast<std::int16_t>(std::uint16_t(r.get(2)));
        location.local.scale=r.real();
        for(auto &axis:location.local.basis)axis={r.real(),r.real(),r.real()};
        location.local.position={r.real(),r.real(),r.real()};effect.locations.push_back(location);
      }
      root.attached_effects.push_back(effect);
    }
    validate_source_attached_effects(root.attached_effects);
    if(root.object==null_datum || !(root.object>>16) || (root.object&65535u)>=2048 ||
        root.definition==null_datum || root.placement>=65536 || flags>7 || !(root.transform.scale>0) || root.created_tick>s.tick ||
        !std::isfinite(root.velocity.x) || !std::isfinite(root.velocity.y) || !std::isfinite(root.velocity.z) ||
        !scene_objects.insert(root.object).second || !scene_placements.insert(root.placement).second)
      throw FormatError("Invalid source scene root identity or frame");
    s.source_scene_roots.push_back(root);
  }
  const auto dynamic_count=r.get(2);
  if(dynamic_count>2048 || (!s.source_scene_roots_authoritative && dynamic_count))
    throw FormatError("Invalid source dynamic object authority/count");
  for(unsigned n=0;n<dynamic_count;++n) {
    SourceDynamicObject o;o.object=r.get(4);o.definition=r.get(4);o.parent=r.get(4);o.type=r.get(1);
    const auto flags=r.get(1);if(flags>7)throw FormatError("Invalid source dynamic visibility flags");
    o.visible=flags&1;o.frozen=flags&2;o.has_world_nodes=flags&4;
    o.transform.scale=r.real();for(auto &v:o.transform.basis)v={r.real(),r.real(),r.real()};
    o.transform.position={r.real(),r.real(),r.real()};o.velocity={r.real(),r.real(),r.real()};
    o.sphere.center={r.real(),r.real(),r.real()};o.sphere.radius=r.real();o.runtime_flags=r.get(4);o.control_flags=r.get(2);
    o.camouflage=r.real();
    auto &model=o.regions.selection;model.variant_index=r.integer();const auto count=r.get(1);
    if(count>16)throw FormatError("Source dynamic region count exceeds original16 slots");
    for(unsigned i=0;i<count;++i) {
      model.permutations.push_back(r.get(1));const auto choice=std::bit_cast<std::int8_t>(std::uint8_t(r.get(1)));
      const auto damage=std::uint8_t(r.get(1)),properties=std::uint8_t(r.get(1));
      model.states.push_back({choice,damage,properties});o.regions.looping_effects.push_back(r.get(4));
    }
    const auto colors=r.get(1);if(colors>4)throw FormatError("Source dynamic color count exceeds original4 channels");
    for(unsigned i=0;i<colors;++i)o.colors.push_back({r.real(),r.real(),r.real()});
    s.source_dynamic_objects.push_back(std::move(o));
  }
  validate_source_dynamic_objects(s.source_dynamic_objects);
  const auto bound_count=r.get(2);
  if(bound_count>2048)throw FormatError("Source coverage bound bank exceeds original capacity");
  std::vector<std::pair<std::uint32_t,ShadowCasterSphere>> bounds;
  std::set<std::uint32_t> bound_owners;
  for(unsigned n=0;n<bound_count;++n) {
    const auto object=std::uint32_t(r.get(4));
    ShadowCasterSphere sphere{{r.real(),r.real(),r.real()},r.real()};
    if(!bound_owners.insert(object).second || sphere.radius<0)
      throw FormatError("Invalid completed source coverage bound");
    bounds.emplace_back(object,sphere);
  }
  auto poses=decode_source_world_poses(std::span(r.p).subspan(r.at),body_pose_owners(s),
      stream_version>=parent_frame_pose_protocol?SourceWorldPoseWireFormat::parent_frame:SourceWorldPoseWireFormat::legacy);
  r.at+=poses.consumed;s.source_body_poses_authoritative=poses.authoritative;
  if(bounds.size()!=poses.poses.size())throw FormatError("Source coverage and WORLD bank extents differ");
  for(unsigned n=0;n<bounds.size();++n) {
    if(bounds[n].first!=poses.poses[n].object)
      throw FormatError("Source coverage and WORLD owner order differs");
    poses.poses[n].sphere=bounds[n].second;
  }
  s.source_body_poses=std::move(poses.poses);
  for(const auto& player:s.players)detail::validate_native_source_membership(s,player);
  if(stream_version>=player_world_model_protocol) {
    r.at+=decode_source_world_pose_models(std::span(r.p).subspan(r.at),s.source_body_poses);
    validate_player_world_models(s);
  }
  const auto contrail_authoritative=r.get(1);if(contrail_authoritative>1)throw FormatError("Invalid contrail authority flag");
  s.source_contrails.authoritative=contrail_authoritative;
  const auto slices=r.get(4);if(slices>32768)throw FormatError("Contrail slice capacity exceeded");
  std::size_t contrail_bytes{};
  for(unsigned n=0;n<slices;++n) {
    SourceContrailSlice slice;slice.address=r.get(4);const auto size=r.get(4);
    contrail_bytes+=size;
    if(!size || contrail_bytes>2u*1024u*1024u || std::uint64_t(r.at)+size>r.p.size())throw FormatError("Contrail source input extent exceeds snapshot");
    slice.bytes.resize(size);std::memcpy(slice.bytes.data(),r.p.data()+r.at,size);r.at+=size;
    s.source_contrails.slices.push_back(std::move(slice));
  }
  validate_source_contrail_snapshot(s.source_contrails);
  struct DecalReader {
    Reader& bytes;
    std::uint64_t word(unsigned width){return bytes.get(width);}
    float real(){return bytes.real();}
    std::size_t remaining()const{return bytes.p.size()-bytes.at;}
  } decals{r};
  s.source_decals=decode_source_decal_frame_wire_tu15(decals);
  if(stream_version>=112)s.source_object_loop_emitters=decode_source_object_loop_emitters_wire_tu15(decals);
  if(stream_version>=113) {
    const auto newest=std::uint32_t(r.get(4));
    for(unsigned slot=0;slot<physics_impulse_journal_capacity;++slot) {
      const auto flag=unsigned(r.get(1));
      if(!flag)continue;
      if(flag!=1)throw FormatError("Invalid physics impulse slot");
      PhysicsImpulseEvent e;
      e.serial=newest-((newest-slot)%physics_impulse_journal_capacity);
      e.tick=std::uint32_t(r.get(4));e.object=std::uint32_t(r.get(4));
      for(auto *v:{&e.linear_velocity,&e.angular_velocity}) {
        std::array<std::uint8_t,4> bits{};
        for(auto &b:bits)b=std::uint8_t(r.get(1));
        *v=physics_impulse_vector_value(bits);
      }
      s.physics_impulses.push_back(e);
    }
    std::sort(s.physics_impulses.begin(),s.physics_impulses.end(),[&](const auto &a,const auto &b){
      return newest-a.serial>newest-b.serial;});
    validate_physics_impulse_journal(s.physics_impulses,s.tick);
    if(s.physics_impulses.empty()?newest!=0:s.physics_impulses.back().serial!=newest)
      throw FormatError("Physics impulse journal lost its newest serial");
  }
  if(stream_version>=114) {
    const auto present=r.get(1);if(present>1)throw FormatError("Noncanonical original gameplay fade presence");
    if(present) {
      const auto size=r.get(4);if(size>256u*1024u)throw FormatError("Original gameplay fade exceeds its bounded history extent");
      std::vector<std::byte> bytes;bytes.reserve(size);for(unsigned i=0;i<size;++i)bytes.push_back(std::byte(r.get(1)));
      s.source_gameplay_fade=decode_source_gameplay_fade_journal_tu15(bytes);
    }
  }
  if(stream_version>=125)decode_sound_journal(r,s);
  return s;
}
struct RawLanAddress { std::string endpoint; LanPacketAuth::Key host_key; };
// Lossless 30 Hz recording. The network's bandwidth-oriented stream can
// stagger pose delivery. Films retain every completed byte instead, using a
// bounded XOR chain so that static map objects compress away between ticks.
constexpr std::size_t film_key_interval=150;
constexpr std::size_t film_budget=512ull*1024*1024;
Packet theater_packet(const Packet &body,std::span<const std::byte> previous) {
  if(body.empty() || body.size()>snapshot_limit)throw FormatError("Oversize Theater snapshot");
  Packet result;
  put(result,protocol_version,2);
  put(result,!previous.empty(),1);
  put(result,body.size(),4);
  Packet residual;
  if(!previous.empty()) {
    residual=body;
    for(std::size_t i=0;i<std::min(body.size(),previous.size());++i)residual[i]^=previous[i];
  }
  auto bytes=compressBound(uLong(body.size()));
  const auto offset=result.size();
  result.resize(offset+bytes);
  const auto &source=previous.empty()?body:residual;
  if(compress2(reinterpret_cast<Bytef*>(result.data()+offset),&bytes,
      reinterpret_cast<const Bytef*>(source.data()),uLong(source.size()),Z_BEST_SPEED)!=Z_OK)
    throw FormatError("Could not compress Theater snapshot");
  // Do not retain compressBound bytes of capacity for every tiny delta.
  return Packet(result.begin(),result.begin()+std::ptrdiff_t(offset+bytes));
}
Packet unpack_theater_packet(const Packet &packet,const Packet &previous) {
  Reader header{packet};
  if(header.get(2)!=protocol_version)throw FormatError("Unsupported Theater snapshot protocol");
  const auto delta=header.get(1),size=header.get(4);
  if(delta>1 || (delta && previous.empty()) || !size || size>snapshot_limit ||
      packet.size()-header.at>compressBound(uLong(size)))
    throw FormatError("Invalid Theater snapshot header");
  Packet result(size);
  uLongf bytes=uLongf(size);
  uLong input=uLong(packet.size()-header.at);
  if(uncompress2(reinterpret_cast<Bytef*>(result.data()),&bytes,
      reinterpret_cast<const Bytef*>(packet.data()+header.at),&input)!=Z_OK ||
      bytes!=size || input!=packet.size()-header.at)
    throw FormatError("Corrupt Theater snapshot");
  if(delta)for(std::size_t i=0;i<std::min(result.size(),previous.size());++i)result[i]^=previous[i];
  return result;
}
std::vector<unsigned> theater_slots(std::uint64_t mask) {
  if(!mask)throw FormatError("Empty Theater roster");
  std::vector<unsigned> result;
  for(unsigned slot=0;slot<multiplayer_capacity;++slot)if(mask&(1u<<slot))result.push_back(slot);
  return result;
}
Packet theater_baseline(const TheaterFilm &film,std::size_t index) {
  auto first=index;
  while(first && index-first<film_key_interval && film.snapshots[first].body.size()>2 &&
        film.snapshots[first].body[2]==std::byte{1})--first;
  if(index-first>=film_key_interval)throw FormatError("Unbounded Theater snapshot chain");
  Packet body;
  for(;first<=index;++first)body=unpack_theater_packet(film.snapshots[first].body,body);
  return body;
}
RawLanAddress authenticated_lan_address(const std::string &address) {
  const auto marker=address.find('#');
  if(marker==std::string::npos || address.size()-marker-1!=64)
    throw FormatError("Raw LAN join requires ADDRESS:PORT#HOST_KEY; exchange the host's full key outside the LAN datagram path");
  RawLanAddress result{address.substr(0,marker),{}};
  const auto digit=[](char c)->unsigned {
    if(c>='0'&&c<='9')return c-'0';if(c>='a'&&c<='f')return c-'a'+10;if(c>='A'&&c<='F')return c-'A'+10;
    throw FormatError("Invalid raw LAN host key; expected 64 hexadecimal digits");
  };
  for(unsigned i=0;i<32;++i)result.host_key[i]=digit(address[marker+1+i*2])*16+digit(address[marker+2+i*2]);
  return result;
}
sockaddr_in resolve(std::string address) {
  if(const auto marker=address.find('#');marker!=std::string::npos)address.resize(marker);
  const auto colon = address.rfind(':');
  std::string port = "2002";
  if (colon != std::string::npos) {
    port = address.substr(colon + 1);
    address.resize(colon);
  }
  if (address.empty())
    throw FormatError("Missing LAN host address");
  unsigned long parsed{};
  std::size_t end{};
  try {
    parsed = std::stoul(port, &end);
  } catch (...) {
    throw FormatError("Invalid LAN host port");
  }
  if (!parsed || parsed > 65535 || end != port.size())
    throw FormatError("Invalid LAN host port");
  addrinfo hints{};
  hints.ai_family = AF_INET;
  hints.ai_socktype = SOCK_DGRAM;
  addrinfo *result{};
  if (getaddrinfo(address.c_str(), port.c_str(), &hints, &result) != 0)
    throw FormatError("Could not resolve LAN host");
  const auto at = *reinterpret_cast<sockaddr_in *>(result->ai_addr);
  freeaddrinfo(result);
  return at;
}
} // namespace
bool MultiplayerFilmWriter::append(TheaterFilm &film,const MultiplayerState &state,unsigned subject) {
  std::uint16_t mask{};
  for(unsigned slot=0;slot<state.players.size();++slot)
    if(state.players[slot].connected)mask|=std::uint16_t(1u<<slot);
  if(!mask)return true;
  const auto slots=theater_slots(mask);
  const auto tick=state.tick-first_.value_or(state.tick);
  if(tick>=TheaterFilm::max_ticks)return false;
  // An accepted refresh at the same simulation tick supersedes its previous
  // publication. Restart the delta chain at the replacement, never at the
  // discarded packet.
  const bool refresh=!film.snapshots.empty() && tick==film.snapshots.back().tick;
  if(!film.snapshots.empty() && tick<film.snapshots.back().tick)return false;
  Packet body;
  put(body,mask,2);
  encode_state(body,state,slots);
  const bool key=refresh || film.snapshots.size()%film_key_interval==0;
  auto packet=theater_packet(body,key?std::span<const std::byte>{}:std::span<const std::byte>(previous_));
  constexpr unsigned frame_header=8;
  const auto retained=bytes_-(refresh?frame_header+film.snapshots.back().body.size():0u);
  if(frame_header+packet.size()>film_budget-retained)return false;
  const auto total=retained+frame_header+packet.size();
  if(refresh)film.snapshots.back().body=std::move(packet);
  else film.snapshots.push_back({tick,std::move(packet)});
  previous_=std::move(body);bytes_=total;
  if(!first_ || !tick) {
    first_=state.tick;
    film.initial_subject=subject<multiplayer_capacity && state.players[subject].connected?subject:slots.front();
  }
  film.players=std::max(film.players,unsigned(slots.size()));
  return true;
}
std::optional<MultiplayerState> MultiplayerFilmReader::read(const TheaterFilm &film,unsigned tick) {
  const auto it=std::lower_bound(film.snapshots.begin(),film.snapshots.end(),tick,
      [](const auto &frame,unsigned time){return frame.tick<time;});
  if(it==film.snapshots.end() || it->tick!=tick)return {};
  const auto index=std::size_t(it-film.snapshots.begin());
  // Random access requires at most one keyframe interval of deltas.
  auto body=index_ && *index_+1==index ? unpack_theater_packet(it->body,previous_) : theater_baseline(film,index);
  Reader reader{body};
  const auto mask=reader.get(2);
  const auto slots=theater_slots(mask);
  auto state=decode_state(reader,slots);
  reader.end();
  for(unsigned slot=0;slot<state.players.size();++slot)
    if(state.players[slot].connected!=bool(mask&(1u<<slot)))
      throw FormatError("Theater snapshot roster mismatch");
  if(slots.size()>film.players)throw FormatError("Theater roster exceeds the recorded capacity");
  // Scene idle phases start at the original object's birth, and cannot
  // be initialized from a caller-supplied unbounded native clock.
  if(state.tick>24u*60*60*30)throw FormatError("Theater source clock outside the supported range");
  previous_=std::move(body);index_=index;
  return state;
}
void trim_theater_snapshots(TheaterFilm &film,unsigned first,unsigned end) {
  if(film.snapshots.empty() || film.snapshots.front().tick || end<=first || end>film.ticks())
    throw FormatError("Invalid Theater snapshot cut");
  const auto at=[&](unsigned tick){
    return std::prev(std::upper_bound(film.snapshots.begin(),film.snapshots.end(),tick,
        [](unsigned time,const auto &frame){return time<frame.tick;}));
  };
  const auto begin=at(first),last=at(end-1);
  MultiplayerFilmReader reader;
  const auto initial=reader.read(film,begin->tick);
  if(!initial)throw FormatError("Missing Theater opening state");
  // Re-encode only the boundary packets. The intervening deltas are relative
  // to exact packet bytes, so keep those bytes verbatim at the new baseline.
  const auto absolute_body=[&](auto frame) {
    return theater_packet(theater_baseline(film,std::size_t(frame-film.snapshots.begin())),{});
  };
  std::vector<TheaterSnapshot> cut;
  cut.reserve(std::size_t(last-begin)+2);
  cut.push_back({0,absolute_body(begin)});
  const bool hold=last->tick<end-1 && end-first>1;
  auto tail=hold?absolute_body(last):Packet{};
  for(auto frame=begin+1;frame<=last;++frame)cut.push_back({frame->tick-first,std::move(frame->body)});
  if(hold)cut.push_back({end-first-1,std::move(tail)});
  if(!initial->players.at(film.initial_subject).connected)
    for(unsigned id=0;id<multiplayer_capacity;++id)if(initial->players[id].connected) {
      film.initial_subject=id;break;
    }
  film.snapshots=std::move(cut);
}
LanSessionDescription query_lan_session(const std::string &address,std::chrono::milliseconds timeout) {
  const auto selected=authenticated_lan_address(address);
  Udp udp(0);return query_session(udp,resolve(selected.endpoint),timeout,&selected.host_key);
}
LanSessionDescription query_lan_session(std::shared_ptr<MultiplayerDatagrams> transport,
    unsigned host,std::chrono::milliseconds timeout) {
  if(!transport || host>=multiplayer_capacity)throw FormatError("Invalid native session transport or host");
  Udp udp(std::move(transport));sockaddr_in endpoint{};
  endpoint.sin_family=AF_INET;endpoint.sin_addr.s_addr=htonl(host+1);
  return query_session(udp,endpoint,timeout);
}
std::uint64_t multiplayer_fingerprint(const std::filesystem::path &map,
                                     const std::filesystem::path &shared_maps,
                                     std::uint32_t bsp,
                                     std::uint32_t starting_weapon,
                                     const std::filesystem::path &gameplay_xbe) {
  std::uint64_t hash = 14695981039346656037ull;
  const auto byte = [&](unsigned value) {
    hash = (hash ^ (value & 255)) * 1099511628211ull;
  };
  const auto integer = [&](std::uint64_t value) {
    for (unsigned i = 0; i < 8; ++i) byte(unsigned(value >> (8 * i)));
  };
  const auto text = [&](const std::string &value) {
    integer(value.size());
    for (unsigned char c : value) byte(c);
  };
  const auto file = [&](const std::string &role, const std::filesystem::path &path) {
    std::ifstream f(path, std::ios::binary | std::ios::ate);
    if (!f || f.tellg() < 0)
      throw FormatError("Missing LAN game data: " + path.string());
    text(role);
    integer(std::uint64_t(f.tellg()));
    f.seekg(0);
    char block[65536];
    while (f.read(block, sizeof(block)) || f.gcount()) {
      for (std::streamsize i = 0; i < f.gcount(); ++i)
        byte(static_cast<unsigned char>(block[i]));
    }
    if (!f.eof())
      throw FormatError("Failed reading LAN game data: " + path.string());
  };
  const auto mcc_cache = [](const std::filesystem::path &path) {
    std::ifstream input(path, std::ios::binary);
    std::array<unsigned char,8> header{};
    return input.read(reinterpret_cast<char*>(header.data()),header.size()) &&
        header==std::array<unsigned char,8>{'d','a','e','h',13,0,0,0};
  };
  const bool mcc=mcc_cache(map);
  if(mcc && !gameplay_xbe.empty())
    throw FormatError("MCC LAN gameplay uses native TU1.5 data, not an injected executable");
  text(mcc?"Halo2NativeMultiplayer-mcc-native-tu15-data-v1":"Halo2NativeMultiplayer-data-v1");
  integer(bsp);
  integer(starting_weapon);
  integer(native_multiplayer_wire_schema());
  file("active-map", map);
  for (const auto name : {"mainmenu.map", "shared.map", "single_player_shared.map"}) {
    if(mcc && !mcc_cache(shared_maps/name))
      throw FormatError("MCC LAN shared cache is not version 13: "+(shared_maps/name).string());
    file(name, shared_maps / name);
  }
  if(mcc) {
    // These are the actual MCC bitmap/sound owners selected by mcc_cache.cpp.
    // Include their bytes without making an original executable a runtime input.
    for(const auto name:{"textures.dat","sounds_en.dat","sounds_neutral.dat","sounds_remastered.dat"})
      file(name,shared_maps/name);
  } else file("original-executable", shared_maps.parent_path() / "default.xbe");
  // Retain the legacy raw-data identity when no update was explicitly selected.
  // Updated and unprocessed sessions must reject one another rather than mix
  // damage definitions. File bytes, not machine-specific paths, are the identity.
  if (!gameplay_xbe.empty()) file("gameplay-update-executable", gameplay_xbe);
  const auto fonts = mcc?shared_maps.parent_path()/"h2_fonts":shared_maps/"fonts";
  if (!std::filesystem::is_regular_file(fonts / "font_table.txt"))
    throw FormatError("Missing LAN HUD font table: " + fonts.string());
  std::vector<std::filesystem::path> font_files;
  for (const auto &entry : std::filesystem::recursive_directory_iterator(fonts)) {
    if (entry.is_regular_file()) font_files.push_back(entry.path().lexically_relative(fonts));
  }
  std::sort(font_files.begin(), font_files.end());
  integer(font_files.size());
  for (const auto &path : font_files) file("fonts/" + path.generic_string(), fonts / path);
  return hash;
}
struct LanHost::Impl {
  struct Peer {
    sockaddr_in address;
    std::uint64_t nonce{}, cookie{};
    LanPacketAuth::Session authentication;
    std::vector<unsigned> ids;
    std::vector<std::int8_t> selected_teams;
    std::vector<std::optional<SourcePlayerConfiguration>> profiles;
    std::uint32_t sequence{};
    std::array<std::uint32_t,4> team_sequence{};
    std::array<Packet,4> team_results{};
    std::uint32_t snapshot_sequence{};
    std::optional<MultiplayerSnapshotStamp> last_snapshot;
    Clock::time_point last_response{};
    bool seen{};
    std::uint32_t link_ack{};
    unsigned link_fragment{};
    Clock::time_point link_sent{};
    bool awaiting_world{};
    Clock::time_point last = Clock::now();
    std::optional<Clock::time_point> last_accepted_input;
    std::uint64_t input_acceptances{};
    std::chrono::nanoseconds idle_offset{};
    auto age(Clock::time_point now)const {
      const auto elapsed=std::chrono::duration_cast<std::chrono::nanoseconds>(now-last);
      const auto maximum=std::chrono::nanoseconds::max();
      return elapsed>=maximum-idle_offset?maximum:elapsed+idle_offset;
    }
    void heard(){last=Clock::now();idle_offset={};}
    std::array<Controls, 4> controls{};
    std::array<PressSerials,4> received_presses{},delivered_presses{};
    std::array<InteractionDurations,4> completed{};
    std::array<VehicleIntent,4> completed_vehicle{};
    std::unique_ptr<NativeVehicleCamera> vehicle_camera;
    std::optional<std::uint32_t> vehicle_camera_tick;
    std::array<std::optional<NativeDeathCameraView>,4> player_views;
    std::array<std::optional<NativeDeathCameraView>,4> vehicle_views;
    std::array<std::optional<NativeDeathCameraView>,4> death_views;
    std::array<std::uint32_t,4> camera_jump_serial{};
    std::optional<NetcodeViewTime> view; // Displayed snapshot time of the consumed input.
    // Item 5: accepted inputs not consumed yet (ascending sequence), filled by
    // every packet's newest input and its repeats; one is consumed per tick.
    // Shared value schema with the native continuation: pulse serials,
    // completions and motion remain aligned with each accepted held input.
    using QueuedInput=Continuation::Data::QueuedInput;
    std::array<PressSerials,4> latest_presses{}; // newest accepted packet's serials
    std::deque<QueuedInput> pending;
    bool consumed_known{};
    std::uint32_t consumed{};
    // Motion report of the input consumed this tick (adopted after the step)
    // and host ticks since each view's previous report.
    std::array<std::optional<NativeMotionReport>,4> consumed_motion{};
    std::array<unsigned,4> report_steps{};
    std::uint64_t consumed_inputs{},skipped_inputs{},repeated_ticks{};
    std::unique_ptr<SnapshotStreamSender> stream=std::make_unique<SnapshotStreamSender>(delta_chunk,delta_overhead);
    SnapshotStreamSender::Stats reported{};
  };
  MultiplayerMatch *world_match;
  std::unique_ptr<SourceShadowHostLane> shadow_lane;
  std::shared_ptr<SourceAdmittedCameraBank> admitted_cameras;
  MultiplayerMatch& match() const {
    if(!world_match)throw FormatError("Retired System Link world cannot be accessed");
    return *world_match;
  }
  // Host adoption of non-host motion (NETCODE_ENHANCED_GOAL item 1): after
  // the step that consumed each peer's input and before the snapshot, record
  // forced moves and adopt the consumed motion reports through the native
  // TU1.5 setters. Only a TU1.5 world that owns physics adopts.
  std::unique_ptr<NonHostMotionAdopter> adopter;
  MultiplayerMatch *adopter_match{};
  std::uint64_t adoption_written{},adoption_rejected{};
  void prepare_motion_adopter() {
    auto *runtime=match().source_object_runtime();
    if(!runtime || !runtime->owns_physics())throw FormatError("Motion continuation lacks its native World owner");
    if(!adopter || adopter_match!=world_match) {
      const auto &content=match().level_content();
      const auto original=match().original_data();
      const auto deadzone=original?original->unit_locomotion_deadzone_bits:std::nullopt;
      // Bounds: the larger of the two multiplayer representations' operands.
      auto bounds=nonhost_predictor_definition(content.movement,multiplayer_biped(content,2),deadzone);
      const auto &elite=multiplayer_biped(content,3);
      bounds.jump_velocity=std::max(bounds.jump_velocity,elite.jump_velocity);
      const float radius=std::max(multiplayer_biped(content,2).radius,elite.radius);
      adopter=std::make_unique<NonHostMotionAdopter>(bounds,radius,nonhost_adoption_limits(match().netcode_mode()),
          native_tu15_motion_writer(*runtime));
      adopter_match=world_match;
    }
  }
  void adopt_motion() {
    if(!world_match)return;
    auto *runtime=match().source_object_runtime();
    if(!runtime || !runtime->owns_physics() || peers.empty())return;
    prepare_motion_adopter();
    const NonHostMotionAdopter::MotionReader read=[runtime](std::uint32_t unit)->std::optional<MultiplayerSourceMotion> {
      if(unit==null_datum)return std::nullopt;
      return runtime->biped_motion(unit);
    };
    std::vector<NonHostMotionAdopter::Observed> observed;
    for(const auto &peer:peers)if(peer.consumed_known)for(const auto slot:peer.ids) {
      const auto &player=match().player(slot);
      observed.push_back({{slot,peer.consumed},player.source_current_object,player.source_teleport_serial});
    }
    adopter->observe(observed,match().simulation().unit_damage_effects(),match().physics_impulse_journal(),read);
    const auto &collision=match().simulation().collision();
    for(auto &peer:peers)for(unsigned view=0;view<peer.ids.size();++view) {
      auto &report=peer.consumed_motion[view];
      if(!report)continue;
      const auto slot=peer.ids[view];
      const auto unit=match().player(slot).source_current_object;
      const auto result=adopter->adopt(read,unit,match().unit(slot).vitality.dead,collision,slot,
          dequantize_nonhost_motion(*report,peer.consumed),peer.report_steps[view]);
      adoption_written+=result.written;adoption_rejected+=result.decision.kind==NonHostAdoptionKind::reject;
      peer.report_steps[view]=0;report.reset();
    }
  }
  Udp udp;
  std::vector<OnlineAdmission> admissions;
  std::uint64_t fingerprint;
  Packet session_configuration;
  std::optional<SystemLinkState> link;
  Packet link_body;
  std::vector<Peer> peers;
  const std::thread::id liveness_executor=std::this_thread::get_id();
  bool continuation_liveness_pending{};
  std::optional<PeerRemoval> last_removal;
  std::uint64_t removals{};
  Clock::time_point next_repeat_response{};
  const std::shared_ptr<const void> candidate_owner=std::make_shared<const unsigned char>(0);
  std::uint64_t candidate_revision{};
  Clock::time_point stream_report_at=Clock::now();
  struct PendingPacket {Packet bytes;sockaddr_in from;};
  std::mutex receive_mutex;
  std::deque<PendingPacket> pending_packets;
  // Declared last: stop/join before destroying the socket or queue.
  LanAdmission admission;
  LanPacketAuth authentication;
  std::jthread configuration_service;
  bool admit(Packet &packet,const sockaddr_in &from,LanPacketAuth::Key *hello_key=nullptr,LanPacketAuth::Context *hello_context=nullptr){
    if(udp.relay)return true;
    if(LanPacketAuth::packet(packet)){
      auto peer=std::find_if(peers.begin(),peers.end(),[&](const auto &p){return same(p.address,from);});
      return peer!=peers.end()&&authentication.open(packet,peer->authentication,false);
    }
    Reader outer{packet};const auto kind=outer.type();
    if(kind!=admission_request||packet.size()<38||packet.size()>packet_limit)return false;
    LanAdmission::Cookie cookie;for(auto &b:cookie)b=outer.get(1);
    Packet request(packet.begin()+outer.at,packet.end());Reader body{request};
    const auto type=body.type();if(type!=secure_hello&&type!=secure_query)return false;
    const auto nonce=body.get(8);const auto endpoint=admission_endpoint(from);
    const auto now=LanAdmission::milliseconds();
    if(!admission.verify(endpoint,request,cookie,now)){
      auto reply=header(admission_challenge);put(reply,nonce,8);
      for(auto b:admission.issue(endpoint,request,now))put(reply,b,1);
      if(reply.size()<=packet.size()&&admission.reserve(endpoint,reply.size(),true,now))udp.send(reply,from);
      return false;
    }
    if(type==secure_hello||type==secure_query){
      const auto fingerprint=body.get(8);
      std::array<unsigned char,6> destination;for(auto &b:destination)b=body.get(1);
      LanPacketAuth::Key key;for(auto &b:key)b=body.get(1);
      if(hello_key)*hello_key=key;
      if(hello_context)*hello_context=lan_handshake_context(nonce,fingerprint,destination);
      request.erase(request.begin(),request.begin()+body.at);
      Reader native{request};const auto inner_type=native.type();
      if(inner_type!=(type==secure_hello?hello:session_query)||native.get(8)!=nonce)return false;
      if(type==secure_hello ? native.get(8)!=fingerprint : fingerprint!=0)return false;
    }
    packet=std::move(request);return true;
  }
  void own()const {
    if(!world_match && std::this_thread::get_id()!=liveness_executor)throw FormatError("System Link service changed its native executor");
    if(world_match)if(auto *world=match().source_object_runtime();world&&world->owns_physics())world->require_authority_executor();
  }
  bool receive_packet(Packet &p,sockaddr_in &from) {
    std::lock_guard lock(receive_mutex);
    if(pending_packets.empty())return udp.receive(p,from);
    p=std::move(pending_packets.front().bytes);from=pending_packets.front().from;
    pending_packets.pop_front();return true;
  }
  void start_configuration_service() {
    if(udp.relay || session_configuration.empty())return;
    configuration_service=std::jthread([this](std::stop_token stop) {
      while(!stop.stop_requested()) {
        Packet p;sockaddr_in from{};std::optional<std::uint64_t> query;LanPacketAuth::Key query_key{};LanPacketAuth::Context query_context{};bool consumed{};
        {
          std::lock_guard lock(receive_mutex);
          if(pending_packets.size()<256 && udp.receive(p,from)) {
            consumed=true;
            // Authenticate first flights before consuming the bounded pending
            // queue. Only the simulation owner may join an authenticated hello.
            try{
              if(LanPacketAuth::packet(p)){pending_packets.push_back({std::move(p),from});continue;}
              Reader r{p};const auto kind=r.type();
              if(kind==admission_request){
                auto envelope=p;
                if(admit(p,from,&query_key,&query_context))if(auto request=decode_native_request(p,protocol_version)){
                  if(const auto *value=std::get_if<NativeSessionQuery>(&*request))query=value->nonce;
                  else if(std::holds_alternative<NativeHelloRequest>(*request))pending_packets.push_back({std::move(envelope),from});
                }
              }
            }catch(const FormatError &){}
          }
        }
        if(query)try{describe(from,*query,&query_key,&query_context);}catch(const FormatError &){}
        if(!consumed)std::this_thread::sleep_for(std::chrono::milliseconds(2));
      }
    });
  }
  static MultiplayerMatch& admitted(MultiplayerMatch& match) {
    if(original_engine_type(match.source_engine()) && match.source_engine_owned())return match;
    if(match.source_engine()!=2 && match.source_engine()!=4 &&
        !(match.source_engine()==9 && match.session_configuration() && bomb_defusal_variant(*match.session_configuration())))
      throw FormatError("Selected engine has no complete native objective replication binding");
    return match;
  }
  Impl(MultiplayerMatch &m, unsigned port, std::uint64_t f)
      : world_match(&admitted(m)), udp(port), fingerprint(f) {}
  Impl(MultiplayerMatch &m, std::shared_ptr<MultiplayerDatagrams> relay, std::uint64_t f,
       std::vector<OnlineAdmission> roster)
      : world_match(&admitted(m)), udp(std::move(relay)), admissions(std::move(roster)), fingerprint(f) {}
  SourceShadowPeer shadow_peer(const Peer& peer)const {
    return {peer.cookie,fingerprint,peer.nonce,peer.cookie,0,peer.ids};
  }
  void shadow_emitted(const Peer& peer,std::span<const std::byte> body,std::uint32_t tick) {
    if(!shadow_lane || !peer.last_snapshot)return;
    // This complete encoder body has its own historical receipt. The ordinary
    // stream's digest names its bandwidth-prioritized client reconstruction.
    // Never substitute that digest or force complete packets onto that stream.
    SourceShadowSnapshotStamp stamp{fingerprint,peer.nonce,peer.cookie,peer.snapshot_sequence,tick,
        std::uint32_t(body.size())};
    if(!SHA256(reinterpret_cast<const unsigned char*>(body.data()),body.size(),
        reinterpret_cast<unsigned char*>(stamp.digest.data())))throw FormatError("Cannot hash historical native snapshot body");
    shadow_lane->emitted(shadow_peer(peer),stamp,body);
  }
  void service_shadows() {
    if(!shadow_lane || !world_match || peers.empty())return;
    const auto now=stream_milliseconds();
    // A rendered host can call this service less often than the transfer's
    // retransmission cadence. Give small online rooms enough fragment work
    // per call while retaining the previous maximum across a full room.
    constexpr unsigned ordinary_peer_budget=32;
    constexpr unsigned room_budget=ordinary_peer_budget*multiplayer_capacity;
    const unsigned packet_budget=udp.relay
        ? std::min(128u,room_budget/unsigned(peers.size())):ordinary_peer_budget;
    for(auto& peer:peers) {
      shadow_lane->connection(shadow_peer(peer));
      for(auto& body:shadow_lane->poll(peer.cookie,now,packet_budget)) {
        auto p=header(source_shadow_transport);put(p,peer.nonce,8);put(p,peer.cookie,8);
        p.insert(p.end(),body.begin(),body.end());
        if(p.size()+LanPacketAuth::overhead>packet_limit)throw FormatError("Shadow lane exceeded native datagram bound");
        udp.send(udp.relay?p:authentication.seal(p,peer.authentication,true),peer.address);
      }
    }
  }
  enum class ShadowPublication { Disabled, Pregame, Frame };
  void respond(Peer &peer,Packet *archive=nullptr,ShadowPublication shadow=ShadowPublication::Disabled) {
    bool capture_shadow{};
    if(shadow_lane) {
      shadow_lane->connection(shadow_peer(peer));
      // Native capture may lag, while ordinary gameplay keeps its original
      // every-command delivery. Only the closed-frame broadcaster queues cuts.
      capture_shadow=shadow!=ShadowPublication::Disabled &&
          shadow_lane->ready(peer.cookie,shadow==ShadowPublication::Pregame);
    }
    peer.last_response=Clock::now();
    ++candidate_revision;
    Packet body;
    put(body, peer.ids.size(), 1);
    for (auto id : peer.ids)
      put(body, id, 1);
    // Raw look sample each view's processed angles consumed (receive, step,
    // broadcast order), so the client draws its newer look immediately.
    for(unsigned view=0;view<peer.ids.size();++view) {
      put_float(body,peer.controls[view].yaw);put_float(body,peer.controls[view].pitch);
    }
    // 113: the input sequence this tick's step consumed for this peer, and
    // each view's newest forced-motion sequence (non-host prediction).
    put(body,peer.consumed_known,1);put(body,peer.consumed_known?peer.consumed:0u,4);
    for(unsigned view=0;view<peer.ids.size();++view) {
      const auto forced=adopter&&adopter_match==world_match?adopter->forced_sequence(peer.ids[view]):std::nullopt;
      put(body,forced.has_value(),1);put(body,forced.value_or(0),4);
    }
    auto state=match().state();
    if(auto *source=match().source_object_runtime();source && source->owns_physics()) {
      if(!admitted_cameras&&!peer.vehicle_camera) {
        if(!match().original_data())throw FormatError("Remote vehicle camera lost authenticated TU1.5 constants");
        peer.vehicle_camera=std::make_unique<NativeVehicleCamera>(*source,*match().original_data());
      }
      if((!admitted_cameras||admitted_cameras->active())&&
          (!peer.vehicle_camera_tick || *peer.vehicle_camera_tick!=state.tick)) {
        const auto seconds=peer.vehicle_camera_tick?float(std::uint32_t(state.tick-*peer.vehicle_camera_tick))*tick_seconds:tick_seconds;
        for(unsigned view=0;view<peer.ids.size();++view) {
          const auto slot=peer.ids[view];const auto &player=state.players[slot];
          const bool cycle=newer(peer.received_presses[view][0],peer.camera_jump_serial[view]);
          peer.camera_jump_serial[view]=peer.received_presses[view][0];
          const auto endpoint=ntohl(peer.address.sin_addr.s_addr)-1;
          std::optional<NativeDeathCameraView> completed;
          const auto camera=admitted_cameras?admitted_cameras->update(endpoint,view,seconds,cycle,&completed):
              peer.vehicle_camera->update_player(view,player.source_player,player.source_flags,seconds,cycle,&completed);
          const bool death=admitted_cameras?admitted_cameras->death_view(endpoint,view):peer.vehicle_camera->death_view(view);
          // Ordinary245060/CD4A0/E18D0 completes the same native observer.
          // Keep its eye for this peer too; a non-admitted vehicle return
          // does not mean that the on-foot observer produced no result.
          const bool ordinary=player.connected && !player.dead && player.source_player!=null_datum &&
              player.source_unit!=null_datum && player.source_parent==null_datum && player.source_seat==-1 &&
              completed && completed->camera_mode==0;
          peer.player_views[view]=ordinary && !death && !camera?completed:std::nullopt;
          peer.vehicle_views[view]=death?std::nullopt:camera;
          peer.death_views[view]=death?camera:std::nullopt;
        }
        peer.vehicle_camera_tick=state.tick;
      }
      for(unsigned view=0;view<peer.ids.size();++view) {
        state.players[peer.ids[view]].source_player_camera=peer.player_views[view];
        state.players[peer.ids[view]].source_vehicle_camera=peer.vehicle_views[view];
        state.players[peer.ids[view]].source_death_camera=peer.death_views[view];
      }
    }
    SnapshotBodyLayout layout;
    encode_state(body,state,peer.ids,archive?nullptr:&layout);
    if(body.empty() || body.size()>snapshot_limit)
      throw FormatError("Native LAN snapshot exceeds its transport bound");
    const auto previous_sequence=peer.snapshot_sequence;
    // The presentation lane retains these exact complete bytes reliably
    // beside its native cut. Approximate pose-stream reconstruction cannot
    // substitute for the body whose digest the cut actually names.
    if(!archive && emit_delta(peer,body,layout,state)) {
      if(capture_shadow&&peer.snapshot_sequence!=previous_sequence)shadow_emitted(peer,body,state.tick);
      return;
    }
    const unsigned count=unsigned((body.size()+snapshot_chunk-1)/snapshot_chunk);
    const auto sequence=++peer.snapshot_sequence;
    MultiplayerSnapshotStamp stamp{fingerprint,peer.nonce,peer.cookie,sequence,state.tick,std::uint32_t(body.size())};
    if(!SHA256(reinterpret_cast<const unsigned char*>(body.data()),body.size(),
        reinterpret_cast<unsigned char*>(stamp.digest.data())))throw FormatError("Cannot hash native snapshot body");
    peer.last_snapshot=stamp;
    if(archive){
      // Versioned archive of the ORIGINAL serialized packets, not another
      // snapshot codec. Delivery is reserved; native validation stays below.
      archive->reserve(8+body.size()+count*(snapshot_header+2));
      put(*archive,0x31534348u,4);put(*archive,1,2);put(*archive,count,2);
    }
    for(unsigned index=0;index<count;++index) {
      auto p=header(snapshot);
      put(p,peer.nonce,8);put(p,peer.cookie,8);put(p,sequence,4);
      put(p,index,2);put(p,count,2);put(p,body.size(),4);
      const auto begin=body.begin()+index*snapshot_chunk;
      const auto end=body.begin()+std::min(body.size(),std::size_t(index+1)*snapshot_chunk);
      p.insert(p.end(),begin,end);
      if(archive){put(*archive,p.size(),2);archive->insert(archive->end(),p.begin(),p.end());}
      udp.send(udp.relay?p:authentication.seal(p,peer.authentication,true),peer.address);
    }
    if(capture_shadow)shadow_emitted(peer,body,state.tick);
  }
  // Ordinary broadcasts use the acknowledged delta stream. Candidate archives
  // keep complete packets so a reserved delivery needs no client baseline;
  // a stream that cannot carry a body also falls back to complete packets.
  bool emit_delta(Peer &peer,const Packet &body,const SnapshotBodyLayout &layout,const MultiplayerState &state) {
    std::vector<float> viewers;std::vector<std::uint32_t> own,hot;
    for(auto id:peer.ids) {
      const auto &player=state.players[id];
      for(float v:{player.position.x,player.position.y,player.position.z})viewers.push_back(v);
      if(player.source_unit!=null_datum)own.push_back(player.source_unit);
    }
    // Melees and grenade throws last a fraction of a second; a body playing
    // one is refreshed every tick so the action is drawn, not held.
    for(const auto &player:state.players)
      if(player.connected&&player.source_unit!=null_datum&&(player.melee_action.active()||
          player.grenade_action.animation_active||(player.source_action_word&(1u<<22))))
        for(auto object:{player.source_unit,player.source_weapon,player.secondary_weapon.datum})
          if(object!=null_datum)hot.push_back(object);
    // A ragdoll (a dying player's body, then its corpse) moves every node each
    // tick until it settles. It is refreshed every tick while its pose changes
    // and costs nothing once at rest.
    for(const auto &player:state.players)
      if(player.connected&&player.dead)
        for(auto object:{player.source_unit,player.source_previous_unit})
          if(object!=null_datum)hot.push_back(object);
    for(const auto &corpse:state.corpses)if(corpse.object!=null_datum)hot.push_back(corpse.object);
    const auto emission=peer.stream->encode({body,layout.floats,layout.anchor_offsets,layout.anchor_keys,layout.poses,
        state.tick,peer.snapshot_sequence+1,stream_milliseconds(),viewers,own,hot});
    if(!emission)return false;
    if(!emission->emitted)return true;
    const auto sequence=++peer.snapshot_sequence;
    // The stamp names the client's reconstruction: exact snapshot state plus
    // the pose bank structure. Replicated pose values are presentation only.
    MultiplayerSnapshotStamp stamp{fingerprint,peer.nonce,peer.cookie,sequence,state.tick,emission->view_bytes};
    stamp.digest=emission->digest;
    peer.last_snapshot=stamp;
    for(const auto &payload:emission->packets) {
      auto p=header(snapshot_delta);put(p,peer.nonce,8);put(p,peer.cookie,8);
      p.insert(p.end(),payload.begin(),payload.end());
      udp.send(udp.relay?p:authentication.seal(p,peer.authentication,true),peer.address);
    }
    return true;
  }
  // H2_NET_STATS=1 prints each client's stream every five seconds.
  void report_stream() {
    static const bool enabled=std::getenv("H2_NET_STATS")!=nullptr;
    const auto now=Clock::now();
    if(!enabled||now-stream_report_at<std::chrono::seconds(5))return;
    const auto seconds=std::chrono::duration<double>(now-stream_report_at).count();
    stream_report_at=now;
    for(auto &peer:peers) {
      const auto s=peer.stream->stats();const auto &r=peer.reported;
      std::fprintf(stderr,"H2 net peer %u: %.1f kbit/s (budget %.1f), %.1f msg/s, %.0f B/msg, full %llu root %llu forced %llu "
          "held %llu, over budget %llu, keyframes %llu, resets %llu, lost %llu (%.1f%%), rtt %llu ms%s\n",
          peer.ids.empty()?0u:peer.ids.front(),double(s.wire_bytes-r.wire_bytes)*8/seconds/1000,s.budget_bps/1000.0,
          double(s.messages-r.messages)/seconds,
          s.messages==r.messages?0.0:double(s.wire_bytes-r.wire_bytes)/double(s.messages-r.messages),
          (unsigned long long)(s.full_refreshes-r.full_refreshes),(unsigned long long)(s.root_updates-r.root_updates),
          (unsigned long long)(s.forced_refreshes-r.forced_refreshes),(unsigned long long)(s.held_refreshes-r.held_refreshes),
          (unsigned long long)(s.over_budget-r.over_budget),(unsigned long long)(s.keyframes-r.keyframes),
          (unsigned long long)(s.resets-r.resets),(unsigned long long)(s.lost_messages-r.lost_messages),
          double(s.loss_percent),(unsigned long long)s.rtt_ms,s.retired?" (complete snapshots)":"");
      peer.reported=s;
    }
  }
  void broadcast(ShadowPublication shadow) {
    own();continuation_liveness_pending=false;adopt_motion();
    for(auto& peer:peers)respond(peer,nullptr,shadow);
    report_stream();service_shadows();
  }
  void describe(sockaddr_in from,std::uint64_t nonce,const LanPacketAuth::Key *key=nullptr,const LanPacketAuth::Context *context=nullptr) {
    LanPacketAuth::Session session;
    if(!udp.relay){if(!key||!context)return;authentication.bind(session,*key,true,*context);}
    if(session_configuration.empty()) {
      rejection(from,nonce,"Session configuration is unavailable for this host",key,context);return;
    }
    const auto total=session_configuration.size();
    const unsigned count=unsigned((total+session_chunk-1)/session_chunk);
    if(!udp.relay&&!admission.reserve(admission_endpoint(from),total+count*(session_header+LanPacketAuth::overhead),false,LanAdmission::milliseconds()))return;
    for(unsigned index=0;index<count;++index) {
      auto p=header(session_info);put(p,nonce,8);put(p,fingerprint,8);
      put(p,index,2);put(p,count,2);put(p,total,4);
      const auto first=session_configuration.begin()+index*session_chunk;
      const auto last=session_configuration.begin()+std::min(total,std::size_t(index+1)*session_chunk);
      p.insert(p.end(),first,last);udp.send(udp.relay?p:authentication.seal(p,session,true),from);
    }
  }
  void rejection(sockaddr_in from, std::uint64_t nonce, std::string reason,const LanPacketAuth::Key *key=nullptr,const LanPacketAuth::Context *context=nullptr) {
    LanPacketAuth::Session session;
    if(!udp.relay){if(!key||!context)return;authentication.bind(session,*key,true,*context);}
    auto p = header(reject);
    put(p, nonce, 8);
    for (char c : reason)
      p.push_back(std::byte(c));
    udp.send(udp.relay?p:authentication.seal(p,session,true), from);
  }
  void link_changed() {
    if(!link)return;
    ++link->revision;link_body=encode_link_state(*link);
    for(auto& peer:peers){peer.link_fragment=0;peer.link_sent={};}
  }
  void link_player(unsigned slot,unsigned endpoint) {
    if(!link)return;
    const auto& p=match().player(slot);
    auto found=std::ranges::find(link->roster,slot,&OnlineAdmission::slot);
    if(found==link->roster.end()) {
      OnlineAdmission row;row.slot=slot;row.peer=endpoint;row.name=p.name;row.team=match().team_mode()?p.source_membership:-1;
      do {if(RAND_bytes(reinterpret_cast<unsigned char*>(row.identity.data()),row.identity.size())!=1)
        throw FormatError("Cannot allocate native System Link presentation identity");}
      while(std::ranges::all_of(row.identity,[](auto b){return b==std::byte{};}) ||
        std::ranges::any_of(link->roster,[&](const auto& old){return old.identity==row.identity;}));
      link->roster.push_back(std::move(row));
      std::ranges::sort(link->roster,{},&OnlineAdmission::slot);
    }
    const auto row=std::ranges::find(link->roster,slot,&OnlineAdmission::slot);
    row->team=match().team_mode()?p.source_membership:-1;
    link->profiles[slot]=p.source_profile_request;
    if(link->profiles[slot] && match().team_mode())(*link->profiles[slot])[0x7c]=std::uint8_t(p.source_membership);
    if(!link->profiles[slot])throw FormatError("System Link return requires the actual selected player profile");
    link->active_players|=std::uint16_t(1u<<slot);
  }
  void admit_link_lobby(const NativeHelloRequest& hello,const sockaddr_in& from,
      const LanPacketAuth::Key& key,const LanPacketAuth::Context& context) {
    if(!link || world_match || link->phase!=SystemLinkPhase::lobby || hello.fingerprint!=fingerprint)return;
    const auto existing=std::ranges::find_if(peers,[&](const auto& p){return same(p.address,from);});
    if(existing!=peers.end())return; // Retained connections use their established key/cookie.
    const auto count=hello.players.size();if(count<1 || count>4)return;
    std::vector<unsigned> slots;
    for(unsigned i=0;i<16 && slots.size()<count;++i)if(!(link->active_players&(1u<<i)))slots.push_back(i);
    if(slots.size()!=count)return;
    for(const auto& p:hello.players) {
      if(!p.profile || p.team<0 || p.team>7)return;
      (void)native_vista_selected_profile_payload(*p.profile);
      (void)native_player_configuration_name(*p.profile);
    }
    Peer peer;peer.address=from;peer.nonce=hello.nonce;peer.cookie=random_cookie();peer.ids=slots;
    authentication.bind(peer.authentication,key,true,context);peer.awaiting_world=true;
    for(unsigned i=0;i<count;++i) {
      const auto& request=hello.players[i];peer.selected_teams.push_back(request.team);peer.profiles.push_back(request.profile);
      OnlineAdmission row;row.slot=slots[i];row.peer=slots.front();row.team=request.team;row.name=native_player_configuration_name(*request.profile);
      do {if(RAND_bytes(reinterpret_cast<unsigned char*>(row.identity.data()),row.identity.size())!=1)throw FormatError("Cannot allocate admitted System Link identity");}
      while(std::ranges::all_of(row.identity,[](auto b){return b==std::byte{};}) || std::ranges::any_of(link->roster,[&](const auto& old){return old.identity==row.identity;}));
      std::erase_if(link->roster,[&](const auto& old){return old.slot==row.slot;});
      link->profiles[row.slot]=request.profile;link->active_players|=std::uint16_t(1u<<row.slot);
      link->roster.push_back(std::move(row));
    }
    std::ranges::sort(link->roster,{},&OnlineAdmission::slot);peers.push_back(std::move(peer));link_changed();
  }
  void send_link() {
    if(!link)return;
    const unsigned count=(link_body.size()+link_chunk-1)/link_chunk;
    for(auto& peer:peers) {
      if(peer.link_ack==link->revision && Clock::now()-peer.link_sent<std::chrono::seconds(1))continue;
      if(peer.link_fragment==0 && Clock::now()-peer.link_sent<std::chrono::milliseconds(250))continue;
      for(unsigned n=0;n<8 && peer.link_fragment<count;++n) {
        const auto index=peer.link_fragment++;
        auto p=header(system_link_publication);put(p,peer.nonce,8);put(p,peer.cookie,8);
        put(p,link->revision,4);put(p,index,2);put(p,count,2);put(p,link_body.size(),4);
        put(p,peer.ids.size(),1);for(unsigned i=0;i<4;++i)put(p,i<peer.ids.size()?peer.ids[i]:255,1);
        const auto first=std::size_t(index)*link_chunk,last=std::min(link_body.size(),first+link_chunk);
        p.insert(p.end(),link_body.begin()+first,link_body.begin()+last);
        udp.send(authentication.seal(p,peer.authentication,true),peer.address);
      }
      if(peer.link_fragment==count){peer.link_fragment=0;peer.link_sent=Clock::now();}
    }
  }
  void remove(std::size_t i,PeerRemovalReason reason,Clock::time_point observed) {
    const auto &peer=peers[i];
    if(shadow_lane)shadow_lane->retire(peer.cookie);
    PeerRemoval notice;
    notice.reason=reason;notice.local_players=unsigned(peer.ids.size());
    notice.input_seen=peer.seen;notice.input_sequence=peer.sequence;
    notice.input_acceptances=peer.input_acceptances;
    const auto ns=[](auto duration){return std::chrono::duration_cast<std::chrono::nanoseconds>(duration).count();};
    notice.observed_at_ns=ns(observed.time_since_epoch());notice.idle_age_ns=peer.age(observed).count();
    if(peer.last_accepted_input){
      notice.last_accepted_input_at_ns=ns(peer.last_accepted_input->time_since_epoch());
      notice.last_accepted_input_age_ns=ns(observed-*peer.last_accepted_input);
    }
    for(auto id:peer.ids)notice.slot_mask|=std::uint16_t(std::uint16_t(1)<<id);
    for (auto id : peers[i].ids) {
      if(world_match)match().leave(id);
      if(link)link->active_players&=std::uint16_t(~(1u<<id));
    }
    peers.erase(peers.begin() + i);
    // Native leave can throw. Publish no successful-removal witness until all
    // original leave calls and the actual peer-table erase have completed.
    if(world_match){notice.source_tick=match().simulation().ticks();notice.ordinal=++removals;
      notice.removed_at_ns=ns(Clock::now().time_since_epoch());last_removal=notice;}
    else last_removal.reset(); // No current source-world tick exists in the lobby.
    if(link)link_changed();
  }
};
LanHost::LanHost(MultiplayerMatch &m, unsigned port, std::uint64_t f)
    : impl_(std::make_unique<Impl>(m, port, f)) {
  if (port > 65535)
    throw FormatError("Invalid LAN port");
  if(m.session_configuration())impl_->session_configuration=encode_session_variant(*m.session_configuration());
  impl_->start_configuration_service();
}
LanHost::~LanHost() = default;
void LanHost::theater_cameras(MultiplayerState &state) const {
  for(const auto &peer:impl_->peers)if(peer.vehicle_camera_tick==state.tick)
    for(unsigned view=0;view<peer.ids.size();++view) {
      auto &player=state.players.at(peer.ids[view]);
      if(!player.connected)continue;
      player.source_player_camera=peer.player_views[view];
      player.source_vehicle_camera=peer.vehicle_views[view];
      player.source_death_camera=peer.death_views[view];
    }
}
LanHost::LanHost(MultiplayerMatch &m,unsigned port,std::uint64_t f,const UiVariant &variant,std::string_view map)
    :impl_(std::make_unique<Impl>(m,port,f)) {
  impl_->session_configuration=encode_session_variant(variant,map);impl_->start_configuration_service();
}
LanHost::LanHost(MultiplayerMatch &m, std::shared_ptr<MultiplayerDatagrams> relay,
                 std::uint64_t f, std::vector<OnlineAdmission> roster)
    : impl_(std::make_unique<Impl>(m, std::move(relay), f, std::move(roster))) {
  if(m.session_configuration())impl_->session_configuration=encode_session_variant(*m.session_configuration());
  impl_->start_configuration_service();
}
LanHost::LanHost(MultiplayerMatch &m,std::shared_ptr<MultiplayerDatagrams> relay,
    std::uint64_t f,std::vector<OnlineAdmission> roster,const UiVariant &variant)
    :impl_(std::make_unique<Impl>(m,std::move(relay),f,std::move(roster))) {
  impl_->session_configuration=encode_session_variant(variant);
  impl_->start_configuration_service();
}
unsigned LanHost::port() const { return impl_->udp.port(); }
std::string LanHost::join_address(const std::string &address,unsigned destination_port) const {
  if(impl_->udp.relay)throw FormatError("ONLINE sessions do not expose a raw LAN join key");
  if(address.empty() || address.find_first_of(":#")!=std::string::npos)throw FormatError("LAN join address requires an IPv4 host name or address");
  if(destination_port>65535)throw FormatError("Invalid raw LAN destination port");
  std::string result=address+":"+std::to_string(destination_port?destination_port:port())+"#";
  constexpr char digits[]="0123456789abcdef";
  for(auto byte:impl_->authentication.public_key()){result+=digits[byte>>4];result+=digits[byte&15];}
  return result;
}
unsigned LanHost::peers() const { impl_->own();return unsigned(impl_->peers.size()); }
std::optional<LanHost::PeerRemoval> LanHost::last_peer_removal()const {impl_->own();return impl_->last_removal;}
LanHost::SnapshotDiagnostics LanHost::snapshot_diagnostics()const{
  impl_->own();SnapshotDiagnostics result;
  for(const auto &peer:impl_->peers)if(peer.last_snapshot){
    ++result.peers;result.body_bytes+=peer.last_snapshot->bytes;
    result.fragments+=unsigned((peer.last_snapshot->bytes+snapshot_chunk-1)/snapshot_chunk);
    if(peer.stream) {
      const auto stream=peer.stream->stats();result.stream_wire_bytes+=stream.wire_bytes;
      result.stream_messages+=stream.messages;result.stream_packets+=stream.packets;
      result.stream_over_budget+=stream.over_budget;result.stream_budget_bps+=stream.budget_bps;
    }
  }
  return result;
}
MultiplayerMatch &LanHost::continuation_match()const {impl_->own();return impl_->match();}
std::uint64_t LanHost::continuation_allocation(const Continuation &cut){
  if(!cut.data_)return 0;const auto &s=*cut.data_;
  std::uint64_t bytes=sizeof(Continuation::Data)+s.configuration.size()+s.admissions.size()*sizeof(OnlineAdmission)+
      s.roster.size()*sizeof(SourcePlayerAdmission)+s.peers.size()*sizeof(Continuation::Data::Peer);
  for(const auto &p:s.admissions)bytes+=p.name.size();
  for(const auto &p:s.peers){bytes+=p.ids.size()*sizeof(unsigned)+p.selected_teams.size()*sizeof(std::int8_t)+
      p.profiles.size()*sizeof(std::optional<SourcePlayerConfiguration>);
    bytes+=p.pending.size()*sizeof(Continuation::Data::QueuedInput);
    if(p.camera)bytes+=NativeVehicleCamera::checkpoint_allocation(*p.camera);}
  return bytes;
}
namespace {
std::vector<unsigned> allocated_host_slots(const MultiplayerMatch &match) {
  std::vector<unsigned> slots;
  for(unsigned slot=0;slot<multiplayer_capacity;++slot)
    if(match.player(slot).source_datum!=null_datum)slots.push_back(slot);
  return slots;
}
bool same_host_admissions(std::span<const OnlineAdmission> a,std::span<const OnlineAdmission> b) {
  if(a.size()!=b.size())return false;
  for(unsigned i=0;i<a.size();++i)
    if(a[i].slot!=b[i].slot||a[i].name!=b[i].name||a[i].team!=b[i].team||
        a[i].identity!=b[i].identity||online_admission_peer(a[i])!=online_admission_peer(b[i])||
        a[i].guest!=b[i].guest||a[i].matchmaking_level!=b[i].matchmaking_level)return false;
  return true;
}
void host_continuation_boundary(MultiplayerObjectRuntime &world) {
  world.require_authority_executor(true);
  if(source_execution_inputs(world.memory()))
    throw FormatError("Host continuation requires a completed native frame");
}
std::array<std::uint32_t,4> host_local_players(MultiplayerObjectRuntime &world) {
  const auto &bank=world.memory();const auto census=Bytes(bank.view(0x4f54f0u,4)).u32(0);
  std::array<std::uint32_t,4> players{};
  bank.read(census+offsetof(SourceDepartureCensus,users),std::as_writable_bytes(std::span(players)));
  return players;
}
void host_loss_contexts(const AuthorityTransferContext &previous,const AuthorityTransferContext &next){
  if(previous.host>=16||next.host>=16||previous.host==next.host||
      !(previous.peers&(1u<<previous.host))||!(next.peers&(1u<<next.host))||
      next.session!=previous.session||previous.epoch==UINT32_MAX||next.epoch!=previous.epoch+1||
      next.membership_revision<=previous.membership_revision||
      next.peers!=std::uint16_t(previous.peers&~(1u<<previous.host))||
      std::ranges::all_of(previous.session,[](auto b){return b==std::byte{};}))
    throw FormatError("Host loss requires an independently agreed next generation and survivor membership");
}
}
void LanHost::bind_admitted_cameras(std::shared_ptr<SourceAdmittedCameraBank> bank) {
  auto &h=*impl_;auto *world=h.match().source_object_runtime();
  if(!bank||h.admitted_cameras||!world||&bank->world()!=world||!h.udp.relay||
      h.match().simulation().ticks()!=0||bank->active())
    throw FormatError("Numeric camera binding requires its fresh admitted native host");
  host_continuation_boundary(*world);
  std::uint16_t remotes{};
  for(auto &peer:h.peers){const auto endpoint=ntohl(peer.address.sin_addr.s_addr)-1;
    const auto views=bank->views(endpoint);
    if(endpoint==bank->context().host||views.size()!=peer.ids.size())
      throw FormatError("Numeric camera binding changed the authenticated remote couch");
    for(unsigned view=0;view<views.size();++view)if(views[view].slot!=peer.ids[view])
      throw FormatError("Numeric camera binding changed an admitted view slot");
    remotes|=std::uint16_t(1u<<endpoint);
  }
  if(remotes!=std::uint16_t(bank->context().peers&~(1u<<bank->context().host)))
    throw FormatError("Numeric camera binding omitted an admitted physical peer");
  // No gameplay tick has run. Retire pre-admission private presentation state
  // so the authentic initial source cut can pair untouched local numeric banks.
  for(auto &peer:h.peers){peer.vehicle_camera.reset();peer.vehicle_camera_tick.reset();
    peer.player_views={};peer.vehicle_views={};peer.death_views={};}
  h.admitted_cameras=std::move(bank);
}
LanHost::Continuation LanHost::checkpoint(MultiplayerMatch::AuthorityDigest binding)const {
  const auto &h=*impl_;auto *world=h.match().source_object_runtime();
  if(!h.udp.relay||!world||!world->owns_physics()||
      std::ranges::all_of(binding,[](auto b){return b==std::byte{};}))
    throw FormatError("Host continuation requires an admitted native cut and logical peer transport");
  host_continuation_boundary(*world);SourceMatchAuthority authority(h.match(),*world);
  const auto before=authority.execution_boundary();
  auto saved=std::make_shared<Continuation::Data>();
  saved->binding=binding;saved->fingerprint=h.fingerprint;saved->tick=before.tick;
  saved->configuration=h.session_configuration;saved->admissions=h.admissions;
  saved->local_players=host_local_players(*world);
  saved->roster=authority.player_admissions(allocated_host_slots(h.match()));
  if(h.adopter && h.adopter_match==h.world_match)saved->motion_adoption=h.adopter->checkpoint();
  const auto now=Clock::now();std::uint16_t endpoints{},slots{};
  for(const auto &peer:h.peers) {
    const auto endpoint=ntohl(peer.address.sin_addr.s_addr)-1;
    if(endpoint>=multiplayer_capacity||peer.address.sin_port||peer.address.sin_family!=AF_INET||
        (endpoints&(1u<<endpoint))||peer.ids.empty()||peer.ids.size()>4)
      throw FormatError("Host continuation has an invalid logical endpoint bank");
    endpoints|=std::uint16_t(1u<<endpoint);
    std::vector<unsigned> admitted;
    for(const auto &p:h.admissions)if(online_admission_peer(p)==endpoint)admitted.push_back(p.slot);
    if(admitted!=peer.ids||peer.selected_teams.size()!=peer.ids.size()||peer.profiles.size()!=peer.ids.size())
      throw FormatError("Host continuation differs from its accepted couch roster");
    for(auto slot:peer.ids) {
      if(slot>=multiplayer_capacity||(slots&(1u<<slot))||h.match().player(slot).source_datum==null_datum||
          (h.match().player(slot).source_flags&2u))
        throw FormatError("Host continuation has a missing, duplicate or departed remote player");
      slots|=std::uint16_t(1u<<slot);
    }
    auto &p=saved->peers.emplace_back();p.endpoint=endpoint;p.nonce=peer.nonce;p.cookie=peer.cookie;
    p.ids=peer.ids;p.selected_teams=peer.selected_teams;p.profiles=peer.profiles;
    p.sequence=peer.sequence;p.snapshot_sequence=peer.snapshot_sequence;p.seen=peer.seen;
    p.last_snapshot=peer.last_snapshot;
    p.idle=peer.age(now);p.controls=peer.controls;p.received_presses=peer.received_presses;
    p.delivered_presses=peer.delivered_presses;p.completed=peer.completed;p.completed_vehicle=peer.completed_vehicle;
    if(h.admitted_cameras)p.camera=h.admitted_cameras->checkpoint(endpoint);
    else if(peer.vehicle_camera)p.camera=peer.vehicle_camera->checkpoint(binding);
    p.camera_tick=peer.vehicle_camera_tick;p.player_views=peer.player_views;p.vehicle_views=peer.vehicle_views;p.death_views=peer.death_views;
    p.camera_jump_serial=peer.camera_jump_serial;
    p.view=peer.view;p.latest_presses=peer.latest_presses;p.pending=peer.pending;
    p.consumed_known=peer.consumed_known;p.consumed=peer.consumed;p.consumed_motion=peer.consumed_motion;
    p.report_steps=peer.report_steps;p.consumed_inputs=peer.consumed_inputs;
    p.skipped_inputs=peer.skipped_inputs;p.repeated_ticks=peer.repeated_ticks;
    validate_source_host_input_continuation(p);
  }
  if(authority.execution_boundary()!=before)
    throw FormatError("Native world changed during host continuation capture");
  Continuation result;result.data_=std::move(saved);return result;
}
void LanHost::verify_admitted_cameras(const Continuation &saved,const SourceAdmittedCameraBank &bank) {
  if(!saved.data_||saved.data_->binding!=source_authority_binding(bank.context()))
    throw FormatError("Numeric camera sidecar has another independently admitted context");
  std::uint16_t remotes{};
  for(const auto &peer:saved.data_->peers){const auto views=bank.views(peer.endpoint);
    if(!peer.camera||views.size()!=peer.ids.size()||
        !NativeVehicleCamera::same_checkpoint(*peer.camera,bank.checkpoint(peer.endpoint)))
      throw FormatError("Derived numeric camera differs from the certified host sidecar");
    for(unsigned view=0;view<views.size();++view)if(views[view].slot!=peer.ids[view])
      throw FormatError("Numeric camera sidecar changed its admitted source view");
    remotes|=std::uint16_t(1u<<peer.endpoint);
  }
  if(remotes!=std::uint16_t(bank.context().peers&~(1u<<bank.context().host)))
    throw FormatError("Numeric camera sidecar omitted an admitted physical peer");
}
std::unique_ptr<LanHost> LanHost::resume(MultiplayerMatch &match,std::shared_ptr<MultiplayerDatagrams> transport,
    std::uint64_t fingerprint,std::vector<OnlineAdmission> admissions,const Continuation &cut,
    MultiplayerMatch::AuthorityDigest binding,std::span<const SourcePlayerAdmission> accepted_roster) {
  auto *world=match.source_object_runtime();
  if(!cut.data_||!transport||!world||!world->owns_physics())
    throw FormatError("Host continuation requires owning state, a native world and logical transport");
  host_continuation_boundary(*world);SourceMatchAuthority authority(match,*world);
  const auto before=authority.execution_boundary();const auto &saved=*cut.data_;
  const auto actual=authority.player_admissions(allocated_host_slots(match));
  std::vector<SourcePlayerAdmission> accepted(accepted_roster.begin(),accepted_roster.end());
  std::ranges::sort(accepted,{},&SourcePlayerAdmission::slot);
  if(saved.binding!=binding||saved.fingerprint!=fingerprint||saved.tick!=before.tick||
      !same_host_admissions(saved.admissions,admissions)||accepted!=saved.roster||actual!=accepted||
      saved.local_players!=host_local_players(*world))
    throw FormatError("Host continuation differs from its admitted cut, native identities or connection roster");
  for(const auto &peer:saved.peers){validate_source_host_input_continuation(peer);
    for(unsigned view=0;view<peer.ids.size();++view){
    const auto slot=peer.ids[view];const auto admitted=std::ranges::find(admissions,slot,&OnlineAdmission::slot);
    if(admitted==admissions.end()||peer.profiles[view]!=match.player(slot).source_profile_request||
        peer.selected_teams[view]!=(match.team_mode()?admitted->team:-1))
      throw FormatError("Host continuation has a different admitted profile request or join team");
  }}
  auto host=std::make_unique<LanHost>(match,std::move(transport),fingerprint,std::move(admissions));
  auto &h=*host->impl_;
  if(h.session_configuration!=saved.configuration)
    throw FormatError("Host continuation has a different native session configuration");
  h.peers.reserve(saved.peers.size());const auto now=Clock::now();
  if(saved.motion_adoption){
    h.prepare_motion_adopter();
    try{h.adopter->restore(*saved.motion_adoption);}
    catch(const std::invalid_argument&){throw FormatError("Host continuation has invalid or foreign motion-adoption history");}
  }
  for(const auto &p:saved.peers) {
    Impl::Peer peer;peer.address={};peer.address.sin_family=AF_INET;
    peer.address.sin_addr.s_addr=htonl(p.endpoint+1);peer.nonce=p.nonce;peer.cookie=p.cookie;
    peer.ids=p.ids;peer.selected_teams=p.selected_teams;peer.profiles=p.profiles;
    peer.sequence=p.sequence;peer.snapshot_sequence=p.snapshot_sequence;peer.seen=p.seen;
    peer.last_snapshot=p.last_snapshot;
    // Retain the observed idle age. Time spent in the paused continuation is
    // neither fresh peer traffic nor time executing the resumed match.
    peer.last=now;peer.idle_offset=p.idle;peer.controls=p.controls;peer.received_presses=p.received_presses;
    peer.delivered_presses=p.delivered_presses;peer.completed=p.completed;peer.completed_vehicle=p.completed_vehicle;
    peer.view=p.view;peer.latest_presses=p.latest_presses;peer.pending=p.pending;
    peer.consumed_known=p.consumed_known;peer.consumed=p.consumed;peer.consumed_motion=p.consumed_motion;
    peer.report_steps=p.report_steps;peer.consumed_inputs=p.consumed_inputs;
    peer.skipped_inputs=p.skipped_inputs;peer.repeated_ticks=p.repeated_ticks;
    if(p.camera) {
      if(!match.original_data())throw FormatError("Host continuation lost native camera constants");
      peer.vehicle_camera=std::make_unique<NativeVehicleCamera>(*world,*match.original_data());
      auto prepared=peer.vehicle_camera->prepare(*p.camera,binding);
      if(!peer.vehicle_camera->commit(std::move(prepared)))
        throw FormatError("Host continuation could not restore its private remote camera");
    }
    peer.vehicle_camera_tick=p.camera_tick;peer.player_views=p.player_views;peer.vehicle_views=p.vehicle_views;peer.death_views=p.death_views;
    peer.camera_jump_serial=p.camera_jump_serial;h.peers.push_back(std::move(peer));
  }
  if(authority.execution_boundary()!=before)
    throw FormatError("Native world changed during host continuation preparation");
  return host;
}
LanHost::HostLossResume LanHost::resume_after_host_loss(MultiplayerMatch &match,
    std::shared_ptr<MultiplayerDatagrams> transport,std::uint64_t fingerprint,std::vector<OnlineAdmission> admissions,
    const Continuation &cut,const AuthorityTransferContext &previous,const AuthorityTransferContext &next,
    std::span<const SourcePlayerAdmission> accepted){
  host_loss_contexts(previous,next);
  const auto before_binding=source_authority_binding(previous),after_binding=source_authority_binding(next);
  auto *world=match.source_object_runtime();
  if(!cut.data_||!world||!world->owns_physics()||cut.data_->binding!=before_binding)
    throw FormatError("Host loss has no owning native predecessor continuation");
  host_continuation_boundary(*world);SourceMatchAuthority authority(match,*world);const auto before=authority.execution_boundary();
  const auto &saved=*cut.data_;const auto promoted=std::ranges::find(saved.peers,next.host,&Continuation::Data::Peer::endpoint);
  if(promoted==saved.peers.end())throw FormatError("Replacement host has no admitted predecessor peer state");
  std::vector<unsigned> local_slots;
  for(const auto &p:admissions)if(online_admission_peer(p)==next.host)local_slots.push_back(p.slot);
  if(local_slots.empty()||local_slots!=promoted->ids||local_slots.size()>4)
    throw FormatError("Replacement host has a different admitted couch roster");
  if(promoted->profiles.size()!=local_slots.size()||promoted->selected_teams.size()!=local_slots.size())
    throw FormatError("Replacement host has an incomplete original profile request bank");
  std::array<std::uint32_t,4> local_players;local_players.fill(null_datum);
  for(unsigned i=0;i<local_slots.size();++i){const auto found=std::ranges::find(accepted,local_slots[i],&SourcePlayerAdmission::slot);
    if(found==accepted.end())throw FormatError("Replacement host omitted an independently admitted local player");
    const auto &player=match.player(local_slots[i]);const auto &admission=admissions.at(local_slots[i]);
    if(promoted->profiles[i]!=player.source_profile_request||
        promoted->selected_teams[i]!=(match.team_mode()?admission.team:-1))
      throw FormatError("Replacement host changed a local profile request or join team");
    local_players[i]=found->player;
  }
  if(host_local_players(*world)!=local_players)
    throw FormatError("Replacement native world has not rebound to its new local couch views");
  const auto rebind_camera=[&](const Continuation::Data::Peer &p){
    std::optional<NativeVehicleCamera::Checkpoint> camera;
    if(p.camera){std::vector<SourcePlayerAdmission> views;
      for(auto slot:p.ids){const auto found=std::ranges::find(accepted,slot,&SourcePlayerAdmission::slot);
        if(found==accepted.end())throw FormatError("Host loss omitted a camera's independent player admission");views.push_back(*found);}
      camera=NativeVehicleCamera::rebind_checkpoint(*p.camera,before_binding,after_binding,views);
    }return camera;
  };
  LocalContinuation local{promoted->ids,promoted->controls,promoted->received_presses,promoted->delivered_presses,
      promoted->completed,promoted->completed_vehicle,rebind_camera(*promoted),promoted->camera_tick,
      promoted->vehicle_views,promoted->death_views,promoted->camera_jump_serial,promoted->player_views};
  auto rebound=std::make_shared<Continuation::Data>(saved);rebound->binding=after_binding;rebound->local_players=local_players;
  std::erase_if(rebound->peers,[&](const auto &p){return p.endpoint==next.host;});
  for(auto &p:rebound->peers){p.camera=rebind_camera(p);p.last_snapshot.reset();}
  Continuation incoming;incoming.data_=std::move(rebound);
  auto host=resume(match,std::move(transport),fingerprint,std::move(admissions),incoming,after_binding,accepted);
  if(authority.execution_boundary()!=before)throw FormatError("Host role transition changed its native world");
  host->impl_->continuation_liveness_pending=true;
  return {std::move(host),std::move(local)};
}
bool LanHost::continuation_liveness_ready()const noexcept{
  const auto &h=*impl_;
  return std::this_thread::get_id()==h.liveness_executor&&h.continuation_liveness_pending;
}
bool LanHost::activate_continuation_liveness()noexcept{
  auto &h=*impl_;
  if(!continuation_liveness_ready())return false;
  const auto activated=Clock::now();
  // No actual peer traffic arrived while SourcePeerHostTakeover kept this
  // owner private. Preserve its saved idle offset; heard() would erase that
  // debt and falsely claim a newly accepted input. Diagnostic receipt ages
  // and acceptance counters remain untouched.
  for(auto &peer:h.peers)peer.last=activated;
  h.continuation_liveness_pending=false;return true;
}
void LanHost::receive_local_continuation(LocalContinuation &saved,std::array<Controls,multiplayer_capacity> &input){
  if(saved.slots.empty()||saved.slots.size()>4)throw FormatError("Local continuation has no admitted couch seats");
  std::uint16_t seen{};for(auto slot:saved.slots){
    if(slot>=multiplayer_capacity||(seen&(1u<<slot)))throw FormatError("Local continuation repeats an invalid couch slot");
    seen|=std::uint16_t(1u<<slot);
  }
  for(unsigned j=0;j<saved.slots.size();++j){auto c=saved.controls[j];
    c.grenade=c.switch_weapon=c.melee=c.switch_grenade=false;
    std::array<bool *,10> actions{&c.jump,&c.fire,&c.reload,&c.grenade,&c.pickup,&c.dual_wield,&c.switch_weapon,&c.fire_secondary,&c.melee,&c.switch_grenade};
    for(unsigned action=0;action<actions.size();++action)
      if(newer(saved.received_presses[j][action],saved.delivered_presses[j][action])){
        *actions[action]=true;
        if(action==4||action==5){auto &duration=action==4?c.pickup_milliseconds:c.dual_wield_milliseconds;
          if(action==4){duration=saved.completed[j][0];c.vehicle_interaction_target=saved.completed_vehicle[j];}
          else duration=std::max(duration,saved.completed[j][1]);
          saved.delivered_presses[j][action]=saved.received_presses[j][action];
        }else ++saved.delivered_presses[j][action];
      }
    input[saved.slots[j]]=c;
  }
}
void LanHost::receive(std::array<Controls, multiplayer_capacity> &controls) {
  auto &h = *impl_;
  h.own();
  h.continuation_liveness_pending=false;
  ++h.candidate_revision;
  Packet p;
  sockaddr_in from{};
  for (unsigned packets = 0; packets < 256 && h.receive_packet(p, from); ++packets)
    try {
      LanPacketAuth::Key hello_key{};LanPacketAuth::Context hello_context{};
      if(!h.admit(p,from,&hello_key,&hello_context))continue;
      Reader control{p};
      const auto control_type=control.type();
      if(control_type==source_shadow_transport) {
        const auto nonce=control.get(8),cookie=control.get(8);
        if(h.shadow_lane)for(const auto& peer:h.peers)
          if(same(peer.address,from)&&peer.nonce==nonce&&peer.cookie==cookie)
            h.shadow_lane->receive(peer.cookie,std::span<const std::byte>(p).subspan(control.at),stream_milliseconds());
        // A presentation ACK must not refresh the age of consumed gameplay
        // input or keep stale held controls alive.
        continue;
      }
      if(control_type==system_link_ack) {
        const auto nonce=control.get(8),cookie=control.get(8);const auto revision=control.get(4);
        control.end();
        if(h.link)for(auto& peer:h.peers)if(same(peer.address,from) && peer.nonce==nonce && peer.cookie==cookie) {
          if(revision==h.link->revision){peer.link_ack=revision;peer.heard();}
        }
        continue;
      }
      auto request=decode_native_request(p,protocol_version);
      if(!request)throw FormatError("Invalid native host request");
      const auto nonce=std::visit([](const auto &value){return value.nonce;},*request);
      if(std::holds_alternative<NativeSessionQuery>(*request)) {
        h.describe(from,nonce,&hello_key,&hello_context);continue;
      }
      if (const auto *hello=std::get_if<NativeHelloRequest>(&*request)) {
        if(!h.world_match && h.link && h.link->phase==SystemLinkPhase::lobby) {
          h.admit_link_lobby(*hello,from,hello_key,hello_context);continue;
        }
        if(!h.world_match || (h.link && h.link->phase!=SystemLinkPhase::running && h.link->phase!=SystemLinkPhase::starting))continue;
        const auto fingerprint=hello->fingerprint;
        const auto count=hello->players.size();
        if (fingerprint != h.fingerprint) {
          h.rejection(from, nonce, "Map, shared data, starting configuration, or native network build differs",&hello_key,&hello_context);
          continue;
        }
        std::vector<std::int8_t> selected_teams;
        std::vector<std::optional<SourcePlayerConfiguration>> profiles;
        static_assert(std::tuple_size_v<SourcePlayerConfiguration> == native_request_profile_bytes);
        for(const auto &player:hello->players) {
          selected_teams.push_back(player.team);profiles.push_back(player.profile);
        }
        std::vector<const OnlineAdmission *> admissions;
        if (h.udp.relay) {
          const auto slot = ntohl(from.sin_addr.s_addr)-1;
          for(const auto &a:h.admissions)if(online_admission_peer(a)==slot)admissions.push_back(&a);
          if (count != admissions.size() || admissions.empty() || admissions.front()->slot!=slot) { h.rejection(from,nonce,"Local players are not admitted to this match",&hello_key,&hello_context); continue; }
          // The queue owner determines team and chosen display name. Profiles
          // remain appearance requests; they cannot rename a matched identity.
          for(unsigned i=0;i<count;++i)selected_teams[i] = h.match().team_mode() ? admissions[i]->team : -1;
        }
        if (std::any_of(selected_teams.begin(),selected_teams.end(),[&](auto team) {
              return team < (h.match().team_mode() ? 0 : -1) || team > 7;
            })) {
          h.rejection(from,nonce,"Team Slayer requires an explicitly selected source team 0..7",&hello_key,&hello_context);
          continue;
        }
        auto peer =
            std::find_if(h.peers.begin(), h.peers.end(),
                         [&](const auto &v) { return same(v.address, from); });
        if (peer != h.peers.end()) {
          if (peer->nonce == nonce && peer->selected_teams == selected_teams && peer->profiles==profiles &&
              (h.udp.relay||peer->authentication.peer==hello_key)) {
            const auto now=Clock::now();
            if(now-peer->last_response>=std::chrono::seconds(1) && now>=h.next_repeat_response){
              h.next_repeat_response=now+std::chrono::milliseconds(250);
              h.respond(*peer);
            }
          }
          continue;
        }
        // Native transport admission is one request for every local view.
        // Check capacity before creating any player: a rejected request must
        // not insert a never-joined team into the source sticky ranking mask.
        if (count > h.match().available_player_slots()) {
          h.rejection(from,nonce,"Multiplayer match is full",&hello_key,&hello_context);
          continue;
        }
        if(h.link && std::ranges::any_of(profiles,[](const auto& p){return !p;})) {
          h.rejection(from,nonce,"Choose a native local profile before joining this session",&hello_key,&hello_context);continue;
        }
        // Validate every local view before allocating any participant or
        // changing the original sticky team mask.
        try {
          for(unsigned i=0;i<count;++i)if(profiles[i]) {
            h.match().validate_player_configuration(*profiles[i],selected_teams[i]);
            native_player_configuration_name(*profiles[i]);
          }
        }catch(const FormatError& error) {
          h.rejection(from,nonce,error.what(),&hello_key,&hello_context);continue;
        }
        Impl::Peer created;
        created.address = from;
        created.nonce = nonce;
        created.cookie = random_cookie();
        if(!h.udp.relay)h.authentication.bind(created.authentication,hello_key,true,hello_context);
        created.selected_teams = selected_teams;
        created.profiles=profiles;
        try {
          for (unsigned i = 0; i < count; ++i)
            created.ids.push_back(h.match().join(!admissions.empty() ? admissions[i]->name : profiles[i] ? native_player_configuration_name(*profiles[i])
                : "LAN Player",selected_teams[i],profiles[i], !admissions.empty() ? std::optional(admissions[i]->slot) : std::nullopt));
        } catch (const FormatError &e) {
          for (auto id : created.ids)
            h.match().cancel_join(id);
          h.rejection(from, nonce, e.what(),&hello_key,&hello_context);
          continue;
        }
        for (unsigned i = 0; i < count; ++i)
          created.controls[i].yaw = h.match().unit(created.ids[i]).yaw;
        h.peers.push_back(std::move(created));
        if(h.link){for(auto slot:h.peers.back().ids)h.link_player(slot,h.peers.back().ids.front());h.link_changed();}
        h.respond(h.peers.back());
      } else {
        const auto *input=std::get_if<NativeInputRequest>(&*request);
        const auto *team_change=std::get_if<NativeTeamChangeRequest>(&*request);
        const auto cookie=input?input->cookie:team_change?team_change->cookie:std::get<NativeLeaveRequest>(*request).cookie;
        auto peer =
            std::find_if(h.peers.begin(), h.peers.end(), [&](const auto &v) {
              return same(v.address, from) && v.nonce == nonce &&
                     v.cookie == cookie;
            });
        if (peer == h.peers.end())
          continue;
        if(team_change) {
          const auto view=team_change->view;
          if(view>=peer->ids.size())continue;
          if(newer(team_change->sequence,peer->team_sequence[view])) {
            const auto error=h.world_match?h.match().change_team(peer->ids[view],team_change->team):
                change_system_link_team(peer->ids[view],team_change->team);
            auto result=header(team_change_result);put(result,peer->nonce,8);put(result,peer->cookie,8);put(result,team_change->sequence,4);
            put(result,view,1);put(result,team_change->team,1);put(result,std::min<std::size_t>(error.size(),256),2);
            for(auto c:std::string_view(error).substr(0,256))put(result,std::uint8_t(c),1);
            peer->team_sequence[view]=team_change->sequence;peer->team_results[view]=std::move(result);
          }
          if(team_change->sequence==peer->team_sequence[view])h.udp.send(h.udp.relay?peer->team_results[view]:h.authentication.seal(peer->team_results[view],peer->authentication,true),peer->address);
          peer->heard();continue;
        }
        if (!input) {
          h.remove(std::size_t(peer - h.peers.begin()),PeerRemovalReason::authenticated_leave,Clock::now());
          continue;
        }
        if(!h.world_match || (h.link && h.link->phase!=SystemLinkPhase::running && h.link->phase!=SystemLinkPhase::starting)) {peer->heard();continue;}
        peer->stream->ack({input->ack.latest,input->ack.mask,input->ack.flags},stream_milliseconds());
        const auto sequence=input->sequence;
        const auto count=input->controls.size();
        if (count != peer->ids.size())
          continue;
        std::array<WireControl, 4> decoded{};
        for (unsigned i = 0; i < count; ++i)
          decoded[i] = native_control(input->controls[i]);
        if(std::any_of(input->redundant.begin(),input->redundant.end(),[&](const auto &e){return e.controls.size()!=count;}))
          continue;
        // Queue this input and its repeats (item 5) when not consumed or
        // queued yet. Held fields come from each repeat; latest-state fields
        // (zoom serial, completions, intents) from this packet's newest input.
        const auto enqueue=[&](std::uint32_t at,const auto &fill,std::optional<NetcodeViewTime> view) {
          if(peer->consumed_known && !newer(at,peer->consumed))return;
          auto position=std::find_if(peer->pending.begin(),peer->pending.end(),[&](const auto &q){return !newer(at,q.sequence);});
          if(position!=peer->pending.end() && position->sequence==at)return;
          Impl::Peer::QueuedInput queued;queued.sequence=at;queued.view=view;
          for(unsigned view_index=0;view_index<count;++view_index) {
            fill(queued,view_index);
            queued.presses[view_index]=decoded[view_index].presses;
            queued.completed[view_index]=decoded[view_index].completed;
            queued.completed_vehicle[view_index]=decoded[view_index].completed_vehicle;
          }
          peer->pending.insert(position,std::move(queued));
        };
        const auto queue_input=[&] {
          enqueue(sequence,[&](auto &queued,unsigned i) {
            queued.controls[i]=decoded[i].control;queued.motion[i]=input->controls[i].motion;
          },input->view?std::optional(NetcodeViewTime{input->view->tick,input->view->fraction}):std::nullopt);
          for(const auto &repeat:input->redundant)
            enqueue(repeat.sequence,[&](auto &queued,unsigned i) {
              const auto &held=repeat.controls[i];
              auto c=decoded[i].control;
              c.forward=held.forward;c.right=held.right;c.yaw=held.yaw;c.pitch=held.pitch;c.zoom=held.zoom;
              const auto flags=held.flags;
              c.jump=flags&1;c.crouch=flags&2;c.fire=flags&4;c.reload=flags&8;c.grenade=flags&16;c.pickup=flags&32;
              c.dual_wield=flags&64;c.switch_weapon=flags&128;c.fire_secondary=flags&256;c.melee=flags&512;
              c.switch_grenade=flags&1024;
              queued.controls[i]=c; // repeats carry no motion report
            },std::nullopt);
        };
        if (!peer->seen || newer(sequence, peer->sequence)) {
          bool serials_valid=true;
          for(unsigned view=0;view<count;++view)
            for(unsigned action=0;action<decoded[view].presses.size();++action) {
              const auto received=decoded[view].presses[action],prior=peer->latest_presses[view][action];
              serials_valid&=received==prior || newer(received,prior);
            }
          if(!serials_valid)continue;
          for(unsigned view=0;view<count;++view)peer->latest_presses[view]=decoded[view].presses;
          queue_input();
          peer->awaiting_world=false;
          peer->sequence = sequence;
          peer->seen = true;
          peer->heard();
          // Reuse the accepted input's actual heard clock. Duplicate Hello
          // refreshes ordinary liveness but cannot manufacture this witness.
          peer->last_accepted_input=peer->last;++peer->input_acceptances;
        } else if(peer->seen) {
          // An older authenticated packet can still fill a gap in the queue;
          // its serials and acknowledgement state are superseded.
          queue_input();
        }
      }
    } catch (const FormatError
                 &) { /* Malformed datagrams cannot mutate the match. */
    }
  // Remote displayed times are per receive: only live peer slots carry one.
  if(h.world_match)for(unsigned slot=0;slot<multiplayer_capacity;++slot)h.match().set_remote_view(slot,std::nullopt);
  for (std::size_t i = 0; i < h.peers.size();) {
    auto &peer = h.peers[i];
    const auto observed=Clock::now();
    const auto age = peer.age(observed);
    if (age > (h.link && h.link->phase==SystemLinkPhase::starting?std::chrono::seconds(180):std::chrono::seconds(5))) {
      h.remove(i,PeerRemovalReason::idle_timeout,observed);
      continue;
    }
    if(!h.world_match){++i;continue;}
    // Item 5: consume one input per tick in sequence order. A backlog beyond
    // three (bursts, clock drift) drops the oldest so buffering stays at most
    // two ticks; an empty queue holds the last consumed input.
    peer.consumed_motion={};
    if(!peer.pending.empty()) {
      while(peer.pending.size()>3){peer.pending.pop_front();++peer.skipped_inputs;}
      auto entry=std::move(peer.pending.front());peer.pending.pop_front();
      if(peer.consumed_known && entry.sequence!=peer.consumed+1)peer.skipped_inputs+=entry.sequence-peer.consumed-1;
      for(unsigned j=0;j<peer.ids.size();++j) {
        peer.controls[j]=entry.controls[j];peer.consumed_motion[j]=entry.motion[j];
        for(unsigned action=0;action<entry.presses[j].size();++action)
          if(newer(entry.presses[j][action],peer.received_presses[j][action]))
            peer.received_presses[j][action]=entry.presses[j][action];
        peer.completed[j]=entry.completed[j];peer.completed_vehicle[j]=entry.completed_vehicle[j];
      }
      peer.view=entry.view;peer.consumed=entry.sequence;peer.consumed_known=true;++peer.consumed_inputs;
    } else if(peer.consumed_known)++peer.repeated_ticks;
    for(unsigned j=0;j<peer.ids.size();++j)++peer.report_steps[j];
    for (unsigned j = 0; j < peer.ids.size(); ++j) {
      auto c = peer.controls[j];
      // Grenade is a consumed pulse, never a retained held input.
      c.grenade = c.switch_weapon = c.melee = c.switch_grenade = false;
      if (age > std::chrono::milliseconds(500)) {
        c.forward = c.right = 0;
        c.jump = c.fire = c.reload = c.fire_secondary = false;
        // Original1521B0 masks an already consumed interaction until its
        // physical release. A timeout must not clear that native latch and
        // turn the later completed hold into a second pickup/drop action.
        const auto slot=peer.ids[j];
        const auto consumed=h.match().source_engine_owned()?h.match().player(slot).source_flags:
            h.match().unit(slot).source_player_actions.flags;
        c.pickup=c.pickup && (consumed&0x10u);
        c.dual_wield=c.dual_wield && (consumed&0x20u);
        c.pickup_milliseconds=c.dual_wield_milliseconds=0;
        peer.delivered_presses[j]=peer.received_presses[j];
      } else {
        std::array<bool *,10> actions{&c.jump,&c.fire,&c.reload,&c.grenade,&c.pickup,&c.dual_wield,&c.switch_weapon,&c.fire_secondary,&c.melee,&c.switch_grenade};
        for(unsigned action=0;action<actions.size();++action)
          if(newer(peer.received_presses[j][action],peer.delivered_presses[j][action])) {
            *actions[action]=true;
            if(action==4 || action==5) {
              auto &duration=action==4?c.pickup_milliseconds:c.dual_wield_milliseconds;
              if(action==4) {
                duration=peer.completed[j][0];
                c.vehicle_interaction_target=peer.completed_vehicle[j];
              } else duration=std::max(duration,peer.completed[j][1]);
              // A completion serial owns its saved duration, independently of
              // the latest held input. Later neutral packets repeat both.
              peer.delivered_presses[j][action]=peer.received_presses[j][action];
            } else ++peer.delivered_presses[j][action];
          }
      }
      controls[peer.ids[j]] = c;
      if(age<=std::chrono::milliseconds(500))h.match().set_remote_view(peer.ids[j],peer.view);
    }
    ++i;
  }
  if(h.link) {
    if(h.link->phase==SystemLinkPhase::reviewing && std::ranges::all_of(h.peers,[&](const auto& p){return p.link_ack==h.link->revision;})) {
      h.link->phase=SystemLinkPhase::postgame;h.link_changed();
    }
    if(h.link->phase==SystemLinkPhase::starting && std::ranges::none_of(h.peers,[](const auto& p){return p.awaiting_world;})) {
      h.link->phase=SystemLinkPhase::running;h.link_changed();
    }
    h.send_link();
  }
  h.service_shadows();

}
void LanHost::broadcast() {
  impl_->broadcast(Impl::ShadowPublication::Frame);
}
void LanHost::broadcast_pregame(bool roster_admitted) {
  impl_->broadcast(roster_admitted?Impl::ShadowPublication::Pregame:Impl::ShadowPublication::Disabled);
}
void LanHost::bind_shadow_lane(std::unique_ptr<SourceShadowHostLane> lane) {
  impl_->own();
  if(!lane || impl_->shadow_lane)throw FormatError("Shadow lane requires an exclusive native host owner");
  impl_->shadow_lane=std::move(lane);
}
void LanHost::disable_shadow_lane() {
  impl_->own();impl_->shadow_lane.reset();
}
void LanHost::update_shadow_roster(std::span<const OnlineAdmission> roster) {
  impl_->own();if(impl_->shadow_lane)impl_->shadow_lane->update_roster(roster);
}
bool LanHost::shadow_publication_pending()const {
  impl_->own();return impl_->shadow_lane&&impl_->shadow_lane->pending();
}
bool LanHost::capture_shadow_state() {
  impl_->own();
  if(impl_->shadow_lane&&impl_->link)impl_->shadow_lane->update_roster(impl_->link->roster);
  const bool captured=impl_->shadow_lane&&impl_->shadow_lane->capture();
  impl_->service_shadows();return captured;
}
bool LanHost::initial_shadow_ready(bool wait_for_declarations) {
  impl_->own();
  return !impl_->udp.relay || !impl_->shadow_lane || impl_->shadow_lane->initial_ready(wait_for_declarations);
}
SourceShadowTransportStatistics LanHost::shadow_transport_statistics()const {
  impl_->own();return impl_->shadow_lane?impl_->shadow_lane->statistics():SourceShadowTransportStatistics{};
}
struct LanHost::CandidateEmission::Data {
  struct Peer {unsigned endpoint;std::vector<unsigned> ids;MultiplayerSnapshotStamp stamp;};
  std::weak_ptr<const void> owner;
  std::weak_ptr<PeerSnapshotCandidate> delivery;
  PeerSnapshotToken token;
  std::uint64_t revision{};
  std::uint32_t tick{};
  std::vector<Peer> peers;
};
const PeerSnapshotToken &LanHost::CandidateEmission::token()const noexcept{
  static const PeerSnapshotToken empty;return data_?data_->token:empty;
}
std::uint32_t LanHost::CandidateEmission::tick()const noexcept{return data_?data_->tick:0;}
LanHost::CandidateBroadcast LanHost::broadcast_candidate(
    std::shared_ptr<PeerSnapshotCandidate> delivery,const PeerSnapshotToken &token){
  auto &h=*impl_;h.own();
  if(!delivery||delivery->self()!=token.context.host||!h.udp.relay)return {};
  const auto prepared=delivery->state();
  if(prepared.pending!=token||prepared.context!=token.context||prepared.closing||prepared.published||
      prepared.armed!=token.recipients||prepared.recipients!=token.recipients)return {};
  auto emission=std::make_shared<CandidateEmission::Data>();
  emission->owner=h.candidate_owner;emission->delivery=delivery;emission->token=token;
  std::uint16_t endpoints{};
  for(const auto &peer:h.peers){const auto endpoint=ntohl(peer.address.sin_addr.s_addr)-1;
    if(endpoint>=16||peer.address.sin_port||peer.address.sin_family!=AF_INET||(endpoints&(1u<<endpoint)))return {};
    endpoints|=std::uint16_t(1u<<endpoint);
  }
  if(endpoints!=token.recipients)return {};
  h.continuation_liveness_pending=false;
  h.adopt_motion(); // Same tick as broadcast(); a repeated call adopts nothing new.
  std::vector<PeerSnapshotArchive> archives;archives.reserve(h.peers.size());emission->peers.reserve(h.peers.size());
  try{
    for(auto &peer:h.peers){const auto endpoint=ntohl(peer.address.sin_addr.s_addr)-1;
      PeerSnapshotArchive archive{endpoint,{}};h.respond(peer,&archive.bytes,Impl::ShadowPublication::Frame);
      if(!peer.last_snapshot)throw FormatError("Candidate broadcast lost its actual snapshot stamp");
      if(emission->peers.empty())emission->tick=peer.last_snapshot->tick;
      else if(emission->tick!=peer.last_snapshot->tick)throw FormatError("Candidate broadcast crossed native ticks");
      emission->peers.push_back({endpoint,peer.ids,*peer.last_snapshot});archives.push_back(std::move(archive));
    }
    emission->revision=h.candidate_revision;
    const auto now=std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now().time_since_epoch()).count();
    if(!delivery->publish(token,std::move(archives),now)){delivery->close(token,PeerSnapshotClose::Abort);return {true,{}};}
  }catch(...){delivery->close(token,PeerSnapshotClose::Abort);throw;}
  CandidateEmission result;result.data_=std::move(emission);return {true,std::move(result)};
}
bool LanHost::candidate_current(const CandidateEmission &emission,const std::shared_ptr<PeerSnapshotCandidate> &expected)const noexcept{
  try{
    const auto &h=*impl_;h.own();if(!emission.data_)return false;const auto &e=*emission.data_;
    if(e.owner.lock()!=h.candidate_owner||e.revision!=h.candidate_revision||e.peers.size()!=h.peers.size())return false;
    const auto delivery=e.delivery.lock();if(!delivery||delivery!=expected)return false;const auto state=delivery->state();
    if(state.pending!=e.token||!state.published||state.closing)return false;
    for(const auto &p:e.peers){const auto peer=std::ranges::find_if(h.peers,[&](const auto &v){
        return v.address.sin_family==AF_INET&&!v.address.sin_port&&ntohl(v.address.sin_addr.s_addr)==p.endpoint+1;});
      if(peer==h.peers.end()||peer->ids!=p.ids||!peer->last_snapshot||*peer->last_snapshot!=p.stamp||
          peer->snapshot_sequence!=p.stamp.sequence)return false;
    }return true;
  }catch(...){return false;}
}
void LanHost::enable_system_link_return(std::string map) {
  auto& h=*impl_;h.own();
  if(h.udp.relay || h.link || !h.match().session_configuration())throw FormatError("System Link return requires its actual raw LAN match");
  h.link.emplace();h.link->fingerprint=h.fingerprint;h.link->map=std::move(map);h.link->variant=*h.match().session_configuration();
  h.link->netcode_mode=h.match().netcode_mode();h.link->available_team_mask=h.match().state().available_team_mask;
  for(unsigned i=0;i<16;++i)if(h.match().player(i).connected)h.link_player(i,0);
  for(const auto& peer:h.peers)for(auto slot:peer.ids) {
    auto row=std::ranges::find(h.link->roster,slot,&OnlineAdmission::slot);row->peer=peer.ids.front();
  }
  h.configuration_service.request_stop();if(h.configuration_service.joinable())h.configuration_service.join();
  h.session_configuration=encode_session_variant(h.link->variant,h.link->map);h.start_configuration_service();
  h.link_changed();
}
const SystemLinkState& LanHost::system_link_state() const {
  impl_->own();if(!impl_->link)throw FormatError("No retained System Link session");return *impl_->link;
}
void LanHost::publish_system_link_results() {
  auto& h=*impl_;h.own();
  if(!h.link || h.link->phase!=SystemLinkPhase::running)throw FormatError("System Link results require the running native session");
  const auto result=online_postgame_publish(h.match(),h.link->variant,h.link->roster);
  h.link->report.assign(result.source.begin(),result.source.end());h.link->phase=SystemLinkPhase::reviewing;h.link_changed();
}
void LanHost::retire_system_link_world() {
  auto& h=*impl_;h.own();
  if(!h.link || h.link->phase!=SystemLinkPhase::postgame)throw FormatError("System Link world retirement requires confirmed native results");
  for(auto& peer:h.peers){peer.vehicle_camera.reset();peer.vehicle_camera_tick.reset();peer.player_views={};peer.vehicle_views={};peer.death_views={};peer.last_snapshot.reset();peer.stream=std::make_unique<SnapshotStreamSender>(delta_chunk,delta_overhead);}
  h.shadow_lane.reset();h.world_match=nullptr;
}
void LanHost::service_system_link_lobby() {
  if(impl_->world_match)throw FormatError("Lobby service cannot borrow a live world");
  std::array<Controls,multiplayer_capacity> ignored{};receive(ignored);
}
void LanHost::continue_system_link_lobby() {
  auto& h=*impl_;h.own();
  if(h.world_match || !h.link || h.link->phase!=SystemLinkPhase::postgame)throw FormatError("PCR Done requires the retained world-free System Link session");
  h.link->phase=SystemLinkPhase::lobby;h.link->report.clear();h.link_changed();
}
std::string LanHost::change_system_link_team(unsigned slot,std::int16_t team) {
  auto &h=*impl_;h.own();
  if(h.world_match || !h.link || h.link->phase!=SystemLinkPhase::lobby)return "The lobby is unavailable.";
  if(h.link->countdown>=0)return "Cancel the countdown before changing teams.";
  if(!source_game_variant_get(source_game_variant(h.link->variant),91))return "This game has no teams.";
  if(team<0 || team>=8 || !(h.link->available_team_mask&(1u<<team)))return "That team is unavailable in this game.";
  auto row=std::ranges::find(h.link->roster,slot,&OnlineAdmission::slot);
  if(row==h.link->roster.end() || !(h.link->active_players&(1u<<slot)) || !h.link->profiles[slot])return "This player has left the session.";
  if(row->team==team)return {};
  row->team=team;(*h.link->profiles[slot])[0x7c]=std::uint8_t(team);h.link_changed();return {};
}
void LanHost::system_link_countdown(std::int32_t stage) {
  auto& h=*impl_;h.own();
  if(h.world_match || !h.link || h.link->phase!=SystemLinkPhase::lobby || stage < -1 || stage>10)throw FormatError("Countdown requires the actual System Link lobby");
  h.link->countdown=stage;h.link_changed();
}
void LanHost::resume_system_link_world(MultiplayerMatch& match,std::uint64_t fingerprint,const UiVariant& variant,std::string map) {
  auto& h=*impl_;h.own();
  if(h.world_match || !h.link || h.link->phase!=SystemLinkPhase::lobby)throw FormatError("System Link Start requires the retained lobby");
  h.shadow_lane.reset();
  auto& admitted=Impl::admitted(match);auto next=*h.link;
  if(next.generation==std::numeric_limits<std::uint32_t>::max())throw FormatError("System Link world generation exhausted");
  for(unsigned slot=0;slot<16;++slot)if(match.player(slot).connected) {
    const auto row=std::ranges::find(next.roster,slot,&OnlineAdmission::slot);
    if(row==next.roster.end() || row->peer!=0 || row->name!=match.player(slot).name)
      throw FormatError("System Link restart changed its local admission");
    row->team=match.team_mode()?match.player(slot).source_membership:-1;next.profiles[slot]=match.player(slot).source_profile_request;
  }
  // These operations belong exclusively to the new private world. Refusal
  // leaves the retained socket, keys, cookies and lobby publication intact.
  std::vector<std::vector<std::int8_t>> next_teams;
  for(const auto& peer:h.peers) {
    auto& teams=next_teams.emplace_back();
    for(unsigned i=0;i<peer.ids.size();++i) {
      const auto slot=peer.ids[i];
      if(!next.profiles[slot])throw FormatError("System Link restart lost the actual selected remote profile");
      // A FFA admission has no playing team. The committed native profile
      // retains the player's chosen color/team for a later team match.
      const auto team=match.team_mode()?std::bit_cast<std::int8_t>((*next.profiles[slot])[0x7c]):std::int8_t(-1);
      if(match.team_mode() && (team<0 || team>7))throw FormatError("System Link restart requires a selected playing team");
      match.validate_player_configuration(*next.profiles[slot],team);teams.push_back(team);
    }
  }
  for(unsigned n=0;n<h.peers.size();++n) {
    const auto& peer=h.peers[n];
    for(unsigned i=0;i<peer.ids.size();++i) {
      const auto slot=peer.ids[i];const auto row=std::ranges::find(next.roster,slot,&OnlineAdmission::slot);
      if(row==next.roster.end() || match.join(row->name,next_teams[n][i],next.profiles[slot],slot)!=slot)
        throw FormatError("System Link restart changed its admitted native slot");
      row->team=match.team_mode()?match.player(slot).source_membership:-1;
    }
  }
  std::vector<std::unique_ptr<SnapshotStreamSender>> streams;std::vector<std::uint64_t> cookies;
  for(const auto& peer:h.peers){(void)peer;streams.push_back(std::make_unique<SnapshotStreamSender>(delta_chunk,delta_overhead));cookies.push_back(random_cookie());}
  std::erase_if(next.roster,[&](const auto& p){return !(next.active_players&(1u<<p.slot));});
  for(unsigned slot=0;slot<16;++slot)if(!(next.active_players&(1u<<slot)))next.profiles[slot].reset();
  next.fingerprint=fingerprint;next.variant=variant;next.map=map;++next.generation;++next.revision;
  next.countdown=-1;next.phase=SystemLinkPhase::starting;next.netcode_mode=match.netcode_mode();next.available_team_mask=match.state().available_team_mask;
  auto body=encode_link_state(next),configuration=encode_session_variant(variant,map);
  h.configuration_service.request_stop();if(h.configuration_service.joinable())h.configuration_service.join();
  h.world_match=&admitted;h.fingerprint=fingerprint;h.session_configuration=std::move(configuration);
  h.link=std::move(next);h.link_body=std::move(body);h.last_removal.reset();
  for(unsigned n=0;n<h.peers.size();++n) {
    auto& peer=h.peers[n];peer.controls={};peer.received_presses={};peer.delivered_presses={};peer.completed={};peer.completed_vehicle={};
    peer.selected_teams=std::move(next_teams[n]);
    for(unsigned i=0;i<peer.ids.size();++i)peer.profiles[i]=h.link->profiles[peer.ids[i]];
    peer.team_sequence={};peer.team_results={};
    peer.latest_presses={};peer.pending.clear();peer.consumed_known=false;peer.consumed=0;peer.consumed_motion={};peer.report_steps={};
    peer.cookie=cookies[n];peer.sequence=0;peer.seen=false;peer.awaiting_world=true;peer.vehicle_camera_tick.reset();peer.camera_jump_serial={};
    peer.stream=std::move(streams[n]);peer.last_accepted_input.reset();peer.link_fragment=0;peer.link_sent={};
    // Liveness retains actual received traffic; preparation is not a packet.
  }
  h.start_configuration_service();
}
struct LanClient::SnapshotCandidate {
  std::weak_ptr<const void> live;
  std::shared_ptr<PeerSnapshotCandidate> delivery;
  PeerSnapshotToken token;
  const std::thread::id executor=std::this_thread::get_id();
  std::optional<PeerSnapshotCandidate::Delivery> packet;
  MultiplayerSnapshotOrigin origin;
  bool fenced=true,captured{},retired{};
};
struct LanClient::Impl {
  struct PendingTeam {std::uint32_t sequence{};std::int16_t team{};std::uint64_t cookie{};Clock::time_point started=Clock::now(),sent{};};
  std::array<std::optional<PendingTeam>,4> pending_teams;
  std::uint32_t next_team_sequence{};
  std::vector<TeamChangeResult> team_results;
  struct Assembly {
    std::uint64_t cookie{};
    unsigned total{}, count{}, received{};
    std::map<unsigned,Packet> fragments;
    Clock::time_point started=Clock::now();
  };
  Udp udp{0};
  sockaddr_in host;
  std::uint64_t fingerprint{}, nonce = random_id(), cookie{};
  LanAdmission::Cookie admission{};
  LanPacketAuth authentication;
  LanPacketAuth::Session authenticated_session;
  LanPacketAuth::Context handshake_context{};
  unsigned count{}, attempts{};
  Packet admission_hello;
  std::array<std::int8_t,4> selected_teams{-1,-1,-1,-1};
  std::array<std::optional<SourcePlayerConfiguration>,4> profiles;
  std::uint32_t sequence{};
  std::array<PressSerials,4> presses{};
  Packet latest_input;
  std::array<std::array<bool,6>,4> held{};
  std::array<InteractionDurations,4> active_interactions{},completed_interactions{};
  std::array<VehicleIntent,4> completed_vehicle{};
  std::uint32_t snapshot_sequence{};
  std::unique_ptr<SnapshotStreamReceiver> stream=std::make_unique<SnapshotStreamReceiver>(delta_chunk);
  std::array<std::optional<std::array<float,2>>,4> consumed_looks{};
  std::optional<NetcodeViewTime> view; // Displayed snapshot time for lag compensation.
  // Predicted motion for the next input, and the held fields of the two
  // inputs before it (newest first) repeated by every packet.
  std::array<std::optional<NativeMotionReport>,4> motion{};
  struct SentInput {std::uint32_t sequence{};std::array<NativeRedundantControl,4> views{};};
  std::deque<SentInput> sent;
  std::vector<InputReceipt> received_inputs;
  InputReceipt input_receipt;
  std::unique_ptr<SourceShadowClientLane> shadow_lane;
  std::optional<SourceShadowPeer> shadow_connection_bound;
  std::uint64_t shadow_declaration_cookie{};
  Clock::time_point shadow_declaration_until{},shadow_declaration_next{};
  struct ShadowSnapshot {
    MultiplayerState state;
    std::vector<unsigned> ids;
    std::array<std::optional<std::array<float,2>>,4> looks;
    InputReceipt input;
    MultiplayerSnapshotStamp stamp;
    bool reserved{};
  };
  struct PendingShadow {SourceShadowPayload payload;std::optional<ShadowSnapshot> decoded;};
  std::deque<PendingShadow> shadow_payloads;
  std::deque<AcceptedShadowCut> shadow_cuts;
  std::vector<AcceptedShadowCut> received_shadow_cuts;
  std::optional<std::uint32_t> latest_shadow_sequence;
  Clock::time_point shadow_diagnostic_at{};
  void shadow_connection(std::uint64_t accepted_cookie) {
    if(!shadow_lane)return;
    SourceShadowPeer next{accepted_cookie,fingerprint,nonce,accepted_cookie,
        (std::uint64_t(ntohl(host.sin_addr.s_addr))<<16)|ntohs(host.sin_port),ids};
    if(shadow_connection_bound && (next.key!=shadow_connection_bound->key ||
        next.fingerprint!=shadow_connection_bound->fingerprint || next.nonce!=shadow_connection_bound->nonce ||
        next.cookie!=shadow_connection_bound->cookie || next.revision!=shadow_connection_bound->revision)) {
      shadow_payloads.clear();shadow_cuts.clear();received_shadow_cuts.clear();latest_shadow_sequence.reset();
    }
    shadow_lane->connection(next);shadow_connection_bound=std::move(next);
  }
  void service_shadow_packets() {
    if(!shadow_lane||!cookie)return;
    for(auto& body:shadow_lane->poll(stream_milliseconds())) {
      auto packet=header(source_shadow_transport);put(packet,nonce,8);put(packet,cookie,8);
      packet.insert(packet.end(),body.begin(),body.end());
      if(packet.size()+LanPacketAuth::overhead>packet_limit)
        throw FormatError("Shadow ACK exceeded native datagram bound");
      udp.send(udp.relay?packet:authentication.seal(packet,authenticated_session,false),host);
    }
  }
  void declare_shadow_bootstrap() {
    if(!udp.relay || !connected || !cookie)return;
    const auto now=Clock::now();
    if(shadow_declaration_cookie!=cookie) {
      shadow_declaration_cookie=cookie;
      shadow_declaration_until=now+std::chrono::seconds(2);
      shadow_declaration_next=now;
    }
    if(now>shadow_declaration_until || now<shadow_declaration_next)return;
    auto packet=header(source_shadow_transport);put(packet,nonce,8);put(packet,cookie,8);
    put(packet,source_shadow_control_magic,4);put(packet,source_shadow_bootstrap_declaration,1);
    put(packet,bool(shadow_lane),1);
    udp.send(packet,host);
    shadow_declaration_next=now+std::chrono::milliseconds(75);
  }
  std::map<std::uint32_t,Assembly> assemblies;
  Clock::time_point assembly_window=Clock::now();
  unsigned assembly_creations{};
  bool connected{};
  MultiplayerState state;
  std::optional<SystemLinkState> link;
  std::uint32_t link_ack{},link_assembling{};
  std::optional<Assembly> link_assembly;
  MultiplayerSnapshotOrigin state_origin;
  std::vector<MultiplayerState> received_states;
  std::vector<MultiplayerSnapshotOrigin> received_origins;
  std::shared_ptr<const int> snapshot_owner=std::make_shared<const int>(0);
  std::shared_ptr<const void> candidate_live=std::make_shared<const unsigned char>(0);
  std::shared_ptr<SnapshotCandidate> candidate;
  std::vector<unsigned> ids;
  std::string error;
  std::uint64_t rejected_packets{};
  std::string last_packet_rejection;
  Clock::time_point last = Clock::now();
  std::optional<Clock::time_point> diagnostic_snapshot_at;
  std::optional<std::uint32_t> diagnostic_snapshot_sequence,diagnostic_snapshot_tick;
  std::optional<Clock::time_point> started;
  std::optional<AuthorityTransferContext> continuity;
  std::uint64_t rebind_revision{};
  unsigned physical_self=16;
  std::optional<std::uint32_t> rebound_tick;
  Impl(std::string address, std::uint64_t f, unsigned n, std::span<const std::int8_t> teams,
      std::span<const SourcePlayerConfiguration> selected_profiles)
      : fingerprint(f), count(n) {
    const auto selected=authenticated_lan_address(address);
    host=resolve(selected.endpoint);
    const auto destination=admission_endpoint(host);
    handshake_context=lan_handshake_context(nonce,fingerprint,destination);
    authentication.bind(authenticated_session,selected.host_key,false,handshake_context);
    if (n < 1 || n > 4)
      throw FormatError("LAN client requires 1..4 local players");
    if (!teams.empty() && (teams.size() != n ||
        std::any_of(teams.begin(),teams.end(),[](auto team){return team < 0 || team > 7;})))
      throw FormatError("LAN team selections must provide one source team 0..7 per local player");
    std::copy(teams.begin(),teams.end(),selected_teams.begin());
    if(!selected_profiles.empty() && selected_profiles.size()!=n)
      throw FormatError("LAN profiles must provide one complete record per local player");
    for(unsigned i=0;i<selected_profiles.size();++i) {
      native_player_configuration_name(selected_profiles[i]);
      profiles[i]=selected_profiles[i];
    }
  }
  Impl(std::shared_ptr<MultiplayerDatagrams> relay, unsigned peer, std::uint64_t f,
       std::span<const std::int8_t> teams, std::span<const SourcePlayerConfiguration> selected_profiles)
      : udp(std::move(relay)), fingerprint(f), count(1) {
    host={}; host.sin_family=AF_INET; host.sin_addr.s_addr=htonl(peer+1);
    count=unsigned(std::max(teams.size(),selected_profiles.size()));
    if(!count)count=1;
    if(count>4 || (!teams.empty() && teams.size()!=count) || (!selected_profiles.empty() && selected_profiles.size()!=count))
      throw FormatError("ONLINE local profiles/teams must describe one to four admitted players");
    for(unsigned i=0;i<teams.size();++i)selected_teams[i]=teams[i];
    for(unsigned i=0;i<selected_profiles.size();++i)profiles[i]=selected_profiles[i];
  }
};
LanClient::LanClient(const std::string &a, std::uint64_t f, unsigned n, std::span<const std::int8_t> teams,
    std::span<const SourcePlayerConfiguration> profiles)
    : impl_(std::make_unique<Impl>(a, f, n, teams,profiles)) {}
LanClient::~LanClient() {
  reject_snapshot_candidate(impl_->candidate);
  impl_->candidate_live.reset();
  if (impl_->connected || impl_->link) {
    auto p = header(leave);
    put(p, impl_->nonce, 8);
    put(p, impl_->cookie, 8);
    try{impl_->udp.send(impl_->udp.relay?p:impl_->authentication.seal(p,impl_->authenticated_session,false), impl_->host);}catch(const std::exception &){}
  }
}
LanClient::LanClient(std::shared_ptr<MultiplayerDatagrams> relay, unsigned host,
                     std::uint64_t f, std::span<const std::int8_t> teams,
                     std::span<const SourcePlayerConfiguration> profiles)
    : impl_(std::make_unique<Impl>(std::move(relay),host,f,teams,profiles)) {}
std::shared_ptr<LanClient::SnapshotCandidate> LanClient::arm_snapshot_candidate(
    std::shared_ptr<PeerSnapshotCandidate> delivery,const PeerSnapshotToken &token){
  auto &v=*impl_;
  if(!delivery||delivery->self()!=v.physical_self||!v.udp.relay||!v.connected||!v.error.empty()||!v.continuity||*v.continuity!=token.context||
      v.rebound_tick||v.physical_self>=16||!(token.recipients&(1u<<v.physical_self))||
      (v.candidate&&!v.candidate->retired))throw FormatError("Candidate fence requires the current admitted native client");
  const auto state=delivery->state();
  if(state.pending!=token||state.closing||state.context!=token.context||state.recipients!=token.recipients)
    throw FormatError("Candidate preparation has a different session token");
  if(!v.candidate_live)v.candidate_live=std::make_shared<const unsigned char>(0);
  auto candidate=std::make_shared<SnapshotCandidate>();candidate->live=v.candidate_live;
  candidate->delivery=std::move(delivery);candidate->token=token;
  v.candidate=candidate;
  if(!candidate->delivery->acknowledge_arm(token)){v.candidate.reset();throw FormatError("Candidate preparation retired before its native fence");}
  return candidate;
}
bool LanClient::snapshot_candidate_live(const std::shared_ptr<SnapshotCandidate> &c)noexcept{
  return c&&c->executor==std::this_thread::get_id()&&!c->retired&&!c->live.expired();
}
bool LanClient::snapshot_candidate_matches(const std::shared_ptr<SnapshotCandidate> &c,
    const MultiplayerSnapshotOrigin &origin)noexcept{
  return snapshot_candidate_live(c)&&c->origin.same(origin);
}
bool LanClient::capture_snapshot_candidate(const std::shared_ptr<SnapshotCandidate> &c)noexcept{
  try{
    if(!snapshot_candidate_live(c))return false;
    if(c->captured)return true;
    if(!c->origin.tick()||!c->packet||!c->delivery->acknowledge_captured(std::move(*c->packet)))return false;
    c->packet.reset();c->captured=true;c->fenced=false;return true;
  }catch(...){return false;}
}
bool LanClient::can_retire_snapshot_candidate(const std::shared_ptr<SnapshotCandidate> &c)noexcept{
  try{
    return c&&c->executor==std::this_thread::get_id()&&
        (c->retired||c->delivery->can_acknowledge_retired(c->token,c->packet));
  }catch(...){return false;}
}
bool LanClient::retire_snapshot_candidate(const std::shared_ptr<SnapshotCandidate> &c)noexcept{
  try{
    if(!c||c->executor!=std::this_thread::get_id())return false;
    if(c->retired)return true;
    if(!can_retire_snapshot_candidate(c))return false;
    // Foreground retirement drops its own receipt/fence before the worker can
    // publish Retired. A refused final ACK keeps the real delivery for retry.
    c->origin={};c->fenced=false;
    if(!c->delivery->acknowledge_retired(c->token,std::move(c->packet))){c->fenced=true;return false;}
    c->packet.reset();c->origin={};c->fenced=false;c->retired=true;return true;
  }catch(...){return false;}
}
void LanClient::reject_snapshot_candidate(const std::shared_ptr<SnapshotCandidate> &c)noexcept{
  try{if(c&&c->executor==std::this_thread::get_id()&&!c->retired)c->delivery->reject(c->token);}catch(...){}
}
void LanClient::set_view(std::uint32_t older,std::uint32_t newer,float blend) {
  impl_->view=netcode_view_time(older,newer,blend);
}
void LanClient::set_motion(unsigned view,std::optional<NativeMotionReport> motion) {
  if(view>=impl_->motion.size())throw FormatError("Motion view outside the joined couch");
  impl_->motion[view]=motion;
}
std::uint32_t LanClient::next_input_sequence()const{return impl_->sequence+1;}
std::span<const LanClient::InputReceipt> LanClient::received_inputs()const{return impl_->received_inputs;}
LanClient::InputReceipt LanClient::input_receipt()const{return impl_->input_receipt;}
std::string LanClient::request_team_change(unsigned view,std::int16_t team) {
  auto &v=*impl_;
  const bool lobby=v.link && v.link->phase==SystemLinkPhase::lobby && v.cookie && v.ids.size()==v.count;
  if((!v.connected && !lobby) || !v.error.empty())return "The host is unavailable.";
  if(view>=v.count || team<0 || team>=8)return "That player or team is unavailable.";
  if(!lobby && !v.state.team_changing)return "Team Changing is Off for this match.";
  if(lobby && (!source_game_variant_get(source_game_variant(v.link->variant),91) || v.link->countdown>=0))
    return "Teams cannot be changed while this lobby is starting.";
  if(!((lobby?v.link->available_team_mask:v.state.available_team_mask)&(1u<<team)))return "That team is unavailable in this match.";
  if(v.pending_teams[view])return "A team change is already pending.";
  if(++v.next_team_sequence==0)++v.next_team_sequence;
  v.pending_teams[view]=Impl::PendingTeam{v.next_team_sequence,team,v.cookie};return {};
}
std::vector<TeamChangeResult> LanClient::take_team_change_results() {
  auto result=std::move(impl_->team_results);impl_->team_results.clear();return result;
}
void LanClient::send(std::span<const Controls> c) {
  auto &v = *impl_;
  if (c.size() != v.count)
    throw FormatError("LAN input count differs from joined players");
  if (!v.error.empty())
    return;
  if (!v.connected && !(v.link && v.link->phase==SystemLinkPhase::lobby && v.cookie && v.ids.size()==v.count)) {
    if (v.attempts++ % 15)
      return;
    auto p = header(hello);
    put(p, v.nonce, 8);
    put(p, v.fingerprint, 8);
    put(p, v.count, 1);
    for (unsigned i = 0; i < v.count; ++i) put(p,std::uint8_t(v.selected_teams[i]),1);
    for(unsigned i=0;i<v.count;++i)encode_profile(p,v.profiles[i]);
    if(!v.udp.relay){
      auto secured=header(secure_hello);put(secured,v.nonce,8);put(secured,v.fingerprint,8);
      for(unsigned i=18;i<24;++i)put(secured,v.handshake_context[i],1);
      for(auto b:v.authentication.public_key())put(secured,b,1);
      secured.insert(secured.end(),p.begin(),p.end());p=std::move(secured);
    }
    v.admission_hello=p;
    v.udp.send(v.udp.relay?p:admission_envelope(p,v.admission), v.host);
    // Graphics/resource preparation may outlive the connection timeout.
    // Begin measuring an unanswered request only when one has been sent.
    if (!v.started) v.started = Clock::now();
    return;
  }
  for(unsigned view=0;view<v.count;++view)if(auto &pending=v.pending_teams[view]) {
    const auto now=Clock::now();
    if(pending->cookie!=v.cookie || now-pending->started>std::chrono::seconds(5)) {
      if(v.team_results.size()<4)v.team_results.push_back({view,pending->team,"The host did not accept the team change."});
      pending.reset();continue;
    }
    if(now-pending->sent<std::chrono::milliseconds(100))continue;
    auto request=header(team_change_request);put(request,v.nonce,8);put(request,v.cookie,8);
    put(request,pending->sequence,4);put(request,view,1);put(request,pending->team,1);
    v.udp.send(v.udp.relay?request:v.authentication.seal(request,v.authenticated_session,false),v.host);
    pending->sent=now;
  }
  auto p = header(input);
  put(p, v.nonce, 8);
  put(p, v.cookie, 8);
  put(p, ++v.sequence, 4);
  put(p, v.count, 1);
  for (unsigned view=0;view<c.size();++view) {
    const std::array<bool,6> down{c[view].jump,c[view].fire,c[view].reload,c[view].fire_secondary,c[view].pickup,c[view].dual_wield};
    for(unsigned action=0;action<4;++action)
      if(down[action] && !v.held[view][action])++v.presses[view][action==3?7:action];
    const InteractionDurations durations{c[view].pickup_milliseconds,c[view].dual_wield_milliseconds};
    for(unsigned action=0;action<durations.size();++action) {
      auto &active=v.active_interactions[view][action];
      if(down[4+action]) {
        if(!v.held[view][4+action])active=0;
        active=std::max(active,durations[action]);
      } else if(v.held[view][4+action]) {
        v.completed_interactions[view][action]=active;
        if(action==0)v.completed_vehicle[view]=c[view].vehicle_interaction_target;
        ++v.presses[view][4+action];active=0;
      }
    }
    // Every supplied grenade pulse is a distinct consumption, including
    // pulses on consecutive simulation ticks. Repeated wire packets carry
    // the same serial and cannot retrigger the action at the authority.
    if(c[view].grenade)++v.presses[view][3];
    if(c[view].switch_weapon)++v.presses[view][6];
    if(c[view].melee)++v.presses[view][8];
    if(c[view].switch_grenade)++v.presses[view][9];
    v.held[view]=down;
    encode_control(p,c[view],v.presses[view],v.completed_interactions[view],v.completed_vehicle[view]);
  }
  const auto ack=v.stream->ack();
  put(p,ack.latest,4);put(p,ack.mask,4);put(p,ack.flags,1);
  // 113: displayed snapshot time (tick low16, blend/255); 0/255 means none.
  if(v.view){put(p,v.view->tick_low,2);put(p,v.view->fraction,1);}
  else{put(p,0,2);put(p,netcode_view_absent_fraction,1);}
  // 113: per-view predicted motion, then the inputs before this one
  // (newest first, at most two, never below sequence 1) as changed fields.
  Impl::SentInput current{v.sequence,{}};
  for(unsigned view=0;view<c.size();++view) {
    encode_motion(p,v.motion[view]);
    current.views[view]={c[view].forward,c[view].right,c[view].yaw,c[view].pitch,control_flags(c[view]),c[view].zoom};
    v.motion[view].reset();
  }
  unsigned repeats=0;
  while(repeats<v.sent.size()&&repeats<native_max_redundant_inputs&&v.sent[repeats].sequence==v.sequence-1-repeats &&
        v.sequence>repeats+1)++repeats;
  put(p,repeats,1);
  for(unsigned n=0;n<repeats;++n)for(unsigned view=0;view<c.size();++view)
    encode_repeat(p,v.sent[n].views[view],n?v.sent[n-1].views[view]:current.views[view]);
  v.sent.push_front(current);
  while(v.sent.size()>native_max_redundant_inputs)v.sent.pop_back();
  v.latest_input=std::move(p);
  v.udp.send(v.udp.relay?v.latest_input:v.authentication.seal(v.latest_input,v.authenticated_session,false), v.host);
}
void LanClient::receive() {
  auto &v = *impl_;
  v.received_states.clear();
  v.received_origins.clear();
  v.received_inputs.clear();
  v.received_shadow_cuts.clear();
  if(v.shadow_lane&&v.cookie)v.shadow_connection(v.cookie);
  Packet p;
  sockaddr_in from{};
  std::vector<std::span<const std::byte>> reserved;
  const auto candidate=v.candidate;
  if(snapshot_candidate_live(candidate)&&candidate->fenced&&!candidate->origin.tick())try{
    if(!candidate->packet)candidate->packet=candidate->delivery->take_delivery();
    if(candidate->packet){
      if(candidate->packet->token()!=candidate->token||candidate->packet->recipient()!=v.physical_self)
        throw FormatError("Reserved candidate delivery has a different owner");
      reserved=candidate_packets(candidate->packet->bytes(),v.nonce,v.cookie,v.snapshot_sequence);
    }
  }catch(const FormatError &error){++v.rejected_packets;v.last_packet_rejection=error.what();reject_snapshot_candidate(candidate);}
  // Decode and publish one complete body. Complete-packet bodies are named by
  // their SHA-256; stream bodies by the stream's deterministic digest.
  const auto publish=[&](Impl::ShadowSnapshot saved,bool repair=false) {
    MultiplayerSnapshotOrigin origin;
    std::unique_ptr<const MultiplayerSnapshotOrigin::Data::Decoded> decoded;
    if(v.continuity||v.shadow_lane)decoded=std::make_unique<const MultiplayerSnapshotOrigin::Data::Decoded>(
        MultiplayerSnapshotOrigin::Data::Decoded{saved.state,saved.ids});
    origin.data_=std::make_shared<MultiplayerSnapshotOrigin::Data>(MultiplayerSnapshotOrigin::Data{
        v.snapshot_owner,v.continuity,v.physical_self,v.rebind_revision,saved.stamp,std::move(decoded),false,repair});
    const auto reserve_next=[](auto &rows){
      if(rows.size()!=rows.capacity())return;
      const auto maximum=rows.max_size(),capacity=rows.capacity();
      if(rows.size()==maximum)throw std::length_error("Accepted snapshot batch exceeds container limits");
      rows.reserve(capacity>maximum/2?maximum:std::max<std::size_t>(1,capacity*2));
    };
    reserve_next(v.received_states);reserve_next(v.received_origins);reserve_next(v.received_inputs);
    auto latest=saved.state;
    v.cookie=saved.stamp.cookie;v.ids=std::move(saved.ids);v.consumed_looks=saved.looks;
    v.state=std::move(latest);v.received_states.push_back(std::move(saved.state));
    v.received_origins.push_back(origin);v.received_inputs.push_back(saved.input);
    v.input_receipt=saved.input;v.state_origin=std::move(origin);
    if(saved.reserved && snapshot_candidate_live(candidate))candidate->origin=v.state_origin;
    v.connected=true;v.last=Clock::now();v.diagnostic_snapshot_at=v.last;
    v.diagnostic_snapshot_sequence=saved.stamp.sequence;v.diagnostic_snapshot_tick=saved.stamp.tick;
    v.rebound_tick.reset();
  };
  const auto decode_complete=[&](const Packet &body,std::uint64_t cookie,std::uint32_t sequence,
      const SnapshotStreamDigest *digest,std::uint32_t bytes,bool reserved_packet) {
    Reader complete{body};
    const auto count=complete.get(1);
    if(count!=v.count)throw FormatError("Invalid LAN local player count");
    std::vector<unsigned> ids;
    for (unsigned i = 0; i < count; ++i) {
      auto id = unsigned(complete.get(1));
      if (id >= multiplayer_capacity ||
          std::find(ids.begin(), ids.end(), id) != ids.end())
        throw FormatError("Invalid LAN slot assignment");
      ids.push_back(id);
    }
    std::array<std::optional<std::array<float,2>>,4> looks{};
    for(unsigned view=0;view<count;++view)looks[view]=std::array{complete.real(),complete.real()};
    // 113: consumed input sequence and per-view forced-motion sequences.
    InputReceipt receipt;
    const auto known=complete.get(1);
    if(known>1)throw FormatError("Invalid consumed input marker");
    receipt.known=known!=0;receipt.consumed=std::uint32_t(complete.get(4));
    if(!receipt.known&&receipt.consumed)throw FormatError("Unknown consumed input carried a sequence");
    for(unsigned view=0;view<count;++view) {
      const auto present=complete.get(1);const auto forced=std::uint32_t(complete.get(4));
      if(present>1||(!present&&forced))throw FormatError("Invalid forced-motion marker");
      if(present)receipt.forced[view]=forced;
    }
    auto state = decode_state(complete,ids);
    complete.end();
    for (auto id : ids)
      if (!state.players[id].connected)
        throw FormatError("Missing assigned LAN player");
    if(v.shadow_lane && v.connected && ids!=v.ids)
      throw FormatError("Native shadow snapshot changed authenticated couch ownership");
    MultiplayerSnapshotStamp stamp{v.fingerprint,v.nonce,cookie,sequence,state.tick,bytes};
    if(digest)stamp.digest=*digest;
    else if(!SHA256(reinterpret_cast<const unsigned char*>(body.data()),body.size(),
        reinterpret_cast<unsigned char*>(stamp.digest.data())))throw FormatError("Cannot hash accepted snapshot body");
    return Impl::ShadowSnapshot{std::move(state),std::move(ids),looks,receipt,stamp,reserved_packet};
  };
  const auto adopt=[&](const Packet &body,std::uint64_t cookie,std::uint32_t sequence,
      const SnapshotStreamDigest *digest,std::uint32_t bytes,bool reserved_packet) {
    auto saved=decode_complete(body,cookie,sequence,digest,bytes,reserved_packet);
    if(v.rebound_tick){
      if(saved.ids!=v.ids||!(saved.state.tick==*v.rebound_tick||newer(saved.state.tick,*v.rebound_tick)))return;
    }
    // A newer complete native snapshot can change roster/ownership between
    // world ticks. Its transport sequence already rejects stale fragments;
    // permit equal clocks without advancing the original simulation clock.
    if (v.rebound_tick || !v.connected || saved.state.tick == v.state.tick || newer(saved.state.tick, v.state.tick)) {
      publish(std::move(saved));
      if(v.shadow_lane)v.shadow_connection(v.cookie);
    }
    if(!v.snapshot_sequence || sequence==v.snapshot_sequence || newer(sequence,v.snapshot_sequence))v.snapshot_sequence=sequence;
  };
  unsigned reserved_index{},packets{};
  while(true){
    const bool reserved_packet=reserved_index<reserved.size();
    if(reserved_packet){const auto raw=reserved[reserved_index++];p.assign(raw.begin(),raw.end());from=v.host;}
    else if(packets++>=256||!v.udp.receive(p,from))break;
    try {
      if (!same(from, v.host))
        continue;
      bool authenticated=v.udp.relay!=nullptr;
      if(!v.udp.relay&&LanPacketAuth::packet(p)){
        if(!v.authentication.open(p,v.authenticated_session,true))continue;
        authenticated=true;
      }
      Reader r{p};
      auto type = r.type();
      if (r.get(8) != v.nonce)
        continue;
      if(type==admission_challenge&&!v.udp.relay&&!v.connected){
        if(p.size()!=31)continue;
        for(auto &b:v.admission)b=r.get(1);
        if(!v.admission_hello.empty())v.udp.send(admission_envelope(v.admission_hello,v.admission),v.host);
        continue;
      }
      if (type == reject && !v.connected && authenticated) {
        v.error.assign(reinterpret_cast<const char *>(p.data() + r.at),
                       p.size() - r.at);
        continue;
      }
      if(type==team_change_result) {
        if(!authenticated)continue;
        const auto cookie=r.get(8),sequence=r.get(4);const auto view=r.get(1),team=r.get(1),length=r.get(2);
        if(cookie!=v.cookie || view>=v.count || team>=8 || length>256 || p.size()-r.at!=length)continue;
        auto &pending=v.pending_teams[view];
        if(!pending || pending->sequence!=sequence || pending->cookie!=cookie || pending->team!=team)continue;
        if(v.team_results.size()<4)v.team_results.push_back({unsigned(view),std::int16_t(team),
            std::string(reinterpret_cast<const char*>(p.data()+r.at),length)});
        pending.reset();v.last=Clock::now();continue;
      }
      if(type==system_link_publication) {
        if(!authenticated)continue;const auto link_cookie=r.get(8);
        const auto revision=std::uint32_t(r.get(4));const auto index=unsigned(r.get(2)),count=unsigned(r.get(2)),total=unsigned(r.get(4));
        const auto views=unsigned(r.get(1));std::vector<unsigned> assigned;
        for(unsigned i=0;i<4;++i){const auto id=unsigned(r.get(1));if(i<views){if(id>=16 || std::ranges::find(assigned,id)!=assigned.end())throw FormatError("Invalid System Link local seat");assigned.push_back(id);}else if(id!=255)throw FormatError("Invalid unused System Link seat");}
        if(views!=v.count || (v.connected && assigned!=v.ids))throw FormatError("System Link changed native couch ownership");
        if(v.link && !newer(revision,v.link->revision)) {
          if(revision==v.link->revision)v.last=Clock::now();
          continue;
        }
        if(!total || total>link_limit || !count || count!=(total+link_chunk-1)/link_chunk || index>=count ||
            p.size()-r.at!=std::min(link_chunk,total-index*link_chunk))throw FormatError("Invalid System Link control fragment");
        if(v.link_assembly && revision!=v.link_assembling && !newer(revision,v.link_assembling))continue;
        if(!v.link_assembly || revision!=v.link_assembling) {
          v.link_assembly.emplace();v.link_assembling=revision;v.link_assembly->total=total;v.link_assembly->count=count;v.link_assembly->cookie=link_cookie;
        }
        auto& a=*v.link_assembly;
        if(a.total!=total || a.count!=count || a.cookie!=link_cookie)throw FormatError("Conflicting System Link control extent");
        const Packet bytes(p.begin()+r.at,p.end());
        if(const auto old=a.fragments.find(index);old!=a.fragments.end()) {
          if(old->second!=bytes)throw FormatError("Conflicting System Link control fragment");
          continue;
        }
        a.fragments.emplace(index,bytes);v.last=Clock::now();
        if(++a.received!=count)continue;
        Packet body;body.reserve(total);for(const auto& [i,part]:a.fragments)body.insert(body.end(),part.begin(),part.end());
        auto next=decode_link_state(body,revision);v.link_assembly.reset();
        for(unsigned i=0;i<assigned.size();++i) {
          const auto row=std::ranges::find(next.roster,assigned[i],&OnlineAdmission::slot);
          auto expected=v.profiles[i];const auto &accepted=next.profiles[assigned[i]];
          if(expected && accepted && row!=next.roster.end() && row->team>=0 && row->team<8)
            (*expected)[0x7c]=std::uint8_t(row->team);
          if(row==next.roster.end() || row->peer!=assigned.front() || accepted!=expected)
            throw FormatError("System Link admission differs from actual local profiles");
        }
        if(v.cookie && link_cookie!=v.cookie && !(v.link && next.generation==v.link->generation+1 && next.phase==SystemLinkPhase::starting))throw FormatError("System Link changed its cookie outside a new world");
        if(!v.connected && !v.link && next.phase!=SystemLinkPhase::lobby)throw FormatError("Unconnected System Link client received no lobby admission");
        if(v.link && (next.generation<v.link->generation || next.generation>v.link->generation+1))throw FormatError("System Link control skipped its world generation");
        // Identity and slot ownership are immutable across retained matches.
        if(v.link)for(const auto& row:next.roster) {
          const auto old=std::ranges::find(v.link->roster,row.slot,&OnlineAdmission::slot);
          if(old!=v.link->roster.end() && (v.link->active_players&(1u<<row.slot)) && (old->identity!=row.identity || old->peer!=row.peer || old->name!=row.name))
            throw FormatError("System Link changed a retained participant identity");
        }
        if(next.phase==SystemLinkPhase::lobby || next.phase==SystemLinkPhase::starting)
          for(unsigned i=0;i<assigned.size();++i)v.profiles[i]=next.profiles[assigned[i]];
        v.cookie=link_cookie;v.ids=std::move(assigned);v.link=std::move(next);
        if(v.link->phase!=SystemLinkPhase::reviewing)v.link_ack=revision;
        continue;
      }
      if(type==source_shadow_transport) {
        if(!authenticated || !v.shadow_lane)continue;
        const auto cookie=r.get(8);if(!cookie || (v.cookie&&v.cookie!=cookie))continue;
        v.cookie=cookie;
        v.shadow_connection(cookie);
        v.shadow_lane->receive(std::span<const std::byte>(p).subspan(r.at),stream_milliseconds());
        v.last=Clock::now();continue;
      }
      if(type==snapshot_delta) {
        if(!authenticated)continue;
        const auto cookie=r.get(8);
        if(v.cookie&&cookie!=v.cookie)continue;
        if(snapshot_candidate_live(candidate)&&candidate->fenced){v.last=Clock::now();continue;}
        bool failed{};
        auto delivered=v.stream->push(std::span<const std::byte>(p).subspan(r.at),stream_milliseconds(),failed);
        if(failed)throw FormatError("Undecodable native snapshot stream message");
        if(!delivered)continue;
        // A newer complete-packet snapshot already won; the decoded message
        // still becomes a stream baseline.
        if(v.connected&&!v.rebound_tick&&!newer(delivered->sequence,v.snapshot_sequence)) {
          v.stream->commit(delivered->sequence);continue;
        }
        try{adopt(delivered->body,cookie,delivered->sequence,&delivered->digest,delivered->view_bytes,false);}
        catch(...){v.stream->reject(delivered->sequence);throw;}
        v.stream->commit(delivered->sequence);
        continue;
      }
      if (type != snapshot || !authenticated)
        continue;
      const auto cookie = r.get(8);
      const auto sequence=std::uint32_t(r.get(4));
      const auto index=unsigned(r.get(2)), fragments=unsigned(r.get(2)), total=unsigned(r.get(4));
      if ((v.cookie && cookie!=v.cookie) || (v.connected && !v.rebound_tick&&!newer(sequence,v.snapshot_sequence)))
        continue;
      if(!total || total>snapshot_limit || !fragments ||
          fragments!=(total+snapshot_chunk-1)/snapshot_chunk || index>=fragments ||
          p.size()-r.at!=std::min(snapshot_chunk,total-index*snapshot_chunk))
        throw FormatError("Invalid native LAN snapshot fragment");
      if(snapshot_candidate_live(candidate)&&candidate->fenced&&!reserved_packet){
        // Genuine current-host traffic remains liveness evidence, while its
        // ordinary state/sequence cannot supersede the reserved future body.
        v.last=Clock::now();continue;
      }
      for(auto at=v.assemblies.begin();at!=v.assemblies.end();)
        if(Clock::now()-at->second.started>std::chrono::seconds(1) ||
            (v.connected && !v.rebound_tick && !newer(at->first,v.snapshot_sequence)))at=v.assemblies.erase(at);
        else ++at;
      auto at=v.assemblies.find(sequence);
      if(at==v.assemblies.end()) {
        const auto now=Clock::now();
        if(now-v.assembly_window>=std::chrono::seconds(1)){
          v.assembly_window=now;v.assembly_creations=0;
        }
        if(v.assembly_creations>=128)continue;
        ++v.assembly_creations;
        // A bounded set allows interleaved, reordered UDP snapshots. Eviction
        // discards an incomplete message; it never publishes partial state.
        if(v.assemblies.size()==4) {
          const auto oldest=std::min_element(v.assemblies.begin(),v.assemblies.end(),
              [](const auto &a,const auto &b){return a.second.started<b.second.started;});
          v.assemblies.erase(oldest);
        }
        Impl::Assembly created;
        created.cookie=cookie;created.total=total;created.count=fragments;
        at=v.assemblies.emplace(sequence,std::move(created)).first;
      }
      auto &assembly=at->second;
      if(assembly.cookie!=cookie || assembly.total!=total || assembly.count!=fragments) {
        v.assemblies.erase(at);
        throw FormatError("Conflicting native LAN snapshot fragments");
      }
      if(const auto found=assembly.fragments.find(index);found!=assembly.fragments.end()) {
        if(!std::equal(p.begin()+r.at,p.end(),found->second.begin(),found->second.end())) {
          v.assemblies.erase(at);
          throw FormatError("Conflicting duplicate LAN snapshot fragment");
        }
        continue;
      }
      assembly.fragments.emplace(index,Packet(p.begin()+r.at,p.end()));
      if(++assembly.received!=assembly.count)continue;
      // Allocate the declared body only after every byte has arrived. Tiny
      // tail fragments never cause a full snapshot allocation or zero-fill.
      Packet body;body.reserve(assembly.total);
      for(const auto &[part,bytes]:assembly.fragments)body.insert(body.end(),bytes.begin(),bytes.end());
      v.assemblies.erase(at);
      adopt(body,cookie,sequence,nullptr,std::uint32_t(body.size()),reserved_packet);
    } catch (const FormatError &error) {
      ++v.rejected_packets;v.last_packet_rejection=error.what();
      if(reserved_packet)reject_snapshot_candidate(candidate);
    }
  }
  v.declare_shadow_bootstrap();
  if(v.shadow_lane) {
    std::erase_if(v.shadow_payloads,[&](const auto& pending){return !v.shadow_lane->current(pending.payload);});
    while(auto payload=v.shadow_lane->completed()) {
      if(v.shadow_payloads.size()>=2)throw FormatError("Native shadow receive exceeded its two-cut bound");
      v.shadow_payloads.push_back({std::move(*payload),{}});
    }
    for(auto at=v.shadow_payloads.begin();at!=v.shadow_payloads.end();) {
      const auto& payload=at->payload;const auto& stamp=payload.snapshot;
      if(!v.shadow_lane->current(payload)) {
        ++v.rejected_packets;v.last_packet_rejection="Retired native shadow presentation generation";
        at=v.shadow_payloads.erase(at);continue;
      }
      if(stamp.fingerprint!=v.fingerprint || stamp.nonce!=v.nonce ||
          stamp.cookie!=v.cookie || !payload.archive || payload.archive->raw().empty() || !payload.snapshot_body ||
          payload.snapshot_body->size()!=stamp.bytes)throw FormatError("Native shadow payload has a foreign connection or extent");
      AuthorityTransferDigest hash{};
      if(!SHA256(reinterpret_cast<const unsigned char*>(payload.snapshot_body->data()),payload.snapshot_body->size(),
          reinterpret_cast<unsigned char*>(hash.data())) || hash!=stamp.digest)
        throw FormatError("Native shadow payload does not contain its exact normal gameplay body");
      // Decode the authentic complete encoder body as a separate historical
      // value. No current-clock/sequence filter, gameplay publish, pulse/look
      // update or candidate association is allowed on this path.
      if(!at->decoded)at->decoded=decode_complete(*payload.snapshot_body,stamp.cookie,
          stamp.sequence,nullptr,stamp.bytes,false);
      auto* saved=&*at->decoded;
      if(saved->state.tick!=stamp.tick || saved->stamp.digest!=stamp.digest)
        throw FormatError("Historical native body changed its exact encoder tick or checksum");
      if(payload.local_views!=saved->ids || payload.admissions.empty() ||
          payload.admissions.size()!=payload.roster.size())throw FormatError("Native shadow cut changed its independently admitted seats");
      if(v.link) {
        // The retained lobby's independently authenticated seat table may
        // arrive after this cut. Keep the bounded pair staged until that
        // actual table agrees; the cut cannot admit its own identities.
        bool seats_ready=true;
        for(const auto& row:payload.roster) {
          const auto admitted=std::ranges::find(v.link->roster,row.slot,&OnlineAdmission::slot);
          seats_ready&=admitted!=v.link->roster.end()&&admitted->name==row.name&&
              admitted->team==row.team&&admitted->identity==row.identity&&
              online_admission_peer(*admitted)==online_admission_peer(row)&&admitted->guest==row.guest&&
              admitted->matchmaking_level==row.matchmaking_level;
        }
        if(!seats_ready){++at;continue;}
      }
      std::uint16_t admitted{};
      for(const auto& player:payload.admissions) {
        if(player.slot>=16 || (admitted&(1u<<player.slot)) || player.player==null_datum ||
            saved->state.players[player.slot].source_player!=player.player)
          throw FormatError("Native shadow cut changed its independently admitted player allocation");
        admitted|=std::uint16_t(1u<<player.slot);
      }
      for(unsigned slot=0;slot<16;++slot)if(bool(admitted&(1u<<slot))!=
          (saved->state.players[slot].source_player!=null_datum))
        throw FormatError("Native shadow cut omitted an allocated gameplay player");
      if(v.rebound_tick && !(saved->state.tick==*v.rebound_tick||newer(saved->state.tick,*v.rebound_tick))) {
        at=v.shadow_payloads.erase(at);continue;
      }
      // Valid native admission may establish the socket/couch so the real
      // ONLINE continuity owner can bind, without inventing a gameplay body.
      if(!v.connected){v.ids=saved->ids;v.cookie=stamp.cookie;v.connected=true;v.last=Clock::now();}
      if((v.udp.relay||v.shadow_lane->requires_continuity())&&!v.continuity){++at;continue;}
      // A newer authentic encoder body can repair complete ordinary loss.
      // Its full-body SHA is not Rust's reconstructed-view digest: keep this
      // gameplay receipt explicitly ineligible for candidate/recovery proofs,
      // and never invent a stream ACK/baseline or roll current state back.
      if((!v.state_origin.sequence()||newer(stamp.sequence,*v.state_origin.sequence())) &&
          (!v.snapshot_sequence||newer(stamp.sequence,v.snapshot_sequence)) &&
          !(snapshot_candidate_live(candidate)&&candidate->fenced) &&
          (saved->state.tick==v.state.tick||newer(saved->state.tick,v.state.tick))) {
        publish(*saved,true);v.snapshot_sequence=stamp.sequence;
      }
      if(v.latest_shadow_sequence&&!newer(stamp.sequence,*v.latest_shadow_sequence)) {
        at=v.shadow_payloads.erase(at);continue;
      }
      MultiplayerSnapshotOrigin historical;
      auto decoded=std::make_unique<const MultiplayerSnapshotOrigin::Data::Decoded>(
          MultiplayerSnapshotOrigin::Data::Decoded{std::move(saved->state),std::move(saved->ids)});
      historical.data_=std::make_shared<MultiplayerSnapshotOrigin::Data>(MultiplayerSnapshotOrigin::Data{
          v.snapshot_owner,v.continuity,v.physical_self,v.rebind_revision,saved->stamp,std::move(decoded),true});
      AcceptedShadowCut accepted;accepted.data_=std::make_shared<const AcceptedShadowCut::Data>(
          v.snapshot_owner,v.rebind_revision,std::move(historical),payload);
      if(v.received_shadow_cuts.size()>=2)throw FormatError("Native historical receive exceeded its two-event bound");
      v.shadow_cuts.push_back(accepted);while(v.shadow_cuts.size()>4)v.shadow_cuts.pop_front();
      v.received_shadow_cuts.push_back(std::move(accepted));v.latest_shadow_sequence=stamp.sequence;
      at=v.shadow_payloads.erase(at);
    }
    v.service_shadow_packets();
    if(const auto* trace=std::getenv("HALO2_SHADOW_TRANSPORT_TRACE");trace&&*trace&&Clock::now()>=v.shadow_diagnostic_at) {
      const auto stats=v.shadow_lane->statistics();
      std::fprintf(stderr,"Native shadow client transport: admitted=%d ready=%d continuity=%d slots=%zu sequence=%u tick=%u bodies=%zu payloads=%zu cuts=%zu received=%llu nativeACK=%llu rejected=%llu packet_rejected=%llu error=%s packet_error=%s\n",
          int(v.connected),int(v.state_origin.tick().has_value()),int(bool(v.continuity)),v.ids.size(),v.snapshot_sequence,v.state.tick,
          v.received_shadow_cuts.size(),v.shadow_payloads.size(),v.shadow_cuts.size(),
          static_cast<unsigned long long>(stats.received),static_cast<unsigned long long>(stats.acknowledged),
          static_cast<unsigned long long>(stats.rejected),static_cast<unsigned long long>(v.rejected_packets),
          stats.error.c_str(),v.last_packet_rejection.c_str());
      v.shadow_diagnostic_at=Clock::now()+std::chrono::seconds(5);
    }
  }
  if(v.link) {
    auto ack=header(system_link_ack);put(ack,v.nonce,8);put(ack,v.cookie,8);put(ack,v.link_ack,4);
    v.udp.send(v.authentication.seal(ack,v.authenticated_session,false),v.host);
  }
  if(!reserved.empty()&&!candidate->origin.tick())reject_snapshot_candidate(candidate);
  // A world-free lobby admission is a live authenticated connection too.
  // Its publications/acknowledgements keep the room alive without supplying
  // a gameplay snapshot or restarting the original admission deadline.
  if ((v.connected || v.link || v.started) && Clock::now() - ((v.connected || v.link) ? v.last : *v.started) >
          std::chrono::seconds(10) &&
      v.error.empty())
    v.error = (v.connected || v.link) ? "LAN host disconnected" : "LAN host did not answer";
}
const SystemLinkState* LanClient::system_link_state() const {return impl_->link?&*impl_->link:nullptr;}
void LanClient::confirm_system_link_results() {
  auto& v=*impl_;
  if(!v.link || v.link->phase!=SystemLinkPhase::reviewing)throw FormatError("No native System Link result to confirm");
  online_postgame_validate(v.state,v.link->variant,v.link->roster,v.link->report);v.link_ack=v.link->revision;
}
void LanClient::service_system_link_lobby() {
  if(!impl_->link || std::ranges::any_of(impl_->pending_teams,[](const auto &request){return request.has_value();})) {
    std::array<Controls,4> neutral{};send(std::span(neutral).first(impl_->count));
  }
  receive();
}
void LanClient::resume_system_link_world() {
  auto& v=*impl_;
  if(!v.link || v.link->phase!=SystemLinkPhase::starting)throw FormatError("System Link client has no new host Start");
  disable_shadow_lane();
  for(unsigned i=0;i<v.ids.size();++i) {
    const auto row=std::ranges::find(v.link->roster,v.ids[i],&OnlineAdmission::slot);
    if(row==v.link->roster.end())throw FormatError("System Link client lost its next-world admission");
    v.selected_teams[i]=row->team;
  }
  v.fingerprint=v.link->fingerprint;v.state={};v.received_states.clear();v.received_origins.clear();v.received_inputs.clear();v.state_origin={};
  ++v.rebind_revision;v.shadow_payloads.clear();v.shadow_cuts.clear();v.received_shadow_cuts.clear();v.latest_shadow_sequence.reset();
  v.connected=false;v.started.reset();v.attempts=0;v.sequence=0;v.snapshot_sequence=0;v.assemblies.clear();
  v.stream=std::make_unique<SnapshotStreamReceiver>(delta_chunk);v.presses={};v.held={};
  v.active_interactions={};v.completed_interactions={};v.completed_vehicle={};v.latest_input.clear();v.error.clear();
}
bool LanClient::ready() const { return impl_->connected && (!impl_->shadow_lane || impl_->state_origin.tick().has_value()); }
bool LanClient::transport_ready()const {return impl_->connected;}
void LanClient::bind_shadow_lane(std::unique_ptr<SourceShadowClientLane> lane) {
  auto& v=*impl_;
  if(!lane || v.shadow_lane || v.connected)throw FormatError("Shadow lane must bind before native client admission");
  v.shadow_lane=std::move(lane);
}
void LanClient::disable_shadow_lane() {
  auto& v=*impl_;
  v.shadow_lane.reset();v.shadow_connection_bound.reset();
  v.shadow_declaration_cookie=0;
  v.shadow_payloads.clear();v.shadow_cuts.clear();v.received_shadow_cuts.clear();v.latest_shadow_sequence.reset();
}
bool LanClient::shadow_lane_enabled()const noexcept{return bool(impl_->shadow_lane);}
std::optional<AcceptedShadowCut> LanClient::shadow_cut(const MultiplayerSnapshotOrigin& origin)const {
  const auto& v=*impl_;
  for(const auto& cut:v.shadow_cuts)if(cut.origin().same(origin)&&owns_shadow_cut(cut,origin))return cut;
  return {};
}
std::span<const AcceptedShadowCut> LanClient::received_shadow_cuts()const{return impl_->received_shadow_cuts;}
bool LanClient::owns_shadow_cut(const AcceptedShadowCut& cut,const MultiplayerSnapshotOrigin& origin)const noexcept {
  const auto& v=*impl_;
  return cut.data_ && v.shadow_lane && v.connected && v.error.empty() &&
      cut.data_->connection_owner==v.snapshot_owner && cut.data_->revision==v.rebind_revision &&
      cut.data_->origin.same(origin) && origin.data_ && origin.data_->presentation_only && origin.data_->owner==v.snapshot_owner &&
      origin.data_->revision==v.rebind_revision && cut.data_->payload.snapshot.cookie==v.cookie &&
      cut.data_->payload.snapshot.nonce==v.nonce && cut.data_->payload.snapshot.fingerprint==v.fingerprint &&
      v.shadow_lane->current(cut.data_->payload);
}
bool LanClient::acknowledge_shadow_cut(const AcceptedShadowCut& cut) {
  if(!owns_shadow_cut(cut,cut.origin()))return false;
  if(!impl_->shadow_lane->acknowledge(cut.data_->payload))return false;
  cut.data_->local_acknowledged.store(true,std::memory_order_release);
  impl_->service_shadow_packets();return true;
}
bool LanClient::shadow_preparation_progress(const AcceptedShadowCut& cut)const {
  if(!owns_shadow_cut(cut,cut.origin())||acknowledged_shadow_cut(cut))return false;
  // Flush the real completed-byte ACK before the construction pulse. Delivery
  // reordering is harmless: the host refuses a pulse until byte receipt holds.
  impl_->service_shadow_packets();
  if(!impl_->shadow_lane->preparation_progress(cut.data_->payload))return false;
  impl_->service_shadow_packets();return true;
}
bool LanClient::acknowledged_shadow_cut(const AcceptedShadowCut& cut)const noexcept {
  return cut.data_&&owns_shadow_cut(cut,cut.origin())&&
      cut.data_->local_acknowledged.load(std::memory_order_acquire);
}
bool LanClient::owns_native_render_pair(const AcceptedShadowCut& cut,
    const MultiplayerSnapshotOrigin& ordinary)const noexcept {
  if(!acknowledged_shadow_cut(cut)||!ordinary.data_||ordinary.data_->presentation_only||
      !ordinary.data_->decoded)return false;
  const auto& v=*impl_;const auto& a=*cut.origin().data_;const auto& b=*ordinary.data_;
  return b.owner==v.snapshot_owner&&b.owner==a.owner&&b.revision==v.rebind_revision&&b.revision==a.revision&&
      b.context==a.context&&b.self==a.self&&b.stamp.fingerprint==v.fingerprint&&
      b.stamp.nonce==v.nonce&&b.stamp.cookie==v.cookie&&
      std::int32_t(b.stamp.sequence-a.stamp.sequence)>=0&&std::int32_t(b.stamp.tick-a.stamp.tick)>=0;
}
SourceShadowTransportStatistics LanClient::shadow_transport_statistics()const {
  return impl_->shadow_lane?impl_->shadow_lane->statistics():SourceShadowTransportStatistics{};
}
std::span<const std::byte> AcceptedShadowCut::bytes()const {
  if(!data_)return {};
  if(data_->payload.bytes)return *data_->payload.bytes;
  if(!data_->payload.archive)return {};
  std::call_once(data_->encoded_once,[&]{data_->encoded=std::make_shared<const std::vector<std::byte>>(
      data_->payload.archive->encode(source_shadow_archive_delta_limits()));});
  return *data_->encoded;
}
std::span<const std::byte> AcceptedShadowCut::raw_bytes()const noexcept {
  return data_&&data_->payload.archive?data_->payload.archive->raw():std::span<const std::byte>{};
}
std::array<std::byte,32> AcceptedShadowCut::raw_digest()const {
  if(!data_||!data_->payload.archive)throw FormatError("Missing accepted native shadow archive");
  return data_->payload.archive->digest();
}
const AuthorityArchiveImage& AcceptedShadowCut::archive_image()const {
  if(!data_||!data_->payload.archive)throw FormatError("Missing accepted native shadow archive");
  return *data_->payload.archive;
}
std::uint64_t AcceptedShadowCut::serial()const noexcept{return data_?data_->payload.serial:0;}
std::uint64_t AcceptedShadowCut::generation()const noexcept{return data_?data_->payload.generation:0;}
const std::array<std::byte,32>& AcceptedShadowCut::binding()const {
  if(!data_)throw FormatError("Missing accepted native shadow cut");return data_->payload.binding;
}
std::span<const SourcePlayerAdmission> AcceptedShadowCut::admissions()const noexcept {
  return data_?std::span<const SourcePlayerAdmission>(data_->payload.admissions):std::span<const SourcePlayerAdmission>{};
}
std::span<const OnlineAdmission> AcceptedShadowCut::roster()const noexcept {
  return data_?std::span<const OnlineAdmission>(data_->payload.roster):std::span<const OnlineAdmission>{};
}
std::span<const unsigned> AcceptedShadowCut::producer_views()const noexcept {
  return data_?std::span<const unsigned>(data_->payload.producer_views):std::span<const unsigned>{};
}
std::span<const unsigned> AcceptedShadowCut::local_views()const noexcept {
  return data_?std::span<const unsigned>(data_->payload.local_views):std::span<const unsigned>{};
}
const MultiplayerSnapshotOrigin& AcceptedShadowCut::origin()const {
  if(!data_)throw FormatError("Missing accepted native shadow origin");return data_->origin;
}
bool AcceptedShadowCut::same_generation(const AcceptedShadowCut& other)const noexcept {
  return data_&&other.data_&&data_->connection_owner==other.data_->connection_owner &&
      data_->revision==other.data_->revision && data_->payload.generation==other.data_->payload.generation &&
      data_->payload.binding==other.data_->payload.binding &&
      data_->payload.admission_digest==other.data_->payload.admission_digest;
}
bool AcceptedShadowCut::same_world(const AcceptedShadowCut& other)const noexcept {
  return data_&&other.data_&&data_->connection_owner==other.data_->connection_owner&&
      data_->revision==other.data_->revision&&data_->payload.world_identity==other.data_->payload.world_identity;
}
std::uint64_t LanClient::rejected_packet_count()const{return impl_->rejected_packets;}
std::string LanClient::last_packet_rejection()const{return impl_->last_packet_rejection;}
LanClient::SnapshotDiagnostics LanClient::snapshot_diagnostics()const{
  const auto &v=*impl_;SnapshotDiagnostics result;
  if(!v.error.empty())result.error=v.error=="LAN host disconnected"?ErrorCategory::host_timeout:
      v.error=="LAN host did not answer"?ErrorCategory::admission_timeout:ErrorCategory::host_rejection;
  result.accepted_sequence=v.diagnostic_snapshot_sequence;result.accepted_tick=v.diagnostic_snapshot_tick;
  if(v.diagnostic_snapshot_at)result.accepted_age_ms=std::uint64_t(std::max<std::int64_t>(0,
      std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now()-*v.diagnostic_snapshot_at).count()));
  result.rejected_packets=v.rejected_packets;result.buffered_bytes=snapshot_buffered_bytes();return result;
}
std::size_t LanClient::snapshot_buffered_bytes()const{
  std::size_t bytes=impl_->stream->buffered_bytes();
  for(const auto& pending:impl_->shadow_payloads) {
    const auto& value=pending.payload;
    if(value.archive)bytes+=value.archive->decoded_size();
    if(value.bytes)bytes+=value.bytes->size();
    if(value.snapshot_body)bytes+=value.snapshot_body->size();
  }
  for(const auto &[sequence,assembly]:impl_->assemblies)
    for(const auto &[index,fragment]:assembly.fragments)bytes+=fragment.capacity();
  return bytes;
}
const MultiplayerState &LanClient::state() const { return impl_->state; }
std::optional<std::array<float,2>> LanClient::consumed_look(unsigned view)const{
  return view<impl_->consumed_looks.size()?impl_->consumed_looks[view]:std::nullopt;
}
MultiplayerSnapshotOrigin LanClient::state_origin() const { return impl_->state_origin; }
std::span<const MultiplayerState> LanClient::received_states() const { return impl_->received_states; }
std::span<const MultiplayerSnapshotOrigin> LanClient::received_origins() const { return impl_->received_origins; }
std::optional<std::uint32_t> MultiplayerSnapshotOrigin::tick()const noexcept {
  return data_?std::optional<std::uint32_t>(data_->stamp.tick):std::nullopt;
}
std::optional<std::uint32_t> MultiplayerSnapshotOrigin::sequence()const noexcept {
  return data_?std::optional<std::uint32_t>(data_->stamp.sequence):std::nullopt;
}
std::uint32_t MultiplayerSnapshotOrigin::encoded_body_bytes()const noexcept {
  return data_?data_->stamp.bytes:0;
}
std::optional<AuthorityTransferContext> MultiplayerSnapshotOrigin::context()const noexcept {
  return data_?data_->context:std::nullopt;
}
bool MultiplayerSnapshotOrigin::same(const MultiplayerSnapshotOrigin &other)const noexcept {
  return data_ && data_==other.data_;
}
const MultiplayerState &MultiplayerSnapshotOrigin::accepted_state()const {
  if(!data_ || !data_->decoded)throw FormatError("Snapshot receipt has no retained decoded state");
  return data_->decoded->state;
}
std::span<const unsigned> MultiplayerSnapshotOrigin::local_slots()const noexcept {
  return data_ && data_->decoded?std::span<const unsigned>(data_->decoded->slots):std::span<const unsigned>{};
}
bool MultiplayerSnapshotOrigin::same_connection(const MultiplayerSnapshotOrigin &other)const noexcept {
  return data_ && other.data_ && data_->decoded && other.data_->decoded &&
      data_->owner==other.data_->owner && data_->context && data_->context==other.data_->context &&
      data_->self==other.data_->self && data_->revision==other.data_->revision &&
      data_->presentation_only==other.data_->presentation_only&&data_->gameplay_repair==other.data_->gameplay_repair;
}
const ValidatedAuthorityCut &MultiplayerSnapshotProof::cut()const {
  if(!data_)throw FormatError("Missing accepted snapshot proof");return data_->cut;
}
bool MultiplayerSnapshotProof::matches(const MultiplayerSnapshotOrigin &origin)const noexcept {
  return data_ && data_->origin.same(origin);
}
MultiplayerSnapshotProof LanClient::prove_snapshot(const LanHost::Continuation &cut,
    const ValidatedAuthorityCut &expected,const MultiplayerSnapshotOrigin &origin)const {
  const auto &v=*impl_;
  if(origin.data_&&(origin.data_->presentation_only||origin.data_->gameplay_repair))
    throw FormatError("Historical native or repaired gameplay receipt cannot prove candidate/recovery authority");
  if(!cut.data_ || !origin.data_ || origin.data_->presentation_only || origin.data_->gameplay_repair || origin.data_->owner!=v.snapshot_owner || !v.udp.relay || !v.connected ||
      !expected.seal.id || !expected.seal.bytes || expected.peer>=16 ||
      !(expected.context.peers&(1u<<expected.peer)) ||
      std::ranges::all_of(expected.seal.digest,[](auto b){return b==std::byte{};}) ||
      !v.continuity || *v.continuity!=expected.context || origin.data_->context!=v.continuity ||
      origin.data_->self!=v.physical_self || origin.data_->revision!=v.rebind_revision ||
      v.physical_self>=16 || !(expected.context.peers&(1u<<v.physical_self)) ||
      ntohl(v.host.sin_addr.s_addr)!=expected.context.host+1 || v.host.sin_port ||
      cut.data_->binding!=source_authority_binding(expected.context) || cut.data_->tick!=expected.seal.tick ||
      cut.data_->fingerprint!=v.fingerprint)
    throw FormatError("Snapshot receipt has a different native connection or authority cut");
  const auto peer=std::ranges::find(cut.data_->peers,v.physical_self,&LanHost::Continuation::Data::Peer::endpoint);
  if(peer==cut.data_->peers.end() || peer->nonce!=v.nonce || peer->cookie!=v.cookie || peer->ids!=v.ids ||
      !peer->last_snapshot || *peer->last_snapshot!=origin.data_->stamp ||
      peer->last_snapshot->tick!=expected.seal.tick || peer->snapshot_sequence!=peer->last_snapshot->sequence)
    throw FormatError("Snapshot receipt is not the exact body/sequence retained by this native cut");
  MultiplayerSnapshotProof result;result.data_=std::make_shared<MultiplayerSnapshotProof::Data>(
      MultiplayerSnapshotProof::Data{origin,expected});return result;
}
std::span<const unsigned> LanClient::slots() const { return impl_->ids; }
std::string LanClient::error() const { return impl_->error; }
void LanClient::bind_continuity(const AuthorityTransferContext &context,unsigned self,std::span<const OnlineAdmission> roster){
  auto &v=*impl_;
  if(!v.udp.relay||!v.connected||!v.error.empty()||v.continuity||self>=16||context.host>=16||
      context.host==self||!(context.peers&(1u<<self))||!(context.peers&(1u<<context.host))||
      ntohl(v.host.sin_addr.s_addr)!=context.host+1||v.host.sin_port||
      std::ranges::all_of(context.session,[](auto b){return b==std::byte{};}))
    throw FormatError("Client continuity requires its independently admitted native peer context");
  if(roster.size()<2||roster.size()>16||self>=roster.size()||online_admission_peer(roster[self])!=self||roster[self].guest)
    throw FormatError("Client continuity omitted its physical connection owner");
  std::vector<unsigned> slots;std::uint16_t seen{},physical{};
  for(const auto &p:roster){if(p.slot>=roster.size()||(seen&(1u<<p.slot)))throw FormatError("Client continuity has a duplicate admitted slot");
    const auto owner=online_admission_peer(p);
    if(owner>=roster.size()||online_admission_peer(roster[owner])!=owner||roster[owner].guest||roster[p.slot].slot!=p.slot||
        std::ranges::count_if(roster,[&](const auto &a){return online_admission_peer(a)==owner;})>4)
      throw FormatError("Client continuity has a different physical couch-owner table");
    seen|=std::uint16_t(1u<<p.slot);physical|=std::uint16_t(1u<<owner);if(owner==self)slots.push_back(p.slot);}
  if(slots!=v.ids||(context.peers&~physical))throw FormatError("Client continuity differs from its accepted couch slots");
  v.continuity=context;v.physical_self=self;++v.rebind_revision;
  v.state_origin={};
}
void LanClient::merge_local_input(const LanHost::Continuation &cut,const AuthorityTransferContext &previous,
    LanHost::LocalContinuation &local)const{
  static_assert(std::is_nothrow_copy_assignable_v<Controls>&&std::is_nothrow_copy_assignable_v<VehicleIntent>);
  const auto &v=*impl_;
  if(!cut.data_||!v.udp.relay||!v.connected||!v.continuity||*v.continuity!=previous||
      v.physical_self>=16||v.physical_self==previous.host||!(previous.peers&(1u<<v.physical_self))||
      ntohl(v.host.sin_addr.s_addr)!=previous.host+1||cut.data_->binding!=source_authority_binding(previous)||
      cut.data_->fingerprint!=v.fingerprint)
    throw FormatError("Promoted input has a different native connection or authority context");
  const auto &peers=cut.data_->peers;
  const auto found=std::ranges::find(peers,v.physical_self,&LanHost::Continuation::Data::Peer::endpoint);
  if(found==peers.end()||found->nonce!=v.nonce||found->cookie!=v.cookie||found->ids!=v.ids||local.slots!=v.ids||
      v.ids.empty()||v.ids.size()>4||v.count!=v.ids.size()||found->profiles.size()!=v.count||
      found->selected_teams.size()!=v.count||!std::equal(found->profiles.begin(),found->profiles.end(),v.profiles.begin())||
      !std::equal(found->selected_teams.begin(),found->selected_teams.end(),v.selected_teams.begin()))
    throw FormatError("Promoted input changed its admitted couch owner, cookies or profile requests");
  const auto &prior=*found;
  for(unsigned view=0;view<v.count;++view)for(unsigned action=0;action<v.presses[view].size();++action)
    if(local.delivered_presses[view][action]!=prior.delivered_presses[view][action]||
        !(local.received_presses[view][action]==prior.received_presses[view][action]||
          newer(local.received_presses[view][action],prior.received_presses[view][action])))
      throw FormatError("Promoted input was consumed or rolled back before native activation");
  if(v.latest_input.empty()){
    if(prior.seen||v.sequence)throw FormatError("Promoted input lost its latest owning packet");
    return;
  }
  auto request=decode_native_request(v.latest_input,protocol_version);
  const auto *input=request?std::get_if<NativeInputRequest>(&*request):nullptr;
  if(!input||input->nonce!=v.nonce||input->cookie!=v.cookie)
    throw FormatError("Promoted input packet has a different native connection");
  const auto sequence=input->sequence;const auto count=input->controls.size();
  if(sequence!=v.sequence||count!=v.count||(prior.seen&&sequence!=prior.sequence&&!newer(sequence,prior.sequence)))
    throw FormatError("Promoted input packet predates its owning client or saved host cut");
  std::array<WireControl,4> decoded{};
  for(unsigned view=0;view<count;++view)decoded[view]=native_control(input->controls[view]);
  for(unsigned view=0;view<count;++view)for(unsigned action=0;action<decoded[view].presses.size();++action){
    const auto incoming=decoded[view].presses[action],received=local.received_presses[view][action];
    if(incoming!=v.presses[view][action]||!(incoming==received||newer(incoming,received))||
        (prior.seen&&sequence==prior.sequence&&incoming!=prior.received_presses[view][action]))
      throw FormatError("Promoted input packet has stale or inconsistent delivery serials");
  }
  if(prior.seen&&sequence==prior.sequence)return;
  // Parsing and every independent ownership/serial check precede mutation.
  // Keep delivered counters and native camera state at their accepted cut.
  for(unsigned view=0;view<count;++view){
    local.controls[view]=decoded[view].control;local.received_presses[view]=decoded[view].presses;
    local.completed[view]=decoded[view].completed;local.completed_vehicle[view]=decoded[view].completed_vehicle;
  }
}
struct LanClient::PreparedRebind::Impl {
  const LanClient::Impl *owner{};
  std::shared_ptr<const int> owner_identity;
  AuthorityTransferContext previous,next;
  AuthorityCutSeal cut;
  std::uint64_t revision{},nonce{},cookie{};
  std::array<unsigned,4> slots{};unsigned count{};
  bool bound{},consumed{};
  std::optional<PeerProspectiveClientRole> prospective;
  MultiplayerSnapshotProof proof;
  std::optional<MultiplayerState> state;
  // Swap the predecessor's owning storage here. Its destruction belongs to
  // the caller after session publication, never the locked native callback.
  std::map<std::uint32_t,LanClient::Impl::Assembly> retired_assemblies;
  // Allocated at preparation; the commit swaps it in without allocating.
  std::unique_ptr<SnapshotStreamReceiver> stream=std::make_unique<SnapshotStreamReceiver>(delta_chunk);
  std::vector<MultiplayerState> retired_states;
  std::vector<MultiplayerSnapshotOrigin> retired_origins;
  MultiplayerSnapshotOrigin retired_origin;
  std::string retired_error;
  bool connection_current(const LanClient::Impl &v)const noexcept{
    return (!v.candidate||v.candidate->retired)&&!consumed&&owner==&v&&owner_identity==v.snapshot_owner&&
        v.udp.relay&&v.connected&&v.continuity&&*v.continuity==previous&&
        v.rebind_revision==revision&&v.rebind_revision<UINT64_MAX&&v.nonce==nonce&&v.cookie==cookie&&
        v.ids.size()==count&&std::equal(v.ids.begin(),v.ids.end(),slots.begin());
  }
};
LanClient::PreparedRebind::PreparedRebind():impl_(std::make_unique<Impl>()){}
LanClient::PreparedRebind::~PreparedRebind()=default;
std::unique_ptr<LanClient::PreparedRebind> LanClient::prepare_rebind_host(
    const AuthorityTransferContext &previous,const AuthorityTransferContext &next,const AuthorityCutSeal &cut)const{
  auto &v=*impl_;host_loss_contexts(previous,next);
  if(!v.udp.relay||!v.connected||!v.continuity||*v.continuity!=previous||v.physical_self==next.host||
      !(next.peers&(1u<<v.physical_self))||v.ids.empty()||v.ids.size()>4||v.rebind_revision==UINT64_MAX||!cut.id||!cut.bytes||
      std::ranges::all_of(cut.digest,[](auto b){return b==std::byte{};}))
    throw FormatError("Client host rebind has a stale context, unadmitted role or missing accepted cut");
  auto prepared=std::unique_ptr<PreparedRebind>(new PreparedRebind);auto &p=*prepared->impl_;
  p.owner=&v;p.owner_identity=v.snapshot_owner;p.previous=previous;p.next=next;p.cut=cut;p.bound=true;
  p.revision=v.rebind_revision;p.nonce=v.nonce;p.cookie=v.cookie;
  p.count=v.ids.size();std::copy(v.ids.begin(),v.ids.end(),p.slots.begin());return prepared;
}
std::unique_ptr<LanClient::PreparedRebind> LanClient::prepare_rebind_host(
    const AuthorityTransferContext &previous,const AuthorityTransferContext &next,const AuthorityCutSeal &cut,
    const MultiplayerSnapshotProof &proof)const{
  auto prepared=prepare_rebind_host(previous,next,cut);const auto &v=*impl_;
  if(!proof.data_)throw FormatError("Client replica rebind requires its exact authenticated snapshot proof");
  const auto &origin=proof.data_->origin;
  if(proof.data_->cut.context!=previous||proof.data_->cut.seal!=cut||!origin.data_||origin.data_->presentation_only||origin.data_->gameplay_repair||!origin.data_->decoded||
      origin.data_->owner!=v.snapshot_owner||origin.data_->context!=v.continuity||
      origin.data_->self!=v.physical_self||origin.data_->revision!=v.rebind_revision||
      origin.data_->stamp.fingerprint!=v.fingerprint||origin.data_->stamp.nonce!=v.nonce||
      origin.data_->stamp.cookie!=v.cookie||origin.data_->stamp.tick!=cut.tick||
      origin.data_->decoded->state.tick!=cut.tick||origin.data_->decoded->slots!=v.ids)
    throw FormatError("Client replica rebind proof has a different connection, decoded receipt or accepted native cut");
  prepared->impl_->proof=proof;prepared->impl_->state=origin.data_->decoded->state;
  return prepared;
}
std::unique_ptr<LanClient::PreparedRebind> LanClient::prepare_prospective_rebind(
    const PeerProspectiveClientRole &role,const MultiplayerSnapshotProof &proof)const{
  const auto &v=*impl_;
  if(role!=derive_peer_prospective_client_role(role.previous,role.cut,role.self)||
      role.self!=v.physical_self||!v.udp.relay||!v.connected||!v.continuity||*v.continuity!=role.previous||
      v.ids.empty()||v.ids.size()>4||v.rebind_revision==UINT64_MAX)
    throw FormatError("Prospective client rebind has a stale connection or role descriptor");
  if(!proof.data_)throw FormatError("Prospective client rebind requires its exact authenticated snapshot proof");
  const auto &origin=proof.data_->origin;
  if(proof.data_->cut.peer!=role.self||proof.data_->cut.context!=role.previous||proof.data_->cut.seal!=role.cut||
      !origin.data_||origin.data_->presentation_only||origin.data_->gameplay_repair||!origin.data_->decoded||origin.data_->owner!=v.snapshot_owner||origin.data_->context!=v.continuity||
      origin.data_->self!=v.physical_self||origin.data_->revision!=v.rebind_revision||
      origin.data_->stamp.fingerprint!=v.fingerprint||origin.data_->stamp.nonce!=v.nonce||
      origin.data_->stamp.cookie!=v.cookie||origin.data_->stamp.tick!=role.cut.tick||
      origin.data_->decoded->state.tick!=role.cut.tick||origin.data_->decoded->slots!=v.ids)
    throw FormatError("Prospective client rebind proof has a different connection, receipt or accepted cut");
  auto prepared=std::unique_ptr<PreparedRebind>(new PreparedRebind);auto &p=*prepared->impl_;
  p.owner=&v;p.owner_identity=v.snapshot_owner;p.previous=role.previous;p.cut=role.cut;p.prospective=role;
  p.revision=v.rebind_revision;p.nonce=v.nonce;p.cookie=v.cookie;
  p.count=v.ids.size();std::copy(v.ids.begin(),v.ids.end(),p.slots.begin());
  p.proof=proof;p.state=origin.data_->decoded->state;return prepared;
}
bool LanClient::prospective_rebind_ready(const PreparedRebind &prepared,const PeerProspectiveClientRole &role)const noexcept{
  try{
    const auto &v=*impl_;const auto &p=*prepared.impl_;
    return p.prospective&&*p.prospective==role&&
        role==derive_peer_prospective_client_role(role.previous,role.cut,role.self)&&role.self==v.physical_self&&
        p.previous==role.previous&&p.cut==role.cut&&p.proof.data_&&p.state&&p.connection_current(v);
  }catch(...){return false;}
}
bool LanClient::bind_prospective_rebind(PreparedRebind &prepared,const PeerProspectiveClientRole &role,
    const PeerMigrationDecision &decision)const noexcept{
  try{
    if(!prospective_rebind_ready(prepared,role))return false;
    const auto next=bind_peer_prospective_client_role(role,decision);auto &p=*prepared.impl_;
    if(p.bound)return p.next==next;
    p.next=next;p.bound=true;return true;
  }catch(...){return false;}
}
bool LanClient::can_commit_rebind_host(const PreparedRebind &prepared)const noexcept{
  const auto &v=*impl_;const auto &p=*prepared.impl_;
  return p.bound&&p.connection_current(v);
}
bool LanClient::commit_rebind_host(std::unique_ptr<PreparedRebind> &&prepared)noexcept{
  static_assert(std::is_nothrow_swappable_v<MultiplayerState>);
  if(!prepared||!can_commit_rebind_host(*prepared))return false;
  auto &v=*impl_;auto &p=*prepared->impl_;
  reject_snapshot_candidate(v.candidate);v.candidate_live.reset();
  if(p.state)std::swap(v.state,*p.state);
  v.host.sin_addr.s_addr=htonl(p.next.host+1);v.continuity=p.next;
  v.assemblies.swap(p.retired_assemblies);v.received_states.swap(p.retired_states);v.stream.swap(p.stream);
  v.received_origins.swap(p.retired_origins);std::swap(v.state_origin,p.retired_origin);
  v.rebound_tick=std::uint32_t(p.cut.tick);v.last=Clock::now();v.started.reset();v.attempts=0;v.error.swap(p.retired_error);
  v.diagnostic_snapshot_at.reset();v.diagnostic_snapshot_sequence.reset();v.diagnostic_snapshot_tick.reset();
  ++v.rebind_revision;
  v.shadow_payloads.clear();v.shadow_cuts.clear();v.received_shadow_cuts.clear();v.latest_shadow_sequence.reset();
  p.consumed=true;return true;
}
void LanClient::rebind_host(const AuthorityTransferContext &previous,const AuthorityTransferContext &next,const AuthorityCutSeal &cut){
  auto prepared=prepare_rebind_host(previous,next,cut);
  if(!commit_rebind_host(std::move(prepared)))throw FormatError("Prepared native client rebind became stale");
}
} // namespace halo2
