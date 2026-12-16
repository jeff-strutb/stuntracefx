/*
 * synth.c: the game's voices and their mix (synth.h). A voice reads its
 * sample at a fractional place, smoothed by a four-point Gaussian kernel (the
 * soft top end the game's samples were made for), times its envelope, into
 * the main mix and, if routed, the echo: a delay line whose output passes an
 * eight-tap filter, is heard at its own volume and fed back into the line.
 */
#include <math.h>
#include <string.h>

#include "audio/synth.h"

enum { ATTACK, DECAY, SUSTAIN, RELEASE, OFF };

#define RELEASE_STEP (1.0f / 256)       /* a key-off's fall a frame: 8 ms from full */
#define ECHO_MAX (16 * 512)

typedef struct {
    const SynthSample *sample;
    double place, rate;
    float gain[2];
    SynthEnvelope env;
    float level;
    uint8_t stage, noise, echo;
} Voice;

static Voice voice[SYNTH_VOICES];
static float main_gain[2] = { 0.75f, 0.75f };
static float kernel[256][4];            /* the weights of the values before, at, and two after the place, by its fraction */
static int kernel_made;

static float noise_value, noise_hz, noise_due;
static uint16_t noise_bits = 0x4000;

static float echo_line[ECHO_MAX][2];
static uint32_t echo_length = 1, echo_at;
static float echo_taps[8], echo_feedback, echo_gain[2];
static float echo_seen[8][2];           /* the line's last eight outputs, the oldest first by echo_seen_at */
static int echo_seen_at, echo_writes = 1;

/* A Gaussian of width 0.63 values (exp(-1.26 d^2)), its four weights at each
   fraction scaled to sum to 1. */
static void kernel_make(void)
{
    int f, k;

    for (f = 0; f < 256; f++) {
        float x = f / 256.0f, sum = 0;

        for (k = 0; k < 4; k++) {
            float dist = x - (float)(k - 1);

            kernel[f][k] = expf(-1.26f * dist * dist);
            sum += kernel[f][k];
        }
        for (k = 0; k < 4; k++)
            kernel[f][k] /= sum;
    }
    kernel_made = 1;
}

static int voice_ok(int v) { return v >= 0 && v < SYNTH_VOICES; }

void synth_key_on(int v, const SynthSample *sample)
{
    Voice *x;

    if (!voice_ok(v))
        return;
    x = &voice[v];
    x->sample = sample && sample->length ? sample : NULL;
    x->place = 0;
    x->level = x->env.kind == ENV_LEVEL ? x->env.level : 0;
    x->stage = x->sample || x->noise ? ATTACK : OFF;
}

void synth_key_off(int v)
{
    if (voice_ok(v) && voice[v].stage != OFF)
        voice[v].stage = RELEASE;
}

void synth_rate(int v, float rate)
{
    if (voice_ok(v))
        voice[v].rate = rate;
}

void synth_gain(int v, float left, float right)
{
    if (voice_ok(v)) {
        voice[v].gain[0] = left;
        voice[v].gain[1] = right;
    }
}

void synth_envelope(int v, const SynthEnvelope *e)
{
    if (voice_ok(v))
        voice[v].env = *e;
}

void synth_route(int v, int noise, int echo)
{
    if (voice_ok(v)) {
        voice[v].noise = noise != 0;
        voice[v].echo = echo != 0;
    }
}

int synth_playing(int v)
{
    return voice_ok(v) && voice[v].stage != OFF;
}

void synth_volume(float left, float right)
{
    main_gain[0] = left;
    main_gain[1] = right;
}

void synth_noise_hz(float hz)
{
    noise_hz = hz / SYNTH_HZ;
}

void synth_echo(uint32_t delay_frames, float feedback, float left, float right, const float taps[8])
{
    if (!delay_frames)
        delay_frames = 1;
    if (delay_frames > ECHO_MAX)
        delay_frames = ECHO_MAX;
    if (delay_frames != echo_length) {     /* a new length starts empty */
        echo_length = delay_frames;
        echo_at = 0;
        memset(echo_line, 0, sizeof echo_line);
        memset(echo_seen, 0, sizeof echo_seen);
    }
    echo_feedback = feedback;
    echo_gain[0] = left;
    echo_gain[1] = right;
    if (taps)
        memcpy(echo_taps, taps, sizeof echo_taps);
}

void synth_echo_writes(int on)
{
    echo_writes = on != 0;
}

void synth_silence(void)
{
    int v;

    for (v = 0; v < SYNTH_VOICES; v++)
        voice[v].stage = OFF;
    memset(echo_line, 0, sizeof echo_line);
    memset(echo_seen, 0, sizeof echo_seen);
}

/* The envelope a frame on. */
static void envelope_step(Voice *x)
{
    const SynthEnvelope *e = &x->env;
    float level = x->level;

    if (x->stage == RELEASE) {
        level -= RELEASE_STEP;
        if (level <= 0) {
            level = 0;
            x->stage = OFF;
        }
        x->level = level;
        return;
    }
    switch (e->kind) {
    case ENV_ADSR:
        if (x->stage == ATTACK) {
            level += e->rise;
            if (level >= 1) {
                level = 1;
                x->stage = DECAY;
            }
        } else if (x->stage == DECAY) {
            level *= e->fall;
            if (level < e->sustain)
                x->stage = SUSTAIN;
        } else {
            level *= e->hold_fall;
        }
        break;
    case ENV_LEVEL:
        level = e->level;
        break;
    case ENV_FALL_LINEAR:
        level -= e->step;
        break;
    case ENV_FALL_CURVED:
        level *= e->step;
        break;
    case ENV_RISE_LINEAR:
        level += e->step;
        break;
    case ENV_RISE_BENT:
        level += level < 0.75f ? e->step : e->step * 0.25f;
        break;
    }
    x->level = level < 0 ? 0 : level > 1 ? 1 : level;
}

/* The voice's value at its place, and the place moved on; 0 once a sample
   without a loop has ended. */
static float voice_value(Voice *x)
{
    const SynthSample *s = x->sample;
    uint32_t i;
    const float *w;
    const int16_t *p;
    float out;

    if (x->noise) {
        x->place += x->rate;
        return noise_value;
    }
    if (!s) {
        x->stage = OFF;
        return 0;
    }
    i = (uint32_t)x->place;
    w = kernel[(int)((x->place - i) * 256) & 255];
    p = s->pcm + i;
    out = (w[0] * p[-1] + w[1] * p[0] + w[2] * p[1] + w[3] * p[2]) * (1.0f / 32768);
    x->place += x->rate;
    if (x->place >= s->length) {
        if (s->loop < s->length) {
            double span = s->length - s->loop;

            while (x->place >= s->length)
                x->place -= span;
        } else {
            x->stage = OFF;
            x->level = 0;
        }
    }
    return out;
}

static void noise_step(void)
{
    noise_due += noise_hz;
    while (noise_due >= 1) {
        noise_due -= 1;
        noise_bits = (uint16_t)(((noise_bits >> 1) & 0x3FFF) | (((noise_bits ^ (noise_bits >> 1)) & 1) << 14));
    }
    noise_value = (float)((int16_t)(noise_bits << 1) >> 1) * (1.0f / 16384);
}

void synth_render(float *lr, uint32_t frames)
{
    uint32_t f;
    int v, k;

    if (!kernel_made)
        kernel_make();
    for (f = 0; f < frames; f++) {
        float mix[2] = { 0, 0 }, wet[2] = { 0, 0 }, heard[2];

        noise_step();
        for (v = 0; v < SYNTH_VOICES; v++) {
            Voice *x = &voice[v];
            float out;

            if (x->stage == OFF)
                continue;
            envelope_step(x);
            out = voice_value(x) * x->level;
            mix[0] += out * x->gain[0];
            mix[1] += out * x->gain[1];
            if (x->echo) {
                wet[0] += out * x->gain[0];
                wet[1] += out * x->gain[1];
            }
        }
        /* the echo: the line's oldest frame into the filter, the filter's
           output heard and fed back with the voices' new sound */
        echo_seen_at = (echo_seen_at + 1) & 7;
        echo_seen[echo_seen_at][0] = echo_line[echo_at][0];
        echo_seen[echo_seen_at][1] = echo_line[echo_at][1];
        for (k = 0; k < 2; k++) {
            float sum = 0;
            int t;

            for (t = 0; t < 8; t++)
                sum += echo_seen[(echo_seen_at + 1 + t) & 7][k] * echo_taps[t];
            heard[k] = sum;
            if (echo_writes) {
                float in = wet[k] + sum * echo_feedback;

                echo_line[echo_at][k] = in < -1 ? -1 : in > 1 ? 1 : in;
            }
        }
        if (++echo_at >= echo_length)
            echo_at = 0;
        lr[2 * f] += mix[0] * main_gain[0] + heard[0] * echo_gain[0];
        lr[2 * f + 1] += mix[1] * main_gain[1] + heard[1] * echo_gain[1];
    }
}
