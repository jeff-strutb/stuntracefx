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
| race | the view from above | nothing to do: a camera of the 3D, no 2D of its own (`race/overhead.c`) |
| race | the ending | on the one-player full window (its three demos), so drawn as the race is; no 2D of its own |
| race | results page after a race (and the championship's pages between races, the same page) | **drawn from its own state** (`picture.c results_page_draw`): its pieces from what their routines drew (`screen_pieces.c`), the readouts from the race's state, window 1 by the window setup, its bands as black rectangles |
| course screen | static, cards, records' box, wipe | **drawn from its own state** (`course_screen_draw`): the wipe's rows and level, the cards' bands; the wipe out as rectangles, no overlays; pieces still from the race's slot table |
| menus | logo, title, loader, selects, records, between-screens, the championship's close | **drawn from their own state** (`menu/menu_draw.c`, `menu_look.h`), pieces their own (`menu_pieces`); not yet seen in a run |
| pause | its own screen (already its own drawing, over the blurred picture) | **checked**: images, overlays and shaders of its own, no `pic` |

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
(Since: the art is decoded once into an image and each rectangle is taken in its colours from `video/atlas.c`; see
"The art as the game's own images".)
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

### The menus, the course screen and the results' page as one list each (2026-12-16)

Every screen that is not a race's view is now a single draw list the game makes. The engine gets that list as its only
layer: no tile layers, no sprite table, no windows, no colour maths and no per-line tables reach it for these screens.
`nshvc_palette_write` is still sent, because the 3D's images are indexed. The pieces:

- **`video/art.c`**: the game's own store of character sets and maps. `video_tiles_write` / `video_map_write`
  (`between.c`, deferred a picture as before) write there. The menus' sets and maps, the course screen's and the
  results' page's map are the game's alone (ids from $40000000, never sent). `race_video.tiles` is also sent to the
  engine, as the race's screens still read it. Each character keeps a version, so a picture is made again only where
  a cell's word or its character changed.
- **`video/screen_2d.c`**: the compositor. A screen's map becomes two RGBA pictures, the cells behind the pieces and the
  cells in front, with granite rows and a wrap where the map wraps. The pieces' art becomes one atlas per 16 colours, a
  character to a padded cell. The screen's rows are grouped into runs that show alike (same pictures, places, windows,
  light), and each run is cut where its windows begin and end. Each part is drawn back to front in the mode's stacking
  order: backdrop colour, pictures, pieces. A layer that is already a draw list (the menu's 3D car, the course
  screen's static, the results' panel row) is drawn into a screen-sized image first. Where the original added one layer
  over another (the title's art over its glow), the result is made once on the CPU and redone only when either moves.
- **`shaders/screen_2d.shade`**: the fixed colour added or taken away (halved or not), the clip to black and the fade.
  It works on 5-bit steps with the engine's own rounding, so the colours are the same to the level.
- **`picture.c`**: `menu_full_draw`, `course_full_draw` and `results_full_draw` fill a `Screen2D` from the screen's
  state and hand the list over (`list_only`). The menus' per-line tables (`menu_lines.c`) are now values the
  compositor reads (`menu_lines_values`) instead of `nshvc_lines`. The granite's wide map and page copy are gone
  (`menu_window.c`): the compositor draws the strip under the page. `course_lines_send` and `results_bg1_send` are
  gone.

What is still console-shaped: the screens describe themselves in `pic` (layers, windows, the per-line values), which
the compositor turns into runs of rectangles. The pieces come from the objects' piece list (`pic.sprites`,
`actors_build_sprites`), and for the results' page from the slot-written table (`sprites_place_results`). The course
wipe's state $0A and the results' bands use the engine's overlays (`course_wipe.c`). Next: each screen draws from its
own state (choices, records, the course's cards) as the HUD does, and `pic` goes.

What changed on screen:
- On the game selection's slide-in (7 pictures), the black box no longer overhangs the picture's right edge by up to 6
  columns: the 3D layer is now kept to the 256 x 224 picture, like the screen's other layers.
- The menu car's edge pixels differ by up to 11 levels out of 255 (28 pictures), because the car is resolved into an
  image before it is laid in.

Checked headless on Metal at 960 x 540, every picture compared to the pixel with the build before (b413a14c), same save:
- **Pictures:** the logo, title and attract demo, 2,500 with no input, identical. The menus by Start every 90 updates
  from 450, to the course menu's selects, the car and the Speed Trax course screen (cards, NOVICE CLASS records, wipe),
  2,000, identical apart from the two differences above. A Stunt Trax race (`SRFX_COURSE=0x0C`, accelerate held) to
  its TIME UP and the results' page with TRY AGAIN, CHANGE COURSE, CHANGE CAR and the car, 3,700, identical.
- **Builds:** macOS, headless and Windows (mingw cross).
- **Not run:** the championship's pages and close (no run reached one), the records screen from the menu, the easing
  between updates (headless pictures are taken at updates), Windows, any Intel GPU.

### The screens drawn from their own state (2026-12-16, later)

Jeff: no more harnesses or picture comparisons, write the code. This step replaced the compositor above (which turned
the screens' console-shaped description, layers, windows, colour maths and per-line values, into rectangles) with each
screen drawing itself. It was compiled on macOS and not run.

- **`video/screen_2d.c`** is now a kit: colour rectangles, maps of art made into pictures (behind and in front),
  a map lit by another (the title's glow), the course menu's granite, images (the 3D's), pieces, and shapes of row
  runs that split what is drawn into inside and outside. Light is colour: added or taken away, halved, black, the fade.
- **The menus** (`menu/menu_look.h`, `menu/menu_draw.c`). The screens' code sets `menu_look`: which screen, what it
  shows, the title's lit art, its falling art and its erase box, the course menu's stage (fading from the loader,
  panels sliding in, selections beside the car), the granite's place, the car box's darkening, the championship's
  objects. The row tables (`menu_lines.c`) are read as the screens' rows: the title's art and glow rows and its erase
  box; the course menu's panel places, darkened and covered rows and reveal edge; the championship's panel places,
  rows and object edge. The objects' pieces are the menus' own list (`actors.c`, `menu_pieces`). Between updates the
  update before's look, rows and pieces, their places eased toward the newest's. No menu code writes `pic`'s layers,
  windows, colour maths, main or sub screens, or sprites any more. `menu_tween.c` is gone.
- **The course screen** draws the static, the cards by band and the pieces from row 55. Inside the wipe the grey
  level is added or taken from what the wipe's maths names. The wipe out (state $0A) is the wipe's rows stretched to
  the screen (`course_wipe.c course_wipe_boxes`), taken from everything. There are no overlays.
- **The results' page** draws the texture, the panel's boxes and the pieces. Its fades take the fixed colour by row.
  Its opening and closing bands are black rectangles over the screen (`bands_boxes`). There are no overlays.
- **The old ending branch** in `draw_picture` (HUD sprites hidden from line 161) is gone: the ending runs on the
  full window, which never reached it.

Then (2026-12-16, later still), from main at 6bfc7cba:
- **The pieces** of the course screen and the results' page are made from what their routines drew, not from the
  sprite table (`video/screen_pieces.c`). Each routine records it in the game's state (`state.h`): the course screen's
  flashing group (`FlashingMetaspriteDraw`: set, place, colour phase), the page's car (`OverlaySpritesStep`: place,
  bob, frame, colours), the car choice's arrows (`ResultsMenu`), the records' cars (`records_wait`), the word over
  the totals (`OamWordRow5`) and the course's name (`total_line`), each cleared where the original hid its sprites
  (`OamBufferClear`, `OamBufferHideLarge`, `ChampionshipSpritesHide`, `HudSpritesHide`, `OamHideForHudMode`, the
  page's end). The page's panel readouts are the race's (`race_hud_readouts_draw`, `race_readouts`).
  `sprites_place_results` and the slot copies are gone.
- **The results' window 1**: by the window setup the frame chose (`windows.setup_shown`), read as `race_light.c`
  reads it. Setup 0 keeps the boxes and the page out where window 2 is open. Setup 8 keeps everything out where
  window 1 is open. Every setup does its maths (`windows.setup_maths`) where window 1 is open, with the fixed colour
  by row or the frame's one colour.
- **The course screen's `pic`** (layers, windows, colour maths, scrolls, mode, the sprite upload) is no longer set:
  `RaceScreenSetup` and `RaceCourseUpload` keep only what the draw reads.

Still left:
- Colours stay in `pic.palette` and the fade in `pic.brightness` (the 3D's indexed images need the palette).
  `pic.fills_window` still tells `fx_draw.c` a menu fills the window. The page's place is `results_bg2`'s
  (`g.backdrop_x/y[0]`).
- The course screen's and the results' pieces are not eased between updates: a picture between shows the update
  before's.
- Nothing of these steps has been run: every screen they touch is to be looked at.

### The art as the game's own images (2026-12-16)

The draws no longer index tile sets, maps or palette rows of the engine's, and nothing sends art to it in the console's
format. The data's art is decoded as it is loaded, into images of palette places (`video/art.c`, `ArtImage`: 128
pixels wide, a piece's number is its place), and composed or cut by name. It was compiled on macOS and not run.

- **Pictures** (`ArtPicture`): a layout composed from an image, pixel by pixel. It is composed again where its cells
  or their art change (the race results' picture, the car's, the turn's and the half characters). The menus' are
  `menu_pictures` (`menu/menu_art.h`): the title's art, glow, falling art and checks, the loader, the course menu's
  panels and granite (one for each animation frame), the championship's granite and panels (one for each step of the
  selection's picture). The course screen's cards and the results' page are `race_course_cards` and
  `race_results_map`.
- **Pieces** name their rectangle: the image and the place in it (`screen_2d.h` `Piece`). The draw takes each
  rectangle, in the colours it is drawn in, from one padded RGBA atlas (`video/atlas.c`), which the HUD's glyphs use
  too.
- **The menus' objects**: each screen names its sheet (`menu_art_sprites`). An object's animation no longer copies
  art into the sprites' characters: the places show the frame's rectangle instead (`menu_art_frame`, taken by each
  piece at the update's end, `menu_art_piece`).
- Gone: `video_tiles_write` / `video_map_write`, the menus' tile sets and map pages, `sprites_use_tiles`, the
  per-palette-row atlases of the HUD and the compositor.

### The hand-over: draw lists alone (2026-12-16)

`picture.c` gives the engine every screen's picture as draw lists, each drawn over the one before
(`nshvc_picture_lists`, engine API 6.25): no layers, mode, windows, colour maths, sprites, per-line tables or
brightness. The palette is still written for the 3D's indexed images. The race's lists, back to front: sky and hills,
3D, HUD (two players: 3D, HUD); its screen fade is black laid over them by the call. The other screens are one list,
their fades in their own colours. Colour 0 is drawn as the bottom list, and alone
where there is no screen of its own (the stop screen). The pause's
blur is a list given the same way. The console-shaped branch of `video_draw` is gone; other code still writes
`pic`'s layers, windows and sprites, which nothing reads for the picture. Compiled on macOS, not run.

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

