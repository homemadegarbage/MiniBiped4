# Mini Biped 4

Mini Biped 4 is a compact bipedal robot developed by [HomeMadeGarbage](https://homemadegarbage.com/), based on the Mini Pupper 4 hardware by MangDang.

The robot uses two MD-300-150 three-axis motor units, providing six actuated joints in a simple 3D-printed mechanical structure.

<img src="3DP-STL/images/overview.webp" alt="Mini Biped 4 robot" width="600">

> [!WARNING]
> Uploading this Arduino sketch will overwrite the original Mini Pupper 4 firmware.
> The official Mini Pupper 4 app will no longer work with this custom firmware.
> Currently, a method to restore the original firmware has not been confirmed.
> Please proceed at your own risk.

## Features

- Six actuated joints (three per leg)
- 3D-printed body and leg mechanisms
- Forward and backward walking, turning, and sideways walking (strafing)
- Wi-Fi control from a smartphone or computer via a web browser
- Adjustable gait playback speed
- Web-based motor offset calibration and persistent offset storage
- Precomputed walking trajectories without IMU feedback
- MuJoCo simulation model with closed-loop leg linkages

## Repository Contents

| Directory | Description |
| --- | --- |
| [3DP-STL](3DP-STL/) | STL files for 3D printing, required parts, assembly instructions, and motor wiring. |
| [MuJoCo](MuJoCo/) | MJCF robot model and STL mesh assets for physics simulation. |
| [MiniBiped_Controller_AP](MiniBiped_Controller_AP/) | Arduino firmware, Wi-Fi walking controller, and motor offset calibration guide. |

## Getting Started

1. [Print the parts and assemble the robot](3DP-STL/README.md).
2. [Set up Arduino IDE and upload the controller firmware](MiniBiped_Controller_AP/README.md#arduino-setup).
3. Connect to the robot's Wi-Fi access point (`MiniBiped-Walk`, password: `minibiped`) and open <http://192.168.4.1/> in a web browser.
4. [Calibrate all six motor offsets](MiniBiped_Controller_AP/README.md#offset-calibration) before attempting to walk.
5. Use the on-screen joysticks to control the robot.

## Web Controller

The ESP32-S3 hosts its own Wi-Fi access point, so no external Wi-Fi router is required.

<img src="MiniBiped_Controller_AP/images/controller-home.webp" alt="Mini Biped 4 web controller" width="320">

See the [Arduino controller documentation](MiniBiped_Controller_AP/README.md) for setup, walking controls, and calibration instructions.

## Simulation

The [MuJoCo model](MuJoCo/README.md) includes the robot's geometry, mass and inertia properties, joint actuators, and closed-loop linkage constraints. It can be loaded into the standard MuJoCo viewer for simulation and further controller development.

## Credits

- **HomeMadeGarbage** — Mini Biped 4 mechanical design, simulation, and walking controller.
- **MangDang** — Mini Pupper 4 hardware and original firmware. The original firmware license is included in [LICENSE.MangDang](MiniBiped_Controller_AP/LICENSE.MangDang).

For more projects, visit [HomeMadeGarbage](https://homemadegarbage.com/).
