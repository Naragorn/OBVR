// Checks what the news in the main menu decide: reading news.txt, which box a
// start shows, and when it opens.

#include <cstdio>
#include <cstring>
#include <string>

#include "core/NewsNotice.h"

using namespace obvr;
using namespace obvr::news;

namespace {

int g_failures = 0;

void Check(bool condition, const char* what) {
	std::printf("  %s  %s\n", condition ? "ok  " : "FAIL", what);
	if (!condition) {
		++g_failures;
	}
}

Reading ReadText(const std::string& file, News& out) { return Read(file.data(), static_cast<UInt32>(file.size()), out); }

bool Reads(const std::string& file, UInt32 number, const char* text) {
	News news;
	return ReadText(file, news) == Reading::News && news.number == number && std::strcmp(news.text, text) == 0;
}

void TestFiles() {
	std::printf("The file: a head with a number, then the text\n");
	Check(Reads("OBVR news 3\nIt is out!\n\nOn Nexus Mods.\n", 3, "It is out!\n\nOn Nexus Mods."), "as docs/news.md has it");
	Check(Reads("\xEF\xBB\xBFOBVR news 12 \r\n\r\nIt is out!\r\n\r\nOn Nexus Mods.\r\n\r\n", 12, "It is out!\n\nOn Nexus Mods."),
	      "written on Windows");
	Check(Reads("OBVR news 1\n100% of it, %s & \"more\";\ttabs", 1, "100% of it, %s & \"more\"; tabs"), "signs stay as they are");
	Check(Reads("OBVR news 1\nOBVR\xE2\x80\x99s \xC3\xBC\x01!", 1, "OBVR?s ?!"),
	      "a character the game's fonts lack is one question mark");
	for (const char* bad : {"OBVR news", "OBVR news 3", "OBVR news 3\n", "OBVR news 3\n \r\n", "OBVR news 0\ntext", "OBVR news \ntext",
	                        "OBVR news -1\ntext", "OBVR news 3 text\ntext", "OBVR news 1234567890\ntext", "It is out!\n", "obvr news 3\ntext",
	                        "OBNG news 3\ntext", "OBVR news 3\n\x01", "<!DOCTYPE html>\n<html>", "404: Not Found"}) {
		News news;
		Check(ReadText(bad, news) == Reading::Unreadable && news.number == 0 && news.text[0] == '\0', bad);
	}
	News news;
	Check(ReadText("", news) == Reading::None && ReadText(" \r\n\n", news) == Reading::None &&
	          ReadText("\xEF\xBB\xBF\r\n", news) == Reading::None && Read(nullptr, 0, news) == Reading::None,
	      "an emptied file is no news and no mistake");

	std::printf("A text that is too long is cut\n");
	const std::string head = "OBVR news 1\n";
	Check(Reads(head + std::string(kMostText, 'x'), 1, std::string(kMostText, 'x').c_str()), "the longest one stays");
	Check(Reads(head + std::string(kMostText + 1, 'x'), 1, (std::string(kMostText - 3, 'x') + "...").c_str()), "one more is cut");
	Check(Reads(head + std::string(kMostText - 5, 'x') + "  " + std::string(9, 'y'), 1, (std::string(kMostText - 5, 'x') + "...").c_str()),
	      "no space before the dots");
}

// Starts with the same answers from GitHub, a click on OK each time: what
// comes up, as letters.
std::string Starts(bool update, UInt32 number, Seen seen, int count) {
	std::string boxes;
	for (int i = 0; i < count; ++i) {
		switch (Choose(update, number, seen)) {
			case Box::None:
				boxes += '-';
				break;
			case Box::Update:
				boxes += 'U';
				if (number > seen.closed) {
					seen.waiting = number;
				}
				break;
			case Box::News:
				boxes += 'N';
				seen = {number, 0};
				break;
		}
	}
	return boxes;
}

void TestChoices() {
	std::printf("One of the two a start, each news once\n");
	Check(Starts(false, 0, {}, 3) == "---", "nothing to say");
	Check(Starts(false, 1, {}, 3) == "N--", "news alone");
	Check(Starts(true, 0, {}, 3) == "UUU", "an update alone, at every start as before");
	Check(Starts(true, 1, {}, 4) == "UNUU", "both: the update, then the news, then the update again");
	Check(Starts(false, 3, {3, 0}, 2) == "--" && Starts(false, 2, {3, 0}, 2) == "--", "seen before, or older than the one seen");
	Check(Starts(false, 4, {3, 0}, 2) == "N-", "the next one");
	Check(Starts(true, 5, {3, 4}, 3) == "UNU", "a later one than the one that waited");
	Check(Starts(false, 4, {3, 4}, 2) == "N-", "updated while it waited");
}

void TestOpening() {
	std::printf("When it opens\n");
	const auto steps = [](Opening& o, bool free, UInt32 count) {
		UInt32 opened = 0;
		for (UInt32 i = 0; i < count; ++i) {
			opened += o.Step(free) ? 1u : 0u;
		}
		return opened;
	};
	Opening o;
	Check(steps(o, false, 1000) == 0, "never in the game or behind another window");
	Check(steps(o, true, kSettleFrames - 1) == 0 && steps(o, false, 1) == 0, "another window comes up first");
	Check(steps(o, true, kSettleFrames - 1) == 0 && steps(o, true, 1) == 1, "once the main menu has been free long enough");
	Check(steps(o, true, 1000) == 0, "once a start");
}

}  // namespace

int main() {
	TestFiles();
	TestChoices();
	TestOpening();
	std::printf("%s (%d failures)\n", g_failures == 0 ? "PASS" : "FAIL", g_failures);
	return g_failures == 0 ? 0 : 1;
}
