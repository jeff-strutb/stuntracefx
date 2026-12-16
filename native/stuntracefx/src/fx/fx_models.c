/*
 * fx_models.c: the models decoded from the game's named data. A model's record (data/objects/models) names a list of
 * commands and a list of faces in one of the geometry files; both are read once, at load, into FxModelCmd nodes,
 * shared where lists share places.
 *
 * A command is a byte (0, 4 ... $64) and its operands:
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

#include "data/tables.h"
#include "fx/fx_models.h"

enum { BANK_BYTES = 0x8000, FACE_LIMIT = 1024 };

static DataTable MODEL_RECORDS = DATA_TABLE("objects/models");     /* bank $00 from $8000: the model table */
static DataTable MATERIALS = DATA_TABLE("models/materials");
static DataTable DEPTH_SCALE = DATA_TABLE("models/depth_scale");
static DataTable OBJECT_DATA = DATA_TABLE("objects/data");          /* from $09:8000: the cars' curves among it */

static struct Geometry {
    uint8_t bank;
    DataTable table;
    FxModelCmd **at;                                                /* the node decoded at each place */
} GEOMETRY[] = {
    {0x0A, DATA_TABLE("models/geometry_0a"), 0}, {0x0C, DATA_TABLE("models/geometry_0c"), 0},
    {0x0E, DATA_TABLE("models/geometry_0e"), 0}, {0x0F, DATA_TABLE("models/geometry_0f"), 0},
    {0x10, DATA_TABLE("models/geometry_10"), 0}, {0x11, DATA_TABLE("models/geometry_11"), 0},
    {0x16, DATA_TABLE("models/geometry_16"), 0},
};

static struct {
    uint8_t bank;
    DataTable table;
} SHEETS[] = {
    {0x06, DATA_TABLE("models/sheet_06")}, {0x12, DATA_TABLE("models/sheet_12")},
    {0x13, DATA_TABLE("models/sheet_13")},
};

static FxModel models[FX_MODELS];

#define COUNT(a) ((int)(sizeof a / sizeof a[0]))

static void *take(size_t n, size_t size)
{
    void *p = calloc(n ? n : 1, size);

    if (!p) {
        fprintf(stderr, "Stunt Race FX: no memory for the models\n");
        exit(1);
    }
    return p;
}

/* ---- the lists ---- */

static uint8_t get(const struct Geometry *g, unsigned at) { return g->table.bytes[at & (BANK_BYTES - 1)]; }
static uint16_t get16(const struct Geometry *g, unsigned at) { return (uint16_t)(get(g, at) | get(g, at + 1) << 8); }

/* `n` bytes of the file from `at`, or NULL when they run past its end */
static const uint8_t *run(const struct Geometry *g, unsigned at, unsigned n)
{
    at &= BANK_BYTES - 1;
    return at + n <= BANK_BYTES ? g->table.bytes + at : NULL;
}

/* the nodes named and not yet decoded */
static struct { struct Geometry *g; FxModelCmd *cmd; } *waiting;
static unsigned waiting_count, waiting_room;

static const FxModelCmd *cmd_at(struct Geometry *g, unsigned place)
{
    unsigned i = place & (BANK_BYTES - 1);
    FxModelCmd *cmd = g->at[i];

    if (cmd)
        return cmd;
    cmd = g->at[i] = take(1, sizeof *cmd);
    cmd->place = (uint16_t)place;
    if (waiting_count == waiting_room) {
        waiting_room = waiting_room ? waiting_room * 2 : 4096;
        waiting = realloc(waiting, waiting_room * sizeof *waiting);
        if (!waiting)
            exit(1);
    }
    waiting[waiting_count].g = g;
    waiting[waiting_count++].cmd = cmd;
    return cmd;
}

/* the place a word at `at` jumps to: counted from the word's second byte */
static unsigned jump(const struct Geometry *g, unsigned at) { return (uint16_t)(at + 1 + get16(g, at)); }

/* the face record at `at`; 0 when it runs past the file */
static int face_read(const struct Geometry *g, unsigned at, FxFace *f)
{
    unsigned count = get(g, at);

    f->count = (uint8_t)count;
    f->flags = get(g, at + 1);
    f->mark = get(g, at + 2);
    f->material = get(g, at + 3);
    for (int c = 0; c < 3; c++)
        f->normal[c] = (int8_t)get(g, at + 4 + c);
    f->point = run(g, at + 7, count < 3 ? 3 : count);
    return f->point != NULL;
}

static void sprite_read(const struct Geometry *g, unsigned at, FxModelCmd *cmd)
{
    cmd->sprite_point = get(g, at);
    cmd->sprite_material = get(g, at + 1);
    for (int c = 0; c < 3; c++)
        cmd->sprite_normal[c] = (int8_t)get(g, at + 2 + c);
}

static void decode(struct Geometry *g, FxModelCmd *cmd)
{
    unsigned at = cmd->place, p = at + 1, n, i, m;
    const FxModelCmd **targets;

    cmd->code = get(g, at);
    switch (cmd->code) {
    case 0x00:
        cmd->op = FXM_DRAW;
        return;
    case 0x18: case 0x24: case 0x2C: case 0x40: case 0x48: case 0x64:
        cmd->op = FXM_RETURN;
        return;
    case 0x04: case 0x08: case 0x34: case 0x38: case 0x4C: {
        FxModelPoint *points;
        unsigned size;

        cmd->op = FXM_POINTS;
        cmd->bytes = cmd->code == 0x04 || cmd->code == 0x38;
        cmd->mirrored = cmd->code == 0x34 || cmd->code == 0x38;
        size = cmd->bytes ? 3 : 6;
        n = get(g, p);
        points = take(n, sizeof *points);
        for (i = 0; i < n; i++) {
            unsigned v = p + 1 + size * i;

            if (cmd->bytes)
                points[i] = (FxModelPoint){(int8_t)get(g, v), (int8_t)get(g, v + 1), (int8_t)get(g, v + 2)};
            else
                points[i] = (FxModelPoint){(int16_t)get16(g, v), (int16_t)get16(g, v + 2), (int16_t)get16(g, v + 4)};
        }
        cmd->count = (uint16_t)n;
        cmd->points = points;
        cmd->next = cmd_at(g, p + 1 + size * n);
        return;
    }
    case 0x0C:
        cmd->op = FXM_PROJECT;
        return;
    case 0x10:
        cmd->op = FXM_SORT;
        n = get(g, p);
        cmd->indices = run(g, p + 1, n);
        cmd->count = (uint16_t)(cmd->indices && n <= 11 ? n : 0);
        targets = take(cmd->count, sizeof *targets);
        for (i = 0; i < cmd->count; i++)
            targets[i] = cmd_at(g, get16(g, p + 1 + n + 2 * i));
        cmd->targets = targets;
        return;
    case 0x14: {
        FxFace *faces = NULL, f;
        unsigned room = 0;

        cmd->op = FXM_FACES;
        for (at = p, n = 0; n < FACE_LIMIT && !(get(g, at) & 0x80); n++) {
            if (!face_read(g, at, &f))
                break;
            if (n == room) {
                room = room ? room * 2 : 16;
                faces = realloc(faces, room * sizeof *faces);
                if (!faces)
                    exit(1);
            }
            faces[n] = f;
            at += 7u + f.count;
        }
        cmd->count = (uint16_t)n;
        cmd->faces = faces;
        cmd->next = get(g, at) == 0xFF ? NULL : cmd_at(g, at + 1);
        return;
    }
    case 0x1C:
        cmd->op = FXM_BY_FRAME;
        n = get(g, p);
        targets = take(n, sizeof *targets);
        for (i = 0; i < n; i++)
            targets[i] = cmd_at(g, jump(g, p + 1 + 2 * i));
        cmd->count = (uint16_t)n;
        cmd->targets = targets;
        return;
    case 0x20:
        cmd->op = FXM_JUMP;
        cmd->next = cmd_at(g, jump(g, p));
        return;
    case 0x28:                  /* set: the flag, the queued place's offset, a length, the list;
                                   clear: the flag, a byte, the length of what is passed */
        cmd->op = FXM_IF;
        cmd->flag = get(g, p);
        cmd->sub = cmd_at(g, p + 4);
        cmd->queued = cmd_at(g, (uint16_t)(p + 2 + get16(g, p + 1)));
        n = get(g, p + 3);
        cmd->next_set = n ? cmd_at(g, p + 3 + n) : NULL;
        m = get(g, p + 2);
        cmd->other = m ? cmd_at(g, p + 2 + m) : NULL;
        cmd->next = cmd_at(g, p + 3);
        return;
    case 0x30:
        cmd->op = FXM_FACING;
        n = get(g, p);
        cmd->indices = run(g, p + 1, 3 * n);
        cmd->count = (uint16_t)(cmd->indices ? n : 0);
        cmd->next = cmd_at(g, p + 1 + 3 * n);
        return;
    case 0x3C: case 0x58:
        cmd->op = FXM_LIST_DRAW;
        cmd->sub = cmd_at(g, p);
        return;
    case 0x44:
        cmd->op = FXM_QUEUE_RETURN;
        cmd->queued = cmd_at(g, jump(g, p));
        return;
    case 0x50:
        cmd->op = FXM_SPRITE;
        sprite_read(g, p, cmd);
        cmd->next = cmd_at(g, p + 3);
        return;
    case 0x54:
        cmd->op = FXM_SPRITE_IF;
        cmd->flag = get(g, p);
        sprite_read(g, p + 1, cmd);
        cmd->next = cmd_at(g, p + 4);
        return;
    case 0x5C:                  /* the flag, then two lists by their offsets */
        cmd->op = FXM_ORDER;
        cmd->flag = get(g, p);
        cmd->sub = cmd_at(g, (uint16_t)(p + 2 + get16(g, p + 1)));
        cmd->other = cmd_at(g, (uint16_t)(p + 4 + get16(g, p + 3)));
        cmd->next = cmd_at(g, p + 5);
        return;
    case 0x60:
        cmd->op = FXM_QUEUE_JUMP;
        cmd->queued = cmd_at(g, p + 2);
        cmd->next = cmd_at(g, jump(g, p));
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
static FxCollideShape shape_read(const struct Geometry *g, unsigned list)
{
    static FxFace found[FACE_LIMIT];
    unsigned at = list + 2 + 3u * get(g, list + 1), n = 0, walk;
    uint8_t tag = get(g, at);
    FxFace *faces;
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
    for (walk = 0; more && walk < FACE_LIMIT && n < FACE_LIMIT; walk++) {
        if (get(g, at) & 0x80) {
            tag = get(g, at + 1);
            at += 2;
            more = tag != 0;
            continue;
        }
        if (!face_read(g, at, &found[n]))
            break;
        at += 7u + found[n].count;
        n++;
    }
    faces = take(n, sizeof *faces);
    for (walk = 0; walk < n; walk++)
        faces[walk] = found[walk];
    return (FxCollideShape){(uint16_t)n, faces};
}

/* ---- the models ---- */

static uint8_t record_byte(unsigned place) { return data_byte(&MODEL_RECORDS, place - 0x8000); }
static uint16_t record_word(unsigned place) { return (uint16_t)(record_byte(place) | record_byte(place + 1) << 8); }

const FxModel *fx_model(FxModelId id)
{
    unsigned from = (unsigned)id - FX_MODEL_TABLE;

    if (id < FX_MODEL_TABLE || from % FX_MODEL_BYTES || from / FX_MODEL_BYTES >= FX_MODELS)
        return &models[0];          /* no model: the table's first record */
    return &models[from / FX_MODEL_BYTES];
}

static void model_read(FxModel *m, unsigned place)
{
    unsigned geometry = record_word(place), points = record_word(place + 3);
    uint8_t bank = record_byte(place + 2);

    m->depth_bias = record_word(place + 5);
    m->detail = record_byte(place + 7);
    m->collides = record_word(place + 0x0C);
    m->sprite_size = record_word(place + 0x10);
    m->material_table = record_word(place + 0x12);
    for (int i = 0; i < 3; i++)
        m->lod[i] = fx_model(record_word(place + 0x16 + 2u * (unsigned)i));
    for (int i = 0; i < COUNT(GEOMETRY); i++) {
        struct Geometry *g = &GEOMETRY[i];

        if (g->bank != bank)
            continue;
        m->bank = bank;
        if (geometry)
            m->commands = cmd_at(g, geometry);
        if (points) {
            m->faces = cmd_at(g, points);
            if (m->collides)
                m->shape = shape_read(g, points);
        }
    }
}

void fx_models_load(void)
{
    static DataTable *tables[4 + COUNT(GEOMETRY) + COUNT(SHEETS)] = {&MODEL_RECORDS, &MATERIALS, &DEPTH_SCALE,
                                                                     &OBJECT_DATA};
    int n = 4, i;

    for (i = 0; i < COUNT(GEOMETRY); i++)
        tables[n++] = &GEOMETRY[i].table;
    for (i = 0; i < COUNT(SHEETS); i++)
        tables[n++] = &SHEETS[i].table;
    data_tables_load(tables, n);
    for (i = 0; i < COUNT(GEOMETRY); i++) {
        if (GEOMETRY[i].table.size < BANK_BYTES) {
            fprintf(stderr, "Stunt Race FX: data/%s is too short\n", GEOMETRY[i].table.name);
            exit(1);
        }
        GEOMETRY[i].at = take(BANK_BYTES, sizeof *GEOMETRY[i].at);
    }
    for (i = 0; i < FX_MODELS; i++)
        model_read(&models[i], FX_MODEL_TABLE + FX_MODEL_BYTES * (unsigned)i);
    while (waiting_count) {             /* decoding a node names more of them */
        waiting_count--;
        decode(waiting[waiting_count].g, waiting[waiting_count].cmd);
    }
    free(waiting);
    waiting = NULL;
    waiting_room = 0;
    for (i = 0; i < COUNT(GEOMETRY); i++) {
        free(GEOMETRY[i].at);
        GEOMETRY[i].at = NULL;
    }
}

/* ---- materials, textures and tables ---- */

uint8_t fx_material_byte(uint16_t at) { return data_byte(&MATERIALS, at & (BANK_BYTES - 1u)); }

uint16_t fx_material_word(uint16_t at)
{
    return (uint16_t)(fx_material_byte(at) | fx_material_byte((uint16_t)(at + 1)) << 8);
}

const uint8_t *fx_texture_sheet(uint8_t bank)
{
    static const uint8_t blank[FX_SHEET_BYTES];

    for (int i = 0; i < COUNT(SHEETS); i++)
        if (SHEETS[i].bank == bank && SHEETS[i].table.size >= FX_SHEET_BYTES)
            return SHEETS[i].table.bytes;
    return blank;
}

uint16_t fx_depth_scale(uint16_t i) { return data_word(&DEPTH_SCALE, 2u * i); }

uint8_t fx_car_curve_byte(uint16_t at) { return data_byte(&OBJECT_DATA, at - 0x8000u); }

uint16_t fx_car_curve_word(uint16_t at)
{
    return (uint16_t)(fx_car_curve_byte(at) | fx_car_curve_byte((uint16_t)(at + 1)) << 8);
}
