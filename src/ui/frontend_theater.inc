// MenuState's Theater pages share the original Map 206 list and details pane.
// Use separate destinations from the stock map action. A row's value is a
// catalog index, never a map datum, file name or network handle.
namespace {
enum class TheaterOption {
  refresh, play, view, save, rename, describe, remove, share, download, host, join, start, leave,
  playback_help, camera_help, capture_help
};
using Page = TheaterPage;
using Option = TheaterOption;
struct TheaterCategory {
  Page page;
  const char *name;
  const char *help;
};
constexpr TheaterCategory theater_categories[] = {
  {Page::all, "All Films", "Browse all local films and clips."},
  {Page::recent, "Recent Films", "Automatic recordings rotate out. Save a film to keep a permanent copy."},
  {Page::saved, "Saved Films", "Films you have saved or downloaded."},
  {Page::campaign, "Campaign", "Watch a recorded campaign mission."},
  {Page::multiplayer, "Multiplayer", "Watch a recorded multiplayer match."},
  {Page::clips, "Film Clips", "Watch a clip with its recorded camera moves."},
  {Page::screenshots, "Screenshots", "View and manage stills taken during playback."},
  {Page::shared, "File Share", "Browse shared files and recommendations from friends."},
  {Page::party, "Watch Party", "Join a party screening. To host, choose a film and select Host Watch Party."}
};
bool in_theater_category(Page page, const TheaterEntry &item) {
  if (page == Page::screenshots) return item.screenshot;
  if (item.screenshot) return false;
  switch (page) {
  case Page::all: return true;
  case Page::recent: return item.recent;
  case Page::saved: return !item.recent && !item.clip;
  case Page::campaign: return item.campaign && !item.clip;
  case Page::multiplayer: return !item.campaign && !item.clip;
  case Page::clips: return item.clip;
  default: return false;
  }
}
std::string theater_title(const FrontendContent &content, const TheaterEntry &item) {
  if (!item.name.empty()) return item.name;
  const auto *map = film_map(content, item);
  auto name = map && !map->name.empty() ? map->name : std::string(scenario_leaf(item.map));
  if (!name.empty() && !item.title.empty()) name += "  ";
  name += item.title;
  return name.empty() ? item.path.stem().string() : name;
}
}
void MenuState::build_theater(MenuFrame &f) const {
  const auto page = Page(f.context);
  const auto option = [&](std::string label, Option action) {
    f.entries.push_back({std::move(label), theater_option, int(action)});
  };
  const auto link = [&](std::string label, Page target) {
    f.entries.push_back({std::move(label), theater_page, int(target)});
  };
  if (page == Page::library) {
    f.title = "THEATER MODE";
    for (const auto &category : theater_categories) link(category.name, category.page);
    if (std::ranges::none_of(films_, [](const auto &item) { return !item.screenshot; }))
      f.description = "No saved films yet. Play a campaign mission or match to record a film.";
    if (!theater_error_.empty()) f.description = theater_error_;
    return;
  }
  for (const auto &category : theater_categories)
    if (category.page == page) f.title = category.name;
  if (page >= Page::all && page <= Page::shared) {
    const auto &items = page == Page::shared ? theater_session_.shared : films_;
    for (std::size_t i = 0; i < items.size(); ++i) {
      const auto &item = items[i];
      if (page != Page::shared && !in_theater_category(page, item)) continue;
      auto label = theater_title(content_, item);
      if (item.recommended) label = "* " + label;
      f.entries.push_back({std::move(label), theater_choose, int(i)});
    }
    if (f.entries.empty()) {
      if (page == Page::screenshots) f.description = "No screenshots. Take one while watching a film.";
      else if (page == Page::shared) f.description = "No shared files.";
      else if (page == Page::clips) f.description = "No clips. Record one while watching a film.";
      else if (page == Page::saved) f.description = "Select a recent film and choose Save Film to keep a copy.";
      else f.description = "No films in this category.";
      if (page != Page::shared && !theater_error_.empty()) f.description = theater_error_;
      option("Refresh", Option::refresh);
    }
    return;
  }
  if (page == Page::lobby || page == Page::screenshot) {
    const bool photo = page == Page::screenshot;
    f.title = photo ? "SCREENSHOT OPTIONS" : "THEATER LOBBY";
    if (photo) option("View Screenshot", Option::view);
    else {
      option("Start Film", Option::play);
      if (theater_item_ && theater_item_->recent) option("Save Film", Option::save);
      option("Host Watch Party", Option::host);
    }
    option("Rename", Option::rename);
    option("Edit Description", Option::describe);
    option("Upload to File Share", Option::share);
    if (!photo) link("Theater Controls", Page::controls);
    option("Delete", Option::remove);
  } else if (page == Page::viewer) {
    f.title = "SCREENSHOT";
    f.entries.push_back({"Back", -5, 0});
  } else if (page == Page::shared_item) {
    f.title = "FILE SHARE";
    option("Download", Option::download);
    link("Recommend to Friend", Page::recommend);
    if (theater_item_ && theater_item_->mine) option("Remove from File Share", Option::remove);
  } else if (page == Page::party) {
    f.title = "WATCH PARTY";
    if (theater_session_.watching) {
      if (theater_session_.leader) {
        option("Start Film", Option::start);
        link("Invite Friend", Page::invite);
      }
      option("Leave Screening", Option::leave);
    } else option("Join Screening", Option::join);
  } else if (page == Page::invite || page == Page::recommend) {
    f.title = page == Page::invite ? "INVITE FRIEND" : "RECOMMEND TO FRIEND";
    for (unsigned i = 0; i < theater_recipients_.size(); ++i) {
      const auto found = std::ranges::find(account_.friends, theater_recipients_[i], &OnlineFriend::id);
      if (found != account_.friends.end())
        f.entries.push_back({found->tag.empty() ? found->name : found->tag, theater_send, int(i)});
    }
    if (f.entries.empty()) {
      f.entries.push_back({"Back", -5, 0});
      f.description = "Add a friend in ONLINE first.";
    }
  } else if (page == Page::controls) {
    f.title = "THEATER CONTROLS";
    option("Playback", Option::playback_help);
    option("Camera", Option::camera_help);
    option("Clips and Screenshots", Option::capture_help);
  }
}
const TheaterEntry *MenuState::focused_film(const MenuFrame &f) const {
  if (!f.theater() || f.selected >= f.entries.size()) return nullptr;
  if (f.theater(Page::lobby) || f.theater(Page::screenshot) || f.theater(Page::viewer) || f.theater(Page::shared_item))
    return theater_item_ ? &*theater_item_ : nullptr;
  const auto &row = f.entries[f.selected];
  if (row.destination != theater_choose) return nullptr;
  const auto &items = f.theater(Page::shared) ? theater_session_.shared : films_;
  return unsigned(row.value) < items.size() ? &items[row.value] : nullptr;
}
std::string MenuState::theater_detail(const MenuFrame &f) const {
  if (!f.theater() || f.selected >= f.entries.size()) return {};
  const auto &row = f.entries[f.selected];
  if (f.theater(Page::library)) {
    if (!f.selected && !f.description.empty()) return f.description;
    for (const auto &category : theater_categories) {
      if (int(category.page) != row.value) continue;
      if (category.page >= Page::shared) return category.help;
      const auto count = std::ranges::count_if(films_, [&](const auto &item) {
        return in_theater_category(category.page, item);
      });
      return std::to_string(count) + (count == 1 ? " item\n\n" : " items\n\n") + category.help;
    }
  }
  if (f.theater(Page::controls)) {
    switch (Option(row.value)) {
    case Option::playback_help:
      return "Enter / Start   Controls\nSpace / A   Pause or play\nLeft / Right   Skip\nUp / Down   Speed\nEsc / B   Eject";
    case Option::camera_help:
      return "F1 or Start > Settings\nAdjust flight speed, look speed, panning and transitions.\n\nV / Right stick   View\nC / Y   Fly or follow\n[ ] / LB RB   Player\nWASD / Left stick   Fly\nQ E / Triggers   Altitude";
    default:
      return "R / X   Start or end clip\nF12 / Left stick   Screenshot\nF5   Save film\n\nChoose Save to keep a clip or screenshot.";
    }
  }
  if (f.theater(Page::party) || f.theater(Page::shared) || f.theater(Page::shared_item)) {
    if (!theater_session_.online)
      return theater_session_.status.empty() ? "Sign in to ONLINE from Multiplayer to use this feature."
                                            : theater_session_.status;
    if (f.theater(Page::party)) {
      auto text = theater_session_.status;
      if (!theater_session_.watching && text.empty())
        text = "Join a friend's party in ONLINE. To host, select a film and choose Host Watch Party.";
      for (const auto &viewer : theater_session_.viewers) text += "\n" + viewer;
      return text;
    }
    if (theater_session_.busy && !theater_session_.status.empty()) return theater_session_.status;
  }
  if (const auto *item = focused_film(f)) {
    std::string detail;
    if (row.destination != theater_choose) detail = theater_title(content_, *item) + "\n";
    if (item->shared) {
      if (item->recommended) detail += "Recommended\n";
      if (!item->owner.empty()) detail += "From " + item->owner + "\n";
    }
    if (!item->description.empty() && row.destination != theater_choose) detail += item->description + "\n";
    detail += item->detail;
    if (row.destination == theater_choose)
      detail += "\n" + std::to_string(f.selected + 1) + " of " + std::to_string(f.entries.size());
    if (item->shared && !theater_session_.status.empty()) detail += "\n" + theater_session_.status;
    return detail;
  }
  if (f.theater(Page::shared) && !theater_session_.status.empty()) return theater_session_.status;
  return f.description;
}
void MenuState::reload_theater() {
  films_.clear();
  theater_error_.clear();
  try {
    if (theater_scanner_) films_ = theater_scanner_();
  } catch (const std::exception &failure) {
    theater_error_ = failure.what();
  }
}
void MenuState::open_theater(bool returning) {
  // After a refresh/return, resolve the selected file again by path. Never
  // carry an index or pointer into a replaced catalog or reuse a stale hit.
  const auto list = std::find_if(stack_.rbegin(), stack_.rend(), [](const auto &f) {
    return f.theater() && Page(f.context) >= Page::all && Page(f.context) <= Page::screenshots;
  });
  const auto *selected = list != stack_.rend() ? focused_film(*list) : nullptr;
  const auto path = selected ? selected->path : std::filesystem::path{};
  const auto category = list != stack_.rend() ? Page(list->context) : Page::library;
  const auto previous = list != stack_.rend() ? list->selected : 0u;
  const auto root = std::find_if(stack_.begin(), stack_.end(), [](const auto &f) { return f.theater(Page::library); });
  const auto root_row = root != stack_.end() ? root->selected : 0u;
  const auto reopen = !returning && (frame().theater(Page::lobby) || frame().theater(Page::screenshot));
  const auto prior_option = frame().selected;
  if (returning) {
    launch.reset();
    quit = false;
    auto home = build(6, 0);
    const auto row = std::ranges::find(home.entries, browse_films, &MenuEntry::destination);
    home.selected = unsigned(row - home.entries.begin());
    stack_.clear();
    stack_.push_back(std::move(home));
  } else {
    while (!stack_.empty() && frame().theater()) stack_.pop_back();
  }
  theater_item_.reset();
  reload_theater();
  open(206, unsigned(Page::library));
  select(root_row);
  if (category != Page::library) {
    open(206, unsigned(category));
    for (unsigned i = 0; i < frame().entries.size(); ++i) {
      const auto &row = frame().entries[i];
      if (row.destination != theater_choose || films_[row.value].path != path) continue;
      select(i);
      if (reopen) {
        const auto item = row;
        accept_theater(item);
        select(std::min(prior_option, unsigned(frame().entries.size() - 1)));
      }
      return;
    }
    select(std::min(previous, unsigned(frame().entries.size() - 1)));
  }
}
bool MenuState::theater_command(TheaterAction action, const TheaterEntry &item) {
  if (!theater_action_) {
    unavailable("This Theater service is unavailable.");
    return false;
  }
  try {
    theater_action_(action, item);
    return true;
  } catch (const std::exception &failure) {
    unavailable(failure.what());
    return false;
  }
}
void MenuState::update_theater() {
  if (!theater_social_ || !frame().theater() || launch) return;
  TheaterSocialState next;
  try {
    next = theater_social_(online_account_);
  } catch (const std::exception &failure) {
    next.status = failure.what();
  }
  // Keep cursor hits stable during status/transfer progress. A changed list
  // gets a fresh instance and retains the highlighted server identifier.
  const bool party_changed = next.watching != theater_session_.watching ||
                             next.leader != theater_session_.leader;
  const bool shared_changed = next.shared != theater_session_.shared;
  auto shared = std::find_if(stack_.begin(), stack_.end(), [](const auto &f) { return f.theater(Page::shared); });
  const auto *item = shared_changed && shared != stack_.end() ? focused_film(*shared) : nullptr;
  const auto id = item ? item->id : std::string{};
  theater_session_ = std::move(next);
  if (shared_changed && shared != stack_.end()) {
    auto fresh = build(206, shared->context);
    if (!id.empty()) {
      const auto &files = theater_session_.shared;
      const auto row = std::ranges::find(files, id, &TheaterEntry::id);
      if (row != files.end()) fresh.selected = unsigned(row - files.begin());
      keep_list_selection_visible(content_, fresh);
    }
    *shared = std::move(fresh);
    ++revision;
  }
  if (party_changed) {
    for (auto &page : stack_)
      if (page.theater(Page::party)) {
        page = build(206, page.context);
        ++revision;
      }
  }
  if (theater_session_.watching && theater_session_.playing && !theater_session_.playing_path.empty()) {
    launch.emplace();
    launch->theater_film = theater_session_.playing_path;
    ++revision;
  }
}
void MenuState::accept_theater(const MenuEntry &entry) {
  if (entry.destination == -5) { back(); return; }
  if (entry.destination == theater_page) {
    const auto target = Page(entry.value);
    if (target == Page::invite || target == Page::recommend) {
      theater_recipients_.clear();
      for (const auto &person : account_.friends)
        if (person.state == "friend" && !person.id.empty()) theater_recipients_.push_back(person.id);
    }
    open(206, unsigned(target));
    if (target == Page::shared || target == Page::party) {
      update_theater();
      if (target == Page::shared && theater_session_.online && !theater_session_.busy)
        theater_command(TheaterAction::refresh, {});
    }
    return;
  }
  if (entry.destination == theater_choose) {
    const auto *selected = focused_film(frame());
    if (!selected) { unavailable("This file is no longer available."); return; }
    theater_item_ = *selected;
    const auto page = frame().theater(Page::shared) ? Page::shared_item :
                      selected->screenshot ? Page::screenshot : Page::lobby;
    open(206, unsigned(page));
    return;
  }
  if (entry.destination == theater_send) {
    if (unsigned(entry.value) >= theater_recipients_.size()) return;
    const auto invite = frame().theater(Page::invite);
    if (!invite && !theater_item_) return;
    auto item = invite ? TheaterEntry{} : *theater_item_;
    item.recipient = theater_recipients_[entry.value];
    if (theater_command(invite ? TheaterAction::invite : TheaterAction::recommend, item)) back();
    return;
  }
  const auto option = Option(entry.value);
  if (option == Option::refresh) { auxiliary(); return; }
  if (option == Option::join || option == Option::start) {
    if (theater_command(option == Option::start ? TheaterAction::start : TheaterAction::join, {}))
      update_theater();
    return;
  }
  if (option == Option::leave) { back(); return; }
  if (option == Option::save) {
    const auto *film = focused_film(frame());
    if (film && film->recent && !film->shared && theater_command(TheaterAction::save, *film)) {
      open_theater();
      open(8);
      stack_.back().title = "FILM SAVED";
      stack_.back().description = "A permanent copy is available in Saved Films.";
    }
    return;
  }
  if (!theater_item_) return;
  const auto &item = *theater_item_;
  if (option == Option::remove || option == Option::share || option == Option::host) {
    if (entry.destination != theater_confirm) {
      open(7);
      auto &dialog = stack_.back();
      const bool remove = option == Option::remove;
      const bool host = option == Option::host;
      dialog.title = remove ? "DELETE FILE?" : host ? "HOST WATCH PARTY?" : "UPLOAD FILE?";
      dialog.description = remove
        ? (item.shared ? "Remove this file from File Share?" : "Permanently delete this file?") +
            std::string("\n") + theater_title(content_, item)
        : item.screenshot ? "Upload this screenshot to File Share?"
        : (host ? "Upload this film for your party?" : "Upload this film to File Share?") +
            std::string(" Films may include player profiles and gameplay before the start of a clip.");
      dialog.entries = {{remove ? "Delete" : host ? "Host" : "Upload", theater_confirm, entry.value},
                        {"Cancel", -5, 0}};
      dialog.selected = 1;
      return;
    }
    back();
    const auto command = option == Option::remove ? TheaterAction::remove :
                         option == Option::share ? TheaterAction::share : TheaterAction::host;
    if (!theater_command(command, item)) return;
    if (option == Option::remove) {
      const bool shared = item.shared;
      back();
      if (shared) update_theater();
      else open_theater();
    } else {
      open(206, unsigned(option == Option::host ? Page::party : Page::shared));
      update_theater();
    }
    return;
  }
  switch (option) {
  case Option::play:
    if (item.path.empty() || item.shared || item.screenshot) {
      unavailable("This film is no longer available. Refresh the film list.");
      return;
    }
    launch.emplace();
    launch->theater_film = item.path;
    ++revision;
    break;
  case Option::view:
    open(206, unsigned(Page::viewer));
    break;
  case Option::rename:
  case Option::describe: {
    const bool name = option == Option::rename;
    keyboard_text = name ? item.name : item.description;
    open(167, name ? theater_name_keyboard : theater_description_keyboard);
    stack_.back().title = name ? "RENAME" : "EDIT DESCRIPTION";
    stack_.back().description = name ? "Enter a file name." : "Enter a description or leave blank to clear it.";
    break;
  }
  case Option::download:
    if (theater_command(TheaterAction::download, item)) update_theater();
    break;
  default: break;
  }
}
