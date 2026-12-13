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
           AWAIT_VALUES=5, PHONE_BATTERY=6, SNOOZE=7, FITNESS_METERS=8, FITNESS_SECONDS=9)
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


def port():
    with open("/tmp/pb-emulator.json") as f:
        data = json.load(f)
    for plat in data.values():
        for ver in plat.values():
            return ver["pypkjs"]["port"]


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

    pebble = PebbleConnection(WebsocketTransport(f"ws://127.0.0.1:{port()}/"))
    pebble.connect()
    pebble.run_async()
    svc = AppMessageService(pebble)
    svc.register_handler("appmessage", lambda tid, u, d: print("Watch ->", u, d))

    while True:
        msg = {
            KEY["GLUCOSE_VALUE"]: Int32(round(a.glucose * 10)),
            KEY["AUTO_MODE_STATUS"]: Uint8(a.auto),
            KEY["TREND"]: Int32(TRENDS.index(a.trend)),
            KEY["HISTORY"]: ByteArray(history(a.curve, a.glucose)),
            KEY["PHONE_BATTERY"]: Int32(a.battery),
        }
        if a.snooze:
            msg[KEY["SNOOZE"]] = Uint8(1)
        svc.send_message(WATCHFACE_UUID, msg)
        print(f"Sent: {a.glucose} mmol/L, trend {a.trend}, phone battery {a.battery}%, auto mode {a.auto}")
        if not a.loop:
            break
        time.sleep(a.loop)
    time.sleep(1)


if __name__ == "__main__":
    main()
