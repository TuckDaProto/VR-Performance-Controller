# VR Performance Controller (VRPC)

VRPC is an adaptive resolution controller for SteamVR.

It dynamically adjusts rendering resolution based on GPU
performance, available VRAM, and user-selected performance
targets.

## Features

- Automatic SteamVR resolution adjustment
- GPU frame-time monitoring
- VRAM-aware resolution limits
- Adaptive performance presets
- CPU bottleneck detection
- Resolution Boundary learning
- Aggressive Mode
- Motion Smoothing integration
- Customizable performance dashboard
- Avalonia-based user interface

## Project Structure

- `cross-platform/controller` - Main C++ controller
- `cross-platform/core` - Resolution control algorithms
- `cross-platform/ui` - Avalonia user interface

## Development Status

VRPC is currently in alpha development.

Features and behavior may change between versions.