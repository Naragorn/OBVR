# News in the main menu

OBVR shows every player a text of ours once, in the game's message box over the main menu, for example that there is a
Discord server. It needs no new release: the text is the file `news.txt` at the top of the branch `main` on GitHub. Players
have this from OBVR 0.3.1 on; older versions ask for nothing.

OBNG has the same for its own players, with a `news.txt` of its own (`docs/news.md` there). Many players have both mods, so
write a text that concerns both into one of them only.

## To say something

1. Write `news.txt` on `main`, in English and plain ASCII, and push it:

   ```
   OBVR news 1
   OBVR has a Discord server now!

   You can find the link on Nexus Mods and GitHub.
   ```

2. The first line is `OBVR news` and a number, 1 for the first news and **one more for each new one**. A player who has
   closed news 1 sees nothing until there is a news 2, so a corrected typo keeps the number, a new text never does.
3. Everything after it is the box's text, at most 600 characters; a longer one is cut. A character outside ASCII becomes a
   question mark, so write `'` and `-` instead of the typographic ones. Leave out `~`: the game takes it as a place where a
   word may be broken.
4. Look at it before pushing: `[Debug] PretendNews=<file>` in `OBVR.ini` reads a file beside `OBVR.dll` instead of GitHub
   (`tools/hand-scripts/news-box.txt` in the harness).

To stop it, empty the file or delete it; GitHub hands out the old one for some minutes more. Whoever installs OBVR while it
stands there sees it once too. Everyone who plays gets this box, so keep it for the few things worth it. Whoever can push to
`main` can write into it.

## What the player gets

- One box a start, over the main menu alone, after the start guide and the self-check. OK closes the news for good;
  `OBVR_News.ini` beside `OBVR.dll` keeps the number.
- With an update out as well, the update comes first and the news at the next start.
- `CheckForUpdates=0` under `[Updates]` turns off both. No network, no file or a file without the first line: nothing.
- A harness run never hears real news, or the box would stand in front of every scenario that starts in the main menu. It
  has `PretendNews` and keeps the number in `OBVR_News-test.ini`.

The box is the game's own, not a window of OBVR's: it grows with its text and needs neither MenuQue nor an XML file. The
rules are in `src/core/NewsNotice.h`, the box in `src/game/NewsNotice.cpp`, the requests in `src/platform/UpdateFetch.cpp`.

## A release of something else in this repository

The update notice asks for this repository's **latest** release. Another product's release here must not be marked as the
latest: a tag like `v1.0.0` would tell every player that OBVR 1.0.0 is out, and one that is no version would hide real
updates.
