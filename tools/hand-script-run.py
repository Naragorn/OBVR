#!/usr/bin/env python3
"""Runs a Full VR scenario in the game under Proton, with nobody in the headset.

The Linux counterpart of tools/hand-script-run.ps1 (docs/hand-script-harness.md).
The scenario is a hand script (src/test/HandScript.h). This runner
  1. writes OBVR-test.ini beside OBVR.dll - [Debug] HandScript, HandScriptConsole=1
     and HandScriptLoad=<save>, plus the scenario's own "ini" lines - so the
     player's OBVR.ini is never touched,
  2. starts the game through Steam (steam://rungameid/22330, with the launch
     options Steam keeps for the game). OBVR loads the save from the main menu
     and hands the scenario's console lines to the game itself
     (src/test/HandScriptConsole.h): nothing is typed into the game,
  3. follows OBVR.log and takes a picture of the game's window at every mark,
  4. ends the game once the script has finished, and
  5. checks the scenario's expect, reject, count, moved, still and turned lines.
OBVR.log and OBVR.log.prev as they were before the run are put back afterwards;
the run's own log and pictures go to artifacts/hand-script/<scenario>/<time>/.

Needs: Steam and SteamVR running (the headset may sleep), Oblivion not running.

    python3 tools/hand-script-run.py tools/hand-scripts/walk-direction.txt

With --no-steamvr SteamVR is not needed: the runner puts the stand-in runtime
(tools/mock-openvr, openvr_mock.dll from the build folder) beside OBVR.dll for
the run and names it in OBVR-test.ini ([Debug] OpenVRLibrary). OBVR then runs
Full VR against a headset that is connected and asleep, as in every run so
far, with nothing composited: what SteamVR itself does is not tested
(docs/hand-script-harness.md, "Without SteamVR").

The stand-in's headset is the Pimax Dream Air unless --headset beyond names
the Bigscreen Beyond; --hz, --eye WIDTHxHEIGHT and --ipd MM set its rate, its
eye size and its eye distance over the headset's own.

With --parallel (and --headless --no-steamvr) the run leaves the player's game
alone and several can run at once: it takes a free slot under
~/.local/share/obvr-harness, with a mirror of the game folder and a Proton
prefix of its own (tools/harness_mirror.py; docs/hand-script-harness.md,
"Several runs at once"). --plugin FILE, repeatable, puts a file into that
mirror's plugin folder - a build of OBVR.dll under test, without deploying it.

A run that measures has the machine to itself: with --exclusive, or by itself
when the scenario turns the profiler on ([Performance] Enabled=1), the run
waits (--lock-wait seconds) until no other harness run and no other game is
running, and every run started meanwhile waits behind it.

With --headless the game runs inside gamescope's headless backend: no window
on the desktop, no keyboard or mouse taken, nothing in the way of whoever is
working at the monitor; the pictures then come from gamescope's screenshots
(SIGUSR2, /tmp/gamescope_*.avif). It is a --direct start by nature; a
background-at scenario (a window of another process in front of the game)
cannot run headless.
"""

from __future__ import annotations

import argparse
import contextlib
import fcntl
import hashlib
import os
import shutil
import select
import signal
import subprocess
import queue
import sys
import threading
import time
from datetime import datetime
from pathlib import Path
from typing import List, Optional, Tuple

sys.path.insert(0, str(Path(__file__).resolve().parent))
import hand_script_runner as logic  # noqa: E402
import harness_mirror as mirror  # noqa: E402

STEAM = Path.home() / ".local/share/Steam"
APP_ID = "22330"
GAME_DIR = STEAM / "steamapps/common/Oblivion"
# The player's Proton prefix, and inside any prefix the user's folder and the
# game's own under it.
LIVE_COMPAT = STEAM / f"steamapps/compatdata/{APP_ID}"
USER_DIR = "pfx/drive_c/users/steamuser"
MY_GAMES = f"{USER_DIR}/Documents/My Games/Oblivion"
SCREENSHOT_DIR = Path("/tmp")
# Parallel runs' slots (tools/harness_mirror.py).
INSTANCES_ROOT = Path.home() / ".local/share" / mirror.INSTANCES_FOLDER
SHOT_LOCK = SCREENSHOT_DIR / "obvr-harness-shot.lock"
# Every run holds RUNS_LOCK shared, an exclusive one alone; an exclusive run
# holds GATE_LOCK from the moment it waits, so new runs queue behind it
# (tools/hand_script_runner.py, "A run that measures").
RUNS_LOCK = INSTANCES_ROOT / "runs.lock"
GATE_LOCK = INSTANCES_ROOT / "exclusive-gate.lock"
STEAMVR_DIR = STEAM / "steamapps/common/SteamVR"
# The direct start, past Steam and its launch options (HANDOFF.md section 8):
# the Steam Linux Runtime's entry point with Proton inside it.
SLR_ENTRY = STEAM / "steamapps/common/SteamLinuxRuntime_4/_v2-entry-point"
PROTON = Path("/usr/share/steam/compatibilitytools.d/proton-cachyos-slr/proton")
OLD_SAVE_TIME = datetime(2000, 1, 1).timestamp()

# A window of a process of its own in front of the game, for "background-at":
# what a browser or a chat in front looks like to the game. Small, top left.
THIEF = """
import tkinter as tk
root = tk.Tk()
root.title("OBVR harness - the game is behind this window")
root.geometry("420x120+0+0")
root.attributes("-topmost", True)
tk.Label(root, text="OBVR harness: the game is behind this window").pack(expand=True)
root.after(300, lambda: (root.lift(), root.focus_force()))
root.mainloop()
"""


def say(text: str) -> None:
    print(text, flush=True)


def processes() -> List[Tuple[int, str, str]]:
    """(pid, argv[0], comm) of every process that can be read."""
    out = []
    for entry in os.scandir("/proc"):
        if not entry.name.isdigit():
            continue
        try:
            with open(f"/proc/{entry.name}/cmdline", "rb") as f:
                argv0 = f.read().split(b"\0", 1)[0].decode("utf-8", "replace")
            with open(f"/proc/{entry.name}/comm", "r", encoding="utf-8", errors="replace") as f:
                comm = f.read().strip()
        except OSError:
            continue
        out.append((int(entry.name), argv0, comm))
    return out


def full_cmdline(pid: int) -> str:
    try:
        with open(f"/proc/{pid}/cmdline", "rb") as f:
            return f.read().replace(b"\0", b" ").decode("utf-8", "replace")
    except OSError:
        return ""


def games() -> List[Tuple[int, Optional[str]]]:
    """(pid, working folder) of every running Oblivion.exe; the folder None when it
    cannot be read."""
    out: List[Tuple[int, Optional[str]]] = []
    for entry in processes():
        if logic.find_game_pid([entry]) is None:
            continue
        try:
            cwd: Optional[str] = os.readlink(f"/proc/{entry[0]}/cwd")
        except OSError:
            cwd = None
        out.append((entry[0], cwd))
    return out


def take_slot() -> Tuple[int, Path, object]:
    """A free slot for a parallel run: its number, its folder and the open lock that
    holds it until the runner ends."""
    INSTANCES_ROOT.mkdir(parents=True, exist_ok=True)
    for number in range(1, mirror.SLOTS + 1):
        folder = INSTANCES_ROOT / mirror.slot_name(number)
        folder.mkdir(exist_ok=True)
        handle = open(folder / "lock", "w")
        try:
            fcntl.flock(handle, fcntl.LOCK_EX | fcntl.LOCK_NB)
        except OSError:
            handle.close()
            continue
        return number, folder, handle
    raise SystemExit(f"all {mirror.SLOTS} parallel slots under {INSTANCES_ROOT} are taken; wait for a run to end")


def try_lock(path: Path, exclusive: bool) -> Optional[object]:
    """The lock on a file, alone or shared, without waiting: the open file that
    holds it, or None when someone else's lock is in the way."""
    handle = open(path, "a")
    try:
        fcntl.flock(handle, (fcntl.LOCK_EX if exclusive else fcntl.LOCK_SH) | fcntl.LOCK_NB)
    except OSError:
        handle.close()
        return None
    return handle


def gamescope_sessions() -> int:
    return sum(1 for _, argv0, _ in processes() if Path(argv0).name == "gamescope")


@contextlib.contextmanager
def shot_lock():
    """One screenshot at a time across all runs: every gamescope writes into the
    same folder, and a run takes the newest file there as its own."""
    with open(SHOT_LOCK, "w") as handle:
        fcntl.flock(handle, fcntl.LOCK_EX)
        yield


def copy_files(sources: List[Path], target: Path, whole_tree: bool = False) -> None:
    """cp with reflinks where the file system has them (btrfs: no data copied)."""
    if not sources:
        return
    done = subprocess.run(logic.copy_command(sources, target, whole_tree), capture_output=True, text=True)
    if done.returncode != 0:
        raise RuntimeError(f"copying into {target} failed: {done.stderr.strip()[:300]}")


def steam_launch_alive() -> bool:
    """Steam's launch of the game still running (its reaper), even after the game."""
    return any("reaper" in argv0 and f"AppId={APP_ID}" in full_cmdline(pid)
               for pid, argv0, _ in processes())


def steamvr_running() -> bool:
    return any(comm == "vrserver" or argv0.endswith("/vrserver") for _, argv0, comm in processes())


def read_log(path: Path) -> List[str]:
    try:
        return path.read_text(encoding="utf-8", errors="replace").splitlines()
    except OSError:
        return []


def run_quiet(args: List[str], timeout: float = 10.0) -> Tuple[int, str]:
    try:
        done = subprocess.run(args, capture_output=True, text=True, timeout=timeout)
        return done.returncode, done.stdout.strip()
    except (OSError, subprocess.TimeoutExpired) as error:
        return -1, str(error)


def window_of(pid: int) -> Optional[str]:
    """The game's X11 window (Wine's, through XWayland), by its process."""
    code, out = run_quiet(["xdotool", "search", "--onlyvisible", "--pid", str(pid)])
    if code == 0 and out:
        return out.splitlines()[-1]
    code, out = run_quiet(["xdotool", "search", "--onlyvisible", "--name", "^Oblivion$"])
    if code == 0 and out:
        return out.splitlines()[-1]
    return None


def active_window() -> Optional[str]:
    code, out = run_quiet(["xdotool", "getactivewindow"])
    return out if code == 0 and out else None


def activate(window: str) -> bool:
    run_quiet(["xdotool", "windowactivate", "--sync", window], timeout=3.0)
    return active_window() == window


class Run:
    def __init__(self, args: argparse.Namespace) -> None:
        self.args = args
        self.root = Path(__file__).resolve().parent.parent
        self.script = Path(args.script).resolve()
        self.name = self.script.stem
        # A parallel run: a slot of its own, with its game folder and prefix.
        self.parallel = bool(args.parallel)
        self.slot: Optional[int] = None
        self.slot_lock: Optional[object] = None
        self.game_dir = Path(args.game_dir)
        self.compat = LIVE_COMPAT
        if self.parallel:
            self.slot, slot_dir, self.slot_lock = take_slot()
            self.game_dir = slot_dir / "game"
            self.compat = slot_dir / "compatdata"
        artifacts = Path(args.artifact_root) if args.artifact_root else self.root / "artifacts/hand-script"
        self.run_dir = artifacts / self.name / logic.run_folder(datetime.now().strftime("%Y%m%d-%H%M%S"), self.slot)
        # The run's token, for the game's environment and the overlay (core/HarnessToken.h).
        self.token = logic.run_token(self.run_dir.name, os.getpid())
        self.saves_dir = self.compat / MY_GAMES / "Saves"
        self.game_ini = self.compat / MY_GAMES / "Oblivion.ini"
        self.plugins = self.game_dir / "Data/OBSE/Plugins"
        self.test_ini = self.plugins / "OBVR-test.ini"
        self.script_target = self.plugins / logic.SCRIPT_TARGET
        # A run without SteamVR: the stand-in runtime, beside OBVR.dll for the run.
        self.no_steamvr = bool(args.no_steamvr)
        self.stand_in_source = Path(args.stand_in_dll) if args.stand_in_dll else (
            self.root / "build-linux-clangcl" / logic.STAND_IN_LIBRARY)
        self.stand_in_target = self.plugins / logic.STAND_IN_LIBRARY
        self.log = self.game_dir / "OBVR.log"
        self.prev = self.game_dir / "OBVR.log.prev"
        self.problems: List[str] = []
        self.measured: List[str] = []
        self.marks: List[str] = []
        self.last_mark_at: Optional[float] = None
        self.notes: List[str] = []
        self.shot_index = 0
        self.window: Optional[str] = None
        self.background = False
        self.thief: Optional[subprocess.Popen] = None
        self.thief_window: Optional[str] = None
        self.started_at = time.time()
        self.turn: List[object] = []
        self.exclusive = False
        self.launched_at: Optional[float] = None
        self.direct: Optional[subprocess.Popen] = None
        self.capture_said = False
        self.headless = bool(args.headless)
        self.game_handle: Optional[int] = None
        self.held_pid = 0
        self.list_misses = 0

    def listed_game_pid(self) -> Optional[int]:
        """The run's own game by the process list: the one in its slot, or for a
        plain run any that is not a slot's. It can miss a living game: a slot's
        game is known by its working folder, and the game leaves that folder for
        moments in a load (seen 2026-12-18: Data/DistantLOD)."""
        return mirror.own_game_pid(games(), str(self.game_dir), str(INSTANCES_ROOT), self.parallel)

    def game_pid(self) -> Optional[int]:
        """The run's own game: the one the list shows, or the one held by its
        handle while that says it lives."""
        pid = self.listed_game_pid()
        if pid is None and self.game_handle is not None and not select.select([self.game_handle], [], [], 0)[0]:
            return self.held_pid
        return pid

    def hold_game(self, pid: Optional[int]) -> None:
        """A handle on the game's process, so that its end is the kernel's word
        and not a look at the process list."""
        if pid is None or self.game_handle is not None or not hasattr(os, "pidfd_open"):
            return
        try:
            self.game_handle = os.pidfd_open(pid)
            self.held_pid = pid
        except OSError:
            self.game_handle = None

    def game_gone(self) -> bool:
        """The game has ended. A list that misses the game while its handle says
        it lives is counted and said in the summary."""
        listed = self.listed_game_pid() is not None
        ended: Optional[bool] = None
        if self.game_handle is not None:
            ended = bool(select.select([self.game_handle], [], [], 0)[0])
        if not listed and ended is False:
            self.list_misses += 1
            if self.list_misses == 1:
                # What the list's two readings give for the living game, once.
                try:
                    cwd = os.readlink(f"/proc/{self.held_pid}/cwd")
                except OSError as error:
                    cwd = f"unreadable ({error.strerror})"
                self.notes.append(f"first miss of the living game {self.held_pid}: its command line read "
                                  f"{full_cmdline(self.held_pid)[:120]!r}, its working folder {cwd}")
        return logic.game_gone(listed, ended)

    def script_text(self) -> str:
        """The scenario as run: with --record and --clothed, their lines put in."""
        return logic.with_recording(self.script.read_text(encoding="utf-8", errors="replace"),
                                    self.args.record, self.args.record_every, self.args.record_width,
                                    self.args.clothed)

    # --- the run's turn ----------------------------------------------------
    def take_turn(self) -> None:
        """Waits until the run may start: an exclusive run until it is alone - no
        other harness run, no other game - and any other until no exclusive run is
        under way or waiting. The locks are held until the runner ends."""
        spec = logic.parse_scenario(self.script_text())
        reason = logic.exclusive_reason(self.args.exclusive, spec)
        exclusive = reason is not None
        INSTANCES_ROOT.mkdir(parents=True, exist_ok=True)
        started = time.time()
        gate: Optional[object] = None
        lock: Optional[object] = None
        said = None
        while True:
            if gate is None:
                gate = try_lock(GATE_LOCK, exclusive)
            if gate is not None and lock is None:
                lock = try_lock(RUNS_LOCK, exclusive)
            waiting = logic.waiting_for(exclusive, gate is not None, lock is not None,
                                        len(games()) if exclusive else 0)
            if waiting is None:
                break
            if time.time() - started >= self.args.lock_wait:
                raise SystemExit(logic.wait_ran_out(exclusive, waiting, self.args.lock_wait))
            if waiting != said:
                said = waiting
                say(f"Waiting: {waiting}...")
            time.sleep(2.0)
        self.exclusive = exclusive
        if exclusive:
            self.turn = [gate, lock]
            self.notes.append(logic.exclusive_note(reason, time.time() - started, gamescope_sessions()))
        else:
            # The gate was only looked through: a run that is not exclusive holds the runs' lock alone.
            gate.close()
            self.turn = [lock]

    # --- a parallel run's own game folder and prefix ----------------------
    def build_mirror(self) -> None:
        """The slot's game folder, made anew for the run (tools/harness_mirror.py)."""
        live = GAME_DIR
        if self.game_dir.exists():
            shutil.rmtree(self.game_dir)
        self.game_dir.mkdir(parents=True)

        def names(folder: Optional[Path]) -> List[str]:
            return sorted(p.name for p in folder.iterdir()) if folder is not None else []

        def child(folder: Optional[Path], name: str) -> Optional[Path]:
            return next((p for p in folder.iterdir() if p.is_dir() and p.name.lower() == name), None) \
                if folder is not None else None

        data = child(live, "data")
        plan = mirror.mirror_plan(sorted((p.name, p.is_dir()) for p in live.iterdir()), names(data),
                                  names(child(data, "obse")))
        copies: List[Path] = []
        for rel, action in plan.items():
            source, target = live / rel, self.game_dir / rel
            if action == "dir":
                target.mkdir(parents=True, exist_ok=True)
            elif action == "link":
                target.symlink_to(source)
            elif action == "copy" and target.parent != self.game_dir:
                # A copy inside Data (a settings file a plugin writes back) goes
                # beside its own folder; plan order makes that folder first.
                target.parent.mkdir(parents=True, exist_ok=True)
                copy_files([source], target.parent)
            elif action == "copy":
                copies.append(source)
            elif action == "tree":
                copy_files([source], target.parent, whole_tree=True)
                for entry in target.iterdir():
                    if mirror.plugin_left_out(entry.name) and not entry.is_dir():
                        entry.unlink()
        copy_files(copies, self.game_dir)
        for plugin in self.args.plugin:
            source = Path(plugin).resolve()
            shutil.copyfile(source, self.plugins / source.name)
            digest = hashlib.sha256(source.read_bytes()).hexdigest()[:16]
            self.notes.append(f"plugin under test: {source} ({digest}) put into the slot's plugin folder")
        for extra in self.args.game_file:
            source = Path(extra).resolve()
            shutil.copyfile(source, self.game_dir / source.name)
            digest = hashlib.sha256(source.read_bytes()).hexdigest()[:16]
            self.notes.append(f"game file under test: {source} ({digest}) put beside the slot's Oblivion.exe")
        for sound in self.args.plugin_sound:
            source = Path(sound).resolve()
            (self.plugins / "OBVR_Sounds").mkdir(exist_ok=True)
            shutil.copyfile(source, self.plugins / "OBVR_Sounds" / source.name)
            digest = hashlib.sha256(source.read_bytes()).hexdigest()[:16]
            self.notes.append(f"sound under test: {source} ({digest}) put into the slot's OBVR_Sounds")
        for spec in self.args.plugin_set:
            name, section, key, value = mirror.plugin_set_parts(spec)
            target = self.plugins / name
            if not target.is_file():
                self.notes.append(f"plugin setting: no {name} in the slot's plugin folder - [{section}] {key} not set")
                continue
            with open(target, "r", encoding="latin-1", newline="") as handle:
                text = handle.read()
            with open(target, "w", encoding="latin-1", newline="") as handle:
                handle.write(mirror.ini_with_key(text, section, key, value))
            self.notes.append(f"plugin setting: [{section}] {key}={value} in the slot's {name}")

    def prepare_prefix(self) -> None:
        """The slot's Proton prefix: a copy of the player's, made once (again with
        --fresh-prefix), and the player's settings, load order and saves for the
        run taken into it every time."""
        if self.args.fresh_prefix and self.compat.exists():
            shutil.rmtree(self.compat)
        if not self.compat.exists():
            say(f"Copying the player's Proton prefix into slot {self.slot}...")
            copy_files([LIVE_COMPAT], self.compat.parent, whole_tree=True)
            (self.compat.parent / LIVE_COMPAT.name).rename(self.compat)
        # The player's saves folder may be a link (here: to the Windows
        # installation's, shared by both systems), and the copy carries the
        # link: the slot gets a folder of its own, so a run's saves never land
        # in the player's.
        if self.saves_dir.is_symlink():
            self.saves_dir.unlink()
        self.saves_dir.mkdir(parents=True, exist_ok=True)
        live_user = LIVE_COMPAT / USER_DIR
        live_saves = LIVE_COMPAT / MY_GAMES / "Saves"
        saves = sorted(p.name for p in live_saves.iterdir()) if live_saves.is_dir() else []
        for rel in mirror.prefix_refresh(saves, self.args.save):
            source, target = live_user / rel, self.compat / USER_DIR / rel
            if source.is_file():
                target.parent.mkdir(parents=True, exist_ok=True)
                copy_files([source], target.parent)

    def leave_out(self) -> None:
        """--plugin-off and --data-from: the slot's load order without the named plugins, and Data
        folders linked to other folders than the player's."""
        for spec in self.args.data_from:
            name, path = mirror.data_from_parts(spec)
            source = Path(os.path.expanduser(path)).resolve()
            data = next((p for p in self.game_dir.iterdir() if p.is_dir() and p.name.lower() == "data"), None)
            if data is None or not source.is_dir():
                raise SystemExit(f"hand-script-run: --data-from {spec}: no Data in the slot or no folder {source}")
            target = next((p for p in data.iterdir() if p.name.lower() == name.lower()), data / name)
            if target.is_symlink() or target.is_file():
                target.unlink()
            elif target.is_dir():
                shutil.rmtree(target)
            target.symlink_to(source)
            self.notes.append(f"Data: the slot's {target.name} linked to {source}, not the player's")
        if self.args.plugin_off:
            plugins_txt = self.compat / USER_DIR / "AppData/Local/Oblivion/Plugins.txt"
            with open(plugins_txt, "r", encoding="latin-1", newline="") as handle:
                text = handle.read()
            text, taken = mirror.plugins_txt_without(text, self.args.plugin_off)
            with open(plugins_txt, "w", encoding="latin-1", newline="") as handle:
                handle.write(text)
            missing = [n for n in self.args.plugin_off if n.lower() not in {t.lower() for t in taken}]
            self.notes.append("load order: the slot's Plugins.txt without " + (", ".join(taken) or "nothing") +
                              (f" ({', '.join(missing)} not in it)" if missing else ""))

    def prepare_slot(self) -> None:
        self.build_mirror()
        self.prepare_prefix()
        self.leave_out()
        if self.args.light:
            text = ""
            if self.game_ini.is_file():
                with open(self.game_ini, "r", encoding="latin-1", newline="") as handle:
                    text = handle.read()  # its CRLF line ends kept
            self.game_ini.write_text(mirror.light_ini(text), encoding="latin-1", newline="")
            self.notes.append("light: the slot's Oblivion.ini turned down (" + ", ".join(
                f"{key}={value}" for _, key, value in mirror.LIGHT_GAME_INI) + "), the stand-in's eyes "
                f"{self.args.eye}, the game at nice 19 and idle disk priority - no pictures or numbers to compare")
        if self.args.game_ini:
            text = ""
            if self.game_ini.is_file():
                with open(self.game_ini, "r", encoding="latin-1", newline="") as handle:
                    text = handle.read()  # its CRLF line ends kept
            self.game_ini.write_text(mirror.game_ini_with(text, self.args.game_ini), encoding="latin-1", newline="")
            self.notes.append("game setting: the slot's Oblivion.ini with " + ", ".join(self.args.game_ini))
        digest = hashlib.sha256((self.plugins / "OBVR.dll").read_bytes()).hexdigest()[:16] \
            if (self.plugins / "OBVR.dll").is_file() else "missing"
        self.notes.append(f"parallel: slot {self.slot} - its own game folder {self.game_dir} (OBVR.dll {digest}) and "
                          f"Proton prefix {self.compat}; the player's game untouched. Saves the scenario made "
                          "stay in that prefix")
        if mirror.own_game_pid(games(), str(GAME_DIR), str(INSTANCES_ROOT), False) is not None:
            self.notes.append("the player's game was running at the start: this run shared the machine with it")

    def launch_alive(self) -> bool:
        """The launch still running: our own direct start, or Steam's."""
        if self.direct is not None:
            return self.direct.poll() is None
        return steam_launch_alive()

    # --- pictures -------------------------------------------------------
    def shot(self, name: str) -> None:
        self.shot_index += 1
        pid = self.game_pid()
        if pid is None:
            return
        if self.headless:
            self.gamescope_shot(name)
            return
        if self.window is None:
            self.window = window_of(pid)
        if self.window is None:
            if not self.capture_said:
                self.capture_said = True
                self.notes.append("no X11 window of the game found - no pictures of it")
            return
        target = self.run_dir / f"{self.shot_index:02d}-{name}-game.png"
        code, out = run_quiet(["magick", "import", "-silent", "-window", self.window,
                               "-resize", f"{self.args.shot_width}x>", str(target)], timeout=15.0)
        if code != 0 and not self.capture_said:
            self.capture_said = True
            self.notes.append(f"the game window could not be captured: {out[:200]}")

    def gamescope_shot(self, name: str) -> None:
        """A picture of the headless game: gamescope writes /tmp/gamescope_<date>.avif
        on SIGUSR2, the newest one since the request is brought over as PNG."""
        if self.direct is None or self.direct.poll() is not None:
            return
        with shot_lock():
            self.gamescope_shot_locked(name)

    def gamescope_shot_locked(self, name: str) -> None:
        asked = time.time()
        try:
            os.kill(self.direct.pid, signal.SIGUSR2)
        except ProcessLookupError:
            return
        chosen = None
        deadline = time.time() + 6.0
        while time.time() < deadline and chosen is None:
            time.sleep(0.3)
            files = []
            for path in SCREENSHOT_DIR.glob("gamescope_*.avif"):
                try:
                    files.append((str(path), path.stat().st_mtime))
                except OSError:
                    continue
            chosen = logic.newest_screenshot(files, asked - 1.0)
        if chosen is None:
            if not self.capture_said:
                self.capture_said = True
                self.notes.append("gamescope wrote no screenshot on SIGUSR2 - no pictures of the headless game")
            return
        target = self.run_dir / f"{self.shot_index:02d}-{name}-game.png"
        time.sleep(0.5)  # the file is still being encoded when it first appears
        code, out = run_quiet(["magick", chosen, "-resize", f"{self.args.shot_width}x>", str(target)], timeout=60.0)
        if code != 0 and not self.capture_said:
            self.capture_said = True
            self.notes.append(f"gamescope's screenshot could not be converted: {out[:200]}")
        Path(chosen).unlink(missing_ok=True)

    def focus_game(self) -> None:
        if self.headless or self.background or self.window is None:
            return
        if active_window() != self.window:
            activate(self.window)

    # --- the background part --------------------------------------------
    def start_thief(self, mark: str) -> None:
        self.thief = subprocess.Popen([sys.executable, "-c", THIEF], stdout=subprocess.DEVNULL,
                                      stderr=subprocess.DEVNULL)
        deadline = time.time() + 15
        while time.time() < deadline and self.thief_window is None:
            time.sleep(0.3)
            code, out = run_quiet(["xdotool", "search", "--onlyvisible", "--pid", str(self.thief.pid)])
            if code == 0 and out:
                self.thief_window = out.splitlines()[-1]
        in_front = self.thief_window is not None and activate(self.thief_window)
        self.background = True
        say(f"Background from mark {mark}: another window in front {in_front}")
        if not in_front:
            self.problems.append(f"could not put another window in front of the game at mark {mark}")

    def check_still_behind(self, mark: str) -> None:
        if self.background and self.window is not None and active_window() == self.window:
            self.problems.append(
                f"the game was in front again at mark {mark} - the background part is inconclusive")

    # --- SteamVR's dumps and OBVR's own pictures --------------------------
    def bring_dumps(self) -> None:
        """SteamVR's dumps ("dump" in the script), wherever SteamVR put them: new
        PNG files under its own folder, Steam's config and logs, or /tmp."""
        candidates = [STEAMVR_DIR, STEAM / "config", STEAM / "logs", Path("/tmp")]
        found = []
        for base in candidates:
            if not base.exists():
                continue
            depth_limited = base == Path("/tmp")
            iterator = base.glob("*.png") if depth_limited else base.rglob("*.png")
            for png in iterator:
                try:
                    if png.stat().st_mtime >= self.started_at:
                        found.append(png)
                except OSError:
                    continue
        asked = sum(1 for l in read_log(self.log) if "SteamVR was asked to dump the frame" in l)
        if asked and not found:
            self.notes.append(f"{asked} SteamVR dump(s) asked for, none written - SteamVR on Linux wrote no "
                              "dump files on 2026-10-14 either (docs/linux.md)")
        for png in sorted(found, key=lambda p: p.stat().st_mtime):
            kind = "eyes" if png.stem.endswith("-raw") else "headset"
            stamp = datetime.fromtimestamp(png.stat().st_mtime).strftime("%H%M%S")
            target = self.run_dir / f"dump-{stamp}-{kind}.png"
            command = ["magick", str(png), "-resize", f"{self.args.shot_width}x>"]
            if kind == "headset":
                command += ["-gravity", "east", "-crop", "50%x100%+0+0", "+repage", "-auto-level"]
                if self.args.dump_rotate:
                    command += ["-rotate", str(self.args.dump_rotate)]
            run_quiet(command + [str(target)], timeout=60.0)
            self.notes.append(f"SteamVR dump {png} brought over as {target.name}")
            if STEAMVR_DIR in png.parents:
                png.unlink(missing_ok=True)

    def wait_for_films(self, seconds: float) -> None:
        """Until the last mark's film is filmed and written
        (logic.film_wait_left): the game films on past the script's end."""
        said = False
        while True:
            now = time.time()
            times = []
            for bmp in self.game_dir.glob("OBVR-Rec-*.bmp"):
                with contextlib.suppress(FileNotFoundError):
                    if bmp.stat().st_mtime >= self.started_at:
                        times.append(bmp.stat().st_mtime)
            left = logic.film_wait_left(seconds, now - self.last_mark_at if self.last_mark_at else None,
                                        now - max(times) if times else None, self.game_pid() is not None)
            if left <= 0:
                return
            if not said:
                said = True
                say(f"  waiting for the last film ({seconds:g} s from its mark, then the writer)")
            time.sleep(min(left, 0.5))

    def bring_recordings(self) -> None:
        """Each mark's film ([Debug] Record) made into rec-<mark>.mp4, .gif and
        -strip.png in the run; the pictures deleted after."""
        names = [bmp.name for bmp in self.game_dir.glob("OBVR-Rec-*.bmp") if bmp.stat().st_mtime >= self.started_at]
        hz = logic.expected_headset(self.args.headset, self.args.hz, self.args.eye, self.args.ipd)[2] \
            if self.no_steamvr else 90.0
        fps = logic.film_fps(hz, self.args.record_every)
        for mark, pictures in sorted(logic.recording_films(names).items()):
            strip = [pictures[i] for i in logic.strip_picks(len(pictures))]
            # Made from a folder of its own pictures alone (logic.film_links):
            # the game's folder may hold an earlier run's of the same mark.
            staging = Path(logic.film_folder(str(self.run_dir), mark))
            shutil.rmtree(staging, ignore_errors=True)
            staging.mkdir(parents=True)
            for source, link in logic.film_links(mark, pictures, str(self.game_dir), str(staging)):
                os.symlink(source, link)
            failed = [cmd[0] for cmd in logic.film_commands(mark, str(staging), str(self.run_dir), fps, strip)
                      if run_quiet(cmd, timeout=180.0)[0] != 0]
            shutil.rmtree(staging, ignore_errors=True)
            gaps = logic.film_gaps(pictures)
            dropped = f", {gaps} dropped by the recorder in between (the film skips them)" if gaps else ""
            say(f"  film rec-{mark}: {len(pictures)} pictures at {fps:g} a second{dropped}"
                + (f" - {', '.join(failed)} failed" if failed else ""))
            self.notes.append(f"film rec-{mark}: {len(pictures)} pictures{dropped}, played at {fps:g} frames a second "
                              f"(the headset's {hz:g} Hz over every {max(1, self.args.record_every)}); "
                              "rec-" + mark + ".mp4, .gif, -strip.png")
        for name in names:
            (self.game_dir / name).unlink(missing_ok=True)

    def bring_obvr_pictures(self) -> None:
        for bmp in sorted(self.game_dir.glob("OBVR-*.bmp")):
            if bmp.stat().st_mtime < self.started_at or bmp.name.startswith("OBVR-Rec-"):
                continue
            run_quiet(["magick", str(bmp), str(self.run_dir / f"{bmp.stem}.png")], timeout=30.0)
            bmp.unlink(missing_ok=True)
            say(f"  picture {bmp.stem}.png")

    # --- the run ----------------------------------------------------------
    def wait_for(self, what: str, timeout: float) -> bool:
        deadline = time.time() + timeout
        said_load = False
        while time.time() < deadline:
            time.sleep(1.0)
            lines = read_log(self.log)
            warning = [l for l in lines if "HandScript: WARNING" in l]
            if warning:
                raise RuntimeError("the script was refused: " + " / ".join(warning))
            if not said_load:
                asked = [l for l in lines if "asked the main menu's console" in l]
                if asked:
                    said_load = True
                    say(asked[-1])
                    self.shot("main-menu")
            if any(what in l for l in lines):
                return True
            if what != "OBVR ready" and self.game_pid() is None and not self.launch_alive():
                raise RuntimeError(f"the game ended before \"{what}\"")
        return False

    def execute(self) -> None:
        spec = logic.parse_scenario(self.script_text())
        problem = logic.headless_problem(self.headless, spec.background_at)
        if problem is not None:
            raise RuntimeError(problem)
        if self.no_steamvr:
            shutil.copyfile(self.stand_in_source, self.stand_in_target)
        self.test_ini.write_text(logic.build_test_ini(spec, self.args.save, self.token, self.no_steamvr),
                                 encoding="utf-8")
        shutil.copyfile(self.test_ini, self.run_dir / "OBVR-test.ini")
        self.script_target.write_text(self.script_text(), encoding="utf-8")
        (self.run_dir / "script.txt").write_text(self.script_text(), encoding="utf-8")
        if self.args.save and self.args.save != "continue" and not (
                self.saves_dir / f"{self.args.save}.ess").exists():
            raise RuntimeError(f"no save {self.args.save}.ess in {self.saves_dir}")
        self.log.unlink(missing_ok=True)
        self.started_at = time.time()

        self.launched_at = time.time()
        if self.args.direct:
            self.start_direct()
        else:
            say("Starting the game through Steam...")
            subprocess.Popen(["steam", f"steam://rungameid/{APP_ID}"], stdout=subprocess.DEVNULL,
                             stderr=subprocess.DEVNULL, start_new_session=True)
        if not self.wait_for("OBVR ready", self.args.start_timeout):
            raise RuntimeError(f"no 'OBVR ready' line within {self.args.start_timeout} s")
        pid = self.game_pid()
        self.hold_game(pid)
        if pid is not None and not self.headless:
            self.window = window_of(pid)
        elif pid is not None and window_of(pid) is not None:
            # Headless, and yet a window of the game on the desktop: said, so a
            # run that took the monitor after all is not mistaken for a quiet one.
            self.notes.append("headless, but a window of the game appeared on the desktop after all")
        self.focus_game()
        if not self.wait_for("HandScript: started", self.args.start_timeout):
            raise RuntimeError(f"the script did not start within {self.args.start_timeout} s (no world?)")
        say("Script started.")

        # The marks' pictures, taken in order on their own thread.
        shots: "queue.Queue[Optional[str]]" = queue.Queue()

        def take_shots() -> None:
            while True:
                name = shots.get()
                if name is None:
                    return
                self.shot(name)

        shooter = threading.Thread(target=take_shots, daemon=True)
        shooter.start()
        seen = 0
        finished = False
        game_ended = False
        intruder: Optional[str] = None
        looked_for_others = 0.0
        deadline = time.time() + self.args.run_timeout
        while time.time() < deadline:
            time.sleep(0.2)
            self.focus_game()
            # An exclusive run looks every two seconds whether it is still alone.
            if self.exclusive and intruder is None and time.time() - looked_for_others >= 2.0:
                looked_for_others = time.time()
                own = self.game_pid()
                intruder = logic.intruder_problem(sum(1 for pid, _ in games() if pid != own),
                                                  self.marks[-1] if self.marks else None)
                if intruder is not None:
                    self.problems.append(intruder)
            marks, done, seen = logic.new_marks(read_log(self.log), seen)
            for mark in marks:
                self.marks.append(mark)
                self.last_mark_at = time.time()
                say(f"Mark {mark}")
                # The setting first, the picture on the shot thread: a picture
                # waits for the lock all runs share and takes seconds, and
                # with the write after it each mark's change came later than
                # the last (tablet-mirror-tab, 2026-12-03: the pictures 10 to
                # 12 s apart, marks 1.5 s apart - Figure=beside reached the
                # game 13 s after its mark, after the scenario had moved on).
                for section, setting in spec.ini_at.get(mark, []):
                    # Taken up by OBVR's hot reload (ReloadEveryFrames).
                    self.test_ini.write_text(
                        logic.apply_ini_change(self.test_ini.read_text(encoding="utf-8"), section, setting),
                        encoding="utf-8")
                    say(f"  [{section}] {setting} written into OBVR-test.ini")
                shots.put(mark)
                self.check_still_behind(mark)
                if mark in spec.background_at and not self.background:
                    self.start_thief(mark)
            if done:
                finished = True
                break
            self.hold_game(self.listed_game_pid() if self.game_handle is None else None)
            if self.game_gone():
                game_ended = True
                finished = spec.ends
                break
        if finished and spec.ends and not game_ended:
            # An "ends" scenario: the game is to go by itself (SteamVR's quit).
            ends_by = time.time() + 30.0
            while time.time() < ends_by and not self.game_gone():
                time.sleep(0.5)
            game_ended = self.game_gone()
        if self.list_misses:
            self.notes.append(f"the process list missed the living game {self.list_misses} time(s) during the script "
                              "(its handle said it lived; not taken as its end)")
        problem = logic.ending_problem(spec.ends, game_ended)
        if problem is not None:
            self.problems.append(problem)
        if not finished and not self.problems:
            self.problems.append(f"the script did not finish within {self.args.run_timeout} s")
        shots.put(None)
        shooter.join()
        self.shot("end")
        self.bring_dumps()
        self.wait_for_films(logic.record_seconds(spec))
        self.bring_recordings()
        self.bring_obvr_pictures()
        problems, measured = logic.evaluate(spec, read_log(self.log))
        self.problems += problems
        self.measured += measured
        runtime_problem = logic.stand_in_loaded_problem(self.no_steamvr, read_log(self.log))
        if runtime_problem is None and self.no_steamvr:
            runtime_problem = logic.headset_log_problem(
                logic.expected_headset(self.args.headset, self.args.hz, self.args.eye, self.args.ipd),
                read_log(self.log))
        if runtime_problem is not None:
            self.problems.append(runtime_problem)

    def start_direct(self) -> None:
        """The game through the Steam Linux Runtime and Proton, past Steam's launch
        options: the environment is the runner's own, plus --env. MoreHeap's
        version.dll is taken native as Steam's options take it."""
        env = dict(os.environ)
        env.pop("PROTON_LOG", None)
        env.update({
            "STEAM_COMPAT_DATA_PATH": str(self.compat),
            "STEAM_COMPAT_CLIENT_INSTALL_PATH": str(STEAM),
            "SteamAppId": APP_ID,
            "SteamGameId": APP_ID,
            "WINEDLLOVERRIDES": "version=n,b",
        })
        if self.no_steamvr:
            env.update(logic.headset_env(self.args.headset, self.args.hz, self.args.eye, self.args.ipd))
        for pair in self.args.env:
            key, _, value = pair.partition("=")
            env[key] = value
        # The run's token: OBVR reads the overlay only with it (core/HarnessToken.h).
        env["OBVR_HARNESS"] = self.token
        command = [str(SLR_ENTRY), "--verb=waitforexitandrun", "--", str(PROTON), "waitforexitandrun",
                   str(self.game_dir / "OblivionLauncher.exe")]
        if self.headless:
            width, height = logic.game_size(read_log(self.game_ini))
            command = logic.headless_command(command, width, height)
        if self.args.light:
            command = list(mirror.LIGHT_PREFIX) + command
        (self.run_dir / "launch.txt").write_text(
            ("headless start\n" if self.headless else "direct start\n") + " ".join(command) + "\n" + "\n".join(
                f"{k}={env[k]}" for k in sorted(env) if k.startswith(("STEAM_COMPAT", "Steam", "WINE", "DXVK", "OBVR_",
                                                                       "PROTON", "VKD3D"))) + "\n",
            encoding="utf-8")
        say(("Starting the game headless (gamescope, nothing on the desktop)" if self.headless
             else "Starting the game directly") + ", past Steam's launch options: " +
            " ".join(self.args.env or ["(no extra env)"]))
        output = open(self.run_dir / "proton.log", "wb")
        # From the game folder, as Steam starts it: the OBSE loader looks for
        # Oblivion.exe beside itself in the working directory ("Couldn't find
        # Oblivion.exe", 2026-10-14), and DXVK reads dxvk.conf from there.
        self.direct = subprocess.Popen(command, env=env, cwd=str(self.game_dir), stdout=output,
                                       stderr=subprocess.STDOUT, start_new_session=True)

    def bring_measurements(self) -> None:
        """SteamVR's frame summary for the run (written when the game leaves the
        compositor) and OBVR's profiler captures, moved in and analysed."""
        time.sleep(2.0)
        # Without SteamVR there is no summary of this run; one written meanwhile
        # is another application's.
        totals = None if self.no_steamvr else logic.compositor_summary(
            read_log(STEAM / "logs/vrcompositor.txt"), datetime.fromtimestamp(self.started_at))
        if totals is not None:
            self.measured.append(logic.compositor_line(totals))
        for capture in sorted(self.game_dir.glob("OBVR-performance-*")):
            if not capture.is_dir() or capture.stat().st_mtime < self.started_at:
                continue
            target = self.run_dir / capture.name
            shutil.move(str(capture), str(target))
            report = self.run_dir / f"{capture.name}-report"
            code, out = run_quiet([sys.executable, str(self.root / "tools/analyze-performance.py"), str(target),
                                   "--output", str(report)], timeout=180.0)
            self.notes.append(f"profiler capture {capture.name}: " +
                              (f"{report.name}/report.md" if code == 0 else f"analysis failed: {out[:200]}"))
        # The render sampler's rows (render/RenderSampler.h) land in the
        # capture's folder since 2026-11-02 (samples.csv, moved with it above);
        # beside OBVR.log only when the export found no folder - those belong
        # to the run like the capture does.
        for samples in sorted(self.game_dir.glob("OBVR-samples*.csv")):
            if samples.stat().st_mtime < self.started_at:
                continue
            shutil.move(str(samples), str(self.run_dir / samples.name))
            self.notes.append(f"render samples {samples.name}")

    def close_game(self) -> None:
        # A run interrupted right after the launch: the game may still be on
        # its way up, and would run on with nobody to close it - and Steam
        # takes a few seconds to begin the launch at all (2026-10-14: the sweep
        # stopped seconds after a launch, the cleanup found neither the game
        # nor Steam's launch, and the game came up after it).
        if self.launched_at is not None:
            deadline = time.time() + 90
            while self.game_pid() is None and time.time() < deadline:
                if not self.launch_alive() and time.time() - self.launched_at > 30:
                    break
                time.sleep(1.0)
        pid = self.game_pid()
        if pid is not None:
            if self.window is not None:
                run_quiet(["xdotool", "windowquit", self.window])
            for signal_, wait in ((None, 10.0), (signal.SIGTERM, 8.0), (signal.SIGKILL, 5.0)):
                if signal_ is not None:
                    try:
                        os.kill(pid, signal_)
                    except ProcessLookupError:
                        break
                deadline = time.time() + wait
                while time.time() < deadline and self.game_pid() == pid:
                    time.sleep(0.5)
                if self.game_pid() != pid:
                    break
        # The launch ends after the game; the next run cannot start before.
        deadline = time.time() + 60
        while time.time() < deadline and self.launch_alive():
            time.sleep(1.0)
        # gamescope ends with its command; one that lingers is ended here.
        if self.headless and self.direct is not None and self.direct.poll() is None:
            self.direct.terminate()
            try:
                self.direct.wait(timeout=10.0)
            except subprocess.TimeoutExpired:
                self.direct.kill()

    def clean_up(self) -> None:
        if self.thief is not None and self.thief.poll() is None:
            self.thief.terminate()
        if not self.args.keep_game_open:
            self.close_game()
            self.bring_measurements()
        # The harness saves stay the oldest there are, so the player's own
        # Continue never lands in one - also a save a scenario has just made.
        names = sorted(p.name for p in self.saves_dir.iterdir()) if self.saves_dir.is_dir() else []
        for name in logic.harness_saves(names):
            os.utime(self.saves_dir / name, (OLD_SAVE_TIME, OLD_SAVE_TIME))
        self.test_ini.unlink(missing_ok=True)
        self.script_target.unlink(missing_ok=True)
        if self.no_steamvr:
            self.stand_in_target.unlink(missing_ok=True)
        if not self.args.keep_game_open:
            if self.log.exists():
                shutil.copyfile(self.log, self.run_dir / "OBVR.log")
            for name in logic.plugin_logs_kept(p.name for p in self.game_dir.iterdir() if p.is_file()):
                (self.run_dir / "plugin-logs").mkdir(exist_ok=True)
                shutil.copyfile(self.game_dir / name, self.run_dir / "plugin-logs" / name)
            saved_log = self.run_dir / "player-OBVR.log"
            saved_prev = self.run_dir / "player-OBVR.log.prev"
            if saved_log.exists():
                shutil.copyfile(saved_log, self.log)
            if saved_prev.exists():
                shutil.copyfile(saved_prev, self.prev)

    def main(self) -> int:
        if self.game_pid() is not None:
            raise SystemExit("Oblivion is already running; the runner starts its own session.")
        if steam_launch_alive():
            raise SystemExit("Steam still runs a launch of Oblivion; wait for it to end.")
        problem = (logic.steamvr_problem(self.no_steamvr, steamvr_running()) or
                   logic.stand_in_problem(self.no_steamvr, self.stand_in_source.is_file(), str(self.stand_in_source)))
        if problem is not None:
            raise SystemExit(problem)
        self.take_turn()
        if self.args.light and self.exclusive:
            raise SystemExit("--light on a run that measures (exclusive or the profiler on): its numbers would be "
                             "the turned-down game's; run it without --light")
        if self.no_steamvr:
            self.notes.append(logic.STAND_IN_NOTE)
            self.notes.append(logic.headset_note(self.args.headset, logic.expected_headset(
                self.args.headset, self.args.hz, self.args.eye, self.args.ipd)))
        self.run_dir.mkdir(parents=True, exist_ok=True)
        for source, name in ((self.log, "player-OBVR.log"), (self.prev, "player-OBVR.log.prev")):
            if source.exists():
                shutil.copyfile(source, self.run_dir / name)
        verdict = "FAIL"
        try:
            if self.parallel:
                self.prepare_slot()
            self.execute()
            if not self.problems:
                verdict = "PASS"
        except KeyboardInterrupt:
            self.problems.append("runner: interrupted")
        except Exception as error:  # noqa: BLE001 - every failure belongs in the summary
            self.problems.append(f"runner: {error}")
        finally:
            self.clean_up()
        lines = logic.summary(self.name, verdict, str(self.run_dir), self.marks, self.measured, self.problems)
        if self.notes:
            lines += ["", "Notes:"] + [f"- {n}" for n in self.notes]
        (self.run_dir / "summary.md").write_text("\n".join(lines) + "\n", encoding="utf-8")
        say("\n".join(lines))
        return 0 if verdict == "PASS" else 1


def parse_args(argv: Optional[List[str]] = None) -> argparse.Namespace:
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("script", help="the scenario, e.g. tools/hand-scripts/walk-direction.txt")
    p.add_argument("--game-dir", default=str(GAME_DIR))
    p.add_argument("--artifact-root", default="")
    p.add_argument("--start-timeout", type=float, default=240.0)
    p.add_argument("--run-timeout", type=float, default=300.0)
    p.add_argument("--shot-width", type=int, default=1600)
    # The composited dump is seen from where the real headset lies; on the
    # desk on 2026-09-27 it lay rolled a quarter turn.
    p.add_argument("--dump-rotate", type=int, choices=(0, 90, 180, 270), default=270)
    # The save the run starts from, loaded by OBVR from the main menu;
    # "continue" or empty: none named (the game stays in the main menu).
    p.add_argument("--save", default="OBVRHarness")
    p.add_argument("--keep-game-open", action="store_true")
    # Past Steam and its launch options, with this environment on top
    # (repeatable KEY=VALUE, e.g. DXVK_HUD=fps,frametimes,gpuload,compiler).
    p.add_argument("--direct", action="store_true")
    # The game inside gamescope's headless backend: nothing on the desktop, no
    # input taken; a direct start by nature.
    p.add_argument("--headless", action="store_true")
    p.add_argument("--env", action="append", default=[], metavar="KEY=VALUE")
    # Without SteamVR: OBVR against the stand-in runtime (tools/mock-openvr),
    # built beside OBVR.dll in build-linux-clangcl unless named here.
    p.add_argument("--no-steamvr", action="store_true")
    p.add_argument("--stand-in-dll", default="")
    # The headset the stand-in stands in for: the Pimax Dream Air unless told
    # otherwise (4036x3376 an eye, 72 Hz, IPD 63 mm - it also runs at 90), or
    # the Bigscreen Beyond (2568x2568, 75 Hz, 62 mm); --hz, --eye WIDTHxHEIGHT
    # and --ipd MM over the headset's own.
    p.add_argument("--headset", choices=sorted(logic.STAND_IN_HEADSETS), default=None)
    p.add_argument("--hz", type=float, default=None)
    p.add_argument("--eye", default=None, metavar="WIDTHxHEIGHT")
    p.add_argument("--ipd", type=float, default=None, metavar="MM")
    # Beside the player's game instead of in it, so that several runs can go at
    # once: a slot with its own mirror of the game folder and its own prefix.
    # --plugin puts a file into that mirror's plugin folder (repeatable);
    # --fresh-prefix copies the player's prefix into the slot again.
    p.add_argument("--parallel", action="store_true")
    # The machine to itself, for a run that measures: it waits until no other
    # harness run and no other game is running, and runs started meanwhile wait
    # behind it. A scenario that turns the profiler on is exclusive by itself.
    # --lock-wait: how long a run waits for its turn, seconds.
    p.add_argument("--exclusive", action="store_true")
    # --light: a run that barely loads the machine - the stand-in's eyes at
    # 1024x1024 (unless --eye), the slot's Oblivion.ini turned down (1280x720,
    # no MSAA, shadows, specular or water reflection, short grass) and the game
    # at the lowest CPU and disk priority (harness_mirror.LIGHT_*). For
    # scenarios about the game's logic; not for pictures, films or measurements.
    p.add_argument("--light", action="store_true")
    p.add_argument("--lock-wait", type=float, default=1800.0)
    p.add_argument("--plugin", action="append", default=[], metavar="FILE")
    # --plugin-sound FILE: a sound under test into the slot's OBVR_Sounds (assets/sounds).
    p.add_argument("--plugin-sound", action="append", default=[], metavar="FILE")
    # --plugin-set FILE:Section:Key=Value (repeatable): one setting of another
    # plugin's INI in that mirror's plugin folder, the player's copy with that
    # line changed - "OblivionWalkers.ini:Dungeons:MessengerHours=0" keeps
    # Walkers' runner for help from starting a conversation in the open land.
    # An INI the player does not have is left out and said in the summary.
    p.add_argument("--plugin-set", action="append", default=[], metavar="FILE:Section:Key=Value")
    # --game-file FILE (repeatable): a file put beside the slot's Oblivion.exe
    # for this run (the slot's game folder is made anew every run) - a DLL the
    # game loads from its own folder, such as DSOAL's dsound.dll with
    # --env "WINEDLLOVERRIDES=version=n,b;dsound=n,b".
    p.add_argument("--game-file", action="append", default=[], metavar="FILE")
    # --game-ini Section:Key=Value (repeatable): one setting of the slot's own
    # Oblivion.ini for this run (taken from the player's at every run, so the
    # next run has the player's value again) - "Audio:bSoundEnabled=0" for a
    # crowd's frame times under Proton, where Wine's DirectSound makes the
    # main thread wait. After --light's values, so it can take one back.
    p.add_argument("--game-ini", action="append", default=[], metavar="Section:Key=Value")
    # Plugins of the player's left out of a parallel run's load order, Data folders linked elsewhere,
    # and --no-jalod for both at once (tools/harness_mirror.py "leaving plugins ... out").
    p.add_argument("--plugin-off", action="append", default=[], metavar="NAME")
    p.add_argument("--data-from", action="append", default=[], metavar="NAME=PATH")
    p.add_argument("--no-jalod", action="store_true")
    p.add_argument("--fresh-prefix", action="store_true")
    # --record SECONDS: the right eye filmed for that long from every mark
    # ([Debug] Record, render/EyeRecorder.h), at the game's own pace; the run
    # gets rec-<mark>.mp4, .gif and -strip.png. --record-every N takes every
    # N-th frame, --record-width the film's width. --clothed dresses the
    # harness save's naked figure in a robe, for films a person looks at.
    p.add_argument("--record", type=float, default=0.0, metavar="SECONDS")
    p.add_argument("--record-every", type=int, default=1)
    p.add_argument("--record-width", type=int, default=640)
    p.add_argument("--clothed", action="store_true")
    args = p.parse_args(argv)
    if args.headless:
        args.direct = True
    problem = logic.env_problem(args.direct, args.env)
    if problem is not None:
        p.error(problem)
    problem = logic.token_problem(args.direct)
    if problem is not None:
        p.error(problem)
    problem = logic.headset_problem(args.no_steamvr, args.headset, args.hz, args.eye, args.ipd)
    if problem is not None:
        p.error(problem)
    problem = mirror.parallel_problem(args.parallel, args.no_steamvr, args.headless, args.plugin,
                                      args.game_dir != str(GAME_DIR))
    if problem is not None:
        p.error(problem)
    for plugin in args.plugin:
        if not Path(plugin).is_file():
            p.error(f"--plugin: no file {plugin}")
    problem = mirror.plugin_set_problem(args.parallel, args.plugin_set)
    if problem is not None:
        p.error(problem)
    for extra in args.game_file:
        if not Path(extra).is_file():
            p.error(f"--game-file: no file {extra}")
    if args.game_file and not args.parallel:
        p.error("--game-file puts a file into a parallel run's own game folder; without --parallel it would "
                "change the player's")
    if args.no_jalod:
        jalod_plugins, jalod_data = mirror.jalod_off(os.path.expanduser(mirror.JALOD_BACKUP))
        args.plugin_off += jalod_plugins
        args.data_from += jalod_data
    problem = mirror.slot_leave_out_problem(args.parallel, args.plugin_off, args.data_from)
    if problem is not None:
        p.error(problem)
    problem = mirror.game_ini_problem(args.parallel, args.game_ini)
    if problem is not None:
        p.error(problem)
    problem = mirror.light_problem(args.light, args.parallel, args.no_steamvr, args.record)
    if problem is not None:
        p.error(problem)
    if args.light and args.eye is None:
        args.eye = mirror.LIGHT_EYE
    return args


if __name__ == "__main__":
    def _interrupt(_signum, _frame):
        raise KeyboardInterrupt

    signal.signal(signal.SIGTERM, _interrupt)
    sys.exit(Run(parse_args()).main())
