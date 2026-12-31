#pragma once

#include "core/Types.h"

// The news a player is told once in the main menu: news.txt at the top of the
// repository's branch main, written by hand (docs/news.md):
//
//   OBVR news 3
//   OBVR has a Discord now!
//
//   You can find the link on Nexus Mods and GitHub.
//
// The first line keeps anything else a server could answer out of the game;
// its number is what a player has seen. The same rules as OBNG's
// (plugin/src/NewsLogic.h there). Pure, covered by news_notice_test: the
// request is platform/UpdateFetch, the message box game/NewsNotice.cpp.
namespace obvr::news {

// The game's message box grows with its text; one this long still fits.
inline constexpr UInt32 kMostText = 600;

struct News {
	UInt32 number = 0;  // from 1; 0 for none
	char text[kMostText + 1] = {};
};

inline bool IsSpace(char c) { return c == ' ' || c == '\t' || c == '\r' || c == '\n'; }

// One character of the file as the box can show it, '\0' for none. The game's
// fonts know no UTF-8: a character outside ASCII becomes one question mark.
inline char Plain(char c) {
	const auto byte = static_cast<unsigned char>(c);
	if (byte >= 0xC0) {
		return '?';
	}
	if (c == '\t') {
		return ' ';
	}
	return c == '\n' || (byte >= 0x20 && byte < 0x7F) ? c : '\0';
}

// None: no file or an emptied one, which is no mistake.
enum class Reading : UInt8 { None, Unreadable, News };

inline Reading Read(const char* file, UInt32 length, News& out) {
	out = News{};
	if (file == nullptr) {
		return Reading::None;
	}
	UInt32 at = length >= 3 && file[0] == '\xEF' && file[1] == '\xBB' && file[2] == '\xBF' ? 3 : 0;
	while (length > at && IsSpace(file[length - 1])) {
		--length;
	}
	if (length == at) {
		return Reading::None;
	}
	for (const char* head = "OBVR news "; *head != '\0'; ++head, ++at) {
		if (at >= length || file[at] != *head) {
			return Reading::Unreadable;
		}
	}
	UInt32 number = 0;
	for (UInt32 digits = 0; at < length && file[at] >= '0' && file[at] <= '9'; ++at) {
		if (++digits > 9) {
			return Reading::Unreadable;
		}
		number = number * 10u + static_cast<UInt32>(file[at] - '0');
	}
	for (; at < length && file[at] != '\n'; ++at) {
		if (!IsSpace(file[at])) {
			return Reading::Unreadable;
		}
	}
	while (at < length && IsSpace(file[at])) {
		++at;
	}
	UInt32 written = 0;
	for (; at < length; ++at) {
		const char c = Plain(file[at]);
		if (c == '\0') {
			continue;
		}
		if (written == kMostText) {  // one too many: the end says so
			written -= 3;
			while (written > 0 && IsSpace(out.text[written - 1])) {
				--written;
			}
			for (UInt32 dots = 0; dots < 3; ++dots) {
				out.text[written++] = '.';
			}
			break;
		}
		out.text[written++] = c;
	}
	out.text[written] = '\0';
	if (number == 0 || written == 0) {
		out = News{};
		return Reading::Unreadable;
	}
	out.number = number;
	return Reading::News;
}

// What OBVR_News.ini keeps: the last news the player closed, and one that an
// update notice went ahead of.
struct Seen {
	UInt32 closed = 0;
	UInt32 waiting = 0;
};

enum class Box : UInt8 { None, Update, News };

// One of the two a start. The update goes first, but only once ahead of the
// same news: a player who stays on an old version is told of the update at
// every start and would never get to the news.
inline Box Choose(bool update, UInt32 news, const Seen& seen) {
	const bool fresh = news > seen.closed;
	if (update && !(fresh && seen.waiting == news)) {
		return Box::Update;
	}
	return fresh ? Box::News : Box::None;
}

// The box waits until the main menu has been in front, with nothing of OBVR's
// under way, for a moment: the start's guide and the self-check go first.
inline constexpr UInt32 kSettleFrames = 60;

class Opening {
public:
	// Every frame while there is news to tell; true at the one that opens it.
	bool Step(bool mainMenuFree) {
		if (opened_) {
			return false;
		}
		settled_ = mainMenuFree ? settled_ + 1 : 0;
		opened_ = settled_ >= kSettleFrames;
		return opened_;
	}

private:
	UInt32 settled_ = 0;
	bool opened_ = false;
};

}  // namespace obvr::news
