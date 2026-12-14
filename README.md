# CamAPSFX2Pebble
A system to monitor blood glucose on a Pebble smartwatch for people on a closed-loop therapy with [CamAPS FX](https://camdiab.com/) and [Freestyle Libre CGM](https://www.freestyle.abbott/ch-de/home.html). Developed for my specific setup with a Samsung Galaxy S24 (Android 14) and a Pebble Time Steel.

The system consists of the following components:
* **Android App:** Scrapes glucose measurements from the official CamAPS FX app notification (the only way to get live measurements), caches them (for 4 hours), and sends them to the Pebble watchface.
* **Pebble Watchface**: Shows glucose, trend, and alerts.
* **Pebble App "Snoozer"**: Allows you to snooze an alarm by pushing a hardware button (e.g. via Quick Launch). A separate app is required because a watchface cannot intercept hardware button presses. It closes itself after 1.5 s at the latest.

## Functionality
!["Watchface in different situations"](docs/watchface_screens.png)

*Emulator screenshots: in range, hypo, falling fast, high, no value, auto mode off, snoozed hypo, high at night, sport view, hypo during a workout, graph below the value, low phone battery.*

The watchface displays data received from the phone:
* **Status row:** battery of the watch (watch icon, left) and phone (phone icon, right), red at <= 10% (watch) and <= 20% (phone). In the middle the age of the glucose value ("jetzt", "3 min"), red when the value is stale. A crescent moon while the night thresholds are active.
* **Alert banner:** while an alert is active, the status row is replaced by a colored banner with the alert ("HYPO", "HYPO!!", "FALLING FAST", "HIGH", "NO VALUE", "NO CONNECT") and the remaining snooze time on the right ("zZ 18'"). Red for low alerts, orange for high, gray for missing data, yellow "AUTO OFF" when the auto mode is off.
* Large display of the current glucose value and trend arrow.
* **Graph** of the last 4 hours (120 values, one every 2 minutes) with the target range as a green band (4.0 - 10.0 mmol/L, at night up to 13.0). Blue line inside the range, red below, orange above, a dot for the current value. Shown behind the glucose value (default) or below it, selectable in the Android app.
* Time (24h/12h based on the watch settings) and date with weekday ("Mo 14.12.") on a background color selectable in the Android app (black, white, blue).

### Design study: more variety in the lower half
`DESIGN_VARIANT` in `pebble-watchface/src/c/ui_bottom.h` switches the lower half (time and date) at compile time. `0` is the current design and the default; the other variants are a study and not selectable in the app yet:

| Variant | Name | Lower half |
| :--- | :--- | :--- |
| 1 | Wechselzeile | Large time; the line below changes every minute: date, average of the last 4 h, share in the target range, steps today, calendar week. Small dots show the position. |
| 2 | Tagesfarbe | Minutes in an accent color that follows the time of day (morning yellow, day blue, evening orange, night violet), date, thin day progress line. |
| 3 | Zeit im Ziel | Time, date and share in range ("91 %") in one row, colored bar of the last 4 h: red below, green in range, orange above. |
| 4 | Analog | Small analog clock left, digital time, date and steps right. |

Steps come from Pebble Health (`capabilities: health`); without health data the steps are left out (variant 4 shows the 4 h average instead). The sport view and the upper half are the same in all variants. For emulator screenshots, `-DDESIGN_DEMO_STEPS=6240` (or a `#define`) shows a fixed step count, because the emulator has no health data.

### Alerts
1.  **Trigger:** Once a threshold is crossed, a specific vibration pattern is triggered.
2.  **Repetition:** If the alert is not snoozed, the vibration repeats every 30 seconds until the user takes action or the condition is cleared.
3.  **Hysteresis (Safety Buffer):** To avoid "flip-flopping" due to measurement noise, an alert is only cleared once the value improves by a defined buffer (e.g., a hypo alert triggered at 3.1 is only cleared at 3.3).
4.  **Snooze:** A **triple shake** (tap) of the watch silences the current alert. The remaining snooze time is displayed in the banner. Alternatively:
    *   **Snoozer app** (Quick Launch): sends the snooze via the phone to the watchface.
    *   **Without the phone:** if the watchface is left and comes back within 8 seconds while an alert is active (Snoozer app, or Select + Back), this counts as snooze. A longer absence does not snooze.
5.  **Smart Snooze:** When improving from a `STRONG HYPO` to a `MILD HYPO`, an existing snooze is maintained to avoid redundant alarms while the glucose is recovering.
6.  **Connection Loss:**
    *   **Warning:** If no data is received within the expected window (2.5 - 10 min, depending on trend), the glucose value turns **RED**.
    *   **Critical:** If data is missing for another 5 minutes, the watch triggers a `NO CONNECT` alert, shows **"N/A"**, and clears the graph.
7.  **Night mode (23:00 - 07:00):** The hyper threshold is 13.0 mmol/L (cleared at 12.5) instead of 10.0. A snooze started at night lasts 90 minutes for HYPER, NO CONNECT and NO VALUE; hypo alerts keep their short snooze.
8.   **Sensor Error (No Value):** If the phone sends a glucose value of `0.0` (e.g., sensor warm-up or failure), the watch triggers a `NO VALUE` alert. This condition has the highest selection priority.

| Alert Type | Condition | Snooze Duration | Repeat Interval |
| :--- | :--- | :--- | :--- |
| **NO_VALUE** | No value from sensor ("---") for 30 s | 30 min. (night: 90 min.) | 30 sec. |
| **HYPO_STRONG** | < 3.1 mmol/L | 10 min. | 30 sec. |
| **HYPO_MILD** | < 4.0 mmol/L | 20 min. | 30 sec. |
| **FALLING_URGENT**| < 4.5 mmol/L + Double Down | 20 min. | 30 sec. |
| **HYPER** | > 10.0 mmol/L (night: > 13.0) | 30 min. (night: 90 min.) | 30 sec. |
| **NO_CONNECT** | Connection lost (> 5-15 min) | 30 min. (night: 90 min.) | 30 sec. |

### Strava Activity Monitor (Experimental)
When Strava is used to record an activity (e.g., running), the lower part switches to a sport view: the current pace is shown as large main value with "min/km" below, distance and elapsed time in one line underneath (from one hour on as h:mm). The glucose area shrinks a bit to make room. Before the first distance is known, the elapsed time is the main value. The view ends 15 seconds after the last workout data.

### Android App
!["Android App Screenshot"](docs/android_screenshot.jpeg)
The Android app acts as a bridge between the CamAPS FX app and your Pebble watch. It displays current status and logs for debugging purposes. Under "Watchface" you choose the background color of the lower half (to match the strap) and whether the graph is shown behind or below the glucose value. Both settings are sent with every glucose value, so the watch gets them again after a reinstall.

## Getting Started

### 1. Build and Install the Android App
*   Open the `/android` directory in **Android Studio**.
*   Build the APK and install it on your smartphone. Debug builds are signed with the debug keystore in `android/app/debug.keystore`, so APKs built on different machines can update each other. (An app installed with an older, random debug key has to be uninstalled once.)
*   **Grant Permissions:**
    *   **Notification Access:** The app needs this to read glucose measurements from the CamAPS FX notification.
    *   **Disable Battery Optimization:** To ensure the background service isn't killed, add the app to the "Never sleeping apps" list.
*   The app will automatically start the bridge service once opened.

### 2. Build and Install Pebble Apps
You can build the Pebble apps using the [Pebble SDK](https://github.com/pebble-dev/pebble-tool):
*   **Watchface:** Navigate to `/pebble-watchface` and run `pebble build`. Install the resulting `.pbw` file.
*   **Snoozer:** Navigate to `/pebble-snoozer` and run `pebble build`. Install the resulting `.pbw` file.
*   Alternatively, you can sideload the `.pbw` files directly via the Pebble/Rebble app.

### 3. Test in the Emulator (without the Android App)
`tools/mock_companion.py` mocks the Android app and sends glucose value, trend, history, phone battery and auto mode to the watchface running in the emulator.

```sh
cd pebble-watchface
pebble build && pebble install --emulator basalt
# libpebble2 ships with pebble-tool, so use its Python interpreter:
~/.local/share/uv/tools/pebble-tool/bin/python ../tools/mock_companion.py --glucose 3.6 --trend DOUBLE_DOWN --curve falling --battery 15 --auto 0
pebble screenshot --emulator basalt
```

Options: `--glucose` (mmol/L), `--trend` (`DOUBLE_UP` … `DOUBLE_DOWN`, `NONE`), `--curve` (`sine`, `rising`, `falling`, `low`), `--battery`, `--auto` (0/1), `--snooze`, `--loop N` (resend every N seconds).

#### Automated emulator tests
`tools/tests/test_watchface_emulator.py` builds the watchface, installs it in the emulator, sends scenarios via the mock (in range, hypo, strong hypo, falling urgent, high, no value, auto mode off, low phone battery, snooze, graph below, snooze by a short absence, night thresholds, sport view) and compares the upper half of each screenshot with a reference image in `tools/tests/golden/`.

```sh
~/.local/share/uv/tools/pebble-tool/bin/python -m unittest discover -s tools/tests -v
```

* `UPDATE_GOLDEN=1` rewrites the reference images after an intended UI change (check them before committing).
* `SKIP_INSTALL=1` reuses an already running emulator.
* Screenshots of failing tests are written to `tools/tests/output/`.
* The GitHub Actions workflow `watchface-emulator-tests.yml` runs the suite on every change to the watchface or the tools.

If `pebble install --emulator` fails with `Connection refused` on a machine without IPv6, pypkjs could not open its websocket on `::`. Changing `WSGIServer(("", self.port)` to `WSGIServer(("0.0.0.0", self.port)` in `pypkjs/runner/websocket.py` of the pebble-tool installation fixes it.

## Architecture

### Communication API (AppMessage)

The system uses the Pebble `AppMessage` protocol for bidirectional communication.

#### Outgoing (Watch -> Phone)
| Key | Type | Value | Description |
| :--- | :--- | :--- | :--- |
| `AWAIT_VALUES` | `int8` | `1` | Sent during watchface initialization to request the latest state from the phone. |
| `SNOOZE` (Snoozer app) | `int8` | `1` | Sent by the Snoozer app; the phone forwards it to the watchface as `SNOOZE`. |

#### Incoming (Phone -> Watch)
| Key | Type | Description |
| :--- | :--- | :--- |
| `GLUCOSE_VALUE` | `int32` | Current glucose value multiplied by 10 (e.g., `55` for 5.5 mmol/L). `0` represents "No Value". |
| `TREND` | `int32` | Current trend arrow ID (0-7). See `GlucoseTrend` enum in source. |
| `HISTORY` | `data` | Binary data (120 bytes) representing 120 minutes of glucose values (1 byte per minute). |
| `PHONE_BATTERY` | `int32` | Percentage of the smartphone's battery (0-100). |
| `AUTO_MODE_STATUS`| `int8` | Indicator for system automation status. |
| `SNOOZE` | `int8` | Snooze the current alert (forwarded from the Snoozer app). |
| `FITNESS_SECONDS` | `int32` | Elapsed workout time from the Strava notification (sent at most every 10 s). |
| `FITNESS_METERS` | `int32` | Workout distance in meters (sent when it grows). |
| `BACKGROUND_COLOR` | `int32` | Background color of the lower half as Pebble GColor8 ARGB byte. |
| `GRAPH_BELOW` | `int32` | `1` = graph below the glucose value, `0` = behind it (default). |
| `TIMESTAMP` | `int32` | Reserved, currently not sent. The watch uses the time of reception as age of the value. |

The protocol is deliberately simple: no acknowledgements or retries for glucose values, every message replaces the previous state. Missing data is detected on the watch by timeouts (value turns red, then `NO CONNECT`). Settings are sent four times (after 0, 2, 5 and 15 s) when changed in the app.


## Compatibility
The system was developed for a specific setup. Compatibility with other devices or Android versions may vary.
*   **Tested Phone:** Samsung Galaxy S24 with Android 14.
*   **Tested Watch:** Pebble Time Steel.
*   **Future Support:** Support for Pebble Time 2 is planned.

## License & Disclaimer
This project is open-source, licensed under the MIT license. **Use at your own risk.** CGM data on smartwatches is for informational purposes only and does not replace professional medical diagnosis or the official CGM display.
