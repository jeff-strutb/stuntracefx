/*
 * convert_fx.c: the Super FX's models, scripts and fixed data, parsed from the player's ROM into the files the game
 * uses as they are (native/stuntracefx/src/data/formats/fx.h).
 *
 * A model's record names a list of commands and a list of faces in one of the geometry banks; the lists become command
 * records, shared where lists share places. A command is a byte (0, 4 ... $64) and its operands:
 *   $00  the faces queued so far drawn, then return
 *   $04 $08 $34 $38 $4C  points                         $0C  the points projected
 *   $10  sub-lists back to front by depth               $14  faces        $30  facing tests
 *   $18 $24 $2C $40 $48 $64  return
 *   $1C  one of n lists by the model frame              $20  jump by the word that follows
 *   $28  a list run if a flag is set, else passed by its length; set, the place it names is queued
 *   $3C $58  a list and its queued sub-lists, then the faces drawn, then return
 *   $44  a place queued, then return                    $5C  two lists, in an order a flag picks
 *   $50  a sprite      $54  a sprite if a flag is set   $60  the place after it queued, and a jump
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "convert.h"
#include "../../../../native/stuntracefx/src/data/formats/fx.h"

#define COUNT(a) ((int)(sizeof a / sizeof a[0]))

enum { BANK_BYTES = 0x8000, FACE_LIMIT = 1024 };

/* where each piece is in the ROM */
enum {
    MODEL_RECORDS_AT = 0x000000, MATERIALS_AT = 0x018000,
    CARS_AT = 0x048134, CARS_END = 0x048B3C
};

static int fail(SrfxConvert *c, const char *what)
{
    snprintf(c->err, c->errlen, "converting the Super FX data: %s", what);
    return 0;
}

static uint16_t word_at(const uint8_t *p) { return (uint16_t)(p[0] | p[1] << 8); }

static void header(SrfxFileHeader *h, const char *magic, uint32_t count, size_t size)
{
    memcpy(h->magic, magic, 4);
    h->version = SRFX_FX_VERSION;
    h->count = count;
    h->size = (uint32_t)size;
}

/* a growing array */
typedef struct { void *at; size_t n, room, size; int failed; } List;

/* `n` more of the list, zeroed, their first one's index */
static size_t grow(List *l, size_t n)
{
    size_t first = l->n;

    if (l->n + n > l->room) {
        size_t room = l->room ? l->room : 256;
        void *p;

        while (room < l->n + n)
            room *= 2;
        p = realloc(l->at, room * l->size);
        if (!p) {
            l->failed = 1;
            return 0;
        }
        l->at = p;
        l->room = room;
    }
    if (n)
        memset((char *)l->at + l->n * l->size, 0, n * l->size);
    l->n += n;
    return first;
}

/* ---- the models ---- */

typedef struct {
    uint8_t bank;
    uint32_t rom;                               /* the bank's place in the ROM */
    uint32_t node[BANK_BYTES];                  /* the command decoded at each place, 0 none yet */
    const uint8_t *bytes;
} Geometry;

typedef struct { Geometry *g; uint32_t cmd; uint16_t place; } Waiting;

typedef struct {
    List cmds, targets, faces, points, bytes, waiting;
} Models;

static uint8_t get(const Geometry *g, unsigned at) { return g->bytes[at & (BANK_BYTES - 1)]; }
static uint16_t get16(const Geometry *g, unsigned at) { return (uint16_t)(get(g, at) | get(g, at + 1) << 8); }

static uint32_t cmd_at(Models *m, Geometry *g, unsigned place)
{
    unsigned i = place & (BANK_BYTES - 1);
    Waiting *w;
    size_t at;

    if (g->node[i])
        return g->node[i];
    g->node[i] = (uint32_t)grow(&m->cmds, 1);
    at = grow(&m->waiting, 1);
    if (m->cmds.failed || m->waiting.failed)
        return 0;
    w = (Waiting *)m->waiting.at + at;
    w->g = g;
    w->cmd = g->node[i];
    w->place = (uint16_t)place;
    return g->node[i];
}

/* the place a word at `at` jumps to: counted from the word's second byte */
static unsigned jump(const Geometry *g, unsigned at) { return (uint16_t)(at + 1 + get16(g, at)); }

/* `n` bytes of the bank from `at` put in the file, their start; 0 when they run past the bank's end */
static int run(Models *m, const Geometry *g, unsigned at, unsigned n, uint32_t *first)
{
    at &= BANK_BYTES - 1;
    if (at + n > BANK_BYTES)
        return 0;
    *first = (uint32_t)grow(&m->bytes, n);
    if (m->bytes.failed)
        return 0;
    if (n)
        memcpy((uint8_t *)m->bytes.at + *first, g->bytes + at, n);
    return 1;
}

/* the face record at `at`; 0 when it runs past the bank */
static int face_read(Models *m, const Geometry *g, unsigned at, FxFace *f)
{
    unsigned count = get(g, at);

    memset(f, 0, sizeof *f);
    f->count = (uint8_t)count;
    f->flags = get(g, at + 1);
    f->mark = get(g, at + 2);
    f->material = get(g, at + 3);
    for (int c = 0; c < 3; c++)
        f->normal[c] = (int8_t)get(g, at + 4 + c);
    return run(m, g, at + 7, count < 3 ? 3 : count, &f->point);
}

static void face_add(Models *m, const FxFace *f)
{
    size_t i = grow(&m->faces, 1);

    if (!m->faces.failed)
        ((FxFace *)m->faces.at)[i] = *f;
}

static void sprite_read(const Geometry *g, unsigned at, FxModelCmd *cmd)
{
    cmd->sprite_point = get(g, at);
    cmd->sprite_material = get(g, at + 1);
    for (int c = 0; c < 3; c++)
        cmd->sprite_normal[c] = (int8_t)get(g, at + 2 + c);
}

static void decode(Models *m, Geometry *g, unsigned at, FxModelCmd *cmd)
{
    unsigned p = at + 1, n, i, k;

    cmd->code = get(g, at);
    switch (cmd->code) {
    case 0x00:
        cmd->op = FXM_DRAW;
        return;
    case 0x18: case 0x24: case 0x2C: case 0x40: case 0x48: case 0x64:
        cmd->op = FXM_RETURN;
        return;
    case 0x04: case 0x08: case 0x34: case 0x38: case 0x4C: {
        unsigned size;

        cmd->op = FXM_POINTS;
        cmd->bytes = cmd->code == 0x04 || cmd->code == 0x38;
        cmd->mirrored = cmd->code == 0x34 || cmd->code == 0x38;
        size = cmd->bytes ? 3 : 6;
        n = get(g, p);
        cmd->first = (uint32_t)grow(&m->points, n);
        if (m->points.failed)
            return;
        for (i = 0; i < n; i++) {
            FxModelPoint *point = (FxModelPoint *)m->points.at + cmd->first + i;
            unsigned v = p + 1 + size * i;

            if (cmd->bytes)
                *point = (FxModelPoint){(int8_t)get(g, v), (int8_t)get(g, v + 1), (int8_t)get(g, v + 2)};
            else
                *point = (FxModelPoint){(int16_t)get16(g, v), (int16_t)get16(g, v + 2), (int16_t)get16(g, v + 4)};
        }
        cmd->count = (uint16_t)n;
        cmd->next = cmd_at(m, g, p + 1 + size * n);
        return;
    }
    case 0x0C:
        cmd->op = FXM_PROJECT;
        return;
    case 0x10: {
        int fits;

        cmd->op = FXM_SORT;
        n = get(g, p);
        fits = run(m, g, p + 1, n, &cmd->first);
        cmd->count = (uint16_t)(fits && n <= 11 ? n : 0);
        k = (unsigned)grow(&m->targets, cmd->count);
        cmd->sub = k;
        for (i = 0; i < cmd->count && !m->targets.failed; i++) {
            uint32_t to = cmd_at(m, g, get16(g, p + 1 + n + 2 * i));

            ((uint32_t *)m->targets.at)[k + i] = to;
        }
        return;
    }
    case 0x14: {
        FxFace f;

        cmd->op = FXM_FACES;
        cmd->first = (uint32_t)m->faces.n;
        for (at = p, n = 0; n < FACE_LIMIT && !(get(g, at) & 0x80); n++) {
            if (!face_read(m, g, at, &f))
                break;
            face_add(m, &f);
            at += 7u + f.count;
        }
        cmd->count = (uint16_t)n;
        cmd->next = get(g, at) == 0xFF ? 0 : cmd_at(m, g, at + 1);
        return;
    }
    case 0x1C:
        cmd->op = FXM_BY_FRAME;
        n = get(g, p);
        cmd->sub = (uint32_t)grow(&m->targets, n);
        for (i = 0; i < n && !m->targets.failed; i++) {
            uint32_t to = cmd_at(m, g, jump(g, p + 1 + 2 * i));

            ((uint32_t *)m->targets.at)[cmd->sub + i] = to;
        }
        cmd->count = (uint16_t)n;
        return;
    case 0x20:
        cmd->op = FXM_JUMP;
        cmd->next = cmd_at(m, g, jump(g, p));
        return;
    case 0x28:                  /* the flag, the queued place's offset (a word), a length, then the body (a list).
                                   Set: the body, the place queued, then on `length` past the length byte (0: return).
                                   Clear: the list `length` past the length byte first (0: none), then on at the body. */
        cmd->op = FXM_IF;
        cmd->flag = get(g, p);
        cmd->sub = cmd_at(m, g, p + 4);
        cmd->queued = cmd_at(m, g, (uint16_t)(p + 2 + get16(g, p + 1)));
        n = get(g, p + 3);
        cmd->next_set = n ? cmd_at(m, g, p + 3 + n) : 0;
        cmd->other = cmd->next_set;
        cmd->next = cmd->sub;
        return;
    case 0x30:
        cmd->op = FXM_FACING;
        n = get(g, p);
        cmd->count = (uint16_t)(run(m, g, p + 1, 3 * n, &cmd->first) ? n : 0);
        cmd->next = cmd_at(m, g, p + 1 + 3 * n);
        return;
    case 0x3C: case 0x58:
        cmd->op = FXM_LIST_DRAW;
        cmd->sub = cmd_at(m, g, p);
        return;
    case 0x44:
        cmd->op = FXM_QUEUE_RETURN;
        cmd->queued = cmd_at(m, g, jump(g, p));
        return;
    case 0x50:
        cmd->op = FXM_SPRITE;
        sprite_read(g, p, cmd);
        cmd->next = cmd_at(m, g, p + 3);
        return;
    case 0x54:
        cmd->op = FXM_SPRITE_IF;
        cmd->flag = get(g, p);
        sprite_read(g, p + 1, cmd);
        cmd->next = cmd_at(m, g, p + 4);
        return;
    case 0x5C:                  /* the flag, then two lists by their offsets */
        cmd->op = FXM_ORDER;
        cmd->flag = get(g, p);
        cmd->sub = cmd_at(m, g, (uint16_t)(p + 2 + get16(g, p + 1)));
        cmd->other = cmd_at(m, g, (uint16_t)(p + 4 + get16(g, p + 3)));
        cmd->next = cmd_at(m, g, p + 5);
        return;
    case 0x60:
        cmd->op = FXM_QUEUE_JUMP;
        cmd->queued = cmd_at(m, g, p + 2);
        cmd->next = cmd_at(m, g, jump(g, p));
        return;
    default:
        cmd->op = FXM_BAD;
        return;
    }
}

/* A collision model's faces, from its faces list: the facing command's triangles passed, then a tag byte. $3C opens a
   part of entries to pass over ($40 one byte, $28 five, $44 three) that ends at another tag byte, 0 for a shape with no
   faces; any other tag is passed. Then the faces, until a negative count; the tag byte after that ends the shape when
   0, else more faces follow. */
static void shape_read(Models *m, const Geometry *g, unsigned list, FxModel *model)
{
    unsigned at = list + 2 + 3u * get(g, list + 1), n = 0, walk;
    uint8_t tag = get(g, at);
    FxFace face;
    int more = 1;

    at++;
    if (tag == 0x3C) {
        for (walk = 0; walk < FACE_LIMIT; walk++) {
            tag = get(g, at);
            if (tag == 0x40)
                at += 1;
            else if (tag == 0x28)
                at += 5;
            else if (tag == 0x44)
                at += 3;
            else
                break;
        }
        at++;
        more = tag != 0;
    }
    model->shape_first = (uint32_t)m->faces.n;
    for (walk = 0; more && walk < FACE_LIMIT && n < FACE_LIMIT; walk++) {
        if (get(g, at) & 0x80) {
            tag = get(g, at + 1);
            at += 2;
            more = tag != 0;
            continue;
        }
        if (!face_read(m, g, at, &face))
            break;
        face_add(m, &face);
        at += 7u + face.count;
        n++;
    }
    model->shape_count = (uint16_t)n;
}

/* a model word's number; the first for a word that names none */
static uint16_t model_number(uint16_t id)
{
    unsigned from = (unsigned)id - FX_MODEL_TABLE;

    if (id < FX_MODEL_TABLE || from % FX_MODEL_BYTES || from / FX_MODEL_BYTES >= FX_MODELS)
        return 0;
    return (uint16_t)(from / FX_MODEL_BYTES);
}

static void record_sorting(const uint8_t *r, FxModel *model)
{
    model->depth_bias = word_at(r + 0x05);
    for (int i = 0; i < 3; i++)
        model->touch[i] = word_at(r + 0x0A + 2 * i);
    model->sprite_size = word_at(r + 0x10);
}

static void model_read(Models *m, Geometry *geometry, int geometries, const uint8_t *r, FxModel *model)
{
    unsigned commands = word_at(r), faces = word_at(r + 3);
    uint8_t bank = r[2];

    record_sorting(r, model);
    model->detail = r[7];
    model->collides = word_at(r + 0x0C);
    model->material_table = word_at(r + 0x12);
    for (int i = 0; i < 3; i++)
        model->lod[i] = model_number(word_at(r + 0x16 + 2 * i));
    for (int i = 0; i < geometries; i++) {
        Geometry *g = &geometry[i];

        if (g->bank != bank)
            continue;
        model->bank = bank;
        if (commands)
            model->commands = cmd_at(m, g, commands);
        if (faces) {
            model->faces = cmd_at(m, g, faces);
            if (model->collides)
                shape_read(m, g, faces, model);
        }
    }
}

static int convert_models(SrfxConvert *c)
{
    static const struct { uint8_t bank; uint32_t rom; } BANKS[] = {
        {0x0A, 0x050000}, {0x0C, 0x060000}, {0x0E, 0x070000}, {0x0F, 0x078000},
        {0x10, 0x080000}, {0x11, 0x088000}, {0x16, 0x0B0000},
    };
    Models m = {
        .cmds = {.size = sizeof(FxModelCmd)}, .targets = {.size = sizeof(uint32_t)}, .faces = {.size = sizeof(FxFace)},
        .points = {.size = sizeof(FxModelPoint)}, .bytes = {.size = 1}, .waiting = {.size = sizeof(Waiting)},
    };
    Geometry *geometry = calloc((size_t)COUNT(BANKS), sizeof *geometry);
    FxModel *models = calloc(FX_MODELS + 1, sizeof *models);
    uint8_t *file = NULL;
    int ok = 0, i;

    if (!geometry || !models)
        goto done;
    for (i = 0; i < COUNT(BANKS); i++) {
        geometry[i].bank = BANKS[i].bank;
        geometry[i].bytes = c->rom + BANKS[i].rom;
    }
    grow(&m.cmds, 1);                           /* command 0: none */
    for (i = 0; i < FX_MODELS; i++)
        model_read(&m, geometry, COUNT(BANKS),
                   c->rom + MODEL_RECORDS_AT + (FX_MODEL_TABLE - 0x8000) + FX_MODEL_BYTES * i, &models[i]);
    record_sorting(c->rom + MODEL_RECORDS_AT, &models[FX_MODEL_NO_RECORD]);
    while (m.waiting.n && !m.cmds.failed && !m.waiting.failed) {    /* decoding a command names more of them */
        Waiting w = ((Waiting *)m.waiting.at)[--m.waiting.n];
        FxModelCmd cmd = {0};                   /* its own copy: decoding may move the array */

        decode(&m, w.g, w.place, &cmd);
        if (!m.cmds.failed)
            ((FxModelCmd *)m.cmds.at)[w.cmd] = cmd;
    }
    if (m.cmds.failed || m.targets.failed || m.faces.failed || m.points.failed || m.bytes.failed || m.waiting.failed)
        goto done;
    {
        const size_t models_n = (FX_MODELS + 1) * sizeof *models;
        const List *lists[] = {&m.cmds, &m.targets, &m.faces, &m.points, &m.bytes};
        size_t size = sizeof(SrfxModelsFile) + models_n, at;
        SrfxModelsFile head;

        for (i = 0; i < COUNT(lists); i++)
            size += lists[i]->n * lists[i]->size;
        file = malloc(size);
        if (!file)
            goto done;
        memset(&head, 0, sizeof head);
        header(&head.header, "FXMD", FX_MODELS, size);
        head.cmds = (uint32_t)m.cmds.n;
        head.targets = (uint32_t)m.targets.n;
        head.faces = (uint32_t)m.faces.n;
        head.points = (uint32_t)m.points.n;
        head.bytes = (uint32_t)m.bytes.n;
        memcpy(file, &head, sizeof head);
        memcpy(file + sizeof head, models, models_n);
        at = sizeof head + models_n;
        for (i = 0; i < COUNT(lists); i++) {
            if (lists[i]->n)
                memcpy(file + at, lists[i]->at, lists[i]->n * lists[i]->size);
            at += lists[i]->n * lists[i]->size;
        }
        ok = srfx_write(c, "fx/models", file, size) ? 1 : -1;
    }
done:
    free(file);
    free(models);
    free(geometry);
    free(m.cmds.at);
    free(m.targets.at);
    free(m.faces.at);
    free(m.points.at);
    free(m.bytes.at);
    free(m.waiting.at);
    return ok > 0 ? 1 : ok < 0 ? 0 : fail(c, "no memory for the models");
}

/* ---- materials ---- */

static int convert_materials(SrfxConvert *c)
{
    SrfxMaterialsFile *f = calloc(1, sizeof *f);
    const uint8_t *from = c->rom + MATERIALS_AT;
    int ok;

    if (!f)
        return fail(c, "no memory for the materials");
    header(&f->header, "FXMT", FX_MATERIAL_PLACES, sizeof *f);
    for (unsigned at = 0; at < FX_MATERIAL_PLACES; at++) {
        f->byte[at] = from[at];
        f->word[at] = (uint16_t)(from[at] | from[(at + 1) % FX_MATERIAL_PLACES] << 8);
    }
    ok = srfx_write(c, "fx/materials", f, sizeof *f);
    free(f);
    return ok;
}

/* ---- the cars' scripts ---- */

/* The cars' scripts are in bank $09 from $8134; the data's words name a car by its script's place there. */
enum {
    CAR_DATA_ORIGIN = 0x8134,
    OBJECT_LISTS_ORIGIN = 0x8090,       /* where the object lists file starts */
    CAR_CAMERA = 0x17,                  /* a script's camera points */
    CAR_PARTS = 0x25,                   /* and its parts */
    CAR_PART_BYTES = 14
};
static const uint16_t CAR_SCRIPT_WORDS[CAR_SCRIPTS] = {
    [CAR_F_TYPE] = 0x81B9,
    [CAR_COUPE] = 0x853D,
    [CAR_4WD] = 0x8411,
    [CAR_2WD] = 0x82E5,
    [CAR_RIVAL_F_TYPE] = 0x876E,
    [CAR_RIVAL_COUPE] = 0x8AA8,
    [CAR_RIVAL_4WD] = 0x8990,
    [CAR_RIVAL_2WD] = 0x8886,
    [CAR_BONUS_TRUCK] = 0x8669,
};

static uint8_t car_byte(const SrfxConvert *c, unsigned at)
{
    unsigned i = at - CAR_DATA_ORIGIN;

    return i < CARS_END - CARS_AT ? c->rom[CARS_AT + i] : 0;
}

static uint16_t car_word(const SrfxConvert *c, unsigned at)
{
    return (uint16_t)(car_byte(c, at) | car_byte(c, at + 1) << 8);
}

/* a car's parameters at `at`: 25 words, two of them where its gears' top speeds and their thrust rows are */
static void car_tuning_read(const SrfxConvert *c, FxCarTuning *t, uint16_t *tops, uint16_t *rows, unsigned at)
{
    uint16_t *const words[] = {
        &t->hit, &t->push, &t->bounce, &t->thrust_boost, &t->thrust, &t->reverse, &t->wheel_drag, &t->turn_grip,
        &t->steer_rate, &t->steer_rate2, &t->steer_max, &t->steer_max2, &t->steer_back, &t->grip_free,
        &t->grip_slide, &t->spin_damp, &t->lift, &t->grip_side, &t->grip_ahead, &t->hit_scale, tops,
        rows, &t->speed_cap, &t->slide_limit, &t->jump,
    };

    for (int i = 0; i < COUNT(words); i++)
        *words[i] = car_word(c, at + 2 * i);
}

/* a car's gears: the top speeds' words to a 0 at `tops`, and a row of 17 bytes each, the first gear's at `rows` and
   the standing row before it */
static void car_gears_read(const SrfxConvert *c, FxCarGears *g, unsigned tops, unsigned rows)
{
    unsigned i, j;

    for (g->count = 0; g->count < FX_CAR_GEARS && car_word(c, tops + 2 * g->count); g->count++)
        g->top_speed[g->count] = car_word(c, tops + 2 * g->count);
    for (i = 0; i <= g->count; i++) {
        unsigned row = rows + (1 + FX_GEAR_STEPS) * i - (1 + FX_GEAR_STEPS);

        g->gear[i].scale = car_byte(c, row);
        for (j = 0; j < FX_GEAR_STEPS; j++)
            g->gear[i].thrust[j] = car_byte(c, row + 1 + j);
    }
}

static int convert_cars(SrfxConvert *c)
{
    SrfxCarsFile f;

    memset(&f, 0, sizeof f);
    header(&f.header, "FXCR", CAR_SCRIPTS, sizeof f);
    for (int car = CAR_NONE + 1; car < CAR_SCRIPTS; car++) {
        FxCarScript *s = &f.car[car];
        unsigned at = CAR_SCRIPT_WORDS[car], entries, i;
        uint16_t tops, rows;

        s->amount = car_word(c, at);
        s->amount_racing = car_word(c, at + 0x02);
        s->frame = car_byte(c, at + 0x04);
        s->push_offset_y = car_word(c, at + 0x07);
        s->push_offset_z = car_word(c, at + 0x09);
        s->flags16 = car_word(c, at + 0x0B);
        s->flags40 = car_word(c, at + 0x0D);
        s->mode = car_word(c, at + 0x0F);
        s->touch_x = car_word(c, at + 0x11);
        s->touch_y = car_word(c, at + 0x13);
        s->touch_z = car_word(c, at + 0x15);
        s->mass = car_word(c, at + 0x21);
        s->script = car_word(c, at + 0x23);
        s->camera_points = (uint16_t)(at + CAR_CAMERA - OBJECT_LISTS_ORIGIN);
        s->part_count = car_byte(c, at + CAR_PARTS);
        if (s->part_count > FX_CAR_PARTS)
            s->part_count = FX_CAR_PARTS;
        s->part_mode = car_word(c, at + CAR_PARTS + 1);
        for (i = 0; i < s->part_count; i++) {
            unsigned p = at + CAR_PARTS + 3 + CAR_PART_BYTES * i;

            s->parts[i] = (FxPartScript){car_word(c, p), car_word(c, p + 2), car_word(c, p + 4), car_word(c, p + 6),
                                         car_word(c, p + 8), car_word(c, p + 10), car_word(c, p + 12)};
        }
        /* the attachment list after the parts, a count and five bytes each; the physics' parameters after it */
        entries = at + CAR_PARTS + 3 + CAR_PART_BYTES * car_byte(c, at + CAR_PARTS);
        s->attachments = (uint16_t)(entries - OBJECT_LISTS_ORIGIN);
        car_tuning_read(c, &s->tuning, &tops, &rows, entries + 1 + 5 * car_byte(c, entries));
        car_gears_read(c, &s->gears, tops, rows);
    }
    return srfx_write(c, "fx/cars", &f, sizeof f);
}

/* ---- the courses: each its script, then its track table (a count word and 8 bytes a segment) ---- */

static const struct { uint32_t start, end; } COURSE_AT[SRFX_COURSE_SCRIPTS] = {
    {0x028074, 0x028AB9}, {0x028AB9, 0x02990B}, {0x02990B, 0x02A4FC}, {0x02A4FC, 0x02B285},
    {0x02B285, 0x02BF92}, {0x02BF92, 0x02CADA}, {0x02CADA, 0x02D7F4}, {0x02D7F4, 0x02E509},
    {0x068000, 0x068CF9}, {0x068CF9, 0x069B5E}, {0x069B5E, 0x06AD25}, {0x06AD25, 0x06BD71},
    {0x06BD71, 0x06CC71}, {0x06CC71, 0x06DF8C}, {0x0ADB6F, 0x0AEEB7}, {0x06DF8C, 0x06F126},
    {0x0AC000, 0x0AC6C3}, {0x0AC6C3, 0x0ACD4C}, {0x0ACD4C, 0x0AD444}, {0x0AD444, 0x0ADB6F},
    {0x02E509, 0x02EBB7}, {0x02EBB7, 0x02F245}, {0x02F245, 0x02F8AF}, {0x0AEEB7, 0x0AF106},
    {0x0AF106, 0x0AF313}, {0x0AF313, 0x0AF50A}, {0x0AF50A, 0x0AF81F}, {0x06F126, 0x06FB0F},
    {0x028000, 0x028074},               /* the course menu's */
};

/* an entry's bytes by command, 0 for none of the script's */
static unsigned entry_bytes(uint8_t command)
{
    switch (command) {
    case SCRIPT_SPAWN:
    case SCRIPT_SPAWN_FLAGGED: return 0x16;
    case SCRIPT_SPAWN_NUMBERED: return 0x18;
    case SCRIPT_SPAWN_COUNTED: return 0x19;
    case SCRIPT_SPAWN_CAR: return 0x1A;
    case SCRIPT_PLACE: return 9;
    case SCRIPT_DIRECTOR_1:
    case SCRIPT_DIRECTOR_2: return 4;
    case SCRIPT_COURSE_FLAGS:
    case SCRIPT_OPTIONS: return 3;
    case SCRIPT_MIRROR: return 2;
    case SCRIPT_CLEAR:
    case SCRIPT_END: return 1;
    default: return 0;
    }
}

/* the car whose script a word of the data names, CAR_NONE for none */
static uint16_t car_of(uint16_t word)
{
    for (int i = CAR_NONE + 1; i < CAR_SCRIPTS; i++)
        if (CAR_SCRIPT_WORDS[i] == word)
            return (uint16_t)i;
    return CAR_NONE;
}

static void course_entry(const uint8_t *p, CourseEntry *e)
{
    e->command = p[0];
    switch (e->command) {
    case SCRIPT_SPAWN:
    case SCRIPT_SPAWN_FLAGGED:
    case SCRIPT_SPAWN_NUMBERED:
    case SCRIPT_SPAWN_COUNTED:
    case SCRIPT_SPAWN_CAR:
        e->x = word_at(p + 0x01);
        e->y = word_at(p + 0x03);
        e->z = word_at(p + 0x05);
        e->model = word_at(p + 0x07);
        e->script = word_at(p + 0x09);
        e->handler = word_at(p + 0x0B);
        e->handler_bank = p[0x0D];
        e->touch_x = word_at(p + 0x0E);
        e->touch_y = word_at(p + 0x10);
        e->touch_z = word_at(p + 0x12);
        e->flags = word_at(p + 0x14);
        break;
    case SCRIPT_MIRROR:
        e->heading = p[1];
        break;
    case SCRIPT_PLACE:
        e->number = p[1];
        e->x = word_at(p + 2);
        e->y = word_at(p + 4);
        e->z = word_at(p + 6);
        e->heading = p[8];
        break;
    case SCRIPT_COURSE_FLAGS:
    case SCRIPT_OPTIONS:
        e->value = word_at(p + 1);
        break;
    case SCRIPT_DIRECTOR_1:
    case SCRIPT_DIRECTOR_2:
        e->handler = word_at(p + 1);
        e->handler_bank = p[3];
        break;
    }
    if (e->command == SCRIPT_SPAWN_NUMBERED)
        e->link = word_at(p + 0x16);
    if (e->command == SCRIPT_SPAWN_COUNTED) {
        e->count = p[0x16];
        e->step = p[0x17];
        e->counter = p[0x18];
    }
    if (e->command == SCRIPT_SPAWN_CAR) {
        e->link = car_of(word_at(p + 0x16));
        e->player = p[0x18];
        e->heading = p[0x19];
    }
}

static int convert_courses(SrfxConvert *c)
{
    List entries = {.size = sizeof(CourseEntry)}, points = {.size = sizeof(TrackPoint)};
    SrfxCoursesFile head;
    uint8_t *file = NULL;
    const char *wrong = NULL;
    size_t size, entries_n, points_n;
    int i, ok = 0;

    memset(&head, 0, sizeof head);
    for (i = 0; i < SRFX_COURSE_SCRIPTS && !wrong; i++) {
        const uint8_t *from = c->rom + COURSE_AT[i].start;
        size_t at = 0, length = COURSE_AT[i].end - COURSE_AT[i].start;
        unsigned command, bytes, count, n;

        head.course[i].entry_first = (uint32_t)entries.n;
        do {
            size_t e;

            command = at < length ? from[at] : 0;
            bytes = entry_bytes((uint8_t)command);
            if (!bytes || at + bytes > length) {
                wrong = "a course's script is not a script";
                break;
            }
            e = grow(&entries, 1);
            if (entries.failed) {
                wrong = "no memory for the courses";
                break;
            }
            course_entry(from + at, (CourseEntry *)entries.at + e);
            at += bytes;
        } while (command != SCRIPT_END);
        if (wrong)
            break;
        head.course[i].entry_count = (uint32_t)entries.n - head.course[i].entry_first;
        count = at + 2 <= length ? word_at(from + at) : 0;
        if (at + 2 + 8u * count > length) {
            wrong = "a course's track table runs past it";
            break;
        }
        head.course[i].point_first = (uint32_t)points.n;
        head.course[i].point_count = count;
        grow(&points, count);
        if (points.failed) {
            wrong = "no memory for the courses";
            break;
        }
        for (n = 0; n < count; n++) {
            const uint8_t *p = from + at + 2 + 8 * n;

            ((TrackPoint *)points.at)[head.course[i].point_first + n] =
                (TrackPoint){word_at(p), word_at(p + 2), word_at(p + 4), word_at(p + 6)};
        }
    }
    if (!wrong) {
        entries_n = entries.n * sizeof(CourseEntry);
        points_n = points.n * sizeof(TrackPoint);
        size = sizeof head + entries_n + points_n;
        file = malloc(size);
        if (!file) {
            wrong = "no memory for the courses";
        } else {
            header(&head.header, "FXCO", SRFX_COURSE_SCRIPTS, size);
            head.entries = (uint32_t)entries.n;
            head.points = (uint32_t)points.n;
            memcpy(file, &head, sizeof head);
            memcpy(file + sizeof head, entries.at, entries_n);
            if (points_n)
                memcpy(file + sizeof head + entries_n, points.at, points_n);
            ok = srfx_write(c, "fx/courses", file, size);
        }
    }
    free(file);
    free(entries.at);
    free(points.at);
    return wrong ? fail(c, wrong) : ok;
}

/* ---- the text, the sheets and the fixed tables ---- */

enum {
    NOTICES_AT = 0x00D1CB, NOTICES_ORIGIN = 0xD1CB, CREDITS_AT = 0x018364, GLYPHS_BIG_AT = 0x00F4D2,
    GLYPHS_SMALL_AT = 0x00F52E, SHADES_AT = 0x01A1C5, SHADE_ONE_AT = 0xA325, SHADE_TWO_AT = 0xA545,
    STEP_PALETTE_AT = 0x0F8800, SINE_WORDS_AT = 0x00183E, ARCTANGENT_AT = 0x001E40, RECIPROCAL_AT = 0x0014A0,
    DEPTH_SCALE_AT = 0x0A096C, PARTICLE_FRAMES_AT = 0x0A50BC, SPRAY_AT = 0x0A50DC, HAZE_AT = 0x04792E,
    HAZE_ORIGIN = 0xF92E
};

/* the sheets, in FX_STORED_ order */
static const struct { uint32_t start, end; } SHEET_AT[FX_STORED_SHEETS] = {
    {0x020000, 0x020800}, {0x0A8000, 0x0ADB6F}, {0x030000, 0x038000}, {0x090000, 0x098000}, {0x098000, 0x0A0000},
};

/* the turn's byte sines the physics may have selected, in the order of the banks they are named by */
static const uint32_t TURN_AT[FX_TURN_TABLES] = {
    0x0016FE, 0x0196FE, 0x0316FE, 0x0516FE, 0x0616FE, 0x0716FE, 0x0796FE,
    0x0816FE, 0x0896FE, 0x0916FE, 0x0996FE, 0x0A16FE, 0x0B16FE
};

static void words(uint16_t *out, const uint8_t *from, unsigned n)
{
    for (unsigned i = 0; i < n; i++)
        out[i] = word_at(from + 2 * i);
}

static int convert_data(SrfxConvert *c)
{
    SrfxFxDataFile *f = calloc(1, sizeof *f);
    const char *wrong = NULL;
    int i, ok = 0;

    if (!f)
        return fail(c, "no memory for the tables");
    header(&f->header, "FXDT", 1, sizeof *f);
    words(f->glyph_at[0], c->rom + GLYPHS_BIG_AT, FX_GLYPHS);
    words(f->glyph_at[1], c->rom + GLYPHS_SMALL_AT, FX_GLYPHS);
    words(f->sine_words, c->rom + SINE_WORDS_AT, 257);
    words(f->arctangents, c->rom + ARCTANGENT_AT, 256);
    words(f->reciprocals, c->rom + RECIPROCAL_AT, 256);
    words(f->step_palette, c->rom + STEP_PALETTE_AT, 256);
    words(f->depth_scales, c->rom + DEPTH_SCALE_AT, FX_DEPTH_SCALES);
    for (i = 0; i < FX_NOTICES; i++) {
        f->notice_at[i] = (uint16_t)(word_at(c->rom + NOTICES_AT + 2 * i) - NOTICES_ORIGIN);
        if (f->notice_at[i] >= FX_NOTICE_BYTES)
            wrong = "a car's message is outside the messages";
    }
    /* the haze's data starts with each step's two places in it: its columns (16 x 16) and its rows (16) */
    for (i = 0; i < FX_HAZE_STEPS; i++) {
        f->haze_cols[i] = (uint16_t)(word_at(c->rom + HAZE_AT + 4 * i) - HAZE_ORIGIN);
        f->haze_rows[i] = (uint16_t)(word_at(c->rom + HAZE_AT + 4 * i + 2) - HAZE_ORIGIN);
        if (f->haze_cols[i] + 256 > FX_HAZE_BYTES || f->haze_rows[i] + 16 > FX_HAZE_BYTES)
            wrong = "a haze shape is outside the haze";
    }
    memcpy(f->spray, c->rom + SPRAY_AT, sizeof f->spray);
    memcpy(f->particle_frames, c->rom + PARTICLE_FRAMES_AT, sizeof f->particle_frames);
    memcpy(f->shade_one, c->rom + SHADES_AT + (SHADE_ONE_AT - FX_SHADES_ORIGIN), FX_SHADE_LENGTH);
    memcpy(f->shade_two, c->rom + SHADES_AT + (SHADE_TWO_AT - FX_SHADES_ORIGIN), FX_SHADE_LENGTH);
    memcpy(f->shades, c->rom + SHADES_AT, FX_SHADE_BYTES);
    memcpy(f->notices, c->rom + NOTICES_AT, FX_NOTICE_BYTES);
    memcpy(f->credits, c->rom + CREDITS_AT, FX_CREDIT_BYTES);
    memcpy(f->haze, c->rom + HAZE_AT, FX_HAZE_BYTES);
    for (i = 0; i < FX_TURN_TABLES; i++)
        memcpy(f->turn_sines[i], c->rom + TURN_AT[i], FX_TURN_SINES);
    for (i = 0; i < FX_STORED_SHEETS; i++)
        memcpy(f->sheet[i], c->rom + SHEET_AT[i].start, SHEET_AT[i].end - SHEET_AT[i].start);
    if (!wrong)
        ok = srfx_write(c, "fx/data", f, sizeof *f);
    free(f);
    return wrong ? fail(c, wrong) : ok;
}

int srfx_convert_fx(SrfxConvert *c)
{
    if (c->rom_size < 0x100000)
        return fail(c, "the ROM is too small");
    return convert_models(c) && convert_materials(c) && convert_cars(c) && convert_courses(c) && convert_data(c);
}
