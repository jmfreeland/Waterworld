# Waterworld

Run Waterworld.exe (or Waterworld-Waves.exe for the side-by-side build) on Windows 10 (1803 or newer) or Windows 11. It requests the high-performance GPU. The single executable contains the shaders and C++ runtime.

The sky starts at 17:36, facing sunset. A full day takes 12 minutes by default. Watch [15 seconds of evening](Evening.mp4) at the fastest sky speed with clouds at 3x and waves at normal speed.

For a hands-free flight press **P**, **B**, then **F11**. The camera climbs from the wave tops, turns over the ocean and descends over about 40 seconds. Tap **M** to replace the simulated rhythm with live input.

![Golden hour](sunset.png)

## Moving the camera during a shot

The compact and expanded panels both show four camera buttons. Click **Tour (P)** for the flyover, **Cruise (C)** to steer forward, **Fish (O)** to follow the school or **Jelly (Y)** to orbit a drifting jellyfish. The active button lights up. Click it again to stop. **Tab** hides or restores the panel.

Drag **Camera speed** or tap **F5 / F6** to slow down or speed up in 0.25x steps from 0.25x to 2x. For a slow flyover try **P**, then **F5** twice for 0.50x. This changes the flight and orbit speeds. In Fish mode it adjusts the climb and descent while the heading follows the school. Animal motion, wave timing and the sky clock stay independent.

![Camera controls](Camera.png)

| Input | During P, O or Y |
|---|---|
| Q / E | Descend or climb. Release to hold the new altitude above mean sea level. Large waves can still lift the camera |
| Ctrl / Shift | Move slowly for fine height adjustments or boost to climb quickly |
| Left drag / wheel | Look around independently of the route or change zoom |
| Home | Recenter the view and resume automatic height and default zoom |
| WASD | Take over manual flight |

The two marine cameras adjust pitch as you climb to keep the subject in view. They hold height relative to mean sea level through ordinary chop and lift for clearance over large crests. In forward cruise (C), dragging still steers the flight.

## After dark

For a first look, press **N** soon after launch to skip to the early morning, **L** to hold the light and **Y** to circle the jellyfish. Press **O** for a wider shot of the school. Lower the wave height to 0.5x for a clearer view. Press **Tab** to clear the screen. [Watch the 15-second preview](MarineLife.mp4).

![A close pass over a jellyfish](Jellyfish.png)

![Moonlit shoal and drifting jellyfish](MarineLife.png)

Fish turn in schools. Groups of jellyfish drift at different depths, with independently pulsing bells and trailing filaments. Midrange audio adds a little light to the jellyfish and high frequencies brighten the fish. The Auto setting keeps the glow faint in daylight. Use **I** for Bright, Off and back to Auto.

The GPU draws fish in two underwater layers. Each jellyfish has a curved 3D bell, four frilled oral arms and twenty trailing filaments. Each jellyfish carries its own position, velocity and heading. Groups travel in a shared current driven by wind, eddies and the long-wave spectrum. Wave motion weakens with depth. The bell responds first and the tentacles trail the turn. The current is procedural and the population repeats over a 120 m area. The renderer bends the view through moving ripples and spreads light across the surface above the animals. Water depth, foam and reflections affect visibility. Thick crests can obscure them. This is an optical approximation with 4x multisampling for jellyfish where supported. The camera stays above water.

## Wave sets and breakers

The compact overlay opens at launch. Drag any of its four sliders or click Send set. Press **Tab** to hide or restore it. **F2** expands the panel or brings it back to compact size. Click Marine life or Quality in the expanded panel to switch modes. Press **X** to send a set towards your current position from the direction you are facing. Look a little along the crest, or fly sideways with A or D to see the overhang. The main crest passes the launch position after roughly six seconds. The set continues through the world if you fly away.

![Sea state controls](SeaState.png)

### Mixing wave sizes

Open **F2** to change **Wave variance**. At 50% the original mix plays. Turn it down to concentrate energy in a narrower range of wavelengths and soften short waves. Turn it up for patches of tall and small waves moving through one another at different speeds. Separate sliders set the contribution of each band between 0% and 200%.

| Band | Wavelength |
|---|---|
| Swell | 5.2 to 66 m |
| Chop | 1.22 to 5.2 m |
| Ripples | 26.5 cm to 1.22 m |

Try 85% variance, 125% swell, 80% chop and 110% ripples for big rolls with a fine texture. Lower the automatic set frequency to see the changing background more clearly. The controls ease into place while the existing wave phases keep running.

![Low and high variance from the same position](WaveMix.png)

### Shortcuts

| Input | Effect |
|---|---|
| Left / Right | Adjust background wave height from 0.1x to 2.5x. Storm winds also affect the baseline |
| 5 / 6 | Adjust the size of future sets. Zero suppresses automatic sets. X still sends a smaller wave |
| 7 / 8 | Change the typical gap between automatic sets. Choose off, 70, 40, 24 or 14 seconds |
| 9 / 0 | Soften or increase the forward curl, whitecaps and spray |
| F3 / F4 | Lower or raise wave variance by 5 percentage points |
| X | Send a large set. A six-second cooldown applies after each launch |
| Z | Reset the wave controls, including the size mix, and clear incoming sets |

Automatic sets start after about nine seconds with default settings. The timing, direction, wavelength and amplitude vary. For a large breaker, try 1x height with set size and curl at 100%, then press X. For gentle rolling water, lower the height to 0.5x, disable automatic sets and reduce curl.

[Watch a 15-second side view](Breakers.mp4)

![Breaking lip](Breaker.png)

The wave group moves at half the speed of its crests. A shared parametric profile displaces the surface forward and down to form a rolling lip, and the camera estimates the upper surface when it folds over. Foam and spray approximate the collapse. Extreme settings can cause surface intersections and abrupt camera rises. There is no simulation of trapped air or a fully detached sheet of water.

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
| O | Follow the school at the starting point |
| Y | Orbit the resident jellyfish |
| Home | Restore automatic framing and height on a guided camera |
| I | Switch marine life between Auto, Bright and Off |
| P | Toggle cinematic flight. Press WASD to take over |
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
| Tab | Hide the overlay or restore the compact controls |
| F2 | Expand the Sea state controls or return to compact view |
| U | Resume adaptive quality (default) |
| 1 / 2 / 3 / 4 | Lock quality at 1, 2, 4 or 8 water shading samples per pixel |
| V | Toggle vertical sync |
| F11 / Esc | Toggle full screen or leave it. Esc in windowed mode closes the app |
| F1 | Show keyboard controls |

The window title shows input status, signal strength, gain, visual mix, mist setting, cloud cover, target camera height, flight mode, quality and FPS.

## Audio

Select the interface or mic in Windows Sound before connecting. The default input must accept 48 kHz mono PCM through Windows. Reduce gain if the level stays near 100%. The app processes samples in memory without monitoring, saving or transmitting them. Capture is off at launch. Press M again to disconnect.

Adjust input gain with the arrow keys and visual strength with comma and period. At 0% mix the visual response fades out while the meter stays active. The 20% default gently modulates light through crests, fine surface reflections, spray, foam and the aurora. Bass builds over 0.68 seconds and fades over 1.8 seconds. The high frequencies react faster. Wave height and camera motion stay independent of sound unless you explicitly enable H for surface rings. Space always creates a manual ring.

## Rendering

Automatic quality uses GPU timestamps to target 60 FPS. It adjusts water shading from 1 to 12 samples per pixel, cloud integration from 24 to 96 steps and the detail of mist and light shafts. Sustained GPU times above 14.8 ms lower quality. Sustained times below 11.9 ms raise it. The panel shows the current water sample count. Display resolution, wave simulation and the sky clock stay independent of these changes. Slow frames are still possible, especially while another GPU application is active.

Three overlapping GPU fields evaluate 304 waves with deep-water dispersion. Their wavelengths range from 26.5 cm to 66 m. Wave phases use world coordinates, so crossing the old 192 m boundary no longer repeats a patch of ocean. Each field moves in whole blocks of texels as you fly. Foam from the previous frame is reprojected into the new window, where it drifts and decays.

For a wide view, hold Shift and E until the title shows 240 m, drag upward to look down, and scroll out. Compare the [previous surface](Aerial-before.png), [current surface](Aerial.png) and [storm view](Aerial-storm.png).

![Overhead view at 240 m](Aerial.png)

The sky uses a curved-atmosphere scattering lookup, high cirrus and a volumetric cloud layer with cellular erosion, self-shadowing and approximate multiple scattering. Wind shear, rising cells and erosion reshape cloud banks over time. Drifting sea mist scatters the sky and direct light close to the surface. A projected cloud shadow map controls light shafts and direct light on the sea. A shared HDR panorama supplies the water reflections. The final pass adds bloom and tone mapping.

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

Run **build.cmd waves** to build Waterworld-Waves.exe alongside a running copy of Waterworld.exe. Both **build.cmd waves** and **build.cmd check** compile the optional Windows Media Foundation test utility. Run **build\CheckTime.exe** for a 1,800-frame comparison of wave and camera state across two clock speeds. The checks also exercise camera buttons, speed isolation, current response, guided camera adjustments, quality control, panel input, set scheduling, camera response and the folding crest profile. Use **--marine** to regenerate and verify MarineLife.mp4. Use **--breakers** to regenerate and verify Breakers.mp4. The **--film** option replaces Evening.mp4 with a silent 720p preview and verifies decoding. Use **--verify** to check an existing video. The test utility is separate from the standalone app.

Use **--test quiet night orbit mini camera=0.5** to preview the camera controls. Add **variance=0** or **variance=1** to a test render to compare the endpoints of the wave mix. For a jellyfish close-up use **--test quiet night orbit height=0.4**. Add **alt=1 turn=9** to set a one-metre camera height and start nine seconds into the orbit.

For a crest still use **--test quiet set=3.05 curl=1 side hour=16.85**. The set value is the age in seconds at the start of the test. For stills, **--test hour=18.4 age=22 fog** sets a fixed solar hour, advances weather by 22 seconds and uses thick mist. **--test cycle** runs the sky at one minute per day.

Run **node CheckTiling.cjs** to check the overhead image for repeated wave patterns on both axes at 192 m. Use **--test quiet aerial noon** for the 240 m view or **--test quiet oblique** for the 184 m view. Pass **preview** to build.cmd to compile build\Waterworld.exe while the main executable is in use.

Run **node CheckImmersion.cjs** to compare matched renders of the same jellyfish and camera under five different water levels. The test checks vertical drift of the glow and attenuation through deeper water, plus visibility in a deep trough.

Run **node CheckAudio.cjs** after building to compare night renders at 4.95 seconds. This checks that the simulated input at zero mix matches silence and that the default mix has a smaller impact than full strength. Node is only needed for this check. The test replaces preview.bmp.

For a 2560 x 1600 adaptive benchmark, run **--test bench adaptive night follow mini** or **--test bench adaptive storm tour stress**. These runs use 120 warm-up frames, then measure 360 frames in batches of six and report GPU intervals over 16.67 ms. They exclude presentation.

Fixed-quality bench runs render at 1920 x 1080 with 60 warm-up frames followed by 900 measured frames, synchronizing every 60 frames. Read build/bench.txt after each run. The benchmark uses 1x shading or 8x with ultra. It excludes presentation and uses a fixed simulation step. Live frame rates depend on resolution, refresh rate, power and thermals.
