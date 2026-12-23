#pragma once
#include "halo2/theater.hpp"
namespace halo2 {
// Owned across menu/world replacement. The HTTP worker sees only copies of
// the transport state. It never owns the renderer or a live simulation.
class TheaterService {
public:
  explicit TheaterService(std::filesystem::path directory);
  ~TheaterService();
  TheaterSocialState update(std::shared_ptr<OnlineAccount>);
  void command(TheaterAction,const TheaterEntry &);
  void bind(TheaterPlayback &,const std::filesystem::path &);
  void finished();
private:
  struct Impl;
  std::unique_ptr<Impl> impl_;
};
}
