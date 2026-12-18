"""The pure part of the harness's parallel runs (tools/hand-script-run.py --parallel,
docs/hand-script-harness.md "Several runs at once"); tests/HarnessMirrorTest.py.

A parallel run does not use the player's game: it takes a free slot under
~/.local/share/obvr-harness and runs from there, in
  - a mirror of the game folder: links to everything the game only reads, copies of
    the game folder's own files and of the whole plugin folder, and nothing of what
    a game writes (logs, captures) - so nothing a run writes lands in the player's
    game, and two runs never share a file they write;
  - a Proton prefix of its own, copied once from the player's and given the player's
    settings, load order and harness saves again at every run.
With the stand-in runtime (--no-steamvr) nothing is left that two runs share."""

from __future__ import annotations

import fnmatch
from typing import Dict, Iterable, List, Optional, Sequence, Tuple

INSTANCES_FOLDER = "obvr-harness"
SLOTS = 4

_USER_INI = "Documents/My Games/Oblivion/Oblivion.ini"
_USER_PLUGINS = "AppData/Local/Oblivion/Plugins.txt"
_USER_SAVES = "Documents/My Games/Oblivion/Saves"

# What a game writes into its folder: never taken into a mirror.
_WRITTEN_FILES = ("*.log", "*.log.prev", "*.temp", "obvr-samples*.csv")
_WRITTEN_FOLDERS = ("obvr-performance-*", "obvr-backup")
# Folders plugins write their logs into: the mirror gets empty ones of its own.
_LOG_FOLDERS = ("*-logs", "crash logs")
# In the plugin folder: one run's own files, and what plugins wrote there.
_PLUGIN_LEFT_OUT = ("obvr-test.ini", "obvr-handscript.txt", "openvr_mock.dll", "*.log", "obvr-recording-*.txt")
# Loose settings files in Data that plugins write back at every start (Oblivion
# Walkers rewrites OblivionWalkers.ini and .cfg from its plugin INI, 2026-12-03):
# a link would carry a run's values into the player's game, so they are copies.
_DATA_WRITTEN = ("*.ini", "*.cfg", "*.json", "*.toml")


def _matches(name: str, patterns: Sequence[str]) -> bool:
    return any(fnmatch.fnmatchcase(name.lower(), pattern) for pattern in patterns)


def mirror_plan(root: Iterable[Tuple[str, bool]], data: Iterable[str], obse: Iterable[str]) -> Dict[str, str]:
    """Relative path -> what the mirror holds there, from the names in the game
    folder ((name, is a folder)), in its Data and in Data/OBSE:
      'link'  a link to the player's file or folder (only read)
      'copy'  a copy of the file (the game folder's own: executables, INIs; and
              the settings files in Data that plugins write back)
      'tree'  a copy of the whole folder (the plugins, which write beside themselves)
      'dir'   an empty folder of the mirror's own
      'skip'  nothing (what a game writes)"""
    plan: Dict[str, str] = {}
    data_name: Optional[str] = None
    for name, is_folder in root:
        if is_folder and name.lower() == "data":
            data_name = name
            plan[name] = "dir"
        elif is_folder:
            plan[name] = ("dir" if _matches(name, _LOG_FOLDERS) else
                          "skip" if _matches(name, _WRITTEN_FOLDERS) else "link")
        else:
            plan[name] = "skip" if _matches(name, _WRITTEN_FILES) else "copy"
    if data_name is None:
        return plan
    obse_name: Optional[str] = None
    for name in data:
        if name.lower() == "obse":
            obse_name = name
            plan[f"{data_name}/{name}"] = "dir"
        else:
            plan[f"{data_name}/{name}"] = "copy" if _matches(name, _DATA_WRITTEN) else "link"
    if obse_name is None:
        return plan
    for name in obse:
        plan[f"{data_name}/{obse_name}/{name}"] = "tree" if name.lower() == "plugins" else "link"
    return plan


def plugin_left_out(name: str) -> bool:
    """Whether a file of the player's plugin folder stays out of a mirror's copy."""
    return _matches(name, _PLUGIN_LEFT_OUT)


def _inside(path: str, folder: str) -> bool:
    return path == folder or path.startswith(folder + "/")


def own_game_pid(games: Iterable[Tuple[int, Optional[str]]], game_dir: str, instances_root: str,
                 parallel: bool) -> Optional[int]:
    """The run's own game among the running ones ((pid, working folder), the folder
    None when it cannot be read). A parallel run's is the one running from its
    mirror. A plain run's is any game that is not a slot's - the player's, wherever
    it was started from, as before there were slots."""
    own = game_dir.rstrip("/")
    root = instances_root.rstrip("/")
    for pid, cwd in games:
        folder = cwd.rstrip("/") if cwd else None
        if parallel:
            if folder == own:
                return pid
        elif folder is None or not _inside(folder, root):
            return pid
    return None


def prefix_refresh(saves: Iterable[str], save: str) -> List[str]:
    """The player's files a slot's prefix takes again at every run, relative to the
    prefix's user folder: the game's settings, the load order, the harness's saves and
    the save the run names with its co-save. Everything else in the prefix is as it
    was copied."""
    names = list(saves)
    wanted = [n for n in names if n.startswith("OBVRHarness") and n.endswith((".ess", ".obse"))]
    if save and save != "continue":
        wanted += [n for n in names if n in (f"{save}.ess", f"{save}.obse") and n not in wanted]
    return [_USER_INI, _USER_PLUGINS] + [f"{_USER_SAVES}/{n}" for n in wanted]


def slot_name(number: int) -> str:
    return f"slot-{number}"


def parallel_problem(parallel: bool, no_steamvr: bool, headless: bool, plugins: Sequence[str],
                     game_dir_given: bool) -> Optional[str]:
    """Why the run cannot start as asked, or None."""
    if not parallel:
        if plugins:
            return ("--plugin puts a file into a parallel run's own game folder; without --parallel it would "
                    "overwrite the player's (deploy it instead)")
        return None
    if not no_steamvr:
        return "--parallel needs --no-steamvr: SteamVR takes one game at a time and ends the older one"
    if not headless:
        return "--parallel needs --headless: two games' windows would fight for the desktop's focus"
    if game_dir_given:
        return "--parallel makes its own game folder; --game-dir cannot be given with it"
    return None


def plugin_set_parts(spec: str) -> Optional[Tuple[str, str, str, str]]:
    """--plugin-set FILE:Section:Key=Value as (file, section, key, value), or None when it is not one.

    FILE is an INI's name in the plugin folder, no path. The value may hold ':' and '='."""
    parts = spec.split(":", 2)
    if len(parts) != 3 or "=" not in parts[2]:
        return None
    name, section = parts[0].strip(), parts[1].strip()
    key, value = (piece.strip() for piece in parts[2].split("=", 1))
    if not name or not section or not key or "/" in name or "\\" in name or not name.lower().endswith(".ini"):
        return None
    return name, section, key, value


def plugin_set_problem(parallel: bool, specs: Sequence[str]) -> Optional[str]:
    """Why the run's --plugin-set lines cannot be done as asked, or None."""
    if specs and not parallel:
        return ("--plugin-set changes an INI in a parallel run's own game folder; without --parallel it would "
                "change the player's")
    for spec in specs:
        if plugin_set_parts(spec) is None:
            return f"--plugin-set: {spec!r} is not FILE:Section:Key=Value with FILE an INI's name"
    return None


def game_ini_parts(spec: str) -> Optional[Tuple[str, str, str]]:
    """(section, key, value) of a --game-ini "Section:Key=Value", or None when it is not one. The key may
    hold blanks ("iSize W"); the value may be empty."""
    section, colon, rest = spec.partition(":")
    key, equals, value = rest.partition("=")
    if not colon or not equals or not section.strip() or not key.strip():
        return None
    return section.strip(), key.strip(), value.strip()


def game_ini_problem(parallel: bool, specs: Sequence[str]) -> Optional[str]:
    """Why the run's --game-ini lines cannot be done as asked, or None."""
    if specs and not parallel:
        return ("--game-ini changes Oblivion.ini in a parallel run's own prefix; without --parallel it would "
                "change the player's")
    for spec in specs:
        if game_ini_parts(spec) is None:
            return f"--game-ini: {spec!r} is not Section:Key=Value"
    return None


def game_ini_with(text: str, specs: Sequence[str]) -> str:
    """The slot's Oblivion.ini text with every --game-ini line set, in the order given."""
    for spec in specs:
        section, key, value = game_ini_parts(spec)
        text = ini_with_key(text, section, key, value)
    return text


def ini_with_key(text: str, section: str, key: str, value: str) -> str:
    """An INI's text with Key=Value in [Section]: the key's line rewritten where it stands, added under the
    section's header when the section has none, the section added at the end when the file has none.
    Names match whatever their case; a commented line is no key; the file's line ends are kept."""
    end = "\r\n" if "\r\n" in text else "\n"
    lines = text.split(end) if text else []
    if lines and lines[-1] == "":
        lines.pop()
    wanted = f"{key}={value}"
    header = None
    inside = False
    for i, line in enumerate(lines):
        stripped = line.strip()
        if stripped.startswith("[") and stripped.endswith("]"):
            inside = stripped[1:-1].strip().lower() == section.lower()
            if inside and header is None:
                header = i
        elif inside and not stripped.startswith(";") and "=" in stripped \
                and stripped.split("=", 1)[0].strip().lower() == key.lower():
            lines[i] = wanted
            return end.join(lines) + end
    if header is None:
        lines += [f"[{section}]", wanted]
    else:
        lines.insert(header + 1, wanted)
    return end.join(lines) + end


# --light: a run that leaves the machine to the player (Nadi 2026-12-14, "harness
# runs auf kleinerer auflösung und details ... sodass die kaum res fressen").
# The stand-in's eyes at 1024 by 1024 (the Dream Air's are 4036 by 3376), and
# the slot's Oblivion.ini - taken from the player's at every run - turned down
# after the copy. uGridsToLoad stays: a save depends on it.
LIGHT_EYE = "1024x1024"
LIGHT_GAME_INI = (
    ("Display", "iSize W", "1280"),
    ("Display", "iSize H", "720"),
    ("Display", "iMultiSample", "0"),
    ("Display", "bDoSpecularPass", "0"),
    ("Display", "bDoCanopyShadowPass", "0"),
    ("Display", "iActorShadowCountExt", "0"),
    ("Display", "iActorShadowCountInt", "0"),
    ("Display", "iTexMipMapSkip", "1"),
    ("Grass", "fGrassStartFadeDistance", "500.0000"),
    ("Grass", "fGrassEndDistance", "1000.0000"),
    ("Water", "bUseWaterReflections", "0"),
)
# The game and everything it starts at the lowest CPU and disk priority.
LIGHT_PREFIX = ("nice", "-n", "19", "ionice", "-c", "3")


def light_ini(text: str) -> str:
    """The slot's Oblivion.ini text with LIGHT_GAME_INI's values."""
    for section, key, value in LIGHT_GAME_INI:
        text = ini_with_key(text, section, key, value)
    return text


def light_problem(light: bool, parallel: bool, no_steamvr: bool, record: float) -> Optional[str]:
    """Why --light cannot be used as asked, or None. It changes the slot's own
    Oblivion.ini, so it needs a slot, and the stand-in's eyes, so no SteamVR.
    A film is allowed (Nadi, 2026-12-17: films of hands and held things with
    --light): it shows the turned-down picture, which the run's notes say."""
    if not light:
        return None
    if not (parallel and no_steamvr):
        return "--light needs --parallel and --no-steamvr (it changes the slot's own Oblivion.ini and the stand-in's eyes)"
    return None


# --- leaving plugins and Data folders of the player's out of a slot ------------
#
# Oblivion Walkers' horde runs stopped finishing once JALOD went into the Linux game
# (2026-12-17: every slot started with about 270 MB of address space free, 5 of 10
# runs ended early on 2026-12-18), so a slot can run without it: plugins taken out of
# its load order (--plugin-off) and a Data folder linked to another one
# (--data-from), --no-jalod both for the JALOD install of 2026-12-17.

JALOD_BACKUP = "~/Games-backup-jalod-2026-12-17"
JALOD_PLUGINS = ("MergedLOD.esm", "FringeLOD.esp")


def jalod_off(backup: str) -> Tuple[List[str], List[str]]:
    """What --no-jalod stands for: (--plugin-off names, --data-from specs). The distant-object lists in
    Data/DistantLOD were made against MergedLOD.esm at index 02, so without it the lists from before the
    install are linked in (the backup's DistantLOD)."""
    return list(JALOD_PLUGINS), [f"DistantLOD={backup.rstrip('/')}/DistantLOD"]


def plugins_txt_without(text: str, names: Sequence[str]) -> Tuple[str, List[str]]:
    """A Plugins.txt's text without the lines naming `names` (whatever their case), and the names taken
    out. Comments, blank lines and the file's line ends are kept."""
    end = "\r\n" if "\r\n" in text else "\n"
    wanted = {n.strip().lower() for n in names if n.strip()}
    kept: List[str] = []
    taken: List[str] = []
    for line in text.split(end):
        name = line.strip()
        if name and not name.startswith("#") and name.lower() in wanted:
            taken.append(name)
            continue
        kept.append(line)
    return end.join(kept), taken


def data_from_parts(spec: str) -> Optional[Tuple[str, str]]:
    """(the Data folder's name, the folder to link it to) of a --data-from "NAME=PATH", or None when it
    is not one. NAME is one entry of Data, no path."""
    name, equals, path = spec.partition("=")
    name, path = name.strip(), path.strip()
    if not equals or not name or not path or "/" in name or "\\" in name or name in (".", ".."):
        return None
    return name, path


def slot_leave_out_problem(parallel: bool, plugins_off: Sequence[str], data_from: Sequence[str]) -> Optional[str]:
    """Why --plugin-off, --data-from or --no-jalod cannot be done as asked, or None."""
    if (plugins_off or data_from) and not parallel:
        return ("--plugin-off, --data-from and --no-jalod change a parallel run's own load order and Data; "
                "without --parallel they would change the player's")
    for spec in data_from:
        if data_from_parts(spec) is None:
            return f"--data-from: {spec!r} is not NAME=PATH with NAME one entry of Data"
    return None
