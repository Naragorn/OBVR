import importlib.util
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
spec = importlib.util.spec_from_file_location("hand_fit", ROOT / "tools" / "hand-fit.py")
hand_fit = importlib.util.module_from_spec(spec)
assert spec.loader is not None
spec.loader.exec_module(hand_fit)


def line(mark, n, right="0.00 cm 0.00 deg off", left="0.00 cm 0.00 deg off", weapon="none", weight="0.00 cm 0.00 deg",
         action=-1):
    return (f"[12:00:00] Fit probe: {mark} {n} | R bone {right} | L bone {left} | weapon {weapon} | weight {weight} | "
            f"action {action} mirrored 0")


def blade(grip, vector, off=0.0, rise=0.0):
    return ("grip %.1f %.1f %.1f cm, blade %.3f %.3f %.3f, %.1f deg off forward, %.1f deg rise"
            % (*grip, *vector, off, rise))


class HandFitReaderTest(unittest.TestCase):
    """tools/hand-fit.py: the probe's lines by mark, each bone's most, the blade against the first one drawn."""

    def test_no_probe_lines_give_no_rows(self):
        self.assertEqual(hand_fit.summarise(hand_fit.read_marks("Hands: something else\n")), [])

    def test_a_mark_without_a_weapon_has_bones_only(self):
        rows = hand_fit.summarise(hand_fit.read_marks(line("fists", 0, right="0.10 cm 0.50 deg off") + "\n" +
                                                      line("fists", 1, right="0.30 cm 0.20 deg off")))
        self.assertEqual(len(rows), 1)
        self.assertEqual(rows[0]["frames"], 2)
        self.assertAlmostEqual(rows[0]["right_cm"], 0.30)
        self.assertAlmostEqual(rows[0]["right_deg"], 0.50)
        self.assertNotIn("blade", rows[0])

    def test_a_hand_that_is_not_there_reads_none(self):
        rows = hand_fit.summarise(hand_fit.read_marks(line("fists", 0, left="none")))
        self.assertIsNone(rows[0]["left_cm"])
        self.assertIsNone(rows[0]["left_deg"])

    def test_the_blade_is_measured_against_the_first_mark_with_a_weapon(self):
        text = "\n".join([
            line("fists", 0),
            line("drawn", 0, weapon=blade((1.0, 2.0, 3.0), (0.0, 0.0, 1.0), 90.0, 90.0)),
            line("turned", 0, weapon=blade((1.0, 2.0, 3.0), (0.0, 0.0, 1.0), 90.0, 90.0)),
            line("swing", 0, weapon=blade((1.0, 2.0, 3.0), (0.0, 0.0, 1.0)), action=4),
            line("swing", 1, weapon=blade((4.0, 6.0, 3.0), (0.0, 1.0, 0.0)), action=4),
        ])
        rows = {r["mark"]: r for r in hand_fit.summarise(hand_fit.read_marks(text))}
        self.assertAlmostEqual(rows["drawn"]["blade_turn_deg"], 0.0)
        self.assertAlmostEqual(rows["turned"]["blade_turn_deg"], 0.0)
        self.assertAlmostEqual(rows["swing"]["blade_turn_deg"], 90.0)
        self.assertAlmostEqual(rows["swing"]["grip_move_cm"], 5.0)
        self.assertEqual(rows["swing"]["actions"], [4])
        self.assertEqual(rows["drawn"]["off_forward"], 90.0)

    def test_the_line_in_the_hand_is_read_when_the_line_carries_it(self):
        with_hand = blade((1.0, 2.0, 3.0), (0.0, 0.0, 1.0)) + ", in the hand 0.100 -0.200 0.975"
        rows = hand_fit.summarise(hand_fit.read_marks(line("drawn", 0, weapon=with_hand)))
        self.assertEqual(rows[0]["in_hand"], (0.1, -0.2, 0.975))
        rows = hand_fit.summarise(hand_fit.read_marks(line("drawn", 0, weapon=blade((1.0, 2.0, 3.0), (0.0, 0.0, 1.0)))))
        self.assertIsNone(rows[0]["in_hand"])

    def test_the_lag_is_the_most_of_the_marks_frames(self):
        text = line("swing", 0, weight="1.50 cm 2.00 deg") + "\n" + line("swing", 1, weight="4.25 cm 1.00 deg")
        self.assertAlmostEqual(hand_fit.summarise(hand_fit.read_marks(text))[0]["weight_cm"], 4.25)

    def test_the_angle_between_two_lines(self):
        self.assertAlmostEqual(hand_fit.angle_between((1, 0, 0), (0, 1, 0)), 90.0)
        self.assertAlmostEqual(hand_fit.angle_between((1, 0, 0), (1, 0, 0)), 0.0)
        self.assertAlmostEqual(hand_fit.angle_between((1, 0, 0), (-1, 0, 0)), 180.0)
        self.assertEqual(hand_fit.angle_between((0, 0, 0), (1, 0, 0)), 0.0)


if __name__ == "__main__":
    unittest.main()
