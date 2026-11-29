# ESP-Mouse-Droid-RC-Robot

A Star Wars MSE-6 "mouse droid" replica built around two ESP32 boards linked by a custom ESP-NOW radio protocol, with Ackermann steering, open-loop 20 kHz PWM drive, onboard audio, and a field-calibratable remote. All electronics are hand-wired on perfboard.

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
| Parallax-style serial 16x2 LCD | Remote status display |
| 2x analog joysticks + 3 switches | Remote input |
| WS2812 (onboard the S3-Zero) | Droid status LED |
| OVONIC 2S 800 mAh LiPo | Droid battery (upgrade being fitted) |
| Perfboard | All wiring hand-soldered, no custom PCB |

<!-- TODO(Anthony): add a wiring diagram or a labeled photo of the perfboard. -->

## How It Works

### Control packet
Remote and droid share an identical `ControlPacket` struct (throttle, steering, mode, sound, aux as compact ints), keeping both sketches in lockstep and making the protocol trivial to extend later.

### Failsafe
The droid timestamps every received packet. If more than 300ms passes without a new one, it treats the link as lost, stops both motors, and centers the steering — a simple, deterministic watchdog rather than relying on any "connection lost" signal from the radio itself.

### Calibration
Because analog joysticks vary board-to-board, the remote supports a guided calibration mode (hold AUX at power-on) that averages 32 samples per step to filter noise, walks through center/throttle-extremes/steering-extremes via LCD prompts and a single button, and persists the results to flash so a fresh sketch upload doesn't wipe calibration.

### Audio
Sound playback is edge-triggered — a clip fires only when the incoming `sound` byte changes — so holding the button doesn't spam the DFPlayer with repeated play commands.

## Debugging notes

Getting from "compiles" to "drives" took more time than writing the code. The main problems:

- **LEDC channel conflict.** The two 20 kHz motor PWMs and the 50 Hz servo signal all come from the ESP32's LEDC peripheral, and a servo library's channel collided with the motor channels. The fix was driving the servo directly with the Arduino-ESP32 3.x per-pin `ledcAttach()` API at 50 Hz / 14-bit, alongside the motors at 20 kHz / 8-bit.
- **DFPlayer serial timing.** The DFPlayer Mini is picky on its serial link. It's started with ACK disabled and a reset at boot, gets a 1 kΩ series resistor on the S3 TX → DFPlayer RX line, and only receives a play command when the `sound` byte *changes*, not on every 20 ms packet.
- **TB6612 wiring.** STBY and VCC both have to be tied to 3V3, or the outputs stay disabled no matter what the PWM pins do.

- **C3 → S3 move.** The droid started on an ESP32-C3-Zero and moved to the ESP32-S3-Zero. Pins changed (the onboard LED is GPIO21 on the S3, not GPIO10), and so did the MAC address the remote targets.

The WS2812 boot colors (purple → blue → cyan → red/green, orange on radio failure) exist because of these bugs. They show where boot stalls without a serial monitor attached.

## Repository Structure

```
/remote     - ESP32-S3 remote control sketch
/droid      - ESP32-S3-Zero droid sketch
/images     - photos and video
```

## Build & Flash

1. Install Arduino-ESP32 core 3.x and the `DFRobotDFPlayerMini` library.
2. Flash `/droid` to the ESP32-S3-Zero with USB CDC on boot enabled; note the MAC address printed on boot.
3. Paste that MAC into the `droidMac[]` array in `/remote`, then flash `/remote` to the ESP32-S3.
4. On first boot, hold the AUX switch to run joystick calibration.

## Media

<!-- TODO(Anthony): add images/droid.jpg and a short driving clip, then uncomment:
![Mouse droid](images/droid.jpg) -->

## Status

Core RC system, steering, failsafe, and audio are complete and working. Remaining: fitting the 2S LiPo and internal wire management.

## Author

**Anthony Connolly** ([@anthonyliu113](https://github.com/anthonyliu113)), Electrical Engineering, Wentworth Institute of Technology

## License

MIT, see [LICENSE](LICENSE).
