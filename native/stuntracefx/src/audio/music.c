/*
 * music.c: the music code the engine runs on its audio thread, and the
 * handover from the game thread. Sound banks are built whole on the game
 * thread and passed by pointer, so the audio thread never waits.
 */
#include <string.h>

#include "audio/samples.h"
#include "driver.h"
#include "driver_sfx.h"
#include "music.h"

enum { MESSAGE_BANK, MESSAGE_STOP, MESSAGE_REQUEST, MESSAGE_RESET, MESSAGE_START, MESSAGE_FRAME, MESSAGE_PAUSE };

typedef struct {
    uint8_t kind, battle;
    uint8_t queue, value;               /* a request, or the song started at once */
    uint8_t held, speed2, speed3;       /* a frame */
    const SoundBank *bank;
} Message;

/*
 * What the game asks for waits in two queues, the sounds and music, and the
 * cues of the sounds that last. Each frame's end that is not held lets one
 * request of each go; the sound's tick takes it, and the tick after a taken
 * request sees nothing, as the rules expect (a request the same as the one
 * before is a new one). While the game holds its sound (the attract demo),
 * nothing goes.
 */
typedef struct {
    uint8_t ring[16], head, count;
    uint8_t open;                       /* a frame's end has let the next request go */
    uint8_t wait;                       /* frame ends still to pass after a taken request */
} Queue;

/* Frame ends a queue waits after a taken request before the next goes: the
   pace of the original's handshake on its ports, where a request stayed until
   the driver showed it had taken it, then 0 went, then the next. (One fewer
   and a sound can cut short the one before it that the original let play.) */
enum { REQUEST_FRAMES = 3 };

static Queue queue[2];
static uint8_t start_song;              /* a song to start at the next tick after the frame's end, ahead of the queue */
static uint8_t start_ready;             /* the frame has ended since the song was asked for */
static uint8_t speed[2];                /* the two speeds, as the last frame not held gave them */
static uint32_t pass_left;              /* frames to the driver's next pass */
static uint8_t paused;                  /* the pause screen: the sound silent, the driver held */

/* Append a byte unless the ring is full. */
static void queue_push(Queue *q, uint8_t value)
{
    if (q->count >= 16)
        return;
    q->ring[(q->head + q->count) & 15] = value;
    q->count++;
}

static uint8_t queue_take(Queue *q)
{
    uint8_t v;

    if (!q->open || !q->count)
        return 0;
    v = q->ring[q->head];
    q->head = (q->head + 1) & 15;
    q->count--;
    q->open = 0;
    q->wait = REQUEST_FRAMES;
    return v;
}

/* the tick's input to the rules */
static void requests_take(void)
{
    s.port_in[0] = queue_take(&queue[0]);
    if (start_song && start_ready) {
        s.port_in[0] = start_song;
        start_song = start_ready = 0;
    }
    s.port_in[1] = queue_take(&queue[1]);
    s.port_in[2] = speed[0];
    s.port_in[3] = speed[1];
}

void music_pass(void)
{
    uint8_t tempo;

    d.sfx_acc = (uint8_t)(d.sfx_acc + 0x20);
    if (d.sfx_acc < 0x20) {
        requests_take();
        if (s.battle)
            battle_sound_tick();
        else
            race_sound_tick();
    }
    tempo = (uint8_t)(d.tempo >> 8);
    d.music_acc = (uint8_t)(d.music_acc + tempo);
    if (d.music_acc < tempo)
        driver_music_tick();
    else
        driver_between_ticks();
    driver_output();
}

/* The driver's pass, every 64 frames, and the messages from the game before it. */
static void pass(void)
{
    Message m;
    int q;

    while (nshvc_music_receive(&m, sizeof m)) {
        switch (m.kind) {
        case MESSAGE_BANK:              /* the driver starts, and forgets what it had not yet taken */
            d.bank = m.bank;
            driver_reset();
            s.battle = m.battle;
            start_song = start_ready = 0;
            for (q = 0; q < 2; q++) {
                if (queue[q].open && queue[q].count) {
                    queue[q].head = (queue[q].head + 1) & 15;
                    queue[q].count--;
                }
                queue[q].open = queue[q].wait = 0;
            }
            break;
        case MESSAGE_STOP:
            driver_leave();
            break;
        case MESSAGE_REQUEST:
            queue_push(&queue[m.queue & 1], m.value);
            break;
        case MESSAGE_RESET:
            for (q = 0; q < 2; q++)
                queue[q].head = queue[q].count = queue[q].open = 0;
            speed[0] = speed[1] = 0;
            break;
        case MESSAGE_START:
            start_song = m.value;
            start_ready = 0;
            break;
        case MESSAGE_FRAME:             /* held, the speeds stay as they were too */
            start_ready = start_song != 0;
            if (!m.held) {
                for (q = 0; q < 2; q++) {   /* what waits at the frame's end, not what comes after */
                    if (queue[q].wait)
                        queue[q].wait--;
                    queue[q].open = queue[q].count && !queue[q].wait;
                }
                speed[0] = m.speed2;
                speed[1] = m.speed3;
            }
            break;
        case MESSAGE_PAUSE:
            paused = m.value;
            break;
        default:
            break;
        }
    }
    if (d.bank && !paused)
        music_pass();
}

void music_mix(float *lr, uint32_t frames)
{
    while (frames) {
        uint32_t n;

        if (!pass_left) {
            pass();
            pass_left = 64;
        }
        n = frames < pass_left ? frames : pass_left;
        if (!paused)
            synth_render(lr, n);
        lr += 2 * n;
        frames -= n;
        pass_left -= n;
    }
}

/* ---- the game thread ---- */

static void send(const Message *m) { nshvc_music_send(m, sizeof *m); }

void music_request(int q, uint8_t value)
{
    Message m;

    memset(&m, 0, sizeof m);
    m.kind = MESSAGE_REQUEST;
    m.queue = (uint8_t)q;
    m.value = value;
    send(&m);
}

void music_requests_reset(void)
{
    Message m;

    memset(&m, 0, sizeof m);
    m.kind = MESSAGE_RESET;
    send(&m);
}

void music_song_start(uint8_t song)
{
    Message m;

    memset(&m, 0, sizeof m);
    m.kind = MESSAGE_START;
    m.value = song;
    send(&m);
}

void music_frame(int hold, uint8_t speed2, uint8_t speed3)
{
    Message m;

    memset(&m, 0, sizeof m);
    m.kind = MESSAGE_FRAME;
    m.held = (uint8_t)(hold != 0);
    m.speed2 = speed2;
    m.speed3 = speed3;
    send(&m);
}

void music_stop(void)
{
    Message m;

    memset(&m, 0, sizeof m);
    m.kind = MESSAGE_STOP;
    send(&m);
}

void music_pause(int on)
{
    Message m;

    memset(&m, 0, sizeof m);
    m.kind = MESSAGE_PAUSE;
    m.value = (uint8_t)(on != 0);
    send(&m);
}

/* the banks: two buffers, the audio thread using one while the game fills the other */
static SoundBank banks[2];
static int bank_in_use = -1;


/*
 * The original's source $23 is 28 blocks at $FF00 that the driver rewrites
 * with its noise generator while they play. Samples here do not change once
 * made, so each header the sound effects ask for ($FD) gets one long noise
 * made once, from the same generator and the same masks, at the original's
 * four steps a block. A header without the loop flag keeps the 28 blocks, so
 * that the voice stops when the original's would. One period of the
 * generator (32,767 steps, about 8,192 blocks).
 */
#define NOISE_LONG_BLOCKS 8192
#define NOISE_SHORT_BLOCKS 28
static uint8_t noise_data[NOISE_LONG_BLOCKS * 9];

static const SynthSample *noise_make(uint8_t header)
{
    uint32_t blocks = (header & 2) ? NOISE_LONG_BLOCKS : NOISE_SHORT_BLOCKS;
    uint32_t b, at = 0;
    uint16_t lfsr = (uint16_t)(header << 8 | 1);
    int step;

    for (b = 0; b < blocks; b++) {
        noise_data[at++] = b + 1 == blocks ? (uint8_t)(header | 1) : header;
        for (step = 0; step < 4; step++) {
            uint8_t hi = (uint8_t)(lfsr >> 8), lo = (uint8_t)lfsr;
            uint8_t in = (uint8_t)(((hi >> 6) ^ (hi >> 5)) & 1);

            lfsr = (uint16_t)((uint16_t)(hi << 1 | lo >> 7) << 8 | (uint8_t)(lo << 1 | in));
            noise_data[at++] = (uint8_t)(((lfsr >> 8) & 0xD0) | 0x11);
            noise_data[at++] = (uint8_t)((lfsr & 0xFF) | 0x11);
        }
    }
    return sample_decode(noise_data, at, 0);
}

/* The headers the bank's sound effects use: each script sets sample $23 and
   then its header. */
static void noise_samples_make(SoundBank *b, const uint8_t *image)
{
    uint32_t i;

    memset(b->noise, 0, sizeof b->noise);
    for (i = 0; i + 3 < 0x10000; i++) {
        if (image[i] == 0xE3 && image[i + 1] == 0x23 && image[i + 2] == 0xFD) {
            uint8_t header = (uint8_t)(image[i + 3] & 0xFE);

            if (!b->noise[header >> 1])
                b->noise[header >> 1] = noise_make(header);
        }
    }
}

/* where the tables sit in a sound memory image */
enum {
    INSTRUMENTS = 0x0590,       /* 6 bytes each */
    GATES = 0x0650,
    VELOCITIES = 0x0658,
    EFFECTS = 0x0702,
    SONGS = 0x07F4,
    SAMPLE_DIRECTORY = 0x3F00,  /* start and loop, 4 bytes each */
    FIR_SETS = 0x3FAA,
    COUNTDOWN_A = 0xCB10,
    POSITION_PITCH = 0xEE20,
    POSITION_SIDES = 0xEE30,
    COUNTDOWN_B = 0xEE40
};

/* Positions wrap at the image's end, as the sound CPU's addresses did. */
static uint8_t byte_at(const uint8_t *image, uint32_t at) { return image[at & 0xFFFF]; }
static uint16_t word_at(const uint8_t *image, uint32_t at)
{
    return (uint16_t)(byte_at(image, at) | byte_at(image, at + 1) << 8);
}

static void tables_read(SoundBank *b, const uint8_t *image)
{
    int i, k;

    for (i = 0; i < 256; i++) {
        uint32_t at = INSTRUMENTS + (uint32_t)i * 6;
        Instrument *in = &b->instruments[i];

        in->sample = byte_at(image, at);
        in->adsr1 = byte_at(image, at + 1);
        in->adsr2 = byte_at(image, at + 2);
        in->gain = byte_at(image, at + 3);
        in->pitch_scale = (uint16_t)(byte_at(image, at + 4) << 8 | byte_at(image, at + 5));
        b->songs[i] = word_at(image, SONGS + (uint32_t)i * 2);
        for (k = 0; k < 8; k++)
            b->fir_sets[i][k] = (int8_t)byte_at(image, FIR_SETS + (uint32_t)i * 8 + k);
    }
    for (i = 0; i < 8; i++) {
        b->gates[i] = image[GATES + i];
        b->position_pitch[i] = word_at(image, POSITION_PITCH + (uint32_t)i * 2);
    }
    for (i = 0; i < 16; i++) {
        b->velocities[i] = image[VELOCITIES + i];
        b->position_sides[i][0] = image[POSITION_SIDES + i * 2];
        b->position_sides[i][1] = image[POSITION_SIDES + i * 2 + 1];
    }
    for (i = 0; i < 128; i++)
        b->effects[i] = word_at(image, EFFECTS + (uint32_t)i * 2);
    b->countdown_a = image[COUNTDOWN_A];
    b->countdown_b = image[COUNTDOWN_B];
}

/* A sound memory image and its samples as a bank the driver can use. */
void music_bank_fill(SoundBank *b, const uint8_t image[0x10000])
{
    int e;

    memcpy(b->bytes, image, 0x10000);
    tables_read(b, image);
    noise_samples_make(b, image);
    for (e = 0; e < DRIVER_SAMPLES; e++) {
        uint16_t start = word_at(image, (uint16_t)(SAMPLE_DIRECTORY + e * 4));
        uint16_t loop = word_at(image, (uint16_t)(SAMPLE_DIRECTORY + e * 4 + 2));
        uint32_t size = 0;

        b->samples[e] = NULL;
        if (start < 0x200)
            continue;
        while ((uint32_t)start + size + 9 <= 0x10000 && size < 0x10000) {
            uint8_t header = image[(uint32_t)start + size];

            size += 9;
            if (header & 1)
                break;
        }
        if (size)
            b->samples[e] = sample_decode(image + start, size, loop >= start ? (uint32_t)(loop - start) : 0);
    }
}

void music_bank_set(const uint8_t image[0x10000], int battle)
{
    int next = bank_in_use == 0 ? 1 : 0;
    SoundBank *b = &banks[next];
    Message m;

    music_bank_fill(b, image);
    memset(&m, 0, sizeof m);
    m.kind = MESSAGE_BANK;
    m.battle = (uint8_t)battle;
    m.bank = b;
    send(&m);
    bank_in_use = next;
}
