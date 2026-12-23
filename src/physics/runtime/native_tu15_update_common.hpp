#pragma once

// Shared TU1.5 update services called across source units. Each entry
// admits only its own instruction range and republishes the live return
// state if a child activated instruction observation.
#include "gameplay/native_tu15_x87_helpers.hpp"
#include "physics/runtime/native_tu15_frame_direct_dispatch.hpp"
#include "physics/runtime/native_tu15_move_queries.hpp"
#include "rendering/effects/native_tu15_particle_birth_observer.hpp"

namespace halo2::native_update_common {
namespace tick = native_object_tick_detail;
namespace fp = physics_step_detail;
namespace moves = native_move_queries;
using Word = std::uint32_t;
using enum tick::boundary::Register;
using moves::Fields;
using moves::mul_ss;

struct EntryInfo { Word last; const char *label; };
constexpr EntryInfo entry(Word pc) {
    switch (pc) {
    case 0xb98b0: return {0xb994e, "Publish a unit impulse result"};
    case 0x1343e0: return {0x134500, "Convert RGB to HSV"};
    case 0xe8d50: return {0xe8d76, "Check whether a channel has stopped"};
    case 0x134510: return {0x13460e, "Convert HSV to RGB"};
    case 0x1d4350: return {0x1d43fc, "Update animation channels"};
    case 0x1d6200: return {0x1d62b5, "Reset animation phase"};
    case 0x115e20: return {0x115e8a, "Refresh unit channels"};
    case 0x1ce7b0: return {0x1ce803, "Advance to last animation frame"};
    case 0x1dbbd0: return {0x1dbfcc, "Update physics-driven nodes"};
    case 0x1dbfd0: return {0x1dc26d, "Propagate physics transforms"};
    case 0xfa670: return {0xfa6b3, "Play object event"};
    case 0x15dc40: return {0x15dc87, "Clear object slot"};
    case 0x106390: return {0x1063ca, "Query weapon definition flag 24"};
    case 0x1063d0: return {0x106405, "Query weapon definition flag 28"};
    case 0x18c5b0: return {0x18c83d, "Test a projectile segment against an active listener"};
    case 0x16918f: return {0x1692dd, "Resolve first-person hand or weapon markers for the active user"};
    case 0xf68c0: return {0xf69f4, "Vehicle maneuver selection"};
    case 0x1cd7f0: return {0x1cdb51, "Apply an impulse to selected body rows"};
    case 0x1d9410: return {0x1d94d5, "Apply the point response to one body"};
    case 0x1e01a0: return {0x1e0684, "Build the two constraint frames"};
    case 0x1d65a0: return {0x1d679b, "Normalize constraint axes"};
    case 0x148e20: return {0x14903f, "Rotate around a sampled axis"};
    case 0xbc820: return {0xbc8df, "Bind object effect data"};
    case 0x17a0f0: return {0x17a192, "Release a linked effect"};
    case 0x2f7190: return {0x2f72b1, "Construct a shape pair"};
    case 0x116920: return {0x116a0a, "Clear both animation channels"};
    case 0x178d80: return {0x178dd3, "Initialize effect parameters"};
    case 0x1706f0: return {0x17072c, "Find a signed effect key"};
    case 0x1ce670: return {0x1ce6c4, "Copy one channel record"};
    case 0x1d8400: return {0x1d8463, "Append a pair and its owner"};
    case 0x2f6c80: return {0x2f6c94, "Release related shape references"};
    case 0x156840: return {0x156d4b, "Apply local player feedback"};
    case 0xffa60: return {0x100d00, "Prepare contact effect and material response"};
    case 0x157920: return {0x157d6b, "Orient directional feedback"};
    case 0x100d40: return {0x100e61, "Compute per-tick angular motion"};
    case 0x1578a0: return {0x15791a, "Select timed feedback"};
    case 0x157d70: return {0x157e07, "Select elapsed feedback"};
    case 0x153e10: return {0x153f10, "Choose the closest equal-priority target"};
    case 0x2296c0: return {0x229783, "Replace the oldest event pair"};
    case 0x22c7f0: return {0x22c8e3, "Initialize event playback"};
    case 0x2f6eb0: return {0x2f6f37, "Transform a paired shape query"};
    case 0x2f7130: return {0x2f718d, "Select the closest contact"};
    case 0x17aab0: return {0x17aad3, "Choose the event random stream"};
    case 0x17aae0: return {0x17ab9b, "Scale and sample an event interval"};
    case 0x17aba0: return {0x17ade5, "Vary a part velocity"};
    case 0x17adf0: return {0x17aeab, "Vary a part offset"};
    case 0x31faa0: return {0x31fb53, "Release collector ownership"};
    case 0x43840: return {0x43876, "Object flag query"};
    case 0xce5a0: return {0xce640, "Active equipment state"};
    case 0x1d3180: return {0x1d3261, "Initialize animation channels"};
    case 0x1d3380: return {0x1d34dd, "Bind animation channels"};
    case 0x1e4a40: return {0x1e4b6c, "Resolve graph fallback"};
    case 0x1d3e00: return {0x1d3f4e, "Search transition lists"};
    case 0x1e33d0: return {0x1e340e, "Nested animation records"};
    case 0x1d34e0: return {0x1d363f, "Refresh animation selection"};
    case 0x1074a0: return {0x10760b, "Active trigger state"};
    case 0xfa8c0: return {0xfaa2c, "Free object orientation"};
    case 0x106510: return {0x10655e, "Active item mode"};
    case 0xf0e00: return {0xf0e6b, "Secondary slot flags"};
    case 0xe9910: return {0xe9988, "Action slot lookup"};
    case 0xea970: return {0xea9a6, "Release timed action"};
    case 0xbdec0: return {0xbdeec, "Resolve definition resources"};
    case 0xd23b0: return {0xd23fb, "Apply unattached basis"};
    case 0xf0550: return {0xf05e9, "Planar action direction"};
    case 0x1cf190: return {0x1cf203, "Animation duration"};
    case 0x106670: return {0x106704, "Item update"};
    case 0x109150: return {0x109211, "Item parent update"};
    case 0xf0d50: return {0xf0dfa, "Unit attachment query"};
    case 0xb2e40: return {0xb2f1a, "Unit event record"};
    case 0xeb190: return {0xeb286, "Timed action enter"};
    case 0xeb360: return {0xeb577, "Timed action transition"};
    case 0xea500: return {0xea8c1, "Command action update"};
    case 0x2b3e0: return {0x2b434, "Planar normalization"};
    case 0x2e12a0: return {0x2e12c8, "Physics lock flag"};
    case 0x106ff0: return {0x107019, "Attachment owner"};
    case 0x33216d: return {0x33220e, "Live x87 range"};
    case 0x18f1a0: return {0x18f419, "Attached sound placement"};
    case 0x115af0: return {0x115e00, "Unit animation channels"};
    case 0xe9c80: return {0xe9e44, "Unit action attachment"};
    case 0xe9e50: return {0xea4ee, "Unit action release"};
    case 0xbb3e0: return {0xbb8b1, "Child object linkage"};
    case 0x2e81e0: return {0x2e8778, "Capsule segment query"};
    case 0x10eab0: return {0x10eea1, "Object surface motion"};
    case 0x116a10: return {0x116aaf, "Animation channel lookup"};
    case 0x11e010: return {0x11e055, "Current action mode"};
    case 0x1902a0: return {0x1902d6, "Attached sound mode"};
    case 0x115e90: return {0x115f3f, "Channel transition limit"};
    case 0x1e5fb0: return {0x1e6046, "Apply related graphs"};
    case 0x1e5da0: return {0x1e5ded, "Visit related graphs"};
    case 0x10b160: return {0x10b264, "Resolve object graphs"};
    case 0xff820: return {0xff992, "Detached object velocity"};
    case 0xbb910: return {0xbba74, "Relative pose transform"};
    case 0xbbac0: return {0xbbbb8, "Detach child"};
    case 0xbe200: return {0xbe2a8, "Detached position test"};
    case 0xbb8c0: return {0xbb907, "Detach list removal"};
    case 0x1cc290: return {0x1cc30d, "Object tree traversal"};
    case 0x1cc190: return {0x1cc284, "Object cluster setup"};
    case 0xbc400: return {0xbc42d, "Clear pose controls"};
    case 0x1ce0e0: return {0x1ce1da, "Permutation change"};
    case 0xb1c30: return {0xb1c5b, "Object event"};
    case 0xb18b0: return {0xb18fb, "Registered object"};
    case 0xb1a70: return {0xb1b66, "Release object references"};
    case 0x1910a0: return {0x191128, "Sound allocation"};
    case 0x191350: return {0x1913e7, "Sound block append"};
    case 0x179540: return {0x179608, "Queue effect"};
    case 0x17e060: return {0x17e0f2, "Refresh attached effect"};
    case 0x18bd80: return {0x18bdef, "Attach sound"};
    case 0x16ffe0: return {0x170027, "Find effect group"};
    case 0x170b40: return {0x170c4c, "Choose weighted effect"};
    case 0xc2260: return {0xc236e, "Allocate object record"};
    case 0xc1630: return {0xc1785, "Dispatch attachment event"};
    case 0xc0790: return {0xc08da, "Spawn variant children"};
    case 0xe8f70: return {0xe9046, "Unit event transition"};
    case 0xe7590: return {0xe775f, "Unit motion weight"};
    case 0x305f00: return {0x306037, "Visit child collision shapes"};
    case 0xfcb00: return {0xfce4d, "Orient at authored marker"};
    case 0xbb300: return {0xbb3d2, "Apply marker transform"};
    case 0x170930: return {0x170b35, "Resolve weighted variants"};
    case 0x306170: return {0x3061e4, "Child shape bounds"};
    case 0x31e820: return {0x31e8c6, "Initialize shape bounds"};
    case 0x31e760: return {0x31e7ec, "Squared shape radius"};
    case 0x315100: return {0x315166, "Remove child shape"};
    case 0x1e10a0: return {0x1e10ed, "Replace shape reference"};
    case 0x2e8870: return {0x2e88a6, "Transformed bounds"};
    case 0x1e0980: return {0x1e0a5a, "Initialize shape body"};
    case 0x1d8330: return {0x1d83f0, "Append shape body"};
    case 0x31c8b0: return {0x31c973, "Construct transformed body"};
    case 0x1de170: return {0x1de807, "Aggregate body parts"};
    case 0xcb3d0: return {0xcb43b, "Contact query result"};
    case 0x186c30: return {0x186c5a, "Inverse body mass"};
    case 0x314b20: return {0x314c2e, "Select adjacent convex facet"};
    case 0x1e2eb0: return {0x1e2eec, "Impact object filter"};
    case 0x1e2ef0: return {0x1e2f59, "Impact pair filter"};
    case 0x1d1eb0: return {0x1d1f2e, "Linked pair notification"};
    case 0x1e2980: return {0x1e2c83, "Cluster impact response"};
    case 0xd9830: return {0xd9906, "Eligible target"};
    case 0xd9910: return {0xd99fc, "Filter hit type"};
    case 0xd9a00: return {0xd9a2e, "Any active body"};
    case 0xbd020: return {0xbd079, "Object position"};
    case 0xdda90: return {0xddb07, "Model section mask"};
    case 0x3153a0: return {0x3153f4, "Body shape instance"};
    case 0x315ba0: return {0x315bce, "Construct query body"};
    case 0x315be0: return {0x315c52, "Release query body"};
    case 0x31fcf0: return {0x31fd1c, "Initial query transform"};
    case 0x2e9050: return {0x2e90d6, "Append contact"};
    case 0x186780: return {0x186ac3, "Cluster closest point"};
    case 0xd9a30: return {0xda02c, "Resolve radial target"};
    case 0xd94e0: return {0xd9819, "Radial occlusion"};
    case 0xd91d0: return {0xd94d9, "Radial object enumeration"};
    case 0x1df380: return {0x1df5a4, "Construct cluster body"};
    case 0x1df640: return {0x1df6a6, "Construct shape material"};
    case 0x1ded80: return {0x1dee24, "Choose cluster attachment"};
    case 0x1d7360: return {0x1d73c1, "Create cluster"};
    case 0x1d7c00: return {0x1d7c9e, "Initialize cluster"};
    case 0x1d73d0: return {0x1d74a0, "Activate cluster"};
    case 0x1dec80: return {0x1ded5d, "Classify cluster shape"};
    case 0x1df6b0: return {0x1dfa79, "Resolve compound shape"};
    case 0x1dfa80: return {0x1e0181, "Build body constraints"};
    case 0x22e040: return {0x22e0ca, "Compare event key"};
    case 0x22e000: return {0x22e030, "Compare index pair"};
    case 0x19b1d0: return {0x19b2a3, "Apply bounded statistic"};
    case 0x11e320: return {0x11e40a, "Create crate"};
    case 0xbd980: return {0xbda49, "Update object deletion schedule"};
    case 0xb1c90: return {0xb1cdf, "Detach actor"};
    case 0xc10c0: return {0xc111c, "Clear object tracking"};
    case 0x10fd90: return {0x10fde8, "Clear active references"};
    case 0xff9f0: return {0xffa25, "Clear attachment reference"};
    case 0xdeaa0: return {0xdeacf, "Clear unit reference"};
    case 0x2e60a0: return {0x2e60c0, "Initialize bounds settings"};
    case 0x2e91d0: return {0x2e91e3, "Initialize bounds metadata"};
    case 0x2e9200: return {0x2e920b, "Construct bounds header"};
    case 0x2e9210: return {0x2e9218, "Initialize bounds header"};
    case 0x2e5d60: return {0x2e5d94, "Apply squared ranges"};
    case 0x2e93e0: return {0x2e93e9, "Copy range metadata"};
    case 0x315700: return {0x31570b, "Construct shape collector"};
    case 0x306750: return {0x30675b, "Copy shape bounds"};
    case 0xad710: return {0xad715, "Activation type 10"};
    case 0x1d75e0: return {0x1d7625, "Set body property 2002"};
    case 0x1d7660: return {0x1d76a5, "Set body property 2003"};
    case 0x1dd950: return {0x1dd997, "Attach crate bodies"};
    case 0x1f3410: return {0x1f345e, "Advance constraint cursor"};
    case 0xdda10: return {0xdda87, "Check disabled constraint"};
    case 0x1d8470: return {0x1d86a9, "Release instance bodies"};
    case 0x29fff0: return {0x2a003b, "Update linked payload"};
    case 0x1d30a0: return {0x1d30e4, "Visit partition links"};
    case 0xbaba0: return {0xbabf5, "Refresh object partition"};
    case 0xc5290: return {0xc5361, "Delete spatial record"};
    case 0x10e4b0: return {0x10e622, "Remove tracked dependencies"};
    case 0x12f720: return {0x12f7b6, "Touch resource residency"};
    case 0x1715d0: return {0x171608, "Request indexed resource"};
    case 0x1716f0: return {0x171743, "Request secondary resource"};
    case 0x171750: return {0x1717a3, "Request selected resource"};
    case 0x185020: return {0x185041, "Classify collection shape"};
    case 0x17b1f0: return {0x17b446, "Initialize effect locations"};
    case 0x17b450: return {0x17b575, "Allocate effect location"};
    case 0x17b880: return {0x17b959, "Resolve effect location cluster"};
    case 0x17b580: return {0x17b875, "Compute effect marker basis"};
    case 0xfa820: return {0xfa8af, "Initialize item scale"};
    case 0xfd100: return {0xfd189, "Select item scale"};
    case 0xb96b0: return {0xb975e, "Apply object scale"};
    case 0x102ad0: return {0x102c68, "Initialize inventory slots"};
    case 0xd6e40: return {0xd6f90, "Initialize object widget chain"};
    case 0xc6440: return {0xc684d, "Initialize unit data"};
    case 0x1175a0: return {0x1176ee, "Select unit model variant"};
    case 0xc6850: return {0xc68a0, "Place unit"};
    case 0xcef90: return {0xcf056, "Initialize starting inventory"};
    case 0xcfaa0: return {0xcfaf2, "Check carried item type"};
    case 0xcfb00: return {0xcfb31, "Find available inventory slot"};
    case 0xce3a0: return {0xce413, "Select available slot"};
    case 0xcecf0: return {0xcef82, "Refresh occupant assignments"};
    case 0xcfc90: return {0xd0386, "Evaluate item hand options"};
    case 0x101330: return {0x101bbb, "Publish object impact event"};
    case 0x101bc0: return {0x101dc3, "Publish impact locations"};
    case 0x101ea0: return {0x1020d0, "Publish contact effects"};
    case 0x102740: return {0x1027c2, "Resolve impact responses"};
    case 0xb2710: return {0xb27e3, "Record impact event"};
    case 0x118480: return {0x1186c6, "Initialize antenna vertices"};
    case 0x1708f0: return {0x170929, "Find model marker"};
    case 0x1d3350: return {0x1d3377, "Reset model channels"};
    case 0x1300b0: return {0x1301d4, "Request bitmap storage"};
    case 0x1301e0: return {0x1303b1, "Construct bitmap descriptor"};
    case 0x3061f0: return {0x3061f3, "Count shape list children"};
    case 0x3062f0: return {0x306367, "Assign shape list children"};
    case 0x306370: return {0x3063dc, "Build shape list"};
    case 0x2e88b0: return {0x2e88fc, "Initialize transformed shape"};
    case 0x1d8cd0: return {0x1d8d71, "Query body vector"};
    case 0x16bc80: return {0x16bd9c, "Test point against object hierarchy"};
    case 0x1f8080: return {0x1f81f0, "Test point in model space"};
    case 0xdc3c0: return {0xdc4b1, "Prepare radial request"};
    case 0xde090: return {0xde1c0, "Select model record priority"};
    case 0xfc040: return {0xfc278, "Assign item owner"};
    case 0xfc280: return {0xfc302, "Refresh held item flags"};
    case 0xfc310: return {0xfc3ab, "Stow attached item"};
    case 0xfc3b0: return {0xfc474, "Expose stowed item"};
    case 0xfc480: return {0xfc50c, "Attach held item"};
    case 0xd0950: return {0xd09f2, "Choose released item state"};
    case 0xd0f60: return {0xd1018, "Update inventory slot"};
    case 0xbaf10: return {0xbb1ef, "Link object markers"};
    case 0xc2b30: return {0xc2cad, "Evaluate timed light functions"};
    case 0xc1e70: return {0xc1e8c, "Set object activation bit"};
    case 0xb1840: return {0xb1866, "Check bound datum"};
    case 0xc2cb0: return {0xc32f4, "Update light instance"};
    case 0xc48e0: return {0xc4c76, "Evaluate light bounds"};
    case 0x1ce080: return {0x1ce0aa, "Mask FP exceptions"};
    case 0x1ce0b0: return {0x1ce0d9, "Clear FP exceptions"};
    case 0x1ce6d0: return {0x1ce713, "Reset channel record"};
    case 0x1e16e0: return {0x1e171a, "Convert signed ticks to seconds"};
    case 0x1e1130: return {0x1e116c, "Wake body and notify method"};
    case 0x1d2ca0: return {0x1d2cbd, "Publish enabled event"};
    case 0x1f1250: return {0x1f131e, "Refresh player event timer"};
    case 0x1d1f30: return {0x1d20ba, "Publish player unit event"};
    case 0x1d2940: return {0x1d2c90, "Merge spatial feedback records"};
    case 0x1f2280: return {0x1f2885, "Resolve player contribution events"};
    case 0x111720: return {0x1118b1, "Reset unit cinematic channels"};
    case 0x1102a0: return {0x110345, "Reset speech channels"};
    case 0x111000: return {0x11107b, "Reset expression channel"};
    case 0x115f50: return {0x115feb, "Reset dialogue flags"};
    case 0x11e5c0: return {0x11e5f6, "Initialize unit location"};
    case 0x1136a0: return {0x1136ea, "Test cinematic channel"};
    case 0x1136f0: return {0x1139c3, "Check unit animation exclusion"};
    case 0x164ab0: return {0x164ad1, "Query active game state"};
    case 0xae690: return {0xae695, "Return event constant"};
    case 0x3f4f0: return {0x3f645, "Predict adjacent cluster resources"};
    case 0x112420: return {0x11261a, "Apply held item pose"};
    case 0xeab70: return {0xeac65, "Select mounted item pose"};
    case 0xd2db0: return {0xd2e6a, "Resolve item attachment marker"};
    case 0xeaa60: return {0xeab64, "Put away held item"};
    case 0xeac70: return {0xeaefa, "Equip requested item"};
    case 0xeaf00: return {0xeb08f, "Apply inventory selection"};
    case 0x105010: return {0x1051f4, "Initialize held item animation"};
    case 0xe9050: return {0xe94d0, "Resolve unit animation event"};
    case 0xcf5a0: return {0xcf998, "Accept item into inventory"};
    case 0x2e5a50: return {0x2e5ae5, "Translate inertia tensor"};
    case 0x2e5af0: return {0x2e5caa, "Combine rigid body mass properties"};
    case 0x1d9cd0: return {0x1d9e0a, "Capture component transforms and velocities"};
    case 0x1d9e10: return {0x1d9eaf, "Restore component transforms and velocities"};
    case 0xddd60: return {0xde080, "Expand connected region mask"};
    case 0xc0270: return {0xc0677, "Apply object change colors"};
    default: return {};
    }
}

template<Word Entry, class State>
bool admitted(const State &s, Word *&cursor) {
    constexpr Word end = entry(Entry).last;
    static_assert(end);
    cursor = nullptr;
    if (s.active_mmx || s.image != SourcePhysicsContactImage::TitleUpdate15 ||
        std::endian::native != std::endian::little) return false;
    if (!s.services.instruction) return !s.observe;
    if (!s.instruction_cursor) return native_census_detail::uncursored(s, Entry, end);
    if constexpr (Entry == 0x18f1a0 || Entry == 0x16918f || Entry == 0x1902a0)
        if (native_particle_birth_observer_detail::active(s))
            return tick::admitted(s, Entry, end, cursor, false, true);
    const auto *policy = s.live_instruction_cursor();
    return policy && State::has_literal_service_sites(*policy) && tick::admitted(s, Entry, end, cursor, false);
}

struct Planar { Word x, y; };
inline Word signed_word(Word bits) {
    return Word(std::int32_t(std::bit_cast<std::int16_t>(std::uint16_t(bits))));
}

template<Word Entry, class State, class Services>
struct Calls {
    moves::Frame<State> &f;
    Services route;
    State &s = f.s;
    decltype(f.gp) g = f.gp;
    decltype(f.flags) flags = f.flags;

    void call(Word pc, Word target) {
        if (native_frame_direct_dispatch::try_port(f, pc, pc + 5, target)) return;
        f.push(pc, pc + 5);
        f.enter(target, [&](State &v) { route(v, target, pc); });
        if (!admitted<Entry>(s, f.cursor)) throw moves::Resume{pc + 5};
    }
};

struct Attachment {
    std::byte reserved[0x12c];
    std::uint8_t flags;
    std::byte data[0x27];
    Word owner;
};
static_assert(offsetof(Attachment, owner) == 0x154);

// The comparison uses the extended magnitude. The division consumes
// the rounded stack word, which may alias either vector component.
template<class Frame>
Word normalize(Frame &f) {
    auto &g = f.gp;
    auto &x = f.s.xmm;
    auto &st = f.s.fp;
    f.push(0x2b3e0, g[ecx]);
    {
        const Fields xy(f.s.memory, g[eax], sizeof(Planar));
        st.push(fp::ext(fp::f(f.field(0x2b3e1, xy, offsetof(Planar, y)))));
        st.push(fp::ext(fp::f(f.field(0x2b3e4, xy, offsetof(Planar, x)))));
    }
    // Materialize the transient operands only if either FLD can overflow.
    if (st.count > 6) {
        if (f.cursor) *f.cursor = 0x2b3e6;
        st.push(st.st(0));
        st.st(0) = fp::mul(st.st(0), st.st(1));
        if (f.cursor) *f.cursor = 0x2b3ea;
        st.push(st.st(2));
    }
    const long double xx = fp::mul(st.st(0), st.st(0));
    const long double yy = fp::mul(st.st(1), st.st(1));
    st.st(1) = physics_solver_detail::root(fp::add(xx, yy));
    st.pop();
    f.store(0x2b3f6, g[esp], native_tu15_x87::single_spill(st.st(0), st.status));
    st.st(0) = std::fabs(st.st(0));
    st.status &= ~0x200u;
    st.push(fp::ext(fp::f(f.read(0x2b3fb, 0x46a0ec))));
    f.s.compare_and_pop(st.st(1));
    st.status &= ~0x200u;
    st.pop();
    const bool valid = f.flags.cf || f.flags.zf;
    f.reached(unsigned(valid));
    if (valid) {
        x[1] = f.scalar(0x2b407, 0x46a0d0);
        x[0] = f.scalar(0x2b40f, g[esp]);
        {
            const Fields xy(f.s.memory, g[eax], sizeof(Planar));
            x[2] = _mm_set_ss(fp::f(f.field(0x2b414, xy, offsetof(Planar, x))));
            x[1] = _mm_div_ss(x[1], x[0]);
            x[2] = mul_ss(x[2], x[1]);
            x[1] = mul_ss(x[1], _mm_set_ss(fp::f(f.field(0x2b420, xy, offsetof(Planar, y)))));
        }
        f.write_scalar(0x2b425, g[eax] + offsetof(Planar, x), x[2]);
        f.write_scalar(0x2b429, g[eax] + offsetof(Planar, y), x[1]);
    } else x[0] = _mm_setzero_ps();
    const Fields stack(f.s.memory, g[esp], 8);
    g[ecx] = f.pop(valid ? 0x2b42e : 0x2b433, stack);
    f.pop(valid ? 0x2b42f : 0x2b434, stack);
    return 0;
}

template<class Frame>
Word attachment_owner(Frame &f) {
    auto &g = f.gp;
    f.object_table(0x106ff0);
    g[eax] = f.flags.logic(g[eax] & 0xffff, 4) * 3;
    g[ecx] = f.body(0x107001, g[edx], g[eax]);
    const Word flags = g[ecx] + offsetof(Attachment, flags);
    {
        constexpr Word gap = offsetof(Attachment, owner) - offsetof(Attachment, flags);
        const Fields item(f.s.memory, flags, gap + sizeof(Word));
        f.s.set(edx, f.template field<1>(0x107005, item, 0), 1);
        g[eax] = f.flags.logic(0xffffffff, 4);
        const bool attached = f.flags.logic(g[edx] & 1, 1) != 0;
        f.reached(unsigned(attached));
        if (attached) g[eax] = f.field(0x107013, item, gap);
    }
    f.pop(0x107019, Fields(f.s.memory, g[esp], 4));
    return 0;
}

template<class Frame, class Registry>
Word update_lock(Frame &f, Registry registry) {
    auto &g = f.gp;
    f.push(0x2e12a0, g[esi]);
    f.push(0x2e12a1, g[edi]);
    g[edi] = f.read(0x2e12a2, g[esp] + 12);
    g[esi] = g[ecx];
    g[ecx] = f.read(0x2e12a8, 0x48c93c);
    f.push(0x2e12ae, g[edi]);
    f.push(0x2e12af, g[esi]);
    f.push(0x2e12b0, 0x2e12b5);
    f.enter(0x2e11e0, registry);
    if (!admitted<0x2e12a0>(f.s, f.cursor)) return 0x2e12b5;
    // The registry may have changed the object or its storage.
    const bool set = f.flags.logic(g[edi], 4) != 0;
    f.reached(unsigned(set));
    const Word site = set ? 0x2e12b9 : 0x2e12c2;
    const Word flags = f.read(site, g[esi] + 5, 1);
    f.store(site, g[esi] + 5, f.flags.logic(set ? flags | 0x80 : flags & 0x7f, 1), 1);
    const Fields stack(f.s.memory, g[esp], 12);
    g[edi] = f.pop(site + 4, stack);
    g[esi] = f.pop(site + 5, stack);
    f.pop(site + 6, stack);
    g[esp] += 4;
    return 0;
}

template<Word Entry, class State, class Reference, class Operation>
Word execute(State &s, Reference reference, Operation run) {
    static const bool disabled = native_small_queries_detail::flag("HALO2_REFERENCE_UPDATE_COMMON");
    static const bool verify = native_small_queries_detail::flag("HALO2_VERIFY_UPDATE_COMMON");
    Word *cursor;
    if (disabled || !admitted<Entry>(s, cursor)) return moves::none;
    try {
        if (!verify) {
            moves::Frame<State> frame(s, cursor, nullptr);
            return run(frame);
        }
        static native_small_queries_detail::VerifySummary total(entry(Entry).label);
        tick::execute(s, cursor, true, total.hit, total.calls, total, reference,
            [&](State &v, Word *pc, tick::Trace<State> *record) {
                return moves::Recording<State, decltype(run)>{{v, pc, record}, run};
            });
    } catch (moves::Resume continuation) {
        return continuation.pc;
    }
    return 0;
}

template<Word Entry, class State, class Reference, class... Children>
Word bridge(State &s, Reference reference, Children... children) {
    return execute<Entry>(s, reference, [&](moves::Frame<State> &frame) {
        if constexpr (Entry == 0x2b3e0) return normalize(frame);
        if constexpr (Entry == 0x106ff0) return attachment_owner(frame);
        if constexpr (Entry == 0x2e12a0) return update_lock(frame, children...);
    });
}
} // namespace halo2::native_update_common
