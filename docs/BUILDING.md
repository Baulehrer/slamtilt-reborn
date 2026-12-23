# Building Slamtilt Reborn

You need CMake 3.25, a compiler for C++20 and Python 3. The [Reborn Kit](https://github.com/Baulehrer/reborn-kit) with
the menus and the window is taken from `../reborn-kit`, or downloaded if it is not there.

## The program for players

```sh
cmake -S . -B build/static -DREBORN_STATIC=ON
cmake --build build/static --target slamtilt-reborn -j8
build/static/slamtilt-reborn
```

With `REBORN_STATIC` CMake downloads SDL, libxmp, libarchive and nlohmann/json in fixed versions, checks them and builds
them into the program. libxmp gets the changes in `patches/` for the music of Slam Tilt.
The rules of the tables are in `build/generated`: C++ made from the original program. These files are sources and belong
to the repository. Compiling them takes the processor about seven minutes in all, spread over its cores.

## Packages

```sh
cmake --build build/static --target package-files
```

writes the packages for this system to `build/static/packages`. The packages on the releases page are made by GitHub, see
[packages.yml](../.github/workflows/packages.yml): Linux in Ubuntu 22.04, Windows with MinGW in Debian 12, macOS on a Mac,
the browser version with Emscripten. The same script works at home in a container:

```sh
sh ../reborn-kit/packaging/build.sh linux
```

A tag like `v2.0.0` prepares a release as a draft, with the text of that version from [CHANGELOG.md](../CHANGELOG.md).
For Batocera and arcade cabinets see [packaging/batocera](../packaging/batocera/README.md).

## For development

With the libraries of the system instead, after preparing libxmp once:

```sh
git clone https://github.com/libxmp/libxmp build/libxmp
git -C build/libxmp checkout 372272995bc67323a6e59a907ebdd093970c7875
python3 tools/prepare_stim_libxmp.py --source build/libxmp --output build/libxmp-stim-v11
cmake -S build/libxmp-stim-v11 -B build/libxmp-stim-v11-build -DBUILD_SHARED=ON -DBUILD_STATIC=OFF -DCMAKE_BUILD_TYPE=Release
cmake --build build/libxmp-stim-v11-build -j8
cmake -S . -B build/native -DCMAKE_BUILD_TYPE=Release -DSLAM_STIM_CHANNEL_HISTORY=ON
cmake --build build/native -j8
```

Tests that work without the original game:

```sh
ctest --test-dir build/native -R '^(controls|pirate_highscore_storage)$' --output-on-failure
```

Most of the other tests compare the port with the original program. They need its files and recordings, which are not in
this repository.
