# Lilt EQ

A seven-band stereo equalizer for 64-bit Equalizer APO. The default **Warm** curve lifts the bass and gradually rolls off the treble for background listening on bright IEMs.

![Lilt's Windows editor with Warm selected](Lilt.png)

## Use with Equalizer APO

1. Place `Lilt.dll` in a stable location that the Windows audio service can read. The example [Lilt.txt](Lilt.txt) uses `C:\Tools\VSTs\Lilt EQ\VST2\x64\Lilt.dll`.
2. Save a copy of the current Equalizer APO configuration. Disable the existing EQ before enabling Lilt. If you have a separate preamp just for that EQ, disable it too. Lilt starts with its own −8.75 dB preamp.
3. In Configuration Editor, add a VST plugin and select the DLL. Alternatively, replace the previous EQ and preamp lines with the line in [Lilt.txt](Lilt.txt). Preserve any unrelated routing or device commands.
4. Open the plugin panel, adjust the sliders, then click **OK**. Equalizer APO stores the individual settings in the configuration. To revert, restore the saved configuration.

## Controls

Drag a slider or scroll over it. Each step is 0.25 dB. Double-click to zero a band. With the panel focused, use Left and Right to select a control, Up and Down to adjust, Shift for 1 dB steps, Home to zero, and Space to select a preset.

| Preset | 40 Hz | 100 Hz | 250 Hz | 630 Hz | 1.6 kHz | 4 kHz | 10 kHz |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| Warm | +7.50 | +5.75 | +1.00 | 0 | −0.75 | −3.50 | −6.50 |
| Original | +7.50 | +5.75 | +1.00 | 0 | −0.25 | −1.25 | −3.00 |
| Flat | 0 | 0 | 0 | 0 | 0 | 0 | 0 |

**Original** approximates the previous Nova setup measured at 48 kHz. Presets leave the gold preamp slider alone. For unity gain, choose Flat and reset the preamp to zero. This can raise the volume substantially.

The green line shows the EQ response before preamp. The **Peak gain** estimate includes the preamp. Lower it if the readout turns orange. This estimate covers Lilt's steady-state frequency response only. Audio transients and other APO filters can still clip. There is no limiter or automatic gain adjustment.

## Build and test

Use CMake with Visual Studio C++ and the Windows SDK on Windows x64. With a Visual Studio generator selected, run

```sh
cmake -S . -B build -A x64
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```

The plugin is `build/Release/Lilt.dll`. The test host loads it, measures impulse responses from 32 to 384 kHz, exercises the native editor in a hidden window, saves a BMP preview and benchmarks 128-frame stereo processing at 48 kHz. Run `check_eq.exe <absolute-path-to-Lilt.dll> --load` to repeat the timing with a busy SMT sibling. For a stereo VST2 reference that uses program chunks, supply its DLL and a decoded binary chunk before the optional load flag.

## Implementation

The seven sliders set target levels in dB. Each adjacent pair controls one [low shelf](https://www.w3.org/TR/audio-eq-cookbook/) at their geometric midpoint in frequency, with gain equal to their difference in dB. The top band's gain combines with the preamp in a single multiplier. Bands blend smoothly, so the exact gain at a slider's frequency can differ slightly from its setting.

The audio path uses double-precision stereo SSE2, a 15 ms ramp for changes within a running instance, fixed scratch space and no lookahead. The editor uses Win32 and GDI+ on demand. The DLL links the C++ runtime statically. No plugin SDK, UI runtime installation or background process is required.
