# Hyperroom

A reverb where the room is a shape you pick, and the shape decides the sound:
2D plates, 3D rooms and 4D hyper-rooms (the tesseract and friends), drawn in
a Tron-style room you can watch the echoes bounce around in.

![HYPERCUBE DRIFT: the tesseract turning through the 4th dimension](screenshots/main.png)

| | | |
|:-:|:-:|:-:|
| [![STARS view: the cube's echoes as a constellation](screenshots/thumbs/stars.png)](screenshots/stars.png) | [![FIELD view: slow colour picked by the room](screenshots/thumbs/field.png)](screenshots/field.png) | [![A circle plate, BRASS DRUM](screenshots/thumbs/plate.png)](screenshots/plate.png) |
| STARS: echoes as a constellation | FIELD: colour from the room | A circle plate |
| [![DIMENSION SHIFT: a playlist from triangle to 24-cell](screenshots/thumbs/playlist.png)](screenshots/playlist.png) | [![The preset list](screenshots/thumbs/presets.png)](screenshots/presets.png) | [![The tesseract](screenshots/thumbs/main.png)](screenshots/main.png) |
| Playlist morphing across dimensions | 12 presets | 4D room |

## How the shape makes the sound

- **Wall echoes:** one echo per wall. The sound starts just off-centre and you
  listen from the ring on the floor; each wall's echo is the sound's mirror
  image in that wall, so near walls answer first and from their side.
- **Second bounces:** off a wall and then a neighbour (corners) or the wall
  facing it.
- **Flutter:** walls that squarely face each other (square, hexagon, cube,
  octahedron, tesseract...) ping back and forth like clapping in a bare
  hallway; round rooms focus everything back to the middle and ping hardest.
  Odd-sided and pointy shapes (triangle, pentagon, tetrahedron, pyramid,
  5-cell) have no facing walls, so they don't.
- **The tail:** 16 delay lines feeding back into each other, each as long as a
  sound ray fired from the source travels in two bounces round the shape:
  even in round rooms (ringing), regular in boxes, scattered in pointy ones.
- **Corners scatter:** pointy rooms smear the sound into a wash, round ones
  stay sharp.
- **SPIN** turns the room, so walls drift past you; 4D rooms also turn
  through the 4th dimension, so they shimmer most.

Shapes are levelled so switching compares character, not loudness.

## Controls

- **2D PLATE / 3D ROOM / 4D ROOM** and **SIDES**: triangle to circle;
  tetrahedron, pyramid, cube, octahedron, dodecahedron, icosahedron, sphere;
  5-cell, tesseract, 16-cell, 24-cell. Between two steps SIDES morphs one
  shape into the other.
- **PLAYLIST:** up to 8 shapes, from any mode, that **MORPH** goes through in
  order (MORPH only shows while the playlist is on). `<` `>` or scroll pick
  the selected slot's shape, `+` adds one, REMOVE takes it out.
- **ROOM faders:** SIZE (2-60 m across), DECAY (0.2-30 s), PRE (pre-delay),
  DAMP, WIDTH, WALLS (how loud the echoes are), SPIN, MIX. Drag a fader's
  cap, or click its slot to jump there; scroll to nudge; right-click for the
  default.
- **Listener:** drag the cyan ring around the floor to move where you're
  listening from (right-click the floor to go back to the middle).
- **LFO** (sine, triangle, saw, square, drift), free or **SYNC**ed to the song
  (8 bars down to 1/16, triplets, dotted). Drag the **WIRE ME** plug onto any
  fader to wire it there; drag the orange tag under the fader for how much,
  right-click the tag to unwire.
- **Views:** ROOM (the shape in the Tron room: walls flash as the echoes hit),
  STARS (every echo a star: further out is later, the angle is where it comes
  from; second bounces linked to the first bounce they came from; flutter as
  rings; lights up in order on each hit, 12x slower) and FIELD (slow glowing
  colour: the room picks the colours, the sound how bright, DECAY how slowly
  it drifts, SPIN how it swirls).
- **12 presets**, in the top bar and your host's preset menu.
- Everything except the view automates.

Logo: "HYPERROOM" in the FIGlet font Isometric1. Text in Liberation Mono (SIL
Open Font License, in `fonts/`).

Formats: VST3 and CLAP (Windows). Mac builds to come.

## Build

Windows, from Linux:

    make WINDOWS=true CC=x86_64-w64-mingw32-gcc CXX=x86_64-w64-mingw32-g++

DPF goes in `dpf/` (or `../dpf`), with `patches/dpf-wine-pixel-format.patch`.

Tests: `tests/engine_test.cpp` (the sound on its own, every preset included)
and `tests/minihost.cpp` (a tiny VST3 host run under Wine: plays into it, uses
the window; `HYPERROOM_TOUR=1` takes the README screenshots).
