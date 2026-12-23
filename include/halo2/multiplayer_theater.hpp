#pragma once
#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

namespace halo2 {
struct TheaterFilm;
struct MultiplayerState;

// Offline copy of completed host / accepted recipient snapshots. No transport
// headers, authentication keys or session continuation data enter this stream.
class MultiplayerFilmWriter {
public:
  bool append(TheaterFilm &,const MultiplayerState &,unsigned subject);
private:
  std::optional<std::uint32_t> first_;
  std::size_t bytes_{};
  std::vector<std::byte> previous_;
};

class MultiplayerFilmReader {
public:
  // Ticks without an actual snapshot leave the preceding endpoint on screen.
  std::optional<MultiplayerState> read(const TheaterFilm &,unsigned tick);
private:
  std::optional<std::size_t> index_;
  std::vector<std::byte> previous_;
};

void trim_theater_snapshots(TheaterFilm &,unsigned first,unsigned end);
}
