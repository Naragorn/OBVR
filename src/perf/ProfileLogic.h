#pragma once

#include "core/Types.h"

namespace obvr::perf {

constexpr UInt32 kProfileSchemaVersion = 1;
constexpr UInt32 kDefaultCaptureSeconds = 60;
constexpr UInt32 kDefaultMaxRecords = 65536;
constexpr UInt32 kMinCaptureSeconds = 5;
constexpr UInt32 kMaxCaptureSeconds = 300;
constexpr UInt32 kMinMaxRecords = 1024;
constexpr UInt32 kMaxMaxRecords = 262144;
constexpr UInt32 kProfilerBufferLimitBytes = 32u * 1024u * 1024u;
constexpr UInt32 kMaxStartAfterSeconds = 3600;
// The ring (2026-11-13, OBNG's request after Nadi's Windows session of
// 2026-11-12: a capture 120 s after the start ended at its 262144 events
// 122 s later, in the tutorial dungeon, and the slow ride to Anvil was in
// none). A ring keeps recording and holds the last ringSeconds; it is
// written when the game ends, when it crashes, and on the settings' "Save
// the last minute". Its events are sized from the measured rate: 262144 in
// 122 s on Windows (about 2150 a second), rounded up.
constexpr UInt32 kDefaultRingSeconds = 120;
constexpr UInt32 kMinRingSeconds = 10;
constexpr UInt32 kMaxRingSeconds = 300;
constexpr UInt32 kRingEventsPerSecond = 2200;

// The ring's own saves at slow stretches: a stretch at most a minute long to
// count, at most twenty saves a session (each about 50 MB).
inline constexpr UInt32 kMaxAutoSaveSlowSeconds = 60;
inline constexpr UInt32 kMaxAutoSaves = 20;

struct ProfileSettings {
	bool enabled = false;
	bool gpuTiming = false;
	UInt32 captureSeconds = kDefaultCaptureSeconds;
	UInt32 maxRecords = kDefaultMaxRecords;
	// The capture armed by Enabled starts this many seconds later, so a
	// tester reaches the scene that stutters before the records fill
	// (2026-10-18: a capture from the game's start ended before the
	// tester's room). Zero starts at once.
	UInt32 startAfterSeconds = 0;
	// The render sampler beside the capture (render/RenderSampler.h): the
	// render thread's eip and stack about every millisecond, OBVR-samples.csv.
	bool sampler = false;
	// The call clocks inside the capture (draw_calls, vs_constant_calls,
	// state_calls, shape_render, cull_calls): two counter reads per hooked
	// call, which under Wine is ntdll and the vDSO each time - about 2.5 ms
	// a pass with five people in view (the render sampler, 2026-10-19). Off
	// by default so a capture measures the frame, on for the split.
	bool callClock = false;
	// [Performance] Ring: record without end and keep the last ringSeconds
	// (see kDefaultRingSeconds). Off: the old window of captureSeconds that
	// ends when a table is full. MaxRecords and CaptureSeconds are the
	// window's; a ring sizes itself from ringSeconds. Off unless asked for:
	// the window's settings (CaptureSeconds, StartAfterSeconds, MaxRecords)
	// mean what they meant, and every scenario that set them - 37 of OBVR's
	// and OBNG's - still gets its export during the run (a ring writes only
	// on a save or the quit). The shipped OBVR.ini sets Ring=1 for players.
	bool ring = false;
	UInt32 ringSeconds = kDefaultRingSeconds;
	// [Performance] AutoSaveSlowSeconds and AutoSaveMax: a ring saves itself
	// after a half-rate stretch this long (0: never), at most this often a
	// session (perf/AutoSaveLogic.h, render/HeadsetRenderer.cpp).
	UInt32 autoSaveSlowSeconds = 3;
	UInt32 autoSaveMax = 5;
};

// Normalisation is intentionally pure. Config reload and tests use the same
// rules, so a malformed INI can never create an unbounded frame buffer.
ProfileSettings NormalizeSettings(ProfileSettings settings);

// Whether an armed capture is due: startAfterSeconds of the counter have
// passed since armedTick. A zero frequency, or a counter behind the
// arming, is never due.
bool CaptureStartDue(UInt64 armedTick, UInt64 nowTick, UInt32 startAfterSeconds, UInt64 frequency);

// The events a ring of these seconds holds: kRingEventsPerSecond a second,
// within the table limits.
UInt32 RingEventCapacity(UInt32 ringSeconds);

// A table as a ring: `written` counts every record ever put in, the table
// has `capacity` slots. The next record goes to RingSlot; the table holds
// RingStoredCount of them, and the i-th oldest is at RingOrderedSlot. A
// table that never wrapped reads as before (slot i is record i), so the
// window and the ring share the writer.
UInt32 RingSlot(UInt64 written, UInt32 capacity);
UInt32 RingStoredCount(UInt64 written, UInt32 capacity);
UInt32 RingOrderedSlot(UInt64 written, UInt32 capacity, UInt32 index);
// The first tick a ring's export keeps: ringSeconds before the end. 0 (keep
// all) when the end is sooner than that or the frequency is unknown.
UInt64 RingCutoffTick(UInt64 endTick, UInt32 ringSeconds, UInt64 frequency);
// The first record a cut ring keeps, as an index oldest first: the first
// whose tick - tickAtSlot(slot) - is not before cutoffTick, the stored count
// when all are older. The records' ticks rise in their order. The render
// sampler's rows are such a ring (render/RenderSampler.h): it kept the first
// 300 000 of a recording and then none, so a ring written after ten minutes
// had no row of its own window (Nadi's session of 2026-11-13).
template <typename TickAtSlot>
UInt32 RingFirstKept(UInt64 written, UInt32 capacity, UInt64 cutoffTick, TickAtSlot&& tickAtSlot) {
	const UInt32 stored = RingStoredCount(written, capacity);
	for (UInt32 index = 0; index < stored; ++index) {
		if (tickAtSlot(RingOrderedSlot(written, capacity, index)) >= cutoffTick) {
			return index;
		}
	}
	return stored;
}

// A save asked for (the settings' "Save a bug replay"): written when
// something records, reported busy while the last save still writes.
enum class SaveStep : UInt8 { Ignore, Save, Busy };
SaveStep NextSaveStep(bool requested, bool capturing, bool writerBusy);
// A ring records again once its save is written - not the window (one
// capture an Enabled edge), not when switched off, never after the crash's
// save - and once the render sampler has written the saved stretch's rows
// into the save's folder: a ring that began again first cleared the folder's
// name, and the rows went beside the log (NextSamplesStep).
bool RingRestartDue(bool ring, bool enabled, bool capturing, bool writerBusy, bool crashed, bool samplesPending);

enum class EventType : UInt8 {
	Present = 0,
	ScenePass,
	BetweenPasses,
	EyeCapture,
	HudBetween,
	EyeCameraShift,
	EyeCameraRestore,
	AfterSecondPass,
	BeginFrame,
	PosesWait,
	InteropFlush,
	InteropLock,
	InteropHeld,
	SubmitLeft,
	SubmitRight,
	FrameEndCallback,
	MonitorPresent,
	// The bone lock's own work inside a scene pass (InterfaceRenderHook.cpp,
	// HandleBoneUpload), summed over the pass and marked once at its end
	// (2026-10-18: seven people in the harness hall cost 4.3 ms a pass).
	BoneLock,
	// The wait before a submit that would have landed inside the compositor's
	// running start (render/SubmitPacing.h, [Render] SubmitPastVsync).
	SubmitHold,
	// The pacing's estimate of the imminent vsync: from the moment
	// WaitGetPoses returned (start) to the vsync (end).
	PacingVsync,
	// Time inside the hooked D3D9 calls of a scene pass, summed over the pass
	// and marked at its end like bone_lock (render/InterfaceRenderHook.cpp,
	// CallClock): the draws, the vertex-shader constant uploads, and the
	// other setters OBVR hooks (render states, transforms, declarations,
	// shaders, pixel constants, streams, indices). What a pass spends outside
	// these is the engine's own work and the calls OBVR does not hook
	// (textures, sampler states).
	DrawCalls,
	VsConstantCalls,
	StateCalls,
	// The engine's per-shape render (render/ShapeRenderClock.h), summed over
	// the pass: constant maps, skinning setup, streams and the draw per shape.
	ShapeRender,
	// The engine's culling (NiCullingProcess::Process, render/CullingHook.cpp),
	// summed over the pass.
	CullCalls,
	// OBVR's walk of the player's cell for the torches it lit, every 30
	// frames (game/TorchFire.cpp, ScanTorchesInPlayerCell) - asked for by the
	// performance session so a cell of several hundred references shows.
	TorchScan,
	// The engine's per-geometry relight (render/RelightClock.h), summed over
	// the pass while the call clock is on: the detach from every light that
	// lit the geometry (the crowd's quadratic list walk) and the re-attach.
	Relight,
	// OBVR.log's lines (core/Log.cpp, Write): the time a frame's lines took,
	// on every thread, summed and marked once at the present's end - and the
	// share of it in OutputDebugStringA (the asked question, 2026-11-19:
	// whether the log costs performance).
	LogWrite,
	LogDebugString,
	// The mirror's world render on the tablet's glass (render/MirrorGlassPass.cpp,
	// docs/mirror-spec.md stage 2): one span a pass, the CPU and GPU time of
	// the engine's render from the mirror's camera and the copy to the glass.
	MirrorPass,
	// The view's fade in a fresh pair's pictures (render/HeadsetRenderer.cpp,
	// DressFreshPair; vr/ScreenFade.h): a whole black is one blit per eye from
	// the small black surface, a partial fade - or a live menu's sepia - the
	// menu shade's pass; pass_index 1 a black shade's darkening quad
	// (EyeMirror::DarkenEyes), 0 the sepia shader. CPU and GPU time of each.
	PictureBlack,
	PictureShade,
};

enum class DeliveryMode : UInt8 {
	Unknown = 0,
	WorldDual,
	WorldAer,
	Mono,
	LiveMenu,
	HeldMenu,
	Flat,
	Setup,
};

enum class EventStatus : UInt8 {
	Complete = 0,
	MissingEnd,
	InvalidTicks,
	DroppedCapacity,
};

enum class GpuStatus : UInt8 {
	Ready = 0,
	Pending,
	PoolFull,
	Timeout,
	QueryError,
	Disjoint,
	InvalidFrequency,
	DeviceLost,
	PendingAtStop,
};

struct EventContext {
	UInt64 presentId = 0;
	UInt64 sceneId = 0;
	UInt64 vrFrameId = 0;
	UInt32 passIndex = 0;
	UInt8 eye = 2; // 0=left, 1=right, 2=not an eye
	DeliveryMode mode = DeliveryMode::Unknown;
};

struct CpuEvent {
	UInt64 eventId = 0;
	EventType type = EventType::Present;
	EventContext context;
	UInt64 startTick = 0;
	UInt64 endTick = 0;
	EventStatus status = EventStatus::MissingEnd;
};

struct FrameRecord {
	UInt64 presentId = 0;
	UInt64 vrFrameId = 0;
	UInt64 startTick = 0;
	UInt64 endTick = 0;
	UInt64 intervalTick = 0;
	DeliveryMode requestedMode = DeliveryMode::Unknown;
	DeliveryMode deliveredMode = DeliveryMode::Unknown;
	SInt32 poseResult = -1;
	UInt8 leftCaptured = 0;
	UInt8 rightCaptured = 0;
	UInt8 passCount = 0;
	UInt8 setup = 0;
	UInt8 status = 0;
	SInt32 submitLeft = -1;
	SInt32 submitRight = -1;
};

struct GpuSample {
	UInt64 sampleId = 0;
	UInt64 presentId = 0;
	UInt64 vrFrameId = 0;
	EventType type = EventType::ScenePass;
	UInt32 passIndex = 0;
	UInt8 eye = 2;
	GpuStatus status = GpuStatus::Pending;
	UInt64 startTick = 0;
	UInt64 endTick = 0;
	UInt64 frequency = 0;
	UInt32 agePresents = 0;
};

// One frame as the compositor measured it (Compositor_FrameTiming, read
// after WaitGetPoses for a frame finished one or two frames earlier,
// vr/OpenVRTypes.h), kept for compositor.csv. presentId and vrFrameId are
// OBVR's ids at the moment of reading - a frame or two after the one the
// row describes - so the row joins frames.csv to within that; the
// compositor's own frame index and vsync-relative moments are its clock.
struct CompositorTimingRecord {
	UInt64 presentId = 0;
	UInt64 vrFrameId = 0;
	UInt32 frameIndex = 0;
	UInt32 numFramePresents = 0;
	UInt32 numMisPresented = 0;
	UInt32 numDroppedFrames = 0;
	UInt32 reprojectionFlags = 0;
	double systemTimeSeconds = 0.0;
	float preSubmitGpuMs = 0.0f;
	float postSubmitGpuMs = 0.0f;
	float totalRenderGpuMs = 0.0f;
	float compositorRenderGpuMs = 0.0f;
	float compositorIdleCpuMs = 0.0f;
	float clientFrameIntervalMs = 0.0f;
	float waitGetPosesCalledMs = 0.0f;
	float newPosesReadyMs = 0.0f;
	float newFrameReadyMs = 0.0f;
	float compositorUpdateStartMs = 0.0f;
	float compositorRenderStartMs = 0.0f;
	UInt32 numVSyncsReadyForUse = 0;
	UInt32 numVSyncsToFirstView = 0;
};

// One compositor row a frame, where the events run to dozens a frame: the
// compositor buffer holds a quarter of maxRecords rows, never fewer than
// kMinMaxRecords, and a full buffer drops rows rather than ending the
// capture (frames.csv and the events stay whole).
constexpr UInt32 kCompositorTimingDivisor = 4;
UInt32 CompositorTimingCapacity(UInt32 maxRecords);

// The other tables are sized by what a frame writes, not each to maxRecords
// (maxRecords counts the events): about 32 events a frame (the hall,
// 2026-10-23: 143395 events in 4455 frames) and four GPU samples (two scene
// passes, two eye captures). An eighth of the events for the frames and a
// quarter for the GPU samples leave four and two times that headroom; the
// GPU table holds only the minimum without GPU timing. Each table full ends
// the capture as before (truncated_capacity). Sized each to maxRecords, the
// 32 MiB held about 60 s - the reappear run of 2026-10-24 stopped at 119 s.
constexpr UInt32 kFrameDivisor = 8;
constexpr UInt32 kGpuDivisor = 4;
UInt32 FrameCapacity(UInt32 maxRecords);
UInt32 GpuCapacity(UInt32 maxRecords, bool gpuTiming);
// The bytes a capture with these settings allocates, all four tables.
UInt64 CaptureBytes(const ProfileSettings& settings);

// The folder a capture is written to. Session ids start at 1 with every
// game, so a folder an earlier game left (a live session's capture the
// harness runner does not move) refused the export of 2026-10-24 08:45. The
// writer tries the session's own name first - a harness run's fresh folder
// gets it, and its tools read "OBVR-performance-1". When the name is taken
// it takes one with the time of writing before the capture's number
// ("OBVR-performance-2026-11-29_21-38-07-1", sortable, as the logs'
// archive). It counted "-2", "-3" ... on from the name before, up to
// kMaxDirectoryAttempts: the live game folder keeps every capture, the names
// of capture 1 ran out at "-64", and from 2026-11-28 22:05 five sessions lost
// their first capture ("every free name tried"). The count is still there
// for a name taken twice (two games in one second) and for a game without a
// clock, where it runs on from the session's name as it did.
constexpr const char* kCaptureFolderPrefix = "OBVR-performance-";
constexpr UInt32 kMaxDirectoryAttempts = 64;
// The local time a capture is written at; year 0 is "no clock".
struct CaptureStamp {
	UInt32 year = 0, month = 0, day = 0, hour = 0, minute = 0, second = 0;
};
// From a FILETIME's ticks in local time; 0 ticks (the clock could not be
// read) give no stamp.
CaptureStamp CaptureStampFromFileTime(UInt64 localTicks);
// folder is the game's folder with its separator at the end ("" for the
// working directory). Attempt 0 is the session's name; attempt 1 the timed
// name, attempt n after it the timed name + "-" + n; without a clock attempt
// n is the session's name + "-" + (n + 1). False when the name does not fit
// size (out is then empty) or folder is missing.
bool CaptureDirectoryCandidate(const char* folder, UInt64 sessionId, const CaptureStamp& stamp, UInt32 attempt,
                               char* out, UInt32 size);
enum class DirectoryStep : UInt8 { Write, TryNext, GiveUp };
// After one CreateDirectory try: created, or refused because the name
// exists (then the next name, up to kMaxDirectoryAttempts tries), or refused
// for another reason (no drive, no rights: give up at once).
DirectoryStep NextDirectoryStep(bool created, bool alreadyExists, UInt32 attempt);

// The render sampler's rows (render/RenderSampler.h) belong to the capture
// they were taken in: samples.csv and samples-modules.csv in the capture's
// folder, written once its writer has settled on the name. Beside OBVR.log
// they were overwritten by every game start - the heavy outdoor sessions of
// 2026-10-29 and -30 left no rows (read 2026-11-02). `pending` is rows of an
// ended capture not written yet: they wait while the writer is busy, go into
// its folder when it has one, beside the log when it found none - or when a
// new capture already samples, so the two are not mixed.
constexpr const char* kSamplesFileName = "samples.csv";
constexpr const char* kSamplesModulesFileName = "samples-modules.csv";
enum class SamplesStep : UInt8 { Keep, Wait, WriteInCapture, WriteBesideLog };
SamplesStep NextSamplesStep(bool capturing, bool pending, bool writerBusy, bool exportDirectoryKnown);
// directory, a separator unless it ends in one, name; false when the result
// does not fit size (out is then unspecified).
bool JoinPath(const char* directory, const char* name, char* out, UInt32 size);

// compositor.csv: its header, and one row (without the line break) for a
// record. Returns the characters written, or a negative value when the
// buffer is too small.
extern const char* const kCompositorTimingCsvHeader;
int CompositorTimingCsvLine(char* out, UInt32 size, const CompositorTimingRecord& record);

struct SessionInfo {
	UInt64 sessionId = 0;
	UInt64 qpcFrequency = 0;
	UInt64 startTick = 0;
	UInt64 endTick = 0;
	UInt32 schemaVersion = kProfileSchemaVersion;
	UInt32 generation = 0;
};

// Converts a validated counter interval into milliseconds. Returning false
// for a zero frequency or reversed ticks keeps missing values distinguishable
// from a genuine zero-length span.
bool ElapsedMilliseconds(UInt64 start, UInt64 end, UInt64 frequency, double& milliseconds);

// nearest-rank percentile, with p in [0,100]. The input is not modified.
bool NearestRankPercentile(const double* values, UInt32 count, double percentile,
                           double& result);

// Whether the relight clock reads the counter around a relight: only while a
// capture runs with the call clock on. The calls are counted either way (one
// increment); two counter reads for each of a crowd's thousands of relights a
// pass would cost the pass a few tenths of a millisecond on their own.
inline bool RelightTimed(bool capturing, bool callClock) { return capturing && callClock; }

const char* EventTypeName(EventType type);
const char* DeliveryModeName(DeliveryMode mode);
const char* GpuStatusName(GpuStatus status);

} // namespace obvr::perf
