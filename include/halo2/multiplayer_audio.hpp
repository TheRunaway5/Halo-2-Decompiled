#pragma once
#include "halo2/source_sound_obstruction_tu15.hpp"
#include "halo2/source_sound_reverb_tu15.hpp"
#include "halo2/audio.hpp"
#include "halo2/bsp_atmosphere.hpp"
#include "halo2/fp_registration.hpp"
#include "halo2/sdl_sound_platform.hpp"
#include "halo2/source_script_sound_clock_native64_tu15.hpp"
#include "halo2/mcc_sound_variation_provider.hpp"
#include "halo2/source_loop_sound_request_tu15.hpp"
#include "halo2/source_object_audio_views_tu15.hpp"
#include "halo2/source_loop_combined_mix_tu15.hpp"
#include <cstdint>
#include <functional>
#include <optional>

namespace halo2 {
class MccSoundVariationProvider;
class MccSoundMetadataPublication;
class MccScriptSoundWorldAccess;
class NativeVistaAnnouncer;
class NativeUnitDamageAudio;
class EffectAudioAuxiliary;
// The native engine plays the Classic audio route for imported MCC sounds.
bool plays_in_classic_audio(const Cache&, std::uint32_t sound);
// Literal BSP sound palette/paths, not an initialized Xbox sound system.
struct MultiplayerAudioBsp {
  struct Palette {std::uint32_t sound=0xffffffffu,inside_sound=0xffffffffu,flags{};
    float cutoff{},inside{},portal{},outside{},fade_seconds{};};
  struct Cluster {std::int16_t palette=-1,path=-1;};
  std::vector<Palette> palette;
  std::vector<Cluster> clusters;
  std::vector<std::int16_t> leaf_clusters;
  std::vector<std::vector<std::uint16_t>> paths;
  std::vector<std::uint8_t> pair_distances;
  float distance_lower{},distance_upper{};
  bool encoded_distances{};
};
struct MultiplayerAmbientTarget {
  std::uint32_t sound=0xffffffffu;
  unsigned palette{};
  float gain{},gain_db{},fade_seconds{};
};
// 18D730 ->18AE80's authored ambient target selection. Weather-modulated
// palettes require actual weather input; callers must supply it explicitly.
std::vector<MultiplayerAmbientTarget> multiplayer_ambient_targets(
    const MultiplayerAudioBsp &,const BspAtmosphere &,Vec3 listener,
    int cluster,float weather_intensity,bool weather_enabled);

// A script impulse's sound effect (sound_impulse_start_effect): the sound
// effect collection tag datum and row TU1.5 1903A0 resolved its name to.
struct MultiplayerAudioEffect {std::uint32_t collection;std::uint32_t row;};

enum class MultiplayerAudioKind {Impulse,FirstPerson,Ambient,Footstep,Shield,DamageVoice};
struct MultiplayerAudioSubmission {
  MultiplayerAudioKind kind{};
  std::uint32_t sound=0xffffffffu,owner=0xffffffffu;
  unsigned view{},pitch_range{},permutation{};
  std::uint64_t voice{};
  std::size_t frames{}; // Selected PCM extent at pcm_sample_rate.
  std::uint32_t rng_before{},rng_after{};
  // Actual source pitch passed to the driver conversion for this packet.
  std::uint32_t source_pitch_bits{};
  // Actual caller world point, retained through selection and packet delivery.
  std::optional<Vec3> position;
  std::uint32_t pcm_sample_rate=48000;
};
using MultiplayerAudioObserver=std::function<void(const MultiplayerAudioSubmission &)>;
// A completed native loop-controller packet selection. Authored pitch and
// permutation ordinals remain distinct from native playback identities.
// The controller owns selection, transitions and subsequent packets.
struct MultiplayerLoopPacketParametersTu15 {
  float pitch_cents{},gain_db{},gain_control=1;
  // Actual combined-parent amplitudes in original four-bin order. A native
  // consumer must perform2216D0 gain publication and preserve the four routes;
  // scalar distance attenuation is not a consumer for this field.
  std::optional<std::array<std::uint32_t,4>> combined_amplitudes;
  // The source's velocity (location+0x1C) and whether 21C400 shifts this
  // voice's pitch for Doppler (request source flag 2; combined loops never).
  Vec3 velocity{};
  bool doppler{};
  // 224590 and the ordinary loop caller may carry explicit source bounds.
  std::optional<float> minimum_distance,maximum_distance;
};
struct MultiplayerLoopPacketTu15 {
  std::uint32_t sound=0xffffffffu,owner=0xffffffffu;
  unsigned view{},pitch_range{},permutation{};
  MultiplayerLoopPacketParametersTu15 parameters;
  std::optional<Vec3> position;
  std::optional<float> fade_in_seconds;
  // A controller that owns one authored sound can keep that sound's native
  // PCM rate for the lifetime of its stream, including queued permutations.
  bool single_sound{};
  // A phased controller can retain one physical sample rate when every
  // reachable packet on the track has authored PCM at that rate.
  std::uint32_t native_pcm_rate{};
};

// One pending actual-Audio/clock admission. Destruction only requests
// cancellation, including on a foreign thread; the Audio producer drains it.
// Moving transfers that request lifetime. Copies/numeric reconstructions are
// unavailable. Captured sound/selection are immutable, not a playback result.
class MultiplayerPreparedScriptImpulseTu15 {
public:
  ~MultiplayerPreparedScriptImpulseTu15();
  MultiplayerPreparedScriptImpulseTu15(MultiplayerPreparedScriptImpulseTu15&&) noexcept;
  MultiplayerPreparedScriptImpulseTu15&operator=(MultiplayerPreparedScriptImpulseTu15&&) noexcept;
  MultiplayerPreparedScriptImpulseTu15(const MultiplayerPreparedScriptImpulseTu15&)=delete;
  MultiplayerPreparedScriptImpulseTu15&operator=(const MultiplayerPreparedScriptImpulseTu15&)=delete;
  std::uint32_t sound() const;
  SourceScriptSoundClockSelectionTu15 selection() const;
private:
  struct Impl;
  std::shared_ptr<Impl> impl_;
  explicit MultiplayerPreparedScriptImpulseTu15(std::shared_ptr<Impl>);
  void request_cancel() noexcept;
  friend class MultiplayerAudio;
};

// Native playback adapter. Original authored tags, selection kernels and FP
// clock events feed a genuine SDL device. No Xbox driver, admission flag,
// object header, listener record, or successful source handle is fabricated.
class MultiplayerAudio {
  struct ContinuationSnapshot;
  struct ContinuationPrepared;
  struct PublicationHold;
public:
  using Voice = std::uint64_t;
  using Completion = std::function<void(const SdlSoundCompletion &)>;
  class VoiceReceipt {
  public:
    Voice id() const noexcept { return id_; }
    bool same(const VoiceReceipt&) const noexcept;
  private:
    std::weak_ptr<const void> owner_;
    const void* owner_pointer_{};
    std::shared_ptr<const unsigned char> record_;
    Voice id_{};
    std::uint64_t epoch_{};
    friend class MultiplayerAudio;
  };
private:
  struct CompanionCompletion {
    std::weak_ptr<void> owner;
    std::shared_ptr<void> branch;
    std::uint64_t token{};
    bool queued{};
    void (*dispatch)(const std::shared_ptr<void>&,const std::shared_ptr<void>&,
        std::uint64_t,bool,const VoiceReceipt&,const SdlSoundCompletion&){};
  };
  struct CompanionVoice { VoiceReceipt voice; CompanionCompletion completion; };
  using CompanionBinder=std::function<CompanionCompletion(
      const CompanionCompletion&,const VoiceReceipt&)>;
public:
  class Checkpoint {
  public:
    Checkpoint() = default;
    std::optional<std::size_t> voices() const noexcept;
  private:
    std::vector<CompanionVoice> companion_completions() const;
    std::shared_ptr<const ContinuationSnapshot> data_;
    friend class MultiplayerAudio;
    friend class NativeVistaAnnouncer;
  };
  class PreparationIdentity {
  public:
    PreparationIdentity() = default;
  private:
    std::weak_ptr<const void> owner_;
    const void* pointer_{};
    friend class MultiplayerAudio;
  };
  class PreparedReplacement {
  public:
    PreparedReplacement() = default;
    ~PreparedReplacement();
    PreparedReplacement(PreparedReplacement&&) noexcept;
    PreparedReplacement& operator=(PreparedReplacement&&) noexcept;
    PreparedReplacement(const PreparedReplacement&) = delete;
    std::optional<VoiceReceipt> voice(const VoiceReceipt&) const noexcept;
    std::optional<std::size_t> voices() const noexcept;
    bool published() const noexcept;
    bool for_audio(const MultiplayerAudio&) const noexcept;
    PreparationIdentity identity() const noexcept;
    bool matches(const PreparationIdentity&) const noexcept;
    // Once-only transfer of the captured external pending caller. Before
    // publication its destruction cancels this preparation; after a reserved
    // commit intent it queues a request for the published producer to drain.
    std::optional<MultiplayerPreparedScriptImpulseTu15> script(
        const MultiplayerPreparedScriptImpulseTu15&);
  private:
    bool auxiliary_agrees(const std::uint32_t*,std::uint32_t) const noexcept;
    std::shared_ptr<ContinuationPrepared> data_;
    friend class MultiplayerAudio;
    friend class NativeUnitDamageAudio;
  };
  class HeldPublication {
  public:
    // Foreign destruction terminates before touching SDL or retained storage.
    ~HeldPublication();
    HeldPublication(const HeldPublication&) = delete;
    HeldPublication(HeldPublication&&) = delete;
  private:
    explicit HeldPublication(std::unique_ptr<PublicationHold>);
    std::unique_ptr<PublicationHold> data_;
    friend class MultiplayerAudio;
  };
  // Optional game-thread auxiliary word, retained through all requests.
  // Gain/pitch variation borrows it; impulses copy the post-pitch word into
  // their own permutation stream. The caller must outlive this adapter.
  MultiplayerAudio(const Cache &,std::uint32_t native_secondary_seed,
      const SdlSoundPlatformConfiguration &,MultiplayerAudioObserver={},
      std::uint32_t *shared_variation_random=nullptr);
  // Retains the actual Cache owner. Ownership alone preserves the legacy
  // producer policy; it does not enroll playback for continuation.
  MultiplayerAudio(std::shared_ptr<const Cache>,std::uint32_t native_secondary_seed,
      const SdlSoundPlatformConfiguration &,MultiplayerAudioObserver={},
      std::uint32_t *shared_variation_random=nullptr);
  ~MultiplayerAudio();
  MultiplayerAudio(const MultiplayerAudio &)=delete;
  // Explicit creator-thread, externally quiescent enrollment, before any
  // voice or script-clock binding. Requires the retaining Cache constructor.
  // Existing owning/borrowed users keep their prior producer behavior until
  // this succeeds. Enrolled playback uses exact typed SDL receipts internally;
  // enrollment supplies no receipt/global runtime readiness.
  void enroll_continuation();
  bool continuation_enrolled() const noexcept;
  // Complete local playback, not a receipt/global adoption proof. External
  // native/Aux/companion owners must join their genuine aggregate separately.
  Checkpoint checkpoint() const;
  PreparedReplacement prepare_restore(const Checkpoint&) const;
  PreparedReplacement prepare_restore(const Checkpoint&,const EffectAudioAuxiliary&) const;
  // Actual prospective native target, minted by a real retained publication
  // scope. Keep that SAME creator-owned scope alive through the preparation
  // wait and final publication. This value retains only its weak scope binding;
  // it supplies no freeze, cut selection or full native/device readiness.
  // Authored/PCM compatibility is validated without resetting saved Audio RNG,
  // variation histories, voices or clocks. Timing/SDL holds are acquired only
  // for final publication, in native -> timing -> SDL order.
  PreparedReplacement prepare_restore(const Checkpoint&,
      const MccSoundVariationProvider::NativeBinding&) const;
  PreparedReplacement prepare_restore(const Checkpoint&,const EffectAudioAuxiliary&,
      const MccSoundVariationProvider::NativeBinding&) const;
  HeldPublication hold_publication(PreparedReplacement&);
  bool ready(const PreparedReplacement&,const HeldPublication&) const noexcept;
  // Reserve the exact local transaction before another owner swaps. Pending
  // wrapper cancellation then queues for the published branch; it cannot
  // invalidate this reserved image between aggregate commits.
  // Keep this preparation and all companion wrappers stable until every
  // aggregate swap completes. Abandoning Held cancels an unpublished intent.
  bool begin_commit(PreparedReplacement&,HeldPublication&) noexcept;
  bool commit(PreparedReplacement&,HeldPublication&) noexcept;
  // Bind converted native metadata before playback, or explicitly rebind
  // after all playback, pending admissions and completion dispatch quiesce.
  // Rebinding clears cached definitions and invalidates old script clocks;
  // callers create a fresh clock afterward. Stop Audio before World restore.
  // The raw Cache continues to own DAT/PCM. A stale provider never falls back.
  void bind_native_sound_metadata(const MccSoundVariationProvider&);
  // Joined clients own converted immutable PCM metadata without a local
  // World. This quiescent binding grants no script or native timing lease.
  void bind_native_loop_metadata(const MccSoundMetadataPublication&);
  void prepare(std::uint32_t sound);
  void first_person(unsigned view,const FirstPersonViewBinding &,
                    const FirstPersonAnimationEvent &);
  // Native stereo delivery of an actual completed source caller's raw
  // one-shot request (18CEFC ->223B20). A static voice rejection is a
  // scheduling decision. A paired producer must not replay that sound.
  std::optional<Voice> source_impulse(std::uint32_t sound,
      std::span<const std::byte,160> request,MultiplayerAudioKind,unsigned view,
      bool* priority_rejected=nullptr);
  // A spatial effect or gait event without an original caller competes
  // for the same static slots. True consumes the paired event, including
  // an intentional priority rejection.
  bool present_world_impulse(std::uint32_t sound,Vec3 position,float control,
      MultiplayerAudioKind,std::uint32_t owner);
  // Actual SDL output for one already selected loop-controller packet.
  // This creates no Xbox voice or readiness result, and schedules no future
  // loop phase. Completion/receipt ownership matches play_impulse_receipt.
  std::optional<VoiceReceipt> play_loop_packet(const MultiplayerLoopPacketTu15&,
      std::optional<std::uint64_t> presentation_frame={},Completion={});
  // Update only this packet's actual native gain/pitch. Its selected sound,
  // pitch range, PCM, permutation and completion identity remain retained.
  void loop_packet_parameters(const VoiceReceipt&,const MultiplayerLoopPacketParametersTu15&);
  bool loop_packet_accepts_input(const VoiceReceipt&) const;
  // Queue another controller-selected permutation on this actual native
  // stream. Backpressure leaves selection and both retained packets intact.
  bool queue_loop_packet(const VoiceReceipt&,unsigned permutation);
  // Continue a retained stream with another authored phase whose driver
  // controls are exactly equivalent. Phase/RNG choice stays with its caller.
  // Reject differing controls until their actual in-place parameter owner
  // is supported; never retire/recreate this voice to disguise a queue gap.
  bool queue_loop_packet_phase(const VoiceReceipt&,std::uint32_t sound,
                               unsigned pitch_range,unsigned permutation);
  void loop_packet_fade(const VoiceReceipt&,float seconds,bool fade_in,std::uint16_t curve);
  // Actual copied object-loop intent. The current ordinary-track lane rejects
  // missing transition/detail/synchronization owners instead of substituting
  // a normal packet for a different authored controller.
  void object_loop_request(const SourceLoopSoundRequestTu15&);
  // The World reads the saved object descriptor on the producer during the
  // sound frame. The location starts with the voice's last admitted bytes.
  // The refresh provider reads World state without reentering Audio.
  using AttachedSoundRefresh=std::function<bool(std::uint32_t sound,std::uint32_t owner,
      std::span<const std::byte,40> marker,std::span<std::byte,68> location)>;
  void object_loop_frame(float elapsed,const AttachedSoundRefresh& refresh={});
  // 21A250's result for a request: a one-shot (lsnd 0x02) that has played
  // its last packet and has no voice still playing is finished, and its
  // caller frees the loop.
  bool object_loop_finished(const SourceLoopSoundRequestTu15&)const;
  // The listener's two sound environments (native 18E970/129170 in the
  // World): each becomes one of the mixer's reverbs (21ECE0) with its portal
  // speaker gains (21EE80), and every 3D voice sends to them at its class
  // reverb gain (227BF0). HALO2_REFERENCE_NO_REVERB=1 keeps voices dry.
  void sound_environments(const std::array<SourceSoundListenerEnvironmentTu15,2>&);
  // set_global_sound_environment (HS 878, through 2279E0/227BF0): every 3D
  // voice's direct level, direct HF level, room send and DLS2 low-pass.
  void global_sound_environment(const SourceSoundGlobalEnvironmentTu15&);
  // 129100/221A70/221E30/129790 once per game frame, after
  // object_loop_listeners: each 3D voice's obstruction, occlusion and room
  // gain for its nearest listener, scaled by its sound class's transmission
  // multiplier (+0x50) and eased at its bend rates (+0x54/+0x58). locate
  // gives a point's structure cluster and leaf.
  // HALO2_REFERENCE_NO_OBSTRUCTION=1 leaves voices unobstructed.
  void obstruction_frame(float elapsed,const SourceSoundObstructionWorldTu15&,
      const std::function<SourceSoundObstructionPointTu15(Vec3)>& locate);
  // Retained actual platform148DB0 supplier (DesktopSession's clock/CRT
  //owner). Bind before playback; this is not a source readiness/RNG setter.
  void bind_object_loop_random_source(std::function<std::uint32_t()>);
  // Source caller control interpolates authored gain and pitch bounds.
  void impulse(std::uint32_t sound,float control=1,
      MultiplayerAudioKind=MultiplayerAudioKind::Impulse,
      std::uint32_t owner=0xffffffffu,unsigned view=0);
  // Returns the actual native voice, without narrowing to a source datum.
  // NONE requests retain their existing no-op behavior and return no handle.
  // A successful request owns its callback until its PCM is accounted.
  // update()/stop() report the final accounted packet once on their caller's thread, after
  // acknowledgement and voice destruction, never under the SDL mixer lock.
  // Completion retains the platform's actual status, including Flushed or
  // Failure; stopping an already consumed packet still reports Success.
  // Callbacks may submit a subsequent request. All retired callbacks run even
  // if one throws; update()/stop() then rethrow the first exception. Destruction
  // cancels remaining packets, rejects new requests and suppresses exceptions.
  std::optional<Voice> play_impulse(std::uint32_t sound,float control=1,
      MultiplayerAudioKind=MultiplayerAudioKind::Impulse,
      std::uint32_t owner=0xffffffffu,unsigned view=0,Completion={});
  std::optional<VoiceReceipt> play_impulse_receipt(std::uint32_t sound,float control=1,
      MultiplayerAudioKind=MultiplayerAudioKind::Impulse,
      std::uint32_t owner=0xffffffffu,unsigned view=0,Completion={});
  // Native output deadline only: selection and shared RNG still occur at
  // this call, exactly as for play_impulse. This does not evaluate a future
  // script request or create/reserve an Xbox sound handle.
  std::optional<Voice> schedule_impulse(std::uint32_t sound,
      std::uint64_t presentation_frame,float control=1,
      MultiplayerAudioKind=MultiplayerAudioKind::Impulse,
      std::uint32_t owner=0xffffffffu,unsigned view=0,Completion={},
      std::optional<MultiplayerAudioEffect> effect={});
  std::optional<VoiceReceipt> schedule_impulse_receipt(std::uint32_t sound,
      std::uint64_t presentation_frame,float control=1,
      MultiplayerAudioKind=MultiplayerAudioKind::Impulse,
      std::uint32_t owner=0xffffffffu,unsigned view=0,Completion={});
  // Additive script handoff. All producer operations use the creating thread;
  // callbacks are qualified original policy providers, not PCM clocks. The
  // stop request remains explicit: current immediate stop_voice is not an
  // implicit128E70 adapter. No-slot/NONE requests create no native voice.
  // Once a script clock is bound, ordinary Audio operations and destruction
  // also use its creating thread. Prepared destruction alone is transferable.
  std::shared_ptr<SourceScriptSoundClockNative64Tu15> make_script_sound_clock();
  // Restore qualified metadata read from the actual World clock table. This
  // needs quiescent Audio and a fresh script epoch (normally after metadata
  // rebind). No serialized source voice is imported or converted to a host ID.
  std::shared_ptr<SourceScriptSoundClockNative64Tu15> make_script_sound_clock(
      const SourceScriptSoundClockRowsTu15& qualified_restored_metadata);
  std::optional<MultiplayerPreparedScriptImpulseTu15> prepare_script_impulse(
      const std::shared_ptr<SourceScriptSoundClockNative64Tu15>&,
      std::uint32_t sound,const SourceScriptSoundClockPolicyTu15&,
      const SourceScriptSoundClockNative64Tu15::StopRequest&,
      const SoundDriverFloatingPointContext&);
  std::optional<Voice> play_prepared_script_impulse(
      MultiplayerPreparedScriptImpulseTu15&,float control=1,
      MultiplayerAudioKind=MultiplayerAudioKind::Impulse,
      std::uint32_t owner=0xffffffffu,unsigned view=0,
      std::optional<Vec3> position={},
      std::optional<std::uint64_t> presentation_frame={},Completion={},
      std::optional<MultiplayerAudioEffect> effect={},
      const std::optional<SourceAttachedSoundLocationTu15> &source_attachment={});
  // Initial FF selection uses the actual World's shared range/used/RNG
  // owners. The valid forced-selector path retains its existing bypass.
  // The capability is retained for this call. After a phase failure, quiesce
  // and restore World/Audio; do not overwrite partial World RNG publication
  // with a caller's earlier local seed. Later packets remain separate.
  std::optional<Voice> play_prepared_script_impulse(
      MultiplayerPreparedScriptImpulseTu15&,const MccScriptSoundWorldAccess&,
      float control=1,MultiplayerAudioKind=MultiplayerAudioKind::Impulse,
      std::uint32_t owner=0xffffffffu,unsigned view=0,
      std::optional<Vec3> position={},
      std::optional<std::uint64_t> presentation_frame={},Completion={},
      std::optional<MultiplayerAudioEffect> effect={},
      const std::optional<SourceAttachedSoundLocationTu15> &source_attachment={});
  void cancel_prepared_script_impulse(MultiplayerPreparedScriptImpulseTu15&);
  // Genuine128E70 playback-state request on this published script voice.
  // Uses the existing native Audio millisecond clock and300ms fade. Retired
  // receipts return false; foreign Audio owners reject before backend reads.
  bool request_script_stop(const SourceScriptSoundClockVoice64Tu15&);
  // Explicit world emitter and current local listener positions. A missing
  // listener makes a world voice silent; it never becomes a centered UI sound.
  // Uses authored class/playback distance bounds and original distance gain.
  // This handoff does not provide Xbox HRTF/DSP, portal or PVS processing.
  // Local listener positions and, when given, each one's head frame
  // (forward, up), which places that listener's 3D voices (HRTF).
  void listeners(std::span<const Vec3>,
                 std::span<const SourceObjectAudioViewTu15::Orientation> orientations = {});
  // Submitted native cameras and their actual BSP. Geometry is loaded from
  // this Audio's Cache; a position-only update unbinds these oriented inputs.
  void object_loop_listeners(std::size_t bsp,const SourceObjectAudioViewsTu15&);
  std::optional<SourceLoopCombinedListenerInputTu15> combined_loop_listener(
      std::span<const std::byte,68>,std::uint32_t maximum_distance_bits)const;
  // Refresh a live spatial voice from its owning source object's completed
  // WORLD point. This changes only spatial parameters, never PCM or selection.
  // Centered voices and retired identities cannot acquire an emitter here.
  void emitter(Voice,Vec3);
  void emitter(const VoiceReceipt&,Vec3);
  void impulse_at(std::uint32_t sound,Vec3 position,float control=1,
      MultiplayerAudioKind=MultiplayerAudioKind::Impulse,
      std::uint32_t owner=0xffffffffu);
  std::vector<Voice> interface_loop(std::uint32_t looping_sound,
      std::uint32_t owner,unsigned view);
  std::vector<VoiceReceipt> interface_loop_receipts(std::uint32_t looping_sound,
      std::uint32_t owner,unsigned view);
  void stop_voice(Voice);
  void stop_voice(const VoiceReceipt&);
  bool voice_active(Voice) const;
  bool voice_active(const VoiceReceipt&) const;
  std::optional<Voice> play_impulse_at(std::uint32_t sound,Vec3 position,float control=1,
      MultiplayerAudioKind=MultiplayerAudioKind::Impulse,std::uint32_t owner=0xffffffffu);
  std::optional<VoiceReceipt> play_impulse_at_receipt(std::uint32_t sound,Vec3 position,float control=1,
      MultiplayerAudioKind=MultiplayerAudioKind::Impulse,std::uint32_t owner=0xffffffffu);
  std::optional<Voice> schedule_impulse_at(std::uint32_t sound,Vec3 position,
      std::uint64_t presentation_frame,float control=1,
      MultiplayerAudioKind=MultiplayerAudioKind::Impulse,std::uint32_t owner=0xffffffffu,
      std::optional<MultiplayerAudioEffect> effect={});
  void ambient(std::span<const MultiplayerAmbientTarget>,float elapsed);
  void master_volume(float);
  void paused(bool);
  SdlSoundVoiceParameters voice_parameters(Voice) const;
  SdlSoundVoiceParameters voice_parameters(const VoiceReceipt&) const;
  SdlSoundPlaybackPosition playback_position(Voice) const; // Live native voice only.
  SdlSoundPlaybackPosition playback_position(const VoiceReceipt&) const;
  std::string speaker_layout(unsigned);
  void class_gains(const std::array<float,sound_class_count> &);
  void update();
  void stop();
  std::size_t voices() const;
  std::vector<float> render(std::size_t frames); // Explicit manual SDL provider.
  std::uint64_t mixed_frames() const;
  std::uint64_t presentation_frames() const;
private:
  void stop_voice_impl(Voice);
  void emitter_impl(Voice,Vec3);
  PreparedReplacement prepare_restore(const Checkpoint&,const CompanionBinder&) const;
  PreparedReplacement prepare_restore(const Checkpoint&,const CompanionBinder&,const EffectAudioAuxiliary*) const;
  PreparedReplacement prepare_restore(const Checkpoint&,const CompanionBinder&,const EffectAudioAuxiliary*,
      const MccSoundVariationProvider::NativeBinding*) const;
  std::optional<VoiceReceipt> play_companion_impulse(std::uint32_t,float,
      MultiplayerAudioKind,std::uint32_t,unsigned,CompanionCompletion);
  friend class NativeVistaAnnouncer;
  std::optional<Voice> play_prepared_script_impulse_impl(
      MultiplayerPreparedScriptImpulseTu15&,const MccScriptSoundWorldAccess*,
      float,MultiplayerAudioKind,std::uint32_t,unsigned,std::optional<Vec3>,
      std::optional<std::uint64_t>,Completion,std::optional<MultiplayerAudioEffect>,
      const std::optional<SourceAttachedSoundLocationTu15> &);
  struct State;
  std::unique_ptr<State> state_;
};
} // namespace halo2
