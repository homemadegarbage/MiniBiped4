# Mini Biped 4 - 3D Printed Parts and Assembly

<img src="images/overview.webp" alt="Completed Mini Biped 4" width="600">

## 3D Printed Parts

The following 3D printed parts are required to build one Mini Biped 4.

| STL file | Quantity | Notes |
| --- | ---: | --- |
| [arm1.stl](arm1.stl) | 2 | |
| [arm2.stl](arm2.stl) | 4 | |
| [arm3.stl](arm3.stl) | 2 | |
| [arm4.stl](arm4.stl) | 2 | |
| [body1.stl](body1.stl) | 1 | |
| [body2.stl](body2.stl) | 1 | |
| [foot.stl](foot.stl) | 2 | |
| [pin.stl](pin.stl) | 12 | |
| [spacer.stl](spacer.stl) | 4 | Spacers for mounting the control board |
| **Total** | **30** | |

## Assembly

### Screws

- Use M2 screws for assembly.
- M2 self-tapping screws were used to fasten `body1` and `body2` together.

### Initial Motor Angles

Set all motor angles to 0° when assembling the legs. In this position, the thigh and lower leg are each at 45°, as shown in the side view below.

| Front view | Side view |
| :---: | :---: |
| <img src="images/front.webp" alt="Front view" width="400"> | <img src="images/side.webp" alt="Side view showing leg geometry" width="400"> |

### Anti-Slip Foot Pads

Attach a non-slip sheet to the sole of each foot to improve traction and prevent slipping during walking.

<img src="images/滑り止め.jpg" alt="Anti-slip foot pads" width="500">

## Motor Connections

Connect the motors to the control board as follows. Left and right refer to the robot's own left and right sides.

| Leg motor | Connector |
| --- | --- |
| Right leg | CN6 |
| Left leg | CN4 |

<img src="images/controller.webp" alt="Control board and motor connections" width="500">

## Control Board and Battery Mounting

Use four 3D printed spacers (`spacer.stl`) to mount the control board. Refer to the following photos for the mounting arrangement and cable routing.

**Battery:** [KYPOM K6 3S 11.1V 360mAh 35C LiPo Battery (Amazon)](https://link.amazon/B00keXqZz)

| Top view | Rear view |
| :---: | :---: |
| <img src="images/top.webp" alt="Top view of the control board" width="400"> | <img src="images/rear.webp" alt="Rear view showing the battery mounting" width="400"> |

<img src="images/rear-detail.webp" alt="Rear mounting and cable routing detail" width="500">
