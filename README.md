# Crystal Palace VST3

<img width="988" height="785" alt="image" src="https://github.com/user-attachments/assets/dfe76aef-645d-41e7-85d3-029e7c57e477" />

Sixteen mono inputs swept by a motor-driven capacitive pickup, after Dave Young's BBC Radiophonic Workshop machine.

An independent tribute, not made or endorsed by the BBC.

## Install
Download the zip from [Releases](https://github.com/SJHOne/Crystal-Palace/releases), and copy the `Crystal Palace.vst3` folder from it to
`%LOCALAPPDATA%\Programs\Common\VST3`. It needs 64-bit Windows 10 or later. `Read me.txt` in the zip says how to use it in Cubase.

## Licence
Copyright (C) 2026 Stephen Hobley. Free software under the [GNU Affero General Public License, version 3](LICENSE).

You may use it, share it, change it and build on it. If you pass on your version, or let people use it over a network, you must offer them its source under the same licence,
and you must keep the credit given in [NOTICE](NOTICE): "Based on Crystal Palace by Stephen Hobley". Music you make with it is entirely yours.

## Code
- `dsp/` audio engine, plain C++17, no JUCE
- `plugin/` JUCE 9 plugin and interface
- `tests/` engine tests, VST3 host test, interface snapshot and CPU check
- `release/` the release script, the notes for its page and the instructions that go in the zip

Radiophonic Studio uses a copy of `dsp/`. Make changes here first, then copy them there.

## Building
You need Visual Studio 2022 (Community or Build Tools) with **Desktop development with C++** and **C++ CMake tools for Windows**,
and an internet connection for the first build, which downloads JUCE 9.0.7. In **Developer PowerShell for VS 2022**, from this folder:

    cmake -S . -B build/full -G "Visual Studio 17 2022" -A x64
    cmake --build build/full --config Release --parallel
    ctest --test-dir build/full -C Release -j2

The plugin is `build/full/CrystalPalace_artefacts/Release/VST3/Crystal Palace.vst3`. It is a folder: copy all of it.

It should also pass [pluginval](https://github.com/Tracktion/pluginval/releases) at strictness 10. Unpack that in `tools/pluginval`, which is not in git.

### Making a release
1. Give `CMakeLists.txt` a new version, bring `release/Notes.md` up to date, commit and push.
2. Run `release/Make release.bat`. It builds, runs the tests and pluginval, packs the zip and puts it on GitHub as a draft. With `-NoUpload` it stops once the zip is made.
3. Look the draft over on GitHub, under Releases, and press **Publish**.

## Cubase check (not yet done; needs version 11 or later for multiple side-chains)
1. Put the plugin on a **stereo** channel. That channel is input 1.
2. Turn on side-chain in the plugin window and route other tracks to Input 2, 3 and so on.
3. Click the matching numbered jacks in the plugin. An unplugged input repeats the previous one.
4. Confirm how many of inputs 2-16 Cubase offers, and that each is heard as the rotor passes it.
