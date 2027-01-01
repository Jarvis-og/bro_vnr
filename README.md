# BRO - Buddy Robot on Campus

BRO is an autonomous mobile robot developed at VNR VJIET to help people move around campus. This repository contains the ROS 2 software for the robot base, sensor integration, localization, and autonomous navigation.


## System overview

BRO uses a differential-drive base. A Jetson computer runs ROS 2 and coordinates the sensors, wheel odometry, state estimation, and navigation. An STM32 microcontroller handles the wheel motors and encoder feedback.

The navigation data flow is:

1. The 2D lidar publishes laser scans on `/scan`.
2. The STM32 reads encoder signals and reports wheel ticks over serial.
3. ROS 2 converts wheel ticks into odometry on `/odom`.
4. The MPU6050 publishes inertial data on `/imu/data`.
5. `robot_localization` fuses odometry and IMU yaw data with a 2D EKF.
6. Nav2 localizes the robot on a saved occupancy map, plans a route to a goal, and sends velocity commands on `/cmd_vel`.
7. The motor driver forwards velocity commands to the STM32, which controls the wheels.

The repository configures a 2D lidar, MPU6050 IMU, wheel encoders, and a differential-drive base. The bringup launch file includes static transforms for `base_link` to `imu_link` and `laser`.

## Repository layout

| Path | Purpose |
| --- | --- |
| `STM_Jetson_BRO.ino` | STM32 firmware for motor control, PID wheel-speed control, and encoder reporting |
| `src/motor_control/` | ROS 2 serial motor driver and encoder-based odometry node |
| `src/imu_mpu/` | MPU6050 ROS 2 driver publishing `/imu/data` |
| `src/robot_local_bringup/` | Robot sensor, motor, odometry, and EKF launch configuration |
| `src/bro_slam/` | SLAM and Nav2 launch files, localization/navigation parameters, RViz configurations, and occupancy maps |
| `src/sllidar_ros2/` | Slamtec lidar driver Git submodule |
| `*.pgm`, `*.yaml` | Occupancy-grid map images and map metadata |

## Requirements

The software is built as a ROS 2 colcon workspace. The repository includes Python ROS 2 packages and the Slamtec ROS 2 lidar driver as a Git submodule.

You will need:

- A ROS 2 installation with `colcon`
- ROS 2 packages referenced by the launch files, including Nav2, `robot_localization`, and `slam_toolbox`
- A Jetson computer connected to the robot hardware
- An STM32 board flashed with `STM_Jetson_BRO.ino`
- A Slamtec-compatible 2D lidar
- An MPU6050 IMU and wheel encoders

The handwritten operating notes use ROS 2 Humble. The repository does not declare a ROS 2 distribution in its package metadata, so confirm that the installed ROS 2 and Nav2 versions match the robot setup.

## Setup

Clone the repository with its lidar driver submodule:

```bash
git clone --recurse-submodules https://github.com/Jarvis-og/bro_vnr.git
cd bro_vnr
```

If you already cloned the repository without submodules:

```bash
git submodule update --init --recursive
```

Build the ROS 2 packages from the workspace root:

```bash
source /opt/ros/humble/setup.bash
colcon build --symlink-install
source ~/bro_vnr/install/setup.bash
```

The operating notes use ROS 2 Humble on the Jetson. If the workspace is in a different location, update the setup path.

Install any missing ROS dependencies for the selected distribution before building.

## Power up and check hardware

1. Check that the battery is connected to the XT60 battery connector.
2. Turn on the red hardware safety switch behind the battery casing. Set it to the `I` side.
3. Check the cabinet LEDs to confirm the hardware has powered up:
   - Buck converter: red LED
   - Motor driver: yellow LEDs
   - MPU6050, toward the front-right: green LED
   - STM32, toward the front: blue LED
   - Lidar-USB bridge, toward the rear-left: green LED
   - NVIDIA Orin Nano, first level: green LED
4. Connect the Orin Nano's DisplayPort-to-HDMI adapter to an HDMI monitor if the touch display is not attached.
5. Wait for the Orin Nano to boot and show its desktop.

## Connect from a host PC

Connect the host PC and Orin Nano to the same Wi-Fi network. Find the Orin Nano's IP address, then check the connection from the host:

```bash
ping <ROBOT_IP>
```

If the host cannot reach the robot, check that both devices are on the same network and try again.

To open a terminal on the Orin Nano over SSH:

```bash
ssh bro@<ROBOT_IP>
```

On first connection, accept the SSH host key only after confirming that the address belongs to the robot. Authenticate with the credentials configured on the Orin Nano. Do not store passwords in this repository.

## Configure and verify ROS 2 communication

The host PC and Orin Nano need matching ROS 2 network settings. On both devices, add the following lines to the shell startup file (for Bash, `~/.bashrc`):

```bash
source /opt/ros/humble/setup.bash
source ~/bro_vnr/install/setup.bash
export ROS_DOMAIN_ID=26
export ROS_LOCALHOST_ONLY=0
export RMW_IMPLEMENTATION=rmw_cyclonedds_cpp
```

Open a new terminal or source the file on both devices:

```bash
source ~/.bashrc
```

Check that the Orin Nano and host PC can discover each other's ROS 2 topics:

1. On the Orin Nano, start a test publisher:

   ```bash
   ros2 run teleop_twist_keyboard teleop_twist_keyboard
   ```

2. In another terminal on the Orin Nano, list the topics and confirm that `/cmd_vel` is present:

   ```bash
   ros2 topic list
   ```

3. On the host PC, run `ros2 topic list` and confirm that `/cmd_vel` is also visible.

If `/cmd_vel` is missing from the other device, check the Wi-Fi connection, matching `ROS_DOMAIN_ID`, `ROS_LOCALHOST_ONLY=0`, and the RMW implementation on both machines.

## Hardware and serial configuration

The bringup launch file defaults to:

| Device | Default setting |
| --- | --- |
| STM32 motor controller | `/dev/ttyACM0` at `115200` baud |
| Lidar | `/dev/ttyUSB0` at `460800` baud |
| Lidar frame | `laser` |
| Lidar channel | `serial` |

The STM32 firmware uses a 50 Hz wheel PID loop and sends left/right encoder totals over serial. The ROS 2 motor driver sends differential-drive velocity commands to the microcontroller.

If your device paths differ, pass the launch arguments when starting robot bringup:

```bash
ros2 launch robot_local_bringup bro_bringup.launch.py \
  port:=/dev/ttyACM0 baud:=115200 \
  serial_port:=/dev/ttyUSB0 serial_baudrate:=460800
```

Confirm the actual device paths with the hardware connected. The device names can change between systems or after reconnecting USB devices.

## Run the robot

### 1. Start sensors, motors, odometry, and state estimation

In a terminal on the robot:

```bash
source /opt/ros/humble/setup.bash
source install/setup.bash
ros2 launch robot_local_bringup bro_bringup.launch.py
```

This starts the MPU6050 node, wheel odometry node, EKF filter, serial motor driver, and lidar driver, plus the static sensor transforms.

### 2. Start Nav2 localization and navigation

In a second terminal:

```bash
source /opt/ros/humble/setup.bash
source install/setup.bash
ros2 launch bro_slam nav2.launch.py
```

The current launch file loads `src/bro_slam/maps/DSP_to_p223_map.yaml`. The map and navigation parameters are selected in `src/bro_slam/launch/nav2.launch.py`. To use another supplied map, update that launch file to point to the corresponding map YAML.

### 3. Send a navigation goal

In RViz, initialize the robot pose to match its real-world position and orientation on the loaded map. Once the pose is set, give the robot its Nav2 goal position. The robot uses the lidar scan and local/global costmaps for obstacle-aware path following.

## Launch files and configuration

- `robot_local_bringup/launch/bro_bringup.launch.py` starts robot hardware drivers and EKF state estimation.
- `bro_slam/launch/nav2.launch.py` starts the map server, AMCL, planner, controller, behavior, smoothing, waypoint, and collision-monitor nodes.
- `bro_slam/launch/slam.launch.py` starts `slam_toolbox` for mapping workflows.
- `bro_slam/launch/amcl.launch.py` starts map-based localization against the `DSP_lab` map.
- `robot_local_bringup/config/ekf.yaml` configures 2D sensor fusion at 50 Hz.
- `bro_slam/config/tb_localization.yaml` configures AMCL.
- `bro_slam/config/tb_navigation.yaml` configures Nav2, including the differential-drive MPPI controller, costmaps, velocity smoothing, and collision monitoring.

## ROS topics

| Topic | Message / role |
| --- | --- |
| `/scan` | Lidar `LaserScan` input to localization and obstacle handling |
| `/imu/data` | MPU6050 inertial measurements |
| `/wheel_ticks` | Left and right encoder totals from the motor driver |
| `/odom` | Wheel-based odometry, fused with IMU yaw by the EKF |
| `/cmd_vel` | Velocity commands sent to the motor driver |

## Map files

Each occupancy map is stored as a PGM image with a YAML metadata file. The YAML file sets the map image, resolution, origin, and occupied/free thresholds. Keep each YAML file next to its matching PGM file.

The navigation launch currently selects `DSP_to_p223_map.yaml`. The repository also contains other maps; select the one that matches the intended operating area before launching Nav2.

## Troubleshooting

- **Lidar does not start:** Check the lidar USB device path, baud rate, and permissions. The launch defaults to `/dev/ttyUSB0` and `460800`.
- **Motor driver cannot open serial:** Check the STM32 USB device path and baud rate. The launch defaults to `/dev/ttyACM0` and `115200`.
- **Robot does not move toward a goal:** Confirm that `/scan`, `/odom`, and `/tf` are available, the correct map is loaded, and the initial pose is set in RViz.
- **Localization appears incorrect:** Confirm that the map matches the physical area and that the lidar and IMU transforms match the sensor mounting.
- **Costmap is not visible in RViz:** In the RViz panel, open the relevant **Costmap** display section and set **Durability** to **Transient Local**.


