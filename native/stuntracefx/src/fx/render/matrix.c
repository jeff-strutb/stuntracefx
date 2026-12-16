/*
 * matrix.c: the Super FX's 3x3 matrices (asm/stuntracefx/render/matrix.asm).
 *
 * A matrix is nine signed words, row by row, in 1.15 fixed point: FMULT keeps the high word of a product and ROL
 * doubles it, so each product is (a * b) >> 15 (fx_fmul). The current one is FxWork's object_matrix ($00E4).
 */

#include "fx/fx.h"
#include "fx/math/fx_tables.h"

/*
 * @routine 01:972B FxMatrixTranspose
 * Transposes a matrix in place: elements 1 and 3, 2 and 6, 5 and 7 swapped.
 */
void FxMatrixTranspose(uint16_t *m)
{
    uint16_t t;

    t = m[1], m[1] = m[3], m[3] = t;
    t = m[2], m[2] = m[6], m[6] = t;
    t = m[5], m[5] = m[7], m[7] = t;
}

/*
 * @routine 01:978B FxMatrixApply
 * The row vector (x, y, z) times the current matrix, into out[0-2]: each a column's three products summed.
 */
void FxMatrixApply(uint16_t x, uint16_t y, uint16_t z, uint16_t *out)
{
    const uint16_t *m = fx_work.object_matrix;
    int c;

    for (c = 0; c < 3; c++)
        out[c] = (uint16_t)(fx_fmul(z, m[6 + c]) + fx_fmul(x, m[c]) + fx_fmul(y, m[3 + c]));
}

/*
 * @routine 01:975B FxMatrixApplyVectors
 * The three vectors at $0116, $011C and $0122 (FxWork's vectors) each times the current matrix, into out[0-8].
 */
void FxMatrixApplyVectors(uint16_t *out)
{
    int v;

    for (v = 0; v < 3; v++)
        FxMatrixApply(fx_work.vectors[3 * v], fx_work.vectors[3 * v + 1], fx_work.vectors[3 * v + 2], out + 3 * v);
}

/*
 * @routine 01:82CE FxMatrixRotateProgram
 * A program the S-CPU starts: the current matrix times the column vector ($0068, $002C, $002E), into the turned
 * vector at $0026-$002A.
 */
void FxMatrixRotateProgram(void)
{
    const uint16_t *m = fx_work.object_matrix;
    uint16_t x = fx_work.vector_x, y = fx_work.vector_y, z = fx_work.vector_z;
    int r;

    for (r = 0; r < 3; r++)
        fx_work.turned[r] = (uint16_t)(fx_fmul(z, m[3 * r + 2]) + fx_fmul(x, m[3 * r]) + fx_fmul(y, m[3 * r + 1]));
}

/*
 * @routine 01:8325 FxMatrixFromAnglesProgram
 * The program that builds the current matrix from the angles at $0020-$0024 (FxMatrixFromAngles01).
 */
void FxMatrixFromAnglesProgram(void)
{
    FxMatrixFromAngles01(fx_work.object_matrix);
}

/*
 * @routine 01:832F FxMatrixFromAngles01
 * The rotation matrix of the angles at $0020 (z), $0022 (x) and $0024 (y), into m: each sine from the word table at
 * $00:983E between its two neighbouring entries, each cosine the sine a quarter turn on. The rows are sx sy sz + cx cy,
 * sx cy sz - cx sy, sx cz; sy cz, cy cz, -sz; cx sy sz - sx cy, cx cy sz + sx sy, cx cz.
 */
void FxMatrixFromAngles01(uint16_t *m)
{
    uint16_t sz, cz, sx, cx, sy, cy, sx_cy, cx_cy, sx_sy, cx_sy;

    fx_romb(0);
    sz = fx_sine(fx_work.angles[0]);
    cz = fx_cosine(fx_work.angles[0]);
    sx = fx_sine(fx_work.angles[1]);
    cx = fx_cosine(fx_work.angles[1]);
    sy = fx_sine(fx_work.angles[2]);
    cy = fx_cosine(fx_work.angles[2]);
    sx_cy = fx_fmul(sx, cy);
    cx_cy = fx_fmul(cx, cy);
    sx_sy = fx_fmul(sx, sy);
    cx_sy = fx_fmul(cx, sy);
    m[0] = (uint16_t)(fx_fmul(sx_sy, sz) + cx_cy);
    m[1] = (uint16_t)(fx_fmul(sx_cy, sz) - cx_sy);
    m[2] = fx_fmul(sx, cz);
    m[3] = fx_fmul(sy, cz);
    m[4] = fx_fmul(cy, cz);
    m[5] = (uint16_t)-sz;
    m[6] = (uint16_t)(fx_fmul(cx_sy, sz) - sx_cy);
    m[7] = (uint16_t)(fx_fmul(cx_cy, sz) + sx_sy);
    m[8] = fx_fmul(cx, cz);
}
