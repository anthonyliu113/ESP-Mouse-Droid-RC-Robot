# ESP-Mouse-Droid-RC-Robot

A Star Wars MSE-6 "mouse droid" replica built around two ESP32 boards linked by a custom ESP-NOW radio protocol, with Ackermann steering, closed-loop-free motor control, onboard audio, and a fully field-calibratable remote.

## Overview

This project is a two-part system: a handheld **remote** (ESP32-S3) and the **droid** itself (ESP32-S3-Zero), communicating over a low-latency ESP-NOW link rather than Bluetooth or Wi-Fi/UDP. The droid drives two N20 gear motors through a TB6612FNG dual H-bridge, steers a single front axle with a hobby servo (Ackermann-style geometry), and plays sound effects through a DFPlayer Mini MP3 module. The remote reads two analog sticks plus three switches, supports in-field joystick calibration saved to flash, and shows live link/telemetry status on an onboard character LCD.

## Features

- **Custom ESP-NOW control link** — a compact 6-byte packet (throttle, steering, mode, sound, aux) sent at 50 Hz, with send-status callbacks used to track link health on the remote.
- **300ms failsafe watchdog** — if the droid stops receiving packets, it immediately zeroes both motors (coast) and re-centers the steering servo, rather than continuing on stale commands.
- **Ackermann steering** — a single servo drives the front axle geometry, with signed joystick input mapped and mirrored so stick-left corresponds to a true left turn.
- **Independent motor trims** — left/right drive channels can each be scaled in software to correct for real-world motor speed mismatch.
- **In-field joystick calibration** — holding the AUX switch at boot walks the user through a guided center/min/max calibration sequence on the LCD, storing results in flash (via `Preferences`) so they survive reflashing.
- **Change-triggered audio** — sound effects fire once per button press (edge-triggered on the packet's `sound` byte) instead of retriggering every packet, so playback stays clean.
- **Onboard status LED (droid)** — a WS2812 cycles through boot/peripheral/link states (purple → blue → cyan → red/green) for quick visual debugging without a serial monitor.
- **Live telemetry LCD (remote)** — shows connection state and the exact packet being transmitted (throttle, steering, mode, sound, aux) in real time.

## Hardware

| Component | Role |
|---|---|
| ESP32-S3 | Remote control unit |
| Waveshare ESP32-S3-Zero | Droid brain |
| TB6612FNG | Dual DC motor driver |
| 2x N20 1000RPM gear motors | Drivetrain |
| Hobby servo | Ackermann front-axle steering |
| DFRobot DFPlayer Mini | MP3 audio playback |
| Character LCD (serial) | Remote status display |
| 2x analog joysticks + 3 switches | Remote input |

*(Battery and full wiring/enclosure details — add once finalized.)*

## How It Works

### Control packet
Remote and droid share an identical `ControlPacket` struct (throttle, steering, mode, sound, aux as compact ints), keeping both sketches in lockstep and making the protocol trivial to extend later.

### Failsafe
The droid timestamps every received packet. If more than 300ms passes without a new one, it treats the link as lost, stops both motors, and centers the steering — a simple, deterministic watchdog rather than relying on any "connection lost" signal from the radio itself.

### Calibration
Because analog joysticks vary board-to-board, the remote supports a guided calibration mode (hold AUX at power-on) that averages 32 samples per step to filter noise, walks through center/throttle-extremes/steering-extremes via LCD prompts and a single button, and persists the results to flash so a fresh sketch upload doesn't wipe calibration.

### Audio
Sound playback is edge-triggered — a clip fires only when the incoming `sound` byte changes — so holding the button doesn't spam the DFPlayer with repeated play commands.

## Repository Structure

```
/remote     - ESP32-S3 remote control sketch
/droid      - ESP32-S3-Zero droid sketch
/docs       - wiring notes, photos, and video
```

*(Update paths once uploaded.)*

## Build & Flash

1. Install Arduino-ESP32 core 3.x and the `DFRobotDFPlayerMini` library.
2. Flash `/droid` to the ESP32-S3-Zero with USB CDC on boot enabled; note the MAC address printed on boot.
3. Paste that MAC into the `droidMac[]` array in `/remote`, then flash `/remote` to the ESP32-S3.
4. On first boot, hold the AUX switch to run joystick calibration.

## Media

*(Photos/video of the finished droid go here.)*

## Status

Core RC system, steering, failsafe, and audio are complete and working. Remaining: battery upgrade and internal wire management.
