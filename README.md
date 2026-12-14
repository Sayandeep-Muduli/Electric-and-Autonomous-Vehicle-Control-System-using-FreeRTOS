 Electric and Autonomous Vehicle Control System Using FreeRTOS

A simulated embedded vehicle-control prototype using an ESP32 and FreeRTOS. The project demonstrates concurrent sensing, vehicle-control, and monitoring tasks, including ultrasonic obstacle detection and an obstacle-avoidance response.

 Overview

The system models a small electric/autonomous vehicle controller. An ultrasonic sensor measures the distance to an obstacle. When an obstacle is detected within a configured threshold, the controller stops the vehicle, reverses briefly, turns, and resumes checking the path.

The academic report describes a dual-core ESP32 design and the use of RTOS tasks and synchronization mechanisms to organize time-sensitive operations.
 Key Functions

- Ultrasonic distance measurement using an HC-SR04 sensor.
- Obstacle detection and vehicle response.
- Motor control through PWM and a motor driver.
- Steering control using a servo.
- Periodic status/telemetry display.
- FreeRTOS task-based execution and synchronization.

 Hardware and Tools

- ESP32-WROOM-32 / ESP32 DevKit
- HC-SR04 ultrasonic sensor
- Motor driver and DC motors
- Servo motor
- OLED display (where included in the simulation)
- Wokwi simulator
- FreeRTOS
- PlatformIO / Arduino framework (match this to the included project configuration)

 Architecture

The design separates sensing and control work into concurrent tasks. RTOS queues, event groups, and mutexes can be used to coordinate sensor readings, safety events, and shared peripherals. The exact task names, priorities, core assignments, and pin mappings should be checked against the source code and Wokwi diagram in this repository.

 Run / Simulate

If the repository uses PlatformIO:

```bash
# Install PlatformIO (VS Code extension or PlatformIO Core)
pio run
```

Open the project in VS Code with the PlatformIO extension, then start the Wokwi simulation using the included diagram/configuration if present.

If using a Wokwi browser project, open the project in Wokwi and start the simulation there.

 Pin Configuration

Use the actual wiring diagram as the source of truth. Do not assume that example pin numbers in this README match your final circuit. Document the GPIO mapping from the included Wokwi diagram or `diagram.json` here before publishing.

 Safety and Limitations

This is an educational simulation/prototype, not a road-ready vehicle controller. Simulated sensor values and motor outputs do not establish real-world braking performance, functional safety, or automotive reliability. Verify all wiring, thresholds, timing, and control behaviour in simulation before demonstrating the project.

 Contributors

Collaborative academic project. The implementation was reconstructed from the project report and screenshots for repository preparation; it should be tested against the intended Wokwi setup before being presented as a verified working build.

 Future Improvements

- Add additional sensors and sensor-fusion logic.
- Add CAN-bus communication between controller modules.
- Improve battery-state estimation and monitoring.
- Add automated tests for obstacle and emergency-stop scenarios.
- Validate timing and control behaviour with repeatable measurements.
