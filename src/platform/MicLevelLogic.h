#pragma once

// The microphone's side of the mouth in the mirror (platform/MicLevel.cpp,
// docs/mirror-spec.md 19): what the device's sample format is, how loud a
// block of its samples is, when the microphone is kept open and how long a
// failed opening waits before the next try.
//
// Pure, over plain values. mic_level_test covers every flow.

#include <cmath>
#include <cstdint>
#include <cstring>

namespace obvr::platform {

enum class MicSampleKind : std::uint8_t { Unknown, Float32, Pcm16, Pcm24, Pcm32 };

inline const char* MicSampleKindName(MicSampleKind k) {
	switch (k) {
	case MicSampleKind::Float32: return "float";
	case MicSampleKind::Pcm16: return "16 bit";
	case MicSampleKind::Pcm24: return "24 bit";
	case MicSampleKind::Pcm32: return "32 bit";
	case MicSampleKind::Unknown: break;
	}
	return "unknown";
}

struct MicFormat {
	MicSampleKind kind = MicSampleKind::Unknown;
	std::uint32_t channels = 0;
	std::uint32_t rate = 0;        // frames a second
	std::uint32_t blockAlign = 0;  // bytes a frame
};

inline std::uint32_t MicBytesPerSample(MicSampleKind k) {
	switch (k) {
	case MicSampleKind::Pcm16: return 2;
	case MicSampleKind::Pcm24: return 3;
	case MicSampleKind::Float32:
	case MicSampleKind::Pcm32: return 4;
	case MicSampleKind::Unknown: break;
	}
	return 0;
}

// The tags and sub formats of mmreg.h / ksmedia.h: WAVE_FORMAT_PCM 1,
// WAVE_FORMAT_IEEE_FLOAT 3, WAVE_FORMAT_EXTENSIBLE 0xFFFE whose sub format
// GUID is {0000000X-0000-0010-8000-00AA00389B71} with X the same 1 or 3.
inline constexpr std::uint16_t kWaveFormatPcm = 1;
inline constexpr std::uint16_t kWaveFormatFloat = 3;
inline constexpr std::uint16_t kWaveFormatExtensible = 0xFFFE;
inline constexpr std::uint8_t kWaveSubFormatTail[12] = {0x00, 0x00, 0x10, 0x00, 0x80, 0x00,
                                                        0x00, 0xAA, 0x00, 0x38, 0x9B, 0x71};

// A WAVEFORMATEX, or WAVEFORMATEXTENSIBLE, read from its bytes as the device
// hands it (GetMixFormat): the tag at 0, the channels at 2, the rate at 4,
// the block's bytes at 12, the bits at 14, the extra size at 16, and for the
// extensible one the valid bits at 18 and the sub format at 24. Anything
// else, or a format cut short, is Unknown.
inline MicFormat ReadMicFormat(const std::uint8_t* bytes, std::uint32_t size) {
	MicFormat f;
	if (bytes == nullptr || size < 16) {
		return f;
	}
	std::uint16_t tag = 0;
	std::uint16_t channels = 0;
	std::uint16_t blockAlign = 0;
	std::uint16_t bits = 0;
	std::memcpy(&tag, bytes + 0, 2);
	std::memcpy(&channels, bytes + 2, 2);
	std::memcpy(&f.rate, bytes + 4, 4);
	std::memcpy(&blockAlign, bytes + 12, 2);
	std::memcpy(&bits, bytes + 14, 2);
	f.channels = channels;
	f.blockAlign = blockAlign;
	if (tag == kWaveFormatExtensible) {
		std::uint16_t extra = 0;
		if (size < 40) {
			return f;
		}
		std::memcpy(&extra, bytes + 16, 2);
		if (extra < 22 || std::memcmp(bytes + 28, kWaveSubFormatTail, sizeof(kWaveSubFormatTail)) != 0) {
			return f;
		}
		std::uint32_t sub = 0;
		std::memcpy(&sub, bytes + 24, 4);
		tag = sub == kWaveFormatPcm ? kWaveFormatPcm : (sub == kWaveFormatFloat ? kWaveFormatFloat : 0);
	}
	if (tag == kWaveFormatFloat && bits == 32) {
		f.kind = MicSampleKind::Float32;
	} else if (tag == kWaveFormatPcm) {
		f.kind = bits == 16 ? MicSampleKind::Pcm16
		       : bits == 24 ? MicSampleKind::Pcm24
		       : bits == 32 ? MicSampleKind::Pcm32
		                    : MicSampleKind::Unknown;
	}
	return f;
}

// A format the level can be read from: a known kind, one to 32 channels, a
// rate a microphone has, and frames laid out sample after sample.
inline bool MicFormatUsable(const MicFormat& f) {
	return f.kind != MicSampleKind::Unknown && f.channels >= 1 && f.channels <= 32 && f.rate >= 8000 &&
	       f.rate <= 384000 && f.blockAlign == f.channels * MicBytesPerSample(f.kind);
}

// One sample as -1 to 1 (a float device may go over).
inline float MicSample(const std::uint8_t* at, MicSampleKind kind) {
	switch (kind) {
	case MicSampleKind::Float32: {
		float v = 0.0f;
		std::memcpy(&v, at, 4);
		return v == v ? v : 0.0f;
	}
	case MicSampleKind::Pcm16: {
		std::int16_t v = 0;
		std::memcpy(&v, at, 2);
		return static_cast<float>(v) / 32768.0f;
	}
	case MicSampleKind::Pcm24: {
		const std::int32_t v = static_cast<std::int32_t>(static_cast<std::uint32_t>(at[0]) << 8 |
		                                                 static_cast<std::uint32_t>(at[1]) << 16 |
		                                                 static_cast<std::uint32_t>(at[2]) << 24) >>
		                       8;
		return static_cast<float>(v) / 8388608.0f;
	}
	case MicSampleKind::Pcm32: {
		std::int32_t v = 0;
		std::memcpy(&v, at, 4);
		return static_cast<float>(static_cast<double>(v) / 2147483648.0);
	}
	case MicSampleKind::Unknown: break;
	}
	return 0.0f;
}

// The level of a block, dB below full scale: the mean power of every sample
// of every channel. A block the device marks silent, an empty one, one of an
// unusable format or all zeros is silence (-120 dB).
inline float MicBlockLevelDb(const std::uint8_t* data, std::uint32_t frames, const MicFormat& f, bool silent) {
	constexpr float kSilence = -120.0f;
	if (silent || data == nullptr || frames == 0 || !MicFormatUsable(f)) {
		return kSilence;
	}
	const std::uint32_t step = MicBytesPerSample(f.kind);
	const std::uint32_t samples = frames * f.channels;
	double sum = 0.0;
	for (std::uint32_t i = 0; i < samples; ++i) {
		const double v = MicSample(data + i * step, f.kind);
		sum += v * v;
	}
	const double mean = sum / static_cast<double>(samples);
	if (!(mean > 1.0e-12)) {
		return kSilence;
	}
	const float db = static_cast<float>(10.0 * std::log10(mean));
	return db > kSilence ? db : kSilence;
}

// The microphone kept open a while after the last frame that wanted it: a
// glance away from the mirror and back, or a turn of the page, does not
// close the device and open it again (each opening lights the system's
// microphone mark and costs the device's start).
struct MicWantState {
	bool open = false;
	float sinceWanted = 0.0f;
};

inline bool StepMicWant(MicWantState& s, bool wanted, float seconds, float lingerSeconds) {
	if (wanted) {
		s.open = true;
		s.sinceWanted = 0.0f;
		return true;
	}
	if (!s.open) {
		return false;
	}
	s.sinceWanted += seconds > 0.0f ? seconds : 0.0f;
	if (!(s.sinceWanted < lingerSeconds)) {
		s.open = false;
		s.sinceWanted = 0.0f;
	}
	return s.open;
}

// How long a failed opening waits before the next try, by the failures in a
// row: no microphone plugged in is tried again, but seldom.
inline std::uint32_t MicRetryMs(std::uint32_t failuresInRow) {
	if (failuresInRow <= 1) {
		return 1000;
	}
	if (failuresInRow == 2) {
		return 2000;
	}
	return failuresInRow == 3 ? 5000 : 10000;
}

}  // namespace obvr::platform
