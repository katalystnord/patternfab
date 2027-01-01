# PatternFab - roadmap

Where the work goes next. This is the one place open items live, so that nothing
has to be carried around as a caveat: a gap found anywhere gets written down
here and then fixed. Nothing in this file belongs in outward-facing text.

Ordered within each section by what unblocks the most.

## Working today

The whole chain, end to end: read a pattern as vector primitives or as a raster,
apply manufacturing constraints (minimum feature size, bleed, bridging, and a
tiling check that refuses to inject periodicity), and write every export -
SVG and DXF for a laser-cut stencil, PNG at a caller-supplied DPI for
direct-write or decal transfer, and STL relief for a 3D-printed stamp or mould.
A GUI with 2D stencil and VTK 3D relief previews, which answers the two
questions separately and by name: a constraint report for whether the pattern
can be MADE, and a "What it can measure" panel for whether it will measure
anything.

And two design-time uncertainty figures from the same rendering: a per-pixel
confidence map, and **the displacement noise floor in pixels** - DIC's sigma,
by the definition SurView measures after a run, so a designed figure and a
measured one can be set side by side. It is an upper bound rather than a
prediction: the difference between the two is the fabrication and imaging
penalty.

The noise floor is on screen as a PICTURE as well as a figure, in its own
preview tab. The summary says how finely the pattern can measure; the picture
answers the question that follows it, which is where - weakness in a band along
one edge is a layout problem and weakness scattered evenly is a speckle-size
one, and no summary distinguishes them. Its rules are the ones this project
keeps paying for elsewhere: a place that established nothing is grey rather
than a colour on the ramp, since painted at the good end every hole in the
pattern would read as its finest ground; the ramp is logarithmic, because the
floor spans decades; and the scale stops at the figure 95% of points beat
rather than at the worst, which is one subset over blank ground.

**One look with GridForge and SurView DIC** (2026-12-31): the same accent, icons, dark
ground and colors, the noise floor drawn as SurView draws a measured one, one status
line that says the next step, and a file that no longer matches its settings said.

**Measuring to a goal** (2027-01-01, for 0.5.0): from the smallest movement to see to speckles, gap and patch;
a simple pattern drawn; the goal in the file, for SurView.

## Next

- **Measuring to a goal, what is left**: a plan for STRAIN rather than movement; more than one camera; the camera's
  own noise read from a pair of its photographs instead of assumed.

- **A cut layer, for stickers whose islands move independently.** A speckle
  applied as a continuous film carries load, and on a soft substrate - elastomer,
  tissue, thin film - it stiffens the specimen and the measurement is partly of
  the coating. Dividing the sticker into islands removes the stiffness coupling.
  The principle is established practice by other means: polymer granules and
  loose powder are already used on ultra-soft hydrated materials, and they work
  because they are naturally discrete. What is not established is the ENGINEERED
  version - a designed, print-then-cut sticker whose island layout is chosen
  rather than accidental.

  This is squarely PatternFab's existing machinery pointed at a second output:
  print-and-cut is how sticker and vinyl cutters already work, and minimum
  feature size, bridging and bleed all apply to a cut path as they do to a
  stencil.

  Three constraints the layout has to respect:

  - ⚑ **The cut layout must be non-periodic too.** A regular grid of cuts
    injects periodicity into a pattern whose whole value is being non-periodic,
    and the existing tiling check is exactly the guard for it. Cuts should
    follow the speckle rather than a lattice.
  - **Islands need enough adhered area not to peel or shear.** The failure this
    invites is an island that reports its own motion rather than the substrate's,
    and nothing downstream can detect that: it correlates beautifully and is
    wrong. Small enough not to reinforce, large enough to stay faithful, and the
    optimum is a real trade rather than a free win.
  - **The measurement side should track islands as MARKERS**, not correlate
    subsets across them. That is SurView's item, recorded in its own roadmap.

- **Fiducials, scale and identity as pattern furniture.** Things printed
  alongside the speckle, outside the region of interest, that the measurement
  needs and that only a true-scale exporter can guarantee:

  - **A scale bar or known-length fiducial pair**, which is what turns pixels
    into millimetres.
  - **ArUco markers printed with the pattern**, on the specimen or beside it.
    Sheets of them to cut out and put up are done (2026-12-24), and SurView
    aligns photographs on them; what is not is placing them within a pattern.
  - **An identity code** (a small datamatrix) encoding which pattern this is, so
    a photograph carries its own provenance and SurView can record the pattern a
    field was measured on. That closes the provenance chain one step further
    upstream, into the specimen itself.

- **Calibration boards: done** (2026-12-24), in the window and in
  `patternfab-cli`, with the file that travels with the board, specified in
  `docs/specs/calibration-board-v1.md` and read by SurView. No board has been
  made and photographed yet.

  ⚑ Dot boards only, on purpose. A plain checkerboard reads the same turned
  half round, and the engine SurView uses does not read ChArUco boards.

## Directions, not yet features

- **A multi-modal sticker**: speckle for deformation, plus layers that report
  something else from the same photograph - pressure-sensitive film in the
  manner of Fujifilm Prescale, a temperature indicator, a chemical or humidity
  colour shift. The attraction is that co-registration is free, because the
  speckle IS the registration target, so traction and displacement would land on
  one map in one coordinate frame.

  Recorded as a direction rather than a feature because the film itself is a
  materials venture rather than a software one, and because three properties
  have to be designed around rather than wished away: an interface film must be
  buried and so cannot be photographed while loaded, which makes it a
  before-and-after workflow; a pressure film is IRREVERSIBLE and INTEGRATING, so
  it records a peak rather than a series, and pairing it with a DIC time series
  risks implying they are contemporaneous; and colour readout fights the
  monochrome cameras DIC rigs prefer. The way through the last of those is
  SurView's second-modality registration item: read the colour layers afterwards
  on a scanner and register that image through the speckle.

  What PatternFab would contribute is the layout: speckle layer, cut layer,
  indicator windows, fiducials, all at true scale on one artefact.

- **A foil carrier, with the pattern EMBOSSED rather than printed.** For a
  free-standing strip that is itself the measurement medium, rather than a
  coating on somebody's specimen, thin annealed aluminium foil is a strong
  carrier: it yields at a few tenths of a per cent with essentially no in-plane
  springback, which is the property the whole idea rests on, since a strip that
  sprang back would read as a clean null result rather than a failure.

  Two advantages that are easy to miss. Foil is dimensionally stable, where
  paper and polymer absorb moisture and change size between two photographs
  taken days apart -- and a uniform size change is exactly what strain looks
  like. And at 15 to 30 um it is roughly an order of magnitude thinner than
  pressure film, whose two-sheet type runs about 90 um per film; when the thing
  under investigation IS a clearance, the sensor's own thickness is a
  measurement error.

  ⚑ **Embossing collapses the cut-layer problem for this artefact.** A pattern
  pressed into the foil IS the carrier: no coating, so nothing to stiffen,
  delaminate or shear, and no need to divide it into islands at all. The cut
  layer above still matters for a sticker applied to somebody else's specimen;
  it does not apply here. Embossing also survives handling, heat and solvent,
  and it sidesteps ink adhering poorly to bare aluminium.

  **The existing STL relief export is already the tool**, since an embossing die
  is the same object as the 3D-printed stamp it was built for.

  Four things to design around: bright foil is a mirror and specular highlights
  wreck correlation, so the matte side or etched stock; embossed relief reads by
  SHADING and so depends on lighting direction, where etching gives a tonal
  pattern instead; thickness is a real trade, since too thin tears and too thick
  will not conform; and rolled foil is anisotropic with a rolling direction once
  the strain is quantitative.

  A form factor worth borrowing whole: a plaster. Grip the wings, never touch
  the pad -- which is the handling-damage problem solved by shape rather than by
  discipline, and those same wings, having seen no load, ARE the control region
  whose apparent strain is pure handling and reading error. The sealed wrapper
  protects an indicator layer from premature exposure and is the natural place
  for the batch identity and calibration to live.

## Test and tooling debt

- **Coverage** is neither measured nor tracked.
- **Mutation testing** now exists (`tools/mutants.py`, ported from SurView).
  The first full sweep, 2026-09-09, scored **54.2%**: of 325 viable mutants,
  149 changed the meaning of a line and no test noticed. That was the real
  state of the suite behind eight green executables. Working through the
  survivors that night took it to **75.3%** (81 of 328 surviving), and the
  three largest clusters all had the same cause: a pure function sealed in an
  anonymous namespace where no test could reach it. Those are now
  `IntegralImage.h`, `ReliefField.h` and `PrimitiveGeometry.h`. The remaining
  survivors are in `UncertaintyEngine.cpp` (29) and `StlExport.cpp` (20).
  ⚑ **A COMPLETE FRESH SWEEP, 2026-09-11: 80.5%**, 264 killed of 328 viable
  from 668 mutants generated (340 did not compile). Then a morning's work took
  **17 of those 64 survivors**, measured by replaying the list rather than
  assumed - which is the workflow the harness had been missing here and which
  now costs two minutes.

  What it found, and every one of them was a case that covered a rule while
  missing the shape the rule is for:

  - **The gradient is a CENTRAL difference and nothing checked it has no
    preferred direction.** All four of its terms carried survivors; turning any
    one into the pixel itself gives a one-sided difference, halved - a
    confidence map that leans, everywhere, in the axis it was broken in.
  - **The sampler's clamp had no contrast to clamp.** The fixture's circle sits
    mid-specimen, so the borders are blank. ⚑ And the fixture that asks the
    question has to be PIXEL-ALIGNED: two circles straddling the borders differ
    by exactly half of one grey level at their mirrored edges, because Qt
    antialiases a circle centred on pixel 0 differently from one centred on
    pixel 200. Axis-aligned bars have nothing to round, and the asymmetry is
    then exactly zero.
  - **The parameter guard was tested by "did something throw".** A specimen of
    zero width slips past it and is caught by the next guard instead, which
    blames the imaging resolution for a specimen that has no width at all.
  - **The subset's pixel count scales every floor the tool reports**, and a
    floor wrong by a constant factor survives the map's shape, its percentile
    summary and its comparison with a measured run. It now has an answer derived
    from the pattern's own geometry rather than read back from the code.

  **The exporters were then worked too, and 40 of the original 64 survivors are
  killed.** `StlExport.cpp` and `PngExport.cpp` are at ZERO: both carried the
  same defect as the uncertainty engine's parameter guard, and this file's own
  header already said what to do about it - "which refusal, not merely that
  there was one" - while two of its cases took any exception as proof. A width
  of zero slips past the parameter guard and the SECOND guard catches it, so the
  reader is told the image rounds to no pixels, or that the mesh resolution is
  too low, about a specimen with no width at all.

  Also closed: the tiling margin's own boundary (a field inset by exactly one
  speckle covers the specimen and must not be told to tile - which is the false
  positive the margin exists to prevent); two primitives at the same place,
  where flipping one sign reports a gap as wide as a dot between two dots
  printed on top of each other; the raster reader's dispatch, where an inverted
  extension test sends every other format to the TIFF reader and an AND sends
  .tif itself to the unsupported branch; a subset of no radius; and the cell
  each noise floor is written into, which a mirrored index gets wrong while the
  map keeps its shape, its count and its whole summary.

  **24 stand, every one chased to a reason beside its cases**: ten in
  `UncertaintyEngine.cpp` and four more elsewhere are reads or writes one
  element past the end of a vector - undefined behaviour rather than an
  assertion; the rest are equivalent outright, including a radius function that
  is direction-symmetric for every shape it supports, a colour ramp continuous
  at its junctions, a dome rim where both branches compute the same zero, and
  two default member values their only writers assign unconditionally.

- **A sanitizer build - DONE, 2026-09-11** (`tools/sanitize.sh`, and its own CI
  job). This is what closes the fourteen survivors recorded above as reads or
  writes past the end of a vector: it catches the access itself rather than its
  consequences. The suite is green under it. ⚑ Leak detection is OFF and that is
  a scoping decision - Qt keeps singletons alive to exit by design, and
  LeakSanitizer buries our own signal in that housekeeping; the OpenCorr fork,
  which has no Qt, keeps leaks ON and found a real one in its first minute.

  The original note, kept because the reasoning is what made it worth building:
  A mutant that reads one past the end of a vector
  cannot be caught by any assertion -- the value read is whatever sits there
  and nothing downstream changes. `-fsanitize=address,undefined` over the
  existing suite is what closes that class, and the mutation run is what showed
  it was open.
