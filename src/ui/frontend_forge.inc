// Keep Forge's map and slot on the navigation stack. Browsing or playing a
// variant must not change the selected map or game rules in Custom Games.
void MenuState::build_forge(MenuFrame &f) const {
  const auto &parent = frame();
  const auto &row = parent.entries.at(parent.selected);
  if (f.forge(ForgePage::online_slots)) {
    const auto &playlist = matchmaking_.playlists.at(parent.selected);
    const auto choice = std::make_shared<ForgePlaylist>(ForgePlaylist{playlist.id, playlist.revision});
    if (!choice->matches(playlist))
      throw FormatError("Choose an available unranked Forge playlist in Optimatch.");
    if (choice->editing() && local_players().size() != 1)
      throw FormatError("Online Forge editing requires one local player on each computer.");
    const auto file = choice->map();
    const auto list = frontend_lobby_maps(content_.multiplayer_maps, content_.campaign_maps,
                                         frontend_lobby_new_profile_map_progress);
    const auto index = std::ranges::find_if(list.catalog_indices, [&](unsigned i) {
      return content_.multiplayer_maps[i].cache_file.empty() &&
             frontend_multiplayer_launch_file(content_.multiplayer_maps, i) == file;
    });
    if (index == list.catalog_indices.end()) throw FormatError("This Forge map is unavailable.");
    f.parameter = *index;
    f.forge_playlist = choice;
  } else f.parameter = parent.forge(ForgePage::maps) ? unsigned(row.value) : parent.parameter;
  const auto &map = content_.multiplayer_maps.at(f.parameter);
  if (f.forge(ForgePage::slots) || f.forge_playlist) {
    f.title = "FORGE - " + map.name;
    f.description = "Choose a local map variant or start with an empty slot.\nFor online Forge, use ONLINE > Optimatch.";
    if (f.forge_playlist) {
      f.title = (f.forge_playlist->editing() ? "ONLINE FORGE - " : "ONLINE PLAY - ") + map.name;
      f.description = "The host's slot sets the layout. An empty host slot uses the original map.";
      if (f.forge_playlist->editing())
        f.description += "\nJoining? Save a local copy to your slot with Forge Tools.";
      else f.description += "\nYour slot is used only if you host.";
      if (online_forge_ && online_forge_->id == f.forge_playlist->id)
        f.selected = online_forge_->slot - 1;
    }
    const auto file = frontend_multiplayer_launch_file(content_.multiplayer_maps, f.parameter);
    for (unsigned slot = 1; slot <= forge_slot_count; ++slot) {
      const bool saved = std::filesystem::exists(forge_variant_path(file, slot));
      f.entries.push_back({"Slot " + std::to_string(slot) + (saved ? "   Saved" : "   Empty"),
                           saved ? forge_saved : forge_empty, int(slot)});
    }
    return;
  }
  if (f.forge(ForgePage::sign_in)) {
    // The regular four-way sign-in screen handles profile and pad assignment.
    f.title = "FORGE - SPLIT SCREEN";
    f.entries.push_back({profile_name(), forge_play, row.value});
    return;
  }
  f.title = map.name + " - Slot " + std::to_string(row.value);
  if (row.destination == forge_empty) {
    f.description = "Build a new variant. The original map stays unchanged.";
    f.entries.push_back({"Create Variant", forge_create, row.value});
  } else {
    const auto file = frontend_multiplayer_launch_file(content_.multiplayer_maps, f.parameter);
    const auto variant = load_forge_variant(file, unsigned(row.value), false);
    f.description = std::to_string(variant.objects.size()) + " / " + std::to_string(forge_object_limit) +
        " objects\n" + std::to_string(forge_budget - forge_cost(variant)) +
        " credits left\nLocal Slayer for 1-4 players.";
    f.entries.push_back({"Edit Variant", forge_edit, row.value});
    f.entries.push_back({"Play Solo", forge_play, row.value});
    f.entries.push_back({"Split Screen", forge_split, row.value});
  }
}

void MenuState::accept_forge(const MenuEntry &entry) {
  if (frame().forge(ForgePage::online_slots)) {
    auto choice = *frame().forge_playlist;
    const auto &rows = matchmaking_.playlists;
    const auto selected = std::ranges::find_if(rows, [&](const auto &p) { return choice.matches(p); });
    if (!online_identity() || selected == rows.end()) {
      back();
      unavailable("The playlist changed. Choose a Forge playlist again.");
      return;
    }
    if (choice.editing() && local_players().size() != 1)
      throw FormatError("Online Forge editing requires one local player on each computer.");
    choice.slot = unsigned(entry.value);
    const auto index = unsigned(selected - rows.begin());
    stack_.pop_back();
    online_forge_ = std::move(choice);
    search_drive(FrontendSearchAction::Select, index);
    return;
  }
  if (entry.destination == browse_forge) {
    open(206, unsigned(ForgePage::maps));
    return;
  }
  if (frame().forge(ForgePage::maps)) {
    open(206, unsigned(ForgePage::slots));
    return;
  }
  if (frame().forge(ForgePage::slots)) {
    open(206, unsigned(ForgePage::actions));
    return;
  }
  if (entry.destination == forge_split) {
    mode_ = 1;
    open(30, unsigned(ForgePage::sign_in));
    return;
  }
  FrontendLaunch request;
  request.map = frontend_multiplayer_launch_file(content_.multiplayer_maps, frame().parameter);
  request.multiplayer = true;
  request.forge_slot = unsigned(entry.value);
  const bool creating = entry.destination == forge_create;
  request.forge_edit = creating || entry.destination == forge_edit;
  const bool saved = std::filesystem::exists(forge_variant_path(request.map, request.forge_slot));
  if (creating ? saved : !saved) {
    return_to_forge();
    unavailable("The saved variants have changed. Select a slot again.");
    return;
  }
  request.variant.name = "Slayer";
  if (request.forge_edit) request.variant.values.set(10, 0); // Untimed round.
  auto players = local_players();
  if (players.empty()) throw FormatError("Choose a local profile to start Forge.");
  if (!frame().forge(ForgePage::sign_in)) players.resize(1);
  request.local_players = unsigned(players.size());
  for (const auto &player : players) add_local_profile(request, player);
  if (multiplayer_map_validator_) multiplayer_map_validator_(request);
  launch = std::move(request);
  ++revision;
}

// Never select Forge through a Quickmatch fallback. The player must explicitly
// choose a slot, and the service must return the same unranked playlist.
bool MenuState::playlist_selectable(const OnlinePlaylist &playlist) const {
  if (!online_forge_) return playlist.eligible && !playlist.id.starts_with(ForgePlaylist::edit_prefix);
  return online_forge_->matches(playlist) && (!online_forge_->editing() || local_players().size() == 1);
}

void MenuState::bind_online_forge(FrontendLaunch &request) const {
  const auto &id = matchmaking_.playlist_id;
  if (!online_forge_ && !id.starts_with(ForgePlaylist::edit_prefix)) return;
  const auto row = std::ranges::find(matchmaking_.playlists, id, &OnlinePlaylist::id);
  if (!online_forge_ || row == matchmaking_.playlists.end() || !playlist_selectable(*row) ||
      id != matchmaking_search_.selected() || online_forge_->map() != request.map)
    throw FormatError("The selected Forge map or playlist changed. Choose a playlist again.");
  request.forge_slot = online_forge_->slot;
  request.forge_edit = online_forge_->editing();
}

void MenuState::return_to_forge() {
  if (frame().forge(ForgePage::sign_in)) stack_.pop_back();
  if (!frame().forge(ForgePage::actions))
    throw FormatError("Forge return requires a map variant selection.");
  launch.reset();
  quit = false;
  stack_.pop_back();
  const auto selected = frame().selected;
  stack_.pop_back();
  try {
    open(206, unsigned(ForgePage::slots));
    select(selected);
  } catch (const std::exception &error) {
    unavailable(error.what());
  }
}
