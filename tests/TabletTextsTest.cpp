// Checks the texts beside the tablet's page (vr/TabletTexts.h): which of the
// layer's text rectangles go above the page and which never, and where they
// stand there.

#include <cstdio>

#include "vr/TabletTexts.h"

using namespace obvr::vr;

namespace {

int g_failures = 0;

void Check(bool condition, const char* what) {
	std::printf("  %s  %s\n", condition ? "ok  " : "FAIL", what);
	if (!condition) {
		++g_failures;
	}
}

bool Near(float a, float b) { return a - b < 0.01f && b - a < 0.01f; }

UiRect Rect(float l, float t, float r, float b) {
	UiRect u;
	u.left = l;
	u.top = t;
	u.right = r;
	u.bottom = b;
	u.valid = true;
	return u;
}

// The face of the run of 2026-11-28 (OBVR.log 4127: the Map page's face
// 63,151..2849,2182) and its notices (1946: Messages 113,94..1750,201).
const UiRect kFace = Rect(63.0f, 151.0f, 2849.0f, 2182.0f);
const UiRect kNotices = Rect(113.0f, 94.0f, 1750.0f, 201.0f);

void TestBeside() {
	std::printf("Which texts go above the page:\n");
	UiRect texts[kTabletTextsMost];
	Check(!TextsBesidePage(texts, kTabletTextsMost, kFace).valid, "none read: none");
	Check(!TextsBesidePage(nullptr, 3, kFace).valid, "no list: none");
	texts[0] = kNotices;
	UiRect r = TextsBesidePage(texts, kTabletTextsMost, kFace);
	Check(r.valid && Near(r.left, 113.0f) && Near(r.top, 94.0f) && Near(r.bottom, 151.0f),
	      "the notices, half above the face: their part above it goes (before: whole, the page's top with them)");
	texts[1] = Rect(500.0f, 600.0f, 900.0f, 640.0f);
	r = TextsBesidePage(texts, 2, kFace);
	Check(Near(r.bottom, 151.0f), "a subtitle wholly on the face: on the tablet already, not taken twice");
	texts[2] = Rect(3000.0f, 2100.0f, 3400.0f, 2150.0f);
	r = TextsBesidePage(texts, 3, kFace);
	Check(Near(r.left, 113.0f) && Near(r.right, 1750.0f) && Near(r.top, 94.0f) && Near(r.bottom, 151.0f),
	      "a line beside the face's other corner: a rectangle round both would hold the whole page - the first "
	      "text only (before: one rectangle round both, the page copied above itself)");
	texts[2] = Rect(1800.0f, 60.0f, 2600.0f, 120.0f);
	r = TextsBesidePage(texts, 3, kFace);
	Check(Near(r.left, 113.0f) && Near(r.right, 2600.0f) && Near(r.top, 60.0f) && Near(r.bottom, 151.0f),
	      "a second line above the face too: one rectangle round both, nothing of the page in it");
	UiRect flat[2] = {Rect(10.0f, 10.0f, 10.0f, 50.0f), Rect(10.0f, 10.0f, 40.0f, 10.0f)};
	Check(!TextsBesidePage(flat, 2, kFace).valid, "rectangles without width or height: none");
	UiRect noFace;
	texts[1] = Rect(500.0f, 600.0f, 900.0f, 640.0f);
	r = TextsBesidePage(texts + 1, 1, noFace);
	Check(r.valid, "no face to be on: every text counts");
}

// Nadi's Windows run of 2026-11-29 (OBVR.log 5234-5235): a book read alone,
// its face 656,123..3380,2147, and Ultimate Leveling's line read as
// 196,1901..1263,1977 - its rectangle reaches 607 pixels into the book's left
// page, where the book's Take is drawn (vanilla book_menu.xml: x 50, y 765 of
// the 1152 x 856 book; 774,1932 in these pixels). Copied whole above the page,
// the strip carried the Take button's top (Nadi, 2026-11-30: "bei büchern
// sieht man oben am buch noch ein Teil des Take buttons").
void TestBook() {
	std::printf("A book's face and a text reaching into it:\n");
	const UiRect book = Rect(656.0f, 123.0f, 3380.0f, 2147.0f);
	UiRect texts[kTabletTextsMost];
	texts[3] = Rect(196.0f, 1901.0f, 1263.0f, 1977.0f);
	UiRect r = TextsBesidePage(texts, kTabletTextsMost, book);
	Check(r.valid && Near(r.left, 196.0f) && Near(r.right, 656.0f) && Near(r.top, 1901.0f) && Near(r.bottom, 1977.0f),
	      "the XP line reaching into the book: only its part beside the page - no Take button above it");
	Check(r.right <= book.left || r.left >= book.right || r.bottom <= book.top || r.top >= book.bottom,
	      "nothing of the book's face in the strip");
	texts[0] = Rect(104.0f, 85.0f, 3384.0f, 210.0f);
	r = TextsBesidePage(texts, kTabletTextsMost, book);
	Check(r.valid && Near(r.top, 85.0f) && Near(r.bottom, 123.0f) && Near(r.left, 104.0f) && Near(r.right, 3384.0f),
	      "the notices over the book's top: their band above it; the XP line beside it left out, a rectangle "
	      "round both would hold the book");
	texts[0] = Rect(104.0f, 85.0f, 3384.0f, 120.0f);
	texts[3] = Rect(196.0f, 1901.0f, 600.0f, 1977.0f);
	r = TextsBesidePage(texts, kTabletTextsMost, book);
	Check(Near(r.bottom, 120.0f), "both wholly off the face but round it: the first one only");
	UiRect onPage[1] = {Rect(700.0f, 300.0f, 900.0f, 340.0f)};
	Check(!TextsBesidePage(onPage, 1, book).valid, "a text wholly on the face: none");
	UiRect right[1] = {Rect(3000.0f, 500.0f, 3600.0f, 540.0f)};
	r = TextsBesidePage(right, 1, book);
	Check(Near(r.left, 3380.0f) && Near(r.right, 3600.0f), "reaching out on the right: its right part");
	UiRect under[1] = {Rect(1000.0f, 2100.0f, 1400.0f, 2200.0f)};
	r = TextsBesidePage(under, 1, book);
	Check(Near(r.top, 2147.0f) && Near(r.bottom, 2200.0f) && Near(r.left, 1000.0f),
	      "over the bottom edge: its part below it");
	UiRect corner[1] = {Rect(500.0f, 2000.0f, 900.0f, 2300.0f)};
	r = TextsBesidePage(corner, 1, book);
	Check(Near(r.top, 2147.0f) && Near(r.left, 500.0f) && Near(r.right, 900.0f),
	      "over a corner: the larger of its parts beside the face (below: 400 x 153 against left: 156 x 300)");
}

// Nadi's headset, 2026-12-11: "You are hungry" at 104,85..2717,210 over a page at 64,309; the tabs' strip grew the
// face up to 150. Cut against the face, the notice lost rows 150..210; the host cuts against the game's page.
void TestNoticeOverTabs() {
	std::printf("a notice above the tabs' strip\n");
	UiRect notice;
	notice.valid = true;
	notice.left = 104.0f;
	notice.top = 85.0f;
	notice.right = 2717.0f;
	notice.bottom = 210.0f;
	UiRect page;
	page.valid = true;
	page.left = 64.0f;
	page.top = 309.0f;
	page.right = 1822.0f;
	page.bottom = 2179.0f;
	UiRect withTabs = page;
	withTabs.top = 150.0f;
	Check(TextsBesidePage(&notice, 1, withTabs).bottom <= 150.0f, "cut against the face with the tabs: its lower half lost");
	const UiRect whole = TextsBesidePage(&notice, 1, page);
	Check(whole.valid && whole.top == 85.0f && whole.bottom == 210.0f, "cut against the game's page: whole");
	const UiRect at = TextsAbovePage(whole, withTabs);
	Check(at.valid && at.bottom <= 150.0f, "and placed above the tabs");
}

void TestAbove() {
	std::printf("Where they stand:\n");
	UiRect at = TextsAbovePage(kNotices, kFace);
	const float gap = kTabletTextsGapShare * (2182.0f - 151.0f);
	Check(at.valid && Near(at.bottom, 151.0f - gap) && Near(at.bottom - at.top, 107.0f),
	      "above the face's top edge, a small gap between, at the page's own scale");
	Check(Near(0.5f * (at.left + at.right), 0.5f * (63.0f + 2849.0f)) && Near(at.right - at.left, 1637.0f),
	      "its middle over the face's middle, as wide as read");
	const UiRect wide = Rect(0.0f, 0.0f, 5572.0f, 100.0f);
	at = TextsAbovePage(wide, kFace);
	Check(Near(at.right - at.left, 2786.0f) && Near(at.bottom - at.top, 50.0f),
	      "wider than the face: narrowed to its width, its shape kept");
	Check(!TextsAbovePage(UiRect{}, kFace).valid, "no texts: nothing");
	Check(!TextsAbovePage(kNotices, UiRect{}).valid, "no face: nothing");
}

}  // namespace

int main() {
	TestBeside();
	TestBook();
	TestNoticeOverTabs();
	TestAbove();
	std::printf("%d failure(s)\n", g_failures);
	return g_failures == 0 ? 0 : 1;
}
