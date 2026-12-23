# Calibration board files, version 1

**Status: first version, 2026-12-23.** Written by PatternFab, read by
SurView.

A calibration board is a flat plate with dots at known places. A program
that calibrates cameras has to know those places exactly, and a person
typing them in is the usual way to get a calibration that looks fine and
is wrong. So the board travels with a small file that states them.

Open to any producer: a reader goes by what the file says, never by which
program wrote it.

## The board

- A regular grid of round dots, dark on light. **More columns than rows**,
  because that is how a reader tells the two directions apart.
- Three of the dots are **rings**: same outside diameter, with a light
  hole. One is the origin ring, one lies further along the same row, one
  further down the same column. They settle which dot is which when only
  part of the board is seen, and which way round it is.
- Two **check lengths**, one along each direction, for measuring what was
  really made: a printer that scales by two per cent makes every length
  measured afterwards wrong by two per cent, and no error figure shows it.
  A printer can scale its two directions differently, hence two.
- The board's **id**, readable on the board itself.

Nothing else on the board may hold an enclosed light patch, or it can be
taken for a ring. PatternFab's digits have gaps between their strokes for
that reason.

## Coordinates

Millimeters, from the top left corner of the board as its printed side is
looked at: x to the right, y DOWN. Columns count along x and rows along y,
both from 0. Dot (column, row) has its center at

    x = first_dot_mm[0] + column * spacing_mm
    y = first_dot_mm[1] + row * spacing_mm

In a right-handed frame z then points into the board, away from the
viewer.

## The file

JSON, UTF-8, named `board-<id>.json` beside the drawings.

| name | what it is |
|---|---|
| `format` | always `calibration-board` |
| `format_version` | 1. A reader refuses a version it does not know |
| `id` | eight characters, see below |
| `columns`, `rows` | whole numbers, columns > rows |
| `spacing_mm` | between neighboring dot centers, both ways |
| `dot_diameter_mm` | outside diameter, rings included |
| `ring_hole_diameter_mm` | the light hole |
| `origin_ring`, `x_ring`, `y_ring` | `[column, row]` of each |
| `first_dot_mm` | `[x, y]` of dot (0, 0) |
| `board_size_mm` | `[width, height]` |
| `check_lengths_mm` | `[along x, along y]`, as designed |
| `producer` | which program wrote it; for people |

All lengths are **as designed**. What a finished board measures belongs to
that one board, not to its design, and is recorded by whoever measured it.

## Measuring the check lengths

Each check length is marked by two bars and runs from the center of one to
the center of the other. Measure once across the outside of both bars and
once between them, and take the middle of the two readings: ink that has
spread, or a cut that is a little wide, then cancels.

## The id

The first eight characters, in capitals, of the SHA-256 of this text, with
every length written in millimeters with six decimals and no spaces:

    calibration-board-1;<columns>;<rows>;<spacing>;<dot>;<hole>;<origin column>,<origin row>;<x ring column>,<x ring row>;<y ring column>,<y ring row>;<first x>,<first y>;<width>,<height>

A reader works it out again and refuses a file whose id does not match: it
was changed after the board was made. Two boards of the same design share
an id.

## How flat

A dot standing out of the board's plane by some distance looks out of
place by up to the same distance when the board is tilted 45 degrees, and
by less at smaller tilts. For that to stay under a tenth of a pixel, the
board must be flat to a tenth of what one pixel covers: about 0.005 mm for
a board 130 mm wide filling an image 2448 pixels wide. Paper on cardboard
is nowhere near that. Glass, or a ground plate, is.
