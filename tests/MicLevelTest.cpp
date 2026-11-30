// Checks the microphone's side of the mouth in the mirror
// (platform/MicLevelLogic.h, docs/mirror-spec.md 16): the device's format
// read from its bytes (plain and extensible, float and 16, 24 and 32 bit,
// every refusal), a block's level for each kind, the silent and unusable
// blocks, the microphone kept open a while after the mirror, and the waits
// between failed openings.

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <vector>

#include "platform/MicLevelLogic.h"

using namespace obvr::platform;

namespace {

int g_failures = 0;

void Check(bool condition, const char* what) {
	std::printf("  %s  %s\n", condition ? "ok  " : "FAIL", what);
	if (!condition) {
		++g_failures;
	}
}

bool Near(float a, float b, float tolerance) { return std::fabs(a - b) <= tolerance; }

void Put16(std::vector<std::uint8_t>& b, std::uint32_t at, std::uint16_t v) { std::memcpy(b.data() + at, &v, 2); }
void Put32(std::vector<std::uint8_t>& b, std::uint32_t at, std::uint32_t v) { std::memcpy(b.data() + at, &v, 4); }

// A WAVEFORMATEX's 18 bytes.
std::vector<std::uint8_t> Plain(std::uint16_t tag, std::uint16_t channels, std::uint32_t rate, std::uint16_t bits) {
	std::vector<std::uint8_t> b(18, 0);
	const std::uint16_t align = static_cast<std::uint16_t>(channels * bits / 8);
	Put16(b, 0, tag);
	Put16(b, 2, channels);
	Put32(b, 4, rate);
	Put32(b, 8, rate * align);
	Put16(b, 12, align);
	Put16(b, 14, bits);
	Put16(b, 16, 0);
	return b;
}

// A WAVEFORMATEXTENSIBLE's 40 bytes with the sub format {0000000X-0000-0010-8000-00AA00389B71}.
std::vector<std::uint8_t> Extensible(std::uint32_t sub, std::uint16_t channels, std::uint32_t rate,
                                     std::uint16_t bits, std::uint16_t validBits) {
	std::vector<std::uint8_t> b = Plain(kWaveFormatExtensible, channels, rate, bits);
	b.resize(40, 0);
	Put16(b, 16, 22);
	Put16(b, 18, validBits);
	Put32(b, 20, 3);  // the channel mask
	Put32(b, 24, sub);
	std::memcpy(b.data() + 28, kWaveSubFormatTail, sizeof(kWaveSubFormatTail));
	return b;
}

void TestPlainFormats() {
	std::printf("Plain formats\n");
	std::vector<std::uint8_t> f = Plain(kWaveFormatFloat, 2, 48000, 32);
	MicFormat m = ReadMicFormat(f.data(), static_cast<std::uint32_t>(f.size()));
	Check(m.kind == MicSampleKind::Float32 && m.channels == 2 && m.rate == 48000 && m.blockAlign == 8,
	      "float, two channels, 48 kHz");
	Check(MicFormatUsable(m), "usable");
	f = Plain(kWaveFormatPcm, 1, 44100, 16);
	m = ReadMicFormat(f.data(), static_cast<std::uint32_t>(f.size()));
	Check(m.kind == MicSampleKind::Pcm16 && m.channels == 1 && m.blockAlign == 2 && MicFormatUsable(m), "16 bit mono");
	f = Plain(kWaveFormatPcm, 2, 48000, 24);
	Check(ReadMicFormat(f.data(), 18).kind == MicSampleKind::Pcm24, "24 bit");
	f = Plain(kWaveFormatPcm, 2, 48000, 32);
	Check(ReadMicFormat(f.data(), 18).kind == MicSampleKind::Pcm32, "32 bit");
	f = Plain(kWaveFormatPcm, 1, 8000, 8);
	Check(ReadMicFormat(f.data(), 18).kind == MicSampleKind::Unknown, "8 bit: unknown");
	f = Plain(kWaveFormatFloat, 1, 48000, 64);
	Check(ReadMicFormat(f.data(), 18).kind == MicSampleKind::Unknown, "64 bit float: unknown");
	f = Plain(0x0055, 1, 48000, 16);  // MPEG layer 3
	Check(ReadMicFormat(f.data(), 18).kind == MicSampleKind::Unknown, "another tag: unknown");
}

void TestExtensibleFormats() {
	std::printf("Extensible formats\n");
	std::vector<std::uint8_t> f = Extensible(kWaveFormatFloat, 2, 48000, 32, 32);
	MicFormat m = ReadMicFormat(f.data(), static_cast<std::uint32_t>(f.size()));
	Check(m.kind == MicSampleKind::Float32 && m.channels == 2 && MicFormatUsable(m), "float sub format");
	f = Extensible(kWaveFormatPcm, 1, 16000, 16, 16);
	Check(ReadMicFormat(f.data(), 40).kind == MicSampleKind::Pcm16, "PCM sub format, 16 bit");
	f = Extensible(kWaveFormatPcm, 2, 96000, 32, 24);
	Check(ReadMicFormat(f.data(), 40).kind == MicSampleKind::Pcm32, "24 valid bits in 32: read as 32 bit");
	f = Extensible(7, 2, 48000, 16, 16);
	Check(ReadMicFormat(f.data(), 40).kind == MicSampleKind::Unknown, "another sub format: unknown");
	f = Extensible(kWaveFormatFloat, 2, 48000, 32, 32);
	f[35] ^= 0xFF;
	Check(ReadMicFormat(f.data(), 40).kind == MicSampleKind::Unknown, "a sub format GUID of another family: unknown");
	f = Extensible(kWaveFormatFloat, 2, 48000, 32, 32);
	Put16(f, 16, 10);
	Check(ReadMicFormat(f.data(), 40).kind == MicSampleKind::Unknown, "extra bytes too few: unknown");
	f = Extensible(kWaveFormatFloat, 2, 48000, 32, 32);
	Check(ReadMicFormat(f.data(), 30).kind == MicSampleKind::Unknown, "cut short: unknown");
}

void TestFormatRefusals() {
	std::printf("Formats that cannot be read\n");
	Check(ReadMicFormat(nullptr, 40).kind == MicSampleKind::Unknown, "no bytes");
	std::vector<std::uint8_t> f = Plain(kWaveFormatPcm, 1, 48000, 16);
	Check(ReadMicFormat(f.data(), 15).kind == MicSampleKind::Unknown, "fewer than 16 bytes");
	MicFormat m;
	m.kind = MicSampleKind::Pcm16;
	m.channels = 2;
	m.rate = 48000;
	m.blockAlign = 4;
	Check(MicFormatUsable(m), "a good one");
	MicFormat bad = m;
	bad.blockAlign = 6;
	Check(!MicFormatUsable(bad), "frames not sample after sample");
	bad = m;
	bad.channels = 0;
	Check(!MicFormatUsable(bad), "no channels");
	bad = m;
	bad.channels = 33;
	bad.blockAlign = 66;
	Check(!MicFormatUsable(bad), "more than 32 channels");
	bad = m;
	bad.rate = 4000;
	Check(!MicFormatUsable(bad), "a rate below 8 kHz");
	bad = m;
	bad.rate = 768000;
	Check(!MicFormatUsable(bad), "a rate above 384 kHz");
	bad = m;
	bad.kind = MicSampleKind::Unknown;
	Check(!MicFormatUsable(bad), "an unknown kind");
	Check(MicSampleKindName(MicSampleKind::Pcm24)[0] != 0 && MicSampleKindName(MicSampleKind::Unknown)[0] != 0,
	      "every kind has a name");
}

MicFormat FormatOf(MicSampleKind kind, std::uint32_t channels) {
	MicFormat f;
	f.kind = kind;
	f.channels = channels;
	f.rate = 48000;
	f.blockAlign = channels * MicBytesPerSample(kind);
	return f;
}

void TestBlockLevels() {
	std::printf("A block's level\n");
	// A full-scale square wave has a mean power of 1: 0 dB. Half scale: -6.02 dB.
	std::vector<float> floats = {0.5f, -0.5f, 0.5f, -0.5f};
	MicFormat f = FormatOf(MicSampleKind::Float32, 2);
	Check(Near(MicBlockLevelDb(reinterpret_cast<const std::uint8_t*>(floats.data()), 2, f, false), -6.0206f, 1e-3f),
	      "float, half scale: -6 dB");
	std::vector<std::int16_t> shorts = {16384, -16384};
	f = FormatOf(MicSampleKind::Pcm16, 1);
	Check(Near(MicBlockLevelDb(reinterpret_cast<const std::uint8_t*>(shorts.data()), 2, f, false), -6.0206f, 1e-3f),
	      "16 bit, half scale: -6 dB");
	std::vector<std::uint8_t> threes = {0x00, 0x00, 0x40, 0x00, 0x00, 0xC0};  // +0x400000 and -0x400000
	f = FormatOf(MicSampleKind::Pcm24, 1);
	Check(Near(MicBlockLevelDb(threes.data(), 2, f, false), -6.0206f, 1e-3f), "24 bit, half scale, signs read: -6 dB");
	std::vector<std::int32_t> longs = {0x40000000, -0x40000000};
	f = FormatOf(MicSampleKind::Pcm32, 1);
	Check(Near(MicBlockLevelDb(reinterpret_cast<const std::uint8_t*>(longs.data()), 2, f, false), -6.0206f, 1e-3f),
	      "32 bit, half scale: -6 dB");
	std::vector<std::int16_t> quiet = {33, -33, 33, -33};  // 0.001 of full scale: -60 dB
	f = FormatOf(MicSampleKind::Pcm16, 1);
	Check(Near(MicBlockLevelDb(reinterpret_cast<const std::uint8_t*>(quiet.data()), 4, f, false), -59.92f, 0.05f),
	      "a quiet room, -60 dB");
	std::vector<float> loud = {2.0f, -2.0f};
	f = FormatOf(MicSampleKind::Float32, 1);
	Check(Near(MicBlockLevelDb(reinterpret_cast<const std::uint8_t*>(loud.data()), 2, f, false), 6.0206f, 1e-3f),
	      "a float device over full scale: over 0 dB, as it is");
	std::vector<float> nan = {std::nanf(""), 0.5f};
	Check(Near(MicBlockLevelDb(reinterpret_cast<const std::uint8_t*>(nan.data()), 2, f, false), -9.031f, 1e-3f),
	      "a sample that is not a number counts as zero");
}

void TestSilentBlocks() {
	std::printf("Silent and unreadable blocks\n");
	std::vector<std::int16_t> zeros(64, 0);
	std::vector<std::int16_t> some(64, 1000);
	const MicFormat f = FormatOf(MicSampleKind::Pcm16, 1);
	const auto* z = reinterpret_cast<const std::uint8_t*>(zeros.data());
	const auto* s = reinterpret_cast<const std::uint8_t*>(some.data());
	Check(MicBlockLevelDb(z, 64, f, false) == -120.0f, "all zeros: silence");
	Check(MicBlockLevelDb(s, 64, f, true) == -120.0f, "marked silent by the device: silence");
	Check(MicBlockLevelDb(nullptr, 64, f, false) == -120.0f, "no data: silence");
	Check(MicBlockLevelDb(s, 0, f, false) == -120.0f, "no frames: silence");
	Check(MicBlockLevelDb(s, 64, FormatOf(MicSampleKind::Unknown, 1), false) == -120.0f, "an unknown format: silence");
	Check(MicBlockLevelDb(s, 64, f, false) > -31.0f, "the same block not marked: its level");
}

void TestWantLinger() {
	std::printf("The microphone kept open a while after the mirror\n");
	MicWantState s;
	Check(!StepMicWant(s, false, 0.01f, 5.0f), "never wanted: closed");
	Check(StepMicWant(s, true, 0.01f, 5.0f), "wanted: open");
	Check(StepMicWant(s, false, 4.9f, 5.0f), "4.9 s after: still open");
	Check(StepMicWant(s, true, 0.01f, 5.0f) && s.sinceWanted == 0.0f, "wanted again: the wait starts over");
	Check(StepMicWant(s, false, 3.0f, 5.0f), "3 s after");
	Check(!StepMicWant(s, false, 2.0f, 5.0f), "5 s after: closed");
	Check(!StepMicWant(s, false, 1.0f, 5.0f), "and stays closed");
	MicWantState n;
	StepMicWant(n, true, 0.01f, 5.0f);
	Check(StepMicWant(n, false, -3.0f, 5.0f) && n.sinceWanted == 0.0f, "a negative step counts nothing");
	MicWantState at;
	StepMicWant(at, true, 0.01f, 0.0f);
	Check(!StepMicWant(at, false, 0.0f, 0.0f), "no linger: closed with the first frame not wanted");
}

void TestRetry() {
	std::printf("The wait between failed openings\n");
	Check(MicRetryMs(0) == 1000 && MicRetryMs(1) == 1000, "the first: a second");
	Check(MicRetryMs(2) == 2000, "the second: two");
	Check(MicRetryMs(3) == 5000, "the third: five");
	Check(MicRetryMs(4) == 10000 && MicRetryMs(400) == 10000, "after: ten, and no longer");
}

}  // namespace

int main() {
	TestPlainFormats();
	TestExtensibleFormats();
	TestFormatRefusals();
	TestBlockLevels();
	TestSilentBlocks();
	TestWantLinger();
	TestRetry();
	if (g_failures > 0) {
		std::printf("%d failing check(s)\n", g_failures);
		return 1;
	}
	std::printf("all checks passed\n");
	return 0;
}
