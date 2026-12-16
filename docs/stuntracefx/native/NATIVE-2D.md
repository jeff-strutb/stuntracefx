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
| race, one player | HUD: start lamp, map and its dots, speed, rank, REST, stars, best time, damage, boost, time | **done**: drawn natively (`video/race_hud.c`) from the race's state (`hud/race_readouts.c`); the window reads no sprite table |
| race, one player | panel boxes and frame (already images in the 3D's list) | indexed images: to RGBA |
| race, one player | window bands, fixed-colour bands (fades), colour cycling | **done**: the lighting, opening and closing drawn by the game (`video/race_light.c`, `shaders/light.shade`); no windows, colour maths or line tables in the full window |
| race, two players | backdrop and panels, frame, sprites, boxes, lighting | **done**: two lists, the HUD (`race_two_boxes_list`: boxes and readouts from the race's state, `hud/race_two_readouts.c`) over the 3D lit by player (`race_light.c`); no sprite table, tile layers, windows, colour maths or line changes |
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

At this step the HUD's routines still said what shows where, as the original's did: pieces in `pic.sprites`, placed
for the window by `sprites_place_full` (both gone from the race window since: below). `race_hud.c` draws them. A
piece listed earlier shows over one listed later, so they are drawn last first. Pieces of priority 0 or 1 lay behind the 3D and the backdrop, which cover the window, so they aren't drawn.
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

The old routines still write the table (the two-player screen and the results' page draw from it). The race's whole
window no longer reads it (next section).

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

### The rest of the race's HUD from the race's state (2026-12-16)

The one-player race window now draws its whole HUD from the race's state: `race_hud_draw` takes no sprites, the
engine's sprite layer stays off there, and `sprites_place_full` is gone (the results' page keeps its own placing,
`sprites_place_results`). Added to `hud/race_readouts.c`:

| readout | from | where |
|---|---|---|
| start lamp: housing (two rows of four 16 x 16) and lights | `hud_slide` as `hud_panel_sprites_x` places it (8-bit X, $B0 on parked, the carry quirk); `hud_lamp_lights` (ResultsPanelSteps' lines), `hud_lamp_go` (the marks turn them) | the screen's left edge (`screen_lamp_anchor_x`) |
| course map: frame (four 16 x 16) and dots | `hud_panel_b_x` - $0D in 8 bits, Y $70; the dots as `MapMarkersPanelB` last plotted them (`hud_dot_x/y/look`) | the left box's edge |
| right box | `hud_box`, chosen at set-up: rank and REST; a dash in each (`race_skipped`); best time (`hud_best`, BCD) and ticks; dashes and ticks (no time yet); stars of 40 (`stunt_score_high`) | panel row |

State the routines now keep where they used to move sprites: `hud_lamp_hidden` and `hud_map_hidden` beside the time's
and boost's flags (`OamHideForHudMode`, `ChampionshipSpritesHide`, `HudSpritesHide`/`HudSpritesPlace`),
`hud_lamp_slid` (the lamp keeps its parked place until the start's slide first places it), all cleared at set-up. The
lamp goes once player 1's phase reaches 6, the map's pieces beside the view are not shown (parked there or wrapped
round), as `place_full` did. The time shows in Stunt Trax only on its time trial (`hud_blank`, where
`stunt_record_sprites` moved it to $AC).

Between updates (`race_hud.c ease`), each readout glyph has an id (the readout and its place in it): a picture drawn
between two updates shows the update before's readouts, each glyph eased to its place at the newest update, and one a
race step moved (the dots, the gauges' markers) eased by the step's progress, as the sprites were
(`race_hud_step_end` keeps the last two steps' readouts).

What changed on screen: the readouts are the race's as each picture is drawn. The table showed some an update or two
late, and during the start's stages only one band of it was sent each frame (`OamDirectStage`), so the map's frame
reached its place a few frames later there, and its dots appeared up to half a second after the map was in (the
original's whole table went up only at a step, while no stage ran). The dots now show as soon as the map is in.

Checked headless on Metal at 960 x 540 against a build that drew the HUD from the table (the step before, readouts
off), same save for both:
- **Pictures:** 1,800 each of courses 0, 12, 20 and the attract demo; 1,500 of Test Run on courses $14 (fresh save: BEST
  with dashes; the dev save: `race_skipped`, a dash in RANK and REST) and 3, and 7,000 of a Test Run on a fresh save.
  The lamp matches in every picture, the map apart from its slide-in (16-27 pictures) and a dot an update late when it
  moves, the right box apart from a changed value an update late. The attract demo's map and right box are identical.
- **Builds:** macOS, iOS, Windows, Android and headless. The iOS simulator build fails in the engine's
  `rr_metal.m` (`addPresentedHandler`, from nativeshvc 303184b), not in this change.
- **Not run:** the best time's digits (no run set a record: the scripted car does not finish a lap), the easing
  between updates (headless pictures are taken at updates), a race's end, the ending, Windows, any Intel GPU.

## The race's lighting in the whole window (one player)

`video/race_light.c`. The original lit the view with the console's colour
maths in a window (the fixed colour added to or taken off the 3D, and the
sky and hills, inside window 1) and shut it by keeping the layers out of a
window. With no bezel, a window the bands open on any line covers the whole
screen, so by the window setup the picture's frame chose
(`windows.setup_shown`, kept by `WindowsSetupSelect`) the lighting is none,
lit or shut:

- lit: the 3D's list (and the sky's where the setup lights both) drawn into
  an image of the picture's own pixels (`nshvc_draw_list_to_image`) and laid
  back a texel to a pixel through `light.shade`, which adds or takes off the
  fixed colour exactly as the console's 5-bit maths did, by screen row (the
  level table's bands, or one colour);
- shut: no 3D or sky, colour 0 (less the fixed colour where the setup takes
  it off) in their place;
- the opening's and closing's bands (`WindowBandsAnimate`): black rows in
  the HUD's list, the view's rectangle stretched over the window.

The HUD takes none of it. Colour cycling needs nothing of its own: the
palette is written whole each picture and the HUD's atlases are made again
when their colours change.

Compared headless at 960 x 540 against the commit before (courses 0, 3 and
12, 1,800 pictures each, accelerate held): 0 and 3 identical; on 12 the
opening's bands now follow the windows' rows exactly where the old overlays
held three runs. On the lit courses (2, 9) the lit pictures differ only at
polygon edges and see-through dust (the image is sampled at the picture's
pixels rather than blended in the frame).

## Two players in the whole window

`picture.c` `full_two_draw`: two draw lists, nothing else (no sprite table,
tile layers, windows, colour maths or line changes).

- The HUD, `race_two_boxes_list` (`video/race_video.c`): each player's four
  boxes at its scale; the readouts from the race's state
  (`hud/race_two_readouts.c`), eased between updates as the one player's
  are (`race_hud_two_readouts`); those in a box drawn with it at its scale
  (one rectangle a glyph, from an atlas laid out as the sprites'
  characters), the others (the boost row, the start lamp) placed by
  `two_hud_place` as the sprites were (pieces to `screen_two_anchor`, the
  lamp about the rectangle's middle, shown only over the view).
- The 3D, each player's sky, hills and 3D (`race_two_player_list`), lit by
  player (`race_light_two_scene`); a view shut, or the bands, covered in the
  HUD's list before the HUD (`race_light_two_cover`).

Each player's colours are its own: the second player's boost row (colours
$E1-$E3 of set 6) takes the colours the original kept at the split
(`pic.race.colours_kept[1]`), its fixed colour and colour 0 are
`pic.race.fixed[1]` and `colour_0[1]`, in both layouts (the old full window
changed them only above and below, at the rectangle's first row).

| readout | from (state.h, recorded where the original drew it) |
|---|---|
| time | `hud_two_time[p]`: `HudDrawTime` in that half (it holds while the HUD does) |
| speed | `hud_two_speed[p]`: `HudDrawValueB`, `C` |
| damage, boost | `hud_two_damage/boost[p]` and their places: `HudGaugesPanelB`, `A` (each half every other frame); empty as set up until `hud_two_gauges_held` |
| map dots | `hud_two_dot_x/y/look[p]`: `MapMarkersPanelB`, `A` |
| start lamp | `hud_slide` (+$F8, +$4A), `hud_lamp_lights`, `hud_lamp_go`, from `hud_lamp_slid` |
| put away | `hud_two_gauges_off[p]` (`Top/BottomGaugeSpritesOff`), `hud_two_panel_off[p]` (`Top/BottomHudSpritesOff`) |

What changes on screen: the readouts show the state of the picture's own
update, a frame sooner than the sprite table did (the split screen's raster
wrote its sprites after the picture's upload); the start lamp appears in
place when it first slides in rather than its pieces easing in from the
parked column. Checked against the sprite table per picture during
development; not compared again after the last change.

