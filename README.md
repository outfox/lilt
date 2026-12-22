# Lilt EQ

Lilt is a seven-band stereo graphic equalizer for 64-bit [Equalizer APO](https://sourceforge.net/projects/equalizerapo/) on Windows. It is a VST2 plugin with its own editor panel. The default curve, Warm, lifts the bass and gradually rolls off the treble, which suits background listening on bright in-ear monitors.

![Lilt's Windows editor with Warm selected](Lilt.png)

## Install in Equalizer APO

You need `Lilt.dll`. To build it, see [Build and test](#build-and-test).

1. Copy `Lilt.dll` to a folder that will not move and that the Windows audio service can read. The example configuration in [Lilt.txt](Lilt.txt) uses `C:\Tools\VSTs\Lilt EQ\VST2\x64\Lilt.dll`.
2. Save a copy of your current Equalizer APO configuration.
3. Disable the equalizer you use now. If it has a preamp of its own, disable that too. Lilt has its own preamp, which starts at −8.75 dB.
4. In Configuration Editor, add a VST plugin and select the DLL. If you prefer to edit the configuration file, put the line from [Lilt.txt](Lilt.txt) where the old equalizer and preamp lines were, and change the path if your DLL is somewhere else. Keep unrelated lines such as routing and device commands.
5. Open the plugin panel, adjust the sliders, and click OK. Equalizer APO saves each slider's value in its configuration.

To go back to your old setup, restore the configuration you saved in step 2.

## Controls

The seven sliders set the level of one band each. The gold slider on the right is the preamp. Each slider ranges from −12 to +12 dB in steps of 0.25 dB.

Drag a slider or scroll over it to change it. Double-click a slider to set it to 0 dB.

To use the keyboard, click the panel first.

| Key | Action |
| --- | --- |
| Left, Right | Select the previous or next slider or preset button |
| Up, Down | Change the selected slider by 0.25 dB |
| Shift+Up, Shift+Down | Change the selected slider by 1 dB |
| Home | Set the selected slider to 0 dB |
| Space | Apply the selected preset |

## Presets

The three preset buttons set the seven bands. They do not change the preamp. Levels are in dB.

| Preset | 40 Hz | 100 Hz | 250 Hz | 630 Hz | 1.6 kHz | 4 kHz | 10 kHz |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| Warm | +7.50 | +5.75 | +1.00 | 0 | −0.75 | −3.50 | −6.50 |
| Original | +7.50 | +5.75 | +1.00 | 0 | −0.25 | −1.25 | −3.00 |
| Flat | 0 | 0 | 0 | 0 | 0 | 0 | 0 |

Original approximates the author's earlier Nova setup, measured at 48 kHz. It cuts less treble than Warm.

To pass audio through unchanged, choose Flat and set the preamp to 0 dB. Expect the midrange to be about 9 dB louder than with the default settings.

## Peak gain and clipping

The green curve shows the response of the seven bands without the preamp. The Peak gain readout at the bottom right is the highest point of that curve plus the preamp. When it rises above 0 dB, it turns orange and reads "Clipping risk". Lower the preamp until the readout is at 0 dB or below.

The readout is an estimate for steady tones passing through Lilt. Short peaks in music and other Equalizer APO filters can still cause clipping. Lilt has no limiter and does not adjust the gain for you.

## How the bands work

Each slider sets a target level. Between each pair of neighboring bands, Lilt places one [low-shelf filter](https://www.w3.org/TR/audio-eq-cookbook/) at the geometric mean of the two band frequencies. The filter's gain is the difference between the two sliders. Lilt applies the 10 kHz level and the preamp together as a single gain.

The shelves have gradual slopes, so the response at a band's frequency can differ slightly from the slider value. The green curve shows the actual response.

Lilt adds no latency. When you change a setting while audio is playing, Lilt moves to the new curve over 15 ms. It processes audio in double precision.

The DLL includes the C++ runtime, so you do not need to install anything else. Lilt runs no background process. It loads the Windows libraries for the editor (GDI+ and the common controls) when you first open the panel.

## Build and test

You need Windows x64, CMake 3.21 or later, the Visual Studio C++ tools and the Windows SDK. You do not need a plugin SDK.

Run these commands from the repository root. The `-A x64` option requires a Visual Studio generator.

```sh
cmake -S . -B build -A x64
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```

The build writes the plugin to `build/Release/Lilt.dll`.

The test runs `check_eq`, which loads the plugin and checks its response at sample rates from 32 to 384 kHz. It also saves an image of the editor as `build/Lilt.bmp` and prints how long the plugin takes to process 20 seconds of stereo audio at 48 kHz in blocks of 128 frames.

### Benchmark options

To repeat the timing while a second thread keeps the other logical processor of the same core busy, add `--load`. This needs a CPU with simultaneous multithreading (SMT).

```sh
build\Release\check_eq.exe <absolute-path-to-Lilt.dll> --load
```

To time another stereo VST2 plugin for comparison, pass its DLL and a file that holds its program chunk as raw bytes. The plugin must store its programs as chunks. With a chunk file, `check_eq` runs the benchmark and skips the other checks.

```sh
build\Release\check_eq.exe <absolute-path-to-plugin.dll> <chunk-file> [--load]
```

## License

Lilt is released into the public domain under the [Unlicense](UNLICENSE).
