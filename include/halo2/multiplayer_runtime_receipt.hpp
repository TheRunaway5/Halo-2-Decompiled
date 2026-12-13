#pragma once
#include "halo2/multiplayer.hpp"
#include "halo2/multiplayer_snapshot_origin.hpp"
#include "halo2/simulation.hpp"
#include "halo2/source_device_world.hpp"
#include "halo2/effect_sound.hpp"
#include "halo2/multiplayer_pose_continuity.hpp"
#include "halo2/multiplayer_scene_continuity.hpp"
#include "halo2/multiplayer_hud_continuity.hpp"
#include "halo2/multiplayer_locomotion_continuity.hpp"
#include "halo2/sound_classes.hpp"
#include "halo2/multiplayer_event_messages_tu15.hpp"
#include <map>
#include <set>

namespace halo2 {
struct MultiplayerRuntimeFiringOwner {
    std::uint32_t weapon=null_datum,presentation=null_datum,source=null_datum;
    bool operator==(const MultiplayerRuntimeFiringOwner &)const=default;
};
// Owned values at the accepted CPU-effects boundary, before deferred frame
// audio/prop processing and rendering. The current decoded state belongs to
// the enclosing authentic receipt; previous is its actual completed-tick
// interpolation endpoint, not a caller-supplied same-tick display snapshot.
// This is one prerequisite of complete adoption, not a renderer/device/playing
// audio checkpoint or permission to advertise migration readiness.
struct MultiplayerRuntimeReceiptValues {
    MultiplayerSnapshotOrigin previous;
    std::vector<unsigned> local_slots;
    bool client_state_bound{},joined{};
    std::uint64_t world_impact_serial{},world_melee_serial{},world_detonation_serial{},
        world_unit_effect_serial{},world_voice_serial{},rumble_serial{};
    std::uint32_t client_effect_serial{},world_weapon_effect_serial{};
    NativeWeaponZoomAudioCursorTu15 weapon_zoom_audio_cursor;
    MultiplayerSoundCursorTu15 source_sound_cursor;
    std::vector<NativeWeaponZoomAudioPendingTu15> weapon_zoom_audio_pending;
    std::uint32_t objective_audio_serial{};
    std::optional<std::uint32_t> objective_audio_tick;
    MultiplayerEventMessageStateTu15 event_messages;
    bool world_effect_baseline{},client_effect_baseline{},client_prop_effect_baseline{};
    NativeDeviceEventCursor device_events{false};
    std::set<std::uint32_t> heard_prop_effects,attached_effect_objects;
    std::map<std::pair<std::uint16_t,std::uint32_t>,MultiplayerRuntimeFiringOwner> firing_instances;
    std::array<std::uint32_t,multiplayer_capacity> heard_shots{};
    std::array<std::uint32_t,multiplayer_capacity> heard_teleports{};
    std::optional<std::uint64_t> world_effect_tick;
    std::optional<std::uint32_t> muzzle_pose_tick;
    std::vector<std::array<std::uint32_t,3>> muzzle_pose_owners;
    // These requests have not reached the local audio device at this boundary.
    // In particular, elapsed time must not be advanced once per receipt when
    // a render frame consumes several received snapshots.
    std::vector<SoundEvent> sounds;
    std::vector<std::pair<std::uint32_t,std::uint32_t>> weapon_sounds;
    // Actual local peer envelopes at this receipt, before the once-per-frame
    // audio elapsed update. Preserve all target/current/remaining triples and
    // the one-shot game-over latch. Authority Simulation owns its own classes.
    SoundClassFades peer_sound_classes;
    bool peer_game_over_fade_started{};
};
struct MultiplayerRuntimeReceiptFrontier : MultiplayerRuntimeReceiptValues {
    // Captured by the actual display replica after this accepted receipt's
    // scene/device work completes. The history validates both its stable
    // Simulation owner and its exact authentic receipt before retaining it.
    Simulation::ReplicaCheckpoint replica;
    // Actual local pose/FP history, captured at this receipt rather than
    // reconstructed from two decoded states. Headless legacy fixtures may
    // omit it; a complete windowed receipt restore requires its owning token.
    MultiplayerPoseContinuity::Snapshot pose;
    // Exact scene adapters, external callback/portal/light values and material
    // graph, captured together at the actual receipt boundary. Headless legacy
    // frontiers may omit this; windowed scene restoration requires it.
    MultiplayerSceneContinuity::Snapshot scene;
    // Every fixed resident HUD registry and the actual scoreboard at this
    // boundary, including dormant owners and their preceding-render CPU
    // state. Capture never advances HUD animation or held-input clocks.
    MultiplayerHudContinuity::Snapshot hud;
    // All sixteen actual native gait slots and their salted metadata at this
    // receipt, including absent/dormant/unavailable slots. Never reconstructed
    // from the decoded roster or from two completed pose endpoints.
    MultiplayerLocomotionContinuity::Snapshot locomotion;
    // Filled by the history's fresh capture of its bound sound owner. Input
    // frontiers leave this empty; stale same-owner checkpoints are rejected.
    NativeEffectSounds::Checkpoint pending_effect_sounds;
};
}
