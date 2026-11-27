# Remapper

A native Linux application for translating controller inputs into other controller, mouse, and keyboard outputs.

The first development milestone is a live input monitor, with initial testing focused on:

- 8BitDo Pro 3 in Switch mode, over Bluetooth and USB
- Nintendo Switch Pro Controller, over Bluetooth and USB
- Button, stick, trigger, gyro, and accelerometer reporting where supported by the controller, connection mode, firmware, and Linux input stack

## Project direction

Remapper is intended to provide:

- Controller detection and live input monitoring
- Button, axis, and trigger remapping
- Motion controls mapped to a virtual right stick or mouse
- Configurable sensitivity, calibration, smoothing, and activation bindings
- Saved per-game or per-controller profiles

## Technology

The initial implementation uses C++17, Qt 6 Widgets, SDL3 for controller input, and (in a later milestone) Linux `uinput` for virtual input devices.

## Build status

This repository is at the initial development stage. Sensor support and virtual-device output will be verified on real hardware before being described as supported.

## Planned milestones

1. Detect supported controllers and display live buttons, axes, and available motion sensors.
2. Create virtual controller and mouse/keyboard outputs.
3. Add a flexible mapping engine.
4. Implement gyro-to-right-stick and gyro-to-mouse controls.
5. Add profiles, settings, and distributable Linux packages.
