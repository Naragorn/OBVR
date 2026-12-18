"""Checks the pure part of the harness's parallel runs (tools/harness_mirror.py): what
a slot's mirror of the game folder links, copies and leaves out, which game process is
the run's own, which of the player's files the slot's prefix takes again at every run,
and when a parallel run is refused."""

import sys
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))
import harness_mirror as m  # noqa: E402


class MirrorPlan(unittest.TestCase):
    def plan(self):
        return m.mirror_plan(
            root=[("Data", True), ("directx", True), ("Crash Logs", True), ("OBNG-logs", True),
                  ("OBVR-performance-1-2", True), ("OBVR-backup", True),
                  ("Oblivion.exe", False), ("OblivionLauncher.exe", False), ("Version.dll", False),
                  ("dxvk.conf", False), ("OBVR.ini", False), ("OBVR.log", False), ("OBVR.log.prev", False),
                  ("AddActorValues.temp", False), ("OBVR-samples.csv", False), ("OBVR-samples-modules.csv", False)],
            data=["Oblivion.esm", "Meshes", "OBSE", "Oblivion - Meshes.bsa"],
            obse=["Plugins", "obse.ini", "WalkersDisabled"])

    def test_the_way_to_the_plugins_is_real_folders(self):
        plan = self.plan()
        self.assertEqual(plan["Data"], "dir")
        self.assertEqual(plan["Data/OBSE"], "dir")

    def test_the_plugins_are_a_copy_of_the_whole_folder(self):
        # Plugins write beside themselves (logs, caches, the dome's atlas): a link would write into the player's game.
        self.assertEqual(self.plan()["Data/OBSE/Plugins"], "tree")

    def test_everything_only_read_is_a_link(self):
        plan = self.plan()
        for rel in ("directx", "Data/Oblivion.esm", "Data/Meshes", "Data/Oblivion - Meshes.bsa",
                    "Data/OBSE/obse.ini", "Data/OBSE/WalkersDisabled"):
            self.assertEqual(plan[rel], "link", rel)

    def test_the_game_folders_own_files_are_copies(self):
        plan = self.plan()
        for rel in ("Oblivion.exe", "OblivionLauncher.exe", "Version.dll", "dxvk.conf", "OBVR.ini"):
            self.assertEqual(plan[rel], "copy", rel)

    def test_what_a_game_writes_is_left_out_or_starts_empty(self):
        plan = self.plan()
        for rel in ("OBVR.log", "OBVR.log.prev", "AddActorValues.temp", "OBVR-samples.csv",
                    "OBVR-samples-modules.csv", "OBVR-performance-1-2", "OBVR-backup"):
            self.assertEqual(plan[rel], "skip", rel)
        self.assertEqual(plan["Crash Logs"], "dir")
        self.assertEqual(plan["OBNG-logs"], "dir")

    def test_settings_files_plugins_write_in_data_are_copies(self):
        # Oblivion Walkers rewrites OblivionWalkers.ini and .cfg at every start (2026-12-03):
        # a link carried a slot's values into the player's Data.
        plan = m.mirror_plan(root=[("Data", True)],
                             data=["OblivionWalkers.ini", "OblivionWalkers.CFG", "Some.json", "Oblivion.esm",
                                   "Meshes", "OBSE"],
                             obse=["Plugins"])
        for rel in ("Data/OblivionWalkers.ini", "Data/OblivionWalkers.CFG", "Data/Some.json"):
            self.assertEqual(plan[rel], "copy", rel)
        for rel in ("Data/Oblivion.esm", "Data/Meshes"):
            self.assertEqual(plan[rel], "link", rel)

    def test_names_in_another_case(self):
        plan = m.mirror_plan(root=[("data", True), ("OBVR.LOG", False)], data=["obse", "meshes"], obse=["plugins"])
        self.assertEqual(plan, {"data": "dir", "OBVR.LOG": "skip", "data/obse": "dir", "data/meshes": "link",
                                "data/obse/plugins": "tree"})

    def test_an_install_without_obse_has_no_plugins_to_copy(self):
        plan = m.mirror_plan(root=[("Data", True)], data=["Oblivion.esm"], obse=[])
        self.assertEqual(plan, {"Data": "dir", "Data/Oblivion.esm": "link"})


class PluginsLeftOut(unittest.TestCase):
    def test_a_runs_own_files_and_what_plugins_wrote(self):
        for name in ("OBVR-test.ini", "OBVR-HandScript.txt", "openvr_mock.dll", "Modern Engine Fixes.log",
                     "SkyBSA.LOG", "OBVR-Recording-20261114-190905.txt"):
            self.assertTrue(m.plugin_left_out(name), name)

    def test_everything_else_stays(self):
        for name in ("OBVR.dll", "OBVR.ini", "OBVR.map", "openvr_api.dll", "OBVR-crosshair.cache", "OBVR_Stage",
                     "OBNG-unused-bones.txt", "OBVR_Hints.ini"):
            self.assertFalse(m.plugin_left_out(name), name)


class OwnGame(unittest.TestCase):
    ROOT = "/home/n/.local/share/obvr-harness"
    LIVE = "/home/n/.local/share/Steam/steamapps/common/Oblivion"
    SLOT1 = ROOT + "/slot-1/game"
    SLOT2 = ROOT + "/slot-2/game"

    def test_a_parallel_run_knows_only_the_game_in_its_own_folder(self):
        games = [(10, self.LIVE), (20, self.SLOT1), (30, self.SLOT2)]
        self.assertEqual(m.own_game_pid(games, self.SLOT2, self.ROOT, parallel=True), 30)
        self.assertEqual(m.own_game_pid(games, self.SLOT1, self.ROOT, parallel=True), 20)
        self.assertIsNone(m.own_game_pid([(10, self.LIVE), (20, self.SLOT1)], self.SLOT2, self.ROOT, parallel=True))

    def test_a_trailing_slash_is_the_same_folder(self):
        self.assertEqual(m.own_game_pid([(20, self.SLOT1 + "/")], self.SLOT1, self.ROOT, parallel=True), 20)

    def test_a_plain_run_knows_every_game_that_is_not_a_slots(self):
        games = [(20, self.SLOT1), (10, self.LIVE), (30, self.SLOT2)]
        self.assertEqual(m.own_game_pid(games, self.LIVE, self.ROOT, parallel=False), 10)
        self.assertIsNone(m.own_game_pid([(20, self.SLOT1), (30, self.SLOT2)], self.LIVE, self.ROOT, parallel=False))
        # A game started from somewhere else altogether still counts, as before the slots.
        self.assertEqual(m.own_game_pid([(40, "/mnt/other/Oblivion")], self.LIVE, self.ROOT, parallel=False), 40)

    def test_a_game_whose_folder_cannot_be_read(self):
        # Counted by a plain run (it may be the player's), never by a parallel one.
        self.assertEqual(m.own_game_pid([(50, None)], self.LIVE, self.ROOT, parallel=False), 50)
        self.assertIsNone(m.own_game_pid([(50, None)], self.SLOT1, self.ROOT, parallel=True))

    def test_a_folder_that_only_begins_like_the_slots_root(self):
        self.assertEqual(m.own_game_pid([(60, self.ROOT + "-old/game")], self.LIVE, self.ROOT, parallel=False), 60)

    def test_no_game(self):
        self.assertIsNone(m.own_game_pid([], self.LIVE, self.ROOT, parallel=False))
        self.assertIsNone(m.own_game_pid([], self.SLOT1, self.ROOT, parallel=True))


class PrefixRefresh(unittest.TestCase):
    def test_the_settings_the_load_order_and_the_runs_saves(self):
        files = m.prefix_refresh(["OBVRHarness.ess", "OBVRHarness.obse", "OBVRHarness.bak", "Save 12.ess",
                                  "OBVRHarnessMOO.ess", "Walkers1.ess", "Walkers1.obse"], save="Walkers1")
        self.assertEqual(files, [
            "Documents/My Games/Oblivion/Oblivion.ini",
            "AppData/Local/Oblivion/Plugins.txt",
            "Documents/My Games/Oblivion/Saves/OBVRHarness.ess",
            "Documents/My Games/Oblivion/Saves/OBVRHarness.obse",
            "Documents/My Games/Oblivion/Saves/OBVRHarnessMOO.ess",
            "Documents/My Games/Oblivion/Saves/Walkers1.ess",
            "Documents/My Games/Oblivion/Saves/Walkers1.obse",
        ])

    def test_no_save_named_or_a_harness_save_named(self):
        base = ["Documents/My Games/Oblivion/Oblivion.ini", "AppData/Local/Oblivion/Plugins.txt",
                "Documents/My Games/Oblivion/Saves/OBVRHarness.ess"]
        for save in ("", "continue", "OBVRHarness"):
            self.assertEqual(m.prefix_refresh(["OBVRHarness.ess", "Save 12.ess"], save=save), base, save)

    def test_a_named_save_that_is_not_there(self):
        self.assertEqual(m.prefix_refresh([], save="Gone"),
                         ["Documents/My Games/Oblivion/Oblivion.ini", "AppData/Local/Oblivion/Plugins.txt"])


class Slots(unittest.TestCase):
    def test_the_slots_folders(self):
        self.assertEqual(m.slot_name(3), "slot-3")
        self.assertGreaterEqual(m.SLOTS, 2)


class ParallelProblem(unittest.TestCase):
    def ok(self, **changes):
        args = dict(parallel=True, no_steamvr=True, headless=True, plugins=[], game_dir_given=False)
        args.update(changes)
        return m.parallel_problem(**args)

    def test_a_parallel_run_as_it_should_be(self):
        self.assertIsNone(self.ok())
        self.assertIsNone(self.ok(plugins=["/b/OBVR.dll"]))

    def test_a_plain_run_needs_nothing(self):
        self.assertIsNone(m.parallel_problem(parallel=False, no_steamvr=False, headless=False, plugins=[],
                                             game_dir_given=True))

    def test_it_needs_the_stand_in_runtime(self):
        self.assertEqual(self.ok(no_steamvr=False),
                         "--parallel needs --no-steamvr: SteamVR takes one game at a time and ends the older one")

    def test_it_needs_the_headless_start(self):
        self.assertEqual(self.ok(headless=False),
                         "--parallel needs --headless: two games' windows would fight for the desktop's focus")

    def test_it_makes_its_own_game_folder(self):
        self.assertEqual(self.ok(game_dir_given=True),
                         "--parallel makes its own game folder; --game-dir cannot be given with it")

    def test_plugins_go_into_a_mirror_only(self):
        self.assertEqual(
            m.parallel_problem(parallel=False, no_steamvr=True, headless=True, plugins=["/b/OBVR.dll"],
                               game_dir_given=False),
            "--plugin puts a file into a parallel run's own game folder; without --parallel it would overwrite "
            "the player's (deploy it instead)")


class PluginSetTest(unittest.TestCase):
    """--plugin-set FILE:Section:Key=Value: one setting of another plugin's INI in the slot."""

    def test_the_spec_is_read(self):
        self.assertEqual(m.plugin_set_parts("OblivionWalkers.ini:Dungeons:MessengerHours=0"),
                         ("OblivionWalkers.ini", "Dungeons", "MessengerHours", "0"))
        self.assertEqual(m.plugin_set_parts("A.ini:S:Key=a=b:c"), ("A.ini", "S", "Key", "a=b:c"))

    def test_a_spec_that_is_not_one(self):
        for spec in ("", "A.ini", "A.ini:S", "A.ini:S:Key", "A.ini:S:=1", ":S:Key=1", "A.ini::Key=1",
                     "sub/A.ini:S:Key=1", "..:S:Key=1", "A.dll:S:Key=1"):
            self.assertIsNone(m.plugin_set_parts(spec), spec)

    def test_a_key_that_is_there_is_rewritten_in_its_section(self):
        text = "[A]\nKey=1\n[Dungeons]\n; never\nMessengerHours=24\nOther=2\n"
        self.assertEqual(m.ini_with_key(text, "Dungeons", "MessengerHours", "0"),
                         "[A]\nKey=1\n[Dungeons]\n; never\nMessengerHours=0\nOther=2\n")

    def test_names_match_whatever_their_case_and_spaces(self):
        self.assertEqual(m.ini_with_key("[dungeons]\n messengerhours = 24\n", "Dungeons", "MessengerHours", "0"),
                         "[dungeons]\nMessengerHours=0\n")

    def test_the_same_key_of_another_section_is_left(self):
        text = "[A]\nMessengerHours=24\n[Dungeons]\nX=1\n[B]\nMessengerHours=5\n"
        self.assertEqual(m.ini_with_key(text, "Dungeons", "MessengerHours", "0"),
                         "[A]\nMessengerHours=24\n[Dungeons]\nMessengerHours=0\nX=1\n[B]\nMessengerHours=5\n")

    def test_a_key_that_is_missing_goes_under_its_section(self):
        self.assertEqual(m.ini_with_key("[Dungeons]\nX=1\n\n[B]\nY=2\n", "Dungeons", "MessengerHours", "0"),
                         "[Dungeons]\nMessengerHours=0\nX=1\n\n[B]\nY=2\n")

    def test_a_section_that_is_missing_is_added_at_the_end(self):
        self.assertEqual(m.ini_with_key("[A]\nX=1", "Dungeons", "MessengerHours", "0"),
                         "[A]\nX=1\n[Dungeons]\nMessengerHours=0\n")
        self.assertEqual(m.ini_with_key("", "Dungeons", "MessengerHours", "0"), "[Dungeons]\nMessengerHours=0\n")

    def test_a_commented_key_is_no_key(self):
        self.assertEqual(m.ini_with_key("[Dungeons]\n;MessengerHours=24\n", "Dungeons", "MessengerHours", "0"),
                         "[Dungeons]\nMessengerHours=0\n;MessengerHours=24\n")

    def test_windows_line_ends_are_kept(self):
        self.assertEqual(m.ini_with_key("[Dungeons]\r\nMessengerHours=24\r\n", "Dungeons", "MessengerHours", "0"),
                         "[Dungeons]\r\nMessengerHours=0\r\n")

    def test_plugin_sets_need_a_parallel_run(self):
        self.assertIn("--plugin-set", m.plugin_set_problem(False, ["A.ini:S:K=1"]))
        self.assertIn("not FILE:Section:Key=Value", m.plugin_set_problem(True, ["A.ini:S"]))
        self.assertIsNone(m.plugin_set_problem(True, ["A.ini:S:K=1"]))
        self.assertIsNone(m.plugin_set_problem(False, []))


class LightRun(unittest.TestCase):
    def test_the_slot_ini_is_turned_down_where_its_keys_stand(self):
        text = ("[Display]\r\niSize W=2560\r\niSize H=1440\r\niMultiSample=2\r\nuGridsToLoad=5\r\n"
                "[Water]\r\nbUseWaterReflections=1\r\n[Grass]\r\nfGrassEndDistance=3000.0000\r\n")
        out = m.light_ini(text)
        self.assertIn("iSize W=1280\r\niSize H=720\r\niMultiSample=0\r\n", out)
        self.assertIn("uGridsToLoad=5\r\n", out)
        self.assertIn("[Water]\r\nbUseWaterReflections=0\r\n", out)
        self.assertIn("fGrassEndDistance=1000.0000\r\n", out)
        self.assertNotIn("\r\r", out)
        for _, key, value in m.LIGHT_GAME_INI:
            self.assertEqual(out.count(f"{key}={value}"), 1, key)

    def test_light_needs_a_slot_and_the_stand_in_and_no_film(self):
        self.assertIsNone(m.light_problem(False, False, False, 3.0))
        self.assertIsNone(m.light_problem(True, True, True, 0.0))
        self.assertIn("--parallel", m.light_problem(True, False, True, 0.0))
        self.assertIn("--no-steamvr", m.light_problem(True, True, False, 0.0))
        self.assertIsNone(m.light_problem(True, True, True, 2.0))  # a film of the turned-down picture


class GameIniLines(unittest.TestCase):
    def test_a_line_is_section_key_value_and_the_key_may_hold_a_blank(self):
        self.assertEqual(m.game_ini_parts("Audio:bSoundEnabled=0"), ("Audio", "bSoundEnabled", "0"))
        self.assertEqual(m.game_ini_parts("Display:iSize W=1280"), ("Display", "iSize W", "1280"))
        self.assertEqual(m.game_ini_parts("General:sLanguage="), ("General", "sLanguage", ""))
        for bad in ("bSoundEnabled=0", "Audio:bSoundEnabled", ":bSoundEnabled=0", "Audio:=0", ""):
            self.assertIsNone(m.game_ini_parts(bad), bad)

    def test_the_lines_need_a_slot_and_their_form(self):
        self.assertIsNone(m.game_ini_problem(False, []))
        self.assertIsNone(m.game_ini_problem(True, ["Audio:bSoundEnabled=0"]))
        self.assertIn("--parallel", m.game_ini_problem(False, ["Audio:bSoundEnabled=0"]))
        self.assertIn("Section:Key=Value", m.game_ini_problem(True, ["bSoundEnabled=0"]))

    def test_the_slot_ini_gets_the_lines_in_order_and_keeps_the_rest(self):
        text = "[Audio]\r\nbMusicEnabled=1\r\nbSoundEnabled=1\r\n[Display]\r\niSize W=2560\r\n"
        out = m.game_ini_with(text, ["Audio:bSoundEnabled=0", "Display:iSize W=1280", "Audio:bSoundEnabled=2"])
        self.assertEqual(out, "[Audio]\r\nbMusicEnabled=1\r\nbSoundEnabled=2\r\n[Display]\r\niSize W=1280\r\n")
        self.assertEqual(m.game_ini_with(text, []), text)


class LeavingOut(unittest.TestCase):
    def test_plugins_taken_out_of_the_load_order(self):
        text = "# comment\r\nOblivion.esm\r\nMergedLOD.esm\r\nOblivionWalkers.esp\r\nfringelod.esp\r\n"
        out, taken = m.plugins_txt_without(text, ["MergedLOD.esm", "FringeLOD.esp"])
        self.assertEqual(out, "# comment\r\nOblivion.esm\r\nOblivionWalkers.esp\r\n")
        self.assertEqual(taken, ["MergedLOD.esm", "fringelod.esp"])

    def test_a_name_not_there_and_a_comment_stay(self):
        text = "Oblivion.esm\n#MergedLOD.esm\n"
        out, taken = m.plugins_txt_without(text, ["MergedLOD.esm", ""])
        self.assertEqual(out, text)
        self.assertEqual(taken, [])

    def test_data_from(self):
        self.assertEqual(m.data_from_parts("DistantLOD=/b/DistantLOD"), ("DistantLOD", "/b/DistantLOD"))
        self.assertIsNone(m.data_from_parts("DistantLOD"))
        self.assertIsNone(m.data_from_parts("Meshes/Rocks=/x"))
        self.assertIsNone(m.data_from_parts("=/x"))
        self.assertIsNone(m.data_from_parts("..=/x"))

    def test_no_jalod(self):
        plugins, data = m.jalod_off("/home/n/backup/")
        self.assertEqual(plugins, ["MergedLOD.esm", "FringeLOD.esp"])
        self.assertEqual(data, ["DistantLOD=/home/n/backup/DistantLOD"])

    def test_only_in_a_parallel_run(self):
        self.assertIn("--parallel", m.slot_leave_out_problem(False, ["MergedLOD.esm"], []))
        self.assertIn("--parallel", m.slot_leave_out_problem(False, [], ["DistantLOD=/x"]))
        self.assertIsNone(m.slot_leave_out_problem(False, [], []))
        self.assertIsNone(m.slot_leave_out_problem(True, ["MergedLOD.esm"], ["DistantLOD=/x"]))
        self.assertIn("NAME=PATH", m.slot_leave_out_problem(True, [], ["DistantLOD"]))


if __name__ == "__main__":
    unittest.main()
