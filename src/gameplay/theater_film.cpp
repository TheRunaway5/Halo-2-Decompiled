#include "halo2/theater_film.hpp"
#include "runtime/continuation_wire.hpp"
#include <zlib.h>
#include <openssl/hmac.h>
#include <openssl/rand.h>
#include <SDL_filesystem.h>
#include <cstdlib>
#include <memory>
#include <mutex>
#include <algorithm>
#include <array>
#include <bit>
#include <chrono>
#include <cmath>
#include <ctime>
#include <fstream>
#include <iomanip>
#include <sstream>

namespace halo2 {
namespace {
namespace fs = std::filesystem;
using namespace std::chrono;
using continuation_wire::Reader;
using continuation_wire::Writer;
using continuation_wire::digest;

// A versioned, independently hashed description precedes a compressed command
// stream. Browsing reads only the description. Playback verifies the stream
// before decoding a single command. All integers and float bits are LE.
constexpr std::string_view magic = "H2FILM01";
constexpr unsigned envelope_size = 8 + 4 + 32;
constexpr unsigned header_limit = 40 * 1024;
constexpr unsigned recent_limit = 25;
constexpr unsigned command_size = 42;
constexpr unsigned camera_size = 4 + 1 + 1 + 6 * 4;
constexpr unsigned team_change_size = 4 + 1 + 1;
constexpr std::array buttons{
    &Controls::jump, &Controls::crouch, &Controls::fire, &Controls::reload,
    &Controls::skip_cinematic, &Controls::grenade, &Controls::pickup, &Controls::dual_wield,
    &Controls::switch_weapon, &Controls::fire_secondary, &Controls::switch_grenade,
    &Controls::accept, &Controls::cancel, &Controls::melee, &Controls::flashlight,
    &Controls::start, &Controls::back};
constexpr std::uint32_t has_target = 1u << buttons.size();
constexpr std::uint32_t revert_requested = has_target << 1;

void check(bool valid) {
  if (!valid) throw FormatError("Invalid or damaged Halo 2 Forever film");
}

bool valid_command(const Controls &c) {
  // Campaign may combine a keyboard and stick before the simulation clamps
  // movement. Vehicle intent distinguishes no producer from a neutral target.
  if (!(std::abs(c.forward) <= 2 && std::abs(c.right) <= 2 &&
        std::abs(c.yaw) <= 10000 && std::abs(c.pitch) <= 10000 &&
        std::abs(c.look_stick) <= 1 && c.zoom >= -1 && c.zoom <= 127)) return false;
  if (!c.vehicle_interaction_target) return true;
  const auto &t = *c.vehicle_interaction_target;
  return t == SourcePlayerActionTarget{} ||
      (t.action >= 4 && t.action <= 6 && t.index >= 0 && t.index < 64 && t.object != null_datum);
}

void command(Writer &w, const Controls &c, bool revert) {
  check(valid_command(c));
  for (float v : {c.forward, c.right, c.yaw, c.pitch, c.look_stick}) w.real(v);
  std::uint32_t flags = c.vehicle_interaction_target ? has_target : 0;
  if (revert) flags |= revert_requested;
  for (unsigned i = 0; i < buttons.size(); ++i) if (c.*buttons[i]) flags |= 1u << i;
  w.u(flags, 4);
  w.u(std::uint16_t(c.zoom), 2);
  w.u(c.zoom_reset_serial, 4);
  w.u(c.pickup_milliseconds, 2);
  w.u(c.dual_wield_milliseconds, 2);
  const auto target = c.vehicle_interaction_target.value_or(SourcePlayerActionTarget{});
  w.u(std::uint16_t(target.action), 2);
  w.u(std::uint16_t(target.index), 2);
  w.u(target.object, 4);
}

Controls command(Reader &r, TheaterFilm &film) {
  Controls c;
  c.forward = r.real(); c.right = r.real(); c.yaw = r.real(); c.pitch = r.real(); c.look_stick = r.real();
  const auto flags = r.u(4);
  check(flags < revert_requested * 2);
  if (flags & revert_requested) {
    check(film.campaign);
    film.reverts.push_back(film.ticks());
  }
  for (unsigned i = 0; i < buttons.size(); ++i) c.*buttons[i] = (flags & (1u << i)) != 0;
  const auto signed_word = [&] { return std::bit_cast<std::int16_t>(std::uint16_t(r.u(2))); };
  c.zoom = signed_word();
  c.zoom_reset_serial = r.u(4);
  c.pickup_milliseconds = r.u(2);
  c.dual_wield_milliseconds = r.u(2);
  const SourcePlayerActionTarget target{signed_word(), signed_word(), std::uint32_t(r.u(4))};
  if (flags & has_target) c.vehicle_interaction_target = target;
  else check(target == SourcePlayerActionTarget{});
  check(valid_command(c));
  return c;
}

constexpr unsigned snapshot_limit=32u<<20, timeline_limit=512u<<20, start_limit=128u<<20;
using Hash=std::array<std::byte,32>;

// Native continuations are private accelerators. A film copied from another
// installation always has enough commands to reconstruct its starting point.
std::optional<Hash> installation_key(bool create) {
  static std::mutex mutex;
  std::lock_guard lock(mutex);
  fs::path root;
  if(const auto *s=std::getenv("HALO2_TEST_SCRATCH");s && *s)root=s;
  else {
    std::unique_ptr<char,decltype(&SDL_free)> pref(SDL_GetPrefPath("Halo2Native","Halo2"),SDL_free);
    if(!pref)return {};
    root=pref.get();
  }
  const auto file=root/".film-key";
  std::error_code ec;
  Hash key{};
  if(create && !fs::exists(fs::symlink_status(file,ec))) {
    if(RAND_bytes(reinterpret_cast<unsigned char*>(key.data()),key.size())!=1)return {};
    const auto temporary=root/".film-key.new";
    if(!fs::create_directory(temporary,ec))return {};
    fs::permissions(temporary,fs::perms::owner_all,ec);
    if(!ec) {
      std::ofstream out(temporary/"key",std::ios::binary);
      out.write(reinterpret_cast<const char*>(key.data()),key.size());out.close();
      if(out) {
        fs::permissions(temporary/"key",fs::perms::owner_read|fs::perms::owner_write,ec);
        if(!ec)fs::create_hard_link(temporary/"key",file,ec);
      }
      fs::remove(temporary/"key",ec);
    }
    fs::remove(temporary,ec);
  }
  if(!fs::is_regular_file(fs::symlink_status(file,ec)) || fs::file_size(file,ec)!=key.size())return {};
  std::ifstream in(file,std::ios::binary);
  if(!in.read(reinterpret_cast<char*>(key.data()),key.size()))return {};
  return key;
}
Hash signature(const Hash &key,std::span<const std::byte> metadata) {
  Hash tag{};
  check(HMAC(EVP_sha256(),key.data(),key.size(),reinterpret_cast<const unsigned char*>(metadata.data()),
             metadata.size(),reinterpret_cast<unsigned char*>(tag.data()),nullptr)!=nullptr);
  return tag;
}
void validate(const TheaterFilm &film, unsigned ticks,bool network) {
  check(film.map.size() > 4 && film.map.size() <= 132 && film.map.ends_with(".map") &&
        std::string_view(film.map).substr(0, film.map.size() - 4).find_first_not_of(
            "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-") == std::string_view::npos);
  check(film.players >= 1 && film.players <= (network?16u:4u) && (!film.campaign || (film.players == 1 && !film.deferred_spawn)) &&
        film.difficulty <= 3 && film.bsp < 64 && film.start_tick < ticks && ticks <= TheaterFilm::max_ticks);
  if(network)check(!film.campaign && !film.deferred_spawn && !film.start_tick &&
      !film.end_match_tick && film.profiles.empty() && film.teams.empty() && film.initial_subject<16 &&
      film.camera_cycles.empty() && film.team_changes.empty() && film.starting_state.empty());
  else check(!film.initial_subject);
  check(!film.end_match_tick || (!film.campaign && *film.end_match_tick < ticks));
  check(film.reverts.empty() || (film.campaign && film.reverts.back() < ticks &&
        std::ranges::adjacent_find(film.reverts, std::greater_equal{}) == film.reverts.end()));
  check((film.teams.empty() || film.teams.size() == film.players) &&
        (film.profiles.empty() || film.profiles.size() == film.players) &&
        std::ranges::all_of(film.teams, [](int team) { return team >= 0 && team < 8; }));
  check(film.variant.engine <= 6 && film.variant.values.size() <= 4096 && film.variant.name.size() <= 1024 &&
        std::ranges::none_of(film.variant.name, [](unsigned char c) { return c < 32 || c == 127; }));
  check(source_game_variant_valid(source_game_variant(film.variant)));
}

void validate_cameras(const TheaterFilm &film) {
  unsigned next = film.start_tick;
  for (const auto &key : film.cameras) {
    check(key.tick >= next && key.tick <= film.ticks() && key.player < (film.snapshots.empty()?film.players:16u));
    next = key.tick + 1;
    for (float v : {key.position.x, key.position.y, key.position.z}) check(std::abs(v) <= 1'000'000.f);
    const auto d = key.forward;
    if (key.detached) check(std::abs(d.x*d.x + d.y*d.y + d.z*d.z - 1.f) <= .001f);
  }
}

void validate_team_changes(const TheaterFilm &film) {
  check(film.team_changes.size() <= TheaterFilm::max_team_changes);
  unsigned previous = 0;
  for (const auto &change : film.team_changes) {
    // The match itself checks its available-team mask on replay. Changes
    // before start_tick still affect the world reconstructed for a clip.
    check(!film.campaign && change.tick >= previous && change.tick <= film.ticks() &&
          change.player < film.players && change.team >= 0 && change.team < 8);
    previous = change.tick;
  }
}

std::vector<std::byte> encode_commands(const TheaterFilm &film) {
  validate_cameras(film);
  validate_team_changes(film);
  Writer commands{film.inputs.size() * command_size + film.cameras.size() * camera_size +
                      film.team_changes.size() * team_change_size + film.camera_cycles.size()*5, {}};
  commands.bytes.reserve(commands.limit);
  auto revert = film.reverts.begin();
  for (unsigned i = 0; i < film.inputs.size(); ++i) {
    const bool requested = revert != film.reverts.end() && *revert == i;
    command(commands, film.inputs[i], requested);
    if (requested) ++revert;
  }
  for (const auto &key : film.cameras) {
    commands.u(key.tick, 4);
    commands.u(key.player, 1);
    commands.boolean(key.detached);
    for (const auto v : {key.position, key.forward}) {
      commands.real(v.x); commands.real(v.y); commands.real(v.z);
    }
  }
  for (const auto &change : film.team_changes) {
    commands.u(change.tick, 4);
    commands.u(change.player, 1);
    commands.u(change.team, 1);
  }
  unsigned previous=0;
  for(const auto &cycle:film.camera_cycles) {
    check(!film.campaign && cycle.tick>=previous && cycle.tick<film.ticks() && cycle.player<film.players);
    previous=cycle.tick;
    commands.u(cycle.tick,4);commands.u(cycle.player,1);
  }
  check(commands.bytes.size() == commands.limit);
  uLongf size = compressBound(commands.limit);
  std::vector<std::byte> compressed(size);
  check(compress2(reinterpret_cast<Bytef *>(compressed.data()), &size,
                  reinterpret_cast<const Bytef *>(commands.bytes.data()), commands.limit, Z_BEST_SPEED) == Z_OK);
  compressed.resize(size);
  return compressed;
}

std::vector<std::byte> header(const TheaterFilm &film, std::uint64_t created, bool automatic,
                              std::span<const std::byte> compressed) {
  Writer w{header_limit - envelope_size, {}};
  w.u(created, 8);
  w.boolean(automatic);
  w.u(film.ticks(), 4);
  w.u(film.start_tick, 4);
  w.u(film.cameras.size(), 4);
  w.u(film.team_changes.size(), 2);
  w.boolean(film.end_match_tick.has_value());
  if (film.end_match_tick) w.u(*film.end_match_tick, 4);
  w.string(film.map);
  w.u(film.bsp, 1); w.u(film.players, 1); w.u(film.difficulty, 1); w.boolean(film.campaign);
  w.boolean(film.deferred_spawn);
  w.u(film.seed, 4);
  w.u(film.presentation_seed, 4);
  w.boolean(film.auxiliary_seed.has_value());
  if (film.auxiliary_seed) w.u(*film.auxiliary_seed, 4);
  w.string(film.variant.name); w.u(film.variant.engine, 1); w.u(film.variant.values.size(), 2);
  for (auto [parameter, value] : film.variant.values) { w.u(parameter, 4); w.i32(value); }
  w.boolean(film.variant.source_settings.has_value());
  if (film.variant.source_settings) w.octets(film.variant.source_settings->bytes);
  w.u(film.teams.size(), 1);
  for (auto team : film.teams) w.u(team, 1);
  w.u(film.profiles.size(), 1);
  for (const auto &profile : film.profiles) w.octets(profile);
  w.u(compressed.size(), 4);
  w.octets(digest(compressed));
  if(!film.snapshots.empty() || !film.camera_cycles.empty() || !film.starting_state.empty()) {
    w.u(film.camera_cycles.size(),4);
    w.u(film.initial_subject,1);
    w.u(film.snapshots.size(),4);
    Writer hashes{film.snapshots.size()*40,{}};
    std::uint64_t total=0;
    for(const auto &frame:film.snapshots) {
      check(!frame.body.empty() && frame.body.size()<=snapshot_limit);
      total+=8+frame.body.size();
      check(total<=timeline_limit);
      hashes.u(frame.tick,4);hashes.u(frame.body.size(),4);hashes.octets(digest(frame.body));
    }
    w.u(total,4);w.octets(digest(hashes.bytes));
    w.u(film.starting_state.size(),4);w.octets(digest(film.starting_state));
    return continuation_wire::frame("H2FILM02",w.bytes,header_limit);
  }
  return continuation_wire::frame(magic, w.bytes, header_limit);
}

struct Description {
  TheaterFilm film;
  std::uint64_t created{};
  bool automatic{};
  unsigned ticks{}, camera_count{}, team_change_count{}, compressed_size{}, frames{};
  std::array<std::byte, 32> checksum{};
};

Description read_film(const fs::path &path, bool playback) {
  check(fs::is_regular_file(fs::symlink_status(path)));
  std::ifstream file(path, std::ios::binary | std::ios::ate);
  check(file.good());
  const auto size = file.tellg();
  file.seekg(0);
  const auto read = [&](std::span<std::byte> data) {
    check(bool(file.read(reinterpret_cast<char *>(data.data()), std::streamsize(data.size()))));
  };
  std::vector<std::byte> bytes(envelope_size);
  read(bytes);
  Reader prefix{bytes};
  prefix.raw(8);
  const auto length = prefix.u(4);
  check(length <= header_limit - envelope_size);
  bytes.resize(envelope_size + length);
  read(std::span(bytes).subspan(envelope_size));
  const bool extended=std::string_view(reinterpret_cast<const char*>(bytes.data()),8)=="H2FILM02";
  Reader r{continuation_wire::unframe(bytes, extended?"H2FILM02":magic, header_limit)};
  Description info;
  auto &film = info.film;
  info.created = r.u(8);
  check(info.created < 4102444800000000ull); // UTC microseconds before 2100
  info.automatic = r.boolean();
  info.ticks = r.u(4);
  film.start_tick = r.u(4);
  info.camera_count = r.u(4);
  info.team_change_count = r.u(2);
  if (r.boolean()) film.end_match_tick = r.u(4);
  film.map = r.string();
  film.bsp = r.u(1); film.players = r.u(1); film.difficulty = r.u(1); film.campaign = r.boolean();
  film.deferred_spawn = r.boolean();
  film.seed = r.u(4);
  film.presentation_seed = r.u(4);
  if (r.boolean()) film.auxiliary_seed = r.u(4);
  film.variant.name = r.string(); film.variant.engine = r.u(1);
  const auto count = r.u(2);
  check(count <= 4096);
  for (unsigned i = 0; i < count; ++i) {
    const auto parameter = unsigned(r.u(4));
    film.variant.values.append(parameter, r.i32());
  }
  if (r.boolean()) r.octets(film.variant.source_settings.emplace().bytes);
  const auto teams = r.u(1);
  check(teams <= 4);
  for (unsigned i = 0; i < teams; ++i) film.teams.push_back(std::int8_t(r.u(1)));
  const auto profiles = r.u(1);
  check(profiles <= 4);
  for (unsigned i = 0; i < profiles; ++i) r.octets(film.profiles.emplace_back());
  info.compressed_size = r.u(4);
  r.octets(info.checksum);
  unsigned cycles=0,timeline=0,state=0;
  Hash snapshot_hash{},state_hash{};
  if(extended) {
    cycles=r.u(4);film.initial_subject=r.u(1);info.frames=r.u(4);
    timeline=r.u(4);r.octets(snapshot_hash);
    state=r.u(4);r.octets(state_hash);
    check(cycles<=TheaterFilm::max_ticks*4 && (!cycles || (!film.campaign && !info.frames)) &&
          info.frames<=info.ticks && timeline<=timeline_limit && timeline>=std::uint64_t(info.frames)*9 &&
          (bool(timeline)==bool(info.frames)) && (!info.frames || !info.team_change_count) &&
          state<=start_limit && (!state || !info.frames));
  }
  r.end();
  validate(film, info.ticks,info.frames!=0);
  check(info.camera_count <= info.ticks - film.start_tick + 1);
  check(!film.campaign || !info.team_change_count);
  const unsigned commands=info.frames?0:info.ticks*film.players;
  uLongf decoded_size = commands * command_size + info.camera_count * camera_size + cycles*5 +
                       info.team_change_count * team_change_size;
  check(info.compressed_size && info.compressed_size <= compressBound(decoded_size) &&
        size == std::streamoff(bytes.size() + info.compressed_size + timeline + state + (state?32:0)));
  if (!playback) return info;

  std::vector<std::byte> compressed(info.compressed_size);
  read(compressed);
  check(digest(compressed) == info.checksum);
  std::vector<std::byte> decoded(decoded_size);
  uLong consumed = info.compressed_size;
  check(uncompress2(reinterpret_cast<Bytef *>(decoded.data()), &decoded_size,
                    reinterpret_cast<const Bytef *>(compressed.data()), &consumed) == Z_OK &&
        consumed == info.compressed_size && decoded_size == decoded.size());
  Reader data{decoded};
  film.inputs.reserve(commands);
  for (unsigned i = 0; i < commands; ++i) film.inputs.push_back(command(data, film));
  film.cameras.reserve(info.camera_count);
  for (unsigned i = 0; i < info.camera_count; ++i) {
    auto &key = film.cameras.emplace_back();
    key.tick = data.u(4);
    key.player = data.u(1);
    key.detached = data.boolean();
    key.position = {data.real(), data.real(), data.real()};
    key.forward = {data.real(), data.real(), data.real()};
  }
  film.team_changes.reserve(info.team_change_count);
  for (unsigned i = 0; i < info.team_change_count; ++i) {
    auto &change = film.team_changes.emplace_back();
    change.tick = data.u(4);
    change.player = data.u(1);
    change.team = std::int16_t(data.u(1));
  }
  for(unsigned i=0;i<cycles;++i) {
    const unsigned tick=data.u(4),player=data.u(1);
    check(tick<info.ticks && player<film.players &&
          (film.camera_cycles.empty() || tick>=film.camera_cycles.back().tick));
    film.camera_cycles.push_back({tick,player});
  }
  data.end();
  if(info.frames) {
    Writer hashes{info.frames*40,{}};
    film.snapshots.reserve(info.frames);
    for(unsigned i=0;i<info.frames;++i) {
      std::array<std::byte,8> meta{};
      check(timeline>=8);read(meta);timeline-=8;
      Reader values{meta};
      const unsigned tick=values.u(4),n=values.u(4);
      check((i?tick>film.snapshots.back().tick:tick==0) && tick<info.ticks &&
            n && n<=snapshot_limit && n<=timeline);
      auto &frame=film.snapshots.emplace_back();
      frame.tick=tick;frame.body.resize(n);read(frame.body);timeline-=n;
      hashes.raw(meta);hashes.octets(digest(frame.body));
    }
    check(!timeline && film.ticks()==info.ticks && digest(hashes.bytes)==snapshot_hash);
  }
  if(state) {
    std::vector<std::byte> world(state);read(world);
    Hash tag{};read(tag);
    check(digest(world)==state_hash);
    if(const auto key=installation_key(false);key &&
       CRYPTO_memcmp(signature(*key,bytes).data(),tag.data(),tag.size())==0)
      film.starting_state=std::move(world);
  }
  validate_cameras(film);
  validate_team_changes(film);
  return info;
}

std::string filename(std::uint64_t created, bool automatic) {
  return (automatic ? "auto-" : "saved-") + std::to_string(created) + ".h2film";
}

TheaterEntry entry(const fs::path &path, const Description &info) {
  const auto &film = info.film;
  std::time_t time = std::time_t(info.created / 1000000);
  std::tm local{};
#ifdef _WIN32
  check(localtime_s(&local, &time) == 0);
#else
  check(localtime_r(&time, &local));
#endif
  const auto seconds = (info.ticks - film.start_tick + 29) / 30;
  std::ostringstream title, detail;
  title << std::put_time(&local, "%H:%M");
  if (film.campaign) {
    constexpr std::array levels{"Easy", "Normal", "Heroic", "Legendary"};
    detail << "Campaign\n" << levels[film.difficulty];
  } else {
    // A preset's trailing U+E008 is a menu glyph, not part of its title.
    std::string_view name = film.variant.name;
    constexpr std::string_view glyph = " \xee\x80\x88";
    if (name.ends_with(glyph)) name.remove_suffix(glyph.size());
    constexpr std::array engines{"Slayer", "Oddball", "Juggernaut", "King", "CTF", "Assault", "Territories"};
    if (name.empty() || name.size() > 13) name = engines[film.variant.engine];
    detail << (info.frames?"Network Multiplayer\n":"Local Multiplayer\n") << name
           << "  " << film.players << (film.players == 1 ? " player" : " players");
  }
  detail << '\n' << (info.automatic ? "Recent" : (film.start_tick || info.camera_count) ? "Clip" : "Saved") << "   "
         << std::setfill('0') << std::setw(2) << seconds / 60 << ':' << std::setw(2) << seconds % 60
         << '\n' << std::put_time(&local, "%b %d, %Y  %H:%M");
  TheaterEntry item{path,title.str(),detail.str(),film.map};
  item.campaign=film.campaign;item.recent=info.automatic;
  item.clip=film.start_tick || info.camera_count;
  return item;
}

struct Item {
  std::uint64_t created;
  TheaterEntry entry;
};
std::vector<Item> catalog(const fs::path &directory, bool recent_only) {
  std::vector<Item> result;
  for (bool recent : {true, false}) {
    if (!recent && recent_only) break;
    const auto root = recent ? directory / "recent" : directory;
    std::error_code ec;
    if (!fs::is_directory(fs::symlink_status(root, ec))) continue;
    for (fs::directory_iterator it(root, ec); !ec && it != fs::directory_iterator{}; it.increment(ec)) {
      const auto &path = it->path();
      if (path.extension() != ".h2film") continue;
      try {
        const auto info = read_film(path, false);
        // Rotation only owns files published by this recorder in recent/.
        if (recent && (!info.automatic || path.filename() != filename(info.created, true))) continue;
        result.push_back({info.created, entry(path, info)});
      } catch (const FormatError &) {
        // A single invalid or incompatible film must not hide the library.
      } catch (const fs::filesystem_error &) {
        // A recording may have been rotated by another game instance.
      }
    }
  }
  std::ranges::sort(result, std::greater{}, &Item::created);
  return result;
}
} // namespace

bool TheaterFilm::append(std::span<const Controls> tick) {
  if (!snapshots.empty() || !players || players > 4 || tick.size() != players || inputs.size() % players ||
      ticks() >= max_ticks || !std::ranges::all_of(tick, valid_command)) return false;
  inputs.insert(inputs.end(), tick.begin(), tick.end());
  return true;
}

fs::path save_theater_film(const fs::path &directory, const TheaterFilm &film, bool automatic) {
  const bool network=!film.snapshots.empty();
  validate(film,film.ticks(),network);
  check(!directory.empty() && film.inputs.size()==(network?0:film.ticks()*film.players) &&
        film.camera_cycles.size()<=TheaterFilm::max_ticks*4 && film.starting_state.size()<=start_limit);
  if(network) {
    check(film.snapshots.front().tick==0);
    for(unsigned i=1;i<film.snapshots.size();++i)check(film.snapshots[i-1].tick<film.snapshots[i].tick);
  }
  const auto key=film.starting_state.empty()?std::optional<Hash>{}:installation_key(true);
  if(!film.starting_state.empty() && !key) {
    auto portable=film;portable.starting_state.clear();
    return save_theater_film(directory,portable,automatic);
  }
  const auto compressed = encode_commands(film);
  const auto root = automatic ? directory / "recent" : directory;
  fs::create_directories(directory);
  check(fs::is_directory(fs::symlink_status(directory)));
  if (automatic) fs::create_directory(root);
  check(fs::is_directory(fs::symlink_status(root)));
  for (unsigned attempt = 0; attempt < 64; ++attempt) {
    const auto created = duration_cast<microseconds>(system_clock::now().time_since_epoch()).count() + attempt;
    const auto target = root / filename(created, automatic);
    const auto temporary = root / (target.filename().string() + ".tmp");
    if (!fs::create_directory(temporary)) continue;
    struct Cleanup {
      fs::path file;
      ~Cleanup() {
        std::error_code ignored;
        fs::remove(file, ignored);
        fs::remove(file.parent_path(), ignored);
      }
    } cleanup{temporary / "recording"};
    const auto metadata = header(film, created, automatic, compressed);
    std::ofstream out(cleanup.file, std::ios::binary);
    for (const auto *data : {&metadata, &compressed})
      out.write(reinterpret_cast<const char *>(data->data()), std::streamsize(data->size()));
    for(const auto &frame:film.snapshots) {
      Writer meta{8,{}};
      meta.u(frame.tick,4);meta.u(frame.body.size(),4);
      out.write(reinterpret_cast<const char*>(meta.bytes.data()),8);
      out.write(reinterpret_cast<const char*>(frame.body.data()),frame.body.size());
    }
    if(key) {
      const auto tag=signature(*key,metadata);
      out.write(reinterpret_cast<const char*>(film.starting_state.data()),film.starting_state.size());
      out.write(reinterpret_cast<const char*>(tag.data()),tag.size());
    }
    out.close();
    if (!out) throw FormatError("Could not write Theater film");
    // Publish a complete file atomically. Unlike rename(), a hard link can
    // never replace a concurrent recording even on a timestamp collision.
    std::error_code ec;
    fs::create_hard_link(cleanup.file, target, ec);
    if (ec == std::errc::file_exists) continue;
    if (ec) throw fs::filesystem_error("Could not publish Theater film", target, ec);
    if (automatic) {
      const auto recent = catalog(directory, true);
      std::size_t count = recent.size();
      for (auto it = recent.rbegin(); it != recent.rend() && count > recent_limit; ++it)
        if (it->entry.path != target && fs::remove(it->entry.path, ec)) {
          --count;
          auto info=it->entry.path;
          info+=".info";
          if(fs::is_regular_file(fs::symlink_status(info,ec)))fs::remove(info,ec);
        }
    }
    return target;
  }
  throw FormatError("Could not allocate a unique Theater film name");
}

TheaterFilm theater_clip(const TheaterFilm &source,unsigned begin,unsigned end,
                         std::vector<TheaterCameraKey> cameras,const TheaterTrim &trim) {
  check(begin>=source.start_tick && begin<end && end<=source.ticks());
  auto cut=source;
  cut.cameras=std::move(cameras);
  if(!source.snapshots.empty()) {
    if(!trim)throw FormatError("No decoder for this network film");
    trim(cut,begin,end);
    for(auto &camera:cut.cameras) {check(camera.tick>=begin);camera.tick-=begin;}
    cut.start_tick=0;
    check(cut.ticks()==end-begin);
  } else {
    if(begin!=source.start_tick)cut.starting_state.clear();
    cut.start_tick=begin;
    cut.inputs.resize(std::size_t(end)*source.players);
    std::erase_if(cut.reverts,[end](unsigned tick){return tick>=end;});
    std::erase_if(cut.team_changes,[end](const auto &e){return e.tick>end;});
    std::erase_if(cut.camera_cycles,[end](const auto &e){return e.tick>=end;});
    if(cut.end_match_tick && *cut.end_match_tick>=end)cut.end_match_tick.reset();
  }
  validate_cameras(cut);
  return cut;
}

TheaterFilm load_theater_film(const fs::path &path) {
  return read_film(path, true).film;
}

std::vector<TheaterEntry> scan_theater_films(const fs::path &directory) {
  std::vector<TheaterEntry> result;
  std::error_code ec;
  if (!directory.empty() && fs::is_directory(fs::symlink_status(directory, ec)))
    for (auto &item : catalog(directory, false)) result.push_back(std::move(item.entry));
  return result;
}
} // namespace halo2
