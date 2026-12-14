# CamAPSFX2Pebble
A system to monitor blood glucose on a Pebble smartwatch for people on a closed-loop therapy with [CamAPS FX](https://camdiab.com/) and [Freestyle Libre CGM](https://www.freestyle.abbott/ch-de/home.html). Developed for my specific setup with a Samsung Galaxy S24 (Android 14) and a Pebble Time Steel.

The system consists of the following components:
* **Android App:** Scrapes glucose measurements from the official CamAPS FX app notification (the only way to get live measurements), caches them (for 4 hours), and sends them to the Pebble watchface.
* **Pebble Watchface**: Shows glucose, trend, and alerts.
* **Pebble App "Snoozer"**: Allows you to snooze an alarm by pushing a hardware button. A separate app is required because a watchface cannot intercept hardware button presses.

## Functionality
!["Pebble Watchface Screenshot"](docs/pebble_screenshot.jpeg)

The watchface displays data received from the phone:
* Graphical history of the last 120 minutes. Blue line for the target range (4.0 - 10.0 mmol/L), red for values outside this range.
* Battery status for the watch (left) and phone (right). Warning color (Red) at <= 20% (phone) and <= 10% (watch).
* Large display of the current glucose value and trend (arrows).
* Time (supports 24h/12h styles based on watch settings) and date.
* Alert state, if currently relevant.
* Snooze time left, if the current alarm is snoozed.
* An indicator when the auto mode is off.

### Alerts
1.  **Trigger:** Once a threshold is crossed, a specific vibration pattern is triggered.
2.  **Repetition:** If the alert is not snoozed, the vibration repeats every 30 seconds until the user takes action or the condition is cleared.
3.  **Hysteresis (Safety Buffer):** To avoid "flip-flopping" due to measurement noise, an alert is only cleared once the value improves by a defined buffer (e.g., a hypo alert triggered at 3.1 is only cleared at 3.3).
4.  **Snooze:** A **triple shake** of the watch silences the current alert. The remaining snooze time is displayed in the UI.
5.  **Smart Snooze:** When improving from a `STRONG HYPO` to a `MILD HYPO`, an existing snooze is maintained to avoid redundant alarms while the glucose is recovering.
6.  **Connection Loss:**
    *   **Warning:** If no data is received within the expected window (2.5 - 10 min, depending on trend), the glucose value turns **RED**.
    *   **Critical:** If data is missing for another 5 minutes, the watch triggers a `NO CONNECT` alert, shows **"N/A"**, and clears the graph.
7.   **Sensor Error (No Value):** If the phone sends a glucose value of `0.0` (e.g., sensor warm-up or failure), the watch triggers a `NO VALUE` alert. This condition has the highest selection priority.

| Alert Type | Condition | Snooze Duration | Repeat Interval |
| :--- | :--- | :--- | :--- |
| **NO_VALUE** | No value from sensor ("---\") | 30 min. | 30 sec. |
| **HYPO_STRONG** | < 3.1 mmol/L | 10 min. | 30 sec. |
| **HYPO_MILD** | < 4.0 mmol/L | 20 min. | 30 sec. |
| **FALLING_URGENT**| < 4.5 mmol/L + Double Down | 20 min. | 30 sec. |
| **HYPER** | > 10.0 mmol/L | 30 min. | 30 sec. |
| **NO_CONNECT** | Connection lost (> 5-15 min) | 30 min. | 30 sec. |

### Strava Activity Monitor (Experimental)
When Strava is used to record an activity (e.g., running), the lower part switches to a sport view: the current pace is shown as large main value with "min/km" below, distance and elapsed time in one line underneath (from one hour on as h:mm). The glucose area shrinks a bit to make room. Before the first distance is known, the elapsed time is the main value. The view ends 15 seconds after the last workout data.

### Android App
!["Android App Screenshot"](docs/android_screenshot.jpeg)
The Android app acts as a bridge between the CamAPS FX app and your Pebble watch. It displays current status and logs for debugging purposes.

## Getting Started

### 1. Build and Install the Android App
*   Open the `/android` directory in **Android Studio**.
*   Build the APK and install it on your smartphone.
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
`tools/tests/test_watchface_emulator.py` builds the watchface, installs it in the emulator, sends scenarios via the mock (in range, hypo, strong hypo, falling urgent, high, no value, auto mode off, low phone battery, snooze) and compares the upper half of each screenshot with a reference image in `tools/tests/golden/`.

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
| `SNOOZE`  | `int8` | `1` | Activates snooze when an alarm is active. Triggered by the Pebble "Snoozer" app or triple-shake gesture. |

#### Incoming (Phone -> Watch)
| Key | Type | Description |
| :--- | :--- | :--- |
| `GLUCOSE_VALUE` | `int32` | Current glucose value multiplied by 10 (e.g., `55` for 5.5 mmol/L). `0` represents "No Value". |
| `TREND` | `int32` | Current trend arrow ID (0-7). See `GlucoseTrend` enum in source. |
| `HISTORY` | `data` | Binary data (120 bytes) representing 120 minutes of glucose values (1 byte per minute). |
| `PHONE_BATTERY` | `int32` | Percentage of the smartphone's battery (0-100). |
| `AUTO_MODE_STATUS`| `int8` | Indicator for system automation status. |
| `TIMESTAMP` | `int32` | Unix timestamp of the measurement on the phone. |


## Compatibility
The system was developed for a specific setup. Compatibility with other devices or Android versions may vary.
*   **Tested Phone:** Samsung Galaxy S24 with Android 14.
*   **Tested Watch:** Pebble Time Steel.
*   **Future Support:** Support for Pebble Time 2 is planned.

## License & Disclaimer
This project is open-source, licensed under the MIT license. **Use at your own risk.** CGM data on smartwatches is for informational purposes only and does not replace professional medical diagnosis or the official CGM display.
