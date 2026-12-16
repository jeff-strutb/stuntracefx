# The 2D rewrite: the game's own 2D, no console-shaped picture (Jeff, 2026-12-16)

Jeff: "There should be no 'emulation-esque' code in any of the ports at all. True native end to end is the standard."
Then: "Start the 2D rewrite."

## Where it starts

Every screen's 2D goes through `pic` (`video/picture.h`), a block shaped like the console's picture: a mode, three BG
layers of tiles and maps, main and sub screens, colour maths, windows, a 256-entry BGR15 palette, 128 sprite slots and
per-line tables. `video_draw` hands it to the engine's console-shaped API every picture (`nshvc_layer_set`,
`nshvc_sprites_set`, `nshvc_palette_write`, `nshvc_lines`, `nshvc_windows_set`, `nshvc_blend_set`). The engine then
reproduces the console's picture on the GPU: tile instances, sprite order by stencil, windows by stencil, colour maths and
a palette chosen per row in every fragment. About 18,000 lines of the game (`video/`, `hud/`, `menu/`, `pause/`) write
`pic`, most as the original's routines did (`RaceVideoUpload1P`, `ScrollHdmaSet`, `OamDirectStage`).

## Where it goes

- Each screen's 2D is drawn from what it means: the speed, the rank, the menu's choices, the course's hills. It uses draw
  lists of rectangles and triangles, coloured or textured from the game's own images, in the screen's units, in layer
  order: back (sky, hills), the 3D, front (HUD, menus).
- The cartridge's art becomes images when it is loaded or changes: 4bpp characters, maps and palettes decoded once into
  RGBA pictures and atlases. No per-picture tile or palette work, and no indexed images read through the console's
  palette.
- Nothing per line. A colour that changes down the screen is a run of rectangles. A screen-wide effect (a fade, a wipe)
  is a rectangle or a few triangles over what it covers. A window is the shape it shows.
- No sprite slots, priorities, main or sub screens, or colour maths. Order is draw order. See-through is an image's
  alpha.
- When no screen writes `pic`, `picture.c`'s hand-over to the console API goes, and the game asks the engine for a
  picture of draw lists only (an engine call to add then: no tile layers, no stencil, no per-pixel maths).

The game's logic (what the original computed) stays. What changes is how its result reaches the screen.

## Progress

| screen | piece | state |
|---|---|---|
| race, one player, full window | sky and hills (BG2 tiles, the sky's colour per line) | **done** (`video/backdrop.c`) |
| race, one player | HUD pieces: digits, lamps, countdown, time, boost, gauges, map and its dots (sprites) | **drawn natively** (`video/race_hud.c`); the HUD's routines still say what shows where through `pic.sprites` |
| race, one player | HUD readouts: speed and MPH, rank, REST, damage gauge, boost row, time | **from the race's state** (`hud/race_readouts.c`) |
| race, one player | HUD: start lamp, map and its markers, Stunt Trax's score, best times, words | next: still from `pic.sprites` |
| race, one player | panel boxes and frame (already images in the 3D's list) | indexed images: to RGBA |
| race, one player | window bands, fixed-colour bands (fades), colour cycling | |
| race, two players | backdrop and panels (already images in the list), frame (BG1 tiles), sprites | |
| race | the view from above's pieces, results page, ending | |
| course screen | static, cards, wipe (overlays and per-line edges) | |
| menus | title, logo, selects, records, results, between-screens (tiles, sprites, per-line tables) | |
| pause | its own screen (already its own drawing, over the blurred picture) | check |

### The race's sky and hills (2026-12-16)

`backdrop.c`. The course's panorama (32 rows of 128 characters, 1024 x 256 pixels) is decoded from the race art, its map
and the palette into an RGBA picture. It is remade when the art or map changes and recoloured when the palette does.
Each picture draws, in a list of its own on BG2's place behind the 3D:
- each screen row's sky colour (`race_full_sky_colour`), runs of one colour as one rectangle;
- the panorama at the heading's and pitch's place (`race_hills_full`), repeated across.

Colour 1 (the sky) is see-through, so the row's sky shows there as before. No panorama on courses 0, 3, 5, 8, 10 or 12
has a pixel of colour 0. The panorama sits one row above its scroll, where the console's layer showed it (a layer's
first line showed the row below its scroll). Gone from the race's full window: BG2's tiles and map (the 128 x 192 wide
map and its writes) and the per-line palette.

Checked: 500 pictures each of courses 0, 3 and 12, headless on Metal at 960 x 540, compared pixel for pixel with the
tiles' pictures. Everything is in place. Pixels differ only where an edge falls inside a window pixel: a sky row's edge,
or a texel's edge against the sky, now mixed by the draw list's samples where the tiles mixed exactly. That's at most 66
levels on courses 0 and 3, and up to 128 on course 12's fine crowd art, all at single edge pixels.

### The race's HUD pieces (2026-12-16)

`race_hud.c`. The one-player race's full window now has no console sprites. Its picture is three draw lists, in order:
the HUD's pieces (BG1's place, in front), the 3D (BG2's) and the sky and hills (BG3's). The engine's sprite layer is
off (`nshvc_sprites_set` with none). The windows and colour maths the game set for BG1 and BG2 go to the layers that
now hold them. The HUD's list takes none, and the panel row's boxes are in it, under the pieces (`race_panel_boxes_draw`),
no longer in the 3D's list: the race's lighting windows (colour added or taken off BG1 in a window, setups 0, 2, 4 and 6)
lit or darkened part of a box while its words stayed as they were (Jeff, 2026-12-16: "the HUD should always sit as the
last layer on the screen, not effected by 3d scene rendering"). Two players: the boxes and the pieces drawn in them
are a screen-sized list on BG1 (`race_two_boxes_list`), over the 3D's list on BG2 and under the sprites, with the
sprites' windows and colour maths, so they follow the split screen's openings as the rest of the HUD does and never the
lighting. Checked headless on Metal at 960 x 540: the Battle Trax launch (`SRFX_COURSE=0x10`), 1,500 pictures, the boxes
in place with their digits and the box grey the same in every race picture.

The HUD's routines still say what shows where, as the original's did: pieces in `pic.sprites`, placed for the window
by `sprites_place_full`. `race_hud.c` draws them. A piece listed earlier shows over one listed later, so they are drawn
last first. Pieces of priority 0 or 1 lay behind the 3D and the backdrop, which cover the window, so they aren't drawn.
The art (characters $200-$3FF) is decoded into an RGBA picture for each set of 16 colours it is drawn in, at 128 + 16p.
Each character sits in a 10 x 10 cell with its edge texels repeated round it, so an edge pixel mixes only its own
texels. Each picture is remade when the art or its colours change. Each character of a piece is a rectangle. A tall
piece flipped down flips each square half in place, as the console did. Neighbouring rectangles from the same picture
are drawn in one call.

The next step replaces the HUD's routines (`hud/`: slot tables, digits written into slots, the original's sprite
programs) with drawing from the race's state (time, speed, rank, damage, boost, map), so `pic.sprites` and
`sprites_place_full` go from the race.

Checked: 500 pictures each of courses 0, 3 and 12, headless on Metal at 960 x 540, against the sprite layer's
pictures. Every piece is in place, and frame 100 of course 0 is identical. Differences are single pixels at a
character's edge (MSAA coverage against the sprite layer's exact edges). Over every 5th frame: courses 0 and 3 at most
92 and 64 levels, most of them under 32; course 12 at most 59. Batching the calls changed no picture (500 of 500
identical). Render at 2560 x 1440 on the M4 Pro: course 0 about 0.7-1.1 ms, course 12 about 0.9-1.8 ms. Builds on
macOS, iOS, Windows (D3D12), Android and headless. Not run: the race's ending (it hides the panel's pieces below line
161: `place_full` still does), Windows, any Intel GPU.

### The race's HUD readouts from the race's state (2026-12-16)

`hud/race_readouts.c`. The one-player race's readouts are drawn from what they show, not from the sprite table:

| readout | from | where |
|---|---|---|
| speed, three digits, and MPH | `status_level[0]` | SPEED box |
| rank | `hud_rank`: the rank the HUD last took (`player_rank[0]`, 1 with `time_override`), at set-up and each frame | RANK box (Speed Trax) |
| tries left | `hud_rest`: `tries_left` as the HUD was set up, as the original drew it once | REST box (Speed Trax) |
| damage: four 16 x 16 cells and the marker | `hud_damage_held` (`gauge_one[0]`) at `gauge_place[0]`, `[2]` | DAMAGE box |
| boost: six 8 x 8 cells, marker, caps, BOOST | `hud_boost_held` (`kept_enable[0]`) at `gauge_place[4]`, `[6]` | the left box's edge |
| time: minutes, seconds, hundredths and the ticks | `clock_minutes`, `clock_seconds`, `clock_fraction` (BCD) at `hud_marker_x` | the right box's edge |

They are laid out on the original's 256 x 224 screen as it laid them, then placed as `sprites_place_full` placed their
sprites: in the panel band by the box under each glyph's middle and down to the window's bottom, gone in the ending;
on the view's rows by `screen_hud_edge_x` (the map's leftmost column, the time's rightmost by its widest digit) and
`screen_anchor_y`, and only inside the view's columns, so the boost row slides in from the left as `gauge_place[4]`
rises to $1F and the time from the right as `hud_marker_x` falls to $AC.

The original said "out of sight" by moving sprites off the screen. These are now state the routines keep:
`hud_time_hidden` and `hud_boost_hidden`, set where it hid those rows (`OamHideForHudMode`, `HudSpritesHide`,
`RaceHudSetup`'s `race_hud_sprites_hide`) and cleared where it put them back (`HudSpritesPlace`, the set-up). The time
is also out of sight while the HUD holds (`hud_hold`), in Stunt Trax (its own time display) and with `race_skipped`.
The gauges show the values `HudGaugesPanelB` last took: it follows them while panel B is in and they stay after, as
the original's sprites kept them; before it first runs the bars show empty, as the HUD's list set them.

The old routines still write the table (the two-player screen and the results' page draw from it). In the race's
whole window, `race_hud.c` leaves the table's copies of the readouts out (`race_readouts_slot`) and draws the
readouts over the remaining pieces.

What changed on screen: the values are the race's as the picture is drawn, a step or two fresher than the table's,
which held what it last copied (the speed read 044 where the table showed 031). The slide-ins at the start are smooth.
The table was copied in bands at set stages (`OamDirectStage`), so its rows vanished for a frame mid-slide and pieces
stacked at $FF. Positions, art and colours are otherwise the table's.

Checked:
- **Readouts against the table, every picture:** a temporary check while driving (scripted input holding B) for 6,000
  updates on courses 0 (Speed Trax), 12 (Stunt Trax) and 20 (a course with the time set). Every glyph's place, art,
  colours and flips matched the table's sprite, apart from the lag and the slide-ins above. A stretch of about ten
  pictures after a Stunt Trax end showed the table keeping a boost row the race had hidden; the table catches up there
  too.
- **Pictures:** 1,800 pictures each of courses 0 and 12 at 960 x 540, old HUD against new. All differences are inside
  the readouts' own rows (the time, the panel band). The final build matches the checked one picture for picture.
- **Builds:** macOS, iOS, Windows (D3D12), Android and headless.
- **Not run:** a race's end on a Speed Trax course (the scripted car does not finish), the ending, a replay or pause's
  `HudSpritesPlace`, Windows, any Intel GPU.
