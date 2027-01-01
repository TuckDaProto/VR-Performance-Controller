# What is VRPC?

VRPC is a Dynamic Resolution program for VR! Basically, You choose a framerate that you want VR to run at, And VRPC's main job is to make sure you're getting close to that framerate at all times whilst keeping the graphics at a reasonable quality.

## Compatibility

This only works with SteamVR currently, Which means this unfortunately won't work if you're using software such as WiVRn to connect your headset to your PC. That said, Here's some softwares that are confirmed to work with this:

- SteamLink (duh)
- ALVR
- Virtual Desktop
- Meta Horizon Link (If using it with SteamVR)

Also, Game compatiblity is spotty right now, Since I've mainly only been testing this in VRChat to get it working (Worst case scenario I guess). If you find issues in other games, Or find ones that VRPC doesn't work in, Let me know!

# Content

(Come back to this section later if you're unsure about something in the software)

### AI Disclaimer

While the UI and way VRPC functions was by-and-large designed by me, Much of the code was created with AI, So...  Some of the code files are probably still a bit messy.

## --Modes--
<img width="476" height="131" alt="Screenshot 2027-01-01 001031" src="https://github.com/user-attachments/assets/e14b79fc-7c9a-426c-b6de-a7079ae7554a" />

When you launch VRPC, You might notice a colored bar at the top that says something like "Mode: SteamVR Menu" or "Mode: Normal". The next thing you might find is that this can't be changed for some reason.

Don't worry, This doesn't mean VRPC is broken; In fact, If these modes didn't exist, VRPC would be MUCH worse of an experience to use. Let me explain how they work:

### Mode: Normal

This means VRPC is working normally, As in it's simply doing it's job of changing your resolution to hit your FPS target.

### Mode: CPU Bottleneck

This kicks in whenever VRPC thinks you're significantly "CPU-Bottlenecked", Meaning that your CPU is getting less FPS than your GPU. Unfortunately, VRPC can't do much about your CPU running slow, So instead it ups your resolution a bit to compensate.

### Mode: Visual Balance

Sometimes, VRPC might have to go to a very low resolution to hit your FPS target. Since that isn't ideal in most circumstances, VRPC will stick to a slightly higher resolution (1200p by default) unless that would make your GPU go under 25-ish FPS. You can tell that that's happening when this mode shows up.

### Mode: VRAM Limited

This one was a REAL headache to figure out on the backend. Anyway, You'll see this either when your GPU's VRAM is getting full, Or when VRPC needs to "transition" to a high resolution by going to a lower one first. It does this because when a resolution change happens, The inital resolution AND the one getting changed to need to fit within VRAM for you to not stutter or even sometimes crash.

### Mode: SteamVR Menu

This shows up when you have your SteamVR menu open, And VRPC will simply stop changing the resolution until you close it. This is because the performance readings VRPC uses can get VERY innaccurate when you're not looking at your game.

### Mode: Loading Screen

If VRPC detects that you're in a loading screen, This mode enables and VRPC will not only stop resolution changes, But will also keep your resolution at something conservative so that you don't lag once you finally load in.

## --Performance Stats--
<img width="475" height="191" alt="Screenshot 2027-01-01 001120" src="https://github.com/user-attachments/assets/97e6552b-613d-427f-951b-ff5c25b823d3" />

In the main section of the UI, There's some colored progress bars that show a few performance metrics to help you understand what's happening better; And you can change what's shown by clicking on one of the bars! Here's what they do:

### Estimated Framerate (?? FPS)

This shows what VRPC thinks your framerate is, But not necessarily what it actually is. The reason for that is because for the life of me I couldn't find a way to grab the actual displayed framerate in VR (OpenVR supposedly exposes it, But in practice the data is very innaccurate) 

Anyway, In my testing, As long as you aren't trying to use Motion Smoothing/Syncrhonous Spacewarp, It should be pretty accurate. The way I got this to work was by running the GPU and CPU render times through an algoritim I derived from doing some Linear Regression

### GPU Budget Used (??%)

(I really need to rename this so people stop getting confused) This is [GPU Render Time]/[Target FPS's Frametime] as a percent. That means that if it's lower than 100%, Your GPU is getting MORE FPS than your target, And if it's higher than 100%, Your GPU is getting LESS FPS than your target.

### Resolution (????p)

You've heard of stuff like "720p", "1080p", And "1440p" Right? This works exactly the same way, With the number shown being the height of your current render resolution measured in pixels. Your first thought might be that this doesn't work for VR since the screen is a square, But remember - In VR there's two screens, Not just one.

### Resolution Scale (??%)

This is the actual metric that SteamVR uses, And I wish it didn't because:

- The same percent can mean different things on different PCs
- The same percent can mean different things on different headsets
- The same percent can mean different things on different VR softwares
- The same percent can mean different things with different streaming settings
- (Basically, It's tough to troubleshoot other people's VR setups when they tell me a percentage that could mean literally anything)

Anyway, This is [Current Resolution's Pixel Count]/[Default Resolution's Pixel Count] as a %, With the default resolution being usually either your headset's "native" resolution or the current streaming resolution of whatever VR software you're using (For Virtual Desktop and ALVR this is controlled by the graphics quality you've set, With Godlike/Extreme being the highest)

### VRAM Usage (??%)

This is [Current GPU Memory Used]/[Total GPU Mamory Avaliable] as a percent. From my testing, Resolution changes start getting risky if this is above 85%.

### Estimated VRAM Limit (????p)

This is the calculated max resolution that VRPC thinks can comfortably fit in your VRAM at any given time, Measured in vertical pixels.

## --Settings--
<img width="477" height="547" alt="Screenshot 2027-01-01 001159" src="https://github.com/user-attachments/assets/b8c2ef54-551d-4d21-aafb-a860db6a9c83" />

### Performance Preset

To keep things easy to use, VRPC will ask what Preset you want to use on startup; Here's the main options:

- Low - [Refresh Rate] FPS Target
- Medium - 60 FPS Target
- High - 45 FPS Target
- Ultra - 30 FPS Target

There's also a Custom Preset option in the settings menu if you'd like something more specific. Make sure to use a high refresh rate for the best experience! (some of these framerates will look stutery at lower refresh rates)

### Target Resolution (????p)

This is your "Perferred Resolution". VRPC will always try to keep your quality at least this high as long as this setting doesn't make your GPU go down to about ~25 FPS or less

### VRAM Headroom (%)

Ok, This one's a bit complicated. This is the % of the calculated VRAM amount that can be specifically allocated to resolution that VRPC isn't allowed to use. Did you get all that? Lemme say it again a little differently: [VRAM Headroom %]/[Amount of VRAM that can be allocated to resolution] is the amount of VRAM that VRPC can't use.

Basically, The larger this value is, The less stutters you'll have while using VRPC, But this also lowers the max resolution VRPC can use. (To see the max resolution, Look at the "Estimated VRAM Limit" progress bar)

### Minimum Temporary Resolution (????p)

Sometimes, VRPC needs to go to a lower resolution before transitioning to a higher one to prevent VRAM stutters. This is the lowest resolution that VRPC is allowed to go to during these transitions.

Essentially, The lower this is, The more noticeable these transitions can be. That said, the higher this is, The more VRAM headroom it adds, So be careful about turning this up if you don't have much VRAM.

### Start with SteamVR

By turning this on, VRPC will automatically open (and close) with SteamVR!

### Motion Smoothing

Having this turned on changes VRPC's presets to be optimized for use with Motion Smoothing/Syncrhonous SpaceWarp, Along with enabling the setting in SteamVR. (It is NOT garunteed that that last part will work)

### Aggressive Mode

This is for people who want the framerate to stay closer to the target. I only recommend this for people with at least 12 GB of VRAM though, Since it can cause some extra stuttering if you don't have enough.

### Resolution Boundary

If you turn this on, VRPC will "remember" resolutions that caused frame drops and stop from going to them for a time. This especially useful for GPUs that have 6 GB or less of VRAM, So it's turned on automatically for those.

# Extra Stuff

## Development Status

VRPC is currently in Beta currently, So the main changes I'll be making from here on out will be bugfixes and feature requests from you guys. I'd like to put this on Steam eventually, But it'd be a bit daunting for me to do that as of now, So we'll see where things go!

## Project Structure

- `cross-platform/controller` - Main C++ controller
- `cross-platform/core` - More C++ controller stuff
- `cross-platform/third-party` - Other repos VRPC uses
- `cross-platform/ui` - Avalonia UI code
