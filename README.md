<img src="packaging/patternfab.svg" width="112" alt="">

# PatternFab

Takes an optimized, non-periodic DIC speckle pattern and exports
method-aware physical fabrication files - STL/relief for a 3D-printed stamp
or mold, SVG/DXF for a laser-cut stencil, PNG at correct DPI for
direct-write or decal transfer - with manufacturing constraints (minimum
feature size, bridging, bleed compensation, non-periodicity) baked in.

Bring a pattern from elsewhere, or say how small a movement you need to see and
have a simple one drawn for it. The gap PatternFab fills is the bridge from a
digital pattern to a physical fabrication file.

Built on Qt (GUI, SVG export) and VTK (mesh/relief pipeline, STL export), as
a headless `patternfab-core` library wrapped by a thin `patternfab-gui`
application and a `patternfab-cli` driver.

See [CLAUDE.md](CLAUDE.md) for scope, foundation rationale, the fabrication
methods and their citations, and the development path.

## What works today

The whole chain, end to end: read a pattern, apply manufacturing constraints,
and write every export format.

- **Input** - vector geometry read directly (JSON speckle primitives: shape,
  centre, radius, plus specimen scale, imaging resolution and target speckle
  size), or a raster PNG/TIFF via contour and blob detection.
- **Planning** - say how small a movement you need to see, how large the
  specimen is and how many pixels it fills. PatternFab answers with the speckle
  size, the room between speckles and the patch to compare, or says why the
  camera cannot do it and what would. It draws the pattern, round speckles at
  random places, and SurView opens the same file and measures with the same patch
  ([specification](docs/specs/measurement-goal-v1.md)). *Make > Plan a
  Measurement*, or `patternfab-cli plan 100 25 2000 0.005 pattern.json`.
- **Constraints** - minimum feature size, bleed compensation, stamp and
  stencil bridging, and a tiling check that refuses to inject periodicity
  into a pattern whose whole value is being non-periodic.
- **Exports** - SVG and DXF for a laser-cut stencil, PNG at a caller-supplied
  DPI for direct-write or decal transfer, and STL relief for a 3D-printed
  stamp or mold.
- **Calibration boards** - a grid of dots at known places for calibrating
  cameras, drawn at true scale, with two lengths to check after printing and a
  small file that tells SurView where every dot is
  ([specification](docs/specs/calibration-board-v1.md)). *Make > Make
  Calibration Board*, or `patternfab-cli board 12 9 10 /tmp/out`.
- **Code markers** - numbered squares (ArUco, 4 x 4 cells) to stand beside a
  specimen, by which SurView lines up photographs taken from a camera set up
  anew. *Make > Make Code Markers*, or `patternfab-cli markers 0 6 20 /tmp/out`
  for numbers 0 to 5, 20 mm wide.
- **Sensor-physics uncertainty** - a design-time per-pixel DIC correlation
  confidence, combining local intensity gradient with a real camera sensor
  noise model, and the displacement noise floor, so a pattern can be judged
  before it is ever fabricated.
- **GUI** - open a pattern, set the manufacturing limits, read whether it can be
  made and what it can measure, and export any of the four formats. The pattern,
  the stamp in 3D and a map of the noise floor lie on three tabs, and the status
  bar says the next step.

## Build

Needs Qt 6, VTK 9, [dime](https://github.com/coin3d/dime) and
nlohmann/json. On Ubuntu 26.04:

```sh
sudo apt install libvtk9-dev libvtk9-qt-dev \
    qt6-base-dev qt6-base-dev-tools qt6-svg-dev \
    libdime-dev nlohmann-json3-dev

cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build --output-on-failure
```

Then open the sample pattern, a 175-speckle Poisson-disc field over a
30 x 20 mm specimen:

```sh
./build/gui/patternfab-gui examples/sample_pattern.json
```

or run the same pattern through the whole chain without a window:

```sh
./build/cli/patternfab-cli examples/sample_pattern.json /tmp/out
```

**The window needs a VTK whose `GUISupportQt` is built against Qt6.**
Ubuntu 24.04 and older ship one built against Qt5, and one process cannot
hold both. The build says so in a sentence and tells you the way round it:

```sh
cmake -S . -B build -DPATTERNFAB_BUILD_GUI=OFF
```

`patternfab-core`, `patternfab-cli` and the whole test suite build and run
that way on any distribution.

## Development

```bash
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build --output-on-failure
```

Install the pre-commit hook once per clone. It refuses a commit that does not
build and pass the suite:

```bash
git config core.hooksPath tools/git-hooks
```

**No em-dashes, or any other non-ASCII dash**, anywhere: in code, comments,
documentation or user-facing text. `tools/check-no-em-dashes.sh` enforces it,
in the hook and as CI's first job. Use `--` in a C++ comment and `-` in text a
person reads. See [CLAUDE.md](CLAUDE.md) for why it is a check rather than a
note.

Open items live in [ROADMAP.md](ROADMAP.md), which is the one place they live,
so that nothing has to be carried around as a caveat.

## Sister tool

PatternFab and [SurView DIC](https://github.com/katalystnord/SurView) are two
ends of one workflow: the speckle pattern PatternFab makes is the pattern
SurView measures. Same Qt and VTK stack, same license, same ecosystem.

- **PatternFab** fabricates the pattern. This tool.
- **SurView DIC** measures it. Speckle images in, displacement and strain
  fields out, into ParaView and FreeCAD.

## How to cite

If you use PatternFab in work you publish, please cite it with the version you
used. GitHub's *Cite this repository* button gives the reference, from
[CITATION.cff](CITATION.cff):

> Sandquist, D. (2027). *PatternFab* (version 0.5.0) [Computer software].
> Katalyst Nord AB. https://github.com/katalystnord/patternfab

Please cite the authors of the method you applied the pattern with as well.

## Acknowledgements

The code markers are ArUco's 4 x 4 markers with the numbering of OpenCV's
`DICT_4X4_250` ([OpenCV](https://opencv.org), Apache-2.0), so that any reader of
those can read them.

Three of the tools' icons are ParaView's (BSD-3-Clause); see
[resources/icons](resources/icons/README.md). The noise floor is drawn in
viridis (CC0).

## License

LGPL-2.1-or-later. See [LICENSE](LICENSE).
