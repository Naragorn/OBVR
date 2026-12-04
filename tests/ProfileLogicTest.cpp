#include <cmath>
#include <cstdio>
#include <cstring>

#include "perf/ProfileLogic.h"

namespace {
int failures = 0;
void Check(bool condition, const char* text) {
	std::printf(condition ? "  ok    %s\n" : "  FAIL  %s\n", text);
	if (!condition) ++failures;
}

void TestSettings() {
	using namespace obvr::perf;
	ProfileSettings s{};
	s.ring = false;  // the window's MaxRecords rules
	s.captureSeconds = 1;
	s.maxRecords = 1;
	s = NormalizeSettings(s);
	Check(s.captureSeconds == kDefaultCaptureSeconds, "too-short captures use the default");
	Check(s.maxRecords == kDefaultMaxRecords, "too-small buffers use the default");
	s.captureSeconds = 999;
	s.maxRecords = 999999;
	s = NormalizeSettings(s);
	Check(s.captureSeconds == kMaxCaptureSeconds, "capture duration is capped");
	Check(s.maxRecords <= kMaxMaxRecords && CaptureBytes(s) <= kProfilerBufferLimitBytes,
	      "record capacity is capped by the 32 MiB buffer limit");
	s.startAfterSeconds = 99999;
	s = NormalizeSettings(s);
	Check(s.startAfterSeconds == kMaxStartAfterSeconds, "the start delay is capped at an hour");
	s.startAfterSeconds = 0;
	Check(NormalizeSettings(s).startAfterSeconds == 0, "no delay stays no delay");
	Check(s.autoSaveSlowSeconds == 3 && s.autoSaveMax == 5, "the ring saves itself after 3 s at half rate, 5 times a session");
	s.autoSaveSlowSeconds = 999;
	s.autoSaveMax = 999;
	s = NormalizeSettings(s);
	Check(s.autoSaveSlowSeconds == kMaxAutoSaveSlowSeconds && s.autoSaveMax == kMaxAutoSaves,
	      "the slow stretch and the saves are capped");
	s.autoSaveSlowSeconds = 0;
	s.autoSaveMax = 0;
	s = NormalizeSettings(s);
	Check(s.autoSaveSlowSeconds == 0 && s.autoSaveMax == 0, "zero stays zero: off");
}

void TestStartDelay() {
	using obvr::perf::CaptureStartDue;
	Check(!CaptureStartDue(1000, 1000 + 59 * 10, 60, 10), "a second short of the delay: not due");
	Check(CaptureStartDue(1000, 1000 + 60 * 10, 60, 10), "the delay passed to the tick: due");
	Check(CaptureStartDue(1000, 1000 + 61 * 10, 60, 10), "past the delay: due");
	Check(CaptureStartDue(1000, 1000, 0, 10), "no delay: due at once");
	Check(!CaptureStartDue(1000, 900, 0, 10), "a counter behind the arming: never due");
	Check(!CaptureStartDue(1000, 2000, 1, 0), "no frequency: never due");
}

void TestTime() {
	using obvr::perf::ElapsedMilliseconds;
	double ms = 0.0;
	Check(ElapsedMilliseconds(100, 200, 1000, ms) && ms == 100.0,
	      "counter ticks convert to wall milliseconds");
	Check(!ElapsedMilliseconds(200, 100, 1000, ms), "reversed ticks are invalid");
	Check(!ElapsedMilliseconds(0, 1, 0, ms), "zero frequency is invalid");
	}

void TestPercentiles() {
	using obvr::perf::NearestRankPercentile;
	const double sorted[] = {1.0, 2.0, 4.0, 8.0};
	double result = 0.0;
	Check(NearestRankPercentile(sorted, 4, 0.0, result) && result == 1.0,
	      "zero percentile uses the first rank");
	Check(NearestRankPercentile(sorted, 4, 50.0, result) && result == 2.0,
	      "median uses nearest rank");
	Check(NearestRankPercentile(sorted, 4, 100.0, result) && result == 8.0,
	      "maximum uses the last rank");
	Check(!NearestRankPercentile(nullptr, 0, 95.0, result), "empty percentiles are missing");
}
void TestCompositorTiming() {
	using namespace obvr::perf;
	Check(CompositorTimingCapacity(65536) == 16384, "the compositor buffer is a quarter of the records");
	Check(CompositorTimingCapacity(1024) == kMinMaxRecords, "and never below the minimum");
	CompositorTimingRecord r{};
	r.presentId = 7; r.vrFrameId = 8; r.frameIndex = 1234; r.numFramePresents = 2;
	r.numMisPresented = 1; r.numDroppedFrames = 1; r.reprojectionFlags = 0x24;
	r.systemTimeSeconds = 1.5; r.preSubmitGpuMs = 2.25f; r.postSubmitGpuMs = 0.5f;
	r.totalRenderGpuMs = 4.0f; r.compositorRenderGpuMs = 1.0f; r.compositorIdleCpuMs = 9.0f;
	r.clientFrameIntervalMs = 13.25f; r.waitGetPosesCalledMs = -2.0f; r.newPosesReadyMs = -1.5f;
	r.newFrameReadyMs = 0.75f; r.compositorUpdateStartMs = 10.0f; r.compositorRenderStartMs = 11.0f;
	r.numVSyncsReadyForUse = 1; r.numVSyncsToFirstView = 2;
	char line[512] = {};
	const int n = CompositorTimingCsvLine(line, sizeof(line), r);
	const char* want = "7,8,1234,2,1,1,36,1.500000,2.250,0.500,4.000,1.000,9.000,13.250,-2.000,-1.500,"
	                   "0.750,10.000,11.000,1,2";
	bool same = n > 0;
	for (int i = 0; same && want[i] != '\0'; ++i) same = line[i] == want[i];
	same = same && n > 0 && line[n] == '\0' && want[n] == '\0';
	Check(same, "a compositor row writes every field in the header's order");
	char small[16] = {};
	Check(CompositorTimingCsvLine(small, sizeof(small), r) < 0, "a buffer too small is refused");
	const char* h = kCompositorTimingCsvHeader;
	int commas = 0;
	for (int i = 0; h[i] != '\0'; ++i) commas += h[i] == ',';
	Check(commas == 20, "the header names twenty-one columns, as the row writes");
}
} // namespace

// The tables are sized by what a frame writes, not each to maxRecords: the
// events run to about 32 a frame (the hall, 2026-10-23: 143395 events in
// 4455 frames), so the 32 MiB used to hold only about 60 s - the reappear
// run of 2026-10-24 stopped at 119 s of a 150 s window.
void TestBudget() {
	using namespace obvr::perf;
	Check(FrameCapacity(65536) == 65536 / kFrameDivisor, "the frame table is an eighth of the events");
	Check(FrameCapacity(2048) == kMinMaxRecords, "and never below the minimum");
	Check(GpuCapacity(65536, true) == 65536 / kGpuDivisor, "with GPU timing the GPU table is a quarter");
	Check(GpuCapacity(65536, false) == kMinMaxRecords, "without it only the minimum is held");
	ProfileSettings s{};
	s.ring = false;  // the window's MaxRecords against the budget
	s.maxRecords = kMaxMaxRecords;
	s.gpuTiming = false;
	ProfileSettings off = NormalizeSettings(s);
	Check(CaptureBytes(off) <= kProfilerBufferLimitBytes, "without GPU timing the capture fits 32 MiB");
	Check(off.maxRecords >= 230000, "and holds about 110 s of events at 32 a frame and 75 Hz");
	s.gpuTiming = true;
	ProfileSettings on = NormalizeSettings(s);
	Check(CaptureBytes(on) <= kProfilerBufferLimitBytes, "with GPU timing the capture fits 32 MiB");
	Check(on.maxRecords <= off.maxRecords, "and GPU timing never buys more events");
	s.maxRecords = kDefaultMaxRecords;
	Check(NormalizeSettings(s).maxRecords == kDefaultMaxRecords, "a budget that fits stays as asked");
}

// The folder a capture is written to. Session ids start at 1 with every
// game, so a folder left by an earlier game (a live session's capture the
// runner does not move) refused the export of 2026-10-24 08:45 outright.
void TestDirectory() {
	using namespace obvr::perf;
	char name[64] = {};
	const CaptureStamp stamp{2026, 11, 29, 21, 38, 7};
	const CaptureStamp noClock{};
	Check(CaptureDirectoryCandidate("C:\\Game\\", 1, stamp, 0, name, sizeof(name)) &&
	          std::strcmp(name, "C:\\Game\\OBVR-performance-1") == 0,
	      "the first try is the session's own name - what a harness run's fresh folder gets, and its tools read");
	// The live game folder keeps every capture: counting on from the name ran
	// out at "-64", and from 2026-11-28 22:05 five sessions lost their first
	// capture ("every free name tried").
	Check(CaptureDirectoryCandidate("C:\\Game\\", 1, stamp, 1, name, sizeof(name)) &&
	          std::strcmp(name, "C:\\Game\\OBVR-performance-2026-11-29_21-38-07-1") == 0,
	      "a taken name sends to one with the time of writing before the capture's number - sortable, as the logs' archive");
	Check(CaptureDirectoryCandidate("", 12, stamp, 1, name, sizeof(name)) &&
	          std::strcmp(name, "OBVR-performance-2026-11-29_21-38-07-12") == 0,
	      "whatever the capture's number, and without a folder in front");
	Check(CaptureDirectoryCandidate("", 2, stamp, 2, name, sizeof(name)) &&
	          std::strcmp(name, "OBVR-performance-2026-11-29_21-38-07-2-2") == 0,
	      "two games writing the same capture in the same second count on from the timed name");
	Check(CaptureDirectoryCandidate("", 2, stamp, 5, name, sizeof(name)) &&
	          std::strcmp(name, "OBVR-performance-2026-11-29_21-38-07-2-5") == 0,
	      "and keep counting");
	Check(CaptureDirectoryCandidate("C:\\Game\\", 1, noClock, 1, name, sizeof(name)) &&
	          std::strcmp(name, "C:\\Game\\OBVR-performance-1-2") == 0,
	      "without a clock the second try counts on from the session's name, as before");
	Check(CaptureDirectoryCandidate("", 1, noClock, 11, name, sizeof(name)) &&
	          std::strcmp(name, "OBVR-performance-1-12") == 0,
	      "and keeps counting");
	char tiny[20] = {};
	Check(!CaptureDirectoryCandidate("C:\\Game\\", 1, stamp, 0, tiny, sizeof(tiny)), "a name that does not fit is refused");
	Check(tiny[0] == '\0', "and left empty");
	Check(CaptureDirectoryCandidate("", 1, stamp, 0, tiny, sizeof(tiny)), "the session's name fits where");
	Check(!CaptureDirectoryCandidate("", 1, stamp, 1, tiny, sizeof(tiny)), "its timed name does not");
	Check(!CaptureDirectoryCandidate("", 1, noClock, 9, tiny, sizeof(tiny)), "nor its counted one");
	Check(!CaptureDirectoryCandidate(nullptr, 1, stamp, 0, name, sizeof(name)), "no folder is no name");
	Check(!CaptureDirectoryCandidate("", 1, stamp, 0, nullptr, 0), "and no room is none");
	// The stamp from the clock's ticks (a FILETIME in local time).
	const CaptureStamp fromTicks = CaptureStampFromFileTime(134404618870000000ull);
	Check(fromTicks.year == 2026 && fromTicks.month == 11 && fromTicks.day == 29 && fromTicks.hour == 21 &&
	          fromTicks.minute == 38 && fromTicks.second == 7,
	      "the clock's ticks give the calendar time of the name");
	Check(CaptureStampFromFileTime(0).year == 0, "no ticks (the clock could not be read) are no stamp");
	Check(NextDirectoryStep(true, false, 0) == DirectoryStep::Write, "a created folder is written");
	Check(NextDirectoryStep(true, false, 5) == DirectoryStep::Write, "on any try");
	Check(NextDirectoryStep(false, true, 0) == DirectoryStep::TryNext, "an existing one sends to the next name");
	Check(NextDirectoryStep(false, true, kMaxDirectoryAttempts - 2) == DirectoryStep::TryNext,
	      "up to the last try");
	Check(NextDirectoryStep(false, true, kMaxDirectoryAttempts - 1) == DirectoryStep::GiveUp,
	      "after the last try the export gives up");
	Check(NextDirectoryStep(false, false, 0) == DirectoryStep::GiveUp,
	      "any other failure (no drive, no rights) gives up at once");
}

// The render sampler's rows belong to the capture they were taken in
// (samples.csv in the capture's folder). Beside OBVR.log they were overwritten
// by every game start: the heavy outdoor sessions of 2026-10-29 and -30 left
// no rows at all.
void TestSamplesPlacement() {
	using namespace obvr::perf;
	std::printf("The sampler's rows\n");
	Check(NextSamplesStep(true, false, false, false) == SamplesStep::Keep,
	      "while a capture runs the rows are kept");
	Check(NextSamplesStep(true, false, true, true) == SamplesStep::Keep, "whatever an earlier writer does");
	Check(NextSamplesStep(false, false, false, true) == SamplesStep::Keep, "no ended capture, nothing to write");
	Check(NextSamplesStep(false, true, true, false) == SamplesStep::Wait,
	      "an ended capture's rows wait for its writer");
	Check(NextSamplesStep(false, true, true, true) == SamplesStep::Wait, "even when an earlier folder is known");
	Check(NextSamplesStep(false, true, false, true) == SamplesStep::WriteInCapture,
	      "the writer done, the rows go into its folder");
	Check(NextSamplesStep(false, true, false, false) == SamplesStep::WriteBesideLog,
	      "a writer that found no folder leaves them beside the log");
	Check(NextSamplesStep(true, true, true, false) == SamplesStep::WriteBesideLog,
	      "a new capture before the old rows found their folder: beside the log, not mixed in");
	Check(NextSamplesStep(true, true, false, true) == SamplesStep::WriteBesideLog,
	      "even with the old folder at hand - the new capture is already sampling");
	char path[64] = {};
	Check(JoinPath("C:\\Game\\OBVR-performance-1", kSamplesFileName, path, sizeof(path)) &&
	          std::strcmp(path, "C:\\Game\\OBVR-performance-1\\samples.csv") == 0,
	      "the rows' file in the capture's folder");
	Check(JoinPath("C:\\Game\\", kSamplesModulesFileName, path, sizeof(path)) &&
	          std::strcmp(path, "C:\\Game\\samples-modules.csv") == 0,
	      "a folder that ends in a separator gets none added");
	Check(JoinPath("", "samples.csv", path, sizeof(path)) && std::strcmp(path, "samples.csv") == 0,
	      "no folder is the bare name");
	char tiny[12] = {};
	Check(!JoinPath("C:\\Game\\OBVR-performance-1", "samples.csv", tiny, sizeof(tiny)),
	      "a path that does not fit is refused");
}

void TestRelightClock() {
	using namespace obvr::perf;
	std::printf("The relight clock\n");
	Check(!RelightTimed(false, false), "no capture, no call clock: the relight is counted, not timed");
	Check(!RelightTimed(true, false), "a capture without the call clock: not timed");
	Check(!RelightTimed(false, true), "the call clock set but no capture running: not timed");
	Check(RelightTimed(true, true), "a capture with the call clock: timed");
	Check(std::strcmp(EventTypeName(EventType::Relight), "relight") == 0, "its event is named relight");
	Check(std::strcmp(EventTypeName(EventType::LogWrite), "log_write") == 0,
	      "OBVR.log's lines of a frame are named log_write");
	Check(std::strcmp(EventTypeName(EventType::LogDebugString), "log_debug_string") == 0,
	      "their OutputDebugStringA share is named log_debug_string");
	Check(std::strcmp(EventTypeName(EventType::MirrorPass), "mirror_pass") == 0,
	      "the mirror's world render (render/MirrorGlassPass.cpp) is named mirror_pass");
	Check(std::strcmp(EventTypeName(EventType::PictureBlack), "picture_black") == 0,
	      "a fresh pair blacked out for the view's fade is named picture_black");
	Check(std::strcmp(EventTypeName(EventType::PictureShade), "picture_shade") == 0,
	      "a fresh pair darkened or shaded is named picture_shade");
}

void TestRing() {
	using namespace obvr::perf;
	std::printf("The ring\n");
	ProfileSettings s{};
	Check(!s.ring && s.ringSeconds == kDefaultRingSeconds,
	      "a capture is the window unless the ring is asked for (scenarios that set a window keep it)");
	s.ring = true;
	s.ringSeconds = 1;
	Check(NormalizeSettings(s).ringSeconds == kMinRingSeconds, "too short a ring takes the minimum");
	s.ringSeconds = 99999;
	Check(NormalizeSettings(s).ringSeconds == kMaxRingSeconds, "too long a ring takes the maximum");
	s.ringSeconds = 120;
	s.maxRecords = 1024;
	const ProfileSettings n = NormalizeSettings(s);
	Check(n.maxRecords == RingEventCapacity(120) || CaptureBytes(n) <= kProfilerBufferLimitBytes,
	      "a ring sizes its events from its seconds, not MaxRecords");
	Check(n.maxRecords >= 200000, "120 s at the measured 2150 events a second fit (Windows, 2026-11-12)");
	Check(CaptureBytes(n) <= kProfilerBufferLimitBytes, "the ring stays inside the 32 MiB budget");
	Check(RingEventCapacity(10) == 10 * kRingEventsPerSecond, "ten seconds: ten seconds of events");
	Check(RingEventCapacity(300) == kMaxMaxRecords, "five minutes: capped at the largest table");
	ProfileSettings w{};
	w.ring = false;
	w.maxRecords = 4096;
	Check(NormalizeSettings(w).maxRecords == 4096, "the window keeps its MaxRecords");

	// Filling and wrapping, capacity 4.
	Check(RingStoredCount(0, 4) == 0 && RingStoredCount(3, 4) == 3 && RingStoredCount(9, 4) == 4,
	      "stored: what was written, up to the capacity");
	Check(RingSlot(0, 4) == 0 && RingSlot(3, 4) == 3 && RingSlot(4, 4) == 0 && RingSlot(9, 4) == 1,
	      "the next record goes to written modulo capacity");
	Check(RingOrderedSlot(3, 4, 0) == 0 && RingOrderedSlot(3, 4, 2) == 2, "partly filled: the order is the slots'");
	// Written 0..9 into 4 slots: slots hold 8,9,6,7; oldest is 6 at slot 2.
	Check(RingOrderedSlot(10, 4, 0) == 2 && RingOrderedSlot(10, 4, 1) == 3 && RingOrderedSlot(10, 4, 2) == 0 &&
	          RingOrderedSlot(10, 4, 3) == 1,
	      "wrapped: oldest first, from the slot after the newest");
	Check(RingOrderedSlot(8, 4, 0) == 0 && RingOrderedSlot(8, 4, 3) == 3, "wrapped exactly twice: from slot 0");
	Check(RingOrderedSlot(5, 0, 0) == 0 && RingStoredCount(5, 0) == 0, "no capacity: nothing stored");

	// The time window at the export.
	Check(RingCutoffTick(1000 + 120 * 10, 120, 10) == 1000, "the cutoff is the ring's seconds before the end");
	Check(RingCutoffTick(500, 120, 10) == 0, "an end sooner than the seconds: nothing cut");
	Check(RingCutoffTick(5000, 120, 0) == 0, "no frequency: nothing cut");

	// Saving on request.
	Check(NextSaveStep(false, true, false) == SaveStep::Ignore, "no request: nothing");
	Check(NextSaveStep(true, true, false) == SaveStep::Save, "a request while recording: saved");
	Check(NextSaveStep(true, false, true) == SaveStep::Busy, "a request while the last save writes: busy, not lost silently");
	Check(NextSaveStep(true, false, false) == SaveStep::Ignore, "a request with nothing recording: nothing to save");
	// The ring starts again after a save.
	Check(RingRestartDue(true, true, false, false, false, false), "a ring, on, saved and written: it records again");
	Check(!RingRestartDue(true, true, false, true, false, false), "while the save writes: wait");
	Check(!RingRestartDue(false, true, false, false, false, false), "the window: one capture, no restart");
	Check(!RingRestartDue(true, false, false, false, false, false), "switched off: no restart");
	Check(!RingRestartDue(true, true, true, false, false, false), "already recording: no restart");
	Check(!RingRestartDue(true, true, false, false, true, false), "after a crash save: never again");
	Check(!RingRestartDue(true, true, false, false, false, true),
	      "the sampler's rows of the saved stretch not written yet: wait for them");
	Check(!RingRestartDue(false, true, false, false, false, true), "the window with rows waiting: no restart either");

	// The sampler's rows as a ring, cut to the export's window: the first
	// kept row, oldest first.
	const UInt64 plain[4] = {10, 20, 30, 0};  // three written into four slots
	auto plainTick = [&plain](UInt32 slot) { return plain[slot]; };
	Check(RingFirstKept(3, 4, 0, plainTick) == 0, "no cutoff: every row kept");
	Check(RingFirstKept(3, 4, 5, plainTick) == 0, "a cutoff before the oldest: every row kept");
	Check(RingFirstKept(3, 4, 20, plainTick) == 1, "a cutoff on a row's tick: kept from that row");
	Check(RingFirstKept(3, 4, 21, plainTick) == 2, "a cutoff between two rows: from the later one");
	Check(RingFirstKept(3, 4, 31, plainTick) == 3, "a cutoff after the newest: none kept (the stored count)");
	// Written ticks 10..100 into 4 slots: slots hold 90,100,70,80.
	const UInt64 wrapped[4] = {90, 100, 70, 80};
	auto wrappedTick = [&wrapped](UInt32 slot) { return wrapped[slot]; };
	Check(RingFirstKept(10, 4, 0, wrappedTick) == 0, "wrapped, no cutoff: from the oldest");
	Check(RingFirstKept(10, 4, 85, wrappedTick) == 2, "wrapped: the order is oldest first, across the wrap");
	Check(RingFirstKept(10, 4, 100, wrappedTick) == 3, "wrapped: the newest alone");
	Check(RingFirstKept(10, 4, 101, wrappedTick) == 4, "wrapped, all older: none kept");
	Check(RingFirstKept(0, 4, 50, plainTick) == 0, "nothing written: nothing to keep");
	Check(RingFirstKept(5, 0, 50, plainTick) == 0, "no capacity: nothing to keep");
}

int main() {
	TestSettings();
	TestTime();
	TestStartDelay();
	TestPercentiles();
	TestCompositorTiming();
	TestBudget();
	TestDirectory();
	TestSamplesPlacement();
	TestRelightClock();
	TestRing();
	return failures == 0 ? 0 : 1;
}
