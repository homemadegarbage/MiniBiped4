# Mini Biped 4 – Arduino Controller

Wi-Fi walking controller for Mini Biped 4, based on the Mini Pupper 4 control board and two MD-300-150 three-axis motor units. A smartphone or computer can control the robot directly from a web browser without an external Wi-Fi router.

- Forward and backward walking, turning, and sideways walking (strafing).
- Adjustable gait playback speed and browser-based motor offset calibration.
- Walking uses precomputed motion tables and does not require an IMU.

## Hardware

See the [3D printing and assembly guide](../3DP-STL) for mechanical assembly and battery mounting.

| Leg | Board connector | Calibration axes |
| --- | --- | --- |
| Right | CN6 | 1: Hip roll, 2: Thigh, 3: Knee |
| Left | CN4 | 4: Hip roll, 5: Thigh, 6: Knee |

Left and right refer to the robot's own sides.

> [!WARNING]
> Uploading this Arduino sketch will overwrite the original Mini Pupper 4 firmware.
> The official Mini Pupper 4 app will no longer work with this custom firmware.
> Currently, a method to restore the original firmware has not been confirmed.
> Please proceed at your own risk.

## Arduino Setup

Use the following development environment:

| Item | Version / setting |
| --- | --- |
| Arduino IDE | 1.8.19 |
| ESP32 board package (by Espressif Systems) | 2.0.17 |
| Board | ESP32S3 Dev Module |

1. Install Arduino IDE 1.8.19.
2. In **File > Preferences**, add the following URL to **Additional Boards Manager URLs**:

   ```text
   https://espressif.github.io/arduino-esp32/package_esp32_index.json
   ```

3. Open **Tools > Board > Boards Manager**, search for `esp32` by Espressif Systems, and install version **2.0.17**.
4. Download this entire sketch folder, keeping its name `MiniBiped_Controller_AP` and preserving the `src` subfolder. Open `MiniBiped_Controller_AP.ino` in Arduino IDE.
5. Select **Tools > Board > ESP32S3 Dev Module**.
6. Connect the control board to your computer via USB, select its serial port under **Tools > Port**, and upload the sketch.

The sketch uses libraries included with the ESP32 board package and the bundled motor driver source files. No additional third-party Arduino libraries are required by the included source.

## Wi-Fi Connection

Power on the robot and connect your smartphone or computer to the robot's Wi-Fi access point.

| Item | Value |
| --- | --- |
| SSID | `MiniBiped-Walk` |
| Password | `minibiped` |
| Controller URL | <http://192.168.4.1/> |

Open the controller URL in your browser. If your device reports that the Wi-Fi network has no internet access, remain connected to the robot's network.

**Complete offset calibration before attempting to walk for the first time.**

## Walking Control

<img src="images/controller-home.webp" alt="Mini Biped 4 walking controller home page" width="360">

| Control | Function |
| --- | --- |
| Walk / Turn (left joystick) | Up/down: forward/backward; left/right: turn. Diagonal inputs combine walking and turning. |
| Strafe (right joystick) | Move sideways to the left or right. |
| Cycle − / + | Decrease or increase gait playback speed. |
| Connected | Shows the browser connection status. |
| Offset calibration | Opens the calibration page. |

Release both joysticks to stop walking. The controller also requests a stop if the control connection is lost.

**Cycle** is a playback speed multiplier, not a duration in seconds. The default is 1.0, and it can be adjusted from 0.3 to 2.0 in steps of 0.1. Larger values play the gait faster. Changes are saved automatically.

## Offset Calibration

Motor offsets compensate for differences between the motor's zero position and the mechanical reference position of each assembled leg. Calibrate all six axes before walking. Do not copy the offset values from another robot.

Tap **Offset calibration** at the bottom of the home page, or open <http://192.168.4.1/calibration>.

<img src="images/offset-calibration.webp" alt="Offset calibration page showing six motor axes and save controls" width="360">

### Calibration procedure

1. Support the robot securely with its legs free to move. Tap **Start calibration (release all motors)**. Walking is disabled in calibration mode.
2. Set the **Calibration current limit** if needed (default: 300 mA), and tap **Apply**.
3. Tap **Motor zero / all axes 0°** to move all six motors toward the zero-angle reference pose using the current offsets. The pose buttons move the axes from their current positions at up to 10°/s.
4. Adjust the offset of each axis until the mechanical pose matches the Motor zero reference photo below. Check that the left and right legs are symmetric, the thigh links are vertical, the lower leg links are horizontal, and the soles are level.
5. Use the **−1° / −0.1° / +0.1° / +1°** buttons or enter an offset directly. Use **Move** to activate an individual motor if it is released. Adjust in small increments and allow the links to settle before checking the alignment.
6. Optionally tap **Right-angle pose** to check the alignment in the 45° leg configuration shown below. Return to **Motor zero / all axes 0°** to recheck the reference pose if needed.
7. Tap **Save offsets** and confirm that saving is complete. Tap **Exit and hold pose** to return to the home page while holding the current measured pose.

If necessary, tap **Release all motors** to stop applying motor torque during adjustment. Support the robot before releasing the motors.

### Reference poses

| Motor zero / all axes 0° | Right-angle pose (45° leg geometry) |
| :---: | :---: |
| <img src="images/motor-zero.webp" alt="Motor zero reference with vertical thigh and horizontal lower leg" width="400"> | <img src="images/right-angle-pose.webp" alt="Reference leg geometry with thigh and lower leg at approximately 45 degrees" width="400"> |

Use the **Motor zero** pose as the primary reference for offset adjustment. The Right-angle pose is useful for checking the leg geometry at a second position.

The calibration screen uses the following base angles (before applying offsets):

| Axis | Joint | Motor zero | Right-angle pose |
| --- | --- | ---: | ---: |
| 1 (CN6) | Right hip roll | 0° | 0° |
| 2 (CN6) | Right thigh | 0° | +45° |
| 3 (CN6) | Right knee | 0° | +45° |
| 4 (CN4) | Left hip roll | 0° | 0° |
| 5 (CN4) | Left thigh | 0° | −45° |
| 6 (CN4) | Left knee | 0° | −45° |

### Offset values and storage

The motor command is calculated as:

```text
Commanded angle = Pose angle + Offset
```

The screen displays the base pose angle, offset, measured motor angle and motor temperature for each axis. Only the six offset values are saved as offsets; the Right-angle pose angles are not added to the saved values. Saved offsets are restored after restarting the controller.

| Button | Function |
| --- | --- |
| Save offsets | Store the six offsets in ESP32 non-volatile storage (NVS). |
| Reload saved offsets | Restore the saved values. Release all motors first. |
| Export JSON | Download the current offset values as a JSON file. |
| Import JSON | Load a previously exported offset file. Release all motors first, check the resulting pose, and save. |
| Back up device storage | Download a read-only backup of the stored offsets in the MiniBiped NVS namespace (`minibiped`). |

The offset values shown in the screenshot are examples from one robot, not universal calibration settings.

## MuJoCo Simulation

The walking controller uses precomputed gait tables in `src/ControllerTables.h`, with playback and mixing in `src/ControllerPlayback.h`.

`ControllerSource.json` and `SimulationValidation.json` contain supporting gait and simulation data. See the [MuJoCo model](../MuJoCo) for the robot simulation files.

## License

The original Mini Pupper 4 firmware license is included in [LICENSE.MangDang](LICENSE.MangDang).
