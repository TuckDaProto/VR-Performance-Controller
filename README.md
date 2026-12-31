# So, How does it work?

You choose a framerate that you want VR to run at, And VRPC's main job is to make sure you're getting close to that framerate at all times whilst keeping the graphics at a reasonable quality; The way it achieves this is mostly by changing your resolution as you play.

## A couple disclaimers before you use:

This only works with SteamVR currently, Which means this won't work if you're using software such as WiVRn to connect your headset to your PC unfortunately. That said, Here's some softwares that are confirmed to work with this:

- SteamLink (duh)
- ALVR
- Virtual Desktop
- Meta Horizon Link (If using it with SteamVR)

Also, Much of the code for this project was created with AI, So..  It's a tad messy currently. The UI and how the specific ways the program works was almost completely designed by me though.

## Development Status

VRPC is currently in Beta currently, So the main changes I'll be making from here on out will be bugfixes and feature requests from you guys. I'd like to put this on Steam eventually, But it'd be a bit daunting for me to do that as of now, So we'll see where things go.

## Project Structure

- `cross-platform/controller` - Main C++ controller
- `cross-platform/core` - More C++ controller stuff
- `cross-platform/ui` - Avalonia UI code