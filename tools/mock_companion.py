"""Mock of the Android companion app: sends glucose data via AppMessage to the Pebble emulator.

Sends the same keys as BloodSugarListenerService.sendLastGlucoseReadingToPebble().
Run with the Python interpreter of the pebble-tool installation (it ships libpebble2), e.g.:
  ~/.local/share/uv/tools/pebble-tool/bin/python tools/mock_companion.py --glucose 7.4 --trend FLAT
The emulator's pypkjs port is read from /tmp/pb-emulator.json (written by `pebble install --emulator`).
"""
import argparse, json, math, time, uuid

from libpebble2.communication import PebbleConnection
from libpebble2.communication.transports.websocket import WebsocketTransport
from libpebble2.services.appmessage import AppMessageService, Uint8, Int32, ByteArray

WATCHFACE_UUID = uuid.UUID("4d585f01-9d00-42c9-99c1-2da8c0852005")
KEY = dict(GLUCOSE_VALUE=0, AUTO_MODE_STATUS=1, TIMESTAMP=2, HISTORY=3, TREND=4,
           AWAIT_VALUES=5, PHONE_BATTERY=6, SNOOZE=7, FITNESS_METERS=8, FITNESS_SECONDS=9, BACKGROUND_COLOR=10,
           GRAPH_BELOW=11)
TRENDS = ["DOUBLE_UP", "SINGLE_UP", "FORTY_FIVE_UP", "FLAT", "FORTY_FIVE_DOWN",
          "SINGLE_DOWN", "DOUBLE_DOWN", "NONE"]


def history(curve, last, n=120):
    """120 points on a 2-minute grid (like calculateHistoryGraph), value*10, 0 = gap."""
    out = []
    for i in range(n):
        x = i / (n - 1)
        if curve == "rising":
            v = last - 4.0 * (1 - x)
        elif curve == "falling":
            v = last + 4.0 * (1 - x)
        elif curve == "low":
            v = last + 3.0 * (1 - x) ** 2
        else:  # sine
            v = last + 2.0 * math.sin((1 - x) * 2 * math.pi)
        out.append(max(1, min(255, round(v * 10))))
    return bytes(out)


def port(state_file="/tmp/pb-emulator.json"):
    """pypkjs websocket port of the running emulator."""
    with open(state_file) as f:
        data = json.load(f)
    for plat in data.values():
        for ver in plat.values():
            return ver["pypkjs"]["port"]


def build_message(glucose=7.4, trend="FLAT", battery=80, auto=1, curve="sine", snooze=False, hist=None):
    """AppMessage dict with the same keys/types as BloodSugarListenerService."""
    msg = {
        KEY["GLUCOSE_VALUE"]: Int32(round(glucose * 10)),
        KEY["AUTO_MODE_STATUS"]: Uint8(auto),
        KEY["TREND"]: Int32(TRENDS.index(trend)),
        KEY["HISTORY"]: ByteArray(hist if hist is not None else history(curve, glucose)),
        KEY["PHONE_BATTERY"]: Int32(battery),
    }
    if snooze:
        msg[KEY["SNOOZE"]] = Uint8(1)
    return msg


class MockCompanion:
    """Connection to the emulator that plays the role of the Android app."""

    def __init__(self, ws_port=None):
        self.pebble = PebbleConnection(WebsocketTransport(f"ws://127.0.0.1:{ws_port or port()}/"))
        self.pebble.connect()
        self.pebble.run_async()
        self.received = []
        self.svc = AppMessageService(self.pebble)
        self.svc.register_handler("appmessage", lambda tid, u, d: self.received.append((u, d)))

    def send(self, msg):
        self.svc.send_message(WATCHFACE_UUID, msg)

    def send_reading(self, **kwargs):
        self.send(build_message(**kwargs))

    def send_fitness(self, seconds, meters=None):
        """Workout data like the Strava listener sends it (elapsed seconds, distance in meters)."""
        msg = {KEY["FITNESS_SECONDS"]: Int32(seconds)}
        if meters is not None:
            msg[KEY["FITNESS_METERS"]] = Int32(meters)
        self.send(msg)

    def send_background(self, argb):
        """Background color of the lower half as Pebble GColor ARGB8 (e.g. 0xC0 black, 0xFC yellow)."""
        self.send({KEY["BACKGROUND_COLOR"]: Int32(argb)})

    def send_graph_below(self, below):
        """Graph position: below the glucose value (True) or behind it (False, default)."""
        self.send({KEY["GRAPH_BELOW"]: Int32(1 if below else 0)})

    def close(self):
        self.svc.shutdown()
        self.pebble.transport.ws.close()


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--glucose", type=float, default=7.4, help="mmol/L")
    ap.add_argument("--trend", choices=TRENDS, default="FLAT")
    ap.add_argument("--battery", type=int, default=80)
    ap.add_argument("--auto", type=int, choices=[0, 1], default=1)
    ap.add_argument("--curve", choices=["sine", "rising", "falling", "low"], default="sine")
    ap.add_argument("--snooze", action="store_true")
    ap.add_argument("--loop", type=int, default=0, help="resend every N seconds (0 = send once)")
    a = ap.parse_args()

    mock = MockCompanion()
    while True:
        mock.send_reading(glucose=a.glucose, trend=a.trend, battery=a.battery, auto=a.auto,
                          curve=a.curve, snooze=a.snooze)
        print(f"Sent: {a.glucose} mmol/L, trend {a.trend}, phone battery {a.battery}%, auto mode {a.auto}")
        if not a.loop:
            break
        time.sleep(a.loop)
    time.sleep(1)
    for u, d in mock.received:
        print("Watch ->", u, d)


if __name__ == "__main__":
    main()
