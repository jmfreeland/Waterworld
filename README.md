# Waterworld

Run Waterworld.exe on Windows 10 (1803 or newer) or Windows 11. It requests the high-performance GPU. The single executable contains the shaders and C++ runtime.

The sky starts at 17:36, facing sunset. A full day takes 12 minutes by default. Watch [15 seconds of evening](Evening.mp4) at the fastest sky speed with clouds at 3x and waves at normal speed.

For a hands-free flight press **P**, **B**, then **F11**. The camera climbs from the wave tops, turns over the ocean and descends over about 40 seconds. Tap **M** to replace the simulated rhythm with live input.

![Golden hour](sunset.png)

## Time and atmosphere

Press **L** to hold the light you like. Clouds and mist keep moving. Press **G** three times from the default to freeze cloud motion too. Press **L** again to resume the solar clock. Hold **J** or **K** to find a specific time. The title bar shows the simulated 24-hour clock, day length and cloud speed.

![Twilight mist](twilight.png)

The sun sets ahead of the starting camera and rises behind it. The moon follows the opposite arc. Turn around to watch sunrise, or hold **K** until about 05:00 to see the moon over the original view. Hold **[** to open gaps in the clouds. The orbit and twilight colours are artistic approximations, independent of location and calendar date.

![Aurora](moonlight.png)

## Controls

| Input | Action |
|---|---|
| WASD | Move horizontally relative to your heading |
| Q / E | Descend toward the moving surface or climb to 240 m |
| Shift / Ctrl | Boost or slow down |
| Left drag / wheel | Pan the view or zoom |
| P | Toggle cinematic flight. Move or drag to take over |
| C | Cruise forward at the current heading. Drag to steer |
| R | Reset camera and stop automated flight |
| Space | Launch a wave eight metres ahead |
| H | Toggle automatic bass rings (off at launch) |
| L | Pause or resume time of day |
| - / + | Slower or faster sky. Day lengths are 1, 3, 6, 12, 30, 60 or 1440 minutes |
| J / K | Hold to scrub backward or forward. Leaves the sky paused |
| N | Skip 12 simulated hours |
| Page Down / Page Up | Lower or raise the current sun or moon along its arc. Leaves the sky paused |
| G | Cycle cloud and mist speed through 1x, 3x, 8x and frozen. Storm winds multiply movement |
| F | Cycle light mist, thick fog and clear air |
| [ / ] | Decrease or increase cloud cover. Storm weather overrides this setting |
| Comma / period | Decrease or increase audio mix in 5% steps. Default 20% |
| T | Toggle storm with higher waves, rain and occasional lightning flashes |
| B / M | Toggle silent demo or default recording input. Each replaces the other |
| Up / Down | Raise or lower input sensitivity |
| Left / Right | Adjust wave amplitude |
| 1 / 2 / 3 / 4 | 1, 2, 4 (default), or 8 water shading samples per pixel |
| V | Toggle vertical sync |
| F11 / Esc | Toggle full screen or leave it. Esc in windowed mode closes the app |
| F1 | Show keyboard controls |

The window title shows input status, signal strength, gain, visual mix, mist setting, cloud cover, wave amplitude, target camera height, flight mode, quality and FPS.

## Audio

Select the interface or mic in Windows Sound before connecting. The default input must accept 48 kHz mono PCM through Windows. Reduce gain if the level stays near 100%. The app processes samples in memory without monitoring, saving or transmitting them. Capture is off at launch. Press M again to disconnect.

Adjust input gain with the arrow keys and visual strength with comma and period. At 0% mix the visual response fades out while the meter stays active. The 20% default gently modulates light through crests, fine surface reflections, spray, foam and the aurora. Bass builds over 0.68 seconds and fades over 1.8 seconds. The high frequencies react faster. Wave height and camera motion stay independent of sound unless you explicitly enable H for surface rings. Space always creates a manual ring.

## Rendering

Three overlapping GPU fields evaluate 304 waves with deep-water dispersion. Their wavelengths range from 26.5 cm to 66 m. Wave phases use world coordinates, so crossing the old 192 m boundary no longer repeats a patch of ocean. Each field moves in whole blocks of texels as you fly. Foam from the previous frame is reprojected into the new window, where it drifts and decays.

For a wide view, hold Shift and E until the title shows 240 m, drag upward to look down, and scroll out. Compare the [previous surface](Aerial-before.png), [current surface](Aerial.png) and [storm view](Aerial-storm.png).

![Overhead view at 240 m](Aerial.png)

The sky uses a curved-atmosphere scattering lookup, high cirrus and a 48-step volumetric cloud layer with cellular erosion, self-shadowing and approximate multiple scattering. Wind shear, rising cells and erosion reshape cloud banks over time. Drifting sea mist scatters the sky and direct light close to the surface. A projected cloud shadow map controls light shafts and direct light on the sea. A shared HDR panorama supplies the water reflections. The final pass adds bloom and tone mapping.

![Daylight](daylight.png)

This is an open-ocean approximation. Short waves fade at distance, and extreme steepness can fold the mesh or briefly clip the low camera. The camera follows an estimate of the surface. There is no underwater, seabed or shoreline simulation.

The compression model draws on [Real-time Animation and Rendering of Ocean Whitecaps](https://liris.cnrs.fr/Documents/Liris-5812.pdf). Local ripple modulation takes inspiration from [Dynamic Wave Trains](https://doi.org/10.1111/cgf.70495).

## Development

Run build.cmd with Visual Studio C++ x64 tools and a Windows SDK installed. The following PowerShell commands run hidden renders with simulated input. Each replaces preview.bmp and reports the adapter in build/gpu.txt.

```powershell
Start-Process .\Waterworld.exe -ArgumentList '--test night fly' -Wait -WindowStyle Hidden
Start-Process .\Waterworld.exe -ArgumentList '--test storm low' -Wait -WindowStyle Hidden
Start-Process .\Waterworld.exe -ArgumentList '--test night tour bench' -Wait -WindowStyle Hidden
Start-Process .\Waterworld.exe -ArgumentList '--test night tour bench ultra' -Wait -WindowStyle Hidden
```

Run **build.cmd check** to compile the optional Windows Media Foundation test utility. Run **build\CheckTime.exe** for a 1,800-frame comparison of wave and camera state across two clock speeds. The **--film** option replaces Evening.mp4 with a silent 720p preview and verifies decoding. Use **--verify** to check an existing video. The test utility is separate from the standalone app.

For stills, **--test hour=18.4 age=22 fog** sets a fixed solar hour, advances weather by 22 seconds and uses thick mist. **--test cycle** runs the sky at one minute per day.

Run **node CheckTiling.cjs** to check the overhead image for repeated wave patterns on both axes at 192 m. Use **--test quiet aerial noon** for the 240 m view or **--test quiet oblique** for the 184 m view. Pass **preview** to build.cmd to compile build\Waterworld.exe while the main executable is in use.

Run **node CheckAudio.cjs** after building to compare night renders at 4.95 seconds. This checks that the simulated input at zero mix matches silence and that the default mix has a smaller impact than full strength. Node is only needed for this check. The test replaces preview.bmp.

Bench runs render at 1920 x 1080 with 60 warm-up frames followed by 900 measured frames, synchronizing every 60 frames. Read build/bench.txt after each run. The benchmark uses 1x shading or 8x with ultra. It excludes presentation and uses a fixed simulation step. Live frame rates depend on resolution, refresh rate, power and thermals.
