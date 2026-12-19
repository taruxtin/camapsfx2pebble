"""End-to-end tests: watchface in the Pebble emulator, fed by the companion mock.

Each test sends a scenario via tools/mock_companion.py, takes an emulator
screenshot and compares the upper half (graph, glucose value, trend, alerts,
batteries; the clock is excluded) with a reference image in golden/.

Run (needs pebble-tool and SDK installed; uses pebble-tool's Python for libpebble2):
  ~/.local/share/uv/tools/pebble-tool/bin/python -m unittest discover -s tools/tests -v

Environment variables:
  UPDATE_GOLDEN=1    write the current screenshots as new reference images
  PEBBLE_PLATFORM    emulator platform (default: basalt)
  SKIP_INSTALL=1     use the already running emulator with the app installed
"""
import os
import shutil
import subprocess
import sys
import tempfile
import time
import unittest

from PIL import Image, ImageChops

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.dirname(os.path.dirname(HERE))
WATCHFACE = os.path.join(REPO, "pebble-watchface")
GOLDEN = os.path.join(HERE, "golden")
OUTPUT = os.path.join(HERE, "output")
sys.path.insert(0, os.path.dirname(HERE))

import mock_companion  # noqa: E402

PLATFORM = os.environ.get("PEBBLE_PLATFORM", "basalt")
PEBBLE = shutil.which("pebble") or os.path.expanduser("~/.local/bin/pebble")
UPDATE = os.environ.get("UPDATE_GOLDEN") == "1"
SETTLE = 1.5  # seconds for the watch to process a message and redraw

BLACK = (0, 0, 0)


# Emulator screenshots use the display's colour profile (e.g. GColorRed is
# roughly (230, 100, 100)), so colours are matched by hue, not exactly.
def is_red(px):
    r, g, b = px
    return r > 180 and g < 140 and b < 140


def is_blue(px):
    r, g, b = px
    return b > 150 and r < 100

mock = None


def pebble(*args, timeout=180):
    return subprocess.run([PEBBLE, *args], cwd=WATCHFACE, check=True, timeout=timeout,
                          stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)


DAY_TIME = "12:00:00"     # thresholds differ at night (23-7), so pin the clock
NIGHT_TIME = "23:30:00"


def set_clock(hms):
    pebble("emu-set-time", "--emulator", PLATFORM, hms, timeout=60)
    time.sleep(1)


def setUpModule():
    global mock
    if os.environ.get("SKIP_INSTALL") != "1":
        pebble("build")
        pebble("install", "--emulator", PLATFORM)
        time.sleep(3)
    set_clock(DAY_TIME)
    mock = mock_companion.MockCompanion()


def tearDownModule():
    if mock:
        mock.close()


def screenshot():
    fd, path = tempfile.mkstemp(suffix=".png")
    os.close(fd)
    pebble("screenshot", "--emulator", PLATFORM, "--no-open", path, timeout=60)
    img = Image.open(path).convert("RGB")
    img.load()
    os.remove(path)
    return img


def upper_half(img):
    w, h = img.size
    return img.crop((0, 0, w, h // 2))


def blank(img, masks):
    """Paints over regions whose content depends on timing: list of (box, color)."""
    img = img.copy()
    for box, color in masks:
        img.paste(color, box)
    return img


def snooze_box(img):
    """Area of the snooze countdown in the alert box in the middle (see alert_layer_update_proc)."""
    w, h = img.size
    return (w - 48, h // 2 - 9, w - 8, h // 2 + 13)


def time_mask(img):
    """Clock and date below the alert box: they move on while the tests run."""
    w, h = img.size
    return ((0, h // 2 + 13, w, h), BLACK)


def sport_clock_mask(img):
    """Clock and age in the status row of the sport view."""
    w, h = img.size
    return ((w // 2 - 36, 0, w // 2 + 36, 20), (255, 255, 255))


def pixels(img):
    data = img.tobytes()
    return [tuple(data[i:i + 3]) for i in range(0, len(data), 3)]


def count_color(img, match, box=None):
    region = img.crop(box) if box else img
    return sum(1 for px in pixels(region) if match(px))


class WatchfaceScenarios(unittest.TestCase):

    def setUp(self):
        # Neutral baseline so alert/snooze state from previous tests is cleared.
        mock.send_reading(glucose=6.0, trend="FLAT", battery=80, auto=1, curve="sine")
        time.sleep(SETTLE)

    def show(self, **reading):
        mock.send_reading(**reading)
        time.sleep(SETTLE)
        return screenshot()

    def assertAlertMatchesGolden(self, img, name, masks=(), owner=True):
        """The alert box reaches into the lower half: compare the whole screen except clock and date."""
        self.assertMatchesGolden(img, name, masks=[time_mask(img), *masks], owner=owner, full=True)

    def assertMatchesGolden(self, img, name, masks=(), owner=True, full=False):
        """owner=False: compare only, never (re)write the reference image.
        full=True: compare the whole screen instead of the upper half.
        masks: regions painted over before comparing, see blank()."""
        img = blank(img, masks)
        top = img.copy() if full else upper_half(img)
        path = os.path.join(GOLDEN, f"{PLATFORM}-{name}.png")
        if owner and (UPDATE or not os.path.exists(path)):
            os.makedirs(GOLDEN, exist_ok=True)
            top.save(path)
            if not UPDATE:
                self.fail(f"No reference image yet, created {path}. Check it and run again.")
            return
        expected = Image.open(path).convert("RGB")
        diff = ImageChops.difference(top, expected)
        if diff.getbbox() is not None:
            os.makedirs(OUTPUT, exist_ok=True)
            actual_path = os.path.join(OUTPUT, f"{PLATFORM}-{name}-actual.png")
            img.save(actual_path)
            changed = sum(1 for px in pixels(diff) if px != BLACK)
            self.fail(f"{name}: {changed} pixels differ from {path} (screenshot: {actual_path})")

    # --- Scenarios -------------------------------------------------------

    def test_in_range(self):
        img = self.show(glucose=7.4, trend="FORTY_FIVE_UP", curve="sine")
        top = upper_half(img)
        self.assertGreater(count_color(top, is_blue), 50, "graph in target range should be blue")
        self.assertMatchesGolden(img, "in-range")

    def test_hypo_mild(self):
        img = self.show(glucose=3.6, trend="SINGLE_DOWN", curve="falling")
        self.assertAlertMatchesGolden(img, "hypo-mild")

    def test_hypo_strong(self):
        img = self.show(glucose=2.8, trend="FLAT", curve="low")
        self.assertAlertMatchesGolden(img, "hypo-strong")

    def test_falling_urgent(self):
        # Two consecutive readings, like the phone sends them every few minutes.
        mock.send_reading(glucose=4.4, trend="DOUBLE_DOWN", curve="falling")
        time.sleep(SETTLE)
        img = self.show(glucose=4.3, trend="DOUBLE_DOWN", curve="falling")
        self.assertAlertMatchesGolden(img, "falling-urgent")

    def test_falling_urgent_first_reading(self):
        # The alert must use the trend from the same message: the first
        # DOUBLE_DOWN reading below 4.5 already shows "!!!" (fixed in PR #3).
        img = self.show(glucose=4.3, trend="DOUBLE_DOWN", curve="falling")
        self.assertAlertMatchesGolden(img, "falling-urgent", owner=False)

    def test_hyper(self):
        img = self.show(glucose=12.5, trend="SINGLE_UP", curve="rising")
        self.assertAlertMatchesGolden(img, "hyper")

    def test_no_value(self):
        img = self.show(glucose=0.0, trend="NONE", hist=bytes(120))
        self.assertMatchesGolden(img, "no-value")

    def test_no_value_alert_after_30s(self):
        # The NO VALUE alert only fires if the sensor sends 0 for 30 seconds.
        mock.send_reading(glucose=0.0, trend="NONE", hist=bytes(120))
        time.sleep(31)
        self.assertAlertMatchesGolden(screenshot(), "no-value-alert")

    def test_auto_mode_off(self):
        img = self.show(glucose=6.0, trend="FLAT", auto=0)
        self.assertAlertMatchesGolden(img, "auto-off")

    def test_phone_battery_low(self):
        img = self.show(glucose=6.0, trend="FLAT", battery=15)
        w, h = img.size
        self.assertGreater(count_color(img, is_red, (w // 2, 0, w, 20)), 5,
                           "phone battery <= 20% should be red")
        self.assertMatchesGolden(img, "phone-battery-low")

    def test_snooze(self):
        mock.send_reading(glucose=3.6, trend="FLAT", curve="falling")
        time.sleep(SETTLE)
        img = self.show(glucose=3.6, trend="FLAT", curve="falling", snooze=True)
        # Countdown shows "zZ 20'" or "zZ 19'" depending on timing: check it is
        # there (white text on the red alert box), compare the rest with the reference.
        self.assertGreater(count_color(img, lambda px: px == (255, 255, 255), snooze_box(img)), 20,
                           "snooze countdown should be visible")
        self.assertAlertMatchesGolden(img, "snooze", masks=[(snooze_box(img), (255, 255, 255))])


    def leave_and_return(self, seconds):
        """Leaves the watchface (Select opens the launcher) and returns with Back."""
        pebble("emu-button", "--emulator", PLATFORM, "click", "select", timeout=60)
        time.sleep(seconds)
        pebble("emu-button", "--emulator", PLATFORM, "click", "back", timeout=60)
        time.sleep(2.5)

    def test_quick_return_snoozes(self):
        # Snoozer app or Select + Back during an alert: back within 8 s counts as snooze,
        # also without the phone
        self.show(glucose=3.6, trend="FLAT", curve="falling")
        self.leave_and_return(1)
        img = screenshot()
        self.assertGreater(count_color(img, lambda px: px == (255, 255, 255), snooze_box(img)), 20,
                           "short absence during an alert should snooze")

    def test_long_absence_does_not_snooze(self):
        self.show(glucose=3.6, trend="FLAT", curve="falling")
        self.leave_and_return(10)
        img = screenshot()
        self.assertEqual(count_color(img, lambda px: px == (255, 255, 255), snooze_box(img)), 0,
                         "absence longer than 8 s must not snooze")

    def test_graph_below(self):
        # Graph position selected in the app: below the glucose value instead of behind it
        mock.send_graph_below(True)
        try:
            img = self.show(glucose=7.4, trend="FORTY_FIVE_UP", curve="sine")
            self.assertMatchesGolden(img, "graph-below")
        finally:
            mock.send_graph_below(False)
            time.sleep(SETTLE)


class NightScenarios(WatchfaceScenarios.__base__):
    """Night (23-7): higher hyper threshold (13.0) and a crescent moon."""

    show = WatchfaceScenarios.show
    assertMatchesGolden = WatchfaceScenarios.assertMatchesGolden
    assertAlertMatchesGolden = WatchfaceScenarios.assertAlertMatchesGolden

    def setUp(self):
        set_clock(NIGHT_TIME)
        WatchfaceScenarios.setUp(self)

    def tearDown(self):
        mock.send_reading(glucose=6.0, trend="FLAT", curve="sine")
        time.sleep(SETTLE)
        set_clock(DAY_TIME)

    def test_night_no_hyper_below_13(self):
        img = self.show(glucose=12.5, trend="SINGLE_UP", curve="rising")
        self.assertMatchesGolden(img, "night-12.5")

    def test_night_hyper_above_13(self):
        img = self.show(glucose=13.5, trend="SINGLE_UP", curve="rising")
        self.assertAlertMatchesGolden(img, "night-hyper")


class SportScenarios(WatchfaceScenarios.__base__):
    """Sport view: pace as main value, distance and elapsed time below, smaller glucose area."""

    show = WatchfaceScenarios.show
    assertMatchesGolden = WatchfaceScenarios.assertMatchesGolden

    def setUp(self):
        WatchfaceScenarios.setUp(self)

    def tearDown(self):
        mock.send_background(0xC0)  # black, the default
        time.sleep(17)  # fitness mode ends 15 s after the last workout data, which also resets the pace

    def fit(self, seconds, meters=None):
        mock.send_fitness(seconds, meters)
        time.sleep(SETTLE)

    def assertSportMatchesGolden(self, name):
        img = screenshot()
        # the clock in the status row is shown in the sport view only
        self.assertGreater(count_color(img, lambda px: px == BLACK, sport_clock_mask(img)[0]), 20,
                           "clock should be shown in the status row")
        self.assertMatchesGolden(img, name, masks=[sport_clock_mask(img)], full=True)

    def test_sport_hypo(self):
        # Alert during a workout: box in the middle, status row with the clock and the sport view stay visible
        self.fit(5, 0)
        self.fit(1800, 6000)
        self.show(glucose=3.6, trend="SINGLE_DOWN", curve="falling")
        self.fit(3930, 13100)
        self.assertSportMatchesGolden("sport-hypo")

    def test_sport_pace(self):
        # Workout from the start, so the pace is known right away
        self.fit(5, 0)
        self.fit(1800, 6000)
        self.fit(3930, 13100)
        self.assertSportMatchesGolden("sport-pace")

    def test_sport_restart_unknown_pace(self):
        # Watchface (re)started during a workout: no start point, pace shown as --:-- for the first 60 s
        self.fit(5400, 15000)
        self.assertSportMatchesGolden("sport-restart")

    def test_sport_light_background(self):
        # Text switches to black on a light background color selected in the app
        mock.send_background(0xFC)  # yellow
        time.sleep(SETTLE)
        self.fit(5, 0)
        self.fit(1800, 6000)
        self.fit(3930, 13100)
        self.assertSportMatchesGolden("sport-yellow")

    def test_sport_ends_after_15s(self):
        self.fit(5, 0)
        self.fit(3930, 13100)
        time.sleep(17)
        img = screenshot()
        w, h = img.size
        # back to the normal layout: upper half matches the in-range-like baseline, clock below
        self.assertMatchesGolden(img, "sport-ended")


class HistoryEncoding(unittest.TestCase):
    """Unit tests for the mock's history encoding (no emulator needed)."""

    def test_length_and_range(self):
        for curve in ("sine", "rising", "falling", "low"):
            h = mock_companion.history(curve, 7.0)
            self.assertEqual(len(h), 120)
            self.assertTrue(all(1 <= b <= 255 for b in h))

    def test_last_point_is_current_value(self):
        self.assertEqual(mock_companion.history("rising", 7.4)[-1], 74)

    def test_clamped(self):
        self.assertEqual(max(mock_companion.history("falling", 25.0)), 255)


if __name__ == "__main__":
    unittest.main()
