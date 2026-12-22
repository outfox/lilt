# Lilt EQ

Lilt is a small seven-band equalizer for Windows. It runs inside [Equalizer APO](https://sourceforge.net/projects/equalizerapo/), which applies it to the sound of your headphones or speakers.

![Lilt's editor with the Warm preset selected](Lilt.png)

Lilt starts with Warm, a curve that lifts the bass and gently rolls off the treble. It suits relaxed listening on bright in-ear monitors. Smooth keeps more of the treble, and Flat sets every band to 0 dB. From there, move the sliders until the sound is right for you.

## Set it up

You need 64-bit Equalizer APO and `Lilt.dll`. Download the zip from the [latest release](https://github.com/outfox/lilt/releases/latest), or [build the plugin yourself](#build).

1. Put `Lilt.dll` in a folder that will not move and that the Windows audio service can read.
2. Open Equalizer APO's Configuration Editor and save a copy of your current configuration.
3. Turn off the equalizer and preamp you use now. Lilt has its own preamp.
4. Add a VST plugin and select `Lilt.dll`.
5. Open the plugin panel, set the sliders, and click OK.

## Use it

Drag a slider or scroll over it. Double-click a slider to return it to 0 dB. You can also click the panel and use the arrow keys.

The gold slider is the preamp, which sets the overall volume. The presets do not change it. If the Peak gain readout turns orange, lower the preamp. Lilt has no limiter, so a peak above 0 dB can distort.

The panel follows the light or dark app mode you chose in Windows.

## Build

You need Windows x64, CMake 3.21 or later and the Visual Studio C++ tools. Run these commands in the repository folder:

```sh
cmake -S . -B build -A x64
cmake --build build --config Release
```

The plugin is `build/Release/Lilt.dll`. To run the tests, use `ctest --test-dir build -C Release`.

## License

Lilt is in the public domain under the [Unlicense](UNLICENSE).
