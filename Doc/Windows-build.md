# Windows x64 development build

Tested with Visual Studio 2026 Build Tools, MSVC 19.51, Windows SDK 10.0.26100.0 and CMake 4.3.1. Install the Desktop development with C++ workload including CMake tools. Run the following commands in Developer PowerShell at the repository root.

## One-time setup

Extract the Visual C++ development archives into the directories below. Each directory should contain include and lib/x64 directly.

- [SDL2 2.32.10](https://github.com/libsdl-org/SDL/releases/download/release-2.32.10/SDL2-devel-2.32.10-VC.zip) goes in Libs/SDL2.
- [SDL2_mixer 2.8.2](https://github.com/libsdl-org/SDL_mixer/releases/download/release-2.8.2/SDL2_mixer-devel-2.8.2-VC.zip) goes in Libs/SDL2_mixer.

Use a C++17 compiler. The first configuration downloads a checksum-pinned stb_image header and, unless nlohmann_json 3.11 or newer is installed, a pinned JSON header.

## Build and run

    cmake -S . -B build/dev -G "Visual Studio 18 2026" -A x64 -DCMAKE_WIN32_EXECUTABLE=ON
    cmake --build build/dev --config Release --parallel 8

Place your local game data beside the new executable. For the Windows table, if your existing installation is in bin, run this once.

    Get-ChildItem -LiteralPath bin -File | Where-Object Extension -In '.DAT','.MID','.WAV' | Copy-Item -Destination bin/Release

Launch the source build from the repository root.

    .\bin\Release\SpaceCadetPinball.exe

Rebuild with the second CMake command after closing the game. The build copies both runtime DLLs. Git ignores bin, build and Libs.

## Stage a local playtest

Run the following from the project root after building Release.

    .\Doc\Stage-Windows.ps1

The script prints the path of a new ZIP under build. It stages the executable, SDL DLLs, documentation and tracked Pulse and Neon assets, then regenerates media.json from those assets. It requires Git and CMake. See [playtest instructions](Play-Windows.md) for controls and setup.

## Theme preview

For custom sprites and WAV effects, see the [pack guide](Texture-packs.md).

Open **Options → Table Theme** and select **Neon Overdrive** or **Deep Space**. Neon Overdrive also loads its artwork and audio on the Windows table. Deep Space is a color preview. Choose **Classic** to restore the original colors. The selection saves on normal exit. Unknown theme IDs fall back to Classic.

For a manual check, switch while a ball is in play and check ball motion, score, light states and legibility. Quit normally and relaunch to confirm the selection persists.
