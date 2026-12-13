# Mini Biped 4 - MuJoCo Model

This directory contains the MuJoCo model of Mini Biped 4, a biped robot using two MD-300-150 three-axis motor units.

## Directory Structure

```text
MuJoCo/
├── README.md
├── MiniBiped.xml
└── assets/
    └── *.stl
```

`MiniBiped.xml` is the MJCF model. The `assets/` directory contains the 26 STL meshes referenced by the model. Keep the XML file and the assets directory in the same parent directory.

## Installation and Usage

Install MuJoCo using Python:

```bash
python -m pip install mujoco
```

From the root of the MiniBiped4 repository, run:

```bash
cd MuJoCo
python -m mujoco.viewer --mjcf=MiniBiped.xml
```

Alternatively, launch the viewer using `python -m mujoco.viewer` and drag and drop the XML file into the viewer window.

## Model Specifications

| Parameter | Value |
| --- | --- |
| Motor units | MD-300-150 × 2 |
| Actuated joints | 6 (3 per leg) |
| Total modeled mass | 249 g |
| Simulation timestep | 0.001 s (1 ms) |
| Gravity | 9.81 m/s² |
| Integrator | implicitfast |
| Position actuator gain (kp) | 8.0 |
| Position actuator damping gain (kv) | 0.05 |
| Actuator torque limits | ±0.8 N·m |

The model includes the mass, center of mass, and inertia tensor of each modeled component. Closed-loop leg linkages are represented using eight equality connect constraints (four per leg). The STL meshes are defined in millimeters and scaled to meters in MJCF. Robot-to-robot collisions are disabled, while contact with the floor is enabled.

## Actuator Control Ranges

All control inputs are target joint angles in radians.

| Actuator | Minimum (rad) | Maximum (rad) |
| --- | ---: | ---: |
| `servoL1_pos` | -0.53 | 1.57 |
| `servoL2_pos` | -0.78 | 0.53 |
| `servoL3_pos` | -0.78 | 0.78 |
| `servoR1_pos` | -1.57 | 0.53 |
| `servoR2_pos` | -0.53 | 0.78 |
| `servoR3_pos` | -0.78 | 0.78 |

The default joint angles and actuator targets are zero. Actuator targets can be adjusted in the Control panel of the MuJoCo viewer. This model alone does not implement a walking or balance controller.

## References

- [MuJoCo Python documentation](https://mujoco.readthedocs.io/en/stable/python.html)
- [3D printed parts and assembly](../3DP-STL)
