# Measurement goals in a pattern file, version 1

**Status: first version, 2027-01-01.** Written by PatternFab, read by
PatternFab and SurView.

A pattern can be drawn for a purpose: to let a camera see movements from a
certain size. The file of such a pattern says so, and says what patch of it to
compare. The program that measures can then use that patch, and afterward put
what was reached beside what was promised.

Open to any producer: a reader goes by what the file says, never by which
program wrote it.

## Where it stands

In a PatternFab pattern file, beside `physicalParameters` and `primitives`:

```json
"physicalParameters": {
  "specimenWidthMm": 100.0,
  "specimenHeightMm": 25.0,
  "imagingResolutionPxPerMm": 20.0,
  "targetSpeckleSizeMm": 0.2
},
"measurementGoal": {
  "formatVersion": 1,
  "smallestMovementMm": 0.005,
  "subsetRadiusPx": 12,
  "promisedNoiseFloorPx": 0.0051,
  "assumed": { "noiseS": 0.00012, "noiseO": 0.000004, "contrast": 0.6, "blurPx": 0.7 }
}
```

A pattern without a goal has no `measurementGoal`.

| Key | Meaning |
|---|---|
| `formatVersion` | 1. A reader refuses a number it does not know. |
| `smallestMovementMm` | The smallest movement that has to be seen, on the specimen. |
| `subsetRadiusPx` | The subset radius to measure with; the patch is `2 r + 1` pixels wide. |
| `promisedNoiseFloorPx` | The standard deviation of one component of the movement, from noise alone, that 95 per cent of the points stay under. |
| `assumed.noiseS`, `assumed.noiseO` | The camera's noise: variance = S x brightness + O, brightness from 0 to 1. |
| `assumed.contrast` | How far apart black and white come out, as a share of the camera's range. |
| `assumed.blurPx` | How far an edge is blurred, the sigma of a Gaussian. |

`imagingResolutionPxPerMm` is the scale the goal was planned at. A picture
taken from another distance has another scale, and the same patch then sees
another movement.

## What "seen" means

A movement is seen where it is at least three times the standard deviation of
what is measured there:

    3 x noise in pixels / pixels per millimeter  <=  smallestMovementMm

The goal is met where that holds at 95 of 100 points.

The promise is for a pattern that comes out as drawn. Ink that spreads, a lens
out of focus, light that changes: all of it makes the measurement worse, which
is why what was reached is worth putting beside it.
