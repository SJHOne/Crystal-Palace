# Crystal Palace VST3

<img width="988" height="785" alt="image" src="https://github.com/user-attachments/assets/dfe76aef-645d-41e7-85d3-029e7c57e477" />

Sixteen mono inputs swept by a motor-driven capacitive pickup, after Dave Young's BBC Radiophonic Workshop machine.

Radiophonic Studio uses a copy of `dsp/`, in its `dsp/crystal`. Make changes here first, then copy them there.

- `dsp/` audio engine, plain C++17, no JUCE
- `plugin/` JUCE 9 plugin and interface
- `tests/` engine tests, VST3 host test, interface snapshot and CPU check

## Build and test (PowerShell)
    $bin = "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin"
    & "$bin\cmake.exe" -S . -B build/full -G "Visual Studio 17 2022" -A x64
    & "$bin\cmake.exe" --build build/full --config Release --parallel
    & "$bin\ctest.exe" --test-dir build/full -C Release -j2

## Install for the current user
    $dest = "$env:LOCALAPPDATA\Programs\Common\VST3"
    New-Item -ItemType Directory -Force $dest | Out-Null
    Copy-Item -Recurse -Force "build\full\CrystalPalace_artefacts\Release\VST3\Crystal Palace.vst3" $dest

## Cubase check (not yet done; needs version 11 or later for multiple side-chains)
1. Put the plugin on a **stereo** channel. That channel is input 1.
2. Turn on side-chain in the plugin window and route other tracks to Input 2, 3 and so on.
3. Click the matching numbered jacks in the plugin. An unplugged input repeats the previous one.
4. Confirm how many of inputs 2-16 Cubase offers, and that each is heard as the rotor passes it.
