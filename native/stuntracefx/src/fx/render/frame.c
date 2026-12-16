/*
 * frame.c: the Super FX code of asm/stuntracefx/render/frame.asm, written from it by
 * the generator.
 *
 * frame.asm: the Super FX's frame program (01:AB13), the object walk
 * (01:AB81), the object sprite (01:B0D9), the effects' spawn (01:B6D5)
 * and the weather (01:BC7D). C: src/stuntracefx/render/frame.c.
 */

#include <string.h>
#include "fx/fx.h"
#include "fx/fx_scripts.h"
#include "fx/math/fx_tables.h"
#include "fx/fx_far.h"
#include "fx/fx_draw.h"
#include "fx/fx_ground.h"
#include "fx/fx_view.h"
#include "fx/fx_weather.h"
#include "nshvc/nshvc.h"
#include "system/perf.h"
#include "video/video.h"

/*
 * @routine 01:AB13 FxFrameProgram
 * WHAT IT DOES: A program the S-CPU starts once a frame: clears the
 * screen (unless the byte at $01C4 is 0), draws the
 * objects of the sorted draw list (FxObjectsDraw), the weather
 * (FxWeatherDraw, by bits 0 and 1 of the word at +$8A of the record
 * $247A points to; none clears $2B94), the effects (FxEffectsRun) and
 * the text (FxTextNotice), then STOP.
 * HOW: R10 = $0240 before each part; $01B4 = 0; CMODE 0; $26EE = $10
 * for the first weather; RPIX before the STOP writes the pixel caches
 * out.
 * Entry: started by the S-CPU.
 * Exit: (at the STOP) as the last part leaves the registers, flags and
 * RAM; R14 and the ROM buffer move as on the Super FX.
 */
static void frame_program(uint16_t draw_list_end);

/* The frame program's drawing is the picture's 3D; the HUD's programs that
   follow it draw the HUD (fx_draw_part). */
void FxFrameProgram(uint16_t draw_list_end)
{
    fx_draw_part(0);
    frame_program(draw_list_end);
    fx_draw_part(1);
}

static void frame_program(uint16_t draw_list_end)
{
    uint16_t weather;
    uint16_t word_1c4;
    uint16_t weather_flags;
    uint16_t weather_record;

    (void)draw_list_end;                /* the near list's end: the pass walks the list itself (fx_far.c) */
    word_1c4 = fx_work.screen_clear;
    if ((uint16_t)(word_1c4 & 0xFF) != 0)
        fx_op_clear();
    fx_work.draw_mode = 0;
    if (race_full_window() || race_two_full_window()) {
        nshvc_profile_begin(perf_ground);
        fx_ground_draw();               /* the course's ground or water under everything (fx_ground.c) */
        nshvc_profile_end();
    }
    nshvc_profile_begin(perf_far);
    fx_far_pass();                      /* the objects past the near list's block, in view (fx_far.c) */
    nshvc_profile_end();
    nshvc_profile_begin(perf_near);
    fx_far_parked();               /* every object, near and far, in one order by depth (fx_far.c) */
    nshvc_profile_end();
    fx_draw_held_by_view(0);
    fx_draw_water();                    /* with the depth test the see-through water after the solid 3D (fx_draw.c) */
    fx_pen_options(0);
    weather_record = fx_work.view_record;
    if (weather_record == 0) {
        fx_work.weather = 0;
    } else {
        weather_flags = fx_rec(weather_record)->flags8a;
        if (weather_flags & 1) {
            fx_work.effect_max = 0x0010;
            FxWeatherDraw(1, FX_DROPS);
        } else if (weather_flags & 2) {
            FxWeatherDraw(2, FX_DROPS);
        } else {
            fx_work.weather = 0;
        }
    }
    FxEffectsRun();
    fx_draw_world_end();                /* the text is on the screen, not in the world (fx_draw.c) */
    fx_work.effect_max = 0;
    /* The nearest car's label (its arrow, when it is behind the player's) is
       placed for the game's camera: under the view's centre, toward the
       car's side. A picture drawn from another view (from above, or between
       while the view switches: race/overhead.c) shows none (Jeff,
       2026-11-30: "Hide the green arrows indicating cars behind you when
       you're in isometric mode, since those don't make sense to show then"). */
    if (!fx_view_on()) {
        FxTextNotice();
    }
    return;
}


/*
 * @routine 01:AB81 FxObjectsDraw
 * Draws every object of the draw list from $023C, by its FxDrawRecord: its angles and flags; a record with flags
 * bit 2 adds a burst of effect particles (FxEffectsAdd) and draws them (FxParticlesDraw); else its model's header
 * (bank $00) picks the model by distance (+$16, +$18, +$1A at depths $3E8, $7D0, $BB8) and the object is drawn as a
 * model (FxModelDraw) or, with flags bit 3 and $01B4's low byte clear, as a sprite (FxObjectSprite).
 */
static uint16_t object_materials(const FxDrawRecord *dr)
{
    uint16_t table = dr->materials;

    if (table == 0) {
        table = fx_model_header(dr->model).material_table;
        if (table == 0x8F91 && fx_work.material_override != 0)     /* the mark for $108A's */
            table = fx_work.material_override;
    }
    return table;
}

static void object_model(const FxDrawRecord *dr)
{
    fx_work.draw_look = dr->look;
    fx_work.tex_u_off = (uint16_t)(dr->tex_u << 8);
    fx_work.tex_v_off = (uint16_t)(dr->tex_v << 8);
    if (fx_work.points != 0)
        FxModelDraw();
}

static uint16_t object_draw(const FxDrawRecord *dr, uint16_t draw_list_end)
{
    FxModelHeader header;
    uint16_t model = dr->model, depth, count;

    fx_work.turned[1] = dr->y;
    fx_work.turned[0] = dr->x;
    fx_work.turned[2] = dr->z;
    if (dr->flags & 4) {                /* an effect: its particles */
        count = (uint16_t)(dr->effect_count & 7);
        fx_work.points_total = count ? count : 0xFFFF;
        if (!(fx_work.points_total & 0x8000))
            FxEffectsAdd(fx_work.points_total, dr->effect_b, dr->particles, dr->effect_a);
        return FxParticlesDraw(dr->particles);
    }
    if (!(dr->flags & 2) || (dr->flags & 8))
        fx_work.material_table = object_materials(dr);
    else
        fx_work.material_table = 0x8D30;
    header = fx_model_header(model);
    fx_work.detail_level = header.detail;
    depth = fx_far_depth(dr->z);        /* a far object's by its true depth */
    if (depth >= 0x0BB8)
        header = fx_model_header(header.lod[2]);
    else if (depth >= 0x07D0)
        header = fx_model_header(header.lod[1]);
    else if (depth >= 0x03E8)
        header = fx_model_header(header.lod[0]);
    fx_work.geometry = header.geometry;
    fx_work.model_bank = header.bank;
    fx_work.points = header.points;
    fx_work.object_kind = dr->kind;
    fx_work.part_word = dr->part;
    fx_work.material_mask = dr->material_mask;
    if (!(dr->flags & 8) || (fx_work.draw_mode & 0xFF)) {
        object_model(dr);
        return draw_list_end;
    }
    fx_romb(0);                         /* a sprite */
    fx_work.sprite_size = fx_model_header(model).sprite_size;
    fx_work.sprite_material = dr->look;
    fx_work.sprite_scale = (uint16_t)(int16_t)(int8_t)dr->tex_u;
    if (fx_work.geometry != 0)
        draw_list_end = FxObjectSprite(8, draw_list_end).source_row_accum_out;
    return draw_list_end;
}

void FxObjectsDraw(uint16_t draw_list_end)
{
    uint16_t at;
    FxDrawRecord *dr;
    int c;

    for (at = fx_work.draw_list; at != 0; at = fx_draw_record(at)->next) {
        dr = fx_draw_record(at);
        fx_romb(0);
        fx_pen_options(0);
        fx_work.points_total = 0;
        for (c = 0; c < 3; c++)
            fx_work.angles[c] = dr->angle[c];
        fx_angle_record(at);
        fx_far_record(at);
        fx_face_object(at);             /* its corners made exactly from its draw record (fx_face.c) */
        fx_draw_held_by_view(dr->flags & 0x80);     /* placed in the view's space: not the world's (fx_draw.c) */
        fx_solid_object(dr->model, at);
        if (dr->model != 0)
            draw_list_end = object_draw(dr, draw_list_end);
        fx_face_object(0);              /* no object's: what follows draws from the chip's numbers */
    }
    return;
}


/*
 * @routine 01:B0D9 FxObjectSprite
 * WHAT IT DOES: Draws an object as a sprite scaled by its depth: its
 * screen position (FxProjectScaled), its colour from its material
 * (FxSpriteMaterial), and its rows of texels plotted, clipped to the
 * screen; nothing when its depth $002A is at most $0080.
 * HOW: Pushes R11 on the R10 stack; the size from $00CE and $00AA
 * shifted by $0032; the drawing goes on in FxObjectSpriteRows
 * (01:B2ED); returns by pulling R15.
 * Entry: R10 = stack; R11 = return address; the object in $0020-$002A,
 * $00AA, $00CE, $00D6.
 * Exit: as the code leaves the registers, flags and RAM; R14 and the
 * ROM buffer move as on the Super FX.
 */
static FxObjectSpriteResult object_sprite(uint16_t sprite_scale, uint16_t draw_list_end);

/* The sprite, or a solid in its place (fx_solid.c), drawn as it returns. */
FxObjectSpriteResult FxObjectSprite(uint16_t sprite_scale, uint16_t draw_list_end)
{
    FxObjectSpriteResult r = object_sprite(sprite_scale, draw_list_end);

    fx_solid_end();
    return r;
}

static FxObjectSpriteResult object_sprite(uint16_t sprite_scale, uint16_t draw_list_end)
{
    uint16_t place_x = 0, place_y = 0, place_size = 0;  /* the place projected, for fx_sprite_place */
    uint16_t x;
    uint16_t y;
    uint16_t ba;
    uint16_t bc;
    uint16_t c8;
    uint16_t ce;
    uint16_t x_2;
    uint16_t y_2;
    uint16_t ba_2;
    uint16_t bc_2;
    uint16_t ce_2;
    uint16_t ce_3;
    uint16_t ce_4;
    uint16_t count;
    uint16_t scale;
    uint16_t size_1;
    uint16_t count_2;
    uint16_t size_sum;
    uint16_t tex_bank;
    uint16_t tex_base;
    uint16_t tex_mask;
    uint16_t clip_width;
    uint16_t scale_word;
    uint16_t tex_mask_2;
    uint16_t texel_step;
    uint16_t pulled_size;
    uint16_t sprite_size;
    uint16_t doubled_size;
    uint16_t size_negated;
    uint32_t scale_product;
    uint16_t size_headroom;
    uint16_t sprite_clip_w;
    uint16_t sprite_clip_x;
    uint16_t sprite_colour;
    uint16_t sprite_left_x;
    uint16_t depth_positive;
    uint16_t sprite_visible;
    uint16_t sprite_material;
    uint16_t projection_scale;
    uint16_t screen_position_x;
    uint16_t screen_position_y;
    uint16_t sprite_size_field;
    uint16_t clip_width_recheck;
    uint16_t screen_position_x_2;

    depth_positive = fx_work.turned[2];
    if (!((uint16_t)((uint16_t)(0 - depth_positive) + 0x0080) & 0x8000) && !fx_solid_tree_now()) {
        return (FxObjectSpriteResult){draw_list_end};
    } else {
        /* A tree drawn in 3D (fx_solid.c) is drawn whatever its middle's
           depth: its faces are clipped at the near plane one by one, and
           its canopy reaches past the window's edge from a middle within
           $80 of the eye or behind it. The sprite's own code, whose quads
           the tree leaves out, takes it at $81, the nearest it draws. */
        if (!((uint16_t)((uint16_t)(0 - depth_positive) + 0x0080) & 0x8000))
            depth_positive = 0x0081;
        fx_solid_begin();
        ce = fx_work.sprite_scale;
        sprite_size_field = ce;
        if (ce & 0x8000) {
            x = fx_work.turned[0];
            y = fx_work.turned[1];
            { FxProjectScaledResult r_ = FxProjectScaled(x, y, depth_positive, sprite_scale); screen_position_x = r_.screen_position_x; screen_position_y = r_.screen_position_y; scale = r_.scale; };
            place_x = x;
            place_y = y;
            fx_work.sprite_screen_x = screen_position_x;
            fx_work.sprite_screen_y = screen_position_y;
            pulled_size = sprite_size_field;
            size_negated = (uint16_t)((uint16_t)~pulled_size + 1);
            ce_2 = size_negated;
            if (size_negated != 0) {
            } else {
                return (FxObjectSpriteResult){draw_list_end};
            }
        } else {
            count = fx_work.detail_level;
            count_2 = count;
            if (count == 0) {
            } else {
                doubled_size = sprite_size_field;
                for (;;) {
                    count_2 = (uint16_t)(count_2 - 1);
                    doubled_size = (uint16_t)(doubled_size + doubled_size);
                    if (count_2 != 0) {
                        continue;
                    } else {
                        break;
                    }
                }
                sprite_size_field = doubled_size;
            }
            sprite_size = fx_work.sprite_size;
            size_sum = (uint16_t)((uint16_t)(sprite_size + sprite_size) + sprite_size_field);
            projection_scale = size_sum;
            if (size_sum != 0) {
            } else {
                projection_scale = 1;
            }
            if (fx_far_shift()) {       /* a far sprite's size halved with its place (fx_far.c) */
                projection_scale = (uint16_t)(projection_scale >> fx_far_shift());
                if (!projection_scale)
                    projection_scale = 1;
            }
            x_2 = fx_work.turned[0];
            y_2 = fx_work.turned[1];
            { FxProjectScaledResult r_ = FxProjectScaled(x_2, y_2, depth_positive, projection_scale); screen_position_x_2 = r_.screen_position_x; screen_position_y = r_.screen_position_y; size_1 = r_.size_1; scale = r_.scale; };
            place_x = x_2;
            place_y = y_2;
            place_size = projection_scale;
            fx_work.sprite_screen_x = screen_position_x_2;
            fx_work.sprite_screen_y = screen_position_y;
            /* A zoomed view (fx_view.h) shows the sprite `zoom` times the
               size the chip works out, so one the chip rounds to nothing
               (a car's tyre far off: 50 * 128 / 17000, under half a pixel)
               is drawn while its zoomed size is half a pixel or more, from
               a box of one pixel, which fx_sprite_place maps onto its exact
               size; its solid (fx_solid.c) takes its own size as ever. */
            if (size_1 == 0 && fx_view_zoom() > 1.0f && depth_positive && !(depth_positive & 0x8000)
                && (double)projection_scale * 128.0 * fx_view_zoom() / depth_positive >= 0.5)
                size_1 = 1;
            ce_2 = size_1;
            if (size_1 != 0) {
            } else {
                return (FxObjectSpriteResult){draw_list_end};
            }
        }
        size_headroom = (uint16_t)((uint16_t)(0 - ce_2) + 0x00F0);
        if (!(size_headroom & 0x8000)) {
        } else {
            ce_2 = (uint16_t)(size_headroom + ce_2);
        }
        fx_work.sprite_scale = ce_2;
        fx_sprite_place(place_x, place_y, depth_positive, place_size, fx_work.sprite_screen_x,
                        fx_work.sprite_screen_y, ce_2);
        sprite_material = fx_work.sprite_material;
        FxSpriteMaterial(sprite_material, screen_position_y, scale);
        sprite_visible = fx_work.face_word;
        if (sprite_visible == 0) {
            return (FxObjectSpriteResult){draw_list_end};
        } else {
            ce_3 = fx_work.sprite_scale;
            tex_mask = fx_work.tex_mask;
            fx_work.sprite_texture_size = (uint16_t)((uint16_t)(tex_mask & 0xFF) + 1);
            sprite_colour = fx_work.colour;
            fx_pen_colour((uint8_t)sprite_colour);
            fx_pen_options((uint16_t)(sprite_colour << 8 | sprite_colour >> 8));
            fx_solid_colour(fx_pen.colour, fx_pen.options);
            fx_work.sprite_clip_x = (uint16_t)((uint16_t)~ce_3 + 1);
            clip_width = fx_work.view_right;
            fx_work.sprite_clip_w = (uint16_t)(clip_width - ce_3);
            ba = fx_work.sprite_screen_x;
            sprite_left_x = (uint16_t)(ba - (uint16_t)((uint16_t)(ce_3 >> 1) - 0xFFFF - !(ce_3 & 1)));
            fx_work.sprite_screen_x = sprite_left_x;
            sprite_clip_x = fx_work.sprite_clip_x;
            if (!((uint16_t)((uint16_t)(sprite_left_x - sprite_clip_x) - 1) & 0x8000)) {
                clip_width_recheck = fx_work.view_right;
                if (!((uint16_t)(sprite_left_x - clip_width_recheck) & 0x8000)) {
                    return (FxObjectSpriteResult){draw_list_end};
                } else {
                    bc = fx_work.sprite_screen_y;
                    fx_work.sprite_screen_y = (uint16_t)(bc - (uint16_t)((uint16_t)(ce_3 >> 1) - 0xFFFF - !(ce_3 & 1)));
                    c8 = fx_work.sprite_texture_size;
                    if (ce_3 < c8) {
                        fx_romb(0);
                        scale_word = fx_reciprocal(ce_3);
                        scale_product = (uint32_t)((int32_t)(int16_t)(uint16_t)(c8 << 8 | c8 >> 8) * (int16_t)scale_word);
                        texel_step = (uint16_t)((uint16_t)(scale_product >> 16) << 1 | (int)(scale_product >> 15 & 1));
                        bc_2 = fx_work.sprite_screen_y;
                        ce_4 = fx_work.sprite_scale;
                        tex_bank = fx_work.tex_bank;
                        fx_romb(tex_bank);
                        tex_base = fx_work.tex_base;
                        ba_2 = fx_work.sprite_screen_x;
                        tex_mask_2 = fx_work.tex_mask;
                        {
                            uint16_t accum = fx_sprite_shrink(ce_4, c8, texel_step, ba_2, bc_2, tex_bank, tex_base, tex_mask_2);

                            return (FxObjectSpriteResult){accum};
                        }
                    } else {
                        { FxObjectSpriteRowsResult tr_ = FxObjectSpriteRows(ce_3, c8); return (FxObjectSpriteResult){tr_.row_error_out}; }
                    }
                }
            } else {
                return (FxObjectSpriteResult){draw_list_end};
            }
        }
    }
}


/*
 * @routine 01:B2ED FxObjectSpriteRows
 * WHAT IT DOES: The rows of an object sprite: the texel step from the
 * size (FxDivide32By16Halving, or $FFFF when the size is the scale),
 * then each row of texels from the sprite's texture (bank $00A6,
 * address $00A8, mask $00D4) plotted between the screen's edges,
 * columns stepped by R9; mirrored when the mask's bit 15 is set
 * (01:B3AB).
 * HOW: Reached from FxObjectSprite (01:B1CA jumps here, after
 * FxProjectScaled's code ends at 01:B2EC). CACHE; GETC, PLOT in a LOOP
 * per row; returns by pulling R15 for FxObjectSprite.
 * Entry: as FxObjectSprite leaves them: R1 = the size, R6 = the scale;
 * R10 = stack.
 * Exit: as the code leaves the registers, flags and RAM; R14 and the
 * ROM buffer move as on the Super FX.
 */
FxObjectSpriteRowsResult FxObjectSpriteRows(uint16_t sprite_size, uint16_t scale)
{
    uint16_t ba;
    uint16_t bc;
    uint16_t c8;
    uint16_t divisor;
    uint16_t tex_bank;
    uint16_t tex_base;
    uint16_t tex_mask;
    uint16_t row_error;
    uint16_t texel_step;
    int row_error_ok;
    uint16_t texel_step_even;
    int row_error_ok_mirror;

    divisor = sprite_size;
    if (scale != divisor) {
        texel_step = FxDivide32By16Halving(scale, 0, divisor);
    } else {
        texel_step = 0xFFFF;
    }
    c8 = fx_work.sprite_texture_size;
    ba = fx_work.sprite_screen_x;
    bc = fx_work.sprite_screen_y;
    row_error = 0;
    tex_bank = fx_work.tex_bank;
    fx_romb(tex_bank);
    tex_base = fx_work.tex_base;
    texel_step_even = (uint16_t)(texel_step & ~1);
    tex_mask = fx_work.tex_mask;
    {
        uint16_t error = fx_sprite_magnify(c8, texel_step_even, ba, bc, tex_bank, tex_base, tex_mask);

        return (FxObjectSpriteRowsResult){error};
    }
}


/*
 * @routine 01:B6D5 FxEffectsAdd
 * WHAT IT DOES: Adds R3 effect particles of kind R0 (1 to 7) at R1 / R2
 * to the twenty 14-byte slots at $273E (a slot with byte 0 free), each
 * kind's speeds, life and colour from the random seed at $01D0.
 * HOW: Pushes R11 on the R10 stack; ROMB $14, RAMB 0; a LOOP of R12 =
 * 20 (R13 = $B6F4) over the slots; the seed stepped as SWAP, ROR, ADD,
 * ADC; returns by pulling R15.
 * Entry: R0 = kind, R1, R2 = place, R3 = count; R10 = stack; R11 =
 * return address.
 * Exit: R0-R9 as the last slot left them; $01D0 = the seed; R12, R13
 * the loop; the rest as the code leaves them.
 */
void FxEffectsAdd(uint16_t kind, uint16_t place_x, uint16_t place, uint16_t count)
{
    uint16_t count_2;
    uint16_t all_next;
    uint16_t all_prev;
    FxParticle *slot_ptr;
    uint16_t random_seed;
    uint16_t kind6_speed_x;
    uint16_t kind6_speed_y;
    uint16_t kind6_seed_rot;
    uint16_t kind7_seed_rot;
    int kind_at_most_2;
    int kind_at_most_3;
    int kind_at_most_4;
    uint16_t particles_left;
    uint16_t kind2_seed_rot_1;
    uint16_t kind2_seed_rot_2;
    uint16_t kind2_seed_rot_3;
    uint16_t kind2_seed_rot_4;
    uint16_t kind2_seed_rot_5;
    uint16_t kind2_seed_sum_1;
    uint16_t kind3_seed_rot_1;
    uint16_t kind3_seed_rot_2;
    uint16_t kind3_seed_rot_3;
    uint16_t kind3_seed_rot_4;
    uint16_t kind3_seed_rot_5;
    uint16_t kind3_seed_sum_1;
    uint16_t kind4_seed_rot_1;
    uint16_t kind4_seed_rot_2;
    uint16_t kind4_seed_rot_3;
    uint16_t kind4_seed_rot_4;
    uint16_t kind4_seed_rot_5;
    uint16_t kind4_seed_sum_1;
    uint16_t kind6_frame_byte;
    uint16_t kind7_frame_byte;
    uint16_t slot_in_use_byte;
    uint16_t kind2_seed_next_1;
    uint16_t kind2_seed_next_2;
    uint16_t kind2_seed_next_3;
    uint16_t kind2_seed_next_4;
    uint16_t kind3_seed_next_1;
    uint16_t kind3_seed_next_2;
    uint16_t kind3_seed_next_3;
    uint16_t kind3_seed_next_4;
    uint16_t kind4_seed_next_1;
    uint16_t kind4_seed_next_2;
    uint16_t kind4_seed_next_3;
    uint16_t kind4_seed_next_4;
    uint16_t kind6_life_offset;
    uint16_t kind7_life_offset;
    uint16_t kind6_speed_x_half;
    uint16_t kind6_speed_y_half;
    uint16_t kind6_count_less_one;
    uint16_t kind7_count_less_one;
    uint16_t particles_left_after;

    particles_left = count;
    fx_romb(0x0014);
    slot_ptr = fx_work.particles;
    random_seed = fx_work.effects_seed;
    count_2 = 0x0014;
    for (;;) {
        slot_in_use_byte = slot_ptr->life;
        if ((uint16_t)(slot_in_use_byte & 0xFF) != 0) {
            slot_ptr++;
            count_2 = (uint16_t)(count_2 - 1);
            if (count_2 != 0) {
                continue;
            } else {
                break;
            }
        } else {
            slot_ptr->x = 0;
            slot_ptr->y = 0;
            slot_ptr->z = 0;
            slot_ptr->key = place;
            slot_ptr->life = (uint8_t)place_x;
            if ((uint16_t)((uint16_t)(0 - kind) + 1) != 0) {
                kind_at_most_2 = (2 >= kind);
                if ((uint16_t)((uint16_t)(0 - kind) + 2) != 0) {
                    kind_at_most_3 = (3 >= kind);
                    if ((uint16_t)((uint16_t)(0 - kind) + 3) != 0) {
                        kind_at_most_4 = (4 >= kind);
                        if ((uint16_t)((uint16_t)(0 - kind) + 4) != 0) {
                            if ((uint16_t)((uint16_t)(0 - kind) + 5) != 0) {
                                if ((uint16_t)((uint16_t)(0 - kind) + 6) != 0) {
                                    if ((uint16_t)((uint16_t)(0 - kind) + 7) != 0) {
                                    } else {
                                        slot_ptr->life = (uint8_t)(uint16_t)((uint16_t)(place_x + (particles_left & 0x000F)) - 7);
                                        slot_ptr->flags = (uint8_t)0x0010;
                                        kind7_count_less_one = (uint16_t)(particles_left - 1);
                                        all_prev = (uint16_t)(int16_t)fx_spray_x(kind7_count_less_one);
                                        slot_ptr->dx = (uint8_t)all_prev;
                                        slot_ptr->x = all_prev;
                                        all_next = (uint16_t)(int16_t)fx_spray_y(kind7_count_less_one);
                                        slot_ptr->dy = (uint8_t)all_next;
                                        slot_ptr->y = all_next;
                                        kind7_seed_rot = (uint16_t)((uint16_t)(random_seed << 8 | random_seed >> 8) >> 1 | 0 << 15);
                                        random_seed = (uint16_t)((uint16_t)(kind7_seed_rot + random_seed) + random_seed + ((uint32_t)kind7_seed_rot + random_seed > 0xFFFF));
                                        kind7_life_offset = (uint16_t)((0x003F & random_seed) - 0x001F);
                                        slot_ptr->dz = (uint8_t)kind7_life_offset;
                                        slot_ptr->z = kind7_life_offset;
                                        kind7_frame_byte = 4;
                                        if ((1 & count_2) == 0) {
                                        } else {
                                            kind7_frame_byte = 0x000E;
                                        }
                                        slot_ptr->frame = (uint8_t)kind7_frame_byte;
                                    }
                                } else {
                                    slot_ptr->life = (uint8_t)(uint16_t)((uint16_t)(place_x + (particles_left & 0x000F)) - 7);
                                    slot_ptr->flags = (uint8_t)0x0010;
                                    kind6_count_less_one = (uint16_t)(particles_left - 1);
                                    kind6_speed_x = (uint16_t)(int16_t)fx_spray_x(kind6_count_less_one);
                                    kind6_speed_x_half = fx_div2(kind6_speed_x);
                                    slot_ptr->dx = (uint8_t)kind6_speed_x_half;
                                    slot_ptr->x = kind6_speed_x_half;
                                    kind6_speed_y = (uint16_t)(int16_t)fx_spray_y(kind6_count_less_one);
                                    kind6_speed_y_half = fx_div2(kind6_speed_y);
                                    slot_ptr->dy = (uint8_t)kind6_speed_y_half;
                                    slot_ptr->y = kind6_speed_y_half;
                                    kind6_seed_rot = (uint16_t)((uint16_t)(random_seed << 8 | random_seed >> 8) >> 1 | 0 << 15);
                                    random_seed = (uint16_t)((uint16_t)(kind6_seed_rot + random_seed) + random_seed + ((uint32_t)kind6_seed_rot + random_seed > 0xFFFF));
                                    kind6_life_offset = (uint16_t)((0x001F & random_seed) - 0x000F);
                                    slot_ptr->dz = (uint8_t)kind6_life_offset;
                                    slot_ptr->z = kind6_life_offset;
                                    kind6_frame_byte = 4;
                                    if ((1 & count_2) == 0) {
                                    } else {
                                        kind6_frame_byte = 0x000E;
                                    }
                                    slot_ptr->frame = (uint8_t)kind6_frame_byte;
                                }
                            }
                        } else {
                            kind4_seed_rot_1 = (uint16_t)((uint16_t)(random_seed << 8 | random_seed >> 8) >> 1 | kind_at_most_4 << 15);
                            kind4_seed_sum_1 = (uint16_t)(kind4_seed_rot_1 + random_seed);
                            kind4_seed_next_1 = (uint16_t)(kind4_seed_sum_1 + random_seed + ((uint32_t)kind4_seed_rot_1 + random_seed > 0xFFFF));
                            slot_ptr->life = (uint8_t)(uint16_t)(place_x - (kind4_seed_sum_1 & 7));
                            slot_ptr->flags = (uint8_t)4;
                            kind4_seed_rot_2 = (uint16_t)((uint16_t)(kind4_seed_next_1 << 8 | kind4_seed_next_1 >> 8) >> 1 | 0 << 15);
                            kind4_seed_next_2 = (uint16_t)((uint16_t)(kind4_seed_rot_2 + kind4_seed_next_1) + kind4_seed_next_1 + ((uint32_t)kind4_seed_rot_2 + kind4_seed_next_1 > 0xFFFF));
                            slot_ptr->dx = (uint8_t)(uint16_t)((0x000F & kind4_seed_next_2) - 7);
                            kind4_seed_rot_3 = (uint16_t)((uint16_t)(kind4_seed_next_2 << 8 | kind4_seed_next_2 >> 8) >> 1 | 0 << 15);
                            kind4_seed_next_3 = (uint16_t)((uint16_t)(kind4_seed_rot_3 + kind4_seed_next_2) + kind4_seed_next_2 + ((uint32_t)kind4_seed_rot_3 + kind4_seed_next_2 > 0xFFFF));
                            slot_ptr->dy = (uint8_t)(uint16_t)((7 & kind4_seed_next_3) - 3);
                            kind4_seed_rot_4 = (uint16_t)((uint16_t)(kind4_seed_next_3 << 8 | kind4_seed_next_3 >> 8) >> 1 | 0 << 15);
                            kind4_seed_next_4 = (uint16_t)((uint16_t)(kind4_seed_rot_4 + kind4_seed_next_3) + kind4_seed_next_3 + ((uint32_t)kind4_seed_rot_4 + kind4_seed_next_3 > 0xFFFF));
                            slot_ptr->dz = (uint8_t)(uint16_t)((uint16_t)~(0x001F & kind4_seed_next_4) + 1);
                            kind4_seed_rot_5 = (uint16_t)((uint16_t)(kind4_seed_next_4 << 8 | kind4_seed_next_4 >> 8) >> 1 | 0 << 15);
                            random_seed = (uint16_t)((uint16_t)(kind4_seed_rot_5 + kind4_seed_next_4) + kind4_seed_next_4 + ((uint32_t)kind4_seed_rot_5 + kind4_seed_next_4 > 0xFFFF));
                            slot_ptr->frame = (uint8_t)(uint16_t)((3 & random_seed) + 0x0068);
                        }
                    } else {
                        kind3_seed_rot_1 = (uint16_t)((uint16_t)(random_seed << 8 | random_seed >> 8) >> 1 | kind_at_most_3 << 15);
                        kind3_seed_sum_1 = (uint16_t)(kind3_seed_rot_1 + random_seed);
                        kind3_seed_next_1 = (uint16_t)(kind3_seed_sum_1 + random_seed + ((uint32_t)kind3_seed_rot_1 + random_seed > 0xFFFF));
                        slot_ptr->life = (uint8_t)(uint16_t)(place_x - (kind3_seed_sum_1 & 7));
                        slot_ptr->flags = (uint8_t)0;
                        kind3_seed_rot_2 = (uint16_t)((uint16_t)(kind3_seed_next_1 << 8 | kind3_seed_next_1 >> 8) >> 1 | 0 << 15);
                        kind3_seed_next_2 = (uint16_t)((uint16_t)(kind3_seed_rot_2 + kind3_seed_next_1) + kind3_seed_next_1 + ((uint32_t)kind3_seed_rot_2 + kind3_seed_next_1 > 0xFFFF));
                        slot_ptr->dx = (uint8_t)(uint16_t)((0x000F & kind3_seed_next_2) - 7);
                        kind3_seed_rot_3 = (uint16_t)((uint16_t)(kind3_seed_next_2 << 8 | kind3_seed_next_2 >> 8) >> 1 | 0 << 15);
                        kind3_seed_next_3 = (uint16_t)((uint16_t)(kind3_seed_rot_3 + kind3_seed_next_2) + kind3_seed_next_2 + ((uint32_t)kind3_seed_rot_3 + kind3_seed_next_2 > 0xFFFF));
                        slot_ptr->dy = (uint8_t)(uint16_t)((0x000F & kind3_seed_next_3) - 7);
                        kind3_seed_rot_4 = (uint16_t)((uint16_t)(kind3_seed_next_3 << 8 | kind3_seed_next_3 >> 8) >> 1 | 0 << 15);
                        kind3_seed_next_4 = (uint16_t)((uint16_t)(kind3_seed_rot_4 + kind3_seed_next_3) + kind3_seed_next_3 + ((uint32_t)kind3_seed_rot_4 + kind3_seed_next_3 > 0xFFFF));
                        slot_ptr->dz = (uint8_t)(uint16_t)((uint16_t)~(0x007F & kind3_seed_next_4) + 1);
                        kind3_seed_rot_5 = (uint16_t)((uint16_t)(kind3_seed_next_4 << 8 | kind3_seed_next_4 >> 8) >> 1 | 0 << 15);
                        random_seed = (uint16_t)((uint16_t)(kind3_seed_rot_5 + kind3_seed_next_4) + kind3_seed_next_4 + ((uint32_t)kind3_seed_rot_5 + kind3_seed_next_4 > 0xFFFF));
                        slot_ptr->frame = (uint8_t)(uint16_t)((3 & random_seed) + 0x0083);
                    }
                } else {
                    kind2_seed_rot_1 = (uint16_t)((uint16_t)(random_seed << 8 | random_seed >> 8) >> 1 | kind_at_most_2 << 15);
                    kind2_seed_sum_1 = (uint16_t)(kind2_seed_rot_1 + random_seed);
                    kind2_seed_next_1 = (uint16_t)(kind2_seed_sum_1 + random_seed + ((uint32_t)kind2_seed_rot_1 + random_seed > 0xFFFF));
                    slot_ptr->life = (uint8_t)(uint16_t)(place_x - (kind2_seed_sum_1 & 7));
                    slot_ptr->flags = (uint8_t)2;
                    kind2_seed_rot_2 = (uint16_t)((uint16_t)(kind2_seed_next_1 << 8 | kind2_seed_next_1 >> 8) >> 1 | 0 << 15);
                    kind2_seed_next_2 = (uint16_t)((uint16_t)(kind2_seed_rot_2 + kind2_seed_next_1) + kind2_seed_next_1 + ((uint32_t)kind2_seed_rot_2 + kind2_seed_next_1 > 0xFFFF));
                    slot_ptr->dx = (uint8_t)(uint16_t)((0x000F & kind2_seed_next_2) - 7);
                    kind2_seed_rot_3 = (uint16_t)((uint16_t)(kind2_seed_next_2 << 8 | kind2_seed_next_2 >> 8) >> 1 | 0 << 15);
                    kind2_seed_next_3 = (uint16_t)((uint16_t)(kind2_seed_rot_3 + kind2_seed_next_2) + kind2_seed_next_2 + ((uint32_t)kind2_seed_rot_3 + kind2_seed_next_2 > 0xFFFF));
                    slot_ptr->dy = (uint8_t)(uint16_t)((7 & kind2_seed_next_3) - 3);
                    kind2_seed_rot_4 = (uint16_t)((uint16_t)(kind2_seed_next_3 << 8 | kind2_seed_next_3 >> 8) >> 1 | 0 << 15);
                    kind2_seed_next_4 = (uint16_t)((uint16_t)(kind2_seed_rot_4 + kind2_seed_next_3) + kind2_seed_next_3 + ((uint32_t)kind2_seed_rot_4 + kind2_seed_next_3 > 0xFFFF));
                    slot_ptr->dz = (uint8_t)(uint16_t)((uint16_t)~(0x001F & kind2_seed_next_4) + 1);
                    kind2_seed_rot_5 = (uint16_t)((uint16_t)(kind2_seed_next_4 << 8 | kind2_seed_next_4 >> 8) >> 1 | 0 << 15);
                    random_seed = (uint16_t)((uint16_t)(kind2_seed_rot_5 + kind2_seed_next_4) + kind2_seed_next_4 + ((uint32_t)kind2_seed_rot_5 + kind2_seed_next_4 > 0xFFFF));
                    slot_ptr->frame = (uint8_t)(uint16_t)((3 & random_seed) + 0x0068);
                }
            }
            particles_left_after = (uint16_t)(particles_left - 1);
            particles_left = particles_left_after;
            if (particles_left_after == 0) {
                break;
            } else {
                slot_ptr++;
                count_2 = (uint16_t)(count_2 - 1);
                if (count_2 != 0) {
                    continue;
                } else {
                    break;
                }
            }
        }
    }
    fx_work.effects_seed = random_seed;
    return;
}


/*
 * @routine 01:BC35 FxWeatherReset
 * Sets the weather afresh: the weather now drawn, the 80 drops each waiting (its life 0, -1, ... -63, then 0
 * again) with nothing else, the turn and drift cleared and the haze effects freed. FxWeatherDraw branches here
 * (01:BC83) when its weather is not the one drawn.
 */
void FxWeatherReset(uint16_t weather)
{
    FxDrop *drop;
    int phase = 0;

    fx_work.weather = weather;
    for (drop = fx_work.drops; drop < fx_work.drops + FX_DROPS; drop++) {
        memset(drop, 0, sizeof *drop);
        drop->life = (int8_t)-phase;
        phase = (phase + 1) & 0x3F;
    }
    fx_work.weather_turn = 0;
    fx_work.weather_drift = 0;
    memset(fx_work.hazes, 0, sizeof fx_work.hazes);
}

/* a drop sent back to the far side of the box it left: its trail cleared */
static void drop_wrap(FxDrop *drop, uint16_t *place, uint16_t to)
{
    *place = to;
    drop->trail[0] = drop->trail[1] = 0;
}

/* a place moved and kept to [-edge, edge): 1 when it stayed in, else it goes to the other side (edge - 1 from
   below, -edge from above) */
static int drop_move(FxDrop *drop, uint16_t *place, uint16_t step, uint16_t edge)
{
    int16_t moved = (int16_t)(*place + step);

    if (moved >= (int16_t)edge) {
        drop_wrap(drop, place, (uint16_t)-edge);
        return 0;
    }
    if (moved < -(int16_t)edge) {
        drop_wrap(drop, place, (uint16_t)(edge - 1));
        return 0;
    }
    *place = (uint16_t)moved;
    return 1;
}

/* a raindrop's streak from (x, y) to its last place, by the chip's line steps; the carry the steps leave */
static int rain_streak(uint16_t x, uint16_t y, uint16_t to_x, uint16_t to_y)
{
    uint16_t x_step = 1, y_step = 1, dx = (uint16_t)(to_x - x), dy = (uint16_t)(to_y - y), diff, count, error;
    int carry;

    if (dx & 0x8000) {
        x_step = 0xFFFF;
        dx = (uint16_t)-dx;
    }
    if (dy & 0x8000) {
        y_step = 0xFFFF;
        dy = (uint16_t)-dy;
    }
    diff = (uint16_t)(dx - dy);
    if (diff & 0x8000) {                /* steeper than across: a step down each pixel */
        uint16_t half = (uint16_t)((uint16_t)-diff >> 1);

        count = (uint16_t)(dy + 1);
        carry = half >= dx;
        error = (uint16_t)(half - dx);
        do {
            fx_plot((uint8_t)x, (uint8_t)y);
            if (!carry) {
                error = (uint16_t)(error + dy);
                x = (uint16_t)(x + x_step);
            }
            y = (uint16_t)(y + y_step);
            carry = error >= dx;
            error = (uint16_t)(error - dx);
        } while (--count != 0);
    } else {
        uint16_t half = (uint16_t)(diff >> 1);

        count = (uint16_t)(dx + 1);
        carry = half >= dy;
        error = (uint16_t)(half - dy);
        do {
            fx_plot((uint8_t)x, (uint8_t)y);
            if (!carry) {
                error = (uint16_t)(error + dx);
                y = (uint16_t)(y + y_step);
            }
            x = (uint16_t)(x + x_step);
            carry = error >= dy;
            error = (uint16_t)(error - dy);
        } while (--count != 0);
    }
    return carry;
}

/* a view-space length scaled to the screen: the product's bits 15-30 (FMULT) */
static uint16_t drop_screen(uint16_t v, uint16_t scale)
{
    return (uint16_t)((uint32_t)((int32_t)(int16_t)v * (int16_t)scale) >> 15);
}

/*
 * @routine 01:BC7D FxWeatherDraw
 * Draws the weather, 1 rain or 2 snow, with its drops; when the weather is not the one drawn the drops are set afresh
 * instead (FxWeatherReset). The drift sways toward a random target now and then; each drop is moved by the drift
 * and the view's turn across, its fall down and the view car's speed toward the view, sent round when it leaves its
 * box, and drawn: rain as a streak from its last place, snow as a flake (two by two when near). A drop's life counts
 * down; at 0 it starts again at a random place across, and one below 0 waits. The random numbers' carry runs on from
 * drop to drop as the chip's did.
 */
void FxWeatherDraw(uint16_t weather, uint16_t drops)
{
    uint16_t seed, sum, target, drift, turn, speed, approach, fall_mask, drift_mask, drift_bias, fall;
    FxDrop *drop;
    int carry;

    if (weather != fx_work.weather) {
        FxWeatherReset(weather);
        return;
    }
    if (weather != 1 && weather != 2)
        return;
    fx_weather_begin(weather);          /* the drops drawn at the window's pixels and across the view (fx_weather.c) */
    seed = fx_work.effects_seed;
    if (drops != 0) {
        fx_romb(0x0014);
        fx_pen_options(1);
        fall_mask = 0x001F;
        if (weather == 1) {
            drift_mask = 0x003F;
            drift_bias = 0x001F;
            fall = 0x0028;
            fx_work.weather_colour = 0x002A;
            fx_work.me_velocity = 0x001E;
        } else {
            drift_mask = 0x000F;
            drift_bias = 7;
            fall = 5;
            fx_work.weather_colour = 0x0020;
            fx_work.me_velocity = 0x0064;
        }
        target = fx_work.weather_drift;
        carry = 1;
        sum = fx_effects_random(&seed, &carry);
        if ((sum & fall_mask) == 0)
            target = (uint16_t)(((sum >> 8) & drift_mask) - drift_bias);
        drift = fx_work.weather_drift;
        fx_work.weather_drift = (uint16_t)(fx_div2(fx_div2(fx_div2((uint16_t)(target - drift)))) + drift);
        turn = fx_work.view_angles[1];
        fx_work.turned_point[0] = (uint16_t)(fx_work.weather_drift
                                             - fx_div2(fx_div2(fx_div2(fx_div2(fx_div2((uint16_t)(turn - fx_work.weather_turn)))))));
        fx_work.weather_turn = turn;
        fx_work.turned_point[1] = fall;
        speed = fx_rec(fx_work.view_record)->speed;
        if (!(speed & 0x8000)) {
            approach = fx_div2(fx_div2((uint16_t)-speed));
            carry = approach & 1;
            fx_work.turned_point[2] = fx_div2(approach);
            for (drop = fx_work.drops; drops != 0; drop++, drops--) {
                uint16_t x, y, z, scale, sx, sy;

                if (drop->life == 0) {          /* starts again: its life, colour, a random place across, at the top */
                    drop->life = (int8_t)fx_work.me_velocity;
                    fx_effects_random(&seed, &carry);
                    drop->colour = (uint8_t)fx_work.weather_colour;
                    z = fx_work.weather_colour & 0x01FF;
                    drop->x = (uint16_t)((fx_effects_random(&seed, &carry) & 0x03FF) - 0x01FF);
                    drop->y = (uint16_t)-(fx_div2(z) + fx_work.view_centre_y);
                    drop->z = z;
                    drop->trail[0] = drop->trail[1] = 0;
                    carry = 1;
                    continue;
                }
                if (drop->life < 0) {           /* waiting */
                    drop->life++;
                    carry = 0;
                    continue;
                }
                drop->life--;
                fx_pen_colour(drop->colour);
                x = drop->x;
                y = drop->y;
                z = drop->z;
                carry = 1;
                if (!drop_move(drop, &drop->x, fx_work.turned_point[0], 0x01FF)
                    || !drop_move(drop, &drop->y, fx_work.turned_point[1], 0x00FF))
                    continue;
                if ((int16_t)(z + fx_work.turned_point[2]) < 0) {
                    drop_wrap(drop, &drop->z, 0x01FF);
                    continue;
                }
                if ((int16_t)(z + fx_work.turned_point[2]) >= 0x01FF) {
                    drop_wrap(drop, &drop->z, 0);
                    continue;
                }
                drop->z = (uint16_t)(z + fx_work.turned_point[2]);
                scale = fx_depth_scale((uint16_t)(drop->z + 0x012C));
                /* the drop drawn from where its move began to where it ended */
                fx_weather_drop((int16_t)x, (int16_t)y, z, (int16_t)drop->x, (int16_t)drop->y, drop->z);
                sx = (uint16_t)(fx_work.view_centre_x + drop_screen(drop->x, scale));
                sy = (uint16_t)(fx_work.view_centre_y + drop_screen(drop->y, scale) - 0x0014);
                if (!((int16_t)(fx_work.view_left - sx) < 0 && (int16_t)(fx_work.view_right - sx - 2) >= 0
                      && (int16_t)(fx_work.view_top - sy) < 0)) {
                    drop->trail[0] = drop->trail[1] = 0;
                    continue;
                }
                if ((int16_t)(fx_work.view_bottom - sy - 4) < 0) {   /* below the view: it ends next frame */
                    drop->life = 1;
                    carry = 0;
                    continue;
                }
                if (weather == 1) {
                    uint8_t last_x = drop->trail[0], last_y = drop->trail[1];

                    drop->trail[0] = (uint8_t)sx;
                    drop->trail[1] = (uint8_t)sy;
                    if (last_x != 0 || last_y != 0)
                        carry = rain_streak(sx, sy, last_x, last_y);
                } else {
                    carry = 0x0100 >= drop->z;
                    fx_plot((uint8_t)sx, (uint8_t)sy);
                    if (carry) {                /* near: two by two */
                        fx_plot((uint8_t)(sx + 1), (uint8_t)sy);
                        fx_plot((uint8_t)sx, (uint8_t)(sy + 1));
                        fx_plot((uint8_t)(sx + 1), (uint8_t)(sy + 1));
                    }
                }
            }
        }
    }
    fx_weather_end();
    fx_work.effects_seed = seed;
}


