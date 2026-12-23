# Remaining Translated Execution Checklist (2026-11-19)

This document is the actionable `.MD` checklist for agents continuing the Halo 2 TU1.5 translated-to-native replacement effort. See [REMAINING_TRANSLATED_20261115.md](REMAINING_TRANSLATED_20261115.md) for the historical progress log across earlier waves.

## Ownership change, 2026-11-23

The user handed the remaining native replacement to the Claude performance
session (session `halo-2-decompiled-c9`): "take over and get it done". It
works from multiplayer Zanzibar, the heaviest MP map, as well as the Armory.
Other agents: before porting an owner, check this section and the progress
log below for claims.

Multiplayer census on 2026-11-23: `build-perf-4k60`, Zanzibar, 400 frames,
1280x720, `HALO2_CENSUS_NATIVE_BRIDGES=1`:

| | 1p | 4p |
|---|---|---|
| Translated instructions per frame | 96,429 | 268,435 |
| Combat-action targeting cluster (`14D200`, `1AE2B0`, `BD460`, `1AE090`) | 6,021 | 59,037 |

The combat cluster is about 22% of 4p translated work and runs per local
player per tick. The next routines are `3D7E0` (shadow frame; 5,401 per frame
in 1p and 10,083 in 4p), `30AA70`, `16B240`, `170730`, `1D30F0` and `333F0`.

Claimed by the Claude performance session, in order: the combat targeting
cluster, then `3D7E0` and `333F0`.

Progress (2026-11-23). Both owners below are proven with
`tools/validate_native_frame_misc_tu15.py --owner NAME` and bound through
`tools/native_frame_misc_replacements.py` (`BOUND`, CTest list in
`cmake/NativeTu15FrameMisc.cmake`).

| Owner | What it is | Files | Switches | Proof |
|---|---|---|---|---|
| `14D200` | Aim cluster flood: the BSP clusters an aim ray sees into through cluster portals (depth-first with a 512-entry frame stack, visit stamp 4F3CE4/4F3CE8, cone test on each portal's bounding sphere) | `src/physics/runtime/native_tu15_aim_clusters_systems.hpp`, `native_tu15_aim_clusters.hpp`, `tests/native_tu15_aim_clusters_tests.cpp` | `HALO2_REFERENCE_AIM_CLUSTERS`, `HALO2_VERIFY_AIM_CLUSTERS` | 8,000 cases (4.7M ordered stores, 800 faults), census, verify, 22/22 branches, ASan/UBSan, 40/40 mutants (`build/test-results/aim-clusters-20261123/validator.json`) |
| `BD460` | Cluster object query: the unique objects a cluster list references in the collideable and/or non-collideable partitions (query stamp 4EABCC/4EABD0) | `native_tu15_cluster_objects_systems.hpp`, `native_tu15_cluster_objects.hpp`, `tests/native_tu15_cluster_objects_tests.cpp` | `HALO2_REFERENCE_CLUSTER_OBJECTS`, `HALO2_VERIFY_CLUSTER_OBJECTS` | 8,000 cases (682 faults), census, verify, 30/30 branches, ASan/UBSan, 38/38 mutants (`validator-bd460.json`) |

| `1AE2B0` | Aim target chain: an object, its siblings and (for targets) its attached objects; candidate types, unit limit, the 14D200 sphere cone test, 1AE500/1AE7F0, self-recursive | `native_tu15_aim_targets_systems.hpp`, `native_tu15_aim_targets.hpp`, `tests/native_tu15_aim_targets_tests.cpp` | `HALO2_REFERENCE_AIM_TARGETS`, `HALO2_VERIFY_AIM_TARGETS` | 8,000 cases, 25/25 branches, 53/53 mutants |
| `1AE090` | Weapon targeting search: widest angle/farthest range, x87 FSIN/FCOS cone, 14D200, BD460, players' outermost parents, 1AE2B0 per object | `native_tu15_aim_search_systems.hpp`, `native_tu15_aim_search.hpp`, `tests/native_tu15_aim_search_tests.cpp` | `HALO2_REFERENCE_AIM_SEARCH`, `HALO2_VERIFY_AIM_SEARCH` | 8,000 cases, 30/30, 48/48 |
| `3D7E0` | Object shadow fade: x87 camera distance, 4BAE0 level, age fade, camouflage, parent recursion, unit camouflage | `src/rendering/shadows/native_tu15_shadow_fade{_systems,}.hpp`, `tests/native_tu15_shadow_fade_tests.cpp` | `HALO2_REFERENCE_SHADOW_FADE`, `HALO2_VERIFY_SHADOW_FADE` | 8,000 cases, 25/25, 60/60 |
| `16B240` | Node matrix gather (REP MOVSD with the direction flag, or 145560 with a transform) | `src/gameplay/objects/native_tu15_node_gather{_systems,}.hpp`, `tests/native_tu15_node_gather_tests.cpp` | `HALO2_REFERENCE_NODE_GATHER`, `HALO2_VERIFY_NODE_GATHER` | 8,000 cases, 8/8, 28/28 |
| `170730` | Node hierarchy transform (parent into each child's matrix, recursive) | `native_tu15_node_hierarchy{_systems,}.hpp`, `tests/native_tu15_node_hierarchy_tests.cpp` | `HALO2_REFERENCE_NODE_HIERARCHY`, `HALO2_VERIFY_NODE_HIERARCHY` | 8,000 cases, 10/10, 22/22 |
| `1D30F0` | Cluster partition removal (references and owned chain entries freed through 16E8A0) | `native_tu15_partition_removal{_systems,}.hpp`, `tests/native_tu15_partition_removal_tests.cpp` | `HALO2_REFERENCE_PARTITION_REMOVAL`, `HALO2_VERIFY_PARTITION_REMOVAL` | 8,000 cases, 10/10, 20/20 |
| `1E5250` | Keyed record iterator (four stages of two-level 1E5810 lookups, jump table) | `native_tu15_record_iterator{_systems,}.hpp`, `tests/native_tu15_record_iterator_tests.cpp` | `HALO2_REFERENCE_RECORD_ITERATOR`, `HALO2_VERIFY_RECORD_ITERATOR` | 8,000 cases, 13/13, 26/26 |
| `333F0` | Shadow caster collection (mode filter, 3D7E0, projected size, 3E9B0, 4A7B0/4AC20) | `src/rendering/shadows/native_tu15_shadow_casters{_systems,}.hpp`, `tests/native_tu15_shadow_casters_tests.cpp` | `HALO2_REFERENCE_SHADOW_CASTERS`, `HALO2_VERIFY_SHADOW_CASTERS` | 8,000 cases, 19/19, 41/41 |
| `15C4E0` | Multiplayer object cleanup (30-tick slots, item/corpse/other timeouts, BBBC0/BA570) | `src/gameplay/multiplayer/native_tu15_object_cleanup{_systems,}.hpp`, `tests/native_tu15_object_cleanup_tests.cpp` | `HALO2_REFERENCE_OBJECT_CLEANUP`, `HALO2_VERIFY_OBJECT_CLEANUP` | 8,000 cases, 30/30, 46/46 |
| `3F3E0` | Index marks (the bit table of a list's indices, count flags) | `src/rendering/effects/native_tu15_index_marks{_systems,}.hpp` | `HALO2_*_INDEX_MARKS` | 8,000 cases, full branches, all mutants |
| `BCFE0` | Object ancestry (whether one object is within another's parent chain) | `src/physics/runtime/native_tu15_object_ancestry{_systems,}.hpp` | `HALO2_*_OBJECT_ANCESTRY` | 8,000 cases, full branches, all mutants |
| `17FAF0` | Effect chain byte (the group byte of an effect chain's head, 17FB60 accept) | `src/gameplay/units/native_tu15_chain_byte{_systems,}.hpp` | `HALO2_*_CHAIN_BYTE` | 8,000 cases, full branches, all mutants |
| `180520` | Effect record walk | `src/gameplay/units/native_tu15_record_walk{_systems,}.hpp` | `HALO2_*_RECORD_WALK` | 8,000 cases, full branches, all mutants |
| `144BF0` | Basis matrix (two units: ai frame, scene device constructor) | `src/physics/runtime/native_tu15_basis_matrix{_systems,}.hpp` | `HALO2_*_BASIS_MATRIX` | both copies validated |
| `179A40` | Marked records (two units: shadow frame, lens flare) | `src/rendering/shadows/native_tu15_marked_records{_systems,}.hpp` | `HALO2_*_MARKED_RECORDS` | 9/9, 17/17, both copies |
| `1A8E50` | Filtered data array iterator (two units: live support, death cycle) | `src/physics/runtime/native_tu15_filtered_iterator{_systems,}.hpp` | `HALO2_*_FILTERED_ITERATOR` | 7/7, 16/16, both copies |
| `1902E0` | Player relation (local players' units in an object's hierarchy; two units) | `src/physics/runtime/native_tu15_player_relation{_systems,}.hpp` | `HALO2_*_PLAYER_RELATION` | 10/10, 21/21, both copies |
| `B1720` | Unit vector check (x87 tolerance; two units) | `src/physics/runtime/native_tu15_unit_vector_check{_systems,}.hpp` | `HALO2_*_UNIT_VECTOR_CHECK` | 8/8, 18/18, both copies |
| `17FB60` | Effect record fade (expiry with the counted chain, fade byte through 32CC0C) | `src/gameplay/units/native_tu15_record_fade{_systems,}.hpp` | `HALO2_*_RECORD_FADE` | 14/14, 26/26 |
| `1D2F10` | Cluster partition insert (14D080 set / 14D0E0 sphere / single cluster; REP MOVS payload) | `src/physics/runtime/native_tu15_partition_insert{_systems,}.hpp` | `HALO2_*_PARTITION_INSERT` | 19/19, 34/34 (a set DF is refused) |
| `17BEB0` | Effect event parts (environment/mode rules, element slots, 17BD40/17BB10) | `src/gameplay/units/native_tu15_effect_parts{_systems,}.hpp` | `HALO2_*_EFFECT_PARTS` | 25/25, 39/39 |
| `165860` | Player mark counters (per local player, 1A8E50 walk, 53780 gate) | `src/gameplay/multiplayer/native_tu15_player_marks{_systems,}.hpp` | `HALO2_*_PLAYER_MARKS` | 19/19, 34/34 |

| `157FE0` | Player directors (per local player request/state, mode jump table through `canonical_branch`, callbacks, timer, 171FF0) | `src/gameplay/vehicles/native_tu15_player_directors{_systems,}.hpp` | `HALO2_*_PLAYER_DIRECTORS` | 20/20, 36/36 (a set DF is refused) |
| `E9530` | Object flag bit (bit block at the int16 +0x346) | `src/physics/runtime/native_tu15_object_flag_bit{_systems,}.hpp` | `HALO2_*_OBJECT_FLAG_BIT` | 2/2, 9/9 |
| `10E1F0` | Object type callbacks (+0x74 of each chained type) | `native_tu15_object_type_callbacks{_systems,}.hpp` | `HALO2_*_OBJECT_TYPE_CALLBACKS` | 5/5, 11/11 |
| `125790` | Tag iterator (next tag of a group, 125810 parent groups) | `native_tu15_tag_iterator{_systems,}.hpp` | `HALO2_*_TAG_ITERATOR` | 11/11, 13/13 |
| `1E1390` | Node chain pose (x87 weight test on the logical stack, SSE blend, 122BE0/145560/170730) | `native_tu15_node_chain{_systems,}.hpp` | `HALO2_*_NODE_CHAIN` | 5/5, 27/27 |
| `116060` | Marker chains (keyed record walk, BAD60 markers, 1E1390 per node) | `native_tu15_marker_chains{_systems,}.hpp` | `HALO2_*_MARKER_CHAINS` | 15/15, 32/32 |
| `AA200`, `AA270` | Tolerance checks (unit length, near; x87 FABS/FCOMIP), three units each | `native_tu15_tolerance_checks{_systems,}.hpp` | `HALO2_*_TOLERANCE_CHECKS` | 4/4 each, 11/11 and 10/10, all copies |
| `B9390` | Wake chain (header awake flag up the parent chain), three units | `src/gameplay/objects/native_tu15_wake_chain{_systems,}.hpp` | `HALO2_*_WAKE_CHAIN` | 5/5, 10/10 |
| `1751B0` | World bounds (each coordinate finite and within 44EA9C..44EAA0) | `native_tu15_world_bounds{_systems,}.hpp` | `HALO2_*_WORLD_BOUNDS` | 4/4, 10/10 |
| `E65A0` | Unit readiness (flags, FISTP-rounded tick threshold, state, parent) | `native_tu15_unit_ready{_systems,}.hpp` | `HALO2_*_UNIT_READY` | 7/7, 15/15 |

Live checks of the block 157FE0..E65A0 (2026-11-23, binary 897f1296): Armory
three roles identical (frame `acd375e77ffb11c9`); MP reference vs verify 8/8
identical, each owner compared thousands of live calls with no mismatch.

| `106230` | Slot kinds | `src/physics/runtime/native_tu15_slot_kinds{_systems,}.hpp` | `HALO2_*_SLOT_KINDS` | 4/4, 10 mutants |
| `1D9F50` | Entry kind (virtual call through the route) | `native_tu15_entry_kind{_systems,}.hpp` | `HALO2_*_ENTRY_KIND` | 6/6, 12 |
| `144CB0` | Matrix reset (144910 dispatched) | `native_tu15_matrix_reset{_systems,}.hpp` | `HALO2_*_MATRIX_RESET` | 1/1, 9 (no live calls in the checked scenes) |
| `BAC30` | Node matrices (count and address) | `native_tu15_node_matrices{_systems,}.hpp` | `HALO2_*_NODE_MATRICES` | 1/1, 8 |
| `10E340` | Object type events | `native_tu15_object_type_events{_systems,}.hpp` | `HALO2_*_OBJECT_TYPE_EVENTS` | 5/5, 11 |
| `BE7E0`, `BDA50` | Wake children, wake tree | `src/gameplay/objects/native_tu15_wake_{children,tree}.hpp`, `native_tu15_wake_tree_systems.hpp` | `HALO2_*_WAKE_TREE` | 5/5 and 4/4, 10 each |
| `1CE810` | Animation frame clamp | `src/gameplay/units/native_tu15_animation_clamp{_systems,}.hpp` | `HALO2_*_ANIMATION_CLAMP` | 9/9, 17 |
| `130D20` | Geometry cache entry in all five units, including the shadow frame's dispatched `22A790` call | `src/rendering/native_tu15_cache_entry{_systems,}.hpp` | `HALO2_*_CACHE_ENTRY` | 5/5, 14 |
| `E0500` | Unit motion (x87 speed chain) | `src/physics/runtime/native_tu15_unit_motion{_systems,}.hpp` | `HALO2_*_UNIT_MOTION` | 11/11, 20 |
| `C0700` | Object function scale (BCB70 dispatched) | `src/rendering/shadows/native_tu15_function_scale{_systems,}.hpp` | `HALO2_*_FUNCTION_SCALE` | 4/4, 14 (no live calls in the checked scenes) |
| `1EEDB0` | Player input (REP MOVSD) | `src/gameplay/players/native_tu15_player_input{_systems,}.hpp` | `HALO2_*_PLAYER_INPUT` | 6/6, 18 |
| `18BBC0` | Packed colour (FISTP channels) | `src/rendering/effects/native_tu15_packed_color{_systems,}.hpp` | `HALO2_*_PACKED_COLOR` | 9/9, 15 |
| `C93D0` | AI state reset (REP STOSD) | `src/campaign/ai/native_tu15_state_reset{_systems,}.hpp` | `HALO2_*_STATE_RESET` | 1/1, 13 |

Live checks of the block 106230..C93D0 (2026-11-23, binary e3a88634): Armory
three roles identical (frame `acd375e77ffb11c9`, trace `df61945af603`); MP
reference vs verify 8/8 identical; the verified owners compared between 450
and 155,000 live calls each with no mismatch.

| `C92C0` | AI state apply (two units) | `src/campaign/ai/native_tu15_state_apply{_systems,}.hpp` | `HALO2_*_STATE_APPLY` | 4/4, 16 |
| `1E1620` | Transition fraction (curve jump table; 110FC0 direct, 1E1920 through each unit's dispatch) | `src/physics/runtime/native_tu15_transition_fraction{_systems,}.hpp` | `HALO2_*_TRANSITION_FRACTION` | 10/10, 25 |
| `110FC0`, `1E1920` | Smoothstep, smootherstep (clamped to 0..1; upper lanes carried) | `native_tu15_smooth_curves_systems.hpp`, `native_tu15_smooth{step,erstep}.hpp` | `HALO2_*_SMOOTH_CURVES` | 3/3, 10 each |
| `11FA50` | Perpendicular (x87 horizontal length, SSE cross; live support copy only, the AI frame copy spills through `native_single_spill`) | `native_tu15_perpendicular{_systems,}.hpp` | `HALO2_*_PERPENDICULAR` | 3/3, 19 |
| `DFD20` | Unit speed scale (2647E0 adjusts the slot) | `native_tu15_unit_speed_scale{_systems,}.hpp` | `HALO2_*_UNIT_SPEED_SCALE` | 12/12, 26 |
| `1A8F10` | Linked iterator (the filtered iterator's logic, generalised over its filter; 1A8E50 re-validated) | `native_tu15_linked_iterator.hpp`, `native_tu15_filtered_iterator_systems.hpp` | `HALO2_*_LINKED_ITERATOR` | 6/6, 10 |
| `175300` | Placement check (seven part checks in order) | `native_tu15_placement_check{_systems,}.hpp` | `HALO2_*_PLACEMENT_CHECK` | 10/10, 16 |

Live checks of the block C92C0..175300 (2026-11-23, binary 9d64bfc5): Armory
three roles identical; MP reference vs verify 8/8 identical; every owner but
the smootherstep (no curve 2 in the checked scenes) compared between 16,000
and 179,000 live calls with no mismatch.

| `175280`, `175240`, `1752C0` | Scalar range checks (finite and within each range) | `native_tu15_finite_checks_systems.hpp`, `native_tu15_scalar_range.hpp` | `HALO2_*_SCALAR_RANGE` | 4/4 each, 8, 6 and 4 |
| `B16C0` | Finite vector | `native_tu15_finite_vector.hpp` | `HALO2_*_FINITE_VECTOR` | 4/4, 7 |
| `17C5C0` | Effect activity (two units; all four children through each unit's dispatch) | `src/gameplay/units/native_tu15_effect_activity{_systems,}.hpp` | `HALO2_*_EFFECT_ACTIVITY` | 10/10, 21 |
| `1AE500` | Action target check (1AE5E0 direct, 1E7810 dispatched) | `src/gameplay/units/native_tu15_action_target_check{_systems,}.hpp` | `HALO2_*_ACTION_TARGET_CHECK` | 6/6, 20 |
| `212C70` | Object model view (two units; BC190 dispatched) | `src/rendering/models/native_tu15_object_model_view{_systems,}.hpp` | `HALO2_*_OBJECT_MODEL_VIEW` | 3/3, 18 |
| `30C40` | Object origin | `src/rendering/shadows/native_tu15_object_origin{_systems,}.hpp` | `HALO2_*_OBJECT_ORIGIN` | 1/1, 8 |
| `11E060` | Kind entry (jump table) | `src/physics/runtime/native_tu15_kind_entry{_systems,}.hpp` | `HALO2_*_KIND_ENTRY` | 6/6, 11 |
| `D2330` | Flagged weapon slot | `src/gameplay/weapons/native_tu15_flagged_slot{_systems,}.hpp` | `HALO2_*_FLAGGED_SLOT` | 4/4, 9 |
| `105950` | Active entry | `src/physics/runtime/native_tu15_active_entry{_systems,}.hpp` | `HALO2_*_ACTIVE_ENTRY` | 5/5, 12 |

Live checks of the block 175280..105950 (2026-11-23, binary 34872ded):
Armory three roles identical; MP reference vs verify 8/8 identical; every
group compared between 8,000 and 131,000 live calls with no mismatch.

| `10DDE0` | Object type query chain (+0x48 queries until one answers) | `src/physics/runtime/native_tu15_object_type_query_chain{_systems,}.hpp` | `HALO2_*_OBJECT_TYPE_QUERY_CHAIN` | 4/4, 11 |
| `10B0F0` | Linked object query (15C7F0) | `native_tu15_linked_object_query{_systems,}.hpp` | `HALO2_*_LINKED_OBJECT_QUERY` | 6/6, 12 |
| `1D3F90` | Record iterator start (1E5250 dispatched) | `src/gameplay/objects/native_tu15_record_iterator_start{_systems,}.hpp` | `HALO2_*_RECORD_ITERATOR_START` | 1/1, 9 |
| `16E290` | Object state bits | `native_tu15_object_state_bits{_systems,}.hpp` | `HALO2_*_OBJECT_STATE_BITS` | 6/6, 14 |
| `B8D90` | Object cluster test (machines through 10DDE0) | `native_tu15_object_cluster_test{_systems,}.hpp` | `HALO2_*_OBJECT_CLUSTER_TEST` | 5/5, 13 |
| `BBFF0` | Object axes (two units; the parent's node matrix) | `native_tu15_object_axes{_systems,}.hpp` | `HALO2_*_OBJECT_AXES` | 5/5, 16 |
| `CAAA0` | Unit free test (E9530, 105950) | `src/gameplay/units/native_tu15_unit_free{_systems,}.hpp` | `HALO2_*_UNIT_FREE` | 6/6, 15 |

Live checks of the block 10DDE0..CAAA0 (2026-11-23, binary 7e6f2070):
Armory three roles identical; MP reference vs verify 8/8 identical; every
owner compared between 6,000 and 52,000 live calls with no mismatch.

| `14FBC0` | Record sanity check | `src/physics/runtime/native_tu15_record_sanity{_systems,}.hpp` | `HALO2_*_RECORD_SANITY` | 3/3, 20 |
| `CE230`, `CFB40` | Slot handle, both slots (two units each) | `native_tu15_object_slots_systems.hpp`, `native_tu15_{slot_handle,both_slots}.hpp` | `HALO2_*_OBJECT_SLOTS` | 2/2 and 3/3, 7 and 6 |
| `13F620`, `11E780`, `E3310`, `15DD10` | Game hold, cluster visibility, unit override, session variant | `native_tu15_small_queries_systems.hpp`, `native_tu15_{game_hold,cluster_visible,unit_override,session_variant}.hpp` | `HALO2_*_SMALL_QUERIES` | 2/2, 2/2, 4/4, 5/5 |

Live checks of the block 14FBC0..15DD10 (2026-11-23, binary 5aab663e):
Armory three roles identical; MP reference vs verify 8/8 identical; every
owner compared between 16,000 and 119,000 live calls with no mismatch.

| `BC330`, `BBD50` | Object root words, root flag | `native_tu15_object_root_systems.hpp`, `native_tu15_{root_words,root_flag}.hpp` | `HALO2_*_OBJECT_ROOT` | 3/3, 3/3 |
| `15C7F0` | Team query (session variant, mode 7, team mask) | `src/physics/runtime/native_tu15_team_query{_systems,}.hpp` | `HALO2_*_TEAM_QUERY` | 5/5 |
| `DF820` | Code class (compare tree) | `src/physics/runtime/native_tu15_code_class{_systems,}.hpp` | `HALO2_*_CODE_CLASS` | 4/4 |
| `111D10` | Animation words (live support and AI frame units) | `src/gameplay/units/native_tu15_animation_words{_systems,}.hpp` | `HALO2_*_ANIMATION_WORDS` | 4/4 |
| `C5250` | Partition unlink (through 1D30F0) | `src/physics/runtime/native_tu15_partition_unlink{_systems,}.hpp` | `HALO2_*_PARTITION_UNLINK` | 2/2 |
| `17C330`, `C9590`, `1E5D60` | Header unanswered (BBD10 through dispatch in both units), special animation (two units), entry refresh | `native_tu15_small_calls_systems.hpp`, `native_tu15_{header_unanswered,special_animation,entry_refresh}.hpp` | `HALO2_*_SMALL_CALLS` | 3/3 each |
| `BA910` | Object summary (state bits through 16E290) | `src/gameplay/objects/native_tu15_object_summary{_systems,}.hpp` | `HALO2_*_OBJECT_SUMMARY` | 2/2 |

Live checks of `BC330`..`111D10` (2026-11-23, binary 2c8295db): Armory three
roles identical; MP reference vs verify 8/8 identical; between 20,000 and
62,000 live calls each with no mismatch. A first build of this round failed
to link on `path_tracing::Render::record_acceleration` while a peer's
renderer edit was mid-write; the rebuild linked. `C5250`..`BA910` are bound
in the next round (validators passed).

Live checks of `C5250`..`BA910` (2026-11-23, binary da820cd5): Armory three
roles identical; MP reference vs verify 8/8 identical; between 2,300 (entry
refresh) and 87,000 (partition unlink) live calls each with no mismatch.

| `D2B00` | Unit chain step (the next biped or vehicle along an object chain) | `src/gameplay/objects/native_tu15_unit_chain{_systems,}.hpp` | `HALO2_*_UNIT_CHAIN` | 4/4 |
| `1062A0` | Entry kind query (combat action unit) | `src/gameplay/units/native_tu15_entry_kind{_systems,}.hpp` | `HALO2_*_ENTRY_KIND` | 4/4 |
| `1CD620` | Cluster notice (flags 1, 7, 8 and two byte arguments, through 1DC270) | `src/physics/runtime/native_tu15_cluster_notify{_systems,}.hpp` | `HALO2_*_CLUSTER_NOTIFY` | 6/6 |
| `11E600` | Point location (leaf through 14CDB0, cluster, BSP index) | `src/physics/runtime/native_tu15_point_location{_systems,}.hpp` | `HALO2_*_POINT_LOCATION` | 3/3 |
| `152E00` | Player biped query (through E65A0) | `src/gameplay/units/native_tu15_player_biped{_systems,}.hpp` | `HALO2_*_PLAYER_BIPED` | 6/6 |
| `106040` | Inactive choice query (through 105950) | `src/gameplay/objects/native_tu15_inactive_choice{_systems,}.hpp` | `HALO2_*_INACTIVE_CHOICE` | 3/3 |
| `115FF0`, `1E15D0` | Timer sweep (five byte timers through 1E15D0) and the byte timer step | `native_tu15_timer_sweep{_systems,}.hpp`, `native_tu15_byte_timer{_systems,}.hpp` | `HALO2_*_TIMER_SWEEP`, `HALO2_*_BYTE_TIMER` | 2/2, 6/6 |
| `C6E50`, `15B470` | Uncontrolled unit (through C6DD0), player live (two units, through 160570) | `native_tu15_player_queries_systems.hpp`, `native_tu15_{uncontrolled_unit,player_live}.hpp` | `HALO2_*_UNCONTROLLED_UNIT`, `HALO2_*_PLAYER_LIVE` | 4/4, 7/7 |
| `1F0F90` | Repeat tracker | `src/gameplay/objects/native_tu15_repeat_tracker{_systems,}.hpp` | `HALO2_*_REPEAT_TRACKER` | 4/4 |
| `17E100` | Role check (death cycle unit) | `src/gameplay/units/native_tu15_role_check{_systems,}.hpp` | `HALO2_*_ROLE_CHECK` | 6/6 |
| `161560` | Team admission (multiplayer engines unit) | `src/gameplay/multiplayer/native_tu15_team_admission{_systems,}.hpp` | `HALO2_*_TEAM_ADMISSION` | 4/4 |

Live checks of `D2B00`..`161560` (2026-11-23, binary 7e7a3e14): Armory three
roles identical; MP reference vs verify 8/8 identical; byte timer 221,810,
point location 86,569, cluster notice 44,555, entry kind 27,100 live calls
down to the role check's 3, with no mismatch (the unit chain step ran no
live call in these scenarios).

| `1CEE60` | Indexed tag reference | `src/physics/runtime/native_tu15_indexed_tag{_systems,}.hpp` | `HALO2_*_INDEXED_TAG` | 4/4 |
| `1059C0` | Seat sum (four unrolled seats, separate last-seat epilogue, through 10B0F0) | `src/gameplay/units/native_tu15_seat_sum{_systems,}.hpp` | `HALO2_*_SEAT_SUM` | 11/11 |
| `144210`, `1452F0` | Orientation frame built from forward and up; vector projected onto a frame's axes (scalar SSE) | `native_tu15_orientation_frame_systems.hpp`, `native_tu15_{orientation_frame,frame_projection}.hpp` | `HALO2_*_ORIENTATION_FRAME` | 1/1, 2/2 |
| `BA7E0` | Object disconnect (C0F60, 1D30F0 on one of two partitions) | `src/physics/runtime/native_tu15_object_disconnect{_systems,}.hpp` | `HALO2_*_OBJECT_DISCONNECT` | 2/2 |
| `B92C0` | Object activation (two units, 1CC3F0 through dispatch) | `src/physics/runtime/native_tu15_object_activate{_systems,}.hpp` | `HALO2_*_OBJECT_ACTIVATE` | 6/6 |
| `D3A80` | Seat pair check (106710 twice, E8E10) | `src/gameplay/units/native_tu15_seat_pair{_systems,}.hpp` | `HALO2_*_SEAT_PAIR` | 4/4 |
| `31EDF0`, `33210C`, `161530`, `1D4140`, `116480`, `E32C0` | Tiny leaves: six, double exponent, variant option, definition word, block ready, tick seconds | `native_tu15_tiny_leaves_systems.hpp` and one adapter each | `HALO2_*_TINY_LEAVES` | all branches |
| `CB440` | Child unit search | `src/gameplay/objects/native_tu15_child_unit{_systems,}.hpp` | `HALO2_*_CHILD_UNIT` | 3/3 |

Live checks of `1CEE60`..`CB440` (2026-11-23, binary f0a0f54f): Armory three
roles identical; MP reference vs verify 8/8 identical; object activation
47,736, object disconnect 46,469, indexed tag 40,800, seat pair 19,476,
six 15,504 live calls down to the frame projection's 1,051, with no
mismatch.

| `172200`, `BCF70`, `111F00` | Indexed record, attachment root (three units), ready slot | `native_tu15_object_leaves_systems.hpp`, `native_tu15_{indexed_record,attachment_root,ready_slot}.hpp` | `HALO2_*_OBJECT_LEAVES` | 3/3 each |
| `140EC0` | Bit vector union | `src/physics/runtime/native_tu15_bit_union{_systems,}.hpp` | `HALO2_*_BIT_UNION` | 2/2 |
| `105FD0` | Charge gate (COMISS against 1) | `src/gameplay/units/native_tu15_charge_gate{_systems,}.hpp` | `HALO2_*_CHARGE_GATE` | 6/6 |
| `C8C20` | Unit countdowns (1D1F30, D2500 through dispatch) | `src/gameplay/units/native_tu15_unit_countdowns{_systems,}.hpp` | `HALO2_*_UNIT_COUNTDOWNS` | 5/5 |
| `113C70` | Animation mask query (1E3150 twice) | `src/gameplay/units/native_tu15_animation_mask{_systems,}.hpp` | `HALO2_*_ANIMATION_MASK` | 3/3 |
| `1E5160` | Record cursor step (1E5C80) | `src/physics/runtime/native_tu15_record_cursor{_systems,}.hpp` | `HALO2_*_RECORD_CURSOR` | 3/3 |

Live checks of `172200`..`1E5160` (2026-11-23, round 58): Armory three roles
identical; MP reference vs verify 8/8 identical; indexed record 45,124,
attachment root 34,191, unit countdowns 23,090, animation mask 17,200,
ready slot 16,050 live calls down to the charge gate's 5,167, with no
mismatch.

| `1E5DF0` | Animation record (1E3150, 1E5A70; two units) | `src/gameplay/units/native_tu15_animation_record{_systems,}.hpp` | `HALO2_*_ANIMATION_RECORD` | 2/2 |
| `1CF070` | Reference pose (a stack record through 1E5DF0, then 212D40) | `src/gameplay/units/native_tu15_reference_pose{_systems,}.hpp` | `HALO2_*_REFERENCE_POSE` | 2/2 |
| `1CEFB0` | Scaled reference pose (the argument slot reused for floats, CVTTSS2SI, scalar SSE) | `src/gameplay/units/native_tu15_scaled_pose{_systems,}.hpp` | `HALO2_*_SCALED_POSE` | 2/2 |

Live checks of `1E5DF0`..`1CEFB0` (2026-11-23, round 59): Armory three roles
identical; MP reference vs verify 8/8 identical; about 16,500 live calls
each, with no mismatch.

| `1E5A70` | Animation entry value (two units, through 1262F0) | `src/gameplay/units/native_tu15_animation_entry{_systems,}.hpp` | `HALO2_*_ANIMATION_ENTRY` | 4/4 |
| `BBF20` | Root point (root's cluster entry, or BBE00) | `src/gameplay/objects/native_tu15_root_point{_systems,}.hpp` | `HALO2_*_ROOT_POINT` | 4/4 |

Live checks of `1E5A70` and `BBF20` (2026-11-23, round 60): Armory three
roles identical; MP reference vs verify 8/8 identical; 16,606 and 6,718
live calls, with no mismatch.

| `1D4E50` | Channel reset (three 32-byte channels; two units) | `src/gameplay/units/native_tu15_channel_reset{_systems,}.hpp` | `HALO2_*_CHANNEL_RESET` | 1/1 |
| `1FA110` | Root notice (player roots, 184EC0 through dispatch) | `src/gameplay/objects/native_tu15_root_notice{_systems,}.hpp` | `HALO2_*_ROOT_NOTICE` | 4/4 |
| `102910` | Flagged object visit (a stack iterator through BCEE0, 102980) | `src/gameplay/objects/native_tu15_flagged_objects{_systems,}.hpp` | `HALO2_*_FLAGGED_OBJECTS` | 3/3 |

Live checks of `1D4E50`, `1FA110` and `102910` (2026-11-23, round 61):
Armory three roles identical; MP reference vs verify 8/8 identical; 20,216,
16,490 and 10,500 live calls, with no mismatch.

| `1E5F20` | Animation fallbacks (five 1E5E40 lookups) | `src/gameplay/units/native_tu15_animation_fallbacks{_systems,}.hpp` | `HALO2_*_ANIMATION_FALLBACKS` | 3/3 |
| `1E7810` | Team hostility (alliance bits through C1E90, 160A60 through dispatch; two units) | `src/gameplay/multiplayer/native_tu15_team_hostility{_systems,}.hpp` | `HALO2_*_TEAM_HOSTILITY` | 5/5 |
| `212D40` | Pose sample (8/12/16-byte frames) | `src/gameplay/units/native_tu15_pose_sample{_systems,}.hpp` | `HALO2_*_POSE_SAMPLE` | 4/4 |

Live checks of `1E5F20`, `1E7810` and `212D40` (2026-11-24, round 62):
Armory three roles identical; MP reference vs verify 8/8 identical; 4,398,
18,727 and 16,484 live calls, with no mismatch.

| `1E5E40` | Animation select (three 1E5810 lookups, 126200 per listed item; three units) | `src/gameplay/units/native_tu15_animation_select{_systems,}.hpp` | `HALO2_*_ANIMATION_SELECT` | 5/5 |
| `1521B0` | Input edges (new buttons, trigger pressed/released, latches) | `src/gameplay/players/native_tu15_input_edges{_systems,}.hpp` | `HALO2_*_INPUT_EDGES` | 10/10 |
| `152D60` | Flat axes (forward via 30BD0 with fallbacks, left) | `src/gameplay/units/native_tu15_flat_axes{_systems,}.hpp` | `HALO2_*_FLAT_AXES` | 3/3 |

Live checks of `1E5E40`, `1521B0` and `152D60` (2026-11-24, round 63):
Armory three roles identical; MP reference vs verify 8/8 identical; 21,990,
16,024 and 11,170 live calls, with no mismatch.

| `C8CF0` | Unit camouflage (forced in unallied team games via C1E90; fades; B7E50 notice) | `src/gameplay/units/native_tu15_unit_camouflage{_systems,}.hpp` | `HALO2_*_UNIT_CAMOUFLAGE` | 7/7 |
| `1BE90` | Pixel scales (shadow frame unit) | `src/rendering/shadows/native_tu15_pixel_scales{_systems,}.hpp` | `HALO2_*_PIXEL_SCALES` | 2/2 |

Live checks of `C8CF0` and `1BE90` (2026-11-24, round 64): Armory three
roles identical; MP reference vs verify 8/8 identical; 23,090 and 15,874 live
calls, with no mismatch.

| `2A0100` | Animation wildcard search (three units; a bridge per pin: the live support copy asks the MCC class symbol) | `src/gameplay/units/native_tu15_animation_wildcard.hpp` | `HALO2_*_ANIMATION_WILDCARD` | 9/9 |
| `2DB80` | Lens request (lens flare unit; 2E210, 20990, 20B20) | `src/rendering/effects/native_tu15_lens_request.hpp` | `HALO2_*_LENS_REQUEST` | 8/8 |
| `1D3930` | Model switch (by distance) | `src/gameplay/objects/native_tu15_model_switch.hpp` | `HALO2_*_MODEL_SWITCH` | 3/3 |
| `1DC610` | Record frame (1D8B90 or BC190 through dispatch, then 1DC680) | `src/gameplay/objects/native_tu15_record_frame.hpp` | `HALO2_*_RECORD_FRAME` | 3/3 |
| `BC190` | Object frame (scene device constructor unit; 144BF0, 145560) | `src/gameplay/objects/native_tu15_object_frame.hpp` | `HALO2_*_OBJECT_FRAME` | 2/2 |
| `10C5D0` | Device tree (recursing through its own bridge; B9390) | `src/gameplay/objects/native_tu15_device_tree.hpp` | `HALO2_*_DEVICE_TREE` | 3/3 |
| `DFE30` | Object rate (DFD20, E65A0, E3310) | `src/gameplay/objects/native_tu15_object_rate.hpp` | `HALO2_*_OBJECT_RATE` | 5/5 |
| `1E5A50` | Reference clear (sandbox special unit) | `src/gameplay/native_tu15_reference_clear.hpp` | `HALO2_*_REFERENCE_CLEAR` | 1/1 |
| `335B0` | Shadow option (shadow frame unit) | `src/gameplay/native_tu15_shadow_option.hpp` | `HALO2_*_SHADOW_OPTION` | 3/3 |
| `150990` | Seat player (combat action and sandbox special units) | `src/gameplay/native_tu15_seat_player.hpp` | `HALO2_*_SEAT_PLAYER` | 2/2 |
| `25BC70` | Word change (multiplayer engines unit) | `src/gameplay/native_tu15_word_change.hpp` | `HALO2_*_WORD_CHANGE` | 2/2 |
| `226B0` | Cluster match (shadow frame unit) | `src/gameplay/native_tu15_cluster_match.hpp` | `HALO2_*_CLUSTER_MATCH` | 3/3 |

Live checks of `2A0100`..`226B0` (2026-11-24, round 65): Armory three roles
identical; MP reference vs verify 8/8 identical; live calls 96,584 animation
wildcard, 47,570 object frame, 36,031 model switch, 26,808 record frame,
21,000 seat player, 17,678 word change, 16,490 object rate, 13,868 reference
clear, 6,660 device tree, with no mismatch (lens request, shadow option and
cluster match were not reached by these scenarios).

| `189F20` | Director value (vehicle director unit; CAD60) | `src/gameplay/vehicles/native_tu15_director_value.hpp` | `HALO2_*_DIRECTOR_VALUE` | 4/4 |
| `158450` | Seat camera mode (158340 through dispatch, 158900) | `src/gameplay/vehicles/native_tu15_seat_camera_mode.hpp` | `HALO2_*_SEAT_CAMERA_MODE` | 4/4 |
| `25BCC0` | Option flag (multiplayer engines unit) | `src/gameplay/multiplayer/native_tu15_option_flag.hpp` | `HALO2_*_OPTION_FLAG` | 4/4 |
| `D2B60` | Carrier (the biped or vehicle carrying an object) | `src/gameplay/objects/native_tu15_carrier.hpp` | `HALO2_*_CARRIER` | 4/4 |
| `1D9F10` | Item notice (death cycle and live support units; 315CB0 through dispatch) | `src/gameplay/objects/native_tu15_item_notice.hpp` | `HALO2_*_ITEM_NOTICE` | 3/3 |
| `43980` | Stamp advance (combat action unit; 13FD10) | `src/gameplay/native_tu15_stamp_advance.hpp` | `HALO2_*_STAMP_ADVANCE` | 2/2 |
| `12F0C0` | Framed stamp advance (12F040, 13FD10) | `src/gameplay/native_tu15_stamp_framed.hpp` | `HALO2_*_STAMP_FRAMED` | 3/3 |
| `118760` | Datum visit (death cycle unit; 47860 through dispatch) | `src/gameplay/native_tu15_datum_visit.hpp` | `HALO2_*_DATUM_VISIT` | 2/2 |
| `1D6430` | Tagged play (three units; 1D45A0, 1E5FB0) | `src/gameplay/units/native_tu15_tagged_play.hpp` | `HALO2_*_TAGGED_PLAY` | 2/2 |
| `304C50` | Record view (2F4990) | `src/physics/runtime/native_tu15_record_view.hpp` | `HALO2_*_RECORD_VIEW` | 1/1 |
| `1582F0` | Mode action (combat action unit; 158340 through dispatch, 244F80, 245D10) | `src/gameplay/units/native_tu15_mode_action.hpp` | `HALO2_*_MODE_ACTION` | 2/2 |

Live checks of `189F20`..`1582F0` (2026-11-24, round 66): Armory three roles
identical; MP reference vs verify 8/8 identical; live calls 450 framed stamp
advance, 420 tagged play, 300 each director value, seat camera mode and
stamp advance, 4 item notice, with no mismatch (option flag, carrier, datum
visit, record view and mode action were not reached by these scenarios).

| `18A240` | Director player (vehicle director unit) | `src/gameplay/multiplayer/native_tu15_director_player.hpp` | `HALO2_*_DIRECTOR_PLAYER` | 2/2 |
| `171FF0` | Director bind (175380 through dispatch) | `src/gameplay/vehicles/native_tu15_director_bind.hpp` | `HALO2_*_DIRECTOR_BIND` | 2/2 |
| `20700` | Lens broadcast (lens flare unit; 20E30) | `src/rendering/effects/native_tu15_lens_broadcast.hpp` | `HALO2_*_LENS_BROADCAST` | 3/3 |
| `1F33C0` | Page scan | `src/physics/runtime/native_tu15_page_scan.hpp` | `HALO2_*_PAGE_SCAN` | 3/3 |
| `C5170` | Light admits (light portal unit) | `src/pstencil/native_tu15_light_admits.hpp` | `HALO2_*_LIGHT_ADMITS` | 4/4 |
| `31500` | Light gate (light portal unit; 3E9B0) | `src/pstencil/native_tu15_light_gate.hpp` | `HALO2_*_LIGHT_GATE` | 4/4 |
| `10DB40` | Type hooks (hook functions through dispatch by address) | `src/gameplay/objects/native_tu15_type_hooks.hpp` | `HALO2_*_TYPE_HOOKS` | 4/4 |
| `2E9750` | Aligned query (three units) | `src/physics/runtime/native_tu15_aligned_query.hpp` | `HALO2_*_ALIGNED_QUERY` | 1/1 |

Live checks of `18A240`..`2E9750` (2026-11-24, round 67): Armory three roles
identical; MP reference vs verify 8/8 identical; live calls 15,874 lens
broadcast, 15,874 director bind, 15,600 director player, 11,593 light gate,
11,593 light admits, 5,297 aligned query, 3,339 type hooks and 985 page scan,
with no mismatch.

| `243510` | Polygon inside (light portal and live support units) | `src/physics/runtime/native_tu15_polygon_inside.hpp` | `HALO2_*_POLYGON_INSIDE` | 3/3 |
| `16E7F0` | Datum claim (UI script startup and campaign runtime units; a bridge per pin) | `src/gameplay/native_tu15_datum_claim.hpp` | `HALO2_*_DATUM_CLAIM` | 4/4 |
| `2E3250` | Array grow (scene device constructor unit) | `src/rendering/renderer/native_tu15_array_grow.hpp` | `HALO2_*_ARRAY_GROW` | 2/2 |
| `158340` | Seat mode (live support, campaign camera and map world support units; a bridge per pin) | `src/gameplay/units/native_tu15_seat_mode.hpp` | `HALO2_*_SEAT_MODE` | 5/5 |
| `1D9080` | Item light place (scene device constructor unit) | `src/rendering/renderer/native_tu15_item_light_place.hpp` | `HALO2_*_ITEM_LIGHT_PLACE` | 3/3 |
| `1D9100` | Item light aim (scene device constructor unit) | `src/rendering/renderer/native_tu15_item_light_aim.hpp` | `HALO2_*_ITEM_LIGHT_AIM` | 3/3 |
| `3D2B0` | First-person unit (texture camera producer and first-person light pose units) | `src/gameplay/animation/native_tu15_first_person_unit.hpp` | `HALO2_*_FIRST_PERSON_UNIT` | 5/5 |
| `1E5360` | Element search (AI frame and live support units) | `src/campaign/ai/native_tu15_element_search.hpp` | `HALO2_*_ELEMENT_SEARCH` | 5/5 |
| `244F80` | Unit view (combat action unit) | `src/gameplay/units/native_tu15_unit_view.hpp` | `HALO2_*_UNIT_VIEW` | 5/5 |

Live checks of `243510`..`244F80` (2026-11-24, round 68): Armory three roles
identical; MP reference vs verify 8/8 identical; live calls 33,356 seat mode,
17,482 unit view, 15,874 first-person unit, 10,649 polygon inside, 9,999 item
light place, 9,526 datum claim, 436 element search and 327 item light aim,
with no mismatch (array grow was not reached by these scenarios).

| `168D76` | First-person model record (sandbox special unit; 16B240, 145560; REP MOVSD) | `src/gameplay/objects/native_tu15_model_record.hpp` | `HALO2_*_MODEL_RECORD` | 4/4 |
| `158790` | Seat camera death (vehicle director unit; 158450, 246CF0, 158900) | `src/gameplay/vehicles/native_tu15_seat_camera_death.hpp` | `HALO2_*_SEAT_CAMERA_DEATH` | 7/7 |
| `161610` | Seat status (multiplayer engines unit; 1618B0) | `src/gameplay/multiplayer/native_tu15_seat_status.hpp` | `HALO2_*_SEAT_STATUS` | 5/5 |
| `13DA89` | Weapon HUD state (weapon HUD unit; 1055F0) | `src/gameplay/weapons/native_tu15_weapon_hud_state.hpp` | `HALO2_*_WEAPON_HUD_STATE` | 1/1 |
| `1540D0` | Biped action test (combat action unit; 1E7810 through dispatch, E8110, E79C0, 153E10) | `src/gameplay/units/native_tu15_biped_action.hpp` | `HALO2_*_BIPED_ACTION` | 5/5 |
| `15B620` | Team count (multiplayer engines unit; 15B470 through dispatch) | `src/gameplay/multiplayer/native_tu15_team_count.hpp` | `HALO2_*_TEAM_COUNT` | 7/7 |

Live checks of `168D76`..`15B620` (2026-11-24, round 69): Armory three roles
identical; MP reference vs verify 8/8 identical; live calls 62,296 model
record, 17,805 biped action, 15,874 seat camera death, 15,678 weapon HUD
state, 4,800 team count and 4,800 seat status, with no mismatch.

| `1AE5E0` | Deferred action target check (combat action unit; 1AE500, 1AE6F0) | `src/gameplay/units/native_tu15_action_target_defer.hpp` | `HALO2_*_ACTION_TARGET_DEFER` | 5/5 |
| `15B2D0` | Player factor (live support unit; the original's jump table) | `src/gameplay/players/native_tu15_player_factor.hpp` | `HALO2_*_PLAYER_FACTOR` | 6/6 |
| `154D00` | Player timers (multiplayer engines unit; D3340 through dispatch) | `src/gameplay/players/native_tu15_player_timers.hpp` | `HALO2_*_PLAYER_TIMERS` | 3/3 |
| `13E670` | Curve value (lens draw and live support units; 13DE70) | `src/rendering/effects/native_tu15_curve_value.hpp` | `HALO2_*_CURVE_VALUE` | 5/5 |
| `11EF70` | Tag group fixups (live support unit; map load) | `src/physics/runtime/native_tu15_tag_fixups.hpp` | `HALO2_*_TAG_FIXUPS` | 7/7 |
| `1262F0` | Resource acquire (AI frame and live support units; steps per pin) | `src/gameplay/animation/native_tu15_resource_acquire.hpp` | `HALO2_*_RESOURCE_ACQUIRE` | 3/3 |
| `1AE6F0` | Rider check (combat action unit; D2B00, 1E7810 through dispatch) | `src/gameplay/units/native_tu15_rider_check.hpp` | `HALO2_*_RIDER_CHECK` | 3/3 |
| `B95D0` | Object placement (death cycle and live support units; steps per pin) | `src/gameplay/objects/native_tu15_object_placement.hpp` | `HALO2_*_OBJECT_PLACEMENT` | 3/3 |

Live checks of `1AE5E0`..`B95D0` (2026-11-24, round 70): Armory three roles
identical; MP reference vs verify 8/8 identical; live calls 43,910 object
placement, 29,861 curve value, 16,606 resource acquire, 16,050 player timers,
15,626 player factor, 1,255 rider check, 849 deferred action target check and
9 tag group fixups, with no mismatch.

| `C9010` | Unit actions (live support unit; the unit from the Kept) | `src/gameplay/units/native_tu15_unit_actions.hpp` | `HALO2_*_UNIT_ACTIONS` | all |
| `1DC680` | Record place (scene device constructor unit) | `src/gameplay/objects/native_tu15_record_place.hpp` | `HALO2_*_RECORD_PLACE` | 6/6 |
| `1157D0` | Unit animation update (live support unit; seven children) | `src/gameplay/units/native_tu15_unit_animation_update.hpp` | `HALO2_*_UNIT_ANIMATION_UPDATE` | 4/4 |
| `153360` | Player unit search (multiplayer engines unit; BD080, 1538B0) | `src/gameplay/multiplayer/native_tu15_player_unit_search.hpp` | `HALO2_*_PLAYER_UNIT_SEARCH` | 5/5 |
| `2E2E30` | Memory copy (scene device constructor unit) | `src/rendering/renderer/native_tu15_memory_copy.hpp` | `HALO2_*_MEMORY_COPY` | 1/1 |
| `1EDDA0` | State dispatch (live support unit; the original's jump table) | `src/physics/runtime/native_tu15_state_dispatch.hpp` | `HALO2_*_STATE_DISPATCH` | 4/4 |
| `1CEB70` | Countdown step (live support unit; 1CE950) | `src/physics/runtime/native_tu15_countdown_step.hpp` | `HALO2_*_COUNTDOWN_STEP` | 4/4 |
| `C3960` | Shape copy (four identical units) | `src/pstencil/native_tu15_shape_copy.hpp` | `HALO2_*_SHAPE_COPY` | 2/2 |
| `140CF0` | Pool reset (four units) | `src/rendering/renderer/native_tu15_pool_reset.hpp` | `HALO2_*_POOL_RESET` | 2/2 |
| `C3A20` | Light shape source (three units; steps per pin) | `src/pstencil/native_tu15_light_shape_source.hpp` | `HALO2_*_LIGHT_SHAPE_SOURCE` | 6/6 |
| `BE2B0` | Object allocation (live support unit; 16E6A0, 1910A0, 16E8A0) | `src/gameplay/objects/native_tu15_object_allocate.hpp` | `HALO2_*_OBJECT_ALLOCATE` | 3/3 |
| `15CAB0` | Kind slot (live support unit) | `src/gameplay/multiplayer/native_tu15_kind_slot.hpp` | `HALO2_*_KIND_SLOT` | 4/4 |

`C9010`..`15CAB0` passed their validators in round 70 and were bound in
round 71. `C9010`'s `push` mutant still named the adapter's old `gp[esi]`
push; its anchor now names the Kept unit (it passed again in round 71).

Round 71's perf build failed: the new C3A20 port shared the namespace
`halo2::native_light_shape`, its file names and the `HALO2_*_LIGHT_SHAPE`
switches with the older C3AB0 light volume builder
(`src/rendering/native_tu15_light_shape.hpp`), and both headers land in the
light shape unit. C3A20 is now `native_tu15_light_shape_source`
(`halo2::native_light_shape_source`, `HALO2_*_LIGHT_SHAPE_SOURCE`), 118120
`native_tu15_cluster_pairs` (it had taken B8D90's
`halo2::native_object_cluster_test` and test file), and
`tools/check_frame_misc_unit_headers.py` compiles every unit's prepended
headers from all binders together before a build. Three tests that a new
port's test had overwritten were restored: C3AB0's harness
`tests/native_tu15_light_shape_tests.cpp` from git (its 11-19 validation hash
matches), B8D90's `tests/native_tu15_object_cluster_test_tests.cpp` and
1D9F50's test (now `tests/native_tu15_entry_check_tests.cpp`; 1062A0 keeps
`tests/native_tu15_entry_kind_tests.cpp`) from the session transcripts; all
three pass again. Round 71's validators passed for `118120`, `4B150`,
`C3820`, `1617A0` and `1A6830` (bound in round 72); `1718C0`'s
`sample-size` survived because the adapter rebuilt the sample pointer from
registers (it now pushes the logic's), and `15B740`'s `handle` because
161530's stub almost never answered 0 (now half the time). Round 72 builds
and live-checks `C9010`..`15CAB0` and these five, and validates `1718C0`,
`15B740`, `118120`, `C3A20` (renamed) and the new ports:
- `E53E0` motion names (live support unit; 1D3BD0; the original's jump table
  at E54C0).
- `E52D0` biped recovery (live support unit; E7E80, 111B10, C1A70, 2031F0
  through dispatch).
- `113B70` seated blend (live support unit; C9550, 113C70; the original's
  binary search over the action names replayed for its flags).
- `14FDC0` player activation (live support unit; 69AD0, B7E50, the
  variant's method through the dispatch).

Live checks of `C9010`..`15CAB0`, `118120`, `4B150`, `C3820`, `1617A0` and
`1A6830` (2026-11-24, round 72; the switches file was rewritten after zsh
passed its name list as one word): Armory three roles identical; MP reference
vs verify 8/8 identical; live calls 34,727 countdown step, 20,585 unit
animation update, 17,833 unit actions, 9,726 kind slot, 6,172 cluster pairs,
4,826 player exclusion, 4,800 teleporter update, 3,339 object allocation,
2,980 state dispatch, 1,488 record place, 612 light shape source, 603 light
record, 450 player unit search, 300 shape copy and 27 pool reset, with no
mismatch (memory copy and record sort were not reached). Round 72's
validators passed for `1718C0`, `15B740`, `118120`, `C3A20` (after the
renames), `E53E0`, `E52D0`, `113B70` and `14FDC0`; the last six are bound in
round 73, which validates `17CD10` effect part places (shadow frame and lens
flare units; 17DD50, 145560 and 159690 through the dispatch) and re-validates
`B8D90` and `1D9F50` with their restored tests.

Live checks of `1718C0`, `15B740`, `E53E0`, `E52D0`, `113B70` and `14FDC0`
(2026-11-24, round 73): Armory three roles identical; MP reference vs verify
8/8 identical; live calls 17,200 seated blend, 16,490 motion names, 16,490
biped recovery, 5,250 player activation, 4,800 round end and 2,251 sound
readiness, with no mismatch. Round 73's validators passed for `17CD10`
(bound in round 74) and, with their restored tests, `B8D90` and `1D9F50`.
Round 74 validates:
- `1CE950` channel advance (live support unit; TU1.1 1CA090: 1CEE60, 1E3150,
  1CF700 three times, 1D3660, B8780 and 1CE810; the step and last frame in
  the first two argument slots).
- `BA630` object connect (live support unit; the cluster re-registration:
  11E600, BA910, 1D2F10, C0F60, B8D90, B92C0, B1870, BA570, B9330, 1CC290,
  1496F0 and 282C10 through dispatch; the all-cluster set by REP STOSD).
- `1CEC60` event window (live support and AI actor units; TU1.1 1CA3A0:
  1E3150; the original's four-wide event walk and UCOMISS/LAHF window side).
- `E06E0` aim offset (live support unit; 111F00, BAD60, CDF30, E05D0; the
  per-axis step clamp at 46A558/46A18C).

Live check of `17CD10` (2026-11-24, round 74): Armory three roles identical;
MP reference vs verify 8/8 identical; 103,475 live effect part places with no
mismatch. Round 74's validators passed for `1CE950`, `BA630`, `1CEC60` and
`E06E0` (bound in round 75). Round 75 validates:
- `1CF700` channel events (live support unit; TU1.1 1CAE40: the events,
  sounds and effects a step passes, each handed to the callback in EBX
  through the dispatch as a 20-byte record).
- `15B4D0` side count (multiplayer engines unit; the teams of a team game,
  four at a time, or the players in use).
- `1459B0` rotation product (scene device constructor unit; a 3x3 product,
  each element's terms in the original's operand order).

Live checks of `1CE950`, `BA630`, `1CEC60` and `E06E0` (2026-11-24, round
75): Armory three roles identical (acd375e77ffb11c9, trace df61945af603); MP
reference vs verify 8/8 identical; live calls 60,602 event window, 47,721
object connect, 42,001 channel advance and 16,490 aim offset, with no
mismatch. Round 75's validators passed for `1CF700`, `15B4D0` and `1459B0`
(bound in round 76). Round 76 validates:
- `15BE80` score lead (multiplayer engines unit).
- `1181F0` object lights (scene device constructor unit).
- `C8E70` object team (live support unit; D2B60 and D2BD0, the riders'
  teams through the iterator on the stack).
- `C8390` channel fades (live support unit; D3150, D05A0, E8E10; the weights
  faded in single precision, UCOMISS/LAHF at their ends).
- `D35C0` seat transform (live support unit; BAD60, BBE00; the marker's matrix
  by REP MOVSD in either direction, the pops between the last copy's loads and
  stores).
- `1601B0` respawn wait (live support unit; 1A8E50 twice over, 160570).
- `160360` team respawn wait (live support unit; 1A8E50, 160570, 1601B0,
  164890; byte team counts in the frame, the share at least 2).
- `160570` lives spent (live support and death cycle units, one pin each) and
  `164890` team active (live support unit), both leaves.
Deferred: `185670` (aligned stack, CRT `_controlfp` dispatches 32B3D6 and
32B3C5).

Live checks of `1CF700`, `15B4D0` and `1459B0` (2026-11-24, round 76):
Armory three roles identical (acd375e77ffb11c9); MP reference vs verify 8/8
identical; live calls 55,787 channel events, 25,310 rotation product and
4,800 side count, with no mismatch. Round 76's validators passed for all
nine (`15BE80`, `1181F0`, `C8E70`, `C8390`, `D35C0`, `1601B0`, `160360`,
`160570`, `164890`; bound in round 77). Round 77 validates:
- `1D5970` pose blend (live support unit; 1CEFB0 three ways, 1D61B0's factor
  in XMM0 and the ECX it returns; the factor in the argument's slot).
- `CDCF0` seated vector (live support unit; BBFF0, 30BD0 twice with the
  UCOMISS/LAHF fallback, 144210; the frame's matrix).
- `69AD0` machine address (live support unit; REPE CMPSW in either
  direction, the translated route reading EDI's word first; 6C3F0).
- `1AFA90` list slots (AI actor and final startup storage units; a jump
  table through canonical_branch).
- `E71A0` unit reaction (live support unit, through the dispatch; E72E0).
- `144910` quaternion matrix (AI frame and scene device constructor units;
  XMM0 to XMM7 as the original leaves them).
- `1D45A0` animation names (live support, AI actor and AI frame units, two
  pins; 1E5810).
- `191130` pool resize (live support unit; 33B590, 1910A0, 191220; REP
  MOVSD/MOVSB either way).
- `BE3B0` object extension (live support unit; 191130; REP STOSD/STOSB).
- `175380` placement repair (live support unit; 175300 twice, B1720, B16C0;
  the tail JMP 1722C0).
Live checks of `15BE80`, `1181F0`, `C8E70`, `C8390`, `D35C0`, `1601B0`,
`160360`, `160570` and `164890` (2026-11-24, round 77): Armory three roles
identical; MP reference vs verify 8/8 identical; live calls 23,090 each
seat transform, object team and channel fades, 15,698 each respawn wait and
team respawn wait, 13,260 score lead, 6,701 object lights and 316 lives
spent, with no mismatch. Round 77's validators passed for nine (bound in
round 78); `144910` left a `degenerate` mutant alive (a norm exactly at the
least value), so its fixture now puts unit quaternions on a least norm of 1
and round 78 re-validates it with `1AF970` behavior tables (AI actor and
final startup storage units; 1AFA90, an eight-byte aligned 0x2F0 frame, REP
STOSD/MOVSD), `1D39C0` animation step (live support unit; 1CEB70, 1E3150,
1D38A0, 1D3930, 1CE950), `111B10` animation change (live support and AI
actor units, two pins; 1D5320, 115E20, 1D4350, 115E90, BC380, 115AF0),
`16BDA0` point blocked (live support unit; 14CDB0, 16BBC0, 16E360, the
object iterator BA970/BA9E0, 16BC80) and `16BBC0` instance blocks (live
support and death cycle units, two pins; 16B810, 145200, 14CDB0).
Deferred: `19AE70` (the stack probe 32A660 under a 0x4568-byte frame).

Live checks of `1D5970`, `CDCF0`, `69AD0`, `1AFA90`, `E71A0`, `1D45A0`,
`191130`, `BE3B0` and `175380` (2026-11-24, round 78): Armory three roles
identical; MP reference vs verify 8/8 identical; live calls 31,898 seated
vector, 26,958 object extension, 20,710 animation names, 16,490 each unit
reaction and pose blend, 16,050 machine address, 9,372 pool resize, 2,880
list slots and 600 placement repair, with no mismatch. Round 78's
validators passed for `144910` (its fixture fixed), `1AF970`, `1D39C0`,
`111B10` and `16BBC0` (bound in round 79). `16BDA0` left `shape-size` and
`kind-mask` alive: its adapter computed the shape offset itself, and the
fixture's kinds stayed below 8; the logic now computes both offsets and
the kinds span 0 to 0x7F. Round 79 re-validates `16BDA0` with `1CEBD0`
channel seek (scene device constructor unit; 1E3150 and 1CE950 through the
dispatch), `185820` ray hit accept (live support unit; 186C10, 1D7530
through the dispatch) and `13B610` cluster visibility (live support unit;
1532A0, 140EC0, 16FD40 through the dispatch; REP STOSD).
Deferred: `20FBB0` and `21F260` (dispatch targets that live in no generated
unit, their stack cleanup unknown here), `CAD60` (tail jump to 106160).

Live checks of `144910`, `1AF970`, `1D39C0`, `111B10` and `16BBC0`
(2026-11-24, round 79): Armory three roles identical; MP reference vs
verify 8/8 identical; live calls 36,031 animation step, 10,279 instance
blocks, 4,835 animation change and 9 behavior tables, with no mismatch
(the quaternion matrix had no live calls in these runs; its validator
stands). Round 79's validators passed for `16BDA0` (7/7 branches, 16
mutants), `1CEBD0`, `185820` and `13B610` (bound in round 80).

Round 80 adds 16- and 8-byte vector accesses to the boundary framework
(`native_tu15_object_tick.hpp`): `Port::read_vector` (as the unit's `v()`,
recorded as four ordered 4-byte reads, the memory contract of
`read_vector`), `read_half`, `store_half` and `store_vector` (two 8-byte
stores, as `vw()`), `Memory::load128`/`load_half`/`store128`/`store_half`,
and verify events carrying up to 16 bytes. The frame misc verification
references pin `_mm_add_ps`/`_mm_mul_ps` to the original's destination
(`native_tu15_packed_sse.hpp`), as `tools/specialize_native_operands.py`
pins the matrix leaves: without instruction callbacks the compiler swapped
a MULPS's operands, so a dual-NaN product took the wrong payload. Round 80
validates `16E510` data array restore (campaign runtime unit; strncpy
32A4E0 through the dispatch, caller-cleaned; BA fill as REP STOSD/STOSB in
either direction), `13DC44` HUD weapon flags (weapon HUD unit; EBP frame;
BCDF0 and 1E7810 through the dispatch, 10B3D0 direct), `1D8B90` body
matrix and `1D9190` body place (scene device constructor unit; aligned
stack transforms; 2E4650 and 2E58F0 direct, 2E4470 and 2E4350 through the
dispatch) and `2E9140` shape ray hit (live support unit; two virtual calls;
the normal rotated by packed SSE). `145560` needs no port: the operand
specializer installs `kernel_145560` in that unit (the census lists it only
because census mode disables the leaf kernels).

Live checks of `16BDA0`, `1CEBD0`, `185820` and `13B610` (2026-11-24, round
80): Armory three roles identical; MP reference vs verify 8/8 identical;
live calls 10,500 cluster visibility, 6,669 channel seek, 4,754 ray hit
accept and 1,158 point blocked, with no mismatch. Round 80's validators
passed for `16E510`, `13DC44` (24 mutants), `1D8B90`, `1D9190` and `2E9140`
(bound in round 81), the first owners with 16-byte vector accesses.

The validator now compares an owner against its translated body with the
same packed-SSE pinning as the verification reference
(`native_frame_misc_replacements.pinned`): unpinned at -O2, GCC swapped a
MULPS in 315190's body, so a dual-NaN product took the wrong payload there
too. The reference generator replays `s.required` children (as
`tools/native_object_subtree_replacements.py` does), so an owner whose child
leaves the unit through the World's required owner binds with a route
`v.required(site,target,false)`. Round 81 validates `315190` body list ray
(live support; each body's shape cast, a packed transpose rotation),
`2F20F0` child agents (map world support; a C++ exception frame through
fs:[0], a stack wrapper shape, the dispatcher's agent table), `1DDEA0`
rigid body build (live support; four direct children with 31 arguments,
REP MOVS in either direction, the shape's release), `168CA1` player weapon
sync (sandbox special; 169C46 through the required owner), `164EF0` round
timer and `164750` players facing (multiplayer engines; scalar SSE).

Live checks of `16E510`, `13DC44`, `1D8B90`, `1D9190` and `2E9140`
(2026-11-24, round 81): Armory three roles identical; MP reference vs
verify 8/8 identical; live calls 28,424 body matrix, 25,143 shape ray hit,
16,278 HUD weapon flags, 6,755 body place and 9 data array restore, with no
mismatch (the first vector-access owners). Round 81's validators passed for
`315190`, `2F20F0`, `1DDEA0` (8/8 branches), `168CA1`, `164EF0` and
`164750` (bound in round 82). Round 82 validates `17BD40` effect element
(death cycle; six direct children, the reciprocal scale by DIVSS), `13B6F0`
cluster visibility update (live support; REP MOVSD copies, REPE CMPSD
comparisons, 0x44 listeners at 44AEEC), `154270` object reach and `E79C0`
weapon trade (combat action; scalar SSE reach and facing, CFC90 hands,
NEG/SBB, XMM5 to XMM7 kept across 11B560) and `15E870` round countdown
(multiplayer engines; CVTSI2SS/CVTTSS2SI, 15DDC0 through the required
owner). `BC200` needs no port: its translated body already opens with
`model_light_source_detail::bridge`.

Live checks of `315190`, `2F20F0`, `1DDEA0`, `168CA1`, `164EF0` and
`164750` (2026-11-24, round 82): Armory three roles identical; MP headlong
and midship 4p identical; the other six MP cases exited 1 in both the
reference and verify sweeps at map load ("Source tag alias has no owned
same-address payload", `src/tags/directory.cpp`), raised by a concurrent
session's uncommitted `src/rendering/path_tracing/lightmap_emission.cpp`
(`cache.tag_payload` on a zero-size shader alias), not by these owners;
those cases are to be re-run once that is fixed. Live calls in the maps
that ran: 2,282 rigid body build, 1,656 player weapon sync, 1,206 round
timer, 648 child agents, 465 body list ray and 357 players facing, every
verify line identical. Round 82's validators passed for `17BD40`,
`13B6F0`, `154270`, `15E870` and `E79C0` (bound in round 83). Round 83
validates `1AE7F0` action candidates (combat action; 0xF0 frame, up to 64
candidates, 1AEA30/1AECE0 direct, BAD60 through the dispatch), `1ADC90`
weapon ranges (combat action; DIVSS/MULSS ranges, primary and secondary
weapons; 106160 stays translated as its direct child) and `1770C0` effect
elements draw (effect particle draw; the element data array walk with
16EA60, the visible cluster bitmap at 557034). Deferred: `E4D30` (the
biped falling damage unit's literal constants are MapPack11 addresses,
mapped by `selected()` for TU1.5, while the harness stubs `selected()` as
identity) and `2F4990` (Havok monitor stream reads RDTSC through the
`timestamp_counter` service, under an SEH frame with a 0x398-byte
in-place array).

Live checks of `17BD40`, `13B6F0`, `154270`, `15E870` and `E79C0`
(2026-11-24, round 83): Armory three roles identical; MP headlong and
midship 4p identical, the other six MP cases again exiting 1 at map load
(the round 83 build compiled `lightmap_emission.cpp` before that session's
fix, which skips zero-size alias shader tags). Live calls: 7,036 effect
element, 5,682 weapon trade, 1,656 cluster visibility update, 1,206 round
countdown and 66 object reach, every verify line identical. Round 83's
validators passed for `1AE7F0` (11 mutants), `1ADC90` (10) and `1770C0`
(10), bound in round 84. Round 84 re-runs the full MP sweep for the
fourteen owners of rounds 82 to 84 on a build with the fix, and validates
`245060` director aim (vehicle director; the aim record's position,
forward and up from the unit's weapon marker (BAD60) or its parent's node
matrix (144BF0) and its transpose, XMM6/XMM7 kept across 11FA50) and
`C7DD0` unit weapon controls (physics live support; the timers at +0x1F5,
+0x1FA and +0x1FB counting down, the stance through 116480/1164D0, weapon
change, trigger and stun actions through E8E10, the grenade through
CE3A0, the zoom with its weapon or global sound through 18C000 scaled by
level / (levels - 1), and each hand's control word to 105500; 25
mutants).

Round 84 (2026-11-24) on a build with that session's fix: Armory three
roles identical and all eight MP cases identical in the reference and
verify sweeps for the fourteen owners of rounds 82 to 84, so rounds 82 and
83 are now fully live-checked. Live calls: 17,932 weapon ranges, 16,895
effect element, 16,464 weapon trade, 6,290 effect elements draw, 5,250
player weapon sync, 5,250 cluster visibility update, 4,800 round timer,
4,800 round countdown, 2,692 rigid body build and 613 players facing.
`live_check.py` keeps only the last eight verify lines, so the rest were
rerun on headlong and midship 4p with only their switches: 648 child
agents, 465 body list ray, 566 action candidates and 66 object reach, all
identical. Every verify line was identical. Validators passed for `245060`
(9 mutants) and `C7DD0` (25), bound in round 85, which validates `113190`
animation busy (physics live support and AI frame; the two compiled
string-id searches as name sets, with the adapter mapping an unlisted
channel animation to the original's epilogue; 15 mutants), `1F8710`
platform carry (physics live support; REP MOVSD rotation copies under the
direction flag, the found byte reloaded from the ESP 1FA1A0 left; 15),
`1618B0` respawn status (multiplayer engines; fifteen exits, each with its
own epilogue; 13) and `17C370` effect follow (physics live support and
death cycle; every child through the dispatch so both units bind; 14).

Round 85 (2026-11-24): `245060` and `C7DD0` live: Armory three roles
identical, all eight MP cases identical, 15,874 director aim and 23,090
unit weapon controls calls, every verify line identical. Validators passed
for `113190` (15 mutants), `1F8710` (15) and `17C370` (14), bound in round
86. `1618B0`'s validator stopped on its adapter having no `enum Branch`
(the exits were its branches); it now names them and validates again in
round 86, with `CD4A0` unit camera position (physics live support, AI
frame and sandbox special; the biped eye height, E18D0's move and two
16C620 rays with the plane test; the seat and head markers through BAD60;
19 mutants), `17EAD0` contrails update (contrail geometry; the frame-rate
loop keeps XMM1 to XMM5 across 17EE10, so its SSE results keep the
registers' upper lanes; 16) and `14D790` point surface (physics live
support, map world support, model render and combat action; the leaf's
references on the plane, their three vertices and 1211C0; 15).

Round 86 (2026-11-24): `113190`, `1F8710` and `17C370` live: Armory
identical, all eight MP cases identical, 23,740 animation busy, 16,490
platform carry and 131,530 effect follow calls, every verify line
identical. Validators passed for `1618B0` (15/15 branches, 13 mutants),
`17EAD0` (16) and `14D790` (15), bound in round 87. `CD4A0`'s
`back-off-order` mutant (swapping MULSS's operands, which differs only in
which of two NaNs survives) survived and became `back-off-scale`; it
validates again in round 87, with three new ports: `1DE8E0` group flood
(physics live support; recursive through its own native port, the pairs
read through the ESI and EDI each child returned; 18 mutants), `1538B0`
item pickup (multiplayer engines; the reach test, the four weapons'
ammunition, grenades and powerups, and the weapon handed over or
requested; 21) and `1700E0` permutation choice (physics live support; the
four-at-a-time listing on the frame, the weight kept in XMM4 across
170930 and 170B40; 17).

Round 87 (2026-11-24): `1618B0`, `17EAD0` and `14D790` live: Armory
identical, all eight MP cases identical, 15,600 respawn status, 5,092
contrails update and 1,865 point surface calls, every verify line
identical. Validators passed for `CD4A0` (12/12 branches, 19 mutants),
`1DE8E0` (11/11, 18), `1538B0` (15/15, 21) and `1700E0` (11/11, 17), bound
in round 88. Round 88 validates six more ports:
- `14D410` object point surface (physics live support, model render and
  combat action; the region's permutation and BSP, the point in the node's
  space through 145200 twice, the part the node names, the leaf's
  references on the plane and their triangle through 243F20 and 1211C0;
  17 mutants).
- `1115D0` unit state change (physics live support; the compiled compare
  tree on the state string id is the adapter's, the states it leads to the
  logic's; the byte counter that throttles 1D6430; 13).
- `1ADF60` aim choice (combat action; the stack probe, 14CDB0's leaf, the
  aim search 1AE090, qsort and the first candidate 1AF3E0 accepts, copied
  by REP MOVSD; 15).
- `1139D0` unit aim enabled (physics live support; two compiled string id
  searches, one through the code's jump table whose two reads it keeps, as
  sets; C9550 and 113C70; 13).
- `15D890` item points (multiplayer engines; weight 1.15M in the census:
  the per-tick share of item points, two IDIVs, the engine's first method,
  the vehicle-away count and the respawn timers scaled by the game's
  setting; 17).
- `D2BD0` rider iterator (physics live support; a leaf walk of the object
  tree for riding units; 10).
Not counted before: `15D890`, `19AE70`, `1115D0`, `1139D0`, `1ADF60` and
`D2BD0` were missing from the earlier plain-candidate list. `2E5760` and
`106160` use x87.

Round 88 (2026-11-24): all six validators passed (`14D410` 14/14
branches, 17 mutants; `1115D0` 9/9, 13; `1ADF60` 6/6, 15; `1139D0` 7/7,
13; `15D890` 15/15, 17; `D2BD0` 5/5, 10). The build failed before the
live check: the `4A7B0` port's first name, `shadow_casters`, reused the
bound `333F0` port's file names and overwrote its untracked files. `333F0`
was restored by replaying its creation commands from the session
transcript; all 40 of its validator mutant texts are present, and its test
gives 8,000 cases with 19/19 branches as recorded. `4A7B0` became
`shadow_record_merge`. Round 89 builds once and live-checks round 88's
owners and the six bound after its validators, then validates `4A7B0`
shadow record merge (shadow frame; a leaf whose exit state is EAX, ECX, the
EDX mask, XMM0 and the last compare; 13 mutants). Staged: `4AC20` shadow
schedule (shadow frame; partition, stale moves, the two sorts through
4B150, the four-at-a-time fade and the growth, the output; 11/11 branches,
16 mutants).

Round 89 (2026-11-24): one build, two live passes, Armory and all eight MP
cases identical in each, every verify line identical: 46,465 unit camera
position, 20,259 unit state change, 17,200 unit aim enabled, 15,574 aim
choice, 10,154 rider iterator, 4,800 item points, 2,728 group flood, 1,242
permutation choice and 162 item pickup calls (object point surface had no
live calls in these maps; its validator stands). `4A7B0`'s validator
passed (6/6 branches, 13 mutants); bound in round 90, which validates
`4AC20` shadow schedule and `1EFD60` action allowed (multiplayer engines,
the census's heaviest remaining owner at 2.05M: the 32-case jump table of
the player actions, each case's own epilogue; the weapon lookups through
EBX, EDI or EBP as each child returned them; 18 mutants).
Not ports: `B8780`, `B87B0`, `179DF0`, `C9070`, `130980` and others in the
census list are already native-headed. Flags for the rest: x87 (76 owners),
16-byte vectors (`1E1010`), tail jumps through the dispatch (`1CE8D0`).

Continuation after round 90 (2026-11-24). The production binder now installs
eight more kernels across nine generated routine bodies. Their translated bodies
remain available for reference and admission checks.

| Entry | Kernel | Branches | Rejected mutations |
|---|---|---:|---:|
| `4AC20` | Shadow record scheduling | 11/11 | 16 |
| `1EFD60` | Multiplayer action eligibility | 7/7 | 18 |
| `1DDBF0` | Object physics-group construction | 29/29 | 20 |
| `CAD60` | Vehicle zoom factor | 7/7 | 14 |
| `1E1010` | Vector normalization in the scene and map-world units | 1/1 | 10 |
| `19AE70` | Player departure roster and statistics remap | 18/18 | 17 |
| `1CE8D0` | Animation fraction and frame-clamp tail dispatch | 5/5 | 17 |
| `E05D0` | Horizontal camera basis | 6/6 | 9 |

The focused CTest cohort passed both partition checks and all eight validators.
Each validator runs 8,000 seeded comparisons, ordered replay, census and
ASan/UBSan. The `19AE70` replay and retained path now sequence the player read
first at `19AF88`, matching fault priority in the physical 32-bit `REPE CMPSD`
probe with either direction flag. Both execution routes for `1CE8D0` and `E05D0`
pin the original scalar multiply destination for distinct NaN payloads. GCC
and Clang passed the targeted checks. The existing native `145560` matrix
kernel continues to own all four authenticated copies. Evidence is under
`build/test-results/native-kernel-continuation-20261124/qualification-final/`.

The disposable production-linked runtime matched all three Armory roles over
180 frames and both Zanzibar roles over 360 ticks at four local players. The
Zanzibar verifier matched 27,504 live calls across all eight kernels. With the
reference switches enabled, those kernels accounted for 1,852,167 translated
instructions. The native census counted zero at those eight entries and
107,448,556 across the same sequence, versus 109,300,919 in the reference run.
The final frame matched in both census runs. The runtime receipt and source
hashes are under `build/test-results/native-kernel-continuation-20261124/runtime/`.

### Native conversion goal batch (2026-11-24)

Four additional kernels now bind by default across seven generated bodies.

| Entry | Kernel | Bound copies | Branches | Rejected mutations |
|---|---|---:|---:|---:|
| `106160` | Weapon magnification | 2 | 8/8 | 15 |
| `1E14F0` | Animation fade start and counter rescale | 3 | 6/6 | 12 |
| `2E56A0` | Relative quaternion product | 1 | 1/1 | 12 |
| `1EE3D0` | Unit motion parameters | 1 | 15/15 | 11 |

Armory matched the frame and trace over 180 frames. Four-player Zanzibar
matched its final frame and verified 8,145 calls across the four kernels
over 360 ticks. These owners went from 408,094 translated instruction
observations to zero. The census recorded 108,729,169 total observations in
the native run and 109,137,923 with the four reference switches enabled.
The linked runtime, qualification, and census ranking receipts are under
`build/test-results/native-kernel-goal-20261124/`. The accounting generator
also prepared 279 aliases, covering 9,527 source-qualified functions across
213 canonical units, and its regression suite passed.

### Particle evaluation and physics pose batch (2026-11-24)

The production binder now installs three more kernels across five generated
bodies. The reference switches continue to exercise the pinned bodies.

| Entry | Kernel | Bound copies | Branches | Rejected mutations |
|---|---|---:|---:|---:|
| `116280` | Keyed marker pose | 1 | 7/7 | 17 |
| `2E4350` | Havok rotation to quaternion | 1 | 5/5 | 9 |
| `24FFE0` | Particle property and modifier evaluation | 3 | 9/9 | 14 |

GCC and Clang passed seeded differential, instruction census, ordered store
replay, and sanitizer checks. The particle property kernel calls the original
authored-curve owner through its regular dispatch. CTest passed both partition
checks, the execution-accounting suite, and all three validators. Receipts
are under `build/test-results/native-kernel-goal-20261124/physics-particle-qualification/`.

A disposable build linked the changed production objects against the Round 90
baseline. Armory matched its final frame and trace over 180 frames. Zanzibar
matched its final frame and verified 72,573 calls over 360 ticks with four
local players. The Zanzibar census went from 76,763 translated instruction
observations at `116280`, 279,962 at `2E4350`, and 2,778,288 at `24FFE0` to
zero at all three. The overall census recorded 106,139,955 observations with
native binding and 109,275,117 with the three reference switches. Runtime
receipts are under
`build/test-results/native-kernel-goal-20261124/physics-particle-runtime/`.

`10DFA0` now uses native object-type notification dispatch in physics live
support and combat action. The adapter preserves the signed type and slot
indices, callback order, and registers returned by each callback. GCC and
Clang agreed across both copies. The tests exercised all five branches and
rejected eleven mutations. Both production units compiled with their regular
flags, and the CTest validator and accounting check passed. A separate
disposable build matched Armory's final frame and trace over 180 frames and
Zanzibar's final frame over 360 ticks with four local players. Zanzibar
verified 35,553 calls and counted zero translated observations at `10DFA0`,
down from 1,654,179 with the reference switch enabled. Evidence is under
`build/test-results/native-kernel-goal-20261124/type-notification-qualification/`
and `build/test-results/native-kernel-goal-20261124/type-notification-runtime/`.

The production `13DE70` authored-function adapter covers null, empty, and invalid
inputs and kinds 0, 1, 6, and 8. Other kinds resume at the selected source
label after the native prologue has published its complete state. GCC and
Clang matched both retained source copies, covering all eleven branches and
rejecting fourteen mutations. The census fixture counted 845 native completions
and 659 resumptions with 35,387 translated instruction callbacks. Live Armory
matched its frame and trace, with 920 completed native calls and 541 resumptions.
Four-player Zanzibar matched the final frame and verified 67,441 calls, of
which 63,036 completed natively. The uncursored Zanzibar census went from
2,046,546 translated observations to 224,839. It retained 20 kind-4, 114
kind-5 and 4,271 shared kind-7/10 entries. The runtime and compiler receipts
are under `build/test-results/native-kernel-goal-20261124/authored-function-runtime/`
and `build/test-results/native-13de70-{gcc,clang}.json`.

The World support search at TU1.5 `3077F0` corresponds to Map Pack `3037F0`
and now binds natively for TU1.5. GCC and Clang each passed 48,000 comparisons
across literal, census, replay, and PC-remapping modes, including all 17
branches and nine rejected mutations. Armory verified 1,486 calls and matched
its final frame and trace. Four-player Zanzibar verified 17,760 calls and
matched its final frame. Its World census dropped from 3,353,515 translated
observations to zero. A probe using the actual legacy scheduler selected World
for all 82 entries exposed by Contact, including this one. Evidence is under
`build/test-results/native-kernel-goal-20261124/world-soa-runtime/`,
`world-soa-support/`, and `world-soa-support-production/`.

World swept-shape support `2E5DB0` now calls the wrapped shape through the
existing virtual dispatch, then selects the sweep endpoint and restores the
vertex feature tag after the two vector stores complete. GCC and Clang each
matched 48,000 comparisons and rejected eight mutations, with sanitizer
checks and verified fault prefixes at the vector halves and tag store.
Armory verified 5,577 calls and matched the frame and trace. Four-player
Zanzibar matched its final frame, verified 21,711 calls, and counted zero
translated observations at `2E5DB0`, down from 830,948. The differential
and runtime receipts are under `build/test-results/native-kernel-goal-20261124/`
in `world-sweep-support/` and `world-swept-support-runtime/`.

World collection filter `1CBE70` now binds natively. GCC and Clang each
passed 311 physical TU1.5 comparisons, 4,134 comparisons against the retained
source, sanitizer checks, and six mutation controls. Armory verified 465 calls
and matched its final frame and trace. Four-player Zanzibar verified 6,364
calls, matched its final frame, and went from 339,182 translated observations
to zero. Receipts are under `build/test-results/native-kernel-goal-20261124/`
in `world-collection-filter/` and `world-collection-filter-runtime/`.

### Authored, particle LOD and MOPP continuations (2026-11-25)

The default `13DE70` binding now covers successful paths for kinds 4, 5,
and 7 and the shared clamp, in addition to the prior native entry and leaf
paths. Powered preprocessing and other unconverted cases retain their
original branches and child dispatch. A 360-tick Zanzibar cohort with the
normal engine cursor recorded 67,840 activations. It reduced entries doing
translated work from 4,804 to 399 and translated statements from 226,679
to 10,650, compared with the previously active prefix. Armory matched its
frame and trace with 5,410 fewer translated statements. The generated aliases
keep all eight authenticated replay helpers separate from the live body.

In `251C80`, the observer distance and LOD scan at `251D00` now runs natively
before resuming at `251E30`. Zanzibar kept the same 5,723 owner activations
and reduced translated statements from 2,114,607 to 562,593. Armory matched
its frame and trace and verified the scan 603 times. GCC and Clang each
passed 12,876 component comparisons, including 5,676 fault prefixes, plus
sanitizer and mutation checks. The private emitter tail at `251E30` also
passed component and syntax checks. Its binding remains pending.

`30AA70` now uses the native prologue in the two authenticated Death and AI
owners. The original dispatcher starts at `30AAA0` after a valid entry.
An invalid entry resumes at `30AE16`. Zanzibar used the native prologue in
all 14,539 Death calls and went from 7,522,689 translated statements to
7,304,604. The reference switch sent those same entries through the retained
prologue. This live cohort exercised the Death owner. The AI owner passed
component and production syntax checks. Both Armory and Zanzibar matched their
reference outputs in the combined build. Runtime and CTest receipts are under
`build/test-results/native-kernel-goal-20261124/continuation-routes-runtime/`
and `continuation-routes-qualification/`.

The follow-up Zanzibar profile assigns 1,240,690 literal observations to the
source interval beginning at the scale tag `30B36A`. It also records 491,148
at the `30AE02` resume block. This profile is under
`build/test-results/native-kernel-goal-20261124/mopp-ray-frontier/`.

The native `1772C0` particle draw entry resolves the element definition and
stages its shape before resuming the original draw or descendant path. It
preserves all six original child call sites and the returned register state.
GCC and Clang each passed 24,000 component comparisons, sanitizer runs, and
six mutation controls. Armory matched its frame and trace and verified 539
calls. Four-player Zanzibar verified all 17,084 entries and matched its
final frame. Direct source accounting reduced statements in the owner from
3,179,885 to 2,359,853. The two subsequent position continuations passed
private differential checks and await production binding. Evidence is under
`build/test-results/native-kernel-goal-20261124/particle-draw-entry-runtime/`
and `particle-draw-frontier/`.

The earlier full-callback Zanzibar diagnostic counted 5,148,917 observations
at `30AA70`.
The private hosted MOPP controller now publishes two ordered 8-byte stores
per vector store and preserves the first half if the second fails. GCC and
Clang passed the hosted event probes. The physical reference suite passed
144 cases, including 120 alignment faults. A six-case prepared runtime-memory
probe matched the retained path's ordered stores, final memory, and ABI. Its
native path took longer in five of six cases. Production binding still needs
runtime qualification and timing. The hosted controller now commits ESP
before a retained PUSH or CALL store, and commits x87 conversion status
before the store but pops only after its observer completes. The hosted and
forced-scoped CTests passed, and the original physical suite passed again.
An isolated 8-byte warm-store experiment reduced the hosted scale fixture's
median from 2,813 ns to 1,004 ns. The retained route took 633 ns in the same
overlay. The hosted path remained slower in five of six fixtures. The
provider change was tested in scratch. Hosted key-base adds at `30B46B` and
`30B4B4` now publish flags before store callbacks. GCC and Clang pass the
fault matrix and reject delayed flag publication. The hosted controller now
defers x87 ownership until a callback or geometry stage needs it. With the
stock provider, the empty and jump fixtures took 92 ns and 102 ns in the
private native path, compared with 141 ns and 185 ns retained. Scale still
took 1,021 ns native versus 666 ns retained with the 8-byte overlay. A
native prologue resumes at the original `30AAA0` dispatcher and
matched both prepared owners, including injected provider and observer
faults. It improved all 13 timing fixtures in each owner. Eight unchanged
i386 executions independently matched the complete state at the scale
entry. The full native controller remains private.
Evidence is under `build/test-results/native-kernel-continuation-20261124/`
in the `mopp-ray-hosted-*` reports.

### Particle location, particle draw position and resident MOPP dispatch (2026-11-25)

The production `251C80` binding now covers entry and forced LOD, the
observer scan, and the emitter tail. The original resolver, allocator and
emitter-update child calls keep their dispatch. Armory ran all 603 entries
without translated statements in the owner. Four-player Zanzibar ran 5,633
of 5,723 entries without translated statements in the owner. Coagulation
ran 4,076 of 4,140. The remaining 154 multiplayer entries exercised the
retained body. Their admission state still needs diagnosis.

The `1772C0` position-copy and axis-offset continuations and the `30AA70`
resident empty and short-jump dispatcher arms now run natively in their
prepared owners. The linked build exercised the MOPP dispatcher in Death.
The AI owner passed component and production syntax checks. The same linked
build also includes the two authenticated `13DE70` kind-10 preprocessing
sites, with their original required callees. Component fixtures exercised
both sites. The three live cohorts had zero powered replay activations.

Incremental live literal counts use the same binary and the normal cursor.
The reference switches restore only the new stages. All three final frames
matched. The 180-frame Armory trace also matched. All 10 focused CTests
passed.

| Cohort | `251C80` reference to native | `1772C0` reference to native | `30AA70` reference to native |
| --- | ---: | ---: | ---: |
| Armory, 180 frames | 53,839 to 0 | 71,605 to 60,418 | 0 to 0 |
| Zanzibar, four local players, 360 ticks | 562,593 to 29,729 | 2,359,853 to 2,026,595 | 7,304,604 to 7,283,202 |
| Coagulation, four local players, 240 ticks | 432,568 to 22,474 | 2,760,508 to 2,462,659 | 1,320,761 to 1,317,503 |

The linked build retired 1,663,751 translated statement observations across
these runs. The linked candidate and raw captures were disposed of. The
small runtime and CTest receipts are under
`build/test-results/native-kernel-goal-20261124/native-frontier-runtime/`
and `build/test-results/native-kernel-goal-20261124/native-frontier-qualification/`.

The next `1772C0` visibility continuation at `177594` to `17764A` keeps
the original `167EF0` and `184690` call boundaries. GCC and Clang each
passed 24,000 component comparisons and 4,500 sanitized comparisons, plus
ordinary and accounted syntax on privately prepared aliases. The unapplied
patch and proof are under
`build/test-results/native-kernel-goal-20261124/particle-draw-frontier/visibility-stage*`.
The staged MOPP scale-byte conversion covers `30B37D` to `30B3AA`. Stock
provider timings saved 54–68 ns for Death and 89–97 ns for AI on scale calls.
Physical reference prefixes and component tests passed. That patch and
proof are under
`build/test-results/native-kernel-continuation-20261124/mopp-ray-scale-translation-*`.

### Particle visibility, emitter transforms and MOPP scale bytes (2026-11-25)

The visibility interval `177594` through `17764A` is now bound in `1772C0`.
The emitter update `250780` now binds its entry and transform publication
through `2508A2`. It keeps the three original children and resumes at
`2508A5` for a transform or `25097B` for emission without one. The
resident MOPP byte-scale stage is also bound in Death and AI. The paired
runtime comparison used a disposable linked binary and switches specific
to these three stages. All 13 focused CTests passed.

| Cohort | `1772C0` reference to native | `250780` reference to native | `30AA70` reference to native |
| --- | ---: | ---: | ---: |
| Armory, 180 frames | 60,418 to 42,295 | 99,547 to 45,880 | 0 to 0 |
| Zanzibar, four local players, 360 ticks | 2,026,595 to 1,359,448 | 1,130,509 to 604,964 | 7,283,202 to 7,012,506 |
| Coagulation, four local players, 240 ticks | 2,462,659 to 1,652,706 | 887,479 to 483,419 | 1,317,503 to 1,268,591 |

All three final frames and Armory's gameplay trace match the same-binary
reference and the previous paired build. These tranches retired 2,798,103
translated statement observations. Zanzibar exercised the native MOPP
scale stage 22,558 times and Coagulation 4,076 times, all in Death. Armory
and Zanzibar replay verified both the visibility and emitter transform
kernels. Runtime and focused test receipts are under
`build/test-results/native-kernel-goal-20261124/native-visibility-scale-runtime/`
and `native-visibility-scale-qualification/`.

The build counted every `251C80` entry refusal. All 90 Zanzibar refusals
and all 64 Coagulation refusals came from the store-observer policy.
Armory admitted all 603 calls. The owned observability contract needs to
be tested against the exact multiplayer observer before expanding this
binding.

Three follow-ups have private proofs and staged, unapplied registration:

- `1772C0` view preparation and selection at `177376` through `177399`
  and `177447` through `177498`, including the next-view entry at `177453`.
  The earlier Zanzibar profile measured 517,502 observations at these
  intervals. GCC and Clang each passed 24,000 component comparisons,
  4,500 sanitizer comparisons, and ordinary and accounted syntax checks.
  The patch and proof are under `particle-draw-frontier/view-preparation-stage*`.
- MOPP opcode resume `30AE02`. The resident stage loads the real opcode,
  attempts the original sentinel write, and preserves the original
  dispatcher and error routes. A refused write resumes the original store
  with the expected EAX and flags. Stock same-binary 64-jump chains saved
  12.0–12.6 ns per resume and unchanged i386 fixtures matched 10 cases.
  The patch and proof are under
  `build/test-results/native-kernel-continuation-20261124/mopp-ray-opcode-resume-*`.
- `13E9A0` control-point lookup has a dedicated required owner. It keeps the
  existing caller dispatch and authenticated legacy dispatch tables.
  GCC and Clang passed 73,600 physical-oracle comparisons, 8,096 sanitizer
  comparisons, and 11,776 linked through the particle-world exports.
  The patch and proof are under `build/test-results/native-13e9a0-control-point-*`.

### Particle view setup, emission, observer admission and MOPP resume (2026-11-25)

The default runtime now binds the `1772C0` view setup and selection,
the shared `250780` emission tail at `25097B`, and the resident `30AE02`
opcode resume in the MOPP dispatcher. The four production routers also
link the dedicated `13E9A0` required owner. Its original-byte and linked
particle API comparisons exercised both success and read faults.

The particle-location and emitter bridges accept the exact borrowed
weapon-effect birth-color collector. The callback receives the original
store preimages and writes in order. Component tests rejected copied,
wrapped, expired, and unqualified observers. The paired reference runs
restored the earlier 90 Zanzibar and 64 Coagulation fallbacks. All 10,466
`251C80` calls across the three default cohorts
returned without reaching a translated statement in that owner.

| Cohort | `1772C0` reference to native | `250780` reference to native | `251C80` reference to native | `30AA70` reference to native |
| --- | ---: | ---: | ---: | ---: |
| Armory, 180 frames | 42,295 to 26,125 | 45,880 to 27,135 | 0 to 0 | 0 to 0 |
| Zanzibar, four local players, 360 ticks | 1,359,448 to 841,946 | 604,964 to 274,397 | 29,729 to 0 | 7,012,506 to 6,521,358 |
| Coagulation, four local players, 240 ticks | 1,652,706 to 1,007,458 | 483,419 to 208,620 | 22,474 to 0 | 1,268,591 to 1,168,719 |

The paired runs retired 2,446,254 translated statement observations. All
three final frames and Armory's gameplay trace matched both the paired
reference and the previous cohort. Armory and Zanzibar also passed ordered
replay for the new particle stages. All 16 focused tests passed. Receipts
are under `build/test-results/native-kernel-goal-20261124/` in
`native-view-resume-emission-runtime/` and `native-view-resume-emission-qualification/`.

The next staged `250780` span covers the remaining orientation interval
`2508A5` through `250976`. With transform and emission enabled, all three
native spans cover the complete routine. The draw-distance stage in
`1772C0` covers `17764E` through `1776D7`. Each compiler passed 24,000
component and 4,500 sanitizer comparisons, including the x87 spill and
genuine `252EC0` child boundary. Their staged proofs are under
`particle-emitter-orientation-2508a5/` and `particle-draw-frontier/distance-stage*`.
The staged `131AC0` campaign fog-resolution tail has both source-pinned
comparisons and a linked public-entry proof under
`build/test-results/native-131ac0-fog-resolution-*`.

### Emitter update closure, particle birth and campaign fog (2026-11-25)

The `250780` orientation continuation at `2508A5` is now native. The
entry, orientation and emission spans cover the whole emitter update.
All 11,268 `250780` entries in the three default workloads completed with
zero translated statements in that owner. The native birth routine prefix
at `250C60` preserves its allocator and resolver calls and resumes at the
original property evaluation or early epilogue. The draw-distance stage in
`1772C0` keeps the original x87 spill and `252EC0` query. Death and AI both
bind the MOPP scale-property tail at `30B40D`, with exact original i386
comparisons and native and forced-reference continuation tests.

| Cohort | `250780` reference to native | `250C60` reference to native | `1772C0` reference to native | `30AA70` reference to native |
| --- | ---: | ---: | ---: | ---: |
| Armory, 180 frames | 27,135 to 0 | 22,540 to 10,764 | 26,125 to 15,565 | 0 to 0 |
| Zanzibar, four local players, 360 ticks | 274,397 to 0 | 1,017,264 to 467,376 | 841,946 to 522,546 | 6,521,358 to 6,250,662 |
| Coagulation, four local players, 240 ticks | 208,620 to 0 | 790,815 to 341,919 | 1,007,458 to 604,812 | 1,168,719 to 1,119,807 |

The campaign fog accumulation and resolution stages now bind in `131AC0`.
The weighted linked fixture exercised both stages and the genuine `1342B0`
child. Armory verified 180 live resolution calls and reduced the owner's
translated statements from 353,160 to 346,860. The live workloads did not
verify weighted accumulation. The MOPP stage ran in the live Death owner.

Across these runs, 2,579,226 translated statement observations were
retired. All three final frames and Armory's gameplay trace matched their
paired references and the prior default outputs. All 21 focused tests
passed. Runtime and component receipts are under
`build/test-results/native-kernel-goal-20261124/native-orientation-birth-fog-runtime/`
and `native-orientation-birth-fog-qualification/`.

The next staged draw changes cover view mask and iteration plus the
recursive descendant return. Both compilers passed 24,000 comparisons and
4,500 sanitizer comparisons per stage. The combined patch is under
`particle-draw-frontier/routing-subtree-stage-staging.patch`. The staged
`250C60` placement span at `250E67` to `251136` passed its independent
component and production syntax checks. The remaining birth interface and
epilogue are in progress. Campaign cluster completion and the entire
`1342B0` child have combined staged and linked proof under
`build/test-results/native-131ac0-fog-cluster-finish-*`. The staged
`30ADE0` MOPP plane comparison has production syntax and unchanged i386
proof under `build/test-results/native-kernel-continuation-20261124/mopp-ray-plane-compare-*`.

### Particle birth placement, draw routing and MOPP plane compare (2026-11-25)

The native `250C60` placement span reaches `251136` and preserves the
property, vector and collision calls. The particle draw `1772C0` now uses
native view mask and iteration paths, plus the recursive descendant stage.
The original descendant call and return ABI remain in use. The MOPP owner
now binds the `30ADE0` plane comparison in Death and AI. Its physical
reference comparisons and production fault tests passed.

The native fog-cluster completion stages at `131FC7`, `132084` and `13208C`
run through the original campaign dispatch. Armory verified 5,940 calls
and reduced `131AC0` from 346,860 to 262,800 translated statements. The
whole `1342B0` patchy-fog child also binds natively. The weighted linked
fixture exercised the genuine child call and matched all 247 ordered stores
across the public campaign call. That fixture covers an input absent from
the bounded live runs.

| Cohort | `250C60` reference to native | `1772C0` reference to native | `30AA70` reference to native |
| --- | ---: | ---: | ---: |
| Armory, 180 frames | 10,764 to 2,024 | 15,565 to 3,168 | 0 to 0 |
| Zanzibar, four local players, 360 ticks | 467,376 to 94,512 | 522,546 to 139,321 | 6,250,662 to 5,755,780 |
| Coagulation, four local players, 240 ticks | 341,919 to 77,154 | 604,812 to 128,561 | 1,119,807 to 1,010,123 |

The paired linked runs retired 2,206,868 translated statement observations.
All three final frames and Armory's gameplay trace matched their references
and the previous default outputs. `251C80` and `250780` kept zero translated
statements across the three cohorts. All 24 focused tests passed. Runtime
and test receipts are under `build/test-results/native-kernel-goal-20261124/`
in `native-placement-cluster-plane-runtime/` and
`native-placement-cluster-plane-qualification/`.

The next `1772C0` patch adds basis construction, local matrix application
and draw submission. The staged normal and accounted aliases compile with
GCC and Clang. All 349 original literal sites map to the 16 pinned replay
scopes, covering the complete source routine. The patch and component proofs
are under `particle-draw-frontier/complete-particle-draw-staging.*`.
The final attachment, notification and epilogue stages of `250C60` also
passed combined production syntax, exact fault tests and ordered store
comparisons with the earlier allocation and placement stages. The inactive
patch is under `particle-birth-interface-25113a/`. Both whole-routine
bindings passed the linked workload check below.

The next MOPP axial slab comparisons and campaign `133B40` classifier and
projection are ready for integration. Proofs are under
`build/test-results/native-kernel-continuation-20261124/mopp-ray-slab-interval-*`
and `build/test-results/native-133b40-fog-plane-projection-*`.

### Particle draw and birth completion (2026-11-25)

The production aliases bind all 349 original sites in `1772C0` and all
430 in `250C60`. Native draw preserves the original submission child calls.
Native birth preserves the ordered attachment, notification and return
effects and uses the typed birth collector. The linked default engine
returned from all 47,320 entries across both routines without entering
their translated bodies. `251C80` and `250780` also stayed at zero
translated statements in these workloads.

| Workload | `1772C0` native returns | `250C60` native returns | Translated statements retired in this batch |
| --- | ---: | ---: | ---: |
| Armory, 180 frames | 539 | 92 | 27,872 |
| Zanzibar, four local players, 360 ticks | 17,084 | 4,296 | 1,297,981 |
| Coagulation, four local players, 240 ticks | 21,802 | 3,507 | 393,700 |

The totals include the `30AA70` MOPP slab comparisons and packed scale
vectors. MOPP fell from 5,755,780 to 4,691,632 translated statements on
Zanzibar and from 1,010,123 to 822,138 on Coagulation with the same route
counts. The `133B40` fog plane classifier and member projection fell from
36,360 to 13,680 statements across 180 Armory entries. The paired runs
matched all three final frame hashes and the Armory gameplay trace, including
the previous defaults. All 29 focused tests passed.

Runtime and focused test receipts are under
`build/test-results/native-kernel-goal-20261124/native-draw-birth-complete-runtime/`
and `build/test-results/native-kernel-goal-20261124/native-draw-birth-complete-qualification/`.
Both launcher selection files still identify the same hashed installed
engine. Owned scratch directories were removed, with only small reports and
logs retained.

Staged changes cover Effect Frame `1778D0` setup and drain, `30B1F9`
MOPP endpoint order, and the remaining `133B40` fog plane transforms and
output. The selected damage-delivery prefix at `D8330` also has a staged
production build binding and pinned reference. GCC and Clang each passed
24,000 release and 4,500 sanitized comparisons and rejected eight source
and operand mutations. These proofs are under
`build/test-results/native-kernel-goal-20261124/damage-update-entry/`.

### Particle-system update, damage entry and fog closure (2026-11-25)

The active Effect Frame `1778D0` binding covers system setup, the location
walk, drain, attachment preparation and recursive updates. The linked
engine returned from all 24,485 measured entries without entering the
translated body. The attachment selection and computed geometry branches
outside these runs still require conversion.

The selected-observation damage owner now binds the `D8330` prefix in the
production damage library. It preserves the real descriptor child and
resumes at the original three destinations. Independent verification matched
96,703 ordered accesses across 7,502 Armory calls and 132,168 across 8,564
Zanzibar calls. The Death and AI owners also bind `30B1F9` MOPP endpoint
ordering and the mirrored slab delta comparisons at `30B264` and `30B2C7`.

| Workload | `1778D0` reference to native | `D8330` reference to native | `30AA70` reference to native | Batch total retired |
| --- | ---: | ---: | ---: | ---: |
| Armory, 180 frames | 35,493 to 0 | 349,466 to 154,606 | 0 to 0 | 243,673 |
| Zanzibar, four local players, 360 ticks | 944,355 to 0 | 925,627 to 656,884 | 4,691,632 to 4,285,597 | 1,619,133 |
| Coagulation, four local players, 240 ticks | 749,534 to 0 | 545,223 to 384,735 | 822,138 to 754,764 | 977,396 |

The matched frames and Armory gameplay trace cover 2,840,202 retired
translated statements in this batch and 4,559,755 across both batches.
The Armory total includes the `133B40` transform and output stages, which
reduced the owner from 13,680 statements to 360. The final `133D8A` call
handoff was enabled after this three-workload build. The current aliases
cover all 492 original sites and retain the genuine `11F7E0` child. A
separate linked proof matched five public fixtures, including an x87
stack-full fault, with zero translated `133B40` statements.

Ten focused tests passed. Four older damage tests skipped because their
reference JSON files are absent. The paired runtime, remaining-PC census
and test reports are under `build/test-results/native-kernel-goal-20261124/`
in `native-particle-system-damage-fog-runtime/` and
`native-particle-system-damage-fog-qualification/`. The full fog-plane
fixture proof is `build/test-results/native-133b40-fog-plane-call-accounted-linked.json`.
The test runners removed the owned scratch directories and retained only
small receipts. Both launcher selections still authenticate the installed
engine.

The staged `D8330` return epilogues preserve the real `DB0A0` notification.
GCC and Clang each passed 24,000 release and 4,500 sanitized comparisons in
literal, census and replay modes. A separate native diagnostic census found
54,463 Armory observations and 96,546 Zanzibar observations in these three
return spans. The staged patch and source proofs are under
`build/test-results/native-kernel-goal-20261124/damage-update-return/`.

### Fog handoff, damage returns and MOPP axis setup (2026-11-25)

The final `133D8A` handoff preserved the genuine `11F7E0` child in the
representative linked engine. All 180 `133B40` Armory entries returned
without entering the translated body. The `132188` projected fog merge
removed another 22,680 parent statements from `131AC0`. Two separate
linked fixtures populated all three merge groups and covered both outcomes
of the genuine optional `1342B0` call.

The three `D8330` return epilogues removed 54,463 translated statements in
Armory, 96,546 in Zanzibar, and 56,859 in Coagulation. The MOPP axis
setup and narrow offsets removed 602,144 in Zanzibar and 140,604 in
Coagulation. All three final frames and Armory's gameplay trace matched.
The paired run retired 973,656 translated statements in total. The
particle-system selection and fixed basis stages are bound, with zero
translated `1778D0` statements in either mode across these three workloads.

Fourteen tests passed and four older damage tests skipped for missing
reference fixtures. The matching runtime and focused reports are under
`build/test-results/native-kernel-goal-20261124/native-return-merge-selection-axis-runtime/`
and `build/test-results/native-kernel-goal-20261124/native-return-merge-selection-axis-qualification/`.
Both launcher selections passed checksum verification after scratch cleanup.

### Complete particle-system update and expanded damage and MOPP coverage (2026-11-25)

The Effect Frame owner `1778D0` now binds all 372 original instruction
sites. The ordinary build validator checks that nine replay definitions
cover exactly the complete original set. In the 900-tick Burial Mounds
run, verification exercised 509 contact bases, 601 velocity bases and
1,110 shared final lane operations. The two geometry switches restored
64,509 translated statements in the reference run. The native engine
returned from all 24,912 calls without entering the translated body, and
the final frame matched.

The `D8330` countdown advance and depletion loops cover 48 more original
sites. The pinned machine instructions at `D8AA1` and `D8AA5` confirmed
the FISTP rounding status. The native helper matched all 24 original i386
integer and x87 status results on GCC and Clang. The Death and AI `30AA70`
owners gained native short and wide slab bounds, plus wide plane setup.

| Workload | `131AC0` reference to native | `D8330` reference to native | `30AA70` reference to native | Batch total retired |
| --- | ---: | ---: | ---: | ---: |
| Armory, 180 frames | 240,120 to 18,180 | 100,143 to 73,711 | 0 to 0 | 248,372 |
| Zanzibar, four local players, 360 ticks | 0 to 0 | 560,338 to 369,755 | 3,683,453 to 2,923,364 | 950,672 |
| Coagulation, four local players, 240 ticks | 0 to 0 | 327,876 to 216,609 | 614,160 to 484,490 | 240,937 |

All three final frames and the Armory gameplay trace matched. This cohort
retired 1,439,981 translated statements. The separate Burial Mounds run
retired another 64,509. Twenty-one focused tests passed and four older
damage tests skipped because their reference JSON is absent. Runtime and
focused reports are under `build/test-results/native-kernel-goal-20261124/`
in `native-particle-system-closure-sections-fog-mopp-runtime/` and
`native-particle-system-closure-sections-fog-mopp-qualification/`.
The runners removed owned scratch files and both launcher selections
passed checksum verification.

The next staged damage depletion gate and notification handoff preserve
the real `DB0A0` call. GCC and Clang each passed 24,000 release and 4,500
sanitized comparisons across the 45 original sites. The pending patch and
proofs are under `build/test-results/native-kernel-goal-20261124/damage-update-notification/`.

### Complete campaign fog parent (2026-11-25)

The active `131AC0` binding covers all 786 original static instruction
sites through 14 authenticated replay definitions. The seven original
child call sites retain their production routes. Six linked public
fixtures exercised bloom, active bloom, patchy fog, environmental fog,
missing sky and uncovered sky. Each matched the reference state and
ordered stores with zero translated parent statements. All eleven
focused fog suites passed.

The linked Armory engine matched the final frame and gameplay trace in
default, forced-reference and verification modes. Default and verify each
returned from all 180 `131AC0` calls without entering the translated body.
The last stages retired 18,180 translated statements. The original
`133A70` cluster child ran 5,940 times and the original `133B40` child ran
180 times in each mode. The linked report is in
`build/test-results/native-kernel-goal-20261124/native-full-fog-armory-runtime/parity.json`.
The source-only validator and linked checks are in
`build/test-results/native-131ac0-fog-whole-validator.json` and
`build/test-results/native-131ac0-fog-whole-linked.json`.

The fog handoff, particle closure and full fog batches, including Burial
Mounds, eliminated 2,496,326 translated statement executions. The test
runners removed owned scratch and both launcher selections passed their
existing checksum checks.

The damage vitality gate at `D85CB` and `D85D9` is staged with the actual
`15B2D0` scale child preserved. GCC and Clang each passed 24,000 release and
4,500 sanitized comparisons. Proofs are under
`build/test-results/native-kernel-goal-20261124/damage-vitality-gate/`.
The `30B0D1` MOPP decreasing-child resume is staged with 144 unchanged
i386 comparisons and tests for faults at either half of its vector writes.
Its reports are under `build/test-results/native-kernel-continuation-20261124/mopp-ray-decreasing-resume-*`.

### Particle drain counts, damage notification and MOPP resume (2026-11-25)

Effect Frame `178240` and `252060` now bind all 24 and 18 original sites.
The outer count preserves the real call to the emitter count. Across
Armory, Zanzibar and Coagulation, all 49,111 entries returned without
entering the translated bodies. Those two owners account for 1,043,660
of the translated statements removed in this cohort.

The `D8330` depletion gate and notification handoff preserve the original
`DB0A0` child. The native vitality and shield gate also retains the
`15B2D0` scale call. Live verification matched the ordered accesses for
both stages. The `30B0D1–30B178` MOPP decreasing-child resume preserves
the real child and the individual fault boundaries of each split store.

| Workload | `178240` and `252060` native returns | `D8330` reference to native | `30AA70` reference to native | Batch total retired |
| --- | ---: | ---: | ---: | ---: |
| Armory, 180 frames | 540 and 539 | 73,711 to 35,097 | 0 to 0 | 61,262 |
| Zanzibar, four local players, 360 ticks | 13,282 and 13,672 | 369,755 to 158,378 | 2,923,364 to 2,857,224 | 850,683 |
| Coagulation, four local players, 240 ticks | 10,663 and 10,415 | 216,609 to 91,925 | 484,490 to 478,824 | 578,196 |

All three final frames and Armory's gameplay trace matched. This cohort
retired 1,490,141 translated statements. The runtime report is under
`build/test-results/native-kernel-goal-20261124/native-damage-notify-vitality-decreasing-runtime/`.
The finished runs removed their scratch paths and both launcher
selections passed checksum verification.

### Particle contact, damage descriptor and MOPP geometry (2026-11-25)

The first `2C2D90` native tranche covers 104 of 401 sites. It handles
contact setup, the linked particle walk, early checks, aging and return.
Zanzibar verification matched 2,676 setup and 4,811 traversal replays.
All 2,676 owner entries completed, and the final frame matched.

The `D8330` descriptor refresh, response flag dispatch and shield refill
and armor inputs now execute through the native bindings. The selected
image has 300 original sites covered by active replay definitions and 16
more sites in the previously native pending-response countdown. The
scope audit identifies the two outstanding spans at `D842C–D84D7` and
`D86F2–D8A05`. The Death and AI MOPP owners also bind `30AE55` plane-split
classification and `30AE75` geometry preparation. Both reference routes
retained ordered provider effects and exact x87 status on their physical
TU1.5 controls.

| Workload | `2C2D90` reference to native | `D8330` reference to native | `30AA70` reference to native | Batch total retired |
| --- | ---: | ---: | ---: | ---: |
| Armory, 180 frames | 0 to 0 | 35,097 to 4,672 | 0 to 0 | 30,425 |
| Zanzibar, four local players, 360 ticks | 683,788 to 252,500 | 158,378 to 28,401 | 2,857,224 to 2,354,197 | 1,064,292 |
| Coagulation, four local players, 240 ticks | 434,318 to 147,791 | 91,925 to 16,704 | 478,824 to 393,704 | 446,868 |

All three final frames and the Armory gameplay trace matched. Both
particle drain counts and the complete campaign fog owners stayed
native in the same runs. The two latest batches retired 3,031,726
translated statements. Thirty-four focused tests passed and four legacy
damage tests skipped because their reference fixtures are missing.
The linked runs, per-PC diagnostic profile and focused tests are under
`build/test-results/native-kernel-goal-20261124/` in
`native-contact-descriptor-geometry-runtime/` and
`native-contact-descriptor-geometry-qualification-final/`. Finished test
runs removed scratch and both launcher selections passed checksum verification.

The standalone `D86F2–D87CC` shield recovery stage preserves three real
child targets. It is staged under `damage-shield-recovery/` with 48 sites
and passing GCC and Clang release and sanitizer proof. The due-response
and response-amount proofs are `build/test-results/native-d8330-due-response-*`
and `build/test-results/native-d8330-response-amount-*`. Particle contact
flag and query stages are staged under `particle-contact-flags/` and
`particle-contact-query/`. The MOPP dispatcher table stage is under
`build/test-results/native-kernel-continuation-20261124/mopp-ray-dispatch-tables-*`.

### Damage update and particle contact closure (2026-11-25)

The selected TU1.5 `D8330` production binding now covers all 545 instruction
addresses. Twelve exact replays cover 530 placements, including the repeated
string observation at `D848D`. The existing native countdown covers the other
16 addresses and retains its diagnostic forwarding. The completed binding
preserves the original eligibility, scale, secondary-response, and notification
calls. The comparison uses the selected observation ABI in the live World route.

The complete particle contact binding covers all 401 addresses in `2C2D90`.
The six stages preserve the collision query, contact transform, notification
variants, indirect methods, and loop return. GCC and Clang checked the exact
site partition, ordered memory access and fault prefixes. The source audit for
both owners is in `native-damage-particle-closure-object-motion-runtime/static-closure.json`
under `build/test-results/native-kernel-goal-20261124/`.

The first paired cohort activated particle contact flags and query, damage
due response, shield recovery and amounts, and the MOPP cache-key copy. It
retired 529,009 translated statements across Armory, Zanzibar and Coagulation.
All final frames and the Armory trace matched. The damage update returned
natively across all 21,233 entries in the three workloads, and Zanzibar particle
contact dropped from 252,500 to 26,888 translated statements. The MOPP key copy
removed 107,214 in Zanzibar and 16,176 in Coagulation. The physical tables
test also revealed the initial direct-page lookup needed to accept separately
mounted opcode and target table regions in the live provider. These results are
in `native-contact-response-dispatch-runtime/` and
`native-contact-response-dispatch-qualification/`.

The `B9460` object relocation worker preserves the ordered position and
orientation stores, bounds tests, four genuine local children and the required
`BF050` node rebuild. Its focused validation covered all 13 branches and
rejected 11 mutations.
The link regression exposed non-void replay helpers with qualified return types
being emitted as non-inline definitions in every translation partition. The
splitter and its multi-object linkage test now cover those helpers.

| Workload | Completed `2C2D90` | Native `B9460` | `30AA70` with sparse table lookup | Final batch retired |
| --- | ---: | ---: | ---: | ---: |
| Armory, 180 frames | 0 to 0 | 99,697 to 0 | 0 to 0 | 99,697 |
| Zanzibar, four local players, 360 ticks | 26,888 to 0 | 964,017 to 0 | 2,246,983 to 1,972,331 | 1,265,557 |
| Coagulation, four local players, 240 ticks | 17,561 to 0 | 386,964 to 0 | 377,528 to 324,310 | 457,743 |

All three final frames and the Armory trace matched. Across the final runs,
`D8330` completed 21,233 calls, `2C2D90` completed 4,544, and `B9460`
completed 15,785 with zero translated statements. Zanzibar verification also
replayed 239 calls of each of the final two particle-contact stages and every
`B9460` call. The final secondary damage response was covered by the pinned
reference fixtures. The linked comparison is under
`native-damage-particle-closure-object-motion-runtime-relink/`.

The isolated `30AA70` normal-cursor probe attributed the entire collision
delta to `30AAA0` and `30AAA7`, with 137,326 executions of each in Zanzibar
and 26,609 in Coagulation. The decreasing clips still retained their original
paths because their constants also occupy sparse read-only regions. The
Zanzibar profile measured 164,888 statements in the two clips and 798,974
in the two slab delta regions. Those results are under
`native-mopp-sparse-dispatch-pc-runtime-final/`.

Together the two batches removed 2,352,006 translated statements. The final
focused suite passed 49 tests with four skips for missing legacy fixtures.
The sparse lookup and partition regressions also passed. The owned scratch
directories were removed and both launcher selection checksums matched. The
combined counts and cleanup are in
`native-damage-particle-closure-object-motion-runtime-relink/combined-proof.json`.

The current Linux Release File API inventory resolves 177 production targets
and 209 instruction-source units, including 180 generated units. The bounded
receipt records every selected source/alias and hashes the complete graph,
which is larger than the retained-report limit. The full configured alias
inventory separately identified 9,589 source-qualified functions across 280
variants and reported no canonical source drift. These inventories establish
the configured scope for a broader runtime census. They are in
`native-engine-production-inventory-bounded-20261125/` and
`native-engine-accounting-inventory-20261125/`.

### Sparse MOPP collision paths and particle locations (2026-11-25)

The `30AA70` collision traversal now uses native decreasing clips, slab delta
and decreasing resume on the production sparse constant regions. The adapter
borrows each operand at its authored width and preserves the original fault
continuation when a region refuses a borrow. Both mirrored slab paths keep
the original x87 spill before the epsilon read. The scale-input preamble at
`30B36A` also runs natively, with the first two bytes and endpoint consumed
before the spill and the final byte fetched afterward so overlapping memory
preserves its original behavior. GCC and Clang passed 1,536 comparisons per
profile for the scale inputs. On the stock memory provider its median dropped
from 36.7 to 19.2 ns for resident memory and from 39.0 to 20.7 ns for sparse
regions.

| Workload | Previous normal path | Current normal path | Translated executions removed |
| --- | ---: | ---: | ---: |
| Zanzibar, four local players, 360 ticks | 1,972,331 | 638,087 | 1,334,244 |
| Coagulation, four local players, 240 ticks | 324,310 | 105,940 | 218,370 |

Both final frames matched the previous normal and paired reference frames.
Every literal execution in the four converted regions was eliminated in
both workloads. A separate rollback deliberately disables all of the old
decreasing-resume bindings as well, which accounts for the higher rollback
totals. The exact per-PC data is under
`build/test-results/native-kernel-goal-20261124/native-mopp-sparse-branches-pc-runtime-20261125/`.

The `17BB10` location update now has native coverage at all 167 addresses.
The location preparation at `178110` covers 93 addresses in each of its two
production copies and preserves each copy's direct or dispatched child
routes. The `2F88D0` collision pair covers 187 addresses while retaining the
direct `309150`, seven World dispatch boundaries, and the actual timestamp
service. Its replay lives in the shared translation partition prefix.
The `252480` velocity-property prefix and shared return cover 65 of 579
sites, with the nine original mode bodies and reciprocal-estimate service
still in place. The focused qualification and partition checks are in
`native-sparse-mopp-particle-location-collision-qualification/` and
`native-scale-velocity-and-partition-qualification-final/`.

The frozen Release engine linked and passed ten live cases. Armory matched
the reference frame and gameplay trace, and four-player Zanzibar and
Coagulation matched the reference frames. One-player Zanzibar and
four-player Burial Mounds extended default-path accounting. Across the
five default workloads, the three fully converted routines returned from
50,790 calls with zero translated instructions. That includes 137 calls
to the Effect Frame copy of `178110` in Burial Mounds. Zanzibar verify
compared the exact order of 582,930 accesses in 7,509 collision pairs.

The paired runs measured 3,174,630 fewer translated executions across
the particle locations, velocity-property common paths and collision
pairs. The two MOPP comparisons above bring the total to 4,727,244 for
this batch. The reports and authenticated residual queue are under
`build/test-results/native-kernel-goal-20261124/full-accounted-particle-collision-final-20261125/`.
The build and live scratch directories were removed after qualification.

### Particle velocity, collision cache, and contrail output (2026-11-25)

The `252480` velocity routine now binds all 579 original instruction
sites, including the selector, modes 0–8, and the alternate target. The
authored curve and random-service calls keep their original routes. The
World `309060` cache initializer and `30A1E0` quantized AABB initializer
retain their real children. The cache also has a distinct native Contact
implementation for both retained image layouts, including the original Map
Pack instruction service. Map Pack and direct Contact were qualified with
component fixtures. The runtime campaign and multiplayer cases use TU1.5.

The shared `30AA70` traversal now uses native return handling, collector
arguments and results, recursive arguments, and the common plane-offset
tail. Component qualification passed the 15 registered cases after
updating the World fixture to check the new independent Contact route.

The frozen engine passed 12 runtime cases covering Armory, one- and
four-player Zanzibar, four-player Coagulation, and four-player Burial
Mounds. All five default results matched the preceding engine and the
paired reference outputs. The particle velocity, World collision cache,
and quantizer recorded zero translated instructions across their 48,546
default calls. The MOPP stages and those three routines removed 4,612,845
translated executions compared with the previous normal run. The retained
accounting receipt is `full-accounted-velocity-cache-traversal-20261125/cohort.json`
under `build/test-results/native-kernel-goal-20261124/`.

The `42CE0` contrail draw owner now prepares and appends each vertex pair,
clamps its fade, and packs its color natively. The genuine `42C40` view
fade follows the original stack call boundary. The 229 pinned geometry
cases matched their GP, SSE, flags, and output memory in both runs, and
7,126 component comparisons per GCC and Clang build profile included
3,030 injected access faults. The runtime overlay used the actual draw
caller and the original/reference path in the same linked binary.

| Zanzibar workload | Reference `42CE0` | Native `42CE0` | Frame |
| --- | ---: | ---: | --- |
| Four local players, 360 ticks | 4,218,430 | 3,394,782 | `8c8d413929aed299` |
| One local player, 360 ticks | 1,037,017 | 835,269 | `ecfb30eef7d0f269` |

The exact fixture, component and live counts are in
`contrail-vertex-emission-{reference,boundaries,live}-20261125/` under
`build/test-results/native-kernel-goal-20261124/`.

### Armory script offsets, particle lens, and stencil light shape (2026-11-25)

The `2AA6D0` script expression pass now rebases the loaded string offsets
and walks the active datum table natively. It still calls the original
`16EA60` provider. GCC and Clang matched the pinned body in 8,043
comparisons per build and observer profile, including 7,275 injected
access faults. The live Armory run drops its 241,776 translated
instructions to zero on the one startup call.

The `174BF0` particle observer lens uses its native transform and keeps
the original x87 stack effects. Its pinned prepared FPTAN helper now
declares the AX early clobber before the original conditional store.
The pStencil `C3AB0` caller supplies a typed written-byte collector and
now admits the native light-shape implementation. The `2F8B60` convex
contact prefix also runs natively up to its real transform or cache
removal call, with the actual timestamp service preserved.

| Armory owner | Calls | Forced reference executions | Default translated executions |
| --- | ---: | ---: | ---: |
| `2AA6D0` script offsets | 1 | 241,776 | 0 |
| `174BF0` observer lens | 180 | 64,440 | 0 |
| `C3AB0` stencil light shape | 1,803 | 302,904 | 0 |
| `2F8B60` convex contact | 2,619 | 247,244 | 118,364 |

The previous normal `C3AB0` route executed 241,920 translated
instructions. The remaining 60,984 in its forced reference represent
the calls that already had a native route. The linked Armory cases
matched frame `bb29686dff025902` and trace `9891936e0c24`. The accounting
receipt is under `armory-native-lens-shape-contact-script-20261125/`.
The verify run matched all 180 observer lenses, 100,521 ordered accesses
in the convex-contact prefix, and 48,988 ordered accesses in the script
rebase. The normal and accounted builds both recovered all 2,026 Live
Support bodies across the 32 production partitions.

The Effect Frame `2C40D0` shape iterator also runs natively. It calls the
real `2C2AD0` motion owner and reads the live shape count again after
each child. The linked reference, default, and verify runs matched
full frame hashes on Zanzibar and Burial Mounds. Across both default runs
all 19,089 shape-iterator calls executed zero translated statements, down
from 577,056, and all 22,242 motion calls remained present. The exact
call and replay evidence is in `particle-physics-shapes-2c40d0/live/`.

The World contact-cache update at actual `30CD00` (canonical `309210`)
now uses its native implementation. Zanzibar four-player reference,
default, and verify matched the full frame hash and the previous
qualified engine. All 4,427 default cache calls recorded zero translated
instructions, down from 545,645. The original transform `2E4690` ran
15,575 times and the original reducer `30CAA0` ran 442 times in every
role. Verification checked 349,220 ordered accesses, including 98,547
stores. `build/test-results/native-30cd00-contact-cache-update-runtime.json`
contains the linked qualification and scratch asset relocation details.

World's position transform `2E4690` (canonical `2E0BA0`) now uses the
native geometry math with the production memory read and store order.
The World collision-cache image fixtures and all four composed CTests
passed. The paired Zanzibar four-player run matched its full reference
frame, with zero translated instructions across 15,575 transforms.
All 4,427 `30CD00` calls also ran natively in both roles. The native
transform retired 404,950 translated instruction executions. The runtime
receipt is `build/test-results/native-2e4690-world-position-transform-runtime.json`.

Six `30AA70` axis byte-node variants now use native arithmetic before and
between their original memory boundaries. Component qualification covered
24,576 hosted cases, 600 write-guard comparisons, and 144 unchanged
i386 cases. The one-player Zanzibar reference reproduced the frozen
3,972,910 translated executions in `30AA70`. The native run dropped to
3,962,293 with the same frame, 13,566 traversal calls, and identical counts
at every other instruction site. The surviving scalar stores identify
where to investigate provider admission for this workload. The per-PC
receipt is in `build/test-results/native-kernel-continuation-20261124/`
under `mopp-ray-zanzibar-1p-pc/zanzibar-1p-paired-current.json`.

The `30ADE0` plane comparison preserves the real provider write and
rechecks admission after its callbacks. It borrows both comparison
operands from the current frame, including sparse ordinary storage. The
three registered CTests, 576 hosted provider comparisons, and 96 additional
physical i386 cases passed. One-player Zanzibar kept all 13,566 traversal
calls and the same frame. The scoped `30AA70` count fell from 3,962,293 to
3,579,474 and every instruction outside the targeted range kept its count.
The exact paired receipt is `mopp-ray-zanzibar-1p-pc/zanzibar-1p-plane-provider.json`.

The script-offset admission now checks each resolved operand and the
required-owner policy even when an instruction callback starts empty.
The final GCC and Clang runs reject operand remapping and unqualified
providers. Linked Armory again matches the original frame and trace with
zero translated `2AA6D0` executions and 48,988 verified ordered accesses.

### Contrail geometry and MOPP provider continuations (2026-11-25)

The `42C40` view fade and its local `17F8A0` transition curve now enter
native math from the production contrail presenter. The original curve and
CRT remainder calls keep their stack boundaries. Both ports matched the
physical TU1.5 fixtures and the GCC and Clang ordered-access, fault, and
late-observer checks. The linked Zanzibar reference and native pairs kept
the full frame hashes and eliminated 693,508 view-fade and 674,536
transition-curve translated executions across one and four local players.
Both routines reached zero translated executions in their native roles.
The paired receipts are `contrail-view-fade-live-20261125/proof.json` and
`contrail-transition-curve-live-20261125/proof.json` under
`build/test-results/native-kernel-goal-20261124/`.

The `42CE0` point sampler now resolves the authored sample and prepares
its interpolated channels natively. Both paths preserve scalar SSE operand
order, including NaN payloads. The physical fixtures matched, and each GCC
and Clang release and sanitizer profile passed 4,096 state comparisons and
2,586 injected memory faults. The separate `17F3D0` point-update port keeps
all six genuine call edges. Each optimized compiler profile matched 1,309
cases with 1,048 injected stops and 431,380 ordered access, observer, and
child events. The two Zanzibar frame pairs preserved those outputs and the
measured effect-child counts. `42CE0` retained 2,746,242 four-player and
676,227 one-player translated executions after sampling retired 807,582.
All 1,823 point updates ran natively, retiring another 788,465 executions.
The paired receipt and the remaining counts by instruction address are
in `contrail-point-sample-and-update-live-20261125/proof.json` and
`contrail-residual-per-pc-20261125/proof.json` under the same results root.

The camera-facing orientation at `432BD–43541` now constructs the strip
directions, offsets, and optional face normal natively. Both near-zero
normalization paths passed the targeted GCC and Clang suite with full
register and floating-point packets at each access boundary. The physical
geometry fixture matched and retired 87,090 reference statements. The two
Zanzibar pairs removed 1,787,792 executions and left all counts outside
the converted branch unchanged. The `42CE0` residual fell to 1,311,912
four-player and 322,765 one-player executions with the same final frames.
The exact per-address receipt is `contrail-camera-facing-live-20261125/proof.json`
under the same results root.

Four `30AA70` provider continuations now run their word-order, slab, and
interval calculations natively after the original guarded writes. The
Zanzibar one-player comparison kept all 13,566 traversal calls, the full
frame hash, and the count of every instruction outside the four spans.
The translated total fell from 3,579,474 to 2,705,652. Both the Death and
AI production partitions compiled with their 896 diagnostic fallback
sites. The paired per-address receipt is
`build/test-results/native-kernel-continuation-20261125/mopp-provider-continuations-live/zanzibar-1p-mopp-provider-continuations.json`.

The `30B385–30B432` scale setup now combines native coordinate
translation, packed ray scaling, and scalar updates around the real
guarded stores. The next one-player Zanzibar pair reproduced the previous
reference count at every address and kept the full frame hash and all
13,566 traversal calls. All 41 exercised scale addresses reached zero,
retiring 864,690 translated executions and leaving 1,840,962 in the
traversal. All 15 focused Release, sanitizer, and separate rollback tests
passed. The paired receipt is
`build/test-results/native-kernel-continuation-20261125/mopp-scale-provider-live/zanzibar-1p-mopp-scale-provider.json`.

Three independently reversible MOPP continuations now handle the
axis-plane setup, short slab bounds, and endpoint spills around their
original provider writes. Sixteen focused checks passed, including the
prior endpoint-comparison rollback with native endpoint spills. The
paired one-player Zanzibar run preserved the full frame, 13,566 traversal
calls, and all untargeted counts. It eliminated 798,560 translated
executions from 22 addresses and left 1,042,402 in `30AA70`. The current
concentrated residuals are wide-plane setup `30AD52–30AD99` and geometry
preparation `30AE96–30AEC3`. The per-address receipt is
`build/test-results/native-kernel-continuation-20261125/mopp-slab-plane-provider-live/zanzibar-1p-mopp-slab-plane-provider.json`.

Vehicle Math `331ECB` (canonical `32E35B`) now classifies its two x87
operands natively and dispatches through the original indirect tail table.
The live World and Draw providers use the authenticated TU1.5 instruction
remap. GCC and Clang differential and sanitizer checks passed, along with
the managed vehicle CTest and the original XBE check of all 45 static
sites. The Armory and four-player Zanzibar pairs recorded zero translated
statements across 17,357 classifier calls and retired 694,280 executions.
Both full frames, the Armory campaign trace, and the sibling Math rows
matched their references. The evidence is in
`build/test-results/native-331ecb-vehicle-x87-dispatch-runtime.json`.

The weapon-effect copy of quaternion matrix `144910` now uses native
normalization, products, and matrix writes. It retains the original
memory and stack boundaries and provides an independent
`HALO2_REFERENCE_WEAPON_MARKER_QUATERNION` rollback. The direct weapon
dispatch and composed marker graph CTests passed. The authenticated i386
test covered all 77 original sites, both normalization branches, and 388
injected access stops. It passed under GCC, Clang, and ASan/UBSan. Both
Zanzibar pairs matched the full frames and neighboring marker accounting
rows. All 21,938 quaternion calls ran with zero translated statements,
retiring 1,667,288 executions. That comparison is in
`build/test-results/native-kernel-continuation-20261125/weapon-marker-quaternion-live/proof.json`.

The ten scopes removed 9,650,523 translated executions across these
paired runs. The batch receipt records the scope totals, remaining
`42CE0` counts, and verified scratch cleanup. Both launcher selections
still resolve to the original selected build and checksum.
`build/test-results/native-kernel-continuation-20261125/native-runtime-qualification-20261125.json`

### Contrail draw preparation and wheel offsets (2026-11-25)

The wheel-relative position stage at `20E414–20E479` (canonical
`209B14–209B79`) now uses native coordinate subtraction and writes. It
rejoins the original cross-product path at `20E481`. GCC, Clang, and
ASan/UBSan matched the register and access boundaries, including injected
provider faults and observer changes. The paired four-player Zanzibar
and Coagulation runs exercised 1,164 native wheel visits and removed
22,116 translated executions. Both full frames and the surrounding
vehicle accounting matched. The shared normal and accounted source
aliases have the same hashes as the tested CMake and runtime aliases.
The linked results are in
`build/test-results/native-20e414-vehicle-wheel-offset-runtime.json`.

The `42EAB–42FC3` adjacent sample now blends the authored segment and
handles optional width scaling natively. At `42FC4–4307F`, the object tint
uses native argument preparation and channel products around the genuine
`BCD80` call. The tint rechecks the draw provider on return. Both scopes
passed the physical geometry fixtures and GCC and Clang fault checks.
The paired one- and four-player Zanzibar runs removed 754,331 adjacent
sample and 569,667 tint executions. The original color child ran 14,175
times across the two workloads. All other per-address counts and both
frames matched the paired references. The receipt is
`build/test-results/native-kernel-goal-20261124/contrail-adjacent-sample-and-object-tint-live-20261125/proof.json`.

The `43080–430C1` orientation setup now scales the width, writes both
texture-coordinate pairs, and validates the authored mode natively. The
original `430C7` table read and dispatch remain at their original bound
site. Independent checks exercised all five modes, out-of-range modes,
altered table entries, and access faults. The paired Zanzibar runs removed
195,832 executions. The remaining `42CE0` totals were 92,756 four-player
and 22,091 one-player, including the original object color, view fade, and
orientation dispatch boundaries. Both full frames and all other counts
matched. The per-address receipt is
`build/test-results/native-kernel-goal-20261124/contrail-orientation-setup-live-20261125/proof.json`.

The `30AD52–30AD99` MOPP wide-plane setup and `30AE96–30AEC3` geometry
preparation now run natively around their guarded stores. The previous
one-player Zanzibar MOPP baseline was reproduced at every address. The
new native run kept the full frame hash and 13,566 traversal calls, and
eliminated 459,597 executions across 34 newly native sites. The remaining
`30AA70` count in this workload was 582,805. Its receipt is
`build/test-results/native-kernel-continuation-20261125/mopp-wide-geometry-provider-live/zanzibar-1p-mopp-wide-geometry-provider.json`.

These additional scopes removed 2,001,543 translated executions, bringing
the two checkpoints to 11,652,066 across their paired cases. The follow-up
receipt records the remaining contrail sites, launcher checksums, and
scratch cleanup.
`build/test-results/native-kernel-continuation-20261125/native-runtime-qualification-followup-20261125.json`

### Contrail draw coverage, vehicle cross product, and MOPP shortening (2026-11-25)

The `42CE0` draw frame now opens, handles empty chains, clears the head
and tail alpha where requested, and returns with the original `RET 12`
contract natively. The `BCD80` RGB source uses the existing model-light
channel arithmetic with a live frame adapter that preserves saved EBX,
interleaved RGB reads and writes, flags, and fault state. The original
i386 model-light test and all four ordered BCD80 compiler profiles passed.
The Zanzibar pairs removed 70,544 draw-frame and 340,200 object-color
executions. All 14,175 `BCD80` calls took the native path. Both full frames
and the counts at the two original calls and orientation dispatch matched.
The live receipt is
`build/test-results/native-kernel-closure-20261125/contrail-color-and-draw-frame-live/proof.json`.

Planar orientation modes 0, 1, and 2 now use native strip math through
their next-point, predecessor, near-zero, and disabled-normal paths.
Mode 3 keeps its original table-selected exit. The physical geometry
fixture and GCC and Clang access-order checks passed. Across all 229
physical geometry cases, `42CE0` produced only the genuine table read at
`430C7` and the call to view fade at `43573`. The associated object is
absent in those fixtures. The live Zanzibar pairs also exercised the
original `4303D` object-color call. The full fixture ledger is
`build/test-results/native-42ce0-draw-closure-original-per-pc.json`.

The cross-product stage `20E481–20E4EF` (canonical `209B81–209BEF`) now
runs natively after the native wheel offset. The two four-player
Zanzibar and Coagulation runs removed 26,772 translated executions across
1,164 visits. Both full frames and sibling vehicle accounting matched.
The original XBE, GCC and Clang checks, sanitizers, and both wheel CTests
passed. The receipt is
`build/test-results/native-20e481-vehicle-wheel-cross-product-runtime.json`.

The decreasing-ray shortening, recursive argument setup, and key advance
now use native continuations around their original stores and call edges.
One-player Zanzibar kept the full frame and 13,566 traversal calls and
removed 245,484 executions from 38 targeted addresses, leaving 337,321
in `30AA70`. All other address counts matched. Both production layouts
compiled and all 15 focused tests passed. The receipt is
`build/test-results/native-kernel-continuation-20261125/mopp-shortening-arguments-provider-live/zanzibar-1p-mopp-shortening-arguments-provider.json`.

Weapon marker emission `1E1200` now handles marker selection, writes,
transform preparation, and loop advance natively. It calls the original
quaternion and transform providers at their original stack boundaries and
rechecks tracing and FP state after both calls. The physical reference
fixture passed all 181 cases under GCC, Clang, and ASan/UBSan, including
late tracing after each child and 199 unavailable-owner stops per profile.
The vehicle bridge's scoped cursor checked all 106 canonical-to-TU1.5 PC
identities against the original image. All 20,038 marker emission calls
in paired one- and four-player Zanzibar took the zero-literal path and
removed 1,981,828 translated executions. The full frames and both math
children's accounting matched. The receipt is
`build/test-results/native-kernel-closure-20261125/weapon-marker-emission-vehicle-live/proof.json`.

The contrail `13A070` bitmap selector now resolves contiguous and sparse
sequences natively, preserving both signed divisions and `RET 4`.
Physical i386 checks covered all 46 original sites in 192 cases. GCC and
Clang matched the ordered fault prefixes under release and sanitizers.
The two Zanzibar pairs retired 73,328 executions across 4,583 calls.
Frames and all three original `42CE0` boundary counts matched.
`build/test-results/native-13a070-bitmap-selector-live.json` records the
exact counts.

The `30AA70` wide slab and collector argument setup now use native paths
around their genuine owner dispatches. The next one-player Zanzibar pair
removed another 108,649 executions across 38 targeted sites. Its 13,566
calls, full frame, and all other address counts matched the rollback.
The remaining translated count in this workload is 228,672. See
`build/test-results/native-kernel-continuation-20261125/mopp-collector-wide-slab-provider-live/zanzibar-1p-mopp-collector-wide-slab-provider.json`.

This batch removed 2,846,805 translated executions across the paired
runtime scopes. The batch receipt records the original contrail edges,
qualified runtime paths, launcher checksums, and scratch cleanup.
`build/test-results/native-kernel-closure-20261125/native-runtime-batch-20261125.json`

### Weapon marker matrices, contrail launch, wheel response, and MOPP traversal (2026-11-25)

Weapon marker matrix selection `BAD60` is native in the Effect dispatcher
and the vehicle composition. The port preserves the three original child
calls, default matrix stores, direction-sensitive copy, reflection, and
both `RET 12` paths. Across four-player Zanzibar and Coagulation, all
27,298 calls finished without translated statements, removing 1,869,780
executions. Both full frames, the marker parent, the emission helper, and
the math child counts matched. The 505 physical cases, 389 ordered fault
prefixes, and 290 reopenings of instruction traces passed under GCC,
Clang, and sanitizers. The runtime receipt is
`build/test-results/native-kernel-matrix-20261125/marker-matrix-vehicle-frozen-cohort/proof.json`.

Effect location iterator `17DCE0` now advances the cursor before resolving
the node, preserves the real recursive frame and return stack, and resumes
at the original instruction when a memory callback opens tracing. All
46,737 calls in the two four-player pairs returned with zero translated
statements, removing 1,155,329 executions. Both full frames and dispatcher
sibling counts matched. The 156 unchanged original cases, 196,608
node/mode comparisons, and the late trace regression passed in the GCC
release and Clang sanitizer builds. The receipt is
`build/test-results/native-effect-location-iterator-20261125/final-live/proof.json`.

The `219330` contrail launch path builds its frame and prepares both
authored lookup calls natively. It keeps the original `2193C0→219E40`
and `2193D6→219E00` calls. The one- and four-player Zanzibar pairs
removed 432,328 translated executions across 4,040 completed effects.
Both full frames, the child counts, and every address outside the port
matched. The 414-case physical frame fixture, optimized GCC and Clang
comparisons, and ASan/UBSan passed. The receipt is
`build/test-results/native-219330-effect-launch-live.json`.

The projection and shared status return now run natively around
the original `219884→11E600` call. The same Zanzibar pairs removed an
additional 107,544 executions. Three original boundary sites account
for the remaining 12,120 observations across 4,040 effects. The
allocation continuation remains available for its original route.
The receipt is `build/test-results/native-219330-effect-projection-live.json`.

The `219E00` tagged lookup now resolves the signed tag instance and
prepares the real `219E32→219E40` child and original `RET 8` natively.
It removed 62,336 executions across 4,040 calls with identical full
frames and surrounding owner counts. All 17 original sites were checked
in 112 physical i386 cases, including negative tag IDs and NONE.
The `219E40` owner remains a separate conversion target. The receipt is
`build/test-results/native-219e00-effect-tagged-lookup-live.json`.

The `20E4F4–20E6BE` wheel force stage now clamps and prepares the force
for the genuine `185670` owner. Zanzibar and Coagulation removed 110,305
translated executions across 1,164 native visits with identical frames
and sibling counts. The original image and GCC/Clang comparisons cover
all four bypass routes and the genuine child boundary. The receipt is
`build/test-results/native-20e4f4-vehicle-wheel-force-runtime.json`.

The `20E6C3–20E844` response now runs natively at all 1,164 stage visits
in the same two workloads. It removed another 72,790 translated
executions with matching full frames and sibling motion counts.
The original image, both compiler and sanitizer profiles, and all four
wheel checks passed. The accepted-wheel x87 route at `20E84A–20E8E0`
and the common output and torque loop at `20E91F–20EA26` still execute
translated statements. The receipt is
`build/test-results/native-20e6c3-vehicle-wheel-response-runtime.json`.

The `30AA70` MOPP axis-byte staging, increasing-ray recursion and resume,
and key-field copy are native in both Death and AI. One-player Zanzibar
removed 107,532 executions from 68 addresses with the same frame and
13,566 calls. All other address counts matched. Fifteen focused tests
and 1,440 directed axis comparisons passed. The receipt is
`build/test-results/native-kernel-continuation-20261125/mopp-byte-node-increasing-resume-provider-live/zanzibar-1p-mopp-byte-node-increasing-resume-provider.json`.

The two slab-ratio branches and cached offset-key node remove another
54,639 executions from 42 addresses in the same Zanzibar workload.
The frame, all 13,566 calls, and all other address counts matched. Both
production layouts compiled and ten focused checks passed. The `30AA70`
count is now 66,501, including two-byte split nodes, shortening, and
terminal returns. The receipt is
`build/test-results/native-kernel-continuation-20261125/mopp-slab-ratio-offset-key-live/zanzibar-1p-mopp-slab-ratio-offset-key.json`.

This batch removed 3,972,583 translated executions in paired Original-mode
multiplayer workloads. The batch receipt records the individual proofs,
the launcher binary and configuration checksums, and the test cleanup.
`build/test-results/native-kernel-matrix-20261125/native-runtime-batch-20261125.json`

### Effect event scheduling, contrail point weighting, and wheel torque (2026-11-25)

The `17C140` effect event advance now schedules intervals, updates elapsed
time, and handles the original return paths natively. All 18,115 calls
in the four-player Zanzibar and Coagulation pairs returned with zero
translated statements. The two runs removed 1,147,643 translated executions.
Both frames, all neighboring accounting rows, and 27,530 genuine calls at
the nine original child sites matched the rollback. The 142 original
fixture cases, 845 original child ABI comparisons, late trace handoff,
and rejected read-modify-write check passed in GCC release and Clang
sanitizer builds. An independent physical i386 check verified the flags
before and after the write fault at `17C284`. Runtime and original-byte
receipts are under `build/test-results/native-effect-event-advance-20261125/`.

The 180-frame Armory campaign pair also matched its full frame and capture
trace. All 1,626 event advance calls returned natively, removing 130,789
translated executions and preserving 3,258 original child calls.
The same proof directory contains `armory-live/proof.json`.

The `219E40` contrail admission and default vectors use native C++ on
negative, out-of-range, and disabled inputs. The one- and four-player
Zanzibar pairs removed 60,600 executions across all 4,040 calls,
with identical frames and neighboring owner counts. The original
i386 proof covered all 35 converted sites and 114 fault prefixes.
The live receipt is `build/test-results/native-219e40-effect-default-vector-live.json`.

The authored branch now resolves the authored record and blends its
vector natively around the original `219EC2→21A2A0→219EC7` boundary.
The original i386 comparison matched both blend branches across 64
cases and all 52 authored sites, including overlapping output and
exceptional coefficients. GCC and Clang matched the call packet and
final GP, EFLAGS, XMM, MXCSR, and x87 state. The two Zanzibar workloads
exercised the default route and kept zero translated `219E40` statements.
The active authored path was exercised by the original fixture at
`build/test-results/native-219e40-effect-authored-vector-original-physical.json`.

The `20E91F–20EA26` wheel output and torque stage now updates the two
output vectors and advances the wheel loop natively. Both four-player
workloads had exact frame matches, 1,164 native stage visits, 776 loop
edges, and 388 fallthroughs. The port removed 66,348 translated executions,
leaving 954,931 in the enclosing wheel owner across the two workloads.
All 57 original addresses mapped to the live stage, and all five wheel
checks passed. The receipt is
`build/test-results/native-20e91f-vehicle-wheel-output-runtime.json`.

The `20EA32–20EA62` scratch reset now clears the original byte locals
and 16 strided 16-bit headers, preserving both branches and the genuine
`20EA78→185070` call. All 1,020 visits ran natively, removing another
74,460 executions while both frames and all 474 genuine child calls
matched. Both original entrances were exercised, and all six focused
wheel checks passed. The remaining wheel owner count is 880,471 in these
two workloads. The receipt is
`build/test-results/native-20ea32-vehicle-scratch-reset-runtime.json`.

The `30AA70` MOPP split-byte nodes, terminal key gathering, increasing
shortened-end path, and decreasing clip stages removed the remaining
66,501 translated executions in one-player Zanzibar. All 13,566 calls
returned natively with an identical frame and matching outside-address
counts. Both production layouts passed 1,778 pinned comparisons each,
with normal and sanitizer checks of fault, trace and rollback behavior.
This closes the measured one-player TU1.5 workload. The receipt is
`build/test-results/native-kernel-continuation-20261125/mopp-final-routes-live/zanzibar-1p-mopp-final-routes.json`.

The campaign and multiplayer pairs removed 1,546,341 translated
executions in this batch. The batch receipt tracks the exact scopes,
launcher checksums, and test cleanup.
`build/test-results/native-effect-event-advance-20261125/native-runtime-batch-20261125.json`

### Effect matrices, event selection, and authored contrail offsets (2026-11-25)

The `17DD50` and `17DDC0` effect location owners now select the
authored matrix and copy its thirteen words natively, retaining the
three original call sites. Each transfer preserves the source read,
destination write, direction flag, and cursor state. A completed write can
reopen tracing at the next repeated instruction without repeating any
committed word. The 138 original cases include forward and backward
aliases, 24 read stops, 22 write stops, and 74 real or composed call
frontiers. GCC and Clang sanitizer checks passed. Across Armory, Zanzibar,
and Coagulation, all 43,673 calls returned without executing a translated
body, removing 1,122,228 executions. Frame and Armory trace hashes matched.
The receipt is `build/test-results/native-effect-location-copy-20261125/live/proof.json`.

The `179ED0` effect systems owner now traverses the authored
location chain, prepares the system callbacks, and handles empty and
completed returns natively. The eight direct and two indirect calls
keep their original argument order and return addresses. The 193 original
fixture cases exercise 1,933 child boundaries, 21 memory faults, and
a trace that reopens after a virtual call. Both compiler profiles passed.
All 24,440 runtime calls across Armory, Zanzibar, and Coagulation returned
without translated statements, removing 1,076,905 executions. The 65,633
original child calls, full frames, and Armory trace matched the rollback.
The receipt is `build/test-results/native-effect-systems-20261125/final-live/proof.json`.

The `177830` particle frame now scans the bitmap of occupied slots,
updates or retires each live row, and restores the frame natively.
It preserves three original child call sites, the saved-pool reload, and
`RET 4`. The 118 original cases cover 13 memory faults and two bounded
trace prefixes. GCC and Clang sanitizer checks passed the saved-pointer
and child-return trace reopenings. All 778 measured frames matched the
rollback across Armory, Zanzibar, and Coagulation, retiring 1,043,311
translated executions. The 26,609 original child calls, full frames,
and Armory capture trace matched. The receipt is
`build/test-results/native-177830-particle-frame-runtime/proof.json`.

The `17C020` event selector now uses the authored effect loop, RNG
bank, and event test natively. It preserves alias-sensitive stores and
x87 state. The unchanged original image reproduced the 185-case
fixture byte-for-byte. GCC and Clang sanitizer checks passed 1,781 cases
each of reopening a trace and rejecting an access. The Zanzibar and
Coagulation pairs removed 169,960 translated executions across 3,146
calls, with the same frames and neighboring owner counts. The receipt is
`build/test-results/native-17c020-effect-next-event-runtime/proof.json`.

Contrail authored offset sampler `21A2A0` is native around the
original `219EC2→21A2A0→219EC7` boundary. All 64 composed original i386
cases matched the child entry, all ordered stores, and final register
state, covering all 70 child sites. The controlled compiled replay
removed all 8,320 translated child executions. Zanzibar replayed
the default branch and matched the frame hashes. The original proof is
`build/test-results/native-21a2a0-effect-authored-offset-original-physical.json`.

The four-player `30AA70` traversal pairs exercised the uncached
16-bit offset-key copy in Zanzibar and the diagonal byte-split path in
Coagulation. The native paths removed 1,155 and 342 executions, leaving
zero translated traversal statements across 16,180 measured calls.
All other address counts and both frame hashes matched. Both generated
layouts passed the pinned operand, rollback, fault, and sanitizer checks.
The receipt is
`build/test-results/native-kernel-continuation-20261125/mopp-multiplayer-routes-live/four-player-offset-diagonal-pair.json`.

The surrounding `30B890` caller now prepares the ray and restores the
original return frame natively around the genuine `30AA70` call.
Both multiplayer pairs reached zero translated setup statements across
1,747 calls, removing 111,808 executions. Both frames, all child counts,
and every normalized surrounding count matched. Repeated rollback runs
separately identified host cache polling as the source of the earlier
diagnostic count variance. All three layouts passed 1,730 pinned cases
under release and sanitizers, including dual-NaN operand ordering.
The receipt is
`build/test-results/native-kernel-continuation-20261125/mopp-setup-30b890-live/four-player-setup-30b890-qualified.json`.

The `20E84A` wheel curve preparation and response accumulation now
run natively around the original `20E88D→17F790→20E892` boundary.
The paired runtime kept all 1,079 original child calls, took the native
preparation and response on every call, and removed 45,403 translated
executions. Both frames and other motion owner counts matched. Physical
i386 checks matched the successful x87 store's C1 status and both signed
divide faults. A focused rejected-store check verified that the original
pending C1 and TOP survive a rejected write. All seven wheel checks
passed. The wheel owner still recorded 835,068 translated executions
across the two workloads. The receipt is
`build/test-results/native-20e84a-vehicle-wheel-curve-combined-alias.json`.

The verified campaign and multiplayer scopes removed 3,571,112 translated
executions in this batch. The authored contrail sampling result was
measured independently against the physical fixture. The batch records
the scope, launcher checksums, and managed scratch cleanup.
`build/test-results/native-effect-location-copy-20261125/native-runtime-batch-20261125.json`

### Effect frames, geometry cache, rotation, and contact stages (2026-11-25)

- `179DF0` effect-frame processing reached zero translated instructions
  over 778 calls, removing 890,761 executions. The three paired frames,
  exact Armory trace, and all 25,996 original child calls and tails matched.
  The native `16EA60` slot scan now preserves partial register state on
  faults and resumes at the next original PC when tracing activates.
  All 327 original effect-frame cases passed with the native child active,
  including the nested faults. The separate slot scan passed 1,190
  comparisons, 42 fault prefixes, and 84 trace activations in both release
  and sanitizer runs.
- The shadow-frame copy of `130D20` now uses the shared geometry cache
  kernel and the original `130D92→22A790` dispatch. It reached zero
  translated executions over 42,622 calls, removing 1,203,724 and preserving
  all 12,694 child calls. The fifth source copy's relocation guard rejects a
  changed target, and the differential suite compares ABI state on faults.
- `145B70` three-component rotation reached zero translated executions
  over 21,292 calls, removing 771,560. The 264 calls from instruction
  observers use the same native rotation with the original callback order.
  The pinned TU1.5 image confirms all 41 callback sites. Differential cases
  cover exact and partial aliasing, live MMX, NaN priority and rejected
  instruction or memory accesses. Both rendering owners matched frames in
  all three workloads and the exact Armory capture trace.
- Four `30CAA0` Havok contact-selection scans removed 184,720 in four-player
  Zanzibar. Exact counts outside the four ranges matched, with 46,872
  translated executions remaining in the owner. Coagulation exercised zero
  calls and matched its paired frame. The next removal and record-copy loop
  at `30CCA0–30CCF8` accounts for 26,982 of the remainder.
- The `20F6E0–20F8F2` vehicle force and torque stage removed 135,480
  across 1,365 admissions, with matching frames, original adjacent calls,
  and sibling Motion counts. Original i386 matched 288 profiles per
  compiler. The wheel owner still counted 699,588 translated executions in
  those runs. The contact projection region at `20EE92–20F095` accounts
  for 132,330 measured executions across the same workloads.

The paired runs retired 3,186,245 translated executions in these scopes.
The receipt records the independently reproduced native host-poll variance,
launcher fingerprints, and managed scratch cleanup.
`build/test-results/native-render-kernels-20261125/native-runtime-batch-20261125.json`

### First-person models, particle transforms, and contact projection (2026-11-25)

- `168DED` first-person model preparation removed 1,740,960 translated
  executions across 6,696 calls in Zanzibar, Coagulation, and Burial
  Mounds. All paired frames and neighboring counts matched. Coagulation
  live verification replayed 304,008 ordered accesses over 1,912 calls.
  Three fresh Lockout captures matched 19,395 original i386 instruction
  observations, register and floating-point state, ordered writes, and
  every source-bank byte. The original image authenticates 242 static
  instruction sites, nine child sites, and eight stack read-modify-write
  sites. The focused CTest exercises rejected stores, trace activation
  during a real child boundary, all seven covered outcomes, and unchanged
  model-record behavior.
- `30CAA0` contact reduction went from 46,872 remaining statements to
  19,890 after the removal loop and zero after frame setup and transitions
  in four-player Zanzibar. All three roles returned the same 442 calls,
  matched the frame, and kept the original indirect call at `30CCB5`.
  Both pinned layouts passed removal, frame, and prior-scan tests in
  release and ASan/UBSan. The generated aliases retain fallback sites
  outside this workload's eligibility. The next measured Havok leaf,
  `2E8D70` sphere center, accounts for 78,993 executions across the
  retained four-player Zanzibar and Coagulation runs.
- `20EE92–20F095` contact projection removed 132,330 executions across
  1,203 visits with zero fallback resumes and exact four-player frames.
  Both compilers matched the original i386 non-popping `FST` and complete
  stage results, including all three exits. The wheel owner retains
  567,258 translated executions across the two workloads.
- `250AC0` particle basis and projection together removed 830,758 across
  8,837 visits in the same three maps. Each paired frame and neighboring
  count matched. Coagulation and Burial Mounds reached zero. Zanzibar
  retained 32 translated statements at the two genuine matrix call sites,
  `250C0C→1458A0` and `250C17→1459B0`. Both compiler profiles passed
  388 original-image cases spanning ordered faults and trace resumes.

The paired runs retired 2,750,920 translated executions in these scopes.
The receipt records the original references, launcher fingerprints, and
managed scratch cleanup.
`build/test-results/native-168ded-model-preparation/native-runtime-batch-20261125.json`

### Two-bone solve, sphere leaves, and particle and vehicle dispatch (2026-11-25)

- `122BE0` now computes the two-bone pose natively from squared-length
  admission through the two basis updates and final matrix publication.
  It preserves all five original `30BD0` edges. Independent unchanged
  TU1.5 i386 checks covered 324 cases per GCC and Clang profile, including
  228 fault boundaries, 570 normalization entry/return pairs, all 317
  parent sites, and 2,604 x87 snapshots. Stack and x87 stores commit the
  original state before delivering an after-store observer. The same
  rule applies to each successful `REP MOVSD` transfer. The configured
  solver and `1E1390` node-chain CTests passed. Paired four-player
  Zanzibar, Coagulation, and Burial Mounds replays completed 5,371
  solves and retired 1,681,123 translated executions. The captured
  frames matched byte for byte, and the normalization counts and
  neighboring execution counters matched in each pair.
- Havok sphere center `2E8D70` and bounds `2E8D90` retired 116,953
  translated executions across 10,675 calls in Zanzibar and Coagulation.
  Both paired frames and the returned-call counts matched. The proof
  authenticates the Death-cycle and applicable Live Support bodies
  separately from the unrelated World bitset PC.
- The `22AD60` emitter bound retired 897,024 over 42,797 calls in five
  captures. The last two `250AC0` call sites retired the remaining
  32 executions in Zanzibar while retaining the original `1458A0`
  and `1459B0` callees and their returns. Frame hashes, the Armory
  gameplay trace, and unrelated accounted rows matched.
- The `20F3A8–20F62F` vehicle direction and query-record stage removed
  150,866 across 1,203 native admissions with matching frames and
  surrounding call counts. Both compilers matched 288 unchanged i386
  cases covering all three entries and both exits. The paired workloads
  still record 416,392 translated executions in `209A50`.

The batch retired 2,845,998 measured translated executions across the
paired workloads. The [batch receipt](../../build/test-results/native-122be0-two-bone-solve/native-runtime-batch-20261125.json)
records the per-scope counts, proof hashes, and launcher selection hashes.

### Polygon intersection, vehicle contact collection, and particle owners (2026-11-25)

- The Live Support `1F6220` polygon intersection now runs natively from
  cross product and plane intersection through vertex projection and
  result publication. It keeps the original dominant-axis `123210`
  and containment `243510` calls and the `RET 0xc` ABI. GCC and Clang
  each matched all 253 parent sites in 741 unchanged i386 cases, with
  597 fault boundaries, 517 original child call snapshots and 8,587
  x87 snapshots per profile. Four-player Zanzibar, Coagulation, and
  Burial Mounds replays retired 1,081,539 translated executions
  across 5,691 native returns. Frame hashes and all 36, 30, and 29
  accounted neighboring rows matched, respectively.
- Native stages at `20EA64–20ECF1` prepare and collect the vehicle
  contacts, including repeated-wheel entry at `20EA90`. The two
  original surface and contact calls keep their source boundaries.
  The paired Zanzibar and Coagulation workloads retired 166,893
  translated executions and record 249,499 remaining in `209A50`.
- The `251F70` particle location transforms retired 285,245 translated
  executions over 6,943 calls. The `251650` cleanup retired 219,428 over
  10,340 calls and preserved 143 original attachment-removal chains.
  Both owners reached zero translated execution in four multiplayer
  pairs with matching frames, child counts, and neighboring counters.

Together these paired workloads retired 1,753,105 translated
executions. The [batch receipt](../../build/test-results/native-1f6220-polygon-intersection/native-runtime-batch-20261125.json)
records the exact source and proof hashes and the verified launcher selection.

### Weapon animation, bitmap residency, Havok planes, and effect origin (2026-11-25)

- `1E3420` builds the authored animation query, handles fallback
  symbols, walks all twenty groups of three nested lookups, and
  enumerates graph overrides natively. The four original child owners
  retain their 83 call sites. The unchanged i386 image authenticates
  all 1,007 accounted sites and the three `RET 0x20` exits. The
  differential exercises the complete observed path and quiet cursor
  against the pinned TU1.5 parent. Armory and four multiplayer cohorts
  retired 1,524,797 translated executions over 7,791 native returns.
  Paired frame hashes, Armory gameplay traces, and neighboring
  execution rows matched. Unchanged i386 entry-to-first-call and
  absent-id checks matched 170 cases per compiler, including 122
  memory fault boundaries.
- `12F910` handles bitmap residency natively and preserves all four
  resource child routes. Four paired multiplayer replays retired
  1,648,470 translated executions over 8,768 returned calls. All
  frame hashes and neighboring rows matched. Physical i386 checks
  exercised all 223 parent sites and all five `RET 8` paths,
  with 179 genuine child entry and return comparisons. The native
  and rollback paths also matched i386 before and after all 13
  PUSH and CALL stores.
- `314A30` builds the Havok plane natively and invokes the original
  reciprocal estimate at `314A9A`. Five paired replays retired 927,036
  translated executions over 14,046 returns with matching estimate
  inputs and results. Unchanged TU1.5 i386 parity covered 251 cases
  including 155 fault boundaries. Provider tests covered another
  1,792 cases, including late trace activation and partial writes.
- `BBE00` computes both unattached effect origins and attached
  parent-matrix transforms natively. Five paired replays retired
  892,878 translated executions across 43,691 calls, including 2,661
  attached origins. Frames, the Armory gameplay trace, and neighboring
  counters matched. All five compiled dispatch routes passed the
  111-case original i386 corpus.
- World pool pressure `2335B0`, canonical `22ECB0`, sums the
  sixteen source slots natively. All 7,726 calls in five paired
  replays used the bulk reduction and retired 934,846 translated
  executions. Frame hashes, replay traces, and neighboring counters
  matched. The ordered provider path and rollback each matched
  345 unchanged i386 cases, including 265 fault boundaries.

Together these paired workloads retired 5,928,027 translated
executions. The [batch receipt](../../build/test-results/native-1e3420-weapon-animation-selection/native-runtime-batch-20261125.json)
records the measured scopes, proof hashes, and launcher selection.

### Animation requests, lens queries, and pose preparation (2026-11-25)

- The `113D30` animation request owner now runs natively from setup
  through activity selection, pose scheduling and `RET 8`. The original
  image authenticates all 703 sites and 47 genuine call boundaries.
  Pinned differential checks reached every site, including fault and
  observer cases. GCC and Clang also matched 196 unchanged i386 entry
  cases each through the first child boundary, including 148 memory
  faults. All 7,222 calls in the five paired workloads returned with
  zero translated owner instructions, retiring 1,359,151. Frames,
  replay inputs, the Armory trace and neighboring counters matched.
- The `20B90` lens-query owner runs natively through query issue and
  reuse while preserving its six genuine child call sites. Paired
  replays retired 867,846 translated executions over 8,974 calls
  with matching frames, replay traces and child counts. Configured
  tests cover both observation modes and the original physical checks
  include three genuine external call boundaries.
- The `C85A0` setup, second-axis angle and output stages now run
  natively at `C85A0–C86FF`, `C8930–C89DE`, and `C8B65–C8C19`.
  All three rollbacks enabled on the same binary counted 1,181,980
  translated executions across five replays. Default dispatch counted
  186,991, retiring 994,989 with matching frames, replay inputs and
  child counters. The remaining work lies in `C8704–C8823`,
  `C8827–C892A` and `C89E3–C8B60`.
- The `E4A40` physical-result activity owner now has 213 native sites
  in its opening, motion projection and scalar update. The original
  calls and joins at `E4B81`, `E4D6D`, `E5094`, `E51CD`,
  `E51D6` and `E52BD` remain intact. Five paired workloads retired
  791,162 translated executions over 4,250 calls, leaving 422,670.
  Frames, replay streams and neighboring counters matched.

The four scopes retired 4,013,148 measured translated executions.
The [batch receipt](../../build/test-results/native-113d30-animation-request/native-runtime-batch-20261125.json)
records source hashes, paired and physical proofs, and launcher selection.

### Death-cycle opening, pose normalization, contact transition, and multiplayer finish (2026-11-25)

- The `1030F0–1031C7` death-cycle opening resolves object and tag
  datums and prepares the scale and override queries. It keeps three
  genuine child calls and rejoins at `1031CB`. GCC and Clang matched
  all 60 sites on unchanged i386 over 48 clean and 113 fault cases.
  Four multiplayer replay pairs retired 190,004 executions across
  3,544 entries, leaving 1,076,740. Armory matched as a control with
  zero entries. All frames, replay inputs, and retained owner PCs
  matched. The Zanzibar pair's existing native resource-poll counter
  had a nine-call timing difference and zero translated statements.

- The `C8827–C892A` native pose normalization and clamps preserve
  four genuine `11F7E0` and `122B60` call sites. Five same-binary
  replay pairs retired 120,835 translated executions, leaving 66,156
  in `C85A0`. The remaining ranges are `C8704–C8823` and
  `C89E3–C8B60`. Unchanged i386 and pinned provider tests covered
  the original calls, normalized operands, flags, and fault edges.
- The `E4DC0–E4F8A` contact transition adds 123 native sites to
  `E4A40`. It keeps five original child call sites. Five replay
  pairs retired 261,776 translated executions, leaving 160,894.
  Physical i386 checked all 123 sites in 150 cases, including 74
  fault boundaries and all five child call and return edges.
- The multiplayer `1F0670` frame and table stage prepares the common
  frame, reads the authored slot table, and handles shared exits.
  Across Armory and four-player Zanzibar and Coagulation, 16,771
  entries retired 668,460 translated executions. The wrapped angle
  delta slot and its result exits retired another 76,131 across the
  same workloads. The remaining slot paths account for 112,595,
  including 71,186 in slot 23 at `1F0CB5–1F0D4C`.

The five scopes retired 1,317,206 measured translated executions.
The [batch receipt](../../build/test-results/native-1030f0-death-cycle-prologue/native-runtime-batch-20261125.json)
records the same-binary pairs, source hashes, physical checks and
launcher selection.

### Pose assembly closure (2026-11-25)

The `C8704–C8823` and `C89E3–C8B60` pose stages now run natively.
They retain the original `BBFF0`, `C9D20`, and `121A90` calls.
The two stages retired the remaining 66,156 measured instructions
in `C85A0`. All five same-binary pairs matched frames, replay data,
and child counters. All 7,222 calls bypassed the translated parent,
including both original return paths. The registered release
partition compiled and the full engine build is a separate check.
[Closure evidence](../../build/test-results/native-c85a0-pose-axes/closure.json)

### Death-cycle activity scan and motion dispatch (2026-11-25)

The `103657–1037E0` activity and motion stage runs 108 native sites
through the original `102D50` call and both authored branch tables.
Five paired workloads retired 326,803 translated executions and
leave 749,937 in `1030F0` at this checkpoint. Four multiplayer maps
exercised 3,544 owner entries and 3,451 genuine child calls. Armory
matched as a control with zero owner entries. All frame hashes,
replay traces and retained owner PCs matched. Two Zanzibar pairs
showed timing differences in the existing native resource poll,
with zero translated executions in that poll.
[Qualification evidence](../../build/test-results/native-103657-death-cycle-activity/qualification.json)

The registered descriptor transition at `1031CB–1032A3`, timer
expiration at `1040F0–1041FD`, motion result at `1037E7–103877`,
and timer tail at `1044F4–104646` cover another 255 sites.
They passed focused original and provider checks. The object timer at
`1032A7–103432` and record routing at `104204–10436C` add 216 sites
and passed original i386 comparisons, including fault and child call
boundaries. Across five paired workloads, the six stages retired
658,073 translated executions, leaving 91,864 in the sampled
workloads. The frames, replay streams, child counters and retained
instruction counts matched. The comparison uses the accepted
activity-conversion replay as its baseline.
[Six-stage replay evidence](../../build/test-results/native-1040f0-death-cycle-expiration/paired-six-runtime-verified.json)
[Object timer proof](../../build/test-results/native-1032a7-death-cycle-object-timer/physical-i386-parity.json)
[Record routing proof](../../build/test-results/native-104204-death-cycle-record-route/physical-i386-parity.json)

The timer notifications at `103436–103652` and record blend at
`104371–1044F0` add another 239 sites. Both are registered and passed
unchanged i386, pinned rollback and sanitizer checks. The combined
eight-stage alias passed preparation. Its production replay is queued.
[Timer notification proof](../../build/test-results/native-103436-death-cycle-timer-notification/physical-i386-parity.json)
[Record blend proof](../../build/test-results/native-104371-death-cycle-record-blend/physical-i386-parity.json)

The native motion finalization at `103CBD–103D67` adds 44 sites with
five original call sites. Unchanged i386 and pinned rollback matched
its calls, joins, memory faults and provider unwinds. This range
accounts for 1,852 translations in the remaining sample.
[Motion finalization proof](../../build/test-results/native-103cbd-death-cycle-motion-finalize/physical-i386-parity.json)

The record effects at `103A6D–103CBC`, cleanup at `103D68–103ED3`,
and motion links at `103ED4–1040EF` add 389 native sites. Original
i386 and pinned rollback checks covered every site, including the
original providers, authored table branches, and faults. Record
effects contributed 532 sampled executions. The two later regions
had zero hits in the sampled workloads.
[Record effects proof](../../build/test-results/native-103a6d-death-cycle-record-effects/physical-i386-parity.json)
[Cleanup proof](../../build/test-results/native-103d68-death-cycle-motion-cleanup/physical-i386-parity.json)
[Motion links proof](../../build/test-results/native-103ed4-death-cycle-motion-link/physical-i386-parity.json)

The December 2 build binds all 1,441 original `1030F0` sites across
15 stages. Four same-binary multiplayer pairs removed all 749,937
translated statements from the activity-qualified baseline across
3,544 calls. The frames, inputs, and unaffected accounting rows matched.
Both Armory roles counted zero `1030F0` executions. The frame-hash
gate initially failed before the runner saved the current hashes. A
separate replay then matched the current native, current reference, and
untouched donor frames and gameplay traces. The measured reference and
native builds matched all 59 other accounting rows. The current frame
and gameplay trace differ from the frozen November capture, so the
historical gate remains open.
[Current static audit](../../build/test-results/native-1030f0-full-owner/static-coverage-preflight-20261202.json)
[Replay results](../../build/test-results/native-1030f0-full-owner/paired-full-runtime.json)
[Accepted current-donor Armory control](../../build/test-results/native-1030f0-full-owner/armory-current-donor-accepted.json)

### Vehicle contact response and observer cleanup (2026-12-02)

Vehicle motion now binds six more native stages in `209A50`.
The alternate tangent, slip-speed and surface coefficients, slip
weights, force-query preparation, descriptor selection, and return
frame stages cover 250 original sites. Unchanged i386 and pinned
rollback tests passed for every scope, including injected provider
faults and trace resumption. The combined current-donor replay retired
178,713 statements across 1,020 calls in four-player Zanzibar and
Coagulation. The frames, inputs, unaffected accounting rows, and all
remaining per-address counts matched. The two workloads retain 19,642
translated statements in `209A50`. The first replay attempt stopped
at an obsolete accounting field. The corrected parser uses the live
report schema and verified both pairs.
[Alternate tangent proof](../../build/test-results/native-vehicle-alternate-tangent-20f09a-20261202/gcc-and-physical-i386.json)
[Surface proof](../../build/test-results/native-20f187-vehicle-contact-surface/clang.json)
[Slip-weight proof](../../build/test-results/native-20f209-vehicle-contact-weight/clang.json)
[Force-query proof](../../build/test-results/native-20f631-vehicle-contact-force/qualification.json)
[Descriptor proof](../../build/test-results/native-20f900-vehicle-contact-select/qualification.json)
[Return-frame proof](../../build/test-results/native-20fb5b-vehicle-motion-return/clang.json)
[Vehicle replay evidence](../../build/test-results/native-20f187-vehicle-contact-surface/paired-six-vehicle-runtime.json)

The high-slip impulse continuation at `20F2D7` adds 51 further native
sites, preserving the two original axis routes and the shared `20F3FC`
join. All 48 original i386 cases matched, including 432 ordered stores.
Neither vehicle workload reached this continuation.
[High-slip proof](../../build/test-results/native-20f2d7-vehicle-slip-impulse/clang.json)

Seven wheel child calls now use the native stack handoff before dispatching
the genuine targets. The adjacent two-site wheel reload also runs natively.
Both build profiles matched unchanged i386 across 184 cases each,
including 56 child entries and 120 injected faults. These nine sites
account for 7,426 of the 19,642 outstanding translated statements in the
accepted pair. The ordinary and accounted engine aliases both compiled.
[Physical parity](../../build/test-results/native-vehicle-explicit-calls-20261202/physical-parity.json)
[Active alias](../../build/test-results/native-vehicle-explicit-calls-20261202/active-alias.json)

The `20F9A0` descriptor filter and advances cover 63 original sites.
Unchanged i386 matched 60 cases, all eight tested entry-to-continuation
pairs, and 94 ordered stores. Its exact scope accounts for 9,427
translated statements in the accepted Coagulation sample. The adjacent
`20FB4C` match call adds another 134. Its native handoff writes the
original `20FB51` return before dispatching `230EB0`, and its stack
write and child entry matched 48 original i386 cases.
[Filter and match-call parity](../../build/test-results/native-20f9a0-vehicle-contact-filter/qualification.json)

Five sites at `20F8F4` prepare the release arguments, call the original
`20FCB0` child, and continue at `20F900`. Unchanged i386 matched 112
fixtures, including 16 genuine child returns and 96 interrupted stack
or observer prefixes. The five sites account for 2,655 translated
statements in the accepted Zanzibar sample.
[Release-call parity](../../build/test-results/native-vehicle-contact-release-call-20f8f4/physical-and-focused.json)

The final composed replay removed all 19,642 remaining sampled
`209A50` statements across 1,020 calls. Zanzibar dropped from 7,117 to
zero and Coagulation dropped from 12,525 to zero. Both same-binary
pairs matched the prior frame and replay hashes, all peer accounting
rows, and the prior full per-address histogram before native
admission. Instructions outside these sampled paths remain to be
verified.
[Final vehicle replay](../../build/test-results/native-20f187-vehicle-contact-surface/paired-complete-sampled-vehicle-runtime.json)

Both copies of `17E320` now run natively across all 104 parent sites.
The original i386 comparison covered five genuine child targets and
nine hardware faults. The bound aliases match the tested source and
have zero translated parent executions in the quiet fixtures. Live
accounting for this routine is pending.
[Observer cleanup proof](../../build/test-results/native-effect-observer-cleanup-17e320/physical-proof.json)

Observer unlink `17A4A0` now bypasses translation in the death-cycle
unit. All 68 original sites matched unchanged i386, including 16
physical fault cases and 44 genuine child calls. All 55 quiet native
fixtures executed without translated parent statements. Live accounting
for this routine is pending.
[Observer unlink proof](../../build/test-results/native-effect-observer-unlink-17a4a0/physical-proof.json)

The live-support copy of curve sampler `17F8A0` covers all 60 original
sites, preserves the real `37DC0A` child, and recorded zero translated
parent statements in 197 quiet fixtures. The paired runtime removed
all 723,064 translated statements across 14,184 calls in four
multiplayer workloads and Armory. The 14,176 original remainder
calls, frame hashes, replay inputs, and Armory trace matched.
[Curve sampler proof](../../build/test-results/native-live-support-curve-17f8a0/physical-proof.json)
[Curve sampler replay](../../build/test-results/native-live-support-curve-17f8a0/paired-runtime.json)

Projectile update `FDEB0` now runs the timer and arming phase
`FDF59–FE017` natively. The comparison against unchanged TU1.5 i386
covered all 48 sites in 129 cases, including 39 faults and 360
ordered stores. GCC Release and Clang ASan/UBSan matched native,
rollback, and mid-phase trace activation. The four-map baseline for
the full owner was 1,135,263 translated statements across 2,905 calls.
The registered shard compiled with and without scoped `FDEB0` counters.
The rest of the projectile owner and live accounting for this phase
remain open.
[Projectile timer proof](../../build/test-results/native-fdf59-projectile-timer/physical-parity.json)
[Registered projectile shard](../../build/test-results/native-fdf59-projectile-timer/active-alias.json)

The projectile prologue, initial effect cleanup, and collision admission
add 70 native sites to `FDEB0`. Unchanged i386 matched the prologue and
collision admission in 162 cases with 34 provider faults and both
collision entries. For the initial effect stage, 34 cases covered the
13 sites and all four original call edges. The nonempty-effect route
was compared through entry to the real `16E8A0` child. That child's
body is outside this comparison.
Together with the earlier timer stage, the four native stages removed
223,234 translated statements across 2,905 calls in the frozen
multiplayer cohort. All 118 selected sites reached zero. The runs kept
33,157 original child calls and returns, matching frames and inputs,
and matching counts at every other site. The sampled `FDEB0`
remainder is 912,029 translated statements.
[Prologue and collision admission](../../build/test-results/native-fdeb0-projectile-boundaries/registered-boundaries-physical-parity.json)
[Initial-effect qualification](../../build/test-results/native-fdeb0-projectile-boundaries/physical-effects-parity.json)
[Composed ordinary and accounted shards](../../build/test-results/native-fdeb0-projectile-boundaries/active-composed-alias.json)
[Four-map projectile replay](../../build/test-results/native-fdeb0-projectile-boundaries/projectile-paired-runtime.json)

Projectile post-collision state routing at `FEFD2` and both `RET 8`
exits at `FF048` and `FF0ED` are active across 18 original sites.
The physical comparison covered 39 cases and 12 genuine memory
faults. Both ordinary and accounted shards compiled with the original
projectile observer scope and the earlier native stages. The prior
engine replay counted 22,743 translated executions in these new spans.
The four paired workloads retired all 22,743, leaving 889,286 across
the same 2,905 calls. Of those calls, 349 returned with zero translated
`FDEB0` instructions. Each pair matched frames, input, every unaffected
PC and all 33,157 original child calls and returns.
[State routing and return proof](../../build/test-results/native-projectile-post-collision-fefd2/physical-proof.json)
[Registered composition](../../build/test-results/native-projectile-post-collision-fefd2/active-composed-alias.json)
[Paired state routing and return replay](../../build/test-results/native-projectile-post-collision-fefd2/paired-runtime.json)

Full Live Support accounting accepts 33 generated native wrappers,
including `8F2A0`, using the exact specialization output and owner
registrations. The wrapper rows carry their emitted hashes and no
invented canonical body hashes. The accounted alias passed all 32
partitions, with 2,317 function rows and 195,315 literal sites in the
manifest for the composed opening stages. The later state-route,
return, material, and vector-rotation composition also passed all 32
partitions, with 195,262 literal sites. The current composition with
the query loop, travel distance, and contact endpoint passed all 32
partitions with 2,317 function rows and 194,371 literal sites.
[Opening-stage accounting](../../build/test-results/native-live-support-accounting-admission/current-accounting-composed-projectile.json)
[Full accounting with vector rotation](../../build/test-results/native-live-support-accounting-admission/current-accounting-with-rotation.json)
[Full accounting with both vector stages](../../build/test-results/native-live-support-accounting-admission/current-accounting-with-collision-vector-retry.json)
[Full accounting with the query, travel, and endpoint stages](../../build/test-results/native-live-support-accounting-admission/current-accounting-with-query-travel-endpoint.json)

The authored projectile material lookup at `1024C0` now admits the
exact prepared body with grouped register pops and retains the common
partition footer. The active native lookup independently matched all
53 original instruction sites in 49 i386 cases, including 30 read
faults, eight write prefixes, and 11 hierarchy or response outcomes.
[Material lookup fault and ABI comparison](../../build/test-results/native-1024c0-projectile-material-audit/physical-faults-final.json)

The cold vehicle descriptor gate at `20F9B5–20F9F7` adds 21 native
sites with two original entry points and the four-argument
`20F9F8 → 22E390` call boundary. The original i386 comparison
covered 64 cases and the adjoining contact-filter CTest passed.
Neither map in the accepted pair exercised these sites.
[Cold vehicle descriptor proof](../../build/test-results/native-20f9b5-vehicle-descriptor-query/qualification.json)

The following 33-site descriptor result stage at `20F9FD–20FA7D`
preserves candidate comparisons and the x87 duration conversion before
the genuine `20FA7F → 22FEA0` call. Original i386 matched 80 cases,
including 32 write prefixes and 14 cases with the original `FISTP`
rounding-direction bit set. The previous maps also had zero hits here.
[Cold vehicle result proof](../../build/test-results/native-20f9fd-vehicle-descriptor-result/qualification.json)

The descriptor count update at `20FA84–20FA8D` preserves the
committed `DEC16` flags and the separate `CMP16` reread. Unchanged
i386 matched 80 cases, including both branches and faults before the
decrement read, before and after the write, and during the reread.
All three configured descriptor CTests passed. The previous maps
did not visit this stage.
[Cold vehicle decrement proof](../../build/test-results/native-20fa84-vehicle-descriptor-decrement/qualification.json)

The native calls at `20F9F8` and `20FA7F` complete the 59-site
vehicle descriptor interval through `20FA93`. The original callees
at `22E390` and `22FEA0` retain their 16-byte and 12-byte argument
cleanup. Original i386 matched 48 handoff cases through child return
and fault boundaries. Both production shards compiled and all five
configured CTests passed. The sampled maps had zero hits across the
interval.
[Call handoff and CTest proof](../../build/test-results/native-vehicle-descriptor-call-handoffs/qualification.json)
[Descriptor range coverage](../../build/test-results/native-vehicle-descriptor-call-handoffs/descriptor-range-coverage.json)

The next projectile collision vector phase at `FE09A–FE124` accounts
for 104,200 translated statements in the four native replay roles.
The unchanged i386 fixture exercised all 40 sites over 116 cases,
with 584 x87 snapshots and exact faults around both float spills.
The new native stage passed the original rows and 2,248 intentional
trace reopenings in each compiler profile. Both ordinary and
accounted production shards compiled.
[Original vector reference](../../build/test-results/native-fe09a-projectile-vector/hardware-reference.json)
[Native collision vector qualification](../../build/test-results/native-fe09a-projectile-vector/qualification.json)
[Registered collision vector shards](../../build/test-results/native-fe09a-projectile-vector/active-composition.json)

The 103-site projectile vector rotation at `FECD3–FEEED` accounts
for another 106,605 in the preceding four native replay roles. The
registered native stage matched all 103 original sites, both vector
updates, 333 ordered stores across 84 cases, and 48 fault boundaries
under varied SSE rounding and denormal modes. GCC Release and Clang
ASan/UBSan matched native, rollback, and mid-stage trace activation.
[Original rotation reference](../../build/test-results/native-fecd3-projectile-vector-rotation/hardware-reference.json)
[Native rotation qualification](../../build/test-results/native-fecd3-projectile-vector-rotation/physical-parity.json)
[Registered rotation shards](../../build/test-results/native-fecd3-projectile-vector-rotation/active-composed-alias.json)

The combined vector replay preflight authenticated both active scopes,
the earlier seven native stages, all 1,054 original `FDEB0` sites,
and all 39 original direct child edges. The paired runtime removed
210,805 translated executions across the same 2,905 calls, leaving
678,481. All 143 selected sites reached zero. The frames, inputs,
33,157 original child calls and returns, and all 911 other PC counts
matched.
[Combined vector replay preflight](../../build/test-results/native-fe09a-projectile-vector/combined-vector-runtime-preflight.json)
[Combined vector replay](../../build/test-results/native-fe09a-projectile-vector/combined-vector-paired-runtime.json)

The `FEA40–FEA77` collision query loop moves 17 original sites into
the native caller. The four iterations retain the direct
`FEA65 → 18C5B0 → FEA6A` child edge and original stack effects.
Unchanged i386 matched 58 cases, including 72 real child returns,
15 provider faults, and the independent post-call hit store. The last
accepted four-map replay recorded 100,480 translated executions in
this range.
[Query loop qualification](../../build/test-results/native-fea40-projectile-query-loop/physical-parity.json)
[Registered query loop shards](../../build/test-results/native-fea40-projectile-query-loop/active-composed-alias.json)

The 39-site `FE997–FEA3B` travel-distance stage retains the real
`FEA13 → 24570 → FEA18` call and the child's x87 return. Original
i386 matched 405 cases with 230 genuine child entries, 41 original
fault prefixes, and 7,281 trace reopenings. Both production shards
compiled. The preceding paired workload recorded 99,525 translated
executions at these sites across 2,605 entries.
[Travel-distance qualification](../../build/test-results/native-fe997-projectile-travel-distance/qualification.json)
[Registered travel-distance shards](../../build/test-results/native-fe997-projectile-travel-distance/active-composition.json)

The paired travel-distance and query-loop replay retired all 200,005
translated executions at its 56 selected sites. `FDEB0` fell from
678,481 to 478,476 across the same 2,905 updates. The four pairs matched
frames, inputs, all 33,157 original calls and returns, and the counts
at all 998 outside sites. The residual census locates the translated
executions at 318 original PCs in the sampled workloads.
[Paired travel and query replay](../../build/test-results/native-fea40-projectile-query-loop/combined-query-travel-paired-runtime.json)
[Remaining projectile instruction ranges](../../build/test-results/native-fea40-projectile-query-loop/remaining-projectile-pc-ranges.json)

The `FE7D9–FE828` contact endpoint and routing stage covers all 16
original sites and all three exits. The original i386 comparison
matched 74 cases, including 38 fault cases and 141 ordered stores.
Both ordinary and accounted production shards compiled. The last
accepted pair counted 41,680 translated executions in this span.
[Contact endpoint qualification](../../build/test-results/native-fe7d9-projectile-contact-endpoint/physical-parity.json)
[Registered contact endpoint shards](../../build/test-results/native-fe7d9-projectile-contact-endpoint/active-composed-alias.json)

The `FE4EB–FE582` motion gate and `FE585–FE65F` motion preparation
cover 34 and 37 original sites. The gate matched 104 original i386
cases, including all three exits and 68 fault cases. The preparation
matched 132 cases with 96 fault cases and 531 ordered stores. Both
stages compiled in ordinary and accounted production shards. The
accepted four-map baseline recorded 58,909 and 58,090 translated
executions in these spans, respectively.
[Motion gate i386 qualification](../../build/test-results/native-fe4eb-projectile-contact-motion-gate/physical-parity.json)
[Motion preparation i386 qualification](../../build/test-results/native-fe585-projectile-contact-motion/physical-parity.json)
[Motion gate production shards](../../build/test-results/native-fe4eb-projectile-contact-motion-gate/active-composed-alias.json)
[Motion preparation production shards](../../build/test-results/native-fe585-projectile-contact-motion/active-composed-alias.json)
[Full accounting with the motion stages](../../build/test-results/native-live-support-accounting-admission/current-accounting-with-contact-motion.json)

The nine-site `FE82E–FE84F` contact ray request preserves the
original argument and return-address stores and the genuine
`FE848 → 101030 → FE84D` call. Physical i386 matched 20 authentic
child entries and independently matched both original post-call
routes. The 65 cases include 21 fault boundaries and 87 ordered
stores. Both ordinary and accounted shards compiled. The four-map
baseline recorded 23,445 translated executions at these sites.
[Contact ray i386 qualification](../../build/test-results/native-fe82e-projectile-contact-ray/physical-parity.json)
[Registered contact ray shards](../../build/test-results/native-fe82e-projectile-contact-ray/active-composed-alias.json)

The 15-site `FE665–FE6A1` contact-length stage retains the unchanged
`FE665 → 24570 → FE66A` call, its x87 result, and both original early
branches. Unchanged i386 matched 688 cases with 686 child entries,
1,365 ordered stores, and 12 exact access fault prefixes. Both ordinary
and accounted production shards compiled. The earlier replay counted
15,700 translated executions and 1,570 genuine calls at the site.
[Contact-length qualification](../../build/test-results/native-fe665-projectile-contact-length/qualification.json)
[Registered contact-length shards](../../build/test-results/native-fe665-projectile-contact-length/active-composition.json)

The paired contact replay retired 197,824 translated executions at
all 111 selected sites. Across 2,905 `FDEB0` updates the total fell
from 478,476 to 280,652. The four pairs matched the prior frames and
inputs, all 33,157 child entries and returns, and all 943 outside
instruction counters. The original `FE665 → 24570` and
`FE848 → 101030` edges matched in both modes.
[Paired contact replay](../../build/test-results/native-fe7d9-projectile-contact-endpoint/contact-with-ray-paired-runtime.json)
[Remaining instruction ranges](../../build/test-results/native-fe7d9-projectile-contact-endpoint/remaining-after-contact-pc-ranges.json)

The six-site cold `FE6A3–FE6C0` length limit keeps the genuine
`FFA30` call. Its original-i386 comparison matched 98 cases with
45 child entries and 42 fault boundaries. The nine-site `FFA30`
state update separately matched 90 original cases, including 26
fault cases, both signed comparison outcomes and the original
return-stack read. Both stages passed production shard checks.
[Length-limit i386 qualification](../../build/test-results/native-fe6a3-projectile-length-limit/physical-parity.json)
[State-update i386 qualification](../../build/test-results/native-ffa30-projectile-state/physical-parity.json)
[Length-limit production shards](../../build/test-results/native-fe6a3-projectile-length-limit/active-composed-alias.json)
[State-update production shards](../../build/test-results/native-ffa30-projectile-state/active-composed-alias.json)

The `FE6C5–FE722` motion-input stage preserves all three original
entry points, the backward branch from `FE712` to `FE6C8`, and the
same-address reads and stores when the incoming vector aliases the
stack. Original i386 matched 132 cases with 96 fault boundaries and
344 ordered stores. Both production shards compiled. The preceding
paired replay counted 35,330 translated executions in the span.
[Motion-input qualification](../../build/test-results/native-fe6c5-projectile-motion-inputs/physical-parity.json)
[Registered motion-input shards](../../build/test-results/native-fe6c5-projectile-motion-inputs/active-composed-alias.json)

The `FEEF3–FEF7C` response frame covers 39 original sites and six
genuine call edges. The unchanged-i386 comparison matched 283 cases
including all six child entry frames, both threshold outcomes, 31
fault prefixes, and 684 late trace reopenings per compiler. The exact
ordinary and counted production shards compiled. The four-map
baseline counted 98,697 translated executions across these sites.
[Response-frame qualification](../../build/test-results/native-feef3-projectile-response-frame/qualification.json)
[Registered response-frame shards](../../build/test-results/native-feef3-projectile-response-frame/active-composition.json)
[Full accounting with the contact and response stages](../../build/test-results/native-live-support-accounting-admission/current-accounting-with-contact-and-response.json)

The `FEF81–FEFCC` contact notification and collision-loop decision
preserve two original child calls. Physical i386 matched 183 cases,
including 90 genuine `102410` returns, 33 genuine `17EA60` returns,
15 original parent faults, and 371 ordered stores. Both production
shards compiled.
[Contact notification qualification](../../build/test-results/native-fef81-projectile-contact-notification/qualification.json)
[Contact notification production shards](../../build/test-results/native-fef81-projectile-contact-notification/active-composition.json)

The paired response, motion-input, and notification replay retired
155,660 translated executions at all 86 selected sites. `FDEB0`
fell from 280,652 to 124,992 across 2,905 updates. Every frame and
input hash, all 33,157 child entries and returns, and all 968 outside
counters matched. The three stages retired 98,697, 35,330, and
21,633 executions, respectively.
[Paired response replay](../../build/test-results/native-feef3-projectile-response-frame/response-with-motion-inputs-contact-notification-paired-runtime.json)

The 32-site `FE726–FE7B9` fraction stage matched 810 original cases
with 291 genuine `FFA30` entries and 22 fault boundaries. The six
remaining sites at `FE7BB` and `FE7D1` matched 79 original cases,
43 genuine child entries, and 11 fault boundaries. Both production
shards compiled with the native `FFA30` owner in place.
[Contact fraction qualification](../../build/test-results/native-fe726-projectile-contact-fraction/qualification.json)
[Contact terminal qualification](../../build/test-results/native-fe7bb-projectile-contact-fraction-terminal/qualification.json)
[Combined production shards](../../build/test-results/native-fe726-projectile-contact-fraction/active-composition.json)

The `FE8EE–FE967` hit response covers 34 original sites with three
child call edges. Original i386 matched 146 cases, including genuine
disabled-capture returns from `1D2CA0` and `1D2940`, the `FFA60`
entry frame, and 42 fault boundaries. Both production shards
compiled. The latest replay counted 18,700 translated executions at
these sites.
[Hit-response qualification](../../build/test-results/native-fe8ee-projectile-hit-response/qualification.json)
[Hit-response production shards](../../build/test-results/native-fe8ee-projectile-hit-response/active-composition.json)

The nine-site `FE969–FE991` result stage preserves three original
entries and the genuine `FFA30` call. The physical comparison
matched 123 cases with 56 original child entries, 63 fault boundaries,
and 153 ordered stores. The 19-site `FEA79–FEAB8` response-vector
gate matched 56 cases including all three lane checks, both exits,
and 20 read faults. Both stages compiled in ordinary and accounted
production shards. Their measured baselines were 10,275 and 7,815
translated executions respectively.
[Contact-result qualification](../../build/test-results/native-fe969-projectile-contact-result/physical-parity.json)
[Contact-result production shards](../../build/test-results/native-fe969-projectile-contact-result/active-composed-alias.json)
[Response-vector gate qualification](../../build/test-results/native-fea79-projectile-response-vector-gate/physical-parity.json)
[Response-vector gate production shards](../../build/test-results/native-fea79-projectile-response-vector-gate/active-composed-alias.json)

The `FE855–FE8E8` hit-fraction stage now retires instruction callbacks
on the ordinary native path and resumes the original literal trace
at the next original site when a provider enables tracing. It
matched 113 physical i386 cases with 77 fault boundaries and 311
ordered stores. The authored-flight validator also matched 21 cases,
including 12 captured entries. The short `FE4E1`, `FE4E5`, and
`FECC6` routes matched 48 cases and 12 read faults. Their respective
four-map baselines were 14,746 and 10,420 translated executions.
[Quiet hit-fraction i386 qualification](../../build/test-results/native-fe855-projectile-quiet-collision-step/physical-parity.json)
[Authored-flight compatibility](../../build/test-results/native-fe855-projectile-quiet-collision-step/authored-compatibility.json)
[Short route qualification](../../build/test-results/native-projectile-contact-routes/physical-parity.json)
[Combined ordinary and accounted shards](../../build/test-results/native-projectile-contact-routes/active-composed-alias.json)

The eight-site `FEABE–FEADA` vector setup retains the original
`30BD0` normalization entry and the return to `FEADF`. Original
i386 matched 69 caller cases, including 36 complete child-entry
frames and 33 fault boundaries. Both production shards compiled.
The sampled replays did not reach these sites.
[Vector-setup qualification](../../build/test-results/native-feabe-projectile-deflection-vector/physical-parity.json)
[Vector-setup production shards](../../build/test-results/native-feabe-projectile-deflection-vector/active-composed-alias.json)

The final paired projectile replay retired all 124,992 remaining
translated executions across its 191 selected sites. All 2,905
`FDEB0` updates in four workloads returned without executing a
translated instruction in the owner. The pairs matched rendered
frames, inputs, the 33,157 original child entries and returns, and
all 863 unaffected instruction counters. The five replay batches
reported here reduced the same sampled total from 889,286 to zero.
[Final four-workload replay](../../build/test-results/native-fdeb0-projectile-residual-routes/residual-fe4e1-fe855-ff0c6-ff055-fefea-ff0e7-paired-runtime.json)

The final source audit covers all 1,054 original `FDEB0` instruction
sites. It combines the 723 sites held or selected in the paired
replay with 331 additional cold sites qualified against unchanged
i386. Both ordinary and accounted production shards compiled with
the entire set registered. The accounted whole Live Support unit
also passed all 32 partitions after teaching the splitter to accept
the exact two-line counter prologue emitted for native wrappers.
[Complete projectile owner composition](../../build/test-results/native-fdeb0-projectile-residual-routes/complete-projectile-owner-composition.json)
[Whole Live Support accounting and partition proof](../../build/test-results/native-live-support-accounting-admission/frozen-accounting-native-wrapper-partition.json)
[Configured partition linkage regression](../../build/test-results/native-accounted-wrapper-partition-cmake/report.json)

The splitter also accepts the exact provider declaration emitted
by Weapon Activity wrappers in both ordinary and accounted modes.
The configured linkage test passed, and the frozen full Live
Support run generated all 32 accounted partitions.
[Provider-wrapper regression](../../build/test-results/native-activity-provider-wrapper-partition-cmake/report.json)
[Live Support provider-wrapper accounting](../../build/test-results/native-live-support-accounting-admission/frozen-accounting-activity-provider.json)

### Unit-effect frame and vector selection

The original `DEAE0–DEB8B` setup covers 42 sites up to the genuine
`DEB8B → BBE00 → DEB90` handoff. Original i386 matched 96 cases,
including 48 child entries, 12 complete original child returns,
36 parent fault boundaries, and 854 ordered stores. Both production
shards compiled with the native successor stages in place.
[Frame-setup qualification](../../build/test-results/native-deae0-unit-effect-frame-setup/qualification.json)
[Frame-setup production shards](../../build/test-results/native-deae0-unit-effect-frame-setup/active-composition.json)

`DEB90–DEBD9` covers the original two sources for the first vector.
Both sources preserve the three ordered stores at the original stack
addresses. The original-i386 comparison matched 88 cases, 52 fault
boundaries, and 144 ordered stores. Both ordinary and accounted
production shards compiled, with the untouched `DEAE0` reference
sites still available for instruction traces.
[Vector-source qualification](../../build/test-results/native-deb90-response-vector-source/physical-parity.json)
[Vector-source production shards](../../build/test-results/native-deb90-response-vector-source/active-composed-alias.json)

`DEBDD–DEC31` retains the original byte flag and both sources for
the second vector. The unchanged-i386 comparison matched 88 cases,
52 fault boundaries, and 220 ordered stores, including aliased
source and destination vectors. The ordinary and accounted shards
compiled with the preceding native vector source.
[Effect-vector qualification](../../build/test-results/native-debdd-deae0-effect-vector/physical-parity.json)
[Combined effect-vector production shards](../../build/test-results/native-debdd-deae0-effect-vector/active-composed-alias.json)

The paired engine replay of the first 83 sites reduced
`DEAE0` from 909,910 to 620,910 translated executions across
four multiplayer workloads and Armory. All 4,250 calls and
20,990 child returns matched, along with the frames, inputs,
Armory trace, and all 581 other instruction counters.
[Five-workload replay](../../build/test-results/native-deae0-whole-engine/opening-vectors-effect-vector-runtime.json)
[Remaining instruction census](../../build/test-results/native-deae0-whole-engine/remaining-stage-census.json)

The next replay held those 83 sites native in both modes and
converted another 173 sites. Its reference mode reproduced the
previous native counts exactly. The new native mode retired all
620,910 remaining translated executions in the five workloads.
All 4,250 calls returned without entering the translated body.
Frames, inputs, the Armory trace, 20,990 genuine child calls and
returns, and every instruction counter outside the selection matched.
[Final five-workload replay](../../build/test-results/native-deae0-whole-engine/remaining-hot-runtime.json)

Current production source has qualified native bindings for all
664 original `DEAE0` parent sites. The audit includes the 256 sites
held or selected in the two replay batches and 408 additional cold
sites qualified against unchanged i386. The parent retains the
original calls into its separate child owners.
[Current static site inventory](../../build/test-results/native-deae0-whole-engine/current-static-census.json)

`DEC38–DEC4C` preserves both effect-mode branches, the original
zeroed SIMD register, and the frame read on the early branch. It
matched 47 original i386 cases including 11 read fault boundaries.
Both production shards compiled with all three neighboring stages.
[Effect-mode qualification](../../build/test-results/native-dec38-deae0-effect-mode/physical-parity.json)
[Effect-mode production shards](../../build/test-results/native-dec38-deae0-effect-mode/active-composed-alias.json)

`DEC51–DECB6` preserves three bypasses and the genuine
`DEC88 → E1FB0 → DEC8D` handoff. Unchanged i386 matched 191
cases, including 48 complete original child returns and 15
fault boundaries. Both production shards compiled.
[Effect-weight qualification](../../build/test-results/native-dec51-deae0-effect-weight/qualification.json)
[Effect-weight production shards](../../build/test-results/native-dec51-deae0-effect-weight/active-composition.json)

`DECB8–DECCF` preserves both original entries, the byte flag
store, and the branch to `DED37` or `DECD1`. The unchanged-i386
comparison matched 50 cases, including 14 fault boundaries and
40 ordered stores. Both production shards compiled.
[Effect-flag qualification](../../build/test-results/native-decb8-deae0-effect-flag/physical-parity.json)
[Effect-flag production shards](../../build/test-results/native-decb8-deae0-effect-flag/active-composed-alias.json)

`DECD1–DED31` preserves the original difficulty lookup,
division flags, and x87 result store. Unchanged i386 matched
212 cases, including 112 complete `1F1950` returns and 20
fault boundaries. Both production shards compiled. This route
had zero visits in the five-workload replay.
[Difficulty-weight qualification](../../build/test-results/native-decd1-deae0-difficulty-weight/qualification.json)
[Difficulty-weight production shards](../../build/test-results/native-decd1-deae0-difficulty-weight/active-composition.json)

`DED37–DED72` preserves the attachment-source choices, the two
bypasses, and the original stores. Unchanged i386 matched all 17
sites across 106 cases with 42 fault boundaries and 106 ordered
stores. Trace resumed at the next original instruction after both
read and write callbacks. Both production shards compiled.
[Attachment-source qualification](../../build/test-results/native-ded37-deae0-attachment-source/physical-parity.json)
[Attachment-source production shards](../../build/test-results/native-ded37-deae0-attachment-source/active-composed-alias.json)

`DED79–DEDA4` preserves the constant branch and scalar blend
around the original `DED80 → D3750 → DED85` call. The i386
comparison matched 116 cases with 96 actual child returns,
24 fault boundaries, and 198 ordered stores. Both production
shards compiled.
[Effect-blend qualification](../../build/test-results/native-ded79-deae0-effect-blend/physical-parity.json)
[Effect-blend production shards](../../build/test-results/native-ded79-deae0-effect-blend/active-composed-alias.json)

`DEDAD–DEE71` prepares the arguments for the original call at
`DEE73`. It preserves all 12 stack pushes and the material
branches, including aliases in argument reads. Unchanged i386
matched 194 cases with 146 fault boundaries and 2,113 ordered
stores. Trace resumed after read, write, and push providers. Both
production shards compiled.
[Effect-arguments qualification](../../build/test-results/native-dedad-deae0-effect-arguments/physical-parity.json)
[Effect-arguments production shards](../../build/test-results/native-dedad-deae0-effect-arguments/active-composed-alias.json)

`DEE78–DEEC3` preserves all nine stack pushes before the
original `DEEC5 → 1EDE60 → DEECA` call. Unchanged i386
matched 165 cases with 130 fault boundaries and 840 ordered
stores. Both production shards compiled.
[Response-arguments qualification](../../build/test-results/native-dee78-deae0-response-arguments/physical-parity.json)
[Response-arguments production shards](../../build/test-results/native-dee78-deae0-response-arguments/active-composed-alias.json)

The native return-word stores at `DEE73` and `DEEC5` preserve
the genuine calls to `E65A0` and `1EDE60`. Unchanged i386
matched 96 caller cases, including 32 complete child returns
and 32 stack fault boundaries. Both production shards compiled.
[Response-call qualification](../../build/test-results/native-deae0-response-calls/physical-parity.json)
[Response-call production shards](../../build/test-results/native-deae0-response-calls/active-composed-alias.json)

`DEECA–DEECE` reads the original selector and uses the
authenticated six-entry jump table, which has five distinct
destinations. Unchanged i386 matched 72 cases, including 24
fault boundaries across the two reads. Both production
shards compiled.
[Jump-table qualification](../../build/test-results/native-deeca-deae0-effect-dispatch/physical-parity.json)
[Jump-table production shards](../../build/test-results/native-deeca-deae0-effect-dispatch/active-composed-alias.json)

`DEED5–DEF2D` retains the scalar division, flag result, four
stack pushes, and the original argument state at the `DEF2F`
call boundary. Unchanged i386 matched 168 cases with 72 fault
boundaries. Both production shards compiled.
[Dispatch-arguments qualification](../../build/test-results/native-deed5-deae0-effect-dispatch-arguments/physical-parity.json)
[Dispatch-arguments production shards](../../build/test-results/native-deed5-deae0-effect-dispatch-arguments/active-composed-alias.json)

`DEF2F–DEF3E` preserves the genuine `1EE3D0` call and the
parent's `RET 8`. The physical test matched 49 cases, including
28 complete child returns and eight complete parent returns.
The sealed-cursor test matched both same-page grouped POPs and
cross-page scalar restores. Both production shards compiled.
[Final return qualification](../../build/test-results/native-def2f-deae0-effect-return/physical-parity.json)
[Grouped restore qualification](../../build/test-results/native-def2f-deae0-effect-return/grouped-parity.json)
[Final return production shards](../../build/test-results/native-def2f-deae0-effect-return/active-composed-alias.json)

`DEF41–DEF6E` and `DEF71–DEF97` preserve their separate
jump-table entries, the genuine calls to `1EE610` and
`1EEA50`, and the original returns. Their unchanged-i386
comparisons matched 65 and 104 cases respectively. Both
production shards compiled for each branch. These branches
had zero visits in the five-workload replay.
[Linked return qualification](../../build/test-results/native-def41-deae0-linked-effect-return/qualification.json)
[Linked return production shards](../../build/test-results/native-def41-deae0-linked-effect-return/active-composition.json)
[Flagged return qualification](../../build/test-results/native-def71-deae0-flagged-effect-return/qualification.json)
[Flagged return production shards](../../build/test-results/native-def71-deae0-flagged-effect-return/active-composed-alias.json)

`DEF9A–DEFEE` preserves the eight original stores in the
extended effect frame, including reads that alias earlier stores.
`DEFF4–DF01C` retains the original object-root call and both
outgoing branches. Unchanged i386 matched 144 and 96 cases
respectively, including 84 genuine `BCFB0` child calls.
Both production shards compiled with these cold stages.
[Extended frame qualification](../../build/test-results/native-def9a-deae0-extended-effect-frame/physical-parity.json)
[Extended frame production shards](../../build/test-results/native-def9a-deae0-extended-effect-frame/active-composed-alias.json)
[Object-root qualification](../../build/test-results/native-deff4-deae0-root-lookup/physical-parity.json)
[Object-root production shards](../../build/test-results/native-deff4-deae0-root-lookup/active-composed-alias.json)

`DF022–DF038` preserves the original `BBE00` and `BC200`
calls and their return addresses. The original-i386 comparison
matched 78 cases, including 18 complete two-child return chains
and 24 stack fault boundaries. The following `DF03D–DF056`
block matched 136 cases, including aliased stack arguments and
72 read and write fault boundaries. Both production shards
compiled with these stages.
[Original-velocity qualification](../../build/test-results/native-df022-deae0-origin-velocity/qualification.json)
[Original-velocity production shards](../../build/test-results/native-df022-deae0-origin-velocity/active-composed-alias.json)
[Contact-arguments qualification](../../build/test-results/native-df03d-deae0-contact-arguments/physical-parity.json)
[Contact-arguments production shards](../../build/test-results/native-df03d-deae0-contact-arguments/active-composed-alias.json)

`DF05C–DF063` preserves the original `1864E0` call and
both exits from its result test. Unchanged i386 matched
80 cases, including 40 complete child returns, 16 stack
fault boundaries, and separate original fixtures for both
result values. Both production shards compiled.
[Contact-result qualification](../../build/test-results/native-df05c-deae0-contact-result/physical-parity.json)
[Contact-result production shards](../../build/test-results/native-df05c-deae0-contact-result/active-composed-alias.json)

`DF065–DF07E` preserves the three original stack arguments
and their order before the call at `DF07F`. Unchanged i386
matched 128 cases, including overlapping stack reads and 64
fault boundaries. Both production shards compiled.
[Distance-arguments qualification](../../build/test-results/native-df065-deae0-distance-arguments/physical-parity.json)
[Distance-arguments production shards](../../build/test-results/native-df065-deae0-distance-arguments/active-composed-alias.json)

The `DF07F` call preserves the `E82A0` entry and `DF084` return
address. Unchanged i386 reached the genuine child entry in 32
cases and matched eight call-stack fault boundaries. Separate
original-hardware cases exercised both `E82A0` return instructions.
[Effect-distance call qualification](../../build/test-results/native-df07f-deae0-effect-distance-call/qualification.json)
[Effect-distance call production shards](../../build/test-results/native-df07f-deae0-effect-distance-call/active-composition.json)

The `E82A0–E82BA` Combat Action prologue has native bindings for
12 original sites. Unchanged i386 matched 72 complete prologue
cases and 108 stack-write fault cases. Nine further original runs
reached the genuine `E82BC → E1B40` entry and preserved its
`E82C1` return address. Both production variants compiled.
[Combat Action opening qualification](../../build/test-results/native-e82a0-combat-action-opening/qualification.json)
[Combat Action opening production composition](../../build/test-results/native-e82a0-combat-action-opening/active-composition.json)

`E82C1–E8393` adds 48 native sites for descriptor lookup, the original
`BBE00` and `E3310` calls, and attachment coordinates. Physical TU1.5
matched 104 complete passages, 64 genuine child returns, and 117
fault cases. Both production variants compiled. The opening and this
block account for 60 of 397 sites in `E82A0`.
[Combat Action attachment qualification](../../build/test-results/native-e82c1-combat-action-effect-attachment/qualification.json)
[Combat Action attachment production composition](../../build/test-results/native-e82c1-combat-action-effect-attachment/active-composition.json)

The linked witness exercised all 48 attachment sites in four
`E82A0` activations up to the original `11FA50` entry. The same
binary counted 198 translated parent statements in rollback and eight
in native mode, retiring 190 executions at the selected sites. The
paired Zanzibar and Armory workloads matched their captures and
recorded zero entries for this owner.
[Combat Action linked accounting](../../build/test-results/native-e82c1-combat-action-effect-attachment-linked/paired-runtime.json)

`E8397–E83AB` adds nine native sites while preserving the original
`11FA50` and `E18D0` call targets and their return addresses.
Physical TU1.5 matched 32 returns from each child, 64 nested
`B1720` returns, and 84 ordered fault cases. Both production
variants compiled.
[Combat Action orientation qualification](../../build/test-results/native-e8397-combat-action-attachment-orientation/qualification.json)
[Combat Action orientation production composition](../../build/test-results/native-e8397-combat-action-attachment-orientation/active-composition.json)

`E83B0–E83E4` adds the ten-site vector delta between the original
calls to `E18D0` and `30BD0`. Physical TU1.5 matched
40 complete passages and 12 ordered fault cases, covering rounding
controls, subnormals, and NaN operand order. Both production variants
compiled. The native blocks cover 79 of 397 `E82A0` sites.
[Combat Action delta qualification](../../build/test-results/native-e83b0-combat-action-effect-delta/qualification.json)
[Combat Action delta production composition](../../build/test-results/native-e83b0-combat-action-effect-delta/active-composition.json)

`E83EA–E8445` adds 23 native sites for the original normalization
call, the bypass to `E85F6`, and preparation of the first ray call.
Physical TU1.5 covered 96 paths, including 20 bypasses, 36 complete
normalization returns, and eight additional original ray entries.
[First-ray setup qualification](../../build/test-results/native-e83ea-combat-action-first-ray/qualification.json)
[First-ray setup production composition](../../build/test-results/native-e83ea-combat-action-first-ray/active-composition.json)

`E844B–E84C6` adds the 24-site first ray call and result block.
Physical TU1.5 matched the six ray arguments and five complete
child returns, including one hit and four misses. The two result
paths rejoin at `E84CA`. The ordinary and accounted variants
compiled. These bindings cover 126 of the 397 original `E82A0` sites.
[First-ray result qualification](../../build/test-results/native-e844b-combat-action-first-ray-result/qualification.json)
[First-ray result production composition](../../build/test-results/native-e844b-combat-action-first-ray-result/active-composition.json)

`E84CA–E84E9` adds 12 native sites for the second ray call and
its result branch. Physical TU1.5 completed 60 original second-ray
returns, including 12 hits and 48 misses, plus five complete
first-and-second-ray chains. The 60 injected faults include 18
inside the original child. With this block, `E82A0` has 138 native
sites and 259 remaining translated sites.
[Second-ray qualification](../../build/test-results/native-e84ca-combat-action-second-ray/qualification.json)
[Second-ray production composition](../../build/test-results/native-e84ca-combat-action-second-ray/active-composition.json)

`E84EF–E85F2` adds the 53 sites that resolve the second ray and
rejoin at `E85F6`. Both compilers matched 187 supported quiet
comparisons, including five actual original post-ray handoffs and
62 fault boundaries. Four unmasked FP controls exercised the
existing refusal before owner entry. The compiled production aliases
bring `E82A0` to 191 of 397 native sites.
[Second-ray result qualification](../../build/test-results/native-e84ef-combat-action-second-ray-result/qualification.json)
[Second-ray result production composition](../../build/test-results/native-e84ef-combat-action-second-ray-result/active-composition.json)

`E85F6–E8650` covers the effect selector and the branch that uses
`E1B40`. Physical TU1.5 completed 95 routes, including 41 genuine
child returns, and exercised 76 ordered fault boundaries. The other
branch, `E8652–E86B0`, preserves the original `1864E0` contact query
and the `BBE00` object-point fallback. Physical TU1.5 completed 16
miss chains through both children and 48 separate comparisons from
the nonzero result branch at `E867D`. Those 48 tests start at the
branch with a supplied result byte. The 54 fault comparisons include
the original pushes, calls, and result stores.
[Selector qualification](../../build/test-results/native-e85f6-combat-action-effect-selector/qualification.json)
[Alternate contact qualification](../../build/test-results/native-e8652-combat-action-alternate-contact/qualification.json)

`E86B3–E8784` preserves the vector projection, normalization, and
x87 spill. Physical TU1.5 covered all 52 sites in 72 complete routes
and 44 fault cases. `E8787–E87F9` publishes the result in original
order, including 24 early returns and 72 genuine orientation calls
that returned at `E87FE`. The comparison covered 73 additional fault
cases and aliasing between the source and destination vectors.
Ordinary and accounted production aliases compiled with these
stages and the native opening call at `E82BC`.
[Direction qualification](../../build/test-results/native-e86b3-combat-action-ray-direction/qualification.json)
[Result publication qualification](../../build/test-results/native-e8787-combat-action-result-publication/qualification.json)
[Combat Action production composition](../../build/test-results/native-e82a0-combat-action-current/active-composition.json)

`E87FE–E88F5` covers the 68-site orientation tail. It keeps the
original `11FA50` return edge, both angle stores, and the original
`RET 12`. Physical TU1.5 matched 64 completed returns and 44 ordered
fault cases. Thirteen inputs placed the first angle store over a later
operand. The exact ordinary and accounted production aliases now
bind all 397 sites in the parent `E82A0` routine.
[Orientation tail qualification](../../build/test-results/native-e87fe-combat-action-orientation-tail/qualification.json)

One accounted x86-64 engine linked the active parent and contact-query
child into the pinned donor. Its native and rollback runs each completed
ten original public-entry fixtures. Those fixtures covered four short
returns, four long orientation returns, and two genuine `1864E0` miss
chains through `BBE00`. Both modes matched the original returned GP,
EFLAGS, x87 and XMM state, persistent bank bytes, and the order of 74
external child calls. Across 280 visited parent sites, rollback executed
1,941 translated statements and the native parent executed zero. The
public fixtures took the original ray bypass. The two ray calls have
their separate physical comparisons above.
[Public-entry replay and runtime accounting](../../build/test-results/native-e82a0-combat-action-current/paired-runtime.json)

A separate physical fixture reached both ray calls from the public
`E82A0` entry and returned normally in four cases. The first ray
returned a miss at `E8450` and the second returned a hit at `E84E7`
in each case. The fixture uses the original attachment correction and
the authored BSP from the earlier ray tests.
[Physical public-entry two-ray replay](../../build/test-results/native-e82a0-public-entry-two-rays/preflight.json)

The expanded linked x86-64 comparison includes those four ray cases.
Both modes matched all 14 complete original returns, their persistent
memory and returned CPU state, and the order of 114 external calls.
Across 366 original parent sites, the rollback executed 3,271
translated statements and the native parent executed zero.
[Expanded public-entry runtime accounting](../../build/test-results/native-e82a0-combat-action-current/paired-runtime-with-rays.json)

Twenty-four additional physical position and facing cases completed
both original calls. Nine reached a first-ray miss and second-ray
hit, four reached a first-ray hit and second-ray miss, and eleven
missed both rays.
[Position sweep](../../build/test-results/native-e82a0-public-entry-two-rays/sweep-preflight.json)
[Reversed-axis sweep](../../build/test-results/native-e82a0-public-entry-two-rays/reversed-axis-preflight.json)

In the `1864E0` contact-query child, admission, contact-data setup, and
the shared epilogue now bind 50 sites. The physical comparison matched
97 cases, including eight calls from the original `E8678` instruction.
The result scan at `18663D–1866C4` adds 38 sites and matched 130 cases,
including 42 faults and overlapping outputs. The initial production
composition binds 88 of 184 sites in this child. The Havok path that
produces a genuine positive contact is still open.
[Contact-query qualification](../../build/test-results/native-1864e0-combat-action-contact-query/physical-parity.json)
[Result-scan qualification](../../build/test-results/native-18663d-combat-action-contact-selection/physical-parity.json)
[Contact-query production composition](../../build/test-results/native-1864e0-combat-action-contact-query/active-composition.json)

The fraction initialization and signed-count split at `18657D`, plus
the floating-point control restoration at `186744`, add 19 sites.
The comparison matched 63 physical cases and 117 genuine CRT child
returns. The native `186578 → 1CE080 → 18657D` call then adds one site.
Its 46 physical cases cover the original entry and return packet,
including rejected, inaccessible, and split stack writes. The current
shape-pair setup adds 39 sites and covers both genuine loop reentries,
46 original shape-type calls and returns, and the input to the indexed
call at `186636`. The indexed call now preserves the provider's table
read, the return-word store, and the dynamic target. Physical TU1.5
completed eight genuine calls through the default `31D400` child after
the original table initialization. The production composition binds
148 of 184 sites at this checkpoint. The 36 later sites form the
positive-contact loop. This indexed-call fixture covers the default
agent.
[Contact-control qualification](../../build/test-results/native-18657d-combat-action-contact-controls/physical-parity.json)
[Mask-call qualification](../../build/test-results/native-186578-combat-action-mask-call/physical-parity.json)
[Shape-pair qualification](../../build/test-results/native-1865a3-combat-action-shape-dispatch/physical-parity.json)
[Indexed agent-call qualification](../../build/test-results/native-186636-combat-action-agent-call/physical-parity.json)
[Indexed agent-call production composition](../../build/test-results/native-186636-combat-action-agent-call/active-composition.json)

The last 36 sites, `1866C6–18673E`, release owned contact storage and
advance the two shape loops. Physical TU1.5 matched 48 continuations
and 134 ordered faults, including two buffers allocated and released
by the original Havok pool. Both compilers matched the original
registers, flags, floating-point state and observed stores. The exact
ordinary and accounted Combat Action sources now bind 184 of 184
sites in the parent routine. A separate original registration fixture
completed the reverse transformed-sphere agent, published its
closest-point record, and reached the parent `RET 12` with all three
tested separations.
[Pair cleanup qualification](../../build/test-results/native-1866c6-combat-action-pair-cleanup/physical-parity.json)
[Complete contact-query production composition](../../build/test-results/native-1866c6-combat-action-pair-cleanup/active-composition.json)
[Registered sphere returns on original i386](../../build/test-results/native-186636-combat-action-agent-call/original-registered-contact-returns.json)

One disposable linked engine replayed all four original contact-query
returns in each mode, covering three registered reverse-sphere contacts
and one default-agent miss. Both modes matched the original return
registers, FP state, persistent bytes and typed contact records. The
parent completed with zero translated statements in native mode and
667 in rollback. The replay reached 175 of the parent's 184 sites.
[Linked contact-query accounting](../../build/test-results/native-1866c6-combat-action-pair-cleanup/paired-runtime.json)

The `1CE080` FP exception-mask wrapper now binds all 11 sites. It
preserves the original cdecl call to `32B3D6` and the ordered `STMXCSR`
store, read, mask update and reload. Both compiler profiles matched 32
complete original calls and 45 ordered fault boundaries across the
engine's admitted FP control states. The native wrapper executed zero
translated statements across those cases, down from 568 in rollback.
The ordinary and accounted Combat Action sources both compile.
[FP mask qualification](../../build/test-results/native-1ce080-combat-action-fp-mask/physical-parity.json)
[FP mask production composition](../../build/test-results/native-1ce080-combat-action-fp-mask/active-composition.json)

The `E8900` Combat Action predicate binds all 47 sites and preserves
the calls at `E81A8`, `E81F0`, and `E81FD`. Physical TU1.5 exercised
both outcomes of all nine conditional branches, 304 complete cases,
18 read faults, and 12 returns from those three call sites.
[Predicate qualification](../../build/test-results/native-e8900-combat-action-predicate/qualification.json)
[Predicate production composition](../../build/test-results/native-e8900-combat-action-predicate/active-composition.json)

The `E8110` melee admission and result routine now binds all 126 sites.
The physical cases cover both accepted actor paths, all six genuine
local calls to `E82A0` and `E8900`, and all three original `RET 8` sites.
Ordinary and accounted Combat Action compile with all three stages active.
A single linked engine replayed 16 original public entries in each mode.
Each mode matched the original state and completed 24 `E82A0` and 24
`E8900` calls. The native path ran zero translated `E8110` statements
across 107 visited parent sites, down from 920 in rollback.
[Melee admission qualification](../../build/test-results/native-e8110-combat-action-melee-admission/qualification.json)
[Melee child-call qualification](../../build/test-results/native-e8187-combat-action-melee-queries/qualification.json)
[Melee result production composition](../../build/test-results/native-e8202-combat-action-melee-result/active-composition.json)
[Linked melee accounting](../../build/test-results/native-e8110-combat-action-linked/paired-runtime.json)

The World bitmap scan and early return bind 29 sites in the original
`230F60` routine, registered as `22C660`. Physical TU1.5 matched 18
early returns, 15 row-loop handoffs, and 20 ordered faults. The next
24-site phase looks up the object row, validates the handle, and
calculates the XYZ displacement. It covered all 11 read-fault sites
and the genuine null-pointer fault at `230FE4`. The final 12-site
stage preserves the indexed table read, both distance branches, and
the bitmap-loop reentry. It matched real table faults and complete
original `RET 4` calls. The exact ordinary and recursively accounted
compositions now bind all 65 sites for TU1.5. A same-binary Zanzibar
four-player replay completed 2,375 calls in each mode and produced
identical frame hashes. The native routine executed zero translated
statements, down from 518,745 in rollback. The disposable build used
the exact owner compiled at `-O1` over the pinned engine donor.
[World bitmap scan qualification](../../build/test-results/native-230f60-world-object-bitmap-scan/qualification.json)
[World row-vector qualification](../../build/test-results/native-230fa7-world-object-row-vector/qualification.json)
[World distance qualification](../../build/test-results/native-231004-world-object-distance/qualification.json)
[World object-scan production composition](../../build/test-results/native-231004-world-object-distance/active-composition.json)
[Zanzibar runtime accounting](../../build/test-results/native-230f60-world-object-paired/paired-runtime.json)

The World closest-point routine `30D350`, registered as `309860`,
now binds all 45 sites. The physical comparison covered three
`RET 12` paths, five genuine `MOVAPS` alignment faults and 43
ordered read and write faults. A same-binary four-player Zanzibar
replay completed 15,487 calls per mode with identical inputs and
final frame hashes. Native execution ran zero translated statements
in this routine, down from 350,206 in rollback.
[Closest-point physical qualification](../../build/test-results/native-30d350-gsk-closest-points/qualification.json)
[Closest-point production composition](../../build/test-results/native-30d350-gsk-closest-points/active-composition.json)
[Closest-point Zanzibar runtime accounting](../../build/test-results/native-30d350-gsk-closest-points/paired-runtime.json)

World `2E4F30`, registered as `2E1430`, now binds all 23 sites. The
physical comparison covered 108 complete calls, both outcomes of the
genuine child, and 35 ordered faults. The paired stock Zanzibar replay
completed 19,920 calls and 79 calls to `3038C0` in each mode with identical
captured frames and inputs. Native execution ran zero translated
statements in the parent, down from 259,434 in rollback.
[Dispatch-flag qualification](../../build/test-results/native-2e4f30-gsk-dispatch-flag/qualification.json)
[Dispatch-flag production composition](../../build/test-results/native-2e4f30-gsk-dispatch-flag/active-composition.json)
[Dispatch-flag Zanzibar runtime accounting](../../build/test-results/native-2e4f30-gsk-dispatch-flag/paired-runtime.json)

Vehicle Update `B9770`, registered as `B8630`, binds all 47 sites. It
preserves the ordered three-word position and orientation copies, their
aliasing behavior, and the notification through real `B7E50`. The physical
comparison matched 96 complete calls, 18 genuine notification returns, and
41 ordered read and write faults. Both production aliases compile.
The paired stock Zanzibar replay matched the pinned inputs and final frame
in both modes. Each mode completed 7,168 calls. The native routine ran zero
translated statements, down from 298,352 in rollback.
[Vehicle pose qualification](../../build/test-results/native-b9770-vehicle-pose-update/qualification.json)
[Vehicle pose production composition](../../build/test-results/native-b9770-vehicle-pose-update/active-composition.json)
[Vehicle pose Zanzibar runtime accounting](../../build/test-results/native-b9770-vehicle-pose-update/paired-runtime.json)

The World copy of shape-key compaction `1F6FA0`, registered as `1F26B0`,
now binds all 35 sites. It keeps the original shape-filter call to
`1F76A0` and shifts rejected keys out in their original order. The
physical cases covered empty, all-kept, all-rejected, and mixed arrays,
including 36 complete calls, 112 filter returns, and 21 ordered faults.
Both ordinary and accounted World sources compile with the active binding.
The paired stock Zanzibar replay matched the pinned inputs and final frame.
Both modes completed 5,824 parent calls and 22,590 genuine `1F76A0` calls.
The native parent ran zero translated statements, down from 262,798 in
rollback.
[Shape-key compaction qualification](../../build/test-results/native-1f6fa0-world-shape-key-compaction/qualification.json)
[Shape-key compaction production composition](../../build/test-results/native-1f6fa0-world-shape-key-compaction/active-composition.json)
[Shape-key compaction Zanzibar runtime accounting](../../build/test-results/native-1f6fa0-world-shape-key-compaction/paired-runtime.json)

`DF084–DF0C7` preserves the original distance comparison and
both paths into the store at `DF0C1`. The physical test covered
258 cases, 78 fault boundaries, all four x87 rounding modes,
and the committed pop observed after the single-precision spill.
`DF0CC–DF12B` then preserves the original attachment and tag
lookups up to the genuine call at `DF12F`. Both stages passed
ordinary and accounted production compilation.
[Effect-distance qualification](../../build/test-results/native-df084-deae0-effect-distance/qualification.json)
[Effect-distance production shards](../../build/test-results/native-df084-deae0-effect-distance/active-composed-alias.json)
[Attachment-lookup qualification](../../build/test-results/native-df0cc-deae0-attachment-lookup/physical-parity.json)
[Attachment-lookup production shards](../../build/test-results/native-df0cc-deae0-attachment-lookup/active-composed-alias.json)

`DF12F–DF149` preserves the two original calls, their return addresses
and both paths to `DF151`. Unchanged i386 matched 134 cases, including
24 complete child chains, 62 fault cases and 454 ordered stores.
Both production shards compiled with the eight-site block bound.
[Attachment-scalar qualification](../../build/test-results/native-df12f-deae0-attachment-scalar/qualification.json)
[Attachment-scalar production shards](../../build/test-results/native-df12f-deae0-attachment-scalar/active-composed-alias.json)

`DF151–DF1C9` publishes the attachment record and rejoins at the
genuine `DF1CD → 11FA50` call. Unchanged i386 matched 64 complete
cases and 27 fault cases. Both production shards compiled with all
25 sites bound.
[Attachment-record qualification](../../build/test-results/native-df151-deae0-attachment-record/qualification.json)
[Attachment-record production shards](../../build/test-results/native-df151-deae0-attachment-record/active-composition.json)

`DF1CD–DF1E1` keeps the `11FA50` and `E18D0` child calls and
their original stack contracts. Unchanged i386 completed 16 returns
from each direct child and 32 nested `B1720` returns on the short
route. The comparison covered 56 fault cases, and both production
shards compiled to object code.
[Attachment-call qualification](../../build/test-results/native-df1cd-deae0-attachment-orientation/qualification.json)
[Attachment-call production shards](../../build/test-results/native-df1cd-deae0-attachment-orientation/active-composition.json)

`DF1E6–DF21A` publishes all three position deltas in the original
order. Unchanged i386 matched 40 complete cases and 72 fault cases.
The ordinary and accounted Live Support shards compiled to object code.
[Attachment-delta qualification](../../build/test-results/native-df1e6-deae0-attachment-delta/qualification.json)
[Attachment-delta production shards](../../build/test-results/native-df1e6-deae0-attachment-delta/active-composition.json)

`DF220–DF22C` preserves the original normalization call and both
successors. Unchanged i386 matched 36 genuine normalization returns
and three fault cases. The `DF232–DF27F` path then prepares all six
arguments for the first ray query. Unchanged i386 matched 72 complete
cases and 88 fault cases. Both production shards compiled with these
stages bound. Ray traversal dispatches through the existing
`16C620` owner.
[Direction-gate qualification](../../build/test-results/native-df220-deae0-effect-direction-gate/qualification.json)
[Direction-gate production shards](../../build/test-results/native-df220-deae0-effect-direction-gate/active-composed-alias.json)
[Ray-arguments qualification](../../build/test-results/native-df232-deae0-ray-arguments/qualification.json)
[Ray-arguments production shards](../../build/test-results/native-df232-deae0-ray-arguments/active-composition.json)

`DF28A–DF300` covers the original hit projection and miss vector
copy from the first ray query. Unchanged i386 matched 96 complete
cases and 23 fault cases. The following `DF304–DF31A` stage prepares
all six arguments for the second query. Unchanged i386 matched 56
complete cases and 84 fault cases, including the six stack stores
across page boundaries.
[First-ray result qualification](../../build/test-results/native-df28a-deae0-ray-first-result/qualification.json)
[First-ray result production shards](../../build/test-results/native-df28a-deae0-ray-first-result/active-composed-alias.json)
[Second-ray arguments qualification](../../build/test-results/native-df304-deae0-followup-ray-arguments/qualification.json)
[Second-ray arguments production shards](../../build/test-results/native-df304-deae0-followup-ray-arguments/active-composition.json)

`DF324–DF429` covers a miss, a hit rejected by the original
projection comparison and a hit that adjusts the position. Unchanged
i386 matched 96 complete cases and 31 fault cases. Both production
shards compiled with the 53-site block bound.
[Second-ray result qualification](../../build/test-results/native-df324-deae0-ray-second-result/qualification.json)
[Second-ray result production shards](../../build/test-results/native-df324-deae0-ray-second-result/active-composed-alias.json)

The `DF285` and `DF31F` call sites preserve the original entry into
`16C620` and both return addresses. Native and rollback tests
matched 16 original child entries and 64 stack-write fault cases,
including 32 unmapped or split-page accesses. Both ordinary and
accounted production shards compiled, including the existing
partly native `16C620` body.
[Ray-call qualification](../../build/test-results/native-df285-df31f-deae0-ray-calls/physical-parity.json)
[Ray-call production shards](../../build/test-results/native-df285-df31f-deae0-ray-calls/active-composed-alias.json)

`16C908–16CA8D` makes the observed ray's optional cluster-model test and
hit publication native. Physical TU1.5 exercised all 102 sites, including
the three plane-test successors, the x87 spill and comparison, the fraction
rejections, and the plane publication in both orientations. The two
qualifications cover 116 complete passages and 69 ordered fault cases.
Ordinary and accounting-enabled production shards passed compilation checks.
[Cluster plane qualification](../../build/test-results/native-16c908-collision-ray-cluster-plane/qualification.json)
[Cluster hit qualification](../../build/test-results/native-16c9b8-collision-ray-cluster-hit/qualification.json)
[Cluster model production composition](../../build/test-results/native-16c908-collision-ray-cluster-plane/active-composed-alias.json)

The paired Live Support replay matched frames, inputs, and the campaign
trace across 25,006 `16C620` calls in Zanzibar at one and four players,
Coagulation and Burial Mounds at four players, and the Armory.
Every sampled call returned through the previously native whole-ray
bridge. The two cluster-model stages had zero visits in this replay.
[Paired collision-ray replay](../../build/test-results/native-16c908-collision-ray-cluster-plane/paired-live.json)

The rejection, publication, and no-structure entries at `16CA98`,
`16CAA7`, and `16CAB3` now reach the native object query. Physical
TU1.5 matched 64 complete passages and four rejected reads across the
new entries and the existing no-model entry. Both production variants
compiled.
[Cluster-object entry qualification](../../build/test-results/native-16ca98-collision-ray-cluster-object-entry/qualification.json)
[Cluster-object entry production composition](../../build/test-results/native-16ca98-collision-ray-cluster-object-entry/active-composed-alias.json)

`16CBB7–16CC1A` adds the 33-site observed object-shape path in Live
Support. The physical fixture covered every site and both exits, with
56 normal cases, 36 fault cases, and original returns from `16C370`
and `BA9E0`. Ordinary and recursively accounted production shards
compiled.
[Object-shape qualification](../../build/test-results/native-16cbb7-collision-ray-object-shape/qualification.json)
[Object-shape production composition](../../build/test-results/native-16cbb7-collision-ray-object-shape/active-composition.json)

`16CDB4–16CE94` makes the final clearance adjustment and `RET 24`
native. Physical TU1.5 exercised all 61 sites, both clearance repeat
edges, and the original `11E600` and `14CDB0` calls. The native and
rollback paths matched across 60 returns and 48 faults. The fixture
counted 4,970 translated statements in rollback and zero in native mode.
The parent and both children compiled in ordinary and accounted
production shards.
[Clearance qualification and accounting](../../build/test-results/native-16cdb4-collision-ray-clearance/physical-parity.json)
[Clearance production composition](../../build/test-results/native-16cdb4-collision-ray-clearance/active-composed-alias.json)

The cleanup joins at `16CC53` and `16CC58` add the final three
addresses needed for static Live Support coverage. Physical TU1.5
matched 48 normal exits and 24 fault cases, with 96 translated
statements in rollback and zero in the native fixture. The combined
Live Support audit found native code naming all 560 original PCs and
an explicit retained branch for an unsupported x87 state. The AI
Frame ray is a separate production owner with its own required-call
dispatch and needs an independent fallback conversion.
[Cleanup qualification](../../build/test-results/native-16cc53-collision-ray-cluster-cleanup/physical-parity.json)
[Cleanup production composition](../../build/test-results/native-16cc53-collision-ray-cluster-cleanup/active-composed-alias.json)
[Two-owner site audit](../../build/test-results/native-16cc53-collision-ray-cluster-cleanup/dual-owner-site-audit.json)

The AI Frame copy now uses the physically qualified kernels for 125
cluster-model, object-query entry, and cluster-iteration sites.
Admission verifies the selected TU1.5 operands and the prepared AI
x87 spill form. Another 33 object-shape sites use the AI copy's
original required-owner dispatch for `16C370`. The physical check
preserved its return word, stack cleanup, and fault handback.
The ordinary and instruction-accounted AI Frame variants compiled.
[AI cluster production composition](../../build/test-results/native-ai-16c620-cluster-model/active-composition.json)
[AI cluster iteration qualification](../../build/test-results/native-ai-16cc20-cluster-iteration/qualification.json)
[AI object-shape qualification](../../build/test-results/native-16cbb7-ai-frame-shape/qualification.json)
[AI object-shape production composition](../../build/test-results/native-16cbb7-ai-frame-shape/active-composition.json)

The AI clearance tail adds 61 native sites and preserves its
required-owner dispatch to `11E600` and local `14CDB0` call. Its 116
physical cases include 60 original returns, 48 provider faults, and
eight interruptions at the required-owner boundary. The fixture
counted 5,250 translated statements in rollback and zero in native
mode. The ordinary and accounted production shards compiled.
[AI clearance qualification and accounting](../../build/test-results/native-16cdb4-ai-frame-clearance/physical-parity.json)
[AI clearance production composition](../../build/test-results/native-16cdb4-ai-frame-clearance/active-composed-alias.json)

The AI opening through `16C6DC` adds 46 native sites. Physical TU1.5
completed 16 paths with genuine returns from both local children,
`16B940` and `1E68E0`, and exercised 60 ordered fault boundaries.
The production variants compiled.
[AI ray opening qualification](../../build/test-results/native-ai-16c620-opening/qualification.json)
[AI ray opening production composition](../../build/test-results/native-ai-16c620-opening/active-composition.json)

The AI BSP-result block `16C6E1–16C7BF` covers 62 sites. The
original image yielded 12 rejected contacts and 24 published hits,
with 62 ordered fault boundaries. The original successors
`16C7C1` and `16C7C4` stay distinct.
[BSP-result qualification](../../build/test-results/native-ai-16c6e1-bsp-result/qualification.json)
[BSP-result production composition](../../build/test-results/native-ai-16c6e1-bsp-result/active-composition.json)

The 78-site AI cluster setup and selection block matched 52 complete
original passages and 55 ordered faults. The instance epoch increment
at `16C852` now publishes its flags when the write commits.
[Cluster-selection qualification](../../build/test-results/native-ai-16c7c1-cluster-selection/qualification.json)
[Cluster-selection production composition](../../build/test-results/native-ai-16c7c1-cluster-selection/active-composition.json)

The AI object-bounds stage `16CB3D–16CBB5` covers 33 sites,
including the local `120FA0` call and four result paths. Physical
TU1.5 exercised 20 genuine child returns and 17 ordered faults.
The native variable shift preserves the x86 flags observed before
the following `TEST`.
[Object-bounds qualification](../../build/test-results/native-ai-16cb3d-object-bounds/qualification.json)
[Object-bounds production composition](../../build/test-results/native-ai-16cb3d-object-bounds/active-composition.json)

The AI endpoint and contact preparation stage `16CC53–16CDAE`
covers 85 sites and preserves its two required-owner calls and
three local `14CDB0` calls. The physical comparison covered 143
cases, including 72 normal exits, 59 provider fault boundaries,
and 12 interruptions at required-owner calls. The fixture counted
5,676 translated statements in rollback and zero in native mode.
[AI endpoint qualification and accounting](../../build/test-results/native-16cc53-ai-frame-endpoint/physical-parity.json)
[AI endpoint and shared Live wrappers production composition](../../build/test-results/native-16cc53-ai-frame-endpoint/active-composed-alias.json)

The AI cluster-query request at `16CABA–16CB37` covers the
remaining 37 parent addresses. The original image returned 12 times
from each local child `24DC90`, `16E360`, and `BA970`. The
fixture also started at the original instance-result continuation with
a supplied positive result to exercise its two completion paths.
Both compilers matched 27 ordered parent faults. The combined
ordinary and accounted owner audit covers all 560 original sites
in the supported observed route.
[Cluster-query qualification](../../build/test-results/native-ai-16caba-cluster-query/qualification.json)
[Whole AI Frame ray production audit](../../build/test-results/native-ai-16caba-cluster-query/active-composition.json)

The linked overlay used the public AI Frame entry for five
physical TU1.5 ray fixtures, including one hit. With the observed
path selected, the original return registers, floating-point state,
and persistent fixture bytes matched. Rollback executed 776
translated parent statements at 245 distinct sites. Native executed
zero. The persistent byte comparison excludes the 6 KiB stack
scratch below the entry stack pointer. A separate 3,200-tick Cairo
simulation matched across default, observed native, and rollback
roles, with zero entries to the AI Frame ray in each role.
[AI Frame linked instruction accounting](../../build/test-results/native-ai-16c7c1-cluster-selection/paired-runtime.json)

`3038C0` adds the 12-site native GSK contact-pair eligibility check to
World and Contact, with distinct TU1.5 and Map Pack 1.1 address mappings.
Physical comparisons covered 96 returns and 64 ordered fault cases.
Both ordinary and accounted variants compiled to object code in each owner.
[GSK pair qualification](../../build/test-results/native-3038c0-gsk-contact-pair/qualification.json)
[GSK pair production composition](../../build/test-results/native-3038c0-gsk-contact-pair/active-composition.json)

`DF42D–DF496` preserves the `E1B40` call and both scalar choices
after its return. Unchanged i386 reached both original `E1B40` returns,
with 32 complete child chains and 72 fault cases in the parent.
[Effect-scalar qualification](../../build/test-results/native-df42d-deae0-effect-scalar-adjustment/physical-parity.json)
[Effect-scalar production shards](../../build/test-results/native-df42d-deae0-effect-scalar-adjustment/active-composed-alias.json)

The separate `E1B40` body is native across all 53 original sites.
Unchanged i386 matched 48 direct fixtures, 16 returns through three
original caller sites and 234 fault cases. The native body preserves
both original `RET 8` paths and the `BBE00` child.
[Knockback query qualification](../../build/test-results/native-e1b40-effect-knockback-query/qualification.json)
[Knockback query production shards](../../build/test-results/native-e1b40-effect-knockback-query/active-composition.json)

`DF49F–DF53D` preserves both entries into the default-effect frame,
the guard branches and the nine ordered stores. Unchanged i386
matched 281 cases, 185 fault boundaries and 1,122 ordered stores.
Both production shards compiled with all 29 sites bound.
[Default-effect qualification](../../build/test-results/native-df49f-deae0-default-effect-frame/physical-parity.json)
[Default-effect production shards](../../build/test-results/native-df49f-deae0-default-effect-frame/active-composed-alias.json)

`DF542–DF56E` preserves the effect-record child call, the grouped saved
register restore and the original `RET 8`. Unchanged i386 matched 60
complete child chains and 12 fault cases, with matching native and rollback
execution. Both production shards compiled with all 13 sites bound.
The separate `1EEB00` Combat Action body also has a native binding.
Its physical comparison matched 36 complete returns and 32 fault cases.
[Publication return qualification](../../build/test-results/native-df542-deae0-publish-return/qualification.json)
[Publication return production shards](../../build/test-results/native-df542-deae0-publish-return/active-composed-alias.json)
[Effect-record writer qualification](../../build/test-results/native-1eeb00-effect-record/qualification.json)
[Effect-record writer production composition](../../build/test-results/native-1eeb00-effect-record/active-composition.json)

`DF571–DF589` binds six original parent sites and preserves
the `E7F30` service call. Unchanged i386 completed 24 original
`E7F30` returns to `DF58E`. Both parent production shards
compiled. The five-workload replay had zero visits to this route.
[Final-transform arguments qualification](../../build/test-results/native-df571-deae0-final-transform-arguments/qualification.json)
[Final-transform arguments production shards](../../build/test-results/native-df571-deae0-final-transform-arguments/active-composition.json)

World now resolves `DF589 → E7F30` through the native effect transform
and its native animation query, blend weight, two channel samplers and
vector sampler. The six component bodies cover 408 original sites.
World also binds the original `DF5A9 → 1D57C0` descriptor query and
`DF5BF → 1EEAA0` transform copy. The public World probe matched
52 unchanged-i386 returns in each of quiet and store-observed execution.
Twenty cases cover unattached, base, override, secondary and blended
attachments. Sixteen cases each cover the descriptor lookup and transform
copy. Both modes matched final registers, floating-point state, and
the writable fixture bank while executing the linked child owners.
[Effect transform qualification](../../build/test-results/native-e7f30-effect-transform/qualification.json)
[Animation query qualification](../../build/test-results/native-1d5f80-animation-translation/qualification.json)
[Channel qualification](../../build/test-results/native-1ceeb0-1cef30-animation-channel/qualification.json)
[Vector sampler qualification](../../build/test-results/native-213010-animation-vector-sample/qualification.json)
[Descriptor query qualification](../../build/test-results/native-1d57c0-animation-descriptor/qualification.json)
[Transform copy qualification](../../build/test-results/native-1eeaa0-effect-transform-copy/qualification.json)
[Public World comparison](../../build/test-results/native-e7f30-world-dispatch/qualification.json)

`DF58E–DF5CE` now completes the transformed-effect branch with both
native World leaves and the existing body-position owner. Unchanged
i386 matched 64 complete parent returns and all 192 original child
returns, including every descriptor result and both grouped and scalar
saved-register restores. The previously accepted five-workload replay
recorded zero visits to this branch.
[Transform-return qualification](../../build/test-results/native-df58e-deae0-transform-return/qualification.json)
[Transform-return production shards](../../build/test-results/native-df58e-deae0-transform-return/active-composition.json)

### Lens Draw device state

The eight-site `4044B0–4044CA` entry preserves both original
branches and all four ordered stores. The unchanged-i386 comparison
matched 116 cases, including 20 fault boundaries. Ordinary and
accounted production dispatch matched both original successors. In
the counted dispatch probe, the two calls went from 18 translated
executions to two, retiring eight per call.
[Lens Draw i386 qualification](../../build/test-results/native-4044b0-lens-draw-state/qualification.json)
[Lens Draw production dispatch](../../build/test-results/native-4044b0-lens-draw-state/active-composition.json)

`4045D7–40467D` publishes the Lens Draw packet through three
original `REP MOVSD` copies. The native code preserves both
directions, overlap, and restart state at a partial write.
Unchanged i386 matched 406 cases, including 358 fault boundaries
and six genuine unmapped-destination faults. Both combined
production aliases compiled. Two runs of the production phase
retired 162 translated executions, 81 per completed packet.
[Packet publication qualification](../../build/test-results/native-4045d7-lens-packet-publication/qualification.json)
[Packet publication production phase](../../build/test-results/native-4045d7-lens-packet-publication/active-composition.json)

`404532–404596` preserves device setup and the successor call
`4045A2 → 404BC0 → 4045A7`. Unchanged i386 matched 103 cases
with 73 fault boundaries, including both guard-page PUSH faults
and all three boundaries around the device-register OR. Both
production aliases compiled with all three Lens Draw stages.
The six focused executions retired all 140 translated statements,
with 21, 24, or 25 per call according to the route.
[Device setup qualification](../../build/test-results/native-404532-lens-device-setup/qualification.json)
[Device setup production phase](../../build/test-results/native-404532-lens-device-setup/active-composition.json)

`4045A7–4045C2` preserves direct and returned-call entries and
the ordered device snapshot copy. The original-i386 test covered
410 cases, including 342 REP fault boundaries. In the focused
production probe, the native phase retired 66 translated statements
per copy and three per bypass.
[Device snapshot qualification](../../build/test-results/native-4045a7-lens-device-snapshot/qualification.json)
[Device snapshot production phase](../../build/test-results/native-4045a7-lens-device-snapshot/active-composition.json)

`40467F–4046A6` and `4046A7–4046B2` preserve the extended
and short packet returns, including original device-pointer
publication. Unchanged i386 matched 123 cases, including 32
complete returns and 91 fault boundaries. The focused production
probe recorded 38 translated statements with rollback and zero
with the native stage.
[Packet-return qualification](../../build/test-results/native-40467f-lens-packet-return/qualification.json)
[Packet-return production phase](../../build/test-results/native-40467f-lens-packet-return/active-composition.json)

`4045C8–4045D2` preserves the bypass and original
`4000D0` call. The focused production probe retired all
16 translated parent statements across four calls and
matched both genuine child returns and their instruction counts.
The original-i386 comparison covered 49 cases, including
eight complete child returns and 33 fault boundaries.
[Packet-seam qualification](../../build/test-results/native-4045c8-lens-packet-seam/qualification.json)
[Packet-seam production phase](../../build/test-results/native-4045c8-lens-packet-seam/active-composition.json)

`404598–4045A2` preserves the original growth-path call and
`4045A7` return. Unchanged i386 matched 130 cases, including
24 genuine `404BC0` short-path returns. The focused production
probe retired 20 translated parent statements across four calls.
[Device-growth qualification](../../build/test-results/native-404598-lens-device-growth/qualification.json)
[Device-growth production phase](../../build/test-results/native-404598-lens-device-growth/active-composition.json)

The final `4044CC–404531` zero-state route brings the Lens Draw parent
to 132 of 132 original sites. Unchanged i386 matched 152 cases, including
16 complete parent returns and 136 fault cases. The public entry comparison
matched all four zero and positive routes across ordinary and accounted
builds. Each route had zero translated parent statements with the native
stages enabled. The separate `4000D0` allocator still recorded 81 translated
statements per visit in the three cases that called it.
[Zero-state qualification](../../build/test-results/native-4044cc-lens-zero-state/qualification.json)
[Lens Draw public entry comparison](../../build/test-results/native-4044cc-lens-zero-state/active-composition.json)
[Complete Lens Draw parent inventory](../../build/test-results/native-4044cc-lens-zero-state/site-inventory.json)

A same-binary instrumented replay covered Zanzibar with one and four
players, four-player Coagulation and Burial Mounds, and Armory. All
3,887 parent calls returned in both modes. The native mode retired all
742,427 translated Lens Draw parent statements. Frames, input streams,
the Armory trace and every other Lens Draw accounting row matched.
[Five-workload Lens Draw replay](../../build/test-results/native-4044cc-lens-zero-state/paired-live.json)

### Physical-result activity closure (2026-11-25)

The final `E4A40` classification, notification, impulse publication,
and decay stages retired 160,894 translated executions. All 4,250
calls across five same-binary replays returned with zero translated
owner executions. Frame, trace, replay and child counters matched.
[Qualification evidence](../../build/test-results/native-e4a40-final-branches/qualification.json)

### Multiplayer finish slot closure (2026-11-25)

The weapon and hot-slot batch retired the remaining 112,595 sampled
instructions in `1F0670`. All 16,771 calls in the three paired
workloads returned with zero translated owner executions. Frames,
the Armory trace, and genuine child-call counts matched. The active
binding now covers all 586 original sites. Unchanged i386 exercised
all 382 sites outside the paired workload coverage in 127 cases with
32 faults. The same 127 quiet cases executed via the current
specialized owner with zero translated statements. The whole-engine
replay with the final slot binding is queued.
[Active cold-slot proof](../../build/test-results/native-player-finished-1f0670/cold-slots-active-physical-proof.json)

The two measured batches retired 439,398 translated instruction
executions. [Batch receipt](../../build/test-results/native-103657-death-cycle-activity/native-runtime-batch-20261125.json)

### Physics, broadcast, normalization, and unit-motion batch (2026-11-28)

Seven additional TU1.5 owners are now ported into clean `*_systems.hpp` game
logic + thin boundary adapters, validated by `tools/validate_native_frame_misc_tu15.py`
(8,000 seeded comparisons, 2,000 census, 2,000 ordered verify replay, ASan/UBSan,
100% branch coverage, 0 surviving mutants), and bound by default in `BOUND`
(328 bound owners total) and `cmake/NativeTu15FrameMisc.cmake` across ten
generated unit copies:

| Entry | Kernel | Bound copies | Branches | Mutants | Live MP verified calls (8 maps) |
|---|---|---:|---:|---:|---:|
| `BD8B0` | Object-type broadcast (`native_tu15_object_type_broadcast`) | 2 (`physics_live_support`, `source_combat_action`) | 3/3 | 14/14 | 1,979 (8/8 maps) |
| `4EFA0` | 3D vector normalize (`native_tu15_vector3_normalize`) | 2 (`source_effect_particle_frame`, `source_combat_action`) | 2/2 | 14/14 | 84,464 (8/8 maps) + 270 Armory |
| `307B50` | Convex plane-slab raycast (`native_tu15_plane_slab_raycast`) | 1 (`physics_live_support`) | 10/10 | 18/18 | 5,438 (5/8 maps) |
| `20FBB0` | Havok contact effect (`native_tu15_havok_contact_effect`) | 1 (`physics_live_support`) | 6/6 | 13/13 | 7,280 (8/8 maps) |
| `185670` | Havok swept-sphere cast (`native_tu15_havok_swept_sphere_cast`) | 1 (`physics_live_support`) | 18/18 | 14/14 | 4,565 (8/8 maps) |
| `D05A0` | Unit acceleration update (`native_tu15_unit_acceleration_update`) | 1 (`physics_live_support`) | 23/23 | 18/18 | 20,606 (8/8 maps) + 890 Armory |
| `E18D0` | Unit aim correction (`native_tu15_unit_aim_correction`) | 2 (`physics_live_support`, `source_ai_frame`) | 11/11 | 15/15 | 42,765 (8/8 maps) + 739 Armory |

All 29 unit headers passed `tools/check_frame_misc_unit_headers.py` (`units failing: 0`).
The fresh perf binary (`build-perf-4k60/halo2_native`, SHA256 `0e377d69167d0a8c...`) passed:
- **Armory 3-role parity (300 frames)**: `default`, `reference`, and `verify`
  all matched identically (`fa37799eff3ece2e` / `trace=591fd4841baa`, 0 validation
  messages, 1,899 live ordered replay calls verified).
- **8-map MP verify sweep** (`--workers 1`: Coagulation 1p/4p, Headlong 4p,
  Zanzibar 1p, Containment 4p, Burial Mounds 4p, Turf 1p, Waterworks 4p):
  `8 identical, 0 different`, verifying **167,097** live calls and **6,948,461**
  ordered memory accesses (3,083,631 stores) across all seven owners with zero
  differences. Receipts are under `build/test-results/round-20261128-batch7/`
  and `build/test-results/small-owners-20261123/validator-{bd8b0,4efa0,307b50,20fbb0,185670,d05a0,e18d0}.json`.

### Character physics, capsule sweep, vehicle suspension, sandbox attachment, and object function batch (2026-11-28)

Seven more hot TU1.5 owners (~2.05M measured observations) are now ported into
clean `*_systems.hpp` game logic + thin boundary adapters, validated by
`tools/validate_native_frame_misc_tu15.py` (8,000 seeded comparisons, 2,000
census, 2,000 ordered verify replay, ASan/UBSan, 100% branch coverage, 0
surviving mutants), and bound by default in `BOUND` (335 bound owners total)
and `cmake/NativeTu15FrameMisc.cmake` across eight generated unit copies:

| Entry | Kernel | Bound copies | Branches | Mutants | Live MP verified calls (8 maps) |
|---|---|---:|---:|---:|---:|
| `16B4E8` | Sandbox object attachment (`native_tu15_sandbox_object_attachment`) | 1 (`source_sandbox_special`) | 22/22 | 14/14 | 27,554 (8/8 maps) |
| `CDF30` | Unit facing clamp (`native_tu15_unit_facing_clamp`) | 2 (`physics_live_support`, `source_ai_frame`) | 13/13 | 14/14 | 25,388 (8/8 maps) + 900 Armory |
| `185190` | Physics capsule sweep (`native_tu15_physics_capsule_sweep`) | 1 (`physics_live_support`) | 24/24 | 14/14 | 5,757 (8/8 maps) |
| `F8BD0` | Vehicle suspension update (`native_tu15_vehicle_suspension_update`) | 1 (`physics_live_support`) | 34/34 | 14/14 | 3,200 (8/8 maps) |
| `1EDE60` | Character physics input (`native_tu15_character_physics_input`) | 1 (`physics_live_support`) | 22/22 | 14/14 | 13,800 (8/8 maps) + 890 Armory |
| `1F9C80` | Character ground contact (`native_tu15_character_ground_contact`) | 1 (`physics_live_support`) | 29/29 | 14/14 | 13,800 (8/8 maps) + 100 Armory |
| `BEC50` | Object function input eval (`native_tu15_object_function_input_eval`) | 1 (`physics_live_support`) | 37/37 | 14/14 | 117,199 (8/8 maps) + 2,402 Armory |

For `BEC50` verify-mode replay on MCC maps, the `physics_live_support` bridge
borrows the live bank's authenticated symbol namespace for the replay bank via
a scoped `halo2::SourceEffectCompiledSymbolsTu15` lease. All 32 generated unit
headers passed `tools/check_frame_misc_unit_headers.py` (`units failing: 0`).
The fresh perf binary (`build-perf-4k60/halo2_native`, SHA256
`11d7c9d27a4c3bf1...`) passed:
- **Armory 3-role parity (300 frames)**: `default`, `reference`, and `verify`
  all matched identically (`fa37799eff3ece2e` / `trace=591fd4841baa`, 0
  validation messages, 4,292 live ordered replay calls verified).
- **8-map MP verify sweep** (`--workers 1`: Coagulation 1p/4p, Headlong 4p,
  Zanzibar 1p, Containment 4p, Burial Mounds 4p, Turf 1p, Waterworks 4p):
  `8 identical, 0 different`, verifying **206,698** live MP calls and
  **9,519,872** ordered memory accesses (3,447,593 stores) across all seven
  owners on every map (8/8 maps each) with zero differences. Receipts are under
  `build/test-results/round-20261128-round2/` and
  `build/test-results/small-owners-20261123/validator-{16b4e8,cdf30,185190,f8bd0,1ede60,1f9c80,bec50}.json`.

### Character surface slide, effect attachment, animation mode resolve, MOPP oriented AABB, texture camera submit, and unit activity update batch (2026-11-29)

Six more hot TU1.5 owners are now ported into clean `*_systems.hpp` game logic +
thin boundary adapters, validated by `tools/validate_native_frame_misc_tu15.py`
(8,000 seeded comparisons, 2,000 census, 2,000 ordered verify replay, ASan/UBSan,
100% branch coverage, 0 surviving mutants), and bound by default in `BOUND`
(341 bound owners total) and `cmake/NativeTu15FrameMisc.cmake` across eight
generated unit copies:

| Entry | Kernel | Bound copies | Branches | Mutants | Live verified calls |
|---|---|---:|---:|---:|---:|
| `1FA510` | Character surface slide (`native_tu15_character_surface_slide`) | 1 (`physics_live_support`) | 53/53 | 14/14 | 12,720 MP (8/8 maps) + 100 Armory + 553 Cairo |
| `17C710` | Effect attachment submit (`native_tu15_effect_attachment_submit`) | 1 (`source_lens_flare`) | 37/37 | 14/14 | 90,338 MP (8/8 maps) + 900 Armory + 2,715 Cairo |
| `1D46A0` | Animation mode resolve (`native_tu15_animation_mode_resolve`) | 3 (`physics_live_support`, `source_ai_frame`, `source_ai_actor`) | 24/24 | 14/14 | 15,726 MP (8/8 maps) + 194 Armory + 2,457 Cairo |
| `30A020` | MOPP oriented AABB query (`native_tu15_mopp_oriented_aabb_query`) | 1 (`physics_live_support`) | 1/1 | 14/14 | 4,765 MP (7/8 maps) + 1,691 Armory + 561 Cairo |
| `2B9F0` | Texture camera submit (`native_tu15_texture_camera_submit`) | 1 (`source_texture_camera_producer`) | 6/6 | 14/14 | Validated (8,000 seeded / 4.53M stores / 115,755 children) |
| `DF880` | Unit activity update (`native_tu15_unit_activity_update`) | 1 (`physics_live_support`) | 50/50 | 14/14 | 13,800 MP (8/8 maps) + 890 Armory + 5,229 Cairo |

All 32 generated unit headers passed `tools/check_frame_misc_unit_headers.py`
(`units failing: 0`). The fresh perf binary (`build-perf-4k60/halo2_native`,
SHA256 `81a1bd38d9a33232...`) passed:
- **Armory 3-role parity (300 frames)**: `default`, `reference`, and `verify`
  all matched identically (`fa37799eff3ece2e` / `trace=591fd4841baa`, 0
  validation messages, 3,775 live calls and 369,599 ordered accesses verified).
- **8-map MP verify sweep** (`--workers 1`: Coagulation 1p/4p, Headlong 4p,
  Zanzibar 1p, Containment 4p, Burial Mounds 4p, Turf 1p, Waterworks 4p):
  `8 identical, 0 different`, verifying **137,349** live MP calls and
  **8,639,349** ordered memory accesses (3,914,773 stores) with zero differences.
- **Cairo Station SP verify (`sp:01b_spacestation:300`)**: `exit=0`, `0 differs`
  (`5dba7bd13c19bba5`), verifying **11,515** additional live SP calls and
  **1,070,259** ordered accesses (525,198 stores).
Receipts are under `build/test-results/round-20261129-round3/` and
`build/test-results/small-owners-20261123/validator-{1fa510,17c710,1d46a0,30a020,2b9f0,df880}.json`.

### Shadow cluster light submit, unit activity helpers, and player spawn/control update batch (2026-11-29)

Seven more hot TU1.5 owners are now ported into clean `*_systems.hpp` game logic +
thin boundary adapters, validated by `tools/validate_native_frame_misc_tu15.py`
(8,000 seeded comparisons, 2,000 census, 2,000 ordered verify replay, ASan/UBSan,
complete branch coverage, 0 surviving mutants), and bound by default in `BOUND`
(348 bound owners total) and `cmake/NativeTu15FrameMisc.cmake`:

| Entry | Kernel | Bound unit | Branches | Mutants | Live verified calls |
|---|---|---|---:|---:|---:|
| `135EA0` | Shadow cluster light submit (`native_tu15_shadow_cluster_light_submit`) | `source_shadow_frame` | 8/8 | 14/14 | Validated (8,000 seeded / 324,800 stores / 21,181 children) |
| `E6B30` | Unit airborne scream (`native_tu15_unit_airborne_scream`) | `physics_live_support` | 4/4 | 14/14 | Validated (8,000 seeded / 30,290 stores / 6,498 children) |
| `E69A0` | Unit ping state update (`native_tu15_unit_ping_state_update`) | `physics_live_support` | 34/34 | 14/14 | 407 MP (8/8 maps) |
| `E5C50` | Unit falling damage update (`native_tu15_unit_falling_damage_update`) | `physics_live_support` | 40/40 | 14/14 | 9,205 MP (8/8 maps) |
| `E61E0` | Unit airborne anim update (`native_tu15_unit_airborne_anim_update`) | `physics_live_support` | 45/46 (1 unreach.) | 14/14 | 77 Cairo SP |
| `14FEC0` | Player spawn & control update (`native_tu15_player_spawn_and_control_update`) | `physics_live_support` | 62/62 | 14/14 | 4,800 MP (8/8 maps) + 450 Armory + 450 Cairo SP |
| `E58D0` | Unit vehicle airborne alert (`native_tu15_unit_vehicle_airborne_alert`) | `physics_live_support` | 34/34 | 14/14 | Validated (8,000 seeded / 208,596 stores / 30,588 children) |

All 32 generated unit headers passed `tools/check_frame_misc_unit_headers.py`
(`units failing: 0`). The fresh perf binary (`build-perf-4k60/halo2_native`,
SHA256 `6fe0215f5f9430b1...`) passed:
- **Armory 3-role parity (300 frames)**: `default`, `reference`, and `verify`
  all matched identically (`fa37799eff3ece2e` / `trace=591fd4841baa`, 0
  validation messages, 450 live calls and 54,900 ordered accesses verified).
- **8-map MP verify sweep** (`--workers 1`: Coagulation 1p/4p, Headlong 4p,
  Zanzibar 1p, Containment 4p, Burial Mounds 4p, Turf 1p, Waterworks 4p):
  `8 identical, 0 different`, verifying **14,412** live MP calls and
  **1,719,604** ordered memory accesses (598,733 stores) with zero differences.
- **Cairo Station SP verify (`sp:01b_spacestation:300`)**: `exit=0`, `0 differs`
  (`5dba7bd13c19bba5`), verifying **527** additional live SP calls and
  **32,351** ordered accesses (6,598 stores).
Receipts are under `build/test-results/round-20261129-round4/` and
`build/test-results/small-owners-20261123/validator-{135ea0,e6b30,e69a0,e5c50,e61e0,14fec0,e58d0}.json`.

### Object partition detach, shadow caster/instanced-geometry, and AI prop/clump sweep batch (2026-11-29)

Seven more hot TU1.5 owners are now ported into clean `*_systems.hpp` game logic +
thin boundary adapters, validated by `tools/validate_native_frame_misc_tu15.py`
(8,000 seeded comparisons, 2,000 census, 2,000 ordered verify replay, ASan/UBSan,
complete branch coverage, 0 surviving mutants), and bound by default in `BOUND`
(355 bound owners total) and `cmake/NativeTu15FrameMisc.cmake`:

| Entry | Kernel | Bound unit | Branches | Mutants | Live verified calls |
|---|---|---|---:|---:|---:|
| `C3750` | Object partition detach (`native_tu15_object_partition_detach`) | `physics_live_support` | 15/17 (2 unreach.) | 14/14 | 133 MP (`zanzibar:1`, 51,699 accesses) |
| `31F40` | Shadow caster extents (`native_tu15_shadow_caster_extents`, self-recursive) | `source_shadow_frame` | 10/10 | 14/14 | 2,899 MP (`coagulation:1`, `zanzibar:1`, `turf:1`, 305,573 accesses) |
| `136030` | Shadow instanced geometry submit (`native_tu15_shadow_instanced_geometry_submit`) | `source_shadow_frame` | 18/18 | 14/14 | Validated (8,000 seeded / 329,679 stores / 30,106 children) |
| `20A0B0` | AI prop flagged sweep (`native_tu15_ai_prop_flagged_sweep`) | `source_ai_frame` | 15/17 (2 unreach.) | 14/14 | 465 Armory + 698 Cairo SP (778,712 accesses) |
| `20A630` | AI clump periodic sweep A (`native_tu15_ai_clump_periodic_sweep_a`) | `source_ai_frame` | 15/17 (2 unreach.) | 14/14 | 15 Armory + 23 Cairo SP (14,270 accesses) |
| `20A780` | AI clump periodic sweep B (`native_tu15_ai_clump_periodic_sweep_b`) | `source_ai_frame` | 15/17 (2 unreach.) | 14/14 | 8 Armory (128 accesses) |
| `209F40` | AI prop periodic tick update (`native_tu15_ai_prop_tick_update`) | `source_ai_frame` | 21/23 (2 unreach.) | 14/14 | 450 Armory + 675 Cairo SP (860,657 accesses) |

All 32 generated unit headers passed `tools/check_frame_misc_unit_headers.py`
(`units failing: 0`). The fresh perf binary (`build-perf-4k60/halo2_native`,
SHA256 `31e10cb2cf367d51...`) passed:
- **Armory 3-role parity (300 frames)**: `default`, `reference`, and `verify`
  all matched identically (`fa37799eff3ece2e` / `trace=591fd4841baa`, 0
  validation messages, 938 live calls and 75,517 ordered accesses verified).
- **8-map MP reference vs verify sweep** (`--workers 1`): `8 identical, 0
  different`, verifying **3,032** live MP calls and **357,272** ordered memory
  accesses (68,129 stores) with zero differences.
- **Cairo Station SP verify (`sp:01b_spacestation:450`)**: `exit=0`, `0 differs`
  (`0a2f71f943b98098`), verifying **1,396** live SP calls and **1,578,250**
  ordered accesses (11,644 stores).
Receipts are under `build/test-results/round-20261129-round5/`.

### Curve table sample and AI clump/prop rollup, timer, and order-update batch (2026-11-29, Round 6)

Seven more hot TU1.5 owners (9 generated unit copies, including previously
parked `17F8A0` across 3 units with exact 8-byte `FLD` trace support) are now
ported into clean `*_systems.hpp` game logic + thin boundary adapters,
validated by `tools/validate_native_frame_misc_tu15.py` (8,000 seeded
comparisons, 2,000 census, 2,000 ordered verify replay, ASan/UBSan, complete
branch coverage, 14/14 non-equivalent mutants rejected each), and bound by
default in `BOUND` (362 bound owners total) and `cmake/NativeTu15FrameMisc.cmake`:

| Entry | Kernel | Bound copies | Branches | Mutants | Live verified calls |
|---|---|---:|---:|---:|---:|
| `20A5D0` | AI clump active flag propagate (`native_tu15_ai_clump_active_flag_propagate`) | 1 (`source_ai_frame`) | 6/6 | 14/14 | 1,380 Cairo SP (31,142 accesses) |
| `20A6E0` | AI prop actor check (`native_tu15_ai_prop_actor_check`) | 1 (`source_ai_frame`) | 12/12 | 14/14 | 15 Armory (420 accesses) |
| `20A830` | AI clump stats rollup (`native_tu15_ai_clump_stats_rollup`) | 1 (`source_ai_frame`) | 21/21 | 14/14 | 720 Cairo SP (40,296 accesses) |
| `17F8A0` | Curve table sample (`native_tu15_curve_table_sample`) | 3 (`source_ai_frame`, `source_sandbox_special`, `source_lens_draw`) | 11/11 | 14/14 | 11,810 MP (8/8 maps) + 439 Armory |
| `20B620` | AI prop actor rollup (`native_tu15_ai_prop_actor_rollup`) | 1 (`source_ai_frame`) | 36/36 | 14/14 | 30 Armory (2,160 accesses) |
| `20A9E0` | AI clump prop timers (`native_tu15_ai_clump_prop_timers`) | 1 (`source_ai_frame`) | 14/16 (2 unreach.) | 14/14 | 12 Cairo SP + 8 Armory (50,648 accesses) |
| `20ACC0` | AI clump order update (`native_tu15_ai_clump_order_update`) | 1 (`source_ai_frame`) | 28/29 (1 unreach.) | 14/14 | Validated (8,000 seeded / 14/14 mutants) |

All 32 generated unit headers passed `tools/check_frame_misc_unit_headers.py`
(`units failing: 0`). The fresh perf binary (`build-perf-4k60/halo2_native`,
SHA256 `e624f14aff3f3d15...`) passed:
- **Armory 3-role parity (300 frames)**: `default`, `reference`, and `verify`
  all matched identically (`fa37799eff3ece2e` / `trace=591fd4841baa`, 0
  validation messages, 492 live calls and 14,031 ordered accesses verified).
- **8-map MP reference vs verify sweep** (`--workers 1`): `8 identical, 0
  different`, verifying **11,810** live MP calls of `Curve table sample`
  (`17F8A0`, including 10,034 calls on `waterworks:4`) and **54,525** ordered
  memory accesses with zero differences.
- **Cairo Station SP verify (`sp:01b_spacestation:450`)**: `exit=0`, `0 differs`
  (`0a2f71f943b98098`), verifying **2,112** live SP calls (`20A9E0`, `20A830`,
  `20A5D0`) and **121,958** ordered accesses (24,114 stores).
Receipts are under `build/test-results/round-20261129-round6/`.

### Complete `209F40` AI prop, actor, order, trigger, dialogue, and zone-iterator call tree (2026-11-29, Rounds 7 + 8)

Fourteen more TU1.5 campaign-AI owners (22 generated unit copies) are now ported
into clean `*_systems.hpp` game logic + thin boundary adapters, validated by
`tools/validate_native_frame_misc_tu15.py` (8,000 seeded comparisons, 2,000
census, 2,000 ordered verify replay, ASan/UBSan, complete reachable branch
coverage, 14/14 non-equivalent mutants rejected each — 196/196 mutants), and
bound by default in `BOUND` (376 bound owners total) and
`cmake/NativeTu15FrameMisc.cmake`. Together with Rounds 5 and 6, the entire
21-owner `209F40` AI prop/clump/actor/zone/order/trigger/dialogue call tree is
now 100% native:

| Entry | Kernel | Bound copies | Branches | Mutants | Live verified calls |
|---|---|---:|---:|---:|---:|
| `20CFF0` | AI prop actor iterator init (`native_tu15_ai_prop_actor_iter_init`) | 2 (`source_ai_frame`, `source_ai_actor`) | 3/3 | 14/14 | 8 Armory (88 accesses) |
| `1EA090` | AI actor active combat check (`native_tu15_ai_actor_active_combat_check`) | 1 (`source_ai_frame`) | 5/5 | 14/14 | 30 Armory (269 accesses) |
| `1E7880` | AI teams friendly check (`native_tu15_ai_teams_friendly_check`) | 1 (`source_ai_frame`) | 9/9 | 14/14 | Validated (8,000 seeded / 14/14) |
| `1E9460` | AI actor set active (`native_tu15_ai_actor_set_active`) | 3 (`source_ai_frame`, `source_ai_actor`, `physics_live_support`) | 6/6 | 14/14 | 2 Armory (22 accesses) |
| `20BEB0` | AI prop activate (`native_tu15_ai_prop_activate`) | 1 (`source_ai_frame`) | 6/6 | 14/14 | 1 Armory (33 accesses) |
| `20AEA0` | AI prop order update (`native_tu15_ai_prop_order_update`) | 1 (`source_ai_frame`) | 34/35 (1 unreach.) | 14/14 | 1,404 Cairo SP + 48 Armory (23,232 accesses) |
| `20A160` | AI prop activation sweep (`native_tu15_ai_prop_activation_sweep`) | 1 (`source_ai_frame`) | 38/41 (3 unreach.) | 14/14 | 23 Cairo SP + 16 Armory (46,199 accesses) |
| `1E96A0` | AI actor can activate (`native_tu15_ai_actor_can_activate`) | 3 (`source_ai_frame`, `source_ai_actor`, `physics_live_support`) | 12/13 (1 unreach.) | 14/14 | 18 Armory (234 accesses) |
| `1E9560` | AI actor cluster visible (`native_tu15_ai_actor_cluster_visible`) | 1 (`source_ai_frame`) | 12/13 (1 unreach.) | 14/14 | 15 Armory (285 accesses) |
| `29A9E0` | AI order transition eval (`native_tu15_ai_order_transition_eval`) | 1 (`source_ai_frame`) | 7/7 | 14/14 | Validated (8,000 seeded / 14/14) |
| `29AB30` | AI trigger condition eval (`native_tu15_ai_trigger_condition_eval`) | 1 (`source_ai_frame`) | 18/18 | 14/14 | Validated (8,000 seeded / 14/14) |
| `213D30` | AI dialogue event dispatch (`native_tu15_ai_dialogue_event_dispatch`) | 2 (`source_ai_frame`, `physics_live_support`) | 9/9 | 14/14 | 2 Armory (76 accesses) |
| `20D180` | AI prop zone iterator init (`native_tu15_ai_prop_zone_iter_init`) | 2 (`source_ai_frame`, `source_campaign_runtime`) | 19/19 | 14/14 | 1 Armory (29 accesses) |
| `20D2D0` | AI prop zone iterator next (`native_tu15_ai_prop_zone_iter_next`) | 2 (`source_ai_frame`, `source_campaign_runtime`) | 27/27 | 14/14 | 1 Armory (32 accesses) |

All 32 generated unit headers passed `tools/check_frame_misc_unit_headers.py`
(`units failing: 0`). The fresh perf binary (`build-perf-4k60/halo2_native`,
SHA256 `b43f429ff8eb7316...`) passed:
- **Armory 3-role parity (300 frames)**: `default`, `reference`, and `verify`
  all matched identically (`fa37799eff3ece2e` / `trace=591fd4841baa`, 0
  validation messages, **142** live calls and **4,174** ordered accesses across
  11 AI owners verified).
- **8-map MP reference vs verify sweep** (`--workers 1`): `8 identical, 0
  different` (`exit 0/0` on all 8 maps).
- **Cairo Station SP verify (`sp:01b_spacestation:450`)**: `exit=0`, `0 differs`
  (`0a2f71f943b98098`), verifying **1,427** live SP calls (`20AEA0`: 1,404;
  `20A160`: 23) and **66,325** ordered accesses (8,583 stores).
Receipts are under `build/test-results/round-20261129-round78/`.

### Hot render/frustum/light-constants + 13 full-file native completions (2026-11-29, Rounds 9 + 10)

Fifteen more TU1.5 owners (20 generated unit copies) are now ported into clean
`*_systems.hpp` game logic + thin boundary adapters, validated by
`tools/validate_native_frame_misc_tu15.py` (8,000 seeded comparisons, 2,000
census, 2,000 ordered verify replay, ASan/UBSan, complete reachable branch
coverage, 14/14 non-equivalent mutants rejected each — 210/210 mutants), and
bound by default in `BOUND` (391 bound owners total) and
`cmake/NativeTu15FrameMisc.cmake`. This batch ports the `#1` hottest unconverted
Armory routine (`166C90`, 1,268/frame) and `49790` (755/frame) and turns **13
entire generated `.cpp` units 100% native** (`0` unconverted functions each):

| Entry | Kernel | Bound copies | Branches | Mutants | Live verified calls |
|---|---|---:|---:|---:|---:|
| `49790` | GPU light shader constants packer (`native_tu15_light_constants_pack`) | 1 (`native_light_constants` -> **100% native**) | 30/30 | 14/14 | Validated (8,000 seeded / 14/14) |
| `166C90` | Render frustum plane builder (`native_tu15_render_frustum_build`) | 1 (`source_shadow_frame`) | 28/28 | 14/14 | 600 Armory (237,000 accesses / 57,600 stores) |
| `2CBD0` | Render visibility batch submit (`native_tu15_render_visibility_batch_submit`) | 1 (`source_shadow_frame`) | 32/32 | 14/14 | Validated (8,000 seeded / 14/14) |
| `C39B0` | Entry shape copy (`native_tu15_entry_shape_copy`) | 2 (`native_light_shape` -> **100% native**, `source_map_world_support`) | 3/3 | 14/14 | 312 Armory + 4 Cairo SP (14,536 accesses) |
| `166C30` | Shadow array swap (`native_tu15_shadow_array_swap`) | 1 (`source_shadow_array_swap` -> **100% native**) | 1/1 | 14/14 | 300 Armory (9,300 accesses / 3,300 stores) |
| `31B30` | Orthogonalize vector3d (`native_tu15_orthogonalize_vector3d`) | 1 (`source_first_person_light_pose` -> **100% native**) | 2/2 | 14/14 | Validated (8,000 seeded / 14/14) |
| `10B3D0` | Weapon HUD active check (`native_tu15_weapon_hud_active_check`) | 2 (`source_weapon_hud` -> **100% native**, `source_sandbox_special`) | 15/15 | 14/14 | Validated (8,000 seeded / 14/14) |
| `BD790` | Object name lookup (`native_tu15_object_name_lookup`) | 1 (`source_object_name_lookup` -> **100% native**) | 3/3 | 14/14 | Validated (8,000 seeded / 14/14) |
| `30E10` | Cinematic shadow control (`native_tu15_cinematic_shadow_control`) | 1 (`source_cinematic_shadow_control` -> **100% native**) | 7/7 | 14/14 | Validated (8,000 seeded / 14/14) |
| `FCE50` | CTF flag position (`native_tu15_ctf_flag_position`) | 1 (`source_ctf_flag_position` -> **100% native**) | 2/2 | 14/14 | Validated (8,000 seeded / 14/14) |
| `B3350` | Vehicle evasion (`native_tu15_vehicle_evasion`) | 1 (`source_vehicle_evasion` -> **100% native**) | 3/3 | 14/14 | Validated (8,000 seeded / 14/14) |
| `10FA30` | Aux object state allocator (`native_tu15_aux_object_state`) | 2 (`source_aux_object_state` -> **100% native**, `source_object_functions`) | 1/1 | 14/14 | 10 calls across Armory + 8 MP + Cairo SP (150 accesses) |
| `219080` | Collision instance storage (`native_tu15_collision_instance_storage`) | 3 (`source_collision_instance_storage` -> **100% native**, `source_final_startup_storage`, `source_map_world_support`) | 1/1 | 14/14 | 10 calls across Armory + 8 MP + Cairo SP (140 accesses) |
| `272200` | AI actor contact selector (`native_tu15_ai_actor_contact_selector`) | 1 (`source_ai_actor_contact_selector` -> **100% native**) | 3/3 | 14/14 | Validated (8,000 seeded / 14/14) |
| `1296E0` | Sound cache readiness query (`native_tu15_sound_cache_query`) | 1 (`source_sound_cache_query` -> **100% native**) | 6/6 | 14/14 | Validated (8,000 seeded / 14/14) |

All 44 generated unit headers passed `tools/check_frame_misc_unit_headers.py`
(`units failing: 0`). The fresh perf binary (`build-perf-4k60/halo2_native`,
SHA256 `d17f1dae80075340e4e3800f4985df035288e21b0d246df67d180c397efd68e9`) passed:
- **Armory 3-role parity (300 frames)**: `reference`, `native`, and `verify`
  all matched identically (`fa37799eff3ece2e` / `trace=591fd4841baa`, 0
  validation messages, **1,214** live calls and **260,681** ordered accesses
  verified across `166C90`, `C39B0`, `166C30`, `10FA30`, and `219080`).
- **8-map MP reference vs verify sweep** (`--workers 1`): `8 identical, 0
  different` (`exit 0/0` on all 8 maps).
- **Cairo Station SP verify (`sp:01b_spacestation:450`)**: `exit=0`, `0 differs`
  (`0a2f71f943b98098`).
Receipts are under `build/test-results/round-20261129-round9/`,
`build/test-results/round-20261129-round10/`, and
`build/test-results/round-20261129-round910/`.

### Audio/transparent/light/AI-placement/physics/renderer-state + 15 full-file native completions (2026-12-01, Rounds 11 + 12)

Twenty-one more TU1.5 owners (29 generated unit copies) are now ported into clean
`*_systems.hpp` game logic + thin boundary adapters, validated by
`tools/validate_native_frame_misc_tu15.py` (8,000 seeded comparisons, 2,000
census, 2,000 ordered verify replay, ASan/UBSan, complete reachable branch
coverage, 14/14 non-equivalent mutants rejected each — 294/294 mutants), and
bound by default in `BOUND` (412 bound owners total) and
`cmake/NativeTu15FrameMisc.cmake`. This batch turns **15 more entire generated
`.cpp` units 100% native** (`0` unconverted functions each):

| Entry | Kernel | Bound copies | Branches | Mutants | Live verified calls |
|---|---|---:|---:|---:|---:|
| `18B4C0` | Object material lookup (`native_tu15_object_material_lookup`) | 1 (`source_object_material` -> **100% native**) | 6/6 | 14/14 | Validated (8,000 seeded / 14/14) |
| `1C7F0` | Renderer pool init (`native_tu15_renderer_pool_init`) | 1 (`source_renderer_pool` -> **100% native**) | 1/1 | 14/14 | Validated (8,000 seeded / 14/14) |
| `127E00` | Sound random short (`native_tu15_sound_random_short`) | 1 (`source_sound_random_short` -> **100% native**) | 2/2 | 14/14 | Validated (8,000 seeded / 14/14) |
| `C3430` | Light pool update (`native_tu15_light_pool_update`) | 1 (`native_light_update` -> **100% native**) | 21/21 | 14/14 | Validated (8,000 seeded / 14/14) |
| `423B0` | Transparent group submit (`native_tu15_transparent_group`) | 1 (`source_transparent_group` -> **100% native**) | 26/26 | 14/14 | Validated (8,000 seeded / 14/14) |
| `387A1A` | Sound AC97 page release (`native_tu15_sound_ac97_page_release`) | 1 (`source_sound_ac97_page_release` -> **100% native**) | 1/1 | 14/14 | Validated (8,000 seeded / 14/14) |
| `21F960` | Sound range selection (`native_tu15_sound_range_selection`) | 2 (`source_sound_range_selection` -> **100% native**, `source_sound_permutation`) | 19/19 | 14/14 | Validated (8,000 seeded / 14/14) |
| `129470` | Sound channel unbind (`native_tu15_sound_channel_unbind`) | 1 (`source_sound_binding`) | 2/2 | 14/14 | Validated (8,000 seeded / 14/14) |
| `127D70` | Sound random scalar (`native_tu15_sound_random_scalar`) | 1 (`source_sound_random_scalar` -> **100% native**) | 1/2 (1 unreach) | 14/14 | Validated (8,000 seeded / 14/14) |
| `44C80` | Transparent collection (`native_tu15_transparent_collection`) | 1 (`source_transparent_collection` -> **100% native**) | 22/22 | 14/14 | Validated (8,000 seeded / 14/14) |
| `228220` | Sound class lookup (`native_tu15_sound_class_lookup`) | 3 (`source_sound_scalar`, `source_sound_startup`, `physics_live_support`) | 2/2 | 14/14 | 18 Armory + 7,887 MP + 127 Cairo SP (72,288 accesses) |
| `127B20` | Sound scalar query (`native_tu15_sound_scalar_query`) | 1 (`source_sound_scalar` -> **100% native**) | 3/3 | 14/14 | Validated (8,000 seeded / 14/14) |
| `12B1C0` | Sound channel rebind (`native_tu15_sound_channel_rebind`) | 1 (`source_sound_binding` -> **100% native**) | 1/1 | 14/14 | Validated (8,000 seeded / 14/14) |
| `1ECC80` | Character placement lookup (`native_tu15_character_placement_lookup`) | 1 (`source_campaign_ai_placement_settings`) | 4/4 | 14/14 | Validated (8,000 seeded / 14/14) |
| `20B980` | AI placement settings (`native_tu15_ai_placement_settings`) | 1 (`source_campaign_ai_placement_settings` -> **100% native**) | 12/12 | 14/14 | Validated (8,000 seeded / 14/14) |
| `324E60` | Body linear impulse (`native_tu15_body_linear_impulse`) | 1 (`source_body_impulse`) | 1/1 | 14/14 | Validated (8,000 seeded / 14/14) |
| `324F80` | Body point impulse (`native_tu15_body_point_impulse`) | 3 (`source_body_impulse` -> **100% native**, `physics_live_support`, `source_combat_action`) | 1/1 | 14/14 | 24 MP (1,536 accesses / 144 stores) |
| `179700` | Effect spawn on marker (`native_tu15_effect_spawn_on_marker`) | 2 (`source_script_effect`, `death_cycle_runtime`) | 2/2 | 14/14 | 14 MP (952 accesses / 784 stores) |
| `2AA360` | Script effect spawn (`native_tu15_script_effect_spawn`) | 1 (`source_script_effect` -> **100% native**) | 4/4 | 14/14 | Validated (8,000 seeded / 14/14) |
| `16AF0` | Renderer state reset (`native_tu15_renderer_state_reset`) | 2 (`source_renderer_state`, `source_effect_particle_draw`) | 2/2 | 14/14 | Validated (8,000 seeded / 14/14) |
| `1C190` | Renderer dither init (`native_tu15_renderer_dither_init`) | 1 (`source_renderer_state` -> **100% native**) | 5/5 | 14/14 | Validated (8,000 seeded / 14/14) |

All generated unit headers passed `tools/check_frame_misc_unit_headers.py`
(`units failing: 0`). The fresh perf binary (`build-perf-4k60/halo2_native`,
SHA256 `17a27ce5c9b858fc247742d678a361eb60c8a2f9b7598b0cc90cfa33560b8fce`) passed:
- **Armory 3-role parity (300 frames)**: `default`, `reference`, and `verify`
  all matched identically (`fa37799eff3ece2e` / `trace=591fd4841baa`, 0
  validation messages, 18 live `228220` calls and 162 ordered accesses verified).
- **8-map MP reference vs verify sweep** (`--workers 1`): `8 identical, 0
  different` (`exit 0/0` on all 8 maps), verifying **7,925** live MP calls and
  **73,471** ordered accesses (928 stores) across `228220`, `324F80`, and
  `179700` with zero differences.
- **Cairo Station SP verify (`sp:01b_spacestation:450`)**: `exit=0`, `0 differs`
  (`0a2f71f943b98098`), verifying **127** additional live SP calls and **1,143**
  ordered accesses with zero differences.
Receipts are under `build/test-results/round-20261129-round11/`,
`build/test-results/round-20261129-round12/`, and
`build/test-results/round-20261129-round1112/`.

### Receiver/result/cache/animation/dialogue/damage/scenario-light + 8 full-file native completions (2026-12-01, Round 13)

Nineteen more TU1.5 owners (28 generated unit copies) are now ported into clean
`*_systems.hpp` game logic + thin boundary adapters, validated by
`tools/validate_native_frame_misc_tu15.py` (8,000 seeded comparisons, 2,000
census, 2,000 ordered verify replay, ASan/UBSan, complete reachable branch
coverage, 258/258 non-equivalent mutants rejected), and bound by default in
`BOUND` (431 bound owners total). This batch turns **8 more entire generated
`.cpp` units 100% native** (`0` unconverted functions each):

| Entry | Kernel | Bound copies | Branches | Mutants | Live verified calls |
|---|---|---:|---:|---:|---:|
| `8FDB0` | Receiver noop stub (`native_tu15_receiver_noop_stub`) | 2 (`source_receiver_request`, `source_ai_frame`) | 1/1 | 6/6 | 23 MP (23 accesses) |
| `48E30` | Receiver request dispatch (`native_tu15_receiver_request_dispatch`) | 1 (`source_receiver_request`) | 1/1 | 14/14 | Validated (8,000 seeded / 14/14) |
| `47860` | Receiver request enqueue (`native_tu15_receiver_request_enqueue`) | 1 (`source_receiver_request` -> **100% native**) | 4/4 | 14/14 | 3,003 MP (75,075 accesses / 30,030 stores) |
| `19DA10` | Player result compare (`native_tu15_player_result_compare`) | 1 (`source_result_recording_support`) | 2/2 | 14/14 | Validated (8,000 seeded / 14/14) |
| `19DA60` | Team result compare (`native_tu15_team_result_compare`) | 1 (`source_result_recording_support`) | 2/2 | 14/14 | Validated (8,000 seeded / 14/14) |
| `878C0` | Session host match (`native_tu15_session_host_match`) | 1 (`source_result_recording_support` -> **100% native**) | 6/6 | 14/14 | 8 MP (64 accesses / 24 stores) |
| `1263C0` | Resource cache evictable (`native_tu15_resource_cache_evictable`) | 2 (`source_resource_cache_pressure`, `physics_live_support`) | 3/3 | 14/14 | 198 MP + 100 Cairo SP (2,086 accesses / 298 stores) |
| `126400` | Resource cache evict (`native_tu15_resource_cache_evict`) | 2 (`source_resource_cache_pressure`, `source_scene_device_constructor`) | 4/5 (1 unreach) | 14/14 | Validated (8,000 seeded / 14/14) |
| `125FB0` | Resource cache pressure (`native_tu15_resource_cache_pressure`) | 2 (`source_resource_cache_pressure` -> **100% native**, `source_scene_device_constructor`) | 6/6 | 14/14 | 11 MP + 5 Cairo SP (160 accesses / 80 stores) |
| `105420` | Unit action cancel check (`native_tu15_unit_action_cancel_check`) | 1 (`source_unit_animation_cancel`) | 2/2 | 14/14 | Validated (8,000 seeded / 14/14) |
| `116790` | Unit animation cancel (`native_tu15_unit_animation_cancel`) | 1 (`source_unit_animation_cancel` -> **100% native**) | 5/5 | 14/14 | Validated (8,000 seeded / 14/14) |
| `217310` | Dialogue team hostile (`native_tu15_dialogue_team_hostile`) | 3 (`source_dialogue_admission`, `source_ai_frame`, `physics_live_support`) | 9/9 | 14/14 | 10 Armory (60 accesses / 20 stores) |
| `217470` | Dialogue admission weight (`native_tu15_dialogue_admission_weight`) | 2 (`source_dialogue_admission` -> **100% native**, `source_ai_frame`) | 10/10 | 14/14 | Validated (8,000 seeded / 14/14) |
| `E89B0` | Damage receiver register (`native_tu15_damage_receiver_register`) | 1 (`source_damage_receiver`) | 3/3 | 14/14 | Validated (8,000 seeded / 14/14) |
| `1E9290` | Damage receiver create (`native_tu15_damage_receiver_create`) | 1 (`source_damage_receiver` -> **100% native**) | 13/13 | 14/14 | Validated (8,000 seeded / 14/14) |
| `C29F0` | Scenario lights spawn (`native_tu15_scenario_lights_spawn`) | 2 (`native_scenario_lights`, `source_multiplayer_engines`) | 10/10 | 14/14 | 1 Armory + 1 Cairo SP (664 accesses / 224 stores) |
| `C2550` | Scenario light create (`native_tu15_scenario_light_create`) | 2 (`native_scenario_lights` -> **100% native**, `source_multiplayer_engines`) | 11/11 | 14/14 | 5 Armory + 48 Cairo SP (1,510 accesses / 564 stores) |
| `1F5620` | Unit damage detach (`native_tu15_unit_damage_detach`) | 1 (`source_damage_feedback`) | 4/4 | 14/14 | Validated (8,000 seeded / 14/14) |
| `E3E20` | Unit damage feedback (`native_tu15_unit_damage_feedback`) | 1 (`source_damage_feedback` -> **100% native**) | 7/7 | 14/14 | Validated (8,000 seeded / 14/14) |

All generated unit headers passed `tools/check_frame_misc_unit_headers.py`
(`units failing: 0`). The fresh perf binary (`build-perf-4k60/halo2_native`,
SHA256 `7ec25ffa18facd2e3c79bed31a14b3affa8fc6ff576821ba09ba41e52e767c4a`) passed:
- **Armory 3-role parity (300 frames)**: `default`, `reference`, and `verify`
  all matched identically (`fa37799eff3ece2e` / `trace=591fd4841baa`, 0
  validation messages, verifying 16 live calls and 468 ordered accesses across
  `217310`, `C2550`, and `C29F0`).
- **8-map MP reference vs verify sweep** (`--workers 1`): `8 identical, 0
  different` (`exit 0/0` on all 8 maps), verifying **3,243** live MP calls and
  **76,658** ordered accesses (30,307 stores) across `47860`, `1263C0`, `8FDB0`,
  `125FB0`, and `878C0` with zero differences.
- **Cairo Station SP verify (`sp:01b_spacestation:450`)**: `exit=0`, `0 differs`
  (`0a2f71f943b98098`), verifying **154** live SP calls and **2,516** ordered
  accesses (739 stores) across `1263C0`, `C2550`, `125FB0`, and `C29F0` with
  zero differences.
Receipts are under `build/test-results/round-20261129-round13/` and
`build/test-results/round-20261129-round13-live/`.

### Round 14 — 27 Native Owners (44 Bound Copies, 11 Entire Units 100% Native)

Twenty-seven more owners (44 bound copies across 21 generated units) were ported
to clean native C++ (`*_systems.hpp` pure logic + thin `Port<State>`/`Memory`
boundary adapter + `frame_misc_harness` comparison test), validated through
`tools/validate_native_frame_misc_tu15.py` (8,000 seeded comparisons, 2,000
census, 2,000 ordered verify replay, ASan/UBSan, complete reachable branch
coverage, 209/209 non-equivalent mutants rejected), and bound by default in
`BOUND` (458 bound owners total). This batch turns **11 more entire generated
`.cpp` units 100% native** (`0` unconverted functions each), and added 9
standalone static/test targets (`halo2_bink_memory_startup_tu15`,
`halo2_cache_startup_tu15`, `halo2_clock_startup_tu15`,
`halo2_level_handles_startup_tu15`, `halo2_state_context_startup_tu15`,
`halo2_sound_configuration_cpu_tu15`, `halo2_workshop_titles_tu15`,
`halo2_workshop_unit_controls_tu15`, `workshop_camera_start_tests`) to
`halo2_specialize_native_target` in `CMakeLists.txt` so their generated units
compile specialized into native code rather than raw translated bodies:

| Entry | Kernel | Bound copies | Branches | Mutants | Live verified calls |
|---|---|---:|---:|---:|---:|
| `387BB5` | Sound DMA counter init (`native_tu15_sound_dma_counter_init`) | 2 (`source_sound_dma_storage`, `source_sound_sdk`) | 1/1 | 4/4 | 1 Armory + 8 MP + 1 Cairo SP (20 accesses / 10 stores) |
| `3879CB` | Sound DMA alloc (`native_tu15_sound_dma_alloc`) | 1 (`source_sound_dma_storage`) | 3/3 | 10/10 | Validated (8,000 seeded / 10/10) |
| `38E71C` | Sound DMA descriptor alloc (`native_tu15_sound_dma_descriptor_alloc`) | 1 (`source_sound_dma_storage` -> **100% native**) | 2/2 | 8/8 | Validated (8,000 seeded / 8/8) |
| `11F3F0` | Virtual alloc topdown (`native_tu15_virtual_alloc_topdown`) | 4 (`source_startup_sound_storage`, `source_final_startup_storage`, `source_renderer_transparent_storage`, `source_ui_script_startup`) | 2/2 | 6/6 | 15 Armory + 120 MP + 15 Cairo SP (1,350 accesses / 900 stores) |
| `33B3AC` | Virtual alloc wrapper (`native_tu15_virtual_alloc_wrapper`) | 8 (`source_startup_sound_storage`, `source_sandbox_special`, `physics_live_support`, `source_final_startup_storage`, `source_render_object_startup`, `source_renderer_debug_storage`, `source_renderer_transparent_storage`, `source_ui_script_startup`) | 2/2 | 8/8 | 22 Armory + 176 MP + 22 Cairo SP (2,860 accesses / 1,540 stores) |
| `140C80` | Hash table alloc (`native_tu15_hash_table_alloc`) | 4 (`source_final_startup_storage`, `source_effect_particle_draw`, `source_renderer_transparent_storage`, `source_scene_device_constructor`) | 2/2 | 9/9 | 2 Armory + 16 MP + 2 Cairo SP (540 accesses / 320 stores) |
| `1E0F0` | Transparent storage init (`native_tu15_transparent_storage_init`) | 2 (`source_effect_particle_draw`, `source_renderer_transparent_storage` -> **100% native**) | 4/4 | 10/10 | 1 Armory + 8 MP + 1 Cairo SP (360 accesses / 280 stores) |
| `21F3B0` | Sound chunk busy (`native_tu15_sound_chunk_busy`) | 1 (`source_sound_chunk_readiness`) | 4/4 | 8/8 | Validated (8,000 seeded / 8/8) |
| `1293F0` | Sound channel chunk pin (`native_tu15_sound_channel_chunk_pin`) | 1 (`source_sound_chunk_readiness`) | 2/2 | 9/9 | Validated (8,000 seeded / 9/9) |
| `128970` | Sound channel chunk ready (`native_tu15_sound_channel_chunk_ready`) | 1 (`source_sound_chunk_readiness`) | 3/3 | 9/9 | Validated (8,000 seeded / 9/9) |
| `21F260` | Sound chunk ensure ready (`native_tu15_sound_chunk_ensure_ready`) | 2 (`source_sound_chunk_readiness` -> **100% native**, `physics_live_support`) | 9/10 (1 unreach) | 12/12 | 5,894 MP (94,304 accesses / 35,364 stores) |
| `C2A80` | Effect light fade (`native_tu15_effect_light_fade`) | 1 (`source_effect_light_view`) | 6/6 | 10/10 | Validated (8,000 seeded / 10/10) |
| `C3300` | Effect light view update (`native_tu15_effect_light_view_update`) | 1 (`source_effect_light_view`) | 4/4 | 12/12 | Validated (8,000 seeded / 12/12) |
| `C35D0` | Effect lights update all (`native_tu15_effect_lights_update_all`) | 1 (`source_effect_light_view` -> **100% native**) | 6/6 | 10/10 | Validated (8,000 seeded / 10/10) |
| `22C100` | Startup state init (`native_tu15_startup_state_init`) | 1 (`source_startup_state` -> **100% native**) | 1/1 | 6/6 | Validated (8,000 seeded / 6/6) |
| `1E7710` | State context startup (`native_tu15_state_context_startup`) | 1 (`source_state_context_startup` -> **100% native**) | 2/2 | 8/8 | 1 Armory + 8 MP + 1 Cairo SP (710 accesses / 650 stores) |
| `2B27B0` | Workshop camera start (`native_tu15_workshop_camera_start`) | 2 (`source_workshop_camera_start` -> **100% native**, `source_workshop_script_builtins`) | 2/2 | 7/7 | Validated (8,000 seeded / 7/7) |
| `377460` | Bink memory handlers (`native_tu15_bink_memory_handlers`) | 1 (`source_bink_memory_startup`) | 1/1 | 4/4 | Validated (8,000 seeded / 4/4) |
| `3EC900` | Bink memory thunk (`native_tu15_bink_memory_thunk`) | 1 (`source_bink_memory_startup`) | 1/1 | 2/2 | Validated (8,000 seeded / 2/2) |
| `1589D0` | Bink memory startup (`native_tu15_bink_memory_startup`) | 1 (`source_bink_memory_startup` -> **100% native**) | 2/2 | 6/6 | Validated (8,000 seeded / 6/6) |
| `1A5410` | Level handles startup (`native_tu15_level_handles_startup`) | 1 (`source_level_handles_startup` -> **100% native**) | 4/4 | 11/11 | 1 Armory + 8 MP + 1 Cairo SP (1,590 accesses / 1,470 stores) |
| `2B2D80` | Workshop unit controls reset (`native_tu15_workshop_unit_controls_reset`) | 1 (`source_workshop_unit_controls`) | 1/1 | 4/4 | Validated (8,000 seeded / 4/4) |
| `2B2DA0` | Workshop unit controls active (`native_tu15_workshop_unit_controls_active`) | 1 (`source_workshop_unit_controls`) | 2/2 | 5/5 | Validated (8,000 seeded / 5/5) |
| `2AD5B0` | Workshop unit impervious (`native_tu15_workshop_unit_impervious`) | 1 (`source_workshop_unit_controls` -> **100% native**) | 4/4 | 8/8 | Validated (8,000 seeded / 8/8) |
| `38E8C9` | Sound APU HW init (`native_tu15_sound_apu_hw_init`) | 1 (`source_sound_configuration`) | 1/1 | 7/7 | Validated (8,000 seeded / 7/7) |
| `38E75B` | Sound APU FIFO config (`native_tu15_sound_apu_fifo_config`) | 1 (`source_sound_configuration`) | 2/2 | 9/9 | Validated (8,000 seeded / 9/9) |
| `388A1D` | Sound config reset (`native_tu15_sound_config_reset`) | 1 (`source_sound_configuration` -> **100% native**) | 4/4 | 7/7 | Validated (8,000 seeded / 7/7) |

All 80 generated unit headers passed `tools/check_frame_misc_unit_headers.py`
(`units failing: 0`). Auditing `build-perf-4k60/native-operands/` confirmed all
8 `halo2_native`-linked Round 14 units compile with `0` unconverted functions
(alongside the 3 standalone test/CPU libraries). The fresh perf binary
(`build-perf-4k60/halo2_native`, SHA256
`3bdafcb4db13f2180ac9a45a94a2b447c776bb63bc6c9ba3cfa28bf33078c67c`) passed:
- **Armory 3-role parity (300 frames)**: `default`, `reference`, and `verify`
  all matched identically (`fa37799eff3ece2e` / `trace=591fd4841baa`, 0
  validation messages), verifying **43** live calls and **743** ordered
  accesses (517 stores) across `1E0F0`, `140C80`, `1E7710`, `33B3AC`, `11F3F0`,
  `1A5410`, and `387BB5`.
- **8-map MP reference vs verify sweep** (`--workers 1`): `8 identical, 0
  different` (`exit 0/0` on all 8 maps), verifying **6,238** live MP calls and
  **100,248** ordered accesses (39,500 stores) across `21F260`, `33B3AC`,
  `11F3F0`, `140C80`, `1E0F0`, `1E7710`, `1A5410`, and `387BB5` with zero
  differences.
- **Cairo Station SP verify (`sp:01b_spacestation:450`)**: `exit=0`, `0 differs`
  (`0a2f71f943b98098`), verifying **43** live SP calls and **743** ordered
  accesses (517 stores) across `1E0F0`, `140C80`, `1E7710`, `33B3AC`, `11F3F0`,
  `1A5410`, and `387BB5` with zero differences.
Receipts are under `build/test-results/round-20261129-round14/` and
`build/test-results/round-20261129-round14-live/`.

### Round 15 — 29 Native Owners (58 Bound Copies, 6 Entire Units 100% Native)

Twenty-nine more owners (58 bound copies across 20 generated units) were ported
to clean native C++ (`*_systems.hpp` pure logic + thin `Port<State>`/`Memory`
boundary adapter + `frame_misc_harness` comparison test), validated through
`tools/validate_native_frame_misc_tu15.py` (8,000 seeded comparisons, 2,000
census, 2,000 ordered verify replay, ASan/UBSan, complete reachable branch
coverage with 0 unreachable branches, 208/208 non-equivalent mutants rejected),
and bound by default in `BOUND` (487 bound owners total). This batch turns **6
more entire generated `.cpp` units 100% native** (`0` unconverted functions
each). Note: on GCC 16.2.1 (`-O2`), the new `176t.crc` (`tree-crc`) pass
miscompiled the 8-iteration `0xEDB88320` bit loop in `166AE0` when inlined into
`execute()`; isolating `step_crc_bit` with a zero-overhead `#if defined(__GNUC__) && !defined(__clang__) asm("" : "+r"(gp[eax])); #endif`
barrier resolved the CFG corruption cleanly while preserving bit-exact behavior.

| Entry | Kernel | Bound copies | Branches | Mutants | Live verified calls |
|---|---|---:|---:|---:|---:|
| `380DF0` | Unit cinematic scale init (`native_tu15_unit_cinematic_scale_init`) | 1 (`source_unit_cinematic`) | 1/1 | 4/4 | 1 Armory + 8 MP + 1 Cairo SP (30 accesses / 10 stores) |
| `111080` | Unit emotion set by name (`native_tu15_unit_emotion_set_by_name`) | 1 (`source_unit_cinematic`) | 3/3 | 6/6 | Validated (8,000 seeded / 6/6) |
| `1110D0` | Unit emotion set (`native_tu15_unit_emotion_set`) | 2 (`source_unit_cinematic`, `physics_live_support`) | 6/6 | 10/10 | Validated (8,000 seeded / 10/10) |
| `1118C0` | Unit cinematic graph sync (`native_tu15_unit_cinematic_graph_sync`) | 2 (`source_unit_cinematic`, `source_ai_actor`) | 2/2 | 7/7 | 1 Armory (25 accesses / 9 stores) |
| `111940` | Unit cinematic reset (`native_tu15_unit_cinematic_reset`) | 3 (`source_unit_cinematic` -> **100% native**, `ai_frame`, `physics_live_support`) | 2/2 | 7/7 | 4 Armory + 85 MP + 92 Cairo SP (8,145 accesses / 5,068 stores) |
| `13ECC0` | Cinematic title activate (`native_tu15_cinematic_title_activate`) | 1 (`source_workshop_titles`) | 2/2 | 8/8 | Validated (8,000 seeded / 8/8) |
| `13F160` | Cinematic titles update (`native_tu15_cinematic_titles_update`) | 1 (`source_workshop_titles`) | 9/9 | 10/10 | Validated (8,000 seeded / 10/10) |
| `2B3620` | Workshop title delayed (`native_tu15_workshop_title_delayed`) | 1 (`source_workshop_titles` -> **100% native**) | 2/2 | 6/6 | Validated (8,000 seeded / 6/6) |
| `11F440` | Xbox language map (`native_tu15_xbox_language_map`) | 3 (`source_cache_startup`, `source_combat_action`, `source_map_world_support`) | 9/9 | 7/7 | 8 MP (16 accesses / 0 stores) |
| `2E101C` | NV setting thunk (`native_tu15_nv_setting_thunk`) | 2 (`source_cache_startup`, `source_sound_sdk`) | 1/1 | 2/2 | Validated (8,000 seeded / 2/2) |
| `33A4A6` | Xbox get language (`native_tu15_xbox_get_language`) | 1 (`source_cache_startup`) | 3/3 | 7/7 | Validated (8,000 seeded / 7/7) |
| `1392B0` | Cache file create (`native_tu15_cache_file_create`) | 1 (`source_cache_startup`) | 5/5 | 9/9 | Validated (8,000 seeded / 9/9) |
| `21CE50` | Cache dir ensure (`native_tu15_cache_dir_ensure`) | 1 (`source_cache_startup`) | 4/4 | 7/7 | Validated (8,000 seeded / 7/7) |
| `21C0A0` | Cache startup init (`native_tu15_cache_startup_init`) | 1 (`source_cache_startup` -> **100% native**) | 3/3 | 9/9 | Validated (8,000 seeded / 9/9) |
| `166AE0` | CRC32 table init (`native_tu15_crc32_table_init`) | 8 (`source_renderer_tail_storage`, `source_recorded_animation`, `source_campaign_cinematic`, `source_final_startup_storage`, `source_lens_draw`, `source_render_object_startup`, `source_map_world_support`, `source_ui_script_startup`) | 1/1 | 5/5 | Validated (8,000 seeded / 5/5) |
| `166A80` | CRC32 update (`native_tu15_crc32_update`) | 10 (same 8 + `physics_live_support`, `source_effect_particle_frame`) | 4/4 | 7/7 | 103 Armory + 1,373 MP + 472 Cairo SP (33,116 accesses / 5,844 stores) |
| `20E90` | Renderer tail state init (`native_tu15_renderer_tail_state_init`) | 1 (`source_renderer_tail_storage`) | 1/1 | 8/8 | 1 Armory + 8 MP + 1 Cairo SP (270 accesses / 200 stores) |
| `1FB90` | Renderer bloom state init (`native_tu15_renderer_bloom_state_init`) | 1 (`source_renderer_tail_storage`) | 3/3 | 8/8 | 1 Armory + 8 MP + 1 Cairo SP (2,750 accesses / 2,680 stores) |
| `12822` | Renderer tail storage init (`native_tu15_renderer_tail_storage_init`) | 1 (`source_renderer_tail_storage` -> **100% native**) | 4/4 | 8/8 | Validated (8,000 seeded / 8/8) |
| `21FEB0` | Sound def extra info (`native_tu15_sound_def_extra_info`) | 1 (`source_sound_properties`) | 2/2 | 5/5 | Validated (8,000 seeded / 5/5) |
| `1974B0` | Sound property id map (`native_tu15_sound_property_id_map`) | 2 (`source_sound_properties`, `source_combat_action`) | 8/8 | 8/8 | Validated (8,000 seeded / 8/8) |
| `18FF60` | Sound tag extra info (`native_tu15_sound_tag_extra_info`) | 2 (`source_sound_properties`, `physics_live_support`) | 4/4 | 7/7 | 18 Armory + 7,887 MP + 127 Cairo SP (56,224 accesses / 8,032 stores) |
| `18FE80` | Sound source extra info (`native_tu15_sound_source_extra_info`) | 2 (`source_sound_properties`, `physics_live_support`) | 12/12 | 10/10 | 18 Armory + 7,887 MP + 127 Cairo SP (56,224 accesses / 8,032 stores) |
| `2290C0` | Sound channel properties (`native_tu15_sound_channel_properties`) | 1 (`source_sound_properties` -> **100% native**) | 7/7 | 8/8 | Validated (8,000 seeded / 8/8) |
| `E7790` | Biped active mode guard (`native_tu15_biped_active_mode_guard`) | 2 (`source_physics_deactivation`, `death_cycle_runtime`) | 2/2 | 5/5 | Validated (8,000 seeded / 5/5) |
| `F20C0` | Vehicle active controls check (`native_tu15_vehicle_active_controls_check`) | 1 (`source_physics_deactivation`) | 7/7 | 7/7 | Validated (8,000 seeded / 7/7) |
| `1D9B70` | Physics deactivation check (`native_tu15_physics_deactivation_check`) | 1 (`source_physics_deactivation`) | 2/2 | 5/5 | Validated (8,000 seeded / 5/5) |
| `1D9BC0` | Physics deactivation override (`native_tu15_physics_deactivation_override`) | 2 (`source_physics_deactivation`, `death_cycle_runtime`) | 8/8 | 8/8 | Validated (8,000 seeded / 8/8) |
| `31E690` | Havok high-freq deactivate (`native_tu15_havok_high_freq_deactivate`) | 2 (`source_physics_deactivation` -> **100% native**, `death_cycle_runtime`) | 3/3 | 10/10 | Validated (8,000 seeded / 10/10) |

All 89 generated unit headers passed `tools/check_frame_misc_unit_headers.py`
(`units failing: 0`). Auditing `build-perf-4k60/native-operands/` confirmed all
5 `halo2_native`-linked Round 15 units compile with `0` unconverted functions
(alongside the standalone `halo2_workshop_titles_tu15` target). The fresh perf
binary (`build-perf-4k60/halo2_native`, SHA256
`467690b1ef82fbf24c8126e5be27fc2bf32b55ecc7bb02828d1c18c54a8c2ebd`) passed:
- **Armory 3-role parity (300 frames)**: `default`, `reference`, and `verify`
  all matched identically (`fa37799eff3ece2e` / `trace=591fd4841baa`, 0
  validation messages), verifying **147** live calls and **2,513** ordered
  accesses (755 stores) across `166A80`, `1FB90`, `20E90`, `18FE80`, `18FF60`,
  `1118C0`, `111940`, and `380DF0`.
- **8-map MP reference vs verify sweep** (`--workers 1`): `8 identical, 0
  different` (`exit 0/0` on all 8 maps), verifying **17,264** live MP calls and
  **140,040** ordered accesses (24,585 stores) across `18FE80`, `18FF60`,
  `166A80`, `111940`, `1FB90`, `20E90`, `380DF0`, and `11F440` with zero
  differences.
- **Cairo Station SP verify (`sp:01b_spacestation:450`)**: `exit=0`, `0 differs`
  (`0a2f71f943b98098`), verifying **821** live SP calls and **14,247** ordered
  accesses (4,535 stores) across `166A80`, `18FE80`, `18FF60`, `111940`,
  `1FB90`, `20E90`, and `380DF0` with zero differences.
Receipts are under `build/test-results/round-20261129-round15/` and
`build/test-results/round-20261129-round15-live/`.

### Round 16 — 24 Native Owners (37 Bound Copies, 6 Entire Units 100% Native)

Twenty-four more owners (37 bound copies across 12 generated units) were ported
to clean native C++ (`*_systems.hpp` pure logic + thin `Port<State>`/`Memory`
boundary adapter + `frame_misc_harness` comparison test), validated through
`tools/validate_native_frame_misc_tu15.py` (8,000 seeded comparisons, 2,000
census, 2,000 ordered verify replay, ASan/UBSan, complete reachable branch
coverage with 0 unreachable branches, 183/183 non-equivalent mutants rejected),
and bound by default in `BOUND` (511 bound owners total). This batch turns **6
more entire generated `.cpp` units 100% native** (`0` unconverted functions
each, bringing `build-perf-4k60/native-operands/` to 62/154 100%-native units).

| Entry | Kernel | Bound copies | Branches | Mutants | Live verified calls |
|---|---|---:|---:|---:|---:|
| `25940` | Render target active id (`native_tu15_render_target_active_id`) | 2 (`source_particle_target`, `source_texture_camera_producer`) | 3/3 | 8/8 | Validated (8,000 seeded / 8/8) |
| `1DCD0` | Render target surface first (`native_tu15_render_target_surface_first`) | 1 (`source_particle_target`) | 4/4 | 8/8 | Validated (8,000 seeded / 8/8) |
| `1DD00` | Render target surface at (`native_tu15_render_target_surface_at`) | 1 (`source_particle_target`) | 5/5 | 8/8 | Validated (8,000 seeded / 8/8) |
| `1CD10` | Render target bind (`native_tu15_render_target_bind`) | 1 (`source_particle_target`) | 4/4 | 9/9 | Validated (8,000 seeded / 9/9) |
| `14BA0` | Render target select (`native_tu15_render_target_select`) | 1 (`source_particle_target` -> **100% native**) | 8/8 | 10/10 | Validated (8,000 seeded / 10/10) |
| `169D0` | Renderer display defaults (`native_tu15_renderer_display_defaults`) | 1 (`source_renderer_request`) | 2/2 | 6/6 | 1 Armory + 8 MP + 1 Cairo SP (90 accesses / 50 stores) |
| `16A10` | Renderer display bounds (`native_tu15_renderer_display_bounds`) | 1 (`source_renderer_request`) | 1/1 | 8/8 | Validated (8,000 seeded / 8/8) |
| `128A0` | Renderer device request (`native_tu15_renderer_device_request`) | 1 (`source_renderer_request`) | 7/7 | 10/10 | Validated (8,000 seeded / 10/10) |
| `12560` | Renderer startup init (`native_tu15_renderer_startup_init`) | 1 (`source_renderer_request` -> **100% native**) | 6/6 | 10/10 | Validated (8,000 seeded / 10/10) |
| `383D70` | Sound IRQL raise (`native_tu15_sound_irql_raise`) | 6 (`source_sound_codec_events`, `source_sound_frontend_dpc`, `source_sound_frontend_events`, `source_sound_hardware_storage`, `source_sound_reset`, `source_sound_timed_notifications`) | 2/2 | 6/6 | Validated (8,000 seeded / 6/6) |
| `383D92` | Sound IRQL lower (`native_tu15_sound_irql_lower`) | 6 (same 6 sound units) | 2/2 | 5/5 | Validated (8,000 seeded / 5/5) |
| `38F1F4` | Sound codec channel complete (`native_tu15_sound_codec_channel_complete`) | 1 (`source_sound_codec_events`) | 6/6 | 8/8 | Validated (8,000 seeded / 8/8) |
| `38F24B` | Sound codec ISR (`native_tu15_sound_codec_isr`) | 1 (`source_sound_codec_events`) | 4/4 | 10/10 | Validated (8,000 seeded / 10/10) |
| `38F378` | Sound codec ISR wrapper (`native_tu15_sound_codec_isr_wrapper`) | 1 (`source_sound_codec_events`) | 2/2 | 4/4 | Validated (8,000 seeded / 4/4) |
| `38F3D4` | Sound codec shutdown (`native_tu15_sound_codec_shutdown`) | 2 (`source_sound_codec_events`, `source_sound_reset`) | 5/5 | 8/8 | Validated (8,000 seeded / 8/8) |
| `38F443` | Sound codec shutdown thunk (`native_tu15_sound_codec_shutdown_thunk`) | 1 (`source_sound_codec_events` -> **100% native**) | 1/1 | 4/4 | Validated (8,000 seeded / 4/4) |
| `38F53E` | Sound APU scratch size (`native_tu15_sound_apu_scratch_size`) | 1 (`source_sound_hardware_storage`) | 1/1 | 3/3 | Validated (8,000 seeded / 3/3) |
| `38A57D` | Sound allocator init (`native_tu15_sound_allocator_init`) | 1 (`source_sound_hardware_storage`) | 1/1 | 6/6 | Validated (8,000 seeded / 6/6) |
| `38A313` | Sound allocator free link (`native_tu15_sound_allocator_free_link`) | 1 (`source_sound_hardware_storage`) | 1/1 | 7/7 | Validated (8,000 seeded / 7/7) |
| `38A603` | Sound allocator add block (`native_tu15_sound_allocator_add_block`) | 1 (`source_sound_hardware_storage`) | 4/4 | 8/8 | Validated (8,000 seeded / 8/8) |
| `38E996` | Sound hardware regions init (`native_tu15_sound_hardware_regions_init`) | 1 (`source_sound_hardware_storage` -> **100% native**) | 4/4 | 10/10 | Validated (8,000 seeded / 10/10) |
| `12DB00` | Sound range normalize (`native_tu15_sound_range_normalize`) | 2 (`source_loop_combined_routing`, `source_campaign_audio`) | 5/5 | 9/9 | Validated (8,000 seeded / 9/9) |
| `2B9450` | Loop combined routing (`native_tu15_loop_combined_routing`) | 1 (`source_loop_combined_routing` -> **100% native**) | 3/3 | 8/8 | Validated (8,000 seeded / 8/8) |
| `1055F0` | Weapon HUD snapshot (`native_tu15_weapon_hud_snapshot`) | 1 (`source_weapon_hud` -> **100% native**) | 7/7 | 10/10 | 27,669 MP + 4,512 Cairo SP (3,016,572 accesses / 1,285,656 stores) |

All bound generated unit headers passed `tools/check_frame_misc_unit_headers.py`
(`units failing: 0`). Auditing `build-perf-4k60/native-operands/` confirmed all
6 newly completed Round 16 units compile with `0` unconverted functions. The
fresh perf binary (`build-perf-4k60/halo2_native`, SHA256
`172e81e8e105334603fd85478906730c1f9e14759f87fbb7c0fe84f85f45e71f`) passed:
- **Armory 3-role parity (300 frames)**: `default`, `reference`, and `verify`
  all matched identically (`fa37799eff3ece2e` / `trace=591fd4841baa`, 0
  validation messages), verifying `169D0` (1 call, 9 ordered accesses, 5 stores).
- **8-map MP reference vs verify sweep** (`--workers 1`): `8 identical, 0
  different` (`exit 0/0` on all 8 maps), verifying **27,677** live MP calls and
  **2,597,124** ordered accesses (1,106,800 stores) across `1055F0` and `169D0`
  with zero differences.
- **Cairo Station SP verify (`sp:01b_spacestation:450`)**: `exit=0`, `0 differs`
  (`0a2f71f943b98098`), verifying **4,513** live SP calls and **419,529**
  ordered accesses (178,901 stores) across `1055F0` and `169D0` with zero
  differences.
Receipts are under `build/test-results/round-20261201-round16/` and
`build/test-results/round-20261201-round16-live/`.

### Round 17 — 21 Native Owners (39 Bound Copies, 6 Entire Units 100% Native)

Twenty-one more owners (39 bound copies across 16 generated units) were ported
to clean native C++ (`*_systems.hpp` pure logic + thin `Port<State>`/`Memory`
boundary adapter + `frame_misc_harness` comparison test, plus shared x87
primitives in `src/audio/native_tu15_sound_x87_primitives.hpp`), validated
through `tools/validate_native_frame_misc_tu15.py` (8,000 seeded comparisons,
2,000 census, 2,000 ordered verify replay, ASan/UBSan, complete reachable branch
coverage with 0 unreachable branches, 170/170 non-equivalent mutants rejected),
and bound by default in `BOUND` (532 bound owners total). This batch turns **6
more entire generated `.cpp` units 100% native** (`0` unconverted functions
each).

| Entry | Kernel | Bound copies | Branches | Mutants | Live verified calls |
|---|---|---:|---:|---:|---:|
| `1D640` | Renderer resource storage init (`native_tu15_renderer_resource_storage_init`) | 1 (`source_renderer_resource_storage` -> **100% native**) | 2/2 | 8/8 | Validated (8,000 seeded / 8/8) |
| `1FCB0` | Campaign screen clear (`native_tu15_campaign_screen_clear`) | 1 (`source_campaign_screen`) | 5/5 | 8/8 | Validated (8,000 seeded / 8/8) |
| `1FCE0` | Campaign screen flag reset (`native_tu15_campaign_screen_flag_reset`) | 1 (`source_campaign_screen`) | 2/2 | 3/3 | Validated (8,000 seeded / 3/3) |
| `32A4E0` | CRT strncpy (`native_tu15_crt_strncpy`) | 9 (`source_renderer_transparent_storage` -> **100% native**, `source_renderer_debug_storage`, `source_render_object_startup`, `source_bink_memory_startup`, `source_cache_startup`, `source_final_startup_storage`, `source_ui_script_startup`, `source_startup_sound_storage`, `source_sound_dma_storage`) | 10/10 | 10/10 | 9 Armory + 72 MP + 9 Cairo SP (2,490 accesses / 930 stores) |
| `1AF490` | Biped targeting velocity (`native_tu15_biped_targeting_velocity`) | 1 (`source_targeting_input`) | 4/4 | 10/10 | Validated (8,000 seeded / 10/10) |
| `1AD4F0` | Targeting input update (`native_tu15_targeting_input_update`) | 1 (`source_targeting_input` -> **100% native**) | 7/7 | 10/10 | Validated (8,000 seeded / 10/10) |
| `2531E0` | BSP cluster acoustic entry (`native_tu15_bsp_cluster_acoustic_entry`) | 1 (`source_sound_listener_selection`) | 3/3 | 6/6 | Validated (8,000 seeded / 6/6) |
| `253070` | BSP cluster acoustic distance (`native_tu15_bsp_cluster_acoustic_distance`) | 3 (`source_sound_listener_selection`, `source_object_loop_audio`, `physics_live_support`) | 5/5 | 8/8 | Validated (8,000 seeded / 8/8) |
| `2287B0` | Sound listener audible check (`native_tu15_sound_listener_audible_check`) | 1 (`source_sound_listener_selection`) | 8/8 | 10/10 | Validated (8,000 seeded / 10/10) |
| `12A930` | Sound listener squared distance (`native_tu15_sound_listener_squared_distance`) | 1 (`source_sound_listener_selection`) | 5/5 | 9/9 | Validated (8,000 seeded / 9/9) |
| `12A810` | Sound listener select closest (`native_tu15_sound_listener_select_closest`) | 1 (`source_sound_listener_selection` -> **100% native**) | 6/6 | 10/10 | Validated (8,000 seeded / 10/10) |
| `21F780` | Sound class primary gain (`native_tu15_sound_class_primary_gain`) | 2 (`source_sound_gain`, `source_loop_combined_publication`) | 2/2 | 6/6 | Validated (8,000 seeded / 6/6) |
| `21F7F0` | Sound class secondary gain (`native_tu15_sound_class_secondary_gain`) | 2 (`source_sound_gain`, `source_loop_combined_publication`) | 2/2 | 6/6 | Validated (8,000 seeded / 6/6) |
| `129B20` | Sound class ducking gain (`native_tu15_sound_class_ducking_gain`) | 2 (`source_sound_gain`, `source_loop_combined_publication`) | 9/9 | 10/10 | Validated (8,000 seeded / 10/10) |
| `220000` | Sound dB to linear (`native_tu15_sound_db_to_linear`) | 2 (`source_sound_gain`, `source_loop_combined_publication`) | 3/3 | 8/8 | Validated (8,000 seeded / 8/8) |
| `220200` | Sound linear to dB (`native_tu15_sound_linear_to_db`) | 2 (`source_sound_gain`, `source_loop_combined_publication`) | 4/4 | 8/8 | Validated (8,000 seeded / 8/8) |
| `127CF0` | Sound class gain blend (`native_tu15_sound_class_gain_blend`) | 2 (`source_sound_gain` -> **100% native**, `source_loop_combined_publication`) | 1/1 | 6/6 | Validated (8,000 seeded / 6/6) |
| `2216D0` | Loop combined publication (`native_tu15_loop_combined_publication`) | 1 (`source_loop_combined_publication` -> **100% native**) | 5/5 | 9/9 | Validated (8,000 seeded / 9/9) |
| `134AD0` | Float to ARGB alpha (`native_tu15_float_to_argb_alpha`) | 1 (`source_campaign_dof_recipe`) | 1/1 | 5/5 | Validated (8,000 seeded / 5/5) |
| `20F10` | Campaign DOF shader apply (`native_tu15_campaign_dof_shader_apply`) | 1 (`source_campaign_dof_recipe`) | 5/5 | 10/10 | Validated (8,000 seeded / 10/10) |
| `21180` | Campaign DOF blur passes (`native_tu15_campaign_dof_blur_passes`) | 1 (`source_campaign_dof_recipe`) | 4/4 | 10/10 | Validated (8,000 seeded / 10/10) |

All bound generated unit headers passed `tools/check_frame_misc_unit_headers.py`
(`units failing: 0`). Auditing `build-perf-4k60/native-operands/` confirmed all
6 newly completed Round 17 units compile with `0` unconverted functions. The
fresh perf binary (`build-perf-4k60/halo2_native`, SHA256
`392cad95fe693dafd6d2ad28f974d204d7f18eb845ba6202d202844d3f31d499`) passed:
- **Armory 3-role parity (300 frames)**: `default`, `reference`, and `verify`
  all matched identically (`fa37799eff3ece2e` / `trace=591fd4841baa`, 0
  validation messages), verifying `32A4E0` (9 calls, 249 ordered accesses, 93 stores).
- **8-map MP reference vs verify sweep** (`--workers 1`): `8 identical, 0
  different` (`exit 0/0` on all 8 maps), verifying **72** live MP calls and
  **1,992** ordered accesses (744 stores) across `32A4E0` with zero differences.
- **Cairo Station SP verify (`sp:01b_spacestation:450`)**: `exit=0`, `0 differs`
  (`0a2f71f943b98098`), verifying **9** live SP calls and **249** ordered
  accesses (93 stores) across `32A4E0` with zero differences.
Receipts are under `build/test-results/round-20261201-round17/` and
`build/test-results/round-20261201-round17-live/`.

### Round 18 — 26 Native Owners (43 Bound Copies, 5 Entire Units 100% Native)

Twenty-six more owners (43 bound copies across 12 generated units) were ported
to clean native C++ (`*_systems.hpp` pure logic + thin `Port<State>`/`Memory`
boundary adapter + `frame_misc_harness` comparison test), validated through
`tools/validate_native_frame_misc_tu15.py` (8,000 seeded comparisons, 2,000
census, 2,000 ordered verify replay, ASan/UBSan, complete reachable branch
coverage with 0 unreachable branches, 185/185 non-equivalent mutants rejected),
and bound by default in `BOUND`. This batch turns **5 more entire active
`.cpp` units 100% native** (`0` unconverted functions each).

| Entry | Kernel | Bound copies | Branches | Mutants | Live verified calls |
|---|---|---:|---:|---:|---:|
| `140E80` | Floor log2 u32 (`native_tu15_floor_log2_u32`) | 3 (`source_renderer_debug_storage`, `source_lens_draw`, `physics_live_support`) | 3/3 | 5/5 | 24 Armory + 328 MP + 33 Cairo SP (385 accesses / 0 stores) |
| `359D0` | Bitmap mipmap count (`native_tu15_bitmap_mipmap_count`) | 3 (`source_renderer_debug_storage`, `source_lens_draw`, `physics_live_support`) | 6/6 | 8/8 | 24 Armory + 328 MP + 33 Cairo SP (5,670 accesses / 1,925 stores) |
| `1383C0` | Bitmap data allocate (`native_tu15_bitmap_data_allocate`) | 1 (`source_renderer_debug_storage`) | 6/6 | 10/10 | Validated (8,000 seeded / 10/10) |
| `1CFE0` | Bitmap surface create (`native_tu15_bitmap_surface_create`) | 1 (`source_renderer_debug_storage`) | 4/4 | 8/8 | Validated (8,000 seeded / 8/8) |
| `1EFD0` | Renderer debug storage init (`native_tu15_renderer_debug_storage_init`) | 1 (`source_renderer_debug_storage` -> **100% native**) | 4/4 | 8/8 | Validated (8,000 seeded / 8/8) |
| `38E53D` | Sound APU GP enable (`native_tu15_sound_apu_gp_enable`) | 1 (`source_sound_reset`) | 2/2 | 4/4 | Validated (8,000 seeded / 4/4) |
| `38E574` | Sound APU EP enable (`native_tu15_sound_apu_ep_enable`) | 2 (`source_sound_reset`, `source_sound_frontend_dpc`) | 2/2 | 4/4 | Validated (8,000 seeded / 4/4) |
| `38E5AB` | Sound APU VP mode (`native_tu15_sound_apu_vp_mode`) | 2 (`source_sound_reset`, `source_sound_frontend_events`) | 5/5 | 8/8 | Validated (8,000 seeded / 8/8) |
| `38E606` | Sound APU GP mode (`native_tu15_sound_apu_gp_mode`) | 1 (`source_sound_reset`) | 7/7 | 8/8 | Validated (8,000 seeded / 8/8) |
| `38EB16` | Sound APU DSP idle wait (`native_tu15_sound_apu_dsp_idle_wait`) | 1 (`source_sound_reset`) | 6/6 | 10/10 | Validated (8,000 seeded / 10/10) |
| `38EC0E` | Sound APU hardware reset (`native_tu15_sound_apu_hardware_reset`) | 1 (`source_sound_reset`) | 1/1 | 6/6 | Validated (8,000 seeded / 6/6) |
| `38F395` | Sound channel slot teardown (`native_tu15_sound_channel_slot_teardown`) | 2 (`source_sound_reset` -> **100% native**, `source_sound_ac97_retire`) | 2/2 | 4/4 | Validated (8,000 seeded / 4/4) |
| `246E90` | Observer has teammate (`native_tu15_observer_has_teammate`) | 2 (`source_unit_view_reset`, `source_vehicle_director`) | 3/3 | 6/6 | Validated (8,000 seeded / 6/6) |
| `246F30` | Observer next player (`native_tu15_observer_next_player`) | 2 (`source_unit_view_reset`, `source_vehicle_director`) | 3/3 | 8/8 | Validated (8,000 seeded / 8/8) |
| `247090` | Observer cycle target (`native_tu15_observer_cycle_target`) | 2 (`source_unit_view_reset`, `source_vehicle_director`) | 4/4 | 8/8 | Validated (8,000 seeded / 8/8) |
| `246CF0` | Observer view reset (`native_tu15_observer_view_reset`) | 2 (`source_unit_view_reset`, `source_vehicle_director`) | 4/4 | 10/10 | Validated (8,000 seeded / 10/10) |
| `158690` | Unit view reset (`native_tu15_unit_view_reset`) | 1 (`source_unit_view_reset` -> **100% native**) | 6/6 | 9/9 | Validated (8,000 seeded / 9/9) |
| `2DB4CA` | MmSetAddressProtect guard (`native_tu15_mm_set_address_protect_guard`) | 3 (`source_renderer_target_storage`, `source_startup_sound_storage`, `physics_live_support`) | 2/2 | 4/4 | Validated (8,000 seeded / 4/4) |
| `1D6D0` | D3D surface format pack (`native_tu15_d3d_surface_format_pack`) | 1 (`source_renderer_target_storage`) | 5/5 | 9/9 | Validated (8,000 seeded / 9/9) |
| `1DAF0` | Render target backing alloc (`native_tu15_render_target_backing_alloc`) | 1 (`source_renderer_target_storage`) | 3/3 | 8/8 | Validated (8,000 seeded / 8/8) |
| `1DF00` | Render target slot configure (`native_tu15_render_target_slot_configure`) | 1 (`source_renderer_target_storage`) | 5/5 | 10/10 | Validated (8,000 seeded / 10/10) |
| `1D750` | Renderer target storage init (`native_tu15_renderer_target_storage_init`) | 1 (`source_renderer_target_storage` -> **100% native**) | 3/3 | 6/6 | Validated (8,000 seeded / 6/6) |
| `38ED90` | Sound AC97 codec write (`native_tu15_sound_ac97_codec_write`) | 2 (`source_sound_codec_initialization`, `source_sound_ac97_output`) | 2/2 | 5/5 | Validated (8,000 seeded / 5/5) |
| `38EDAD` | Sound AC97 codec reset (`native_tu15_sound_ac97_codec_reset`) | 2 (`source_sound_codec_initialization`, `source_sound_ac97_output`) | 2/2 | 3/3 | Validated (8,000 seeded / 3/3) |
| `38E484` | Sound AC97 pipeline init (`native_tu15_sound_ac97_pipeline_init`) | 2 (`source_sound_codec_initialization`, `source_sound_ac97_output`) | 7/7 | 8/8 | Validated (8,000 seeded / 8/8) |
| `38F45F` | Sound AC97 device init (`native_tu15_sound_ac97_device_init`) | 2 (`source_sound_codec_initialization` -> **100% native**, `source_sound_ac97_output`) | 7/7 | 8/8 | Validated (8,000 seeded / 8/8) |

### Round 19 — 31 Native Owners (44 Bound Copies, 3 More Entire Units 100% Native)

Thirty-one more owners (44 bound copies across 14 generated units) were ported
to clean native C++ (`*_systems.hpp` pure logic + thin `Port<State>`/`Memory`
boundary adapter + `frame_misc_harness` comparison test, including 128-bit SSE
`load128`/`store128` vector transfers, SEH `[fs:0]` frames, and pure PIO/AC97
action hooks), validated through `tools/validate_native_frame_misc_tu15.py`
(8,000 seeded comparisons, 2,000 census, 2,000 ordered verify replay,
ASan/UBSan, complete reachable branch coverage with 0 unreachable branches,
144/144 non-equivalent mutants rejected), and bound by default in `BOUND` (588
bound owners total). This batch turns **3 more entire active `.cpp` units 100%
native** (`source_recorded_animation`, `source_sound_pio_storage`,
`source_sound_ac97_retire`) and completes every non-specialized owner in
`source_havok_static_lifetime` (only `283450`, already specialized by
`native_wake_world_frame_replacements.py`, remains), while reducing
`source_vehicle_director` and `source_constraint_instance` to 3 functions each.

| Entry | Kernel | Bound copies | Branches | Mutants | Live verified calls |
|---|---|---:|---:|---:|---:|
| `382360` | Vehicle director default yaw (`native_tu15_vehicle_director_default_yaw`) | 1 (`source_vehicle_director`) | 1/1 | 3/3 | 1 Armory + 8 MP + 1 Cairo SP (30 accesses / 10 stores) |
| `382380` | Vehicle director default pitch (`native_tu15_vehicle_director_default_pitch`) | 1 (`source_vehicle_director`) | 1/1 | 3/3 | 1 Armory + 8 MP + 1 Cairo SP (30 accesses / 10 stores) |
| `158900` | Camera mode apply (`native_tu15_camera_mode_apply`) | 2 (`source_vehicle_director`, `source_campaign_camera`) | 6/6 | 9/9 | Validated (8,000 seeded / 9/9) |
| `247020` | Observer find first unit (`native_tu15_observer_find_first_unit`) | 1 (`source_vehicle_director`) | 3/3 | 5/5 | Validated (8,000 seeded / 5/5) |
| `127210` | Game state alloc aligned (`native_tu15_game_state_alloc_aligned`) | 4 (`source_recorded_animation`, `source_final_startup_storage`, `source_render_object_startup`, `source_ui_script_startup`) | 1/1 | 6/6 | 47 Armory + 376 MP + 47 Cairo SP (5,640 accesses / 2,820 stores) |
| `2035B0` | Recorded animations initialize (`native_tu15_recorded_animations_initialize`) | 2 (`source_recorded_animation`, `source_ui_script_startup`) | 2/2 | 7/7 | 1 Armory + 8 MP + 1 Cairo SP (190 accesses / 110 stores) |
| `2035F0` | Recorded animations reset for map (`native_tu15_recorded_animations_reset_for_map`) | 1 (`source_recorded_animation`) | 1/1 | 3/3 | 1 Armory + 8 MP + 1 Cairo SP (60 accesses / 30 stores) |
| `203610` | Recorded animations dispose from map (`native_tu15_recorded_animations_dispose_from_map`) | 1 (`source_recorded_animation`) | 1/1 | 3/3 | Validated (8,000 seeded / 3/3) |
| `2039B0` | Unit has recorded animation (`native_tu15_unit_has_recorded_animation`) | 2 (`source_recorded_animation` -> **100% native**, `source_ai_actor`) | 4/4 | 6/6 | Validated (8,000 seeded / 6/6) |
| `2F1DA0` | Havok copy vec6 (`native_tu15_havok_copy_vec6`) | 1 (`source_constraint_instance`) | 1/1 | 3/3 | Validated (8,000 seeded / 3/3) |
| `2FBB10` | Havok constraint instance destroy (`native_tu15_havok_constraint_instance_destroy`) | 2 (`source_constraint_instance`, `source_scene_device_constructor`) | 2/2 | 4/4 | 4 Cairo SP (32 accesses / 12 stores) |
| `2FBB70` | Havok constraint instance alloc (`native_tu15_havok_constraint_instance_alloc`) | 1 (`source_constraint_instance`) | 1/1 | 5/5 | Validated (8,000 seeded / 5/5) |
| `2FC570` | Havok ragdoll motor apply (`native_tu15_havok_ragdoll_motor_apply`) | 1 (`source_constraint_instance`) | 1/1 | 5/5 | Validated (8,000 seeded / 5/5) |
| `2FC630` | Havok powered chain apply (`native_tu15_havok_powered_chain_apply`) | 1 (`source_constraint_instance`) | 1/1 | 5/5 | Validated (8,000 seeded / 5/5) |
| `2FC7F0` | Havok jacobian negate rows (`native_tu15_havok_jacobian_negate_rows`) | 1 (`source_constraint_instance`) | 2/2 | 5/5 | Validated (8,000 seeded / 5/5) |
| `315D10` | Havok body detach constraint (`native_tu15_havok_body_detach_constraint`) | 2 (`source_havok_static_lifetime`, `source_map_world_support`) | 4/4 | 5/5 | Validated (8,000 seeded / 5/5) |
| `31F660` | Havok action group destroy (`native_tu15_havok_action_group_destroy`) | 2 (`source_havok_static_lifetime`, `source_conveyor`) | 3/3 | 8/8 | 3 Armory (66 accesses / 42 stores) |
| `31F810` | Havok action group dtor thunk (`native_tu15_havok_action_group_dtor_thunk`) | 2 (`source_havok_static_lifetime`, `source_conveyor`) | 1/1 | 2/2 | 2 Armory (0 accesses / 0 stores) |
| `325AF0` | Havok binary action destroy (`native_tu15_havok_binary_action_destroy`) | 1 (`source_havok_static_lifetime`) | 4/4 | 8/8 | 3 Armory + 4 MP (159 accesses / 104 stores) |
| `383BF0` | Havok static group dtor A (`native_tu15_havok_static_group_dtor_a`) | 2 (`source_havok_static_lifetime`, `source_conveyor`) | 1/1 | 2/2 | 1 Armory + 7 MP (0 accesses / 0 stores) |
| `383C00` | Havok static group dtor B (`native_tu15_havok_static_group_dtor_b`) | 2 (`source_havok_static_lifetime`, `source_conveyor`) | 1/1 | 2/2 | 1 Armory (0 accesses / 0 stores) |
| `383C10` | Havok static group dtor C (`native_tu15_havok_static_group_dtor_c`) | 2 (`source_havok_static_lifetime`, `source_conveyor`) | 1/1 | 2/2 | 1 Armory (0 accesses / 0 stores) |
| `38E0CE` | Sound APU PIO storage init (`native_tu15_sound_apu_pio_storage_init`) | 1 (`source_sound_pio_storage`) | 1/1 | 8/8 | Validated (8,000 seeded / 8/8) |
| `38E159` | Sound APU PIO mixbin tail (`native_tu15_sound_apu_pio_mixbin_tail`) | 1 (`source_sound_pio_storage` -> **100% native**) | 1/1 | 5/5 | Validated (8,000 seeded / 5/5) |
| `383E0A` | Sound COM ref release (`native_tu15_sound_com_ref_release`) | 1 (`source_sound_ac97_retire`) | 3/3 | 4/4 | Validated (8,000 seeded / 4/4) |
| `387A9A` | Sound pool block free (`native_tu15_sound_pool_block_free`) | 1 (`source_sound_ac97_retire`) | 4/4 | 5/5 | Validated (8,000 seeded / 5/5) |
| `38A768` | Sound slab block coalesce (`native_tu15_sound_slab_block_coalesce`) | 1 (`source_sound_ac97_retire`) | 1/1 | 3/3 | Validated (8,000 seeded / 3/3) |
| `38A8A4` | Sound slab block free (`native_tu15_sound_slab_block_free`) | 1 (`source_sound_ac97_retire`) | 5/5 | 6/6 | Validated (8,000 seeded / 6/6) |
| `38EDC5` | Sound AC97 channel DMA stop (`native_tu15_sound_ac97_channel_dma_stop`) | 1 (`source_sound_ac97_retire`) | 1/1 | 4/4 | Validated (8,000 seeded / 4/4) |
| `38F05C` | Sound AC97 channel reset (`native_tu15_sound_ac97_channel_reset`) | 1 (`source_sound_ac97_retire`) | 2/2 | 4/4 | Validated (8,000 seeded / 4/4) |
| `38F1A6` | Sound AC97 channel release (`native_tu15_sound_ac97_channel_release`) | 1 (`source_sound_ac97_retire` -> **100% native**) | 4/4 | 4/4 | Validated (8,000 seeded / 4/4) |

All 588 bound generated unit headers passed `tools/check_frame_misc_unit_headers.py`
(`units failing: 0`). Auditing `build-perf-4k60/native-operands/` confirmed all
8 newly completed Rounds 18–19 units (`source_renderer_debug_storage`,
`source_sound_reset`, `source_unit_view_reset`, `source_renderer_target_storage`,
`source_sound_codec_initialization`, `source_recorded_animation`,
`source_sound_pio_storage`, `source_sound_ac97_retire`) compile with `0`
unconverted functions (99 of 177 active `halo2_native` generated units 100%
native). The fresh combined perf binary (`build-perf-4k60/halo2_native`, SHA256
`efaeffc452a227b365da2edb09c93c2d947991d539b51d1db62bee84f7198156`) passed
serialized live parity sweeps with all 57 Round 18+19 flags enabled:
- **Armory 3-role parity (300 frames)**: `default`, `reference`, and `verify`
  all matched identically (`fa37799eff3ece2e` / `trace=591fd4841baa`, 0
  validation messages), verifying **110** live calls (1,108 ordered accesses, 502
  stores) across 13 newly bound owners with zero differences.
- **8-map MP reference vs verify sweep** (`--workers 1`): `8 identical, 0
  different` (`exit 0/0` on all 8 maps), verifying **1,067** live MP calls
  (9,981 ordered accesses, 4,081 stores) across 8 newly bound owners with zero
  differences.
- **Cairo Station SP verify (`sp:01b_spacestation:450`)**: `exit=0`, `0 differs`
  (`0a2f71f943b98098`), verifying **121** live SP calls (1,146 ordered accesses,
  474 stores) across 7 newly bound owners with zero differences.
Receipts are under `build/test-results/round-20261202-round18/`,
`build/test-results/round-20261202-round19/`, and
`build/test-results/round-20261202-rounds18-19-live/`.

### Round 20 — 22 Native Owners (22 Bound Copies, 3 More Entire Units 100% Native)

- Also resolved a build-breaking duplicate `0x474CE8` mount in `src/platform/native_tu15_world_memory.cpp:1124` (guarded against double-mounting alongside Codex's afternoon native replacement edits).
- All **22 owners** validated (`8,000` seeded comparison cases, census, verify, ASan/UBSan, 100% branch coverage, 100% mutant kill, `build/test-results/round-20261202-round20/<owner>.json`) and bound in `BOUND` (`588 -> 610`), bringing 3 more linked `.cpp` units to **100% native**:
  - **`src/campaign/source_campaign_cinematic_tu15_generated.cpp` (9/9 remaining -> 100% native)**: `BDF70` (`object_set_cinematic_flag`, 3/3, 4/4), `126850` (`game_state_alloc_reg_aligned`, 1/1, 4/4), `13E9E0` (`cinematic_globals_initialize`, 1/1, 4/4), `FD190` (`cinematic_clear_projectiles`, 3/3, 4/4), `13EA40` (`cinematic_globals_reset_for_map`, 2/2, 4/4), `13EAD0` (`cinematic_start_state_apply`, 1/1, 4/4), `10F510` (`object_animation_remaining_ticks`, 9/9, 6/6), `10FFD0` (`object_attach_validated`, 6/6, 5/5), `13F560` (`cinematic_stop_state_reset`, 2/2, 5/5).
  - **`src/audio/source_object_sound_tu15_generated.cpp` (6/6 -> 100% native)**: `117560` (`object_looping_sound_stop`, 2/2, 4/4), `18C000` (`object_sound_emit_impulse`, 1/1, 4/4), `18C1F0` (`object_sound_spatial_dispatch`, 11/11, 6/6), `218070` (`looping_sound_mark_chain`, 7/7, 5/5), `2180F0` (`looping_sound_prune_chain`, 5/5, 5/5), `218190` (`object_looping_sound_detach`, 4/4, 5/5).
  - **`src/gameplay/vehicles/source_vehicle_occupancy_tu15_generated.cpp` (7/7 -> 100% native)**: `83050` (`bsp_wind_sample_lookup`, 4/4, 4/4), `B2DC0` (`unit_seat_exit_net_event`, 6/6, 5/5), `D3470` (`unit_boarding_eject_occupant`, 8/8, 6/6), `ED500` (`vehicle_seat_entry_allowed`, 14/14, 6/6), `154C70` (`player_vehicle_exit_timer`, 4/4, 5/5), `19B180` (`vehicle_seat_alert_sweep`, 5/5, 4/4), `1AA2B0` (`scenario_up_vector_lookup`, 4/4, 4/4).
- All 610 bound owners passed `tools/check_frame_misc_unit_headers.py` (`units failing: 0`). Ground-truth `build.ninja`-filtered operand audit of `build-perf-4k60/native-operands/` confirmed all 3 units compile with `0` unconverted functions (**78 of 155** actively linked `halo2_native` generated units 100% native; `1,853 / 7,522` active `run_*` native).
- Rebuilt `build-perf-4k60/halo2_native` (`SHA256: 6ba3d34c1378eaeb8b58d43029ea9f8db6d4a882a28b2287bc8f8687498c2d1b`, log `build-perf-4k60/build-20261202-230352.log`) passed serialized live parity sweeps (`build/test-results/round-20261202-round20-live/`):
  - **Armory 3-role (300 frames)**: `default`, `reference`, and `verify` bit-identical (`fa37799eff3ece2e` / `trace=591fd4841baa`, 0 validation messages), verifying **907** live calls (`6,391` ordered accesses, `1,849` stores: `Looping sound prune chain` 900 calls, `Game state alloc reg aligned` 7 calls) with zero differences.
  - **MP reference vs verify sweep (`--workers 1`)** covered 50 setups. The 46 successful runs reported `differs=0` across **840** live calls, `15,156` ordered accesses and `5,914` stores. Frame hashes matched in 43 of those runs. The three remaining frame hashes differed on `ascension:4`, `elongation:4` and `lockout:4`, which also differed in prior reference-vs-reference runs. The eight standard scenarios matched frame hashes, with 156 calls, 2,844 ordered accesses and 1,088 stores. Four Needle and Street Sweeper setups failed after recording 72 calls, 1,296 accesses and 508 stores.
  - **Cairo Station SP verify (`sp:01b_spacestation:450`)**: `exit=0`, `differs=0` (`0a2f71f943b98098`), verifying **1,361** live SP calls (`9,605` ordered accesses, `2,789` stores identical across `Looping sound prune chain`, `Game state alloc reg aligned`, `Cinematic clear projectiles`, and `Cinematic start state apply`).

### Round 21 production follow-up

- The `21FCC0` and `21FD20` sound-permutation writers are enrolled in
  the production catalog. Each matched 14,000 focused comparisons
  across the release, census, ordered-access and sanitizer profiles.
  The ordinary and accounted Sound Permutation units compiled under
  GCC and Clang. [Production composition](../../build/test-results/round-20261202-round21/sound-permutation-active-composition.json)
- The `20B570` and `29AFD0` AI condition owners matched the original
  fixture in ordinary and accounted execution. Rollback recorded 468
  and 8,923 translated statements respectively, with zero in native
  execution. The original `29AFD0` run reached 227 of 229 sites and
  stopped at the genuine `22CB90` entry in eight cases.
  [Production composition](../../build/test-results/native-20b570-29afd0-ai-conditions/active-composition.json)
- The Lens Flare `134A50` color packer matched 120 original i386
  returns and all 32 original sites. The accounted public comparison
  retired 3,840 translated statements.
  [Production composition](../../build/test-results/native-134a50-lens-flare-color/qualification.json)
- The `20B500` actor predicate and `203B60` squad dialogue gate matched
  345 original-derived cases across ordinary and accounted execution.
  The native mode retired 375 and 3,793 translated statements,
  respectively. The physical comparison reached all 36 and 60
  original sites, including 15 genuine null-engine `160A60` returns.
  [Production composition](../../build/test-results/native-203b60-20b500-ai-conditions/active-composition.json)

### Rounds 21–23 Completion & World Shape Properties (`281890`) — 65 Newly Bound Owners (+10 Entire Units 100% Native)

- **World Shape Properties (`281890`, Codex Dec 3 partial-frame handoff)**:
  - Qualified `src/physics/runtime/native_tu15_world_shape_properties.hpp` + `tools/native_world_shape_properties_replacements.py` against exact extracted `run_27de20` prefix + hit blocks (`L27e100..L27e130`) across 4,000 randomized + fault-injected cases in both Release (`-O2`) and ASan+UBSan (**70/70** original instruction sites covered, 223 identical faults, 0 mismatches; `build/test-results/native-281890-world-shape-properties/qualification.json`).
  - Wired `native_world_shape_properties_replacements` into `tools/specialize_native_operands.py` (`native_partial_frame_owners["281890"]`) and `cmake/NativeOperandSpecialization.cmake`.
- **All 65 Remaining Rounds 21–23 Frame-Misc Owners Validated and Bound (`BOUND: 617 -> 682`)**:
  - **Round 21 remainder (20 owners, 27/27 total including Codex's 7 bound)**: `10FA80`, `10FA90`, `10FB60`, `10FB70` (including `physics_live_support` variant; `native_object_function_scalar_replacements.py` updated to recognize/strip the authenticated 3-line `10FB70` bridge prefix when hashing `BCB70` children), `10FC30`, `10FD50`, `170030`, `170080`, `BC440`, `21FD80`, `21FDE0`, `21FED0`, `21FF70`, `21FA80`, `21FB20`, `2802F0`, `20B20`, `20990`, `2E210`, `179B40` (`build/test-results/round-20261202-round21/*.json`).
  - **Round 22 (28 owners)**: `1F15B0`, `1C5F00`, `165740`, `1360F0`, `133760`, `16D210`, `16D560`, `33785C`, `33788A`, `11E150`, `11E180`, `1D2620`, `2284C0`, `228540`, `325E90`, `31F720`, `31F740`, `31F820`, `31F840`, `383420`, `383440`, `383460`, `1E1170`, `355D0`, `11F7E0`, `18A2A0`, `37CDE8`, `245400` (`build/test-results/round-20261202-round22/*.json`). The 14 MapPack11-keyed dual-image startup owners across `physics_early_initializer_runtime`, `physics_renderer_storage_runtime`, and `physics_pool_startup_runtime` were updated and validated against their units' authentic TU1.5 `selected()` tables (with `src/physics/native_tu15_pool_startup_port.hpp` `PoolStartupPort<State, CursorDelta>` publishing TU1.5 instruction cursors while preserving canonical MP1.1 store/trace sites).
  - **Round 23 (17 owners)**: `85E70`, `158240`, `6C190`, `88470` (2 units), `69220`, `6C1C0`, `6A8E0` (2 units), `6C830`, `69FF0`, `2753C0`, `274450`, `274490`, `1FB3C0`, `26EEF0`, `274E30`, `265620`, `26EFA0` (`build/test-results/round-20261202-round23/*.json`).
- **10 More Entire Linked `.cpp` Units Reach 100% Native (`0` unconverted functions each)**:
  1. `src/gameplay/objects/source_object_functions_tu15_generated.cpp` (10/10)
  2. `src/audio/source_sound_permutation_tu15_generated.cpp` (8/8)
  3. `src/campaign/ai/source_campaign_ai_conditions_tu15_generated.cpp` (5/5)
  4. `src/rendering/effects/source_lens_flare_tu15_generated.cpp` (14/14)
  5. `src/physics/physics_early_initializer_runtime_generated.cpp` (2/2)
  6. `src/physics/physics_renderer_storage_runtime_generated.cpp` (3/3)
  7. `src/physics/physics_pool_startup_runtime_generated.cpp` (15/15)
  8. `src/rendering/world/source_conveyor_tu15_generated.cpp` (15/15)
  9. `src/platform/source_static_registration_tu15_generated.cpp` (9/9)
  10. `src/campaign/ai/source_campaign_ai_object_decisions_tu15_generated.cpp` (8/8)
- **Ground-Truth Build & Audit**: `tools/check_frame_misc_unit_headers.py` passed (`units failing: 0`). Ground-truth `build.ninja`-filtered operand audit of `build-perf-4k60/native-operands/` confirms **92 of 153** actively linked `halo2_native` generated units are now 100% native and **2,356 / 7,505** `run_*` bodies are native (including Codex's Dec 3 hot-path bindings and `281890`).
- **Live Parity Verification (`build-perf-4k60/halo2_native`, SHA256 `13fa4bf7b927cc92995732ea9fddfc1fa68846b5f033264b6c5dc3144c3cf6a2`, log `build-perf-4k60/build-20261206-114901.log`, receipts under `build/test-results/round-20261206-rounds21-23-live/`)**:
  - **Armory 3-role (300 frames)**: `default`, `reference`, and `verify` all `exit=0`, `0 validation-msgs`, bit-identical (`fa37799eff3ece2e` / `trace=591fd4841baa`), verifying **929** live calls (`31,620` ordered accesses, `9,237` stores) across **23** newly bound owners with zero differences.
  - **8-map deterministic MP reference vs verify (`--workers 1`)**: `8 identical, 0 different` (`exit 0/0`, `differs=0` on `coagulation:1/4`, `headlong:4`, `zanzibar:1`, `containment:4`, `burial_mounds:4`, `turf:1`, `waterworks:4`), verifying **104** live calls (`2,312` ordered accesses, `1,688` stores) with zero differences.
  - **Cairo Station SP verify (`sp:01b_spacestation:450`)**: `exit=0`, `differs=0` (`0a2f71f943b98098`), verifying **13** live calls (`289` ordered accesses, `211` stores) with zero differences.

### Round 24 — 32 Newly Bound Owners (+4 Entire Units 100% Native -> 96/153 Linked Units)

- **All 32 Remaining Owners Across 4 Linked Pure-TU1.5 Units Validated & Bound (`BOUND: 682 -> 714`, `OWNERS: 684 -> 716`, 8,000 cases/owner + Census + Verify + ASan/UBSan + Mutants + Variants; receipts in `build/test-results/round-20261206-round24/*.json`, 136K)**:
  - **Shared x87 inline-asm helper**: `src/gameplay/native_tu15_x87_helpers.hpp` (`single_spill`, `double_spill`, `integer_spill`, `root`, `fpatan`, `integer_multiply`, `fcos`, `fsin`).
  - **`src/campaign/ai/source_unit_speech_tu15_generated.cpp` (9/9 -> 100% native)**: `D3300`, `110520` (1.24M ordered stores, 7/7 branches), `110B60`, `18F510` (2-copy owner also bound in `src/audio/source_object_loop_audio_tu15_generated.cpp`, 6/6 branches), `18F7A0`, `18F810`, `1D4400`, `21F860`, `380DD0`.
  - **`src/gameplay/world/source_teleporter_tu15_generated.cpp` (11/11 -> 100% native)**: `B2CD0`, `11EF30`, `1A6530`, `1A66B0`, `1A6930`, `1A6A40` (9/9 branches, x87 `fpatan`/`fcos`/`fsin`/`integer_spill`), `24EEE0`, `24F090`, `24F200` (5/5 branches, x87 `root`/`single_spill`/`compare_and_pop`).
  - **`src/physics/source_cloth_tu15_generated.cpp` (8/8 -> 100% native)**: `119060`, `1190D0`, `119880` (1.33M ordered stores, DF `rep movsd`, x87 `double_spill`/`integer_multiply`), `119AC0`, `119E70`, `11A160` (x87 `root`/`single_spill`), `11AB10`.
  - **`src/gameplay/vehicles/source_vehicle_auxiliary_tu15_generated.cpp` (7/7 -> 100% native)**: `F85C0` (891k ordered stores, DF `rep stosd`), `1DA710`, `288E70` (2-copy owner also bound in `src/gameplay/animation/source_animation_composition_tu15_generated.cpp`, 523k ordered stores, packed SSE NaN-pinned via `native_packed_sse`, `load128`/`store128`, `reciprocal_sqrt`), `305140` (SEH `fs_base` + indirect vtable dispatch), `30BAE0`, `383130`, `383B30` (tail-call `2F7A10`).
- **Ground-Truth Build & Audit**: `tools/check_frame_misc_unit_headers.py` passed (`units failing: 0`). Serialized rebuild (`JOBS=4 tools/build_perf.sh`) produced `build-perf-4k60/halo2_native` (SHA256 `e64fac82ad5bff1e8d83e59b0343889bf62aa66ba44a4258a9a851ba4cc74fe0`, log `build-perf-4k60/build-20261206-155445.log`). Ground-truth `build.ninja`-filtered audit of `build-perf-4k60/native-operands/` confirms **96 / 153** built linked `halo2_native` generated units are now 100% native (0 remaining functions) and **2,385 / 7,505** `run_*` bodies are native (`5,120` remaining across 57 units).
- **Live Parity Verification (`--workers 1`, receipts under `build/test-results/round-20261206-round24-live/`, 88K)**:
  - **Armory 3-role (300 frames)**: `default`, `reference`, and `verify` all `exit=0`, `0 validation-msgs`, bit-identical (`fa37799eff3ece2e` / `trace=591fd4841baa`), verifying **4** live calls (`11` ordered accesses, `6` stores across `30BAE0`, `383B30`, `383130`, `380DD0`) with zero differences.
  - **8-map deterministic MP reference vs verify (`--workers 1`)**: `8 identical, 0 different` (`exit 0/0`, `differs=0` across `burial_mounds:4`, `coagulation:1/4`, `containment:4`, `headlong:4`, `turf:1`, `waterworks:4`, `zanzibar:1`), verifying **10,832** live calls (`743,488` ordered accesses, `207,048` stores across 6 active owners including `5,400` calls each on `1A6930` teleporter entrance mark and `1A6A40` teleporter pair tick) with zero differences.
  - **Cairo Station SP verify (`sp:01b_spacestation:450`)**: `exit=0`, `differs=0` (`0a2f71f943b98098`), verifying **13** live calls (`215` ordered accesses, `105` stores across 7 active owners including `119060`, `119880`, and `119AC0` cloth creation/binding/initialization) with zero differences.

### Round 25 — 43 Newly Bound Owners (+4 Entire Units Strictly 100% Native -> 96/153 Strict Linked Units)

- **All 43 Owners Across 5 Linked Pure-TU1.5 Units Validated & Bound (`BOUND: 714 -> 757`, `OWNERS: 716 -> 759`, 8,000 cases/owner + Census + Verify + ASan/UBSan + Mutants + 5 Shared-Unit Variants; receipts in `build/test-results/round-20261206-round25/*.json`, 176K)**:
  - **`src/audio/source_sound_frontend_events_tu15_generated.cpp` (14/14 -> strictly 100% native)**: `383D40` (4-unit shared copy also bound in `source_sound_frontend_dpc`, `source_sound_sdk`, and `source_sound_timed_notifications`), `38C5CA`, `38A9C4`, `38BB54`, `38BB72`, `389132`, `38936C`, `388B72`, `3891B3`, `3892D0`, `38AFC1`.
  - **`src/rendering/source_geometry_cache_frame_tu15_generated.cpp` (13/13 -> strictly 100% native)**: `13B2E0`, `13B320`, `13FD10` (2-unit shared copy also bound in `source_combat_action`), `140430` (2-unit shared copy also bound in `source_combat_action`), `22A810`, `130720`, `130890` (direct tail-call `130F90`), `130BD0`, `130DA0`, `130F90` (12/12 branches).
  - **`src/gameplay/units/source_player_departure_tu15_generated.cpp` (13/13 -> strictly 100% native)**: `2E4D60`, `14EAD0` (direct tail-call `15A950`), `19DBF0`, `19DC50` (DF `repz cmpsw`, matching EDI-before-ESI read order), `19DD10` (DF `rep movsd`), `6A9A0`, `88C50` (DF `repz cmpsd`, matching EDI-before-ESI read order), `15A860` (indirect vtable `+0x1C`), `15A950` (indirect vtable `+0x20`), `155920`.
  - **`src/rendering/effects/source_particle_swarm_tu15_generated.cpp` (5/5 -> strictly 100% native)**: `2C33A0`, `2C3480` (x87 `fabs`/`compare_and_pop` + scalar SSE + `rsqrt`), `2C35E0`, `2C3730`, `2C3840` (719k ordered stores, 132.8k genuine children).
  - **`src/input/source_input_collection_tu15_generated.cpp` (7/12 strictly native; 5 larger x87 routines remain)**: `149E96`, `193ED6`, `23BC5B`, `CAE40`, `21EF20`, `14BB3C`, `193A4C`.
- **Ground-Truth Build & Audit (Strict Entry-Level Correction)**: `tools/check_frame_misc_unit_headers.py` passed (`units failing: 0`). Serialized rebuild (`JOBS=4 tools/build_perf.sh`) produced `build-perf-4k60/halo2_native` (SHA256 `359c131e3e0bd70106ab61436b86936a616827410b07fbe72f5769ef233a5680`, log `build-perf-4k60/build-20261206-180726.log`). Tightened the `build.ninja`-filtered audit of `build-perf-4k60/native-operands/` from a substring check (which falsely counted translated x87 routines calling `native_single_spill`/`native_fcos`/etc., yielding `101/153` and `2,432/7,505`) to a strict entry-level check: **96 / 153** built linked `halo2_native` generated units are strictly 100% native (`+4` over `92/153` strictly native after Round 24), and **2,032 / 7,505** `run_*` bodies are strictly native (`+47` newly native linked sites: 43 new owners + 4 shared-copy sites across `source_sound_frontend_dpc`, `source_sound_sdk`, and `source_combat_action`; `5,473` remaining across 57 units).
- **Live Parity Verification (`--workers 1`, all 43 Round 25 toggles enabled, receipts under `build/test-results/round-20261206-round25-live/`, 84K)**:
  - **Armory 3-role (300 frames)**: `default`, `reference`, and `verify` all `exit=0`, `0 validation-msgs`, bit-identical (`fa37799eff3ece2e` / `trace=591fd4841baa`), verifying **903** live calls (`9,866` ordered accesses, `5,311` stores across `130720`, `130890`, `130DA0`, `130F90`) with zero differences.
  - **8-map deterministic MP reference vs verify (`--workers 1`)**: `8 identical, 0 different` (`exit 0/0`, `differs=0` across `burial_mounds:4`, `coagulation:1/4`, `containment:4`, `headlong:4`, `turf:1`, `waterworks:4`, `zanzibar:1`), verifying **15,417** live calls (`187,855` ordered accesses, `94,625` stores across `130720`, `130890`, `130DA0`, `130F90`, and `19DD10`) with zero differences.
  - **Cairo Station SP verify (`sp:01b_spacestation:450`)**: `exit=0`, `differs=0` (`0a2f71f943b98098`), verifying **1,493** live calls (`19,800` ordered accesses, `9,725` stores across `130720`, `130890`, `130DA0`, `130F90`) with zero differences.

### Round 26 — 46 Newly Bound Owners (+4 Entire Units Strictly 100% Native -> 100/153 Strict Linked Units & 803 BOUND Owners)

- **All 46 Remaining Owners Across 4 Linked Pure-TU1.5 Units Validated & Bound (`BOUND: 757 -> 803`, `OWNERS: 759 -> 805`, `VAL_OWNERS: 758 -> 804`, 8,000 cases/owner + Census + Verify + ASan/UBSan + 138/138 Mutants + 10 Shared-Unit Variants; receipts in `build/test-results/round-20261206-round26/*.json`, 196K)**:
  - **`src/audio/source_sound_startup_tu15_generated.cpp` (7/7 -> strictly 100% native)**: `12EB50`, `1972C0`, `1973E0`, `2254F0`, `2275A0`, `227EA0`, `224EC0`.
  - **`src/campaign/source_level_handles_new_map_tu15_generated.cpp` (11/11 -> strictly 100% native; 8 newly converted)**: `1A6000`, `1A59D0`, `1A5960`, `140BC0` (+2 shared copies in `source_ai_frame` & `source_shadow_frame`), `140910` (+2 shared copies in `source_ai_frame` & `source_shadow_frame`), `1A5F10`, `1A6020`, `32B560` (CRT `qsort`, +1 shared copy in `source_ai_frame`).
  - **`src/audio/source_startup_sound_storage_tu15_generated.cpp` (17/17 -> strictly 100% native; 13 newly converted)**: `11F5E0`, `127EE0` (7.54M ordered stores, scalar `xmm0`/`xmm1`, DF `rep stosd`), `12DAD0` (DF `rep stosd`/`rep stosb`), `1563A0` (+2 shared copies in `source_sandbox_special` & `source_combat_action`), `18B5C0`, `2131B0` (+1 shared copy in `source_sandbox_special`), `21EFE0`, `220550`, `220AD0`, `223EA0`, `2247B0`, `2293E0` (+2 shared copies in `source_sandbox_special` & `source_combat_action`), `22C440`.
  - **`src/input/source_profile_binding_tu15_generated.cpp` (18/18 -> strictly 100% native)**: `53840`, `54FB0`, `55E30`, `65690`, `65850`, `142650`, `14AE25`, `14AE8D`, `14DF40` (`shld`/`cdq` 64-bit MAC packer), `156320`, `192931`, `192B91`, `193CD1`, `1AA360`, `21DCB0`, `23CBF2`, `33C971`, `33CE8D` (direct tail-jump vtable thunk via `Port::enter`).
- **Ground-Truth Build & Audit (Strict Entry-Level)**: `tools/check_frame_misc_unit_headers.py` passed (`units failing: 0`). Serialized rebuild (`JOBS=4 tools/build_perf.sh`) produced `build-perf-4k60/halo2_native` (SHA256 `73d64eede9356cb108b46c5e0f6f0cd45a5cac78ba1ab7dd05d81b27ebddd1a2`, log `build-perf-4k60/build-20261207-085713.log`). Strict entry-level `build.ninja`-filtered audit of `build-perf-4k60/native-operands/` confirms **100 / 153** built linked `halo2_native` generated units are now strictly 100% native (`+4` over `96/153` after Round 25: 97 with `tot > 0, rem == 0` plus 3 fully-replaced `tot == 0` units), and **2,088 / 7,505** `run_*` bodies are strictly native (`+56` newly native linked sites: 46 primary owners + 10 shared-copy sites across `source_ai_frame`, `source_shadow_frame`, `source_sandbox_special`, and `source_combat_action`; `5,417` remaining across 53 units).
- **Live Parity Verification (`--workers 1`, all 46 Round 26 toggles enabled, receipts under `build/test-results/round-20261206-round26-live/`, 92K)**:
  - **Armory 3-role (300 frames)**: `default`, `reference`, and `verify` all `exit=0`, `0 validation-msgs`, bit-identical (`fa37799eff3ece2e` / `trace=591fd4841baa`), verifying **1,335** live calls (`36,313` ordered accesses, `18,031` stores across `32B560`, `140BC0`, `140910`, `1563A0`, `2293E0`, `2131B0`) with zero differences.
  - **8-map deterministic MP reference vs verify (`--workers 1`)**: `8 identical, 0 different` (`exit 0/0`, `differs=0` across `burial_mounds:4`, `coagulation:1/4`, `containment:4`, `headlong:4`, `turf:1`, `waterworks:4`, `zanzibar:1`), verifying **2,409** live calls (`19,993` ordered accesses, `9,201` stores across `140BC0`, `140910`, `1563A0`, `2293E0`, `2131B0`) with zero differences.
  - **Cairo Station SP reference vs verify (`sp:01b_spacestation:450`)**: `1 identical, 0 different` (`exit 0/0`, `differs=0`, `0a2f71f943b98098`), verifying **3** live calls (`49` ordered accesses, `31` stores across `1563A0`, `2293E0`, `2131B0`) with zero differences.

### Round 27 — 63 Newly Bound Owners (+4 Entire Units Strictly 100% Native -> 104/153 Strict Linked Units & 866 BOUND Owners)

- **All 63 Remaining Owners Across 4 Linked Pure-TU1.5 Units Validated & Bound (`BOUND: 803 -> 866`, `OWNERS: 805 -> 868`, `VAL_OWNERS: 804 -> 867`, 8,000 cases/owner = 504,000 release comparisons, 41.45M ordered stores, 1.28M children + Census + Verify + ASan/UBSan + 160/160 branches + 189/189 Mutants + 30 Shared-Unit Variants; receipts in `build/test-results/round-20261207-round27/*.json`, 276K)**:
  - **`src/campaign/source_campaign_completion_tu15_generated.cpp` (13/13 -> strictly 100% native)**: `64FD0`, `12E490`, `13B3C0` (direct children `193257`/`12E490` and direct tail calls `191750`/`13B4A0`), `13B4A0` (scalar SSE + x87 `integer_spill`; bound only to `source_campaign_completion`), `154F80`, `155190` (`REPE CMPSB` ESI-before-EDI pinned in `retained()`), `191580` (4-arg `dispatch` tail-call `5A080`), `191750`, `191FB0` (direct child `191580`, fast/full `ret 4` exits), `192A41`, `192AC1` (`REPE CMPSD` ESI-before-EDI pinned in `retained()`, 4-arg `dispatch` tail-call `192B1D`), `193257`, `32C0A0` (CRT `strrchr` with DF `std`/`cld`).
  - **`src/rendering/renderer/source_render_object_startup_tu15_generated.cpp` (23/23 -> strictly 100% native; 15 newly converted + 28 compatible shared-unit copies)**: `16780` (+4 copies: `source_combat_action`, `physics_live_support`, `source_model_render`, `source_map_world_support`), `2B480` (x87 8-byte `read_half`/`double_spill`/`store_half`, +1 compat copy in `source_combat_action`), `3B890` (+4), `3D260` (+4), `43880` (+3), `13FC50` (+1), `157E10` (+1 in `source_sandbox_special`), `171E10`, `176C80` (+1), `1789F0` (direct tail-call `176C80`, +1), `17E640` (+1), `1800B0` (+3), `186CB0` (+2), `228260`, `31D400` (+2 in `source_final_startup_storage` & `source_ui_script_startup`).
  - **`src/campaign/scripting/source_workshop_script_builtins_tu15_generated.cpp` (18/18 -> strictly 100% native; 17 newly converted + 2 shared-unit copies)**: `BE130`, `11DB00`, `128A20`, `18D1D0`, `20D070` (+1 in `source_campaign_runtime`), `20D0D0` (+1 in `source_campaign_runtime`), `27CA60` (direct tail-call `20D070`), `27F760`, `2ABCA0`, `2ABEA0`, `2ACCF0`, `2AD6E0`, `2AF4C0`, `2B3E10`, `2B63C0`, `2B64B0`, `2B6550`.
  - **`src/audio/source_sound_ac97_output_tu15_generated.cpp` (22/22 -> strictly 100% native; 18 newly converted)**: `38851E`, `38A687` (best-fit scratch pool allocator + COM vtable AddRef), `38E2E0` (DSP engine init with 6 direct children), `38ECFF` (codec semaphore poll), `38ED2C` (cold reset + ready poll), `38EDF4` (channel CIV/LVI programmer with signed `idiv`), `38EE84`, `38EEB5`, `38EEF1`, `38EF59`, `38EFEA` (channel DMA reset with self-clearing CR_RR bit), `38F0AA` (channel DMA start preserving empty-preimage `cold_start_action` MMIO write at `38F0F3`), `38F104`, `38F5E2`, `38F5EF`, `38F66A`, `38F692`, `38F6F4` (shifted-frame GP DSP image loader).
- **Ground-Truth Build & Audit (Strict Entry-Level)**: `tools/check_frame_misc_unit_headers.py` passed (`units failing: 0`). Serialized rebuild (`JOBS=4 tools/build_perf.sh`) produced `build-perf-4k60/halo2_native` (SHA256 `39eaa9c8a2b1abb1826c32f7b8cf7461f3f9e7c89b589affd894573890c3c1f9`, log `build-perf-4k60/build-20261207-105920.log`). Strict entry-level `build.ninja`-filtered audit of `build-perf-4k60/native-operands/` confirms **104 / 153** built linked `halo2_native` generated units are now strictly 100% native (`+4` over `100/153` after Round 26), and **2,181 / 7,505** `run_*` bodies are strictly native (`+93` newly native linked sites: 63 primary owners + 30 shared-copy sites across `physics_live_support` [10], `source_combat_action` [7], `source_map_world_support` [5], `source_model_render` [3], `source_campaign_runtime` [2], `source_sandbox_special` [1], `source_final_startup_storage` [1], and `source_ui_script_startup` [1]; `5,324` remaining across 49 units).
- **Live Parity Verification (`--workers 1`, all 63 Round 27 toggles enabled, receipts under `build/test-results/round-20261207-round27-live/`, 96K)**:
  - **Armory 3-role (300 frames)**: `default`, `reference`, and `verify` all `exit=0`, `0 validation-msgs`, bit-identical (`fa37799eff3ece2e` / `trace=591fd4841baa`), live-verifying **25** calls (`3,085` ordered accesses, `1,924` stores across 14 owners: `16780`, `2B480`, `3B890`, `3D260`, `43880`, `13FC50`, `171E10`, `176C80`, `1789F0`, `17E640`, `1800B0`, `186CB0`, `228260`, `31D400`) with zero differences.
  - **8-map deterministic MP reference vs verify (`--workers 1`)**: `8 identical, 0 different` (`exit 0/0`, `differs=0` across `burial_mounds:4`, `coagulation:1/4`, `containment:4`, `headlong:4`, `turf:1`, `waterworks:4`, `zanzibar:1`), live-verifying **4,960** calls (`17,928` ordered accesses, `11,832` stores across 8 owners: `43880`, `13FC50`, `176C80`, `1789F0`, `17E640`, `1800B0`, `186CB0`, `31D400`) with zero differences.
  - **Cairo Station SP reference vs verify (`sp:01b_spacestation:450`)**: `1 identical, 0 different` (`exit 0/0`, `differs=0`, `0a2f71f943b98098`), live-verifying **19** calls (`1,640` ordered accesses, `1,479` stores across 8 owners: `43880`, `13FC50`, `176C80`, `1789F0`, `17E640`, `1800B0`, `186CB0`, `31D400`) with zero differences.

### Round 28 — 70 Newly Bound Owners (+4 Entire Units Strictly 100% Native -> 108/153 Strict Linked Units & 936 BOUND Owners)

- **All 70 Remaining Owners Across 4 Linked Pure-TU1.5 Units Validated & Bound (`BOUND: 866 -> 936`, `OWNERS: 868 -> 938`, `VAL_OWNERS: 867 -> 937`, 8,000 cases/owner = 560,000 release comparisons, 16.31M ordered stores, 1.79M children + Census + Verify + ASan/UBSan + 255/255 branches + 210/210 Mutants + 10 Shared-Unit Variants; receipts in `build/test-results/round-20261207-round28/*.json`, 280K)**:
  - **`src/rendering/world/source_texture_camera_producer_tu15_generated.cpp` (17/17 -> strictly 100% native; 14 newly converted)**: `13C00` (`s.required` `2F950`/`2FD70`), `255C0` (`rep stosd` forward/reverse DF), `255E0` (SSE scalar compare + `lahf` `0x44`), `256D0`, `25800` (pinned SSE `_mm_mul_ss` dual-NaN at `258C2`, `s.required` `2B770`/`25940`), `2B770` (`s.required` `2B700`/`2F950`), `3EA50`, `14AA8C`, `14CD61`, `14CD8D`, `229A90` (`s.required` `2F5E0`/`2F620`/`2F690`/`2F7E0`/`2C470`), `23590B`, `2ACC20`, `2ACC70`.
  - **`src/platform/source_final_startup_storage_tu15_generated.cpp` (29/29 -> strictly 100% native; 17 newly converted + 10 compatible shared-unit copies)**: `137870` (+1 in `source_campaign_environment`), `149630`, `149680` (+1 in `source_ai_frame`), `1CB130`, `1CFA40` (+1 in `source_ai_actor`), `1D0250` (+1 in `physics_live_support`), `1D6EE0`, `1E7D90` (+1 in `source_scene_device_constructor`), `1F5EA0`, `208BF0` (+1 in `source_ai_actor`), `213C00` (+1 in `source_ai_actor`), `22C980`, `22CDC0`, `261A10` (+1 in `source_ai_actor`), `265E80` (+1 in `source_ai_actor`), `297640` (+1 in `source_ai_actor`), `29BE40` (x87 `fsin`/`fcos` + 6 pinned SSE `_mm_mul_ss` dual-NaN sites; bound only to `source_final_startup_storage`, skipping `source_ai_actor`'s C1-clearing variant).
  - **`src/audio/dsp/source_sound_dsp_image_tu15_generated.cpp` (19/19 -> strictly 100% native; 19 newly converted)**: `3879B3` (indirect tail call), `388275`, `388294`, `388309` (faithful `0x38846Eu` GP service-site delivery + self-clearing GP poll), `38850A`, `388576`, `38DD0C`, `38DD26`, `38DD54` (MMIO `dsp_store` routing), `38DE07` (MMIO `dsp_store` routing), `38DE59`, `38DE81` (MMIO `dsp_store` routing), `38DF59`, `38DFD2`, `38DFFF`, `38E668`, `38E6DF`, `38F544`, `38F5F3`.
  - **`src/gameplay/multiplayer/source_ctf_activation_tu15_generated.cpp` (20/20 -> strictly 100% native; 20 newly converted)**: `A6780`, `B1A10`, `106350`, `15A500`, `15A560` (`rep stosd` + vtable `+0xC` tail dispatch), `15AFB0` (direct tail-jump `15B840` + SSE local-player weight init), `15B3B0`, `15B840`, `15D750`, `15F5E0` (dual tail dispatches `15C840`/vtable `+0xC`), `160680`, `160A90`, `160D40`, `160DA0`, `160E50`, `160F10`, `164930`, `165610` (SSE `ucomiss` + `lahf` `0x44` + `comiss` kill-plane Z check), `1A87C0`, `1F1A60`.
- **Ground-Truth Build & Audit (Strict Entry-Level)**: `tools/check_frame_misc_unit_headers.py` passed (`units failing: 0`). Serialized rebuild (`JOBS=4 tools/build_perf.sh`) produced `build-perf-4k60/halo2_native` (SHA256 `e54d243dd10a30913c4600632a2db1e05c4df575f0647d0ac22aa08abae74d0c`, log `build-perf-4k60/build-20261207-175321.log`). Strict entry-level `build.ninja`-filtered audit of `build-perf-4k60/native-operands/` confirms **108 / 153** built linked `halo2_native` generated units are now strictly 100% native (`+4` over `104/153` after Round 27), and **2,261 / 7,505** `run_*` bodies are strictly native (`+80` newly native linked sites: 70 primary owners + 10 shared-copy sites across `source_ai_actor` [6], `source_ai_frame` [1], `source_campaign_environment` [1], `physics_live_support` [1], and `source_scene_device_constructor` [1]; `5,244` remaining across 45 units).
- **Live Parity Verification (`--workers 1`, all 70 Round 28 toggles enabled, receipts under `build/test-results/round-20261207-round28-live/`, 108K)**:
  - **Armory 3-role (300 frames)**: `default`, `reference`, and `verify` all `exit=0`, `0 validation-msgs`, bit-identical (`fa37799eff3ece2e` / `trace=591fd4841baa`), live-verifying **1,509** calls (`65,960` ordered accesses, `34,045` stores across 14 owners: `13C00`, `256D0`, `25800`, `3EA50`, `229A90`, `137870`, `1CFA40`, `1D0250`, `1E7D90`, `208BF0`, `213C00`, `261A10`, `265E80`, `297640`) with zero differences.
  - **8-map deterministic MP reference vs verify (`--workers 1`)**: `8 identical, 0 different` (`exit 0/0`, `differs=0` across `burial_mounds:4`, `coagulation:1/4`, `containment:4`, `headlong:4`, `turf:1`, `waterworks:4`, `zanzibar:1`), live-verifying **64** calls (`4,368` ordered accesses, `3,496` stores across 8 owners: `1CFA40`, `1D0250`, `1E7D90`, `208BF0`, `213C00`, `261A10`, `265E80`, `297640`) with zero differences.
  - **Cairo Station SP reference vs verify (`sp:01b_spacestation:450`)**: `1 identical, 0 different` (`exit 0/0`, `differs=0`, `0a2f71f943b98098`), live-verifying **8** calls (`546` ordered accesses, `437` stores across 8 owners: `1CFA40`, `1D0250`, `1E7D90`, `208BF0`, `213C00`, `261A10`, `265E80`, `297640`) with zero differences.

### Round 29 — 107 Newly Bound Owners (Milestone: 1,043 BOUND Owners; +3 Entire Units Strictly 100% Native -> 108/160 Linked Units & 104/139 Pure TU1.5 Units)

- **All 107 Remaining Unconverted Owners Across 3 Complete Linked Pure-TU1.5 Units Validated & Bound (`BOUND: 936 -> 1,043`, `OWNERS: 938 -> 1,045`, `VAL_OWNERS: 937 -> 1,044`, 8,000 cases/owner = 856,000 release comparisons, 72.90M ordered stores, 3.96M children + Census + Verify + ASan/UBSan + 231/231 branches [0 unreachable] + 321/321 Mutants + 14 Shared-Unit Variants; receipts in `build/test-results/round-20261208-round29/*.json`, 428K)**:
  - **`src/audio/source_sound_frontend_dpc_tu15_generated.cpp` (30/30 -> strictly 100% native; 26 newly converted + 2 shared copies in `source_sound_sdk`)**: `383DA9`, `383DCE`, `383DEC` (+1 in `source_sound_sdk`), `38405A` (x87 sample-rate Hz-to-pitch conversion with `spill_single`), `38524F` (+1 in `source_sound_sdk`), `385D69`, `386905`, `386EAA`, `386FD1`, `387ACE`, `387B67`, `388915`, `388978`, `3890F0`, `389148`, `38918C`, `389325`, `3894E7`, `38A99E`, `38B2DA`, `38BF73`, `38BFD8`, `38CAD7`, `38CBB9`, `38CBE8`, `38CC02`.
  - **`src/audio/source_sound_sdk_tu15_generated.cpp` (35/35 -> strictly 100% native; 29 newly converted; `33C29D` already native directly via `read_boot_mode(s)` in commit `e8daa26e8`)**: `37DA9A` (`s.required`), `383D5F`, `383F7E`, `3841F0`, `384212`, `3842B0`, `38568E`, `386D4A`, `3876D1`, `38780A`, `387877`, `38796C`, `387A32`, `387BAA`, `3886F2`, `38871C`, `388817`, `3888A8`, `389378`, `38A2DD`, `38A33A`, `38A37C`, `38A407`, `38A4D8`, `38A988`, `38A993`, `38E801`, `38EC8B`, `38ECF7`.
  - **`src/ui/source_ui_script_startup_tu15_generated.cpp` (67/67 -> strictly 100% native; 52 newly converted + 12 compatible shared copies; `16E450`/`16E4B0`/`16E600`/`16E860` already native; skipped non-TU1.5 `D7320` copy in `source_damage_delivery_runtime`)**: `20650` (+1 in `death_cycle_runtime`), `59670`, `84890`, `848B0`, `D7320`, `11F390`, `126890` (+1 in `physics_live_support`), `13BC10`, `13BC32` (`rep stosd` forward/backward + SSE + tail-call `13D710`), `13D710`, `13D722` (+1 in `physics_live_support`), `1410A7`, `1410F5`, `14A17D`, `14A1FF`, `168BA3` (+1 in `physics_live_support`), `16E3D0` (+1 in `physics_live_support`), `192380`, `192A05`, `19307A`, `193B22`, `193B63`, `193BC3`, `1976CF`, `1976FE`, `19E0AB`, `1AB975`, `1E6FB0` (+1 in `source_campaign_runtime`), `2112B0` (+1 in `source_campaign_runtime`), `211360` (+1 in `source_campaign_runtime`), `212470` (+1 in `source_campaign_runtime`), `2129D0` (+1 in `source_campaign_runtime`), `212A20` (+1 in `source_campaign_runtime`), `231048`, `232A33`, `23B649`, `23B670`, `23B813`, `23B823`, `23B844`, `23B861`, `23BE50`, `23BE6B`, `23C17A`, `23C1AE`, `23C1BE`, `25A71C`, `25B5CA`, `25D841`, `25D886`, `29FF80` (+1 in `physics_live_support`), `381390`.
- **Ground-Truth Build & Audit (Strict Entry-Level)**: `tools/check_frame_misc_unit_headers.py` passed (`units failing: 0`). Serialized rebuild (`JOBS=4 tools/build_perf.sh`) produced `build-perf-4k60/halo2_native` (SHA256 `6761b38405e1b82d083a7607036ced58ffd6739b8bb56377f91c178d6805148c`, log `build-perf-4k60/build-20261214-045814.log`, 880K). Full transitive `halo2_native` `build.ninja`-graph strict entry-level audit of `build-perf-4k60/native-operands/` (covering both TU1.5 `s.instruction_literal`/`s.instruction` and legacy `s.services.instruction` generated units) confirms all three target units now have **0 remaining unconverted `run_*` bodies**, **+121** Round 29 sites are active across 6 linked units (`source_sound_frontend_dpc` [26], `source_sound_sdk` [31], `source_ui_script_startup` [52], `source_campaign_runtime` [6], `physics_live_support` [5], `death_cycle_runtime` [1]), **108 / 160** linked generated units are strictly 100% native (**104 / 139** pure `*_tu15_*` linked units strictly 100% native), and **2,808 / 8,723** `run_*` bodies are strictly native (`5,915` remaining across 52 units).
- **Live Parity Verification (`--workers 1`, all 107 Round 29 toggles enabled, receipts under `build/test-results/round-20261208-round29-live/`, 116K)**:
  - **Armory 3-role (300 frames)**: `default`, `reference`, and `verify` all `exit=0`, `0 validation-msgs`, bit-identical (`fa37799eff3ece2e` / `trace=591fd4841baa`), live-verifying **63** calls (`6,689` ordered accesses, `5,500` stores across 25 owners: `11F390`, `126890`, `13BC10`, `13BC32`, `13D710`, `13D722`, `1410F5`, `168BA3`, `16E3D0`, `1976CF`, `1976FE`, `1AB975`, `1E6FB0`, `2112B0`, `211360`, `212470`, `2129D0`, `212A20`, `231048`, `25A71C`, `25B5CA`, `29FF80`, `387BAA`, `38A988`, `38A993`) with zero differences.
  - **8-map deterministic MP reference vs verify (`--workers 1`)**: `8 identical, 0 different` (`exit 0/0`, `differs=0` across `burial_mounds:4`, `coagulation:1/4`, `containment:4`, `headlong:4`, `turf:1`, `waterworks:4`, `zanzibar:1`), live-verifying **288** calls (`3,608` ordered accesses, `2,112` stores across 8 owners: `11F390`, `16E3D0`, `1976CF`, `25A71C`, `29FF80`, `387BAA`, `38A988`, `38A993`) with zero differences.
  - **Cairo Station SP reference vs verify (`sp:01b_spacestation:450`)**: `1 identical, 0 different` (`exit 0/0`, `differs=0`, `0a2f71f943b98098`), live-verifying **36** calls (`451` ordered accesses, `264` stores across 8 owners: `11F390`, `16E3D0`, `1976CF`, `25A71C`, `29FF80`, `387BAA`, `38A988`, `38A993`) with zero differences.

### Round 30 — 94 Newly Bound Owners + 2 Extended Shared Owners (+6 Entire Units Strictly 100% Native -> 115/160 Linked Units, 111/139 Pure TU1.5 Units & 1,137 BOUND Owners)

- **All 94 Remaining Unconverted Owners + 2 Shared-Copy Extensions (`1459B0`, `22C440`) Across 6 Complete Linked Pure-TU1.5 Units Validated & Bound (`BOUND: 1,043 -> 1,137`, `OWNERS: 1,045 -> 1,139`, `VAL_OWNERS: 1,044 -> 1,138`, 8,000 cases/owner across 96 validated owners = 768,000 release comparisons, 7,845,295 ordered stores, 688,565 children + Census + Verify + ASan/UBSan + 264/264 branches [0 unreachable] + 291/291 Mutants + 29 Shared-Unit Variants [23 new cross-unit variants + 6 re-validated]; receipts in `build/test-results/round-20261214-round30/*.json`, 400K)**:
  - **`src/gameplay/vehicles/source_vehicle_director_tu15_generated.cpp` (21/21 -> strictly 100% native; 1 newly converted)**: `247140`.
  - **`src/gameplay/vehicles/source_vehicle_look_tu15_generated.cpp` (3/3 -> strictly 100% native; 1 newly converted + 1 shared copy in `source_sandbox_special`)**: `18A300`.
  - **`src/rendering/effects/source_lens_query_tu15_generated.cpp` (20/20 -> strictly 100% native; 12 newly converted + 4 shared copies in `source_lens_draw`; also updated `tools/native_lens_query_walk_replacements.py` callee-pin table so `20B90` remains installed alongside bound `4026B0`/`402710`/`C1E90`)**: `20750`, `20D60`, `2E520`, `48AF0`, `32EA95`, `32EAE8`, `3803B0`, `402650`, `4026B0`, `402710`, `405560`, `40B080`.
  - **`src/campaign/source_campaign_environment_tu15_generated.cpp` (25/25 -> strictly 100% native; 18 newly converted + 1 shared copy in `source_campaign_activation`)**: `1310F0`, `1329B0`, `132CD0`, `1330E0`, `1336C0`, `1338F0`, `1343B0`, `137730`, `137800`, `1378B0`, `1378C0`, `1378E0`, `137AC0`, `137BF0`, `137C60`, `14DE90`, `381010`, `3811B0`.
  - **`src/campaign/ai/source_campaign_ai_object_callbacks_tu15_generated.cpp` (22/22 -> strictly 100% native; 22 newly converted)**: `CE260`, `E77D0`, `1B92D0`, `1BEC60`, `267A40`, `268140`, `268490`, `268510`, `268810`, `268880`, `268A70`, `268AE0`, `268BB0`, `268FA0`, `269940`, `269A60`, `269B60`, `269BF0`, `269CA0`, `271790`, `2A7450`, `2A74C0`.
  - **`src/rendering/effects/source_effect_particle_frame_tu15_generated.cpp` (79/79 -> strictly 100% native; 40 newly converted + 2 extended shared owners `1459B0` & `22C440` + 21 cross-unit shared copies across `death_cycle_runtime`, `source_combat_action`, `source_map_world_support`, `source_ai_frame`, and `physics_live_support`; also updated `tools/native_particle_transform_matrix_calls_replacements.py` callee-pin table so `250AC0` matrix calls and `251F70` remain installed alongside bound `1458A0`/`1459B0`)**: `11F9C0`, `1458A0`, `148DE0`, `16E940`, `177020`, `177FA0`, `178290`, `178920`, `17BA10`, `17BA50`, `17DE10`, `17E160`, `22AC50`, `22AC60`, `22AC70`, `22AC80`, `22ACC0`, `22ACD0`, `22AD20`, `22AD30`, `22AD40`, `22AD50`, `22B6E0`, `22B6F0`, `22B700`, `22B750`, `22B760`, `22B780`, `22C480`, `230B10`, `2501C0`, `250220`, `2502B0`, `250310`, `250380`, `250450`, `252100`, `2C3E30`, `2C4110`, `380E70` (plus extended `1459B0`, `22C440`).
- **Ground-Truth Build & Audit (Strict Entry-Level)**: `tools/check_frame_misc_unit_headers.py` passed (`units failing: 0`). Serialized rebuild (`JOBS=4 tools/build_perf.sh`) produced `build-perf-4k60/halo2_native` (SHA256 `eddb6f04af995084cbc72933020c63a29d45b4552979a18ff5f9397458629db6`, log `build-perf-4k60/build-20261214-105247.log`, 1.1M). Verified **0** missing post-`frame_misc` specialization passes across all 164 specialized units. Full transitive `halo2_native` `build.ninja`-graph strict entry-level audit of `build-perf-4k60/native-operands/` confirms all six target units now have **0 remaining unconverted `run_*` bodies**, **+123** newly active Round 30 `frame_misc` sites are bound across 14 linked units (`source_effect_particle_frame` [42], `source_campaign_ai_object_callbacks` [22], `source_campaign_environment` [18], `death_cycle_runtime` [14], `source_lens_query` [12], `source_combat_action` [4], `source_lens_draw` [4], `physics_live_support` [1], `source_ai_frame` [1], `source_campaign_activation` [1], `source_map_world_support` [1], `source_sandbox_special` [1], `source_vehicle_director` [1], `source_vehicle_look` [1]), **115 / 160** linked specialized generated units are strictly 100% native (**111 / 139** pure `*_tu15_*` linked units strictly 100% native), and **2,961 / 8,723** `run_*` bodies are strictly native (`5,762` remaining across 45 units).
- **Live Parity Verification (`--workers 1`, all 99 Round 30 + restored reference toggles & 96 verify toggles enabled, receipts under `build/test-results/round-20261214-round30-live/`, 116K)**:
  - **Armory 3-role (300 frames)**: `default`, `reference`, and `verify` all `exit=0`, `0 validation-msgs`, bit-identical (`fa37799eff3ece2e` / `trace=591fd4841baa`), live-verifying **7,494** calls (`112,097` ordered accesses, `56,146` stores across 24 active owners) with zero differences.
  - **8-map deterministic MP reference vs verify (`--workers 1`)**: `8 identical, 0 different` (`exit 0/0`, `differs=0` across `burial_mounds:4`, `coagulation:1/4`, `containment:4`, `headlong:4`, `turf:1`, `waterworks:4`, `zanzibar:1`), live-verifying **88,361** calls (`291,624` ordered accesses, `9,144` stores across 9 active owners) with zero differences.
  - **Cairo Station SP reference vs verify (`sp:01b_spacestation:450`)**: `1 identical, 0 different` (`exit 0/0`, `differs=0`, `0a2f71f943b98098`), live-verifying **11,306** calls (`34,320` ordered accesses, `234` stores across 8 active owners) with zero differences.

### Round 31 — 64 Newly Bound Owners + 1 Extended Shared Owner (+4 Entire Units Strictly 100% Native -> 119/160 Linked Units, 115/139 Pure TU1.5 Units & 1,201 BOUND Owners)

- **All 64 Remaining Unconverted Owners + 1 Shared-Copy Extension (`37CDE8`) Across 4 Complete Linked Pure-TU1.5 `WorldState` Units Validated & Bound (`BOUND: 1,137 -> 1,201`, `OWNERS: 1,139 -> 1,203`, `VAL_OWNERS: 1,138 -> 1,202`, 8,000 cases/owner across 65 validated owners = 520,043 release comparisons, 19,786,419 ordered stores, 1,101,701 genuine children + Census + Verify + ASan/UBSan + 252/252 branches [0 unreachable] + 195/195 Mutants + cross-unit variants across `source_scene_device_constructor`, `source_ai_frame`, `physics_live_support`, `source_vehicle_director`, `source_map_world_support`, and `death_cycle_runtime`; receipts in `build/test-results/round-20261214-round31/*.json`, 272K)**:
  - **`src/physics/source_constraint_instance_tu15_generated.cpp` (9/9 -> strictly 100% native; 3 newly converted + cross-unit copy `2FBBA0` in `source_scene_device_constructor`)**: `2FBBA0`, `2FBEC0`, `308CA0`.
  - **`src/campaign/source_campaign_dof_recipe_tu15_generated.cpp` (12/12 -> strictly 100% native; 3 newly converted + 1 extended shared owner `37CDE8` + cross-unit copies in `source_ai_frame`, `physics_live_support`, `source_scene_device_constructor`, `source_vehicle_director`)**: `21A60`, `33216D`, `37CE0C` (plus extended `37CDE8`).
  - **`src/pstencil/native_light_portal_tu15_generated.cpp` (32/32 -> strictly 100% native; 26 newly converted)**: `30D80`, `31650`, `121FB0`, `122640`, `135290`, `135410`, `1677B0`, `1756A0`, `175A10`, `175AD0`, `175D40`, `175F00`, `175F90`, `1761B0`, `1761E0`, `1763B0`, `176720`, `1767A0`, `176990`, `1769F0`, `242E70`, `242FA0`, `243040`, `243140`, `2435A0`, `243720`.
  - **`src/physics/collision/source_collision_query_tu15_generated.cpp` (34/34 -> strictly 100% native; 32 newly converted + 4 cross-unit shared copies in `source_map_world_support` [`2F7480`, `2F6CA0`] and `death_cycle_runtime` [`2F6CA0`, `2F4DE0`])**: `1CE2C0`, `2EBBE0`, `2EBC70`, `2EE660`, `2F1590`, `2F1930`, `2F3190`, `2F3260`, `2F3DE0`, `2F4580`, `2F4690`, `2F4880`, `2F4DE0`, `2F6CA0`, `2F70D0`, `2F7480`, `2F9D70`, `2FC150`, `2FC3E0`, `2FC5D0`, `2FC690`, `303930`, `3039B0`, `303A30`, `303DA0`, `303E20`, `303EA0`, `303F80`, `3040D0`, `304AC0`, `304C90`, `325D80`.
- **Ground-Truth Build & Audit (Strict Entry-Level)**: `tools/check_frame_misc_unit_headers.py` passed (`units failing: 0`). Serialized rebuild (`JOBS=4 tools/build_perf.sh`) produced `build-perf-4k60/halo2_native` (SHA256 `6d53794dae1359460117b5af57e1216ad92101c04d8fd67fd0bdfb17bb585e7e`, 408M, log `build-perf-4k60/build-20261214-160830.log`, 2.7M). Full transitive `halo2_native` `build.ninja`-graph strict entry-level audit of `build-perf-4k60/native-operands/` confirms all four target units now have **0 remaining unconverted `run_*` bodies**, **76** active Round 31 `frame_misc` sites are bound across 10 linked units (`source_collision_query` [32], `native_light_portal` [26], `source_campaign_dof_recipe` [4], `source_ai_frame` [3], `source_constraint_instance` [3], `death_cycle_runtime` [2], `source_map_world_support` [2], `source_scene_device_constructor` [2], `physics_live_support` [1], `source_vehicle_director` [1]; +74 newly active beyond existing `37CDE8`), **119 / 160** linked specialized generated units are strictly 100% native (**115 / 139** pure `*_tu15_*` linked units strictly 100% native), and **3,035 / 8,723** `run_*` bodies are strictly native (`5,688` remaining across 41 units).
- **Live Parity Verification (`--workers 1`, all 65 Round 31 reference & verify toggles enabled, receipts under `build/test-results/round-20261214-round31-live/`, 100K)**:
  - **Armory 3-role (300 frames)**: `default`, `reference`, and `verify` all `exit=0`, `0 validation-msgs`, bit-identical (`fa37799eff3ece2e` / `trace=591fd4841baa`), live-verifying **114** calls (`5,109` ordered accesses, `1,812` stores across 2 active owners) with zero differences.
  - **8-map deterministic MP reference vs verify (`--workers 1`)**: `8 identical, 0 different` (`exit 0/0`, `differs=0` across `burial_mounds:4`, `coagulation:1/4`, `containment:4`, `headlong:4`, `turf:1`, `waterworks:4`, `zanzibar:1`), live-verifying **4,966** calls (`117,724` ordered accesses, `50,932` stores across 9 active owners including `broadphase castAabb`, `BV-tree getPenetrations`, `filter dynamic object contact`, `temp array alloc/free`, `transform agent closest points`, `transform swap and negate normals`, `wrap flag collector 2F6FC0`, and `CRT x87 pow core`) with zero differences.
  - **Cairo Station SP reference vs verify (`sp:01b_spacestation:450`)**: `1 identical, 0 different` (`exit 0/0`, `differs=0`, `0a2f71f943b98098`), live-verifying **108** calls (`3,943` ordered accesses, `1,654` stores across 7 active owners including `Havok box-sphere processCollision`, `box-sphere penetrating`, `BV-tree getPenetrations`, `transform agent closest points`, `transform swap and negate normals`, and `wrap flag collector 2F6FC0/2FC3E0`) with zero differences.

### Round 32 — 50 Newly Bound Owners (+2 Entire Units Strictly 100% Native -> 121/160 Linked Units, 117/139 Pure TU1.5 Units & 1,251 BOUND Owners)

- **All 50 Remaining Unconverted Owners Across 2 Complete Linked Pure-TU1.5 `WorldState` Units Validated & Bound (`BOUND: 1,201 -> 1,251`, `OWNERS: 1,203 -> 1,253`, `VAL_OWNERS: 1,202 -> 1,252`, 8,000 cases/owner across 50 validated owners = 400,050 release comparisons, 79,395,743 ordered stores, 1,234,697 genuine children + Census + Verify + ASan/UBSan + 205/205 branches [0 unreachable] + 150/150 Mutants + 5 cross-unit variants in `source_scene_device_constructor`; receipts in `build/test-results/round-20261214-round32/*.json`, 204K)**:
  - **`src/audio/source_object_loop_audio_tu15_generated.cpp` (24/24 -> strictly 100% native; 22 newly converted + 5 cross-unit shared copies in `source_scene_device_constructor` [`129170`, `18D960`, `18DC70`, `18E970`, `190A80`])**: `129170`, `129DD0`, `18B580`, `18D390`, `18D3D0`, `18D5A0`, `18D960`, `18DC70`, `18E970`, `18ED80`, `18EE50`, `18F900`, `18F9B0`, `18FFB0`, `190460`, `1904D0`, `190A80`, `220640`, `220C60`, `223DA0`, `226370`, `22C560`.
  - **`src/campaign/source_campaign_camera_tu15_generated.cpp` (30/30 -> strictly 100% native; 28 newly converted)**: `3F440`, `11E720`, `144FF0`, `157010`, `157220`, `158560`, `16EDD0`, `16F110`, `16F150`, `16F550`, `16F5A0`, `16F6A0`, `16FD40`, `16FE00`, `171A50`, `1720E0`, `1723D0`, `172CF0`, `172D70`, `173050`, `173250`, `173490`, `173A10`, `173A60`, `173BD0`, `173E30`, `174690`, `174B60`.
- **Ground-Truth Build & Audit (Strict Entry-Level)**: `tools/check_frame_misc_unit_headers.py` passed (`units failing: 0`). Serialized rebuild (`JOBS=4 tools/build_perf.sh`) produced `build-perf-4k60/halo2_native` (SHA256 `1b79411cec4b6ffca261467c4e00a3eeeb7f9a235ec655bb347d0196df9108f6`, 411M, log `build-perf-4k60/build-20261214-211426.log`, 1.3M). Full transitive `halo2_native` `build.ninja`-graph strict entry-level audit of `build-perf-4k60/native-operands/` confirms both target units now have **0 remaining unconverted `run_*` bodies**, **55** newly active Round 32 `frame_misc` sites are bound across 3 linked units (`source_campaign_camera` [28], `source_object_loop_audio` [22], `source_scene_device_constructor` [5]), **121 / 160** linked specialized generated units are strictly 100% native (**117 / 139** pure `*_tu15_*` linked units strictly 100% native), and **3,102 / 8,723** `run_*` bodies are strictly native (`5,621` remaining across 39 units, `4,767` unique addresses).
- **Live Parity Verification (`--workers 1`, all 50 Round 32 reference & verify toggles enabled, receipts under `build/test-results/round-20261214-round32-live/`, 92K)**:
  - **Armory 3-role (300 frames)**: `default`, `reference`, and `verify` all `exit=0`, `0 validation-msgs`, bit-identical (`fa37799eff3ece2e` / `trace=591fd4841baa`).
  - **8-map deterministic MP reference vs verify (`--workers 1`)**: `8 identical, 0 different` (`exit 0/0`, `differs=0` across `burial_mounds:4`, `coagulation:1/4`, `containment:4`, `headlong:4`, `turf:1`, `waterworks:4`, `zanzibar:1`).
  - **Cairo Station SP reference vs verify (`sp:01b_spacestation:450`)**: `1 identical, 0 different` (`exit 0/0`, `differs=0`, `0a2f71f943b98098`), live-verifying **4,500** calls (`188,578` ordered accesses, `80,346` stores across 8 active campaign camera owners: `scale relative camera basis`, `compute camera orientation delta`, `diff camera pose state`, `tick camera controller`, `step camera mode frame`, `update player cameras`, `evaluate scripted camera mode`, and `resolve scripted camera cluster`) with zero differences.

Ports validated in round 71:
- `118120` cluster pairs (scene device constructor unit; the
  `empty_range` branch is unreachable: a positive int16 count added to the
  int16 first reference always ends past it).
- `1718C0` sound readiness (live support unit; 21F260).
- `4B150` record sort (shadow frame unit; a bubble sort whose pass counter
  lives in the first's slot; REP MOVSD both directions).
- `C3820` light record (map world support and light portal units; C3A20 and
  C3AB0, steps per pin).
- `15B740` round end (multiplayer engines unit; 15B4D0, 15B620, 161530
  through dispatch).
- `1617A0` player exclusion (live support unit; 1A8E50, 1601B0, 160360).
- `1A6830` teleporter update (teleporter unit; 1A8F10 through dispatch,
  1A6930, 1A6A40).
Also parked: `145560` (8-byte half-register SSE loads and stores),
`1262B0`, `126190`, `3EB10` and `16E860` (native-headed), `160A60` (tail
jump through a table). Parked: `2E5810` (16-byte MOVAPS accesses the trace events
cannot carry yet),
`17F8A0` (an 8-byte FLD the trace events cannot carry yet, and two copy
groups that differ in C1). B9460 needs binder support for `required(...)` children before
it can be ported in this framework.

Binding notes: the binder digests the `src/` generated text; every adapter
header must compile on its own (it is included at the top of the unit); a
failed `tools/build_perf.sh` leaves the old binary in place, so check its
first line and the binary's time before a live check.

Live checks (Armory three roles; MP reference vs native-verify on Zanzibar 1/4p,
Coagulation, Headlong, Waterworks, Turf, Burial Mounds, Midship 4p): identical for
every owner through 333F0 that has been bound; verify compared hundreds of
thousands of live calls per owner with no mismatch. Lockout 4p and Ascension 4p
are not deterministic run to run (the reference role differs from itself), so
they are not part of the sweep. Zanzibar 4p census after the four targeting
owners: 268k to 196k translated instructions per frame.

Census caution: routines whose translated body begins with an older native
kernel (30BD0 normalize, 125280, 17C140, ...) refuse under the census's
instruction callbacks and are counted although normal runs are native; rank
with those excluded.

Armory, 300 frames: default, reference and verify roles all give frame
`acd375e77ffb11c9` / trace `df61945af603`. The tree has moved since 11-19, so
the hashes differ from the 11-19 baseline, but the three roles agree. The
targeting search does not run in that room. Next: `1AE2B0` (16.5k/frame in
Zanzibar 4p: the candidate chain walk with the same cone test and children
1AE500/1AE7F0, self-recursive), then `1AE090` (11.0k; x87 FSIN/FCOS cone
setup, calls 14D200, BD460, 16EA60, 1AE2B0).

## November 20 particle motion and hierarchy update

The x86-64 Release performance binary `630d7fe83b6f432f900cfa815cb1f07038c941435e26787df8121784850d6074` runs the TU1.5 `2C2AD0` particle motion owner and binds the existing `BBD10` hierarchy kernel in live support. The particle kernel preserves the authored jump table, gravity and drag calculations, particle traversal, and the original child calls. The component comparison exercised 199 original instruction sites across 8,000 cases per mode, including 1,143 injected interruptions. All nine compiled mutations were detected.

| Workload | Owner | Translated callbacks with reference switches | Translated callbacks with native defaults |
|---|---|---:|---:|
| Coagulation, four players, 600 ticks | `2C2AD0` | 11,524,444 | 0 |
| Coagulation, four players, 600 ticks | `BBD10` | 1,144,899 | 0 |
| Armory, 300 frames | `2C2AD0` | 23,861 | 0 |
| Armory, 300 frames | `BBD10` | 129,029 | 0 |

The reference runs used the same binary with `HALO2_REFERENCE_EFFECT_OWNERS=2c2ad0` and `HALO2_REFERENCE_OBJECT_HIERARCHY_ROOT=1`. The latter restores the translated walk in every bound unit. Both workloads matched their reference frames, and Armory matched its reference trace. Coagulation verification replayed 16,093 particle motion calls. The largest remaining translated routine there was `1770C0` (17,919 callbacks per tick), followed among the unconverted routines by `1772C0` (10,776 per tick). The largest in Armory was `30E930` (4,750 per frame). Component and live results are in `build/test-results/particle-motion-20261120/`.

Nine scripted 600-tick multiplayer cases across eight maps matched their translated reference captures byte for byte. Four-player Lockout reached tick 600 on all four runs. Its two translated-reference frames differed from each other, as did its two native-verification frames. Both native runs matched their per-call reference replay. Lockout frame parity remains open. The first comparison and repeat evidence are in `live/summary.json` and `repeats/summary.json` under the same results directory.

---

## 1. Current Baseline & Summary of Completed Work (as of 2026-11-19)

- **Shared Performance Binary**: `build-perf-4k60/halo2_native` (`5b7ab5790a0de084b8ad8d36d451bf691237d1dc5e93c605132379eecccbaff2`)
- **Armory Reference Frame / Trace Hashes**: `5627a51badf47762` / `8a9b58b38bef` (300 frames, Original mode, `1280x720`)
- **Translated Instruction Census Progression (Armory 01a, `HALO2_CENSUS_NATIVE_BRIDGES=1`)**:
  - **2026-11-18 Reference Baseline**: `343,892.0` translated instructions/frame
  - **2026-11-19 Reference (15 recent switches set to `=1`)**: `205,891.0` translated instructions/frame (`61,767,151` total)
  - **2026-11-19 Native Default**: **`123,204.3` translated instructions/frame** (`36,961,290` total — **-64.2% vs 343.9k**, **-40.2% vs 205.9k**)
  - Raw census comparison: `build/test-results/shadow-frame-20261119/census/compare.txt`

### Recently Completed, Proven & Bound Owners (2026-11-18 to 2026-11-19)

| Entry | Group | Name / Role | Systems & Adapter Headers | Reference Switch | Proof Report | Census Delta (Armory) |
|---|---|---|---|---|---|---|
| `1362A0` | S | Render-object submission | `src/rendering/native_tu15_object_submit_systems.hpp` + `native_tu15_object_submit.hpp` | `HALO2_REFERENCE_OBJECT_SUBMIT` | `build/test-results/shadow-frame-20261119/object_submit.json` (963 physical cases, 180/180 sites, 16/16 mutants) | `6,706.5` -> **`0.0/frame`** |
| `134D30` | S | Cluster contents collector | `src/rendering/native_tu15_cluster_contents_systems.hpp` + `native_tu15_cluster_contents.hpp` | `HALO2_REFERENCE_CLUSTER_CONTENTS` | `build/test-results/shadow-frame-20261118/cluster-contents-sanitizers.json` | `5,686.5` -> **`0.0/frame`** |
| `4BAE0` | S | Object distance fade & LOD | `src/rendering/native_tu15_object_fade_systems.hpp` + `native_tu15_object_fade.hpp` | `HALO2_REFERENCE_OBJECT_FADE` | `build/test-results/shadow-frame-20261118/object_fade_sanitizers.json` (296 physical cases, 127/127 sites, 15/15 mutants) | `3,652.1` -> **`0.0/frame`** |
| `251A60` / `250450` | E | Particle location & instance update | `src/rendering/effects/native_tu15_particle_update_systems.hpp` + `native_tu15_particle_update.hpp` | `HALO2_REFERENCE_EFFECT_OWNERS` | `build/test-results/effect-owners-20261118/validator.json` (60/60 + 59/59 branches, 153/153 mutants) | `2,758.2` -> **`0.0/frame`** |
| `153BA0` | F | Player action builder (`153BA0`/`BD080`/`1540D0`/`153F20`/`154270`/`1541B0`) | `src/physics/runtime/native_tu15_player_action_systems.hpp` + `native_tu15_player_action.hpp` | `HALO2_REFERENCE_PLAYER_ACTION` | `build/test-results/frame-misc-20261118/final-153ba0.json` (8,000 cases, 19/19 branches, 0 surviving mutants) | `2,415.6` -> **`0.0/frame`** |
| `1365C0` | S | Render-model hierarchy & layer splitter (self-recursive) | `src/rendering/native_tu15_model_hierarchy_systems.hpp` + `native_tu15_model_hierarchy.hpp` | `HALO2_REFERENCE_MODEL_HIERARCHY` | `build/test-results/shadow-frame-20261119/model_hierarchy.json` (833 physical cases, 265/265 sites, 16/16 mutants) | `2,376.6` -> **`0.0/frame`** |
| `E8D80` | H | Vehicle update (`physics_vehicle_update_generated.cpp`) | `src/physics/runtime/native_tu15_world_leaves_systems.hpp` + `native_tu15_world_leaves.hpp` | `HALO2_REFERENCE_PHYSICS_WORLD_LEAVES` | `build/test-results/world-leaves-20261118/validator.json` | `2,204.2` -> **`0.0/frame`** |
| `136D50` | S | PRT lighting partition | `src/rendering/native_tu15_prt_partition_systems.hpp` + `native_tu15_prt_partition.hpp` | `HALO2_REFERENCE_PRT_PARTITION` | `build/test-results/shadow-frame-20261118/prt_partition_sanitizers.json` (220 physical cases, 65/65 sites, 13/13 mutants) | `1,845.0` -> **`0.0/frame`** |
| `C3AB0` | S/E | Light volume shape builder | `src/rendering/native_tu15_light_shape_systems.hpp` + `native_tu15_light_shape.hpp` | `HALO2_REFERENCE_LIGHT_SHAPE` | `build/test-results/shadow-frame-20261119/light_shape.json` (829 physical cases, 194/194 sites, 13/13 mutants) | `1,683.4` -> **`1.7/frame`** |
| `1D7260` | H | Havok broadphase / world leaf | `src/physics/runtime/native_tu15_world_leaves_systems.hpp` + `native_tu15_world_leaves.hpp` | `HALO2_REFERENCE_PHYSICS_WORLD_LEAVES` | `build/test-results/world-leaves-20261118/validator.json` | `1,494.3` -> **`0.0/frame`** |
| `135E00` | S | Object draw flags | `src/rendering/native_tu15_object_draw_flags_systems.hpp` + `native_tu15_object_draw_flags.hpp` | `HALO2_REFERENCE_OBJECT_DRAW_FLAGS` | `build/test-results/shadow-frame-20261119/object_draw_flags.json` (147 physical cases, 47/47 sites, 14/14 mutants) | `1,011.5` -> **`0.0/frame`** |
| `1373F0` | S | Render-view queue reset | `src/rendering/native_tu15_view_reset_systems.hpp` + `native_tu15_view_reset.hpp` | `HALO2_REFERENCE_VIEW_RESET` | `build/test-results/shadow-frame-20261119/view_reset.json` (156 physical cases, 35/35 sites, 10/10 mutants) | `707.5` -> **`0.0/frame`** |
| `136230` | S | Render-object submission loop | `src/rendering/native_tu15_object_pass_systems.hpp` + `native_tu15_object_pass.hpp` | `HALO2_REFERENCE_OBJECT_PASS` | `build/test-results/shadow-frame-20261119/object_pass.json` (338 physical cases, 42/42 sites, 12/12 mutants) | `605.7` -> **`0.0/frame`** |
| `131610` | F | Campaign environment fog mixers (`131610`/`137AC0`) | `src/physics/runtime/native_tu15_fog_mixers_systems.hpp` + `native_tu15_fog_mixers.hpp` | `HALO2_REFERENCE_FOG_MIXERS` | `build/test-results/frame-misc-20261118/final-131610.json` (8,000 cases, 26/26 branches, 30/30 mutants) | `561.0` -> **`0.0/frame`** |
| `BBD10` | S/L | Object hierarchy root walk (bound in `source_shadow_frame` & `source_ai_frame`) | `src/rendering/native_tu15_object_hierarchy_root_systems.hpp` + `native_tu15_object_hierarchy_root.hpp` | `HALO2_REFERENCE_OBJECT_HIERARCHY_ROOT` | `build/test-results/shadow-frame-20261119/object_hierarchy_root.json` (138 physical cases, 19/19 sites, 11/11 mutants) | `430.1` -> **`259.1/frame`** (`0.0` in shadow/AI) |
| `135690` | S | Render-view visibility setup | `src/rendering/native_tu15_view_setup_systems.hpp` + `native_tu15_view_setup.hpp` | `HALO2_REFERENCE_VIEW_SETUP` | `build/test-results/shadow-frame-20261119/view_setup.json` (902 physical cases, 120/120 sites, 12/12 mutants) | `396.0` -> **`0.0/frame`** |
| `2E4760` | H | Rotation into world (`2E0C70` canonical) | `src/physics/runtime/native_tu15_world_leaves_systems.hpp` + `native_tu15_world_leaves.hpp` | `HALO2_REFERENCE_PHYSICS_WORLD_LEAVES` | `build/test-results/world-leaves-20261118/validator.json` | `215.7` -> **`0.0/frame`** |

---

## 2. Mandatory Guardrails for Every Agent

### A. 64 GB RAM Memory Cap (Strict User Requirement)
The host has **64 GB of RAM** and will OOM-crash if multiple heavy C++ builds, sanitizer harnesses, or live game instances run in parallel.
1. **Run at most ONE heavy build, validator, or live check at a time.** Never launch concurrent `g++`/`cmake` compilations or parallel `halo2_native` instances.
2. **Cap parallel jobs**:
   - Shared perf binary build: `JOBS=4 tools/build_perf.sh`
   - Launcher engine build: `python3 tools/build_launcher_engine.py --jobs 2` (or `./Halo2-Launcher --build-engine`)
   - Validator mutation screens: `--jobs 2`
   - Live multiplayer sweep: `--workers 1` (`tools/perf_4k60/live_check.py sweep ... --workers 1`)
3. **Enforce `RLIMIT_AS` (1 GiB)** and ordered-store vector caps in every test/mutant harness so a bad pointer or infinite loop in a mutant cannot exhaust host RAM.

### B. Test Storage Lifecycle (`AGENTS.md` / `docs/TEST_STORAGE.md`)
- Use `tools/run_tests.py` for CMake validation targets.
- Use `tools/run_test.py` (with `--scratch-root .local/test-scratch` for live game runs) for one-off compiler, probe, oracle, or live-check scripts, writing temporary outputs under `$HALO2_TEST_SCRATCH`.
- Verify all temporary `/tmp/halo2-test-*` and `.local/test-scratch/halo2-test-*` directories are removed before finishing your turn.

### C. Whole-File SHA256 Pins (`tools/export_native_tu15_physics_callable_data.py`)
**CRITICAL**: `tools/export_native_tu15_physics_callable_data.py` pins the whole-file SHA256 of these **7 canonical `.cpp` files**:
1. `src/physics/runtime/physics_live_support_tu15_generated.cpp`
2. `src/physics/runtime/physics_world_runtime_generated.cpp`
3. `src/physics/runtime/physics_contact_runtime_generated.cpp`
4. `src/physics/vehicle/physics_vehicle_motion_math_generated.cpp`
5. `src/world/source_map_world_support_tu15_generated.cpp`
6. `src/campaign/death_cycle_runtime_tu15_generated.cpp`
7. `src/combat/source_combat_action_tu15_generated.cpp`

- **NEVER modify those 7 `.cpp` files directly in `src/`!** Doing so breaks `native_tu15_physics_callable_data_export` in CTest.
- Instead, bind native replacements into those 7 units **at build time** in their specialized copies via `spatial_owner_bindings` in `tools/specialize_native_operands.py` (using `tools/native_live_support_leaves_replacements.py`, `tools/native_world_leaves_replacements.py`, `tools/native_frame_misc_replacements.py`, or `tools/native_effect_owner_replacements.py`).
- Other generated units (such as `source_shadow_frame_tu15_generated.cpp`, `source_ai_frame_tu15_generated.cpp`, `native_light_shape_tu15_generated.cpp`, `source_effect_particle_draw_tu15_generated.cpp`) are **not** whole-file pinned by `export_native_tu15_physics_callable_data.py`; their prefixes are installed directly in `src/` and registered in `tools/native_source_prefixes.py` (verified by `native_source_membership_tests`).

### D. Code Standard & Proof Requirements
1. **Systems Logic (`*_systems.hpp`)**: Named structs (`static_assert(offsetof(...))`), named bitflags/constants, clean control flow, and an `enum class Access` naming every memory access role. No raw hex offsets, register arrays (`gp[]`), or processor flags in the systems header.
2. **Thin Boundary Adapter (`*.hpp`)**: Maps `Access` roles to exact TU1.5 instruction PCs, register updates, stack pushes/pops, EFLAGS, and x87/SSE state. Includes `HALO2_REFERENCE_*` switch and `HALO2_CENSUS_NATIVE_BRIDGES=1` uncursored admission (`native_census_detail::uncursored`).
3. **Proof**:
   - Physical i386 single-stepped oracle (or 8,000-case randomized oracle + boundary/NaN/denormal corpus) covering 100% of reachable owned instructions/branches.
   - Out-of-tree semantic mutation screen (`0` surviving mutants) + guard mutants (`uncertified-required-owner`, `census-without-switch`).
   - ASan + UBSan clean.
   - Live Armory parity (`5627a51badf47762` / `8a9b58b38bef`), live verify (`HALO2_VERIFY_*=1`), Armory census drop, and 8-map MP verify sweep.

---

## 3. Prioritized Checklist of Remaining Translated Routines by Group

Per-frame instruction counts below come directly from the 2026-11-19 Armory census (`build/test-results/shadow-frame-20261119/census/compare.txt`, `123,204/frame` total).

### Group H — Havok Physics World & Vehicle/Arena Runtime

> **Binding mechanism**: `physics_world_runtime_generated.cpp` is whole-file SHA256 pinned; bind via `tools/native_world_leaves_replacements.py` (or a sibling specializer binder in `tools/specialize_native_operands.py`). Note that `physics_world_runtime_generated.cpp` uses canonical (disc) function names (`run_<disc>`) and `ObservedWorldState` with `selected(0x..., s.image)`.

- [x] **`30E930` production binding** — `physics_world_runtime_generated.cpp`
  - The current specializer installs the native simplex owner at canonical `30AE40` for TU1.5 `30E930`. The earlier Armory callback census measured 4,750 observations per frame. Current normal-cursor activation frequency needs a fresh measurement.
- [ ] **`125280`** (`3,489/frame`) — `physics_game_arena_runtime_generated.cpp`
  - **Notes**: Load-time / initial-tick arena table initializer (~1M instructions amortized over 300 frames). Pure integer/table loop.
- [ ] **`1D9EC0`** (`1,645/frame`) — `physics_phantom_world_tu15_generated.cpp`
  - **Notes**: Havok phantom AABB / broadphase overlap update.
- [ ] **`2E2E30`** (`1,319/frame`) — `physics_world_runtime_generated.cpp`, `source_scene_device_constructor_tu15_generated.cpp`
  - **Notes**: Multi-unit Havok transform/constraint helper; bind across both owning units.
- [x] **`1F6610` production binding** — `physics_world_runtime_generated.cpp`
  - The World route selects canonical owner `1F1D20`, whose native polygon support bridge covers the complete body. The earlier Zanzibar census forced full callbacks without the normal instruction cursor. Its 2,561,415 observations measure that diagnostic path. Current normal-cursor activation frequency needs a fresh measurement.
- [ ] **`1F7000`** (`780/frame`) — `physics_world_runtime_generated.cpp`
  - **Notes**: Pairs with already-native `1F76A0` / `1F7C10` / `1F6D10` in `native_tu15_world_leaves_systems.hpp`.
- [ ] **`315C90`** (`722/frame`) — `physics_phantom_force_tu15_generated.cpp`, `physics_world_runtime_generated.cpp`, `source_scene_device_constructor_tu15_generated.cpp`
  - **Notes**: Phantom force / impulse accumulator; shared across 3 units.
- [ ] **`3077F0`** (`720/frame`) — `physics_world_runtime_generated.cpp`
- [ ] **`30CD00`** (`711/frame`) — `physics_world_runtime_generated.cpp`
  - **Notes**: Adjacent to already-native `30CF40` (`10,203 calls` in Armory verify).
- [ ] **`2E5DB0`** (`706/frame`) — `physics_world_runtime_generated.cpp`
- [ ] **`233250`** (`634/frame`) — `physics_world_runtime_generated.cpp`
- [ ] **`2E44D0`** (`520/frame`) — `physics_vehicle_environment_state_tu15_generated.cpp`, `physics_world_runtime_generated.cpp`, `source_collision_...`
  - **Notes**: Note comment in `tools/native_world_leaves_replacements.py` line 25 mentioning `2E44D0`/`2E46E0` explicit-destination packed SSE (`ordered_mul_ps`, `ordered_add_ps`, `ordered_sub_ps`).
- [x] **`B9770` production binding** — `physics_vehicle_update_generated.cpp`
  - All 47 sites bind for the selected TU1.5 route, including the optional call to `B7E50`. The Zanzibar pair measured 298,352 translated statements in rollback and zero in native mode across 7,168 returns per mode.
- [ ] **`1D64C0`** (`447/frame`) — `physics_vehicle_motion_generated.cpp`, `physics_world_runtime_generated.cpp`
- [ ] **`1D8B20`** (`427/frame`) — `physics_world_runtime_generated.cpp`
- [x] **`2E4F30` production binding** — `physics_world_runtime_generated.cpp`
  - All 23 sites bind for the selected TU1.5 route. The Zanzibar pair measured 259,434 translated statements in rollback and zero in native mode across 19,920 returns per mode.
- [ ] **`2E3250`** (`407/frame`) — `physics_world_runtime_generated.cpp`, `source_scene_device_constructor_tu15_generated.cpp`

---

### Group F — Frame & Gameplay Misc

> **Binding mechanism**: Specializer binding via `tools/native_frame_misc_replacements.py` (invoked by `tools/specialize_native_operands.py`). `1306B0`, `D7230`, `1EEE80`, `41970`, `133A70`, `153BA0`, and `131610` are already bound there!

- [ ] **`131AC0` (+ `133B40` + `1342B0`)** (`1,962/frame`) — `source_campaign_environment_tu15_generated.cpp`
  - **Notes**: #3 largest remaining routine overall. Pure integer/SSE (`0` x87 instructions). Calls `133B40`, `1342B0`, `32A5C0`, `30BD0`, `1211C0`.
- [x] **Selected TU1.5 `D8330`** — `source_damage_delivery_runtime_generated.cpp`
  - All 545 selected addresses are covered, with zero translated statements across 21,233 measured calls.
- [x] **`1EFD60`** (`1,314/frame`) — `source_multiplayer_engines_tu15_generated.cpp`
  - **Notes**: Direct child of already-native `1EEE80` (`native_tu15_engine_player_update.hpp`). Bound in `BOUND`.
- [x] **`14D410`** (`664/frame`) — `physics_live_support_tu15_generated.cpp`, `source_combat_action_tu15_generated.cpp`, `source_model_render_tu15_generated.cpp`
  - **Notes**: Multi-unit leaf/helper across `live_support`, `combat_action`, and `model_render`. Bound in `BOUND`.
- [x] **`2B9F0`** (`640/frame`) — `source_texture_camera_producer_tu15_generated.cpp`
  - **Notes**: Texture camera producer frame update. Bound in `BOUND` via `native_tu15_texture_camera_submit` (2026-11-29; 6/6 branches, 14/14 mutants).
- [x] **`1F0670`** — all 586 original sites have native dispatch. Three paired workloads counted zero translated executions, and active-alias tests covered the unsampled slots.
  - **Notes**: Second direct child of already-native `1EEE80` (`native_tu15_engine_player_update.hpp`).

---

### Group L — Live Support Remainder (`physics_live_support_tu15_generated.cpp` & Multi-Copy Leaves)

> The project pins the SHA256 of the complete live-support source. The operand specializer binds native owners in its build-local copy. The shared leaves use `tools/native_live_support_leaves_replacements.py`, and `BBD10` uses `tools/native_object_hierarchy_root_replacements.py`.

- [x] **Bind `BBD10` in `physics_live_support_tu15_generated.cpp`.** The build-time operand specializer installs the existing hierarchy-root bridge after checking the complete literal and prepared bodies. The native census counted zero callbacks for the walk in Armory and four-player Coagulation on November 20.
- [ ] **`1D6FB0`** (`1,601/frame`) — `physics_live_support_tu15_generated.cpp`
  - **Notes**: Largest remaining routine in `physics_live_support`.
- [ ] **`2F8B60`** (`842/frame`) — `physics_live_support_tu15_generated.cpp`
- [ ] **`BCDF0`** (`790/frame`) — `physics_vehicle_environment_state_tu15_generated.cpp`, `source_ai_frame_tu15_generated.cpp`, `source_damage_delivery_runtime_generated.cpp`
  - **Notes**: Multi-unit object/hierarchy leaf.
- [ ] **`2E5320`** (`789/frame`) — `physics_live_support_tu15_generated.cpp`
- [x] **`E4A40`** — zero translated owner executions over 4,250 calls across five paired workloads after the final native stages.
- [ ] **`17E250`** — both observer-retirement copies are native. Four multiplayer replay pairs eliminated 1,142,814 translated statements across 688 calls. The Armory control lacked its accounting file and needs a separate comparison. [Multiplayer proof](../../build/test-results/native-effect-observer-retire-17e250/paired-multiplayer-proof.json)
- [x] **`303800` Live Support binding** — the current generated owner and its prepared production alias admit the existing native contact predicate. The older 635/frame figure predates this verification.
- [x] **`DEAE0`** — all 664 original parent sites have native bindings. The five-workload replay recorded zero translated parent executions on its sampled paths. [Complete site audit](../../build/test-results/native-deae0-whole-engine/current-static-census.json)
- [ ] **`1F8B30`** (`622/frame`) — `physics_live_support_tu15_generated.cpp`
- [x] **`C85A0`** — zero translated owner executions across five paired workloads after the final pose axis stages.
- [x] **`113D30`** — zero translated owner executions in all five paired workloads.
- [x] **`30A020`** (`569/frame`) — `physics_live_support_tu15_generated.cpp` (bound via `native_tu15_mopp_oriented_aabb_query`, 2026-11-29; 4,765 MP + 1,691 Armory + 561 Cairo verified calls)
- [x] **`314A30`** — zero translated owner executions in all five paired workloads.
- [x] **`10E1F0`** (`536/frame`) — `physics_live_support_tu15_generated.cpp` (bound in `BOUND` via `native_tu15_object_type_callbacks`)
- [x] **`1EDE60`** (`524/frame`) — `physics_live_support_tu15_generated.cpp` (bound via `native_tu15_character_physics_input`, 2026-11-28; 13,800 MP + 890 Armory verified calls)
- [x] **`DF880`** (`507/frame`) — `physics_live_support_tu15_generated.cpp` (bound via `native_tu15_unit_activity_update`, 2026-11-29; 13,800 MP + 890 Armory + 5,229 Cairo verified calls)
- [x] **`D05A0`** (`475/frame`) — `physics_live_support_tu15_generated.cpp` (bound via `native_tu15_unit_acceleration_update`, 2026-11-28; live MP verified)
- [x] **`E9530`** (`457/frame`) — `physics_live_support_tu15_generated.cpp` (bound in `BOUND` via `native_tu15_object_flag_bit`)
- [x] **TU1.5 `B9460`** — `physics_live_support_tu15_generated.cpp`
  - Native object relocation completed 15,785 measured calls with zero translated statements.
- [x] **`113190`** (`388/frame`) — `physics_live_support_tu15_generated.cpp`, `source_ai_frame_tu15_generated.cpp` (bound in `BOUND`)

---

### Group E — Effects & Lighting

> **Binding mechanism**: `death_cycle_runtime_tu15_generated.cpp` and `source_combat_action_tu15_generated.cpp` are whole-file SHA256 pinned; bind via `tools/native_effect_owner_replacements.py` (or `tools/native_live_support_leaves_replacements.py` for shared leaves). `source_effect_particle_draw_tu15_generated.cpp` and `native_light_constants_tu15_generated.cpp` can use direct source prefixes registered in `tools/native_source_prefixes.py`.

- [ ] **`30BD0` Census-Only Admission** (`1,575/frame` in census; **already native in production**)
  - **Notes**: `src/physics/runtime/native_tu15_normalize_vector_bridge.hpp` is already native in production, and is guarded by 22 mutation tests in `tools/validate_native_tu15_normalize_mutations.py` that pin exact line occurrences. It only falls back in the census when `cursor == nullptr`. If updating `native_tu15_normalize_vector_bridge.hpp` to admit `native_census_detail::uncursored(s, 0x30bd0u, 0x30c84u)`, update `validate_native_tu15_normalize_mutations.py` in lockstep.
- [x] **`17C370`** (`978/frame`) — `death_cycle_runtime_tu15_generated.cpp`, `physics_live_support_tu15_generated.cpp`
  - **Notes**: Already native in production (`BOUND` in `tools/native_frame_misc_replacements.py` + `tools/native_live_support_leaves_replacements.py`).
- [ ] **`49790`** (`755/frame`) — `native_light_constants_tu15_generated.cpp`
  - **Notes**: Light constants table/shader packaging routine (genuinely unconverted, 0 calls).
- [x] **`17C140`** (`743/frame`) — `death_cycle_runtime_tu15_generated.cpp`, `native_weapon_effect_advance_tu15_internal.hpp`, `physics_live_support_tu15_generated.cpp`
  - **Notes**: Already native in production (`tools/native_live_support_leaves_replacements.py` + `tools/native_weapon_effect_state_bridge_tu15.py`).
- [ ] **`178070` Census-Only Admission** (`693/frame` in census; **already native in production**)
  - **Notes**: `src/rendering/effects/native_tu15_effect_reference_element_admission.hpp` is already bound and native in production across 5 units; it refuses in the census only because `admitted(s)` requires `s.instruction_cursor == &s.services.instruction_cursor` when `s.services.instruction` is set and does not check `native_census_detail::uncursored`.
- [ ] **`1772C0`** (`543/frame`) — `source_effect_particle_draw_tu15_generated.cpp`
  - **Notes**: Prefix bound in `tools/native_particle_draw_entry_replacements.py`; residual tail remains translated.
- [ ] **`251C80`** (`530/frame`) — `death_cycle_runtime_tu15_generated.cpp`
  - **Notes**: Staged prefixes bound via `tools/native_particle_location_{entry,prepare,emitters}_replacements.py` & `native_particle_observer_lod_replacements.py`; check remaining retained tail.
- [ ] **`250780`** (`528/frame`) — `death_cycle_runtime_tu15_generated.cpp`
  - **Notes**: Staged segments bound via `tools/native_emitter_{emission,orientation,transform}_replacements.py`; check remaining retained tail.
- [x] **`17C5C0`** (`433/frame`) — `death_cycle_runtime_tu15_generated.cpp`, `physics_live_support_tu15_generated.cpp`
  - **Notes**: Already native in production (`BOUND` in `tools/native_frame_misc_replacements.py` + `tools/native_live_support_leaves_replacements.py`).

---

### Group S — Shadow Frame Remainder (`source_shadow_frame_tu15_generated.cpp`)

> **Status**: 10 routines in `source_shadow_frame_tu15_generated.cpp` (`134D30`, `136D50`, `4BAE0`, `135E00`, `136230`, `1365C0`, `1362A0`, `C3AB0`, `1373F0`, `BBD10`, `135690`) are now proven on physical i386 and bound! Only two larger routines (`166C90`, `C3DC0`) and the small `2CBD0` callers remain:

- [ ] **`166C90`** (`1,268/frame`) — `source_shadow_frame_tu15_generated.cpp`
  - **Notes**: 260 lines, 54 x87 lines; calls `1845C0`, `184690`, `134D30`, `166E60`, `17C840`, `166C00`, `136030`.
- [ ] **`C3DC0`** (`894/frame`) — `source_shadow_frame_tu15_generated.cpp`
  - **Notes**: 487 lines, 84 x87 lines; calls `C3A20`, `144090`, `C1E90`, `C3AB0` (now native), `C1BA0`, `C1FB0`, `167790`.
- [x] **`135EA0`** (`<350/frame`) — `source_shadow_frame_tu15_generated.cpp`
  - **Notes**: Bound in `BOUND` via `native_tu15_shadow_cluster_light_submit` (2026-11-29; 8/8 branches, 14/14 mutants, routes direct children `135E00` and `2CBD0` through the boundary adapter).
- [x] **`136030`** (`<350/frame`) — `source_shadow_frame_tu15_generated.cpp`
  - **Notes**: Bound in `BOUND` via `native_tu15_shadow_instanced_geometry_submit` (2026-11-29; 18/18 branches, 14/14 mutants, routes direct children `135E00`, `32CC0C`, and `2CBD0` through the boundary adapter). `2CBD0` (904 lines) remains tracked separately.

---

### AI & Campaign Runtime (`source_ai_frame_tu15_generated.cpp`, `source_campaign_runtime_tu15_generated.cpp`)

- [x] **`1B0020`** (`1,519/frame`) — `source_ai_frame_tu15_generated.cpp` (whole-owner native via `tools/native_campaign_ai_tick_replacements.py`, `native_campaign_ai_behavior_candidate::bridge`)
- [x] **`1B01E0`** (`1,475/frame`) — `source_ai_frame_tu15_generated.cpp` (whole-owner native via `tools/native_campaign_ai_tick_replacements.py`, `native_campaign_ai_behavior_search::bridge`)
- [x] **`16E510`** (`806/frame`) — `source_campaign_runtime_tu15_generated.cpp` (already bound in `BOUND` via `tools/native_frame_misc_replacements.py`)
- [x] **`2AA6D0`** (`806/frame`) — `source_campaign_runtime_tu15_generated.cpp` (already bound in `BOUND` via `tools/native_frame_misc_replacements.py`)
- [x] **`209F40`** (`487/frame`) — `source_ai_frame_tu15_generated.cpp` (bound in `BOUND` via `native_tu15_ai_prop_tick_update` alongside `20A0B0`, `20A630`, `20A780`, `20A5D0`, `20A6E0`, `20A830`, `20B620`, `20A9E0`, `20ACC0`, 2026-11-29)
- [ ] **`1B08B0`** (`464/frame`) — `source_ai_frame_tu15_generated.cpp` (decision-gathering prefix up to `1B09E0` native via `tools/native_campaign_ai_tick_replacements.py`; continuation tail from `1B09E0` remains translated)

---

### Legibility Refactor Backlog (Already Native, Needs `*_systems.hpp` + Adapter Split)

- [ ] **`BD080`, `1532A0`, `14DD70`** matrix leaves (`src/physics/runtime/native_tu15_matrix_leaves.hpp`)
- [ ] **`135B60` (`native_tu15_object_admission.cpp`) & `136A80` (`native_tu15_model_draw_submission.cpp`)** renderer closures

---

## 4. Known Hardware & Physical-i386 Oracle Pitfalls (Read Before Porting!)

1. **RMW and x87 Store Pre-I/O Timing (`at(pc)` before store)**:
   - For read-modify-write instructions (`or [mem], reg`, `and [mem], imm`, `inc [mem]`), call `at(pc)` **once** before the read, then use `store(..., true)` (`positioned=true`) for the write so the instruction callback `before_(s_, pc)` fires only once and sees the pre-read register/flag state.
   - For `fstp dword ptr [mem]` / `fst dword ptr [mem]`, the hardware instruction callback `at(pc)` fires **before** the x87 store/pop changes `status`/`top`/`c1`. Always call `at(pc)` first, execute the x87 store (`fstp_f32` / `fst_f32`), and then record the memory write with `positioned=true`.
2. **C++ Function-Argument Evaluation Order**:
   - GCC evaluates function arguments right-to-left! Never write `store32(Access::store_foo, addr, load32(Access::load_bar, src))` or `call_child(read_arg(a), read_arg(b))` if both arguments touch `Access` roles or mutate registers/stack. Always bind each `load`/`read_arg` to a local `const auto` variable on its own statement in exact execution order.
3. **`comiss` vs `ucomiss` on QNaN**:
   - `comiss` signals `#IA` (setting `MXCSR.IE`, bit 0) on **both** QNaN and SNaN, whereas `ucomiss` only sets `MXCSR.IE` on SNaN. Pass `quiet=false` to `s_.flags.scalar_compare(a, b, false)` for `comiss` and `quiet=true` for `ucomiss`.
4. **Zero-Count `REP MOVSD` / `REP STOSD`**:
   - When `ECX == 0`, hardware `rep movsd` / `rep stosd` still executes the instruction once at `pc` as a no-op (advancing EIP without reading or writing memory). If the trace records instruction PCs or faults, ensure `ECX` is masked/initialized the same way as the caller (`movzx ebx, bx` vs full 32-bit `ebx`).
5. **Capstone Metadata Quirks (`tools/native_shadow_frame_oracle.py`)**:
   - Capstone reports `operand.access == 0` (`read=False, write=False`) on the memory operand of `fstp`/`fst` and `test [mem], reg` (even though `test [mem], imm` has `CS_AC_READ`). `tools/native_shadow_frame_oracle.py` now normalizes `fst`/`fstp` to `write=True` and any `(not read and not write)` memory operand to `read=True`.

---

## 5. Verification & Launcher Promotion Commands

### 1. Run Single-Owner Physical-i386 Validator
```bash
python3 tools/run_test.py -- .tools/python/bin/python -B tools/validate_native_<owner>_tu15.py \
  --xbe "/home/eric/.local/share/halo2-native/imports/halo2-dlc-927a4b262a57/Halo 2 DLC/content/u5English/default.xbe" \
  --compiler g++ --report build/test-results/shadow-frame-20261119/<owner>.json \
  --prefixes --require-binding --sanitizers --semantic-mutants
```

### 2. Verify Source-Prefix Membership (`tools/native_source_prefixes.py`)
```bash
python3 tools/run_tests.py --target native_source_membership_tests --filter '^native_source_nonplaying_membership$'
```

### 3. Build Shared Perf Binary & Run Live Armory + Census + MP Sweep
```bash
# 1. Build shared perf binary (capped at 4 jobs for 64 GB RAM safety)
JOBS=4 tools/build_perf.sh

# 2. Run Armory parity + live verify
python3 tools/run_test.py --scratch-root .local/test-scratch -- \
  python3 tools/perf_4k60/live_check.py armory build-perf-4k60/halo2_native \
  --out build/test-results/shadow-frame-20261119/armory \
  default \
  reference:HALO2_REFERENCE_<OWNER>=1 \
  verify:HALO2_VERIFY_<OWNER>=1

# 3. Run Armory census
python3 tools/run_test.py --scratch-root .local/test-scratch -- \
  python3 tools/perf_4k60/live_check.py census build-perf-4k60/halo2_native \
  --out build/test-results/shadow-frame-20261119/census \
  --reference HALO2_REFERENCE_<OWNER>=1 --owner <entry_hex>

# 4. Run 8-map Multiplayer verify sweep (--workers 1 for 64 GB RAM safety)
python3 tools/run_test.py --scratch-root .local/test-scratch -- \
  python3 tools/perf_4k60/live_check.py sweep build-perf-4k60/halo2_native \
  --out build/test-results/shadow-frame-20261119/sweep --workers 1 \
  mp:coagulation:1 mp:coagulation:4 mp:headlong:4 mp:zanzibar:1 \
  mp:containment:4 mp:burial_mounds:4 mp:turf:1 mp:waterworks:4
```

### 4. Promote a New Qualified Build to `Halo2-Launcher`
```bash
./Halo2-Launcher --build-engine
./Halo2-Launcher --launcher-info
```
