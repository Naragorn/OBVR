// Checks the right stick's smooth turn as a speed in time (vr/StickTurnLogic.h).

#include <cmath>
#include <cstdio>
#include <limits>

#include "vr/StickTurnLogic.h"

using namespace obvr::vr;

namespace {

int g_failures = 0;

void Check(bool condition, const char* what) {
	std::printf("  %s  %s\n", condition ? "ok  " : "FAIL", what);
	if (!condition) {
		++g_failures;
	}
}

// Pixels sent over a second of frames at hz.
int PixelsInASecond(float stick, float speed, float hz) {
	StickTurnState s;
	int total = 0;
	const int frames = static_cast<int>(hz);
	for (int i = 0; i < frames; ++i) {
		total += StepStickTurn(s, stick, speed, 1.0f / hz);
	}
	return total;
}

void TestRates() {
	std::printf("Same speed in time at any frame rate\n");
	StickTurnState s;
	Check(StepStickTurn(s, 1.0f, 40.0f, 1.0f / 90.0f) == 40, "90 Hz, full push, TurnSpeed 40: 40 pixels a frame, as before");
	const int at90 = PixelsInASecond(1.0f, 40.0f, 90.0f);
	const int at45 = PixelsInASecond(1.0f, 40.0f, 45.0f);
	const int at144 = PixelsInASecond(1.0f, 40.0f, 144.0f);
	Check(at90 >= 3598 && at90 <= 3600, "90 Hz: 3600 pixels a second");
	Check(at45 >= 3598 && at45 <= 3600, "45 Hz (half rate): the same 3600 pixels a second");
	Check(at144 >= 3598 && at144 <= 3600, "144 Hz: the same 3600 pixels a second");
	StickTurnState h;
	Check(StepStickTurn(h, 1.0f, 40.0f, 1.0f / 45.0f) == 80, "45 Hz: 80 pixels a frame (twice the frame, twice the turn)");
}

void TestRemainder() {
	std::printf("Remainders\n");
	StickTurnState s;
	const int first = StepStickTurn(s, 1.0f, 1.0f, 1.0f / 360.0f);  // 0.25 px
	Check(first == 0 && std::fabs(s.remainder - 0.25f) < 1e-5f, "a quarter pixel is kept, not rounded away");
	int total = first;
	for (int i = 1; i < 360; ++i) {
		total += StepStickTurn(s, 1.0f, 1.0f, 1.0f / 360.0f);
	}
	Check(total >= 89 && total <= 90, "a slow turn at 360 Hz still adds up to 90 pixels a second");
	StickTurnState n;
	int neg = 0;
	for (int i = 0; i < 360; ++i) {
		neg += StepStickTurn(n, -1.0f, 1.0f, 1.0f / 360.0f);
	}
	Check(neg <= -89 && neg >= -90, "the other direction carries its remainder the same way");
	StepStickTurn(s, 1.0f, 1.0f, 1.0f / 360.0f);
	StepStickTurn(s, 0.0f, 1.0f, 1.0f / 360.0f);
	Check(s.remainder == 0.0f, "the stick let go: the remainder is cleared");
}

void TestStick() {
	std::printf("Dead zone, partial push, direction\n");
	StickTurnState s;
	Check(StepStickTurn(s, 0.1f, 40.0f, 1.0f / 90.0f) == 0, "at the dead zone's edge: no turn");
	Check(StepStickTurn(s, -0.05f, 40.0f, 1.0f / 90.0f) == 0, "inside the dead zone: no turn");
	Check(StepStickTurn(s, 0.5f, 40.0f, 1.0f / 90.0f) == 20, "half push: half the pixels");
	Check(StepStickTurn(s, -1.0f, 40.0f, 1.0f / 90.0f) == -40, "left: negative pixels");
	Check(StepStickTurn(s, 1.0f, 40.0f, 1.0f / 90.0f) == 40, "right: positive pixels");
	Check(StepStickTurn(s, 1.0f, 0.0f, 1.0f / 90.0f) == 0, "speed 0: no turn");
}

void TestHitch() {
	std::printf("Hitches and bad frame times\n");
	StickTurnState s;
	Check(StepStickTurn(s, 1.0f, 40.0f, 0.25f) == 360, "a 0.25 s hitch counts as 0.1 s: 360 pixels, not 900");
	StickTurnState t;
	Check(StepStickTurn(t, 1.0f, 40.0f, 5.0f) == 360, "a 5 s frame is clamped the same");
	StickTurnState z;
	Check(StepStickTurn(z, 1.0f, 40.0f, 0.0f) == 0, "zero frame time: no turn");
	Check(StepStickTurn(z, 1.0f, 40.0f, -0.01f) == 0, "negative frame time: no turn");
	Check(StepStickTurn(z, 1.0f, 40.0f, std::numeric_limits<float>::quiet_NaN()) == 0, "NaN frame time: no turn");
	Check(StepStickTurn(z, 1.0f, 40.0f, std::numeric_limits<float>::infinity()) == 0, "infinite frame time: no turn");
}

}  // namespace

int main() {
	TestRates();
	TestRemainder();
	TestStick();
	TestHitch();
	std::printf(g_failures == 0 ? "ALL OK\n" : "%d FAILED\n", g_failures);
	return g_failures == 0 ? 0 : 1;
}
