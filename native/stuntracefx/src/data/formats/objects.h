/*
 * objects.h: data/tables/objects, the objects' tables, as the builder writes
 * them (builder/src/core/convert/convert_tables.c) and the game reads them
 * (data/object_tables.c).
 */
#ifndef SRFX_FORMAT_OBJECTS_H
#define SRFX_FORMAT_OBJECTS_H

#include <stdint.h>

#include "file.h"

#define SRFX_OBJECTS_FILE "tables/objects"
#define SRFX_OBJECTS_MAGIC "SROB"
#define SRFX_OBJECTS_VERSION 1

/* An object data entry, a child's or an attachment's. An entry is named by
   its id, SRFX_ENTRY_ID times its number (a car part's frame is taken from
   it too). */
enum { SRFX_ENTRY_ID = 9, SRFX_OBJECT_ENTRIES = 16 };
typedef struct { uint16_t model, look, handler; uint8_t size, handler_bank; } SrfxObjectEntry;

/* a car's camera points: how many cycle, how many further ones follow, and
   each point's mode and target offset */
enum { SRFX_CAMERA_LISTS = 8, SRFX_CAMERA_POINTS = 8 };
typedef struct { uint16_t mode, x, y, z; } SrfxCameraPoint;
typedef struct { uint8_t count, back; SrfxCameraPoint point[SRFX_CAMERA_POINTS]; } SrfxCameraList;

/* a car's attachments: each an entry and where it sits on the car */
enum { SRFX_ATTACHMENTS = 8, SRFX_CARS = 10, SRFX_CAR_CAMERAS = 5 };
typedef struct { uint16_t entry, on_x, on_y, on_z; } SrfxAttachment;
typedef struct { uint16_t count; SrfxAttachment at[SRFX_ATTACHMENTS]; } SrfxAttachments;

/* the camera paths, and the path each name starts */
typedef enum {
    PATH_DEMO_SHOT,                     /* CameraPathB's in the attract demos */
    PATH_GO_1, PATH_GO_2, PATH_GO_3, PATH_GO_4, PATH_GO_5, PATH_GO_6, PATH_GO_7,
    PATH_LOW_1, PATH_LOW_2,
    PATH_DIRECTOR,                      /* the replay director's */
    PATH_SHOT_B, PATH_SHOT_A,
    PATH_ORBIT,                         /* the orbit shot's */
    SRFX_PATHS
} CameraPath;
enum {
    SRFX_PATH_END = 0,
    SRFX_PATH_MOVE = 1,                 /* value: the steps; v: the target; in 2^shift frames */
    SRFX_PATH_MODE = 2,                 /* value: the camera's mode */
    SRFX_PATH_PLACE = 3                 /* v: the camera's place */
};
typedef struct { uint8_t kind, shift; uint16_t value, v[3]; } SrfxPathCommand;
enum { SRFX_PATH_COMMANDS = 128 };

/* a trigger area: a rectangle of map cells */
enum { SRFX_TRIGGER_HEIGHTS = 17, SRFX_TRIGGER_AREAS = 32, SRFX_TRIGGER_CELLS = 0x2000 };
typedef struct {
    uint8_t cols, rows;                 /* the rectangle's cells across and down */
    uint8_t left;                       /* its cells left of the window's origin */
    uint8_t top;                        /* its rows above it, a signed byte */
    uint16_t first;                     /* its cell codes' place in `trigger_cells`, a row at a time */
} SrfxTriggerArea;

typedef struct {
    SrfxFileHeader header;
    SrfxObjectEntry entries[SRFX_OBJECT_ENTRIES];
    SrfxCameraList cameras[SRFX_CAMERA_LISTS];      /* 0: the one a loose car's camera takes */
    uint16_t car_cameras[SRFX_CARS][SRFX_CAR_CAMERAS];  /* by CarScript and view: a camera list */
    SrfxAttachments attachments[SRFX_CARS];         /* by CarScript */
    uint16_t path_start[SRFX_PATHS];
    SrfxPathCommand paths[SRFX_PATH_COMMANDS];
    uint16_t eye_blinks[4][5];          /* by EyeBlink and step */
    uint8_t facing_frames_32[32], facing_frames_64[64], jump_rise[32];
    uint16_t trigger_by_height[SRFX_TRIGGER_HEIGHTS];   /* areas, by each step of the view's height */
    uint16_t trigger_split, trigger_single;
    SrfxTriggerArea trigger_areas[SRFX_TRIGGER_AREAS];
    uint8_t trigger_cells[SRFX_TRIGGER_CELLS];
} SrfxObjectTables;

#endif
