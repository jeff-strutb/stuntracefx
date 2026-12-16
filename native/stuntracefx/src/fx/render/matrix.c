/*
 * matrix.c: the Super FX code of asm/stuntracefx/render/matrix.asm, written from it by
 * the generator.
 *
 * matrix.asm: 3x3 matrices of signed words in Super FX RAM, nine elements
 * row by row, in 1.15 fixed point (FMULT keeps the high word of the
 * product and ROL doubles it, so each product is (a * b) >> 15). The
 * current one is at $00E4: rows at $E4, $EA, $F0.
 * C: src/stuntracefx/render/matrix.c.
 */

#include "fx/fx.h"
#include "fx/math/fx_tables.h"

/*
 * @routine 01:972B FxMatrixTranspose
 * WHAT IT DOES: Transposes the 3x3 matrix at R9 in place.
 * HOW: Swaps the three pairs across the diagonal: elements 1 and 3, then
 * 2 and 6 together with 5 and 7, loading each with LDW and storing them
 * back crossed with STW, R9 stepping between them.
 * Entry: R9 = the matrix; R11 = return address. Exit: R9 = the matrix + 4
 * (element 2); R1 = the old element 5, R2 = the old element 7, R3 = the
 * old element 6; the last RAM address R9; OV, S, CY, Z from the last SUB #6.
 * *old5, *old7, *old6 = those three, as the registers keep them.
 */
void FxMatrixTranspose(uint16_t matrix)
{
    uint16_t element;
    uint16_t element_2;
    uint16_t element_3;
    uint16_t element_4;
    uint16_t element_5;
    uint16_t element_6;
    uint16_t ptr_plus_2;
    uint16_t ptr_plus_4;
    uint16_t ptr_plus_6;
    uint16_t ptr_plus_10;
    uint16_t ptr_plus_12;
    uint16_t ptr_plus_14;
    uint16_t ptr_plus_2_again;
    uint16_t ptr_plus_10_again;

    ptr_plus_2 = (uint16_t)(matrix + 2);
    element = fx_ldw(ptr_plus_2);
    ptr_plus_4 = (uint16_t)(ptr_plus_2 + 2);
    element_2 = fx_ldw(ptr_plus_4);
    ptr_plus_6 = (uint16_t)(ptr_plus_4 + 2);
    element_3 = fx_ldw(ptr_plus_6);
    fx_stw(ptr_plus_6, element);
    ptr_plus_2_again = (uint16_t)(ptr_plus_6 - 4);
    fx_stw(ptr_plus_2_again, element_3);
    ptr_plus_10 = (uint16_t)(ptr_plus_2_again + 8);
    element_4 = fx_ldw(ptr_plus_10);
    ptr_plus_12 = (uint16_t)(ptr_plus_10 + 2);
    element_5 = fx_ldw(ptr_plus_12);
    fx_stw(ptr_plus_12, element_2);
    ptr_plus_14 = (uint16_t)(ptr_plus_12 + 2);
    element_6 = fx_ldw(ptr_plus_14);
    fx_stw(ptr_plus_14, element_4);
    ptr_plus_10_again = (uint16_t)(ptr_plus_14 - 4);
    fx_stw(ptr_plus_10_again, element_6);
    fx_stw((uint16_t)(ptr_plus_10_again - 6), element_5);
    return;
}


/*
 * @routine 01:978B FxMatrixApply
 * WHAT IT DOES: Multiplies the row vector (R1, R2, R3) by the current
 * matrix and stores the three results as words at R9.
 * HOW: CACHE; for each column, three FMULTs by the column's elements (LMS
 * into R6), each doubled by ROL, summed in R5 then R0 and stored with STW;
 * R9 steps 2 after each.
 * Entry: R1, R2, R3 = the vector, R9 = where to store; R11 = return
 * address. Exit: R9 = R9 + 6; R0 = the last result, R5 = its first two
 * terms, R6 = the matrix's last element; the last RAM address the last
 * result's; OV and CY from the last ADD R5, S and Z from R9.
 * Returns the last result; *partial and *m22 = R5 and R6 as left.
 */
uint16_t FxMatrixApply(uint16_t vector_x, uint16_t vector_y, uint16_t vector_z, uint16_t where_store)
{
    uint32_t col0_x_prod;
    uint32_t col0_y_prod;
    uint32_t col0_z_prod;
    uint32_t col1_x_prod;
    uint32_t col1_y_prod;
    uint32_t col1_z_prod;
    uint32_t col2_x_prod;
    uint32_t col2_y_prod;
    uint32_t col2_z_prod;
    uint16_t matrix_elem_0;
    uint16_t col1_store_ptr;
    uint16_t col2_store_ptr;
    uint16_t object_matrix_1;
    uint16_t object_matrix_2;
    uint16_t object_matrix_3;
    uint16_t object_matrix_4;
    uint16_t object_matrix_5;
    uint16_t object_matrix_6;
    uint16_t object_matrix_7;
    uint16_t object_matrix_8;

    matrix_elem_0 = fx_work.object_matrix[0];
    col0_x_prod = (uint32_t)((int32_t)(int16_t)vector_x * (int16_t)matrix_elem_0);
    object_matrix_3 = fx_work.object_matrix[3];
    col0_y_prod = (uint32_t)((int32_t)(int16_t)vector_y * (int16_t)object_matrix_3);
    object_matrix_6 = fx_work.object_matrix[6];
    col0_z_prod = (uint32_t)((int32_t)(int16_t)vector_z * (int16_t)object_matrix_6);
    fx_stw(where_store, (uint16_t)((uint16_t)((uint16_t)((uint16_t)(col0_z_prod >> 16) << 1 | (int)(col0_z_prod >> 15 & 1)) + (uint16_t)((uint16_t)(col0_x_prod >> 16) << 1 | (int)(col0_x_prod >> 15 & 1))) + (uint16_t)((uint16_t)(col0_y_prod >> 16) << 1 | (int)(col0_y_prod >> 15 & 1))));
    col1_store_ptr = (uint16_t)(where_store + 2);
    object_matrix_1 = fx_work.object_matrix[1];
    col1_x_prod = (uint32_t)((int32_t)(int16_t)vector_x * (int16_t)object_matrix_1);
    object_matrix_4 = fx_work.object_matrix[4];
    col1_y_prod = (uint32_t)((int32_t)(int16_t)vector_y * (int16_t)object_matrix_4);
    object_matrix_7 = fx_work.object_matrix[7];
    col1_z_prod = (uint32_t)((int32_t)(int16_t)vector_z * (int16_t)object_matrix_7);
    fx_stw(col1_store_ptr, (uint16_t)((uint16_t)((uint16_t)((uint16_t)(col1_z_prod >> 16) << 1 | (int)(col1_z_prod >> 15 & 1)) + (uint16_t)((uint16_t)(col1_x_prod >> 16) << 1 | (int)(col1_x_prod >> 15 & 1))) + (uint16_t)((uint16_t)(col1_y_prod >> 16) << 1 | (int)(col1_y_prod >> 15 & 1))));
    col2_store_ptr = (uint16_t)(col1_store_ptr + 2);
    object_matrix_2 = fx_work.object_matrix[2];
    col2_x_prod = (uint32_t)((int32_t)(int16_t)vector_x * (int16_t)object_matrix_2);
    object_matrix_5 = fx_work.object_matrix[5];
    col2_y_prod = (uint32_t)((int32_t)(int16_t)vector_y * (int16_t)object_matrix_5);
    object_matrix_8 = fx_work.object_matrix[8];
    col2_z_prod = (uint32_t)((int32_t)(int16_t)vector_z * (int16_t)object_matrix_8);
    fx_stw(col2_store_ptr, (uint16_t)((uint16_t)((uint16_t)((uint16_t)(col2_z_prod >> 16) << 1 | (int)(col2_z_prod >> 15 & 1)) + (uint16_t)((uint16_t)(col2_x_prod >> 16) << 1 | (int)(col2_x_prod >> 15 & 1))) + (uint16_t)((uint16_t)(col2_y_prod >> 16) << 1 | (int)(col2_y_prod >> 15 & 1))));
    return (uint16_t)((uint16_t)(col2_store_ptr + 1) + 1);
}


/*
 * @routine 01:975B FxMatrixApplyVectors
 * WHAT IT DOES: Multiplies the three vectors at $0116, $011C and $0122 by
 * the current matrix, storing the nine results as words from R9 on.
 * HOW: Keeps R11 in R8, then for each vector loads it into R1, R2, R3 with
 * LMS and calls FxMatrixApply, which steps R9; restores R11 and returns.
 * Entry: R9 = where to store; R11 = return address. Exit: R9 = R9 + 18;
 * R1, R2, R3 = the third vector; R8 = R11; R0, R5, R6, the last RAM address
 * and the flags as the last FxMatrixApply leaves them.
 */
void FxMatrixApplyVectors(uint16_t where_store, uint16_t return_address)
{
    uint16_t vectors;
    uint16_t vector_x;
    uint16_t vector_z;
    uint16_t model_118;
    uint16_t model_11e;
    uint16_t model_124;
    uint16_t vector_x_2;
    uint16_t vector_z_2;
    uint16_t vector_z_3;
    uint16_t next_store_ptr;
    uint16_t next_store_ptr_2;

    vectors = fx_work.vectors[0];
    model_118 = fx_work.vectors[1];
    vector_z = fx_work.vectors[2];
    next_store_ptr = FxMatrixApply(vectors, model_118, vector_z, where_store);
    vector_x = fx_work.vectors[3];
    model_11e = fx_work.vectors[4];
    vector_z_2 = fx_work.vectors[5];
    next_store_ptr_2 = FxMatrixApply(vector_x, model_11e, vector_z_2, next_store_ptr);
    vector_x_2 = fx_work.vectors[6];
    model_124 = fx_work.vectors[7];
    vector_z_3 = fx_work.vectors[8];
    FxMatrixApply(vector_x_2, model_124, vector_z_3, next_store_ptr_2);
    return;
}


/*
 * @routine 01:82CE FxMatrixRotateProgram
 * WHAT IT DOES: A program the S-CPU starts: multiplies the current matrix
 * by the column vector ($0068, $002C, $002E) and stores the result at
 * $0026, $0028, $002A.
 * HOW: CACHE; loads the vector into R1, R2, R3 with LMS; for each row, three
 * FMULTs by the row's elements, each doubled by ROL, summed in R5 then R0
 * and stored with SMS. Then STOP.
 * Entry: started by the S-CPU. Exit: (at the STOP) R1, R2, R3 = the
 * vector; R0 = the last result, R5 = its first two terms, R6 = the
 * matrix's last element; the last RAM address $002A; OV, S, CY, Z from the
 * last ADD R5.
 * Returns the last result; *partial and *m22 = R5 and R6 as left.
 */
FxMatrixRotateProgramResult FxMatrixRotateProgram(void)
{
    uint16_t r_t_19;
    uint16_t r_t_22;
    uint32_t x_by_m0;
    uint32_t x_by_m3;
    uint32_t x_by_m6;
    uint32_t y_by_m1;
    uint32_t y_by_m4;
    uint32_t y_by_m7;
    uint32_t z_by_m2;
    uint32_t z_by_m5;
    uint32_t z_by_m8;
    uint16_t matrix_0;
    uint16_t vector_x;
    uint16_t vector_y;
    uint16_t vector_z;
    uint16_t object_matrix_1;
    uint16_t object_matrix_2;
    uint16_t object_matrix_3;
    uint16_t object_matrix_4;
    uint16_t object_matrix_5;
    uint16_t object_matrix_6;
    uint16_t object_matrix_7;
    uint16_t object_matrix_8;

    vector_x = fx_work.vector_x;
    vector_y = fx_work.vector_y;
    vector_z = fx_work.vector_z;
    matrix_0 = fx_work.object_matrix[0];
    x_by_m0 = (uint32_t)((int32_t)(int16_t)vector_x * (int16_t)matrix_0);
    object_matrix_1 = fx_work.object_matrix[1];
    y_by_m1 = (uint32_t)((int32_t)(int16_t)vector_y * (int16_t)object_matrix_1);
    object_matrix_2 = fx_work.object_matrix[2];
    z_by_m2 = (uint32_t)((int32_t)(int16_t)vector_z * (int16_t)object_matrix_2);
    fx_work.turned[0] = (uint16_t)((uint16_t)((uint16_t)((uint16_t)(z_by_m2 >> 16) << 1 | (int)(z_by_m2 >> 15 & 1)) + (uint16_t)((uint16_t)(x_by_m0 >> 16) << 1 | (int)(x_by_m0 >> 15 & 1))) + (uint16_t)((uint16_t)(y_by_m1 >> 16) << 1 | (int)(y_by_m1 >> 15 & 1)));
    object_matrix_3 = fx_work.object_matrix[3];
    x_by_m3 = (uint32_t)((int32_t)(int16_t)vector_x * (int16_t)object_matrix_3);
    object_matrix_4 = fx_work.object_matrix[4];
    y_by_m4 = (uint32_t)((int32_t)(int16_t)vector_y * (int16_t)object_matrix_4);
    object_matrix_5 = fx_work.object_matrix[5];
    z_by_m5 = (uint32_t)((int32_t)(int16_t)vector_z * (int16_t)object_matrix_5);
    fx_work.turned[1] = (uint16_t)((uint16_t)((uint16_t)((uint16_t)(z_by_m5 >> 16) << 1 | (int)(z_by_m5 >> 15 & 1)) + (uint16_t)((uint16_t)(x_by_m3 >> 16) << 1 | (int)(x_by_m3 >> 15 & 1))) + (uint16_t)((uint16_t)(y_by_m4 >> 16) << 1 | (int)(y_by_m4 >> 15 & 1)));
    object_matrix_6 = fx_work.object_matrix[6];
    x_by_m6 = (uint32_t)((int32_t)(int16_t)vector_x * (int16_t)object_matrix_6);
    object_matrix_7 = fx_work.object_matrix[7];
    y_by_m7 = (uint32_t)((int32_t)(int16_t)vector_y * (int16_t)object_matrix_7);
    r_t_19 = (uint16_t)((uint16_t)((uint16_t)(x_by_m6 >> 16) << 1 | (int)(x_by_m6 >> 15 & 1)) + (uint16_t)((uint16_t)(y_by_m7 >> 16) << 1 | (int)(y_by_m7 >> 15 & 1)));
    object_matrix_8 = fx_work.object_matrix[8];
    z_by_m8 = (uint32_t)((int32_t)(int16_t)vector_z * (int16_t)object_matrix_8);
    r_t_22 = (uint16_t)((uint16_t)((uint16_t)(z_by_m8 >> 16) << 1 | (int)(z_by_m8 >> 15 & 1)) + r_t_19);
    fx_work.turned[2] = r_t_22;
    return (FxMatrixRotateProgramResult){r_t_22, vector_x, vector_y, vector_z, r_t_19, object_matrix_8};
}


/*
 * @routine 01:8325 FxMatrixFromAnglesProgram
 * WHAT IT DOES: The Super FX program that builds the rotation matrix for the
 * angles at $0020-$0024 into $00E4 (FxMatrixFromAngles01).
 * HOW: R9 = $00E4, the call, then STOP.
 * Entry: started by the S-CPU. Exit: (at the STOP) as FxMatrixFromAngles01,
 * R9 = $00F4, R11 = $832D.
 */
FxMatrixFromAnglesProgramResult FxMatrixFromAnglesProgram(void)
{
    uint16_t where_store_out;

    { FxMatrixFromAngles01Result r_ = FxMatrixFromAngles01(0x00E4); where_store_out = r_.where_store_out; };
    return (FxMatrixFromAnglesProgramResult){where_store_out, 0x832D};
}


/*
 * @routine 01:832F FxMatrixFromAngles01
 * WHAT IT DOES: Builds the rotation matrix for the three angles at $0020
 * (Z), $0022 (X) and $0024 (Y) and stores its nine words at R9.
 * HOW: Sets the RAM and ROM banks to 0. Each sine comes from the table at
 * $00:983E: the angle's high byte picks two neighbouring words (GETB,
 * GETBH), and the low byte << 7 times their difference (FMULT, ROL) is
 * added to the first; each cosine is the sine of the angle + $4000. With
 * products (a * b) >> 15 (FMULT, ROL) the rows are: sx sy sz + cx cy,
 * sx cy sz - cx sy, sx cz; sy cz, cy cz, -sz; cx sy sz - sx cy,
 * cx cy sz + sx sy, cx cz.
 * Entry: R9 = where to store; R11 = return address. Exit: R9 = R9 + 16;
 * R12, R8 = sin and cos of Z; R4, R3 = of X; R7, R5 = of Y; R1 = sx cy,
 * R2 = cx cy, R13 = sx sy, R14 = cx sy; R6 = cos Z; R0 = the last element;
 * the RAM and ROM banks 0; the last RAM address the last element's; CY,
 * S, Z from its ROL; OV from the ADD R13 of the element before.
 * R14 and the ROM buffer move as on the Super FX.
 */
FxMatrixFromAngles01Result FxMatrixFromAngles01(uint16_t where_store)
{
    uint16_t cos_x;
    uint16_t cos_y;
    uint16_t cos_z;
    uint16_t sin_x;
    uint16_t sin_y;
    uint16_t sin_z;
    uint16_t r_t_89;
    uint16_t angle_x;
    uint16_t angle_y;
    uint16_t angle_z;
    uint16_t cosx_cosy;
    uint16_t cosx_siny;
    uint16_t sinx_cosy;
    uint16_t sinx_siny;
    uint16_t matrix_ptr_1;
    uint16_t matrix_ptr_2;
    uint16_t matrix_ptr_3;
    uint16_t matrix_ptr_4;
    uint16_t matrix_ptr_5;
    uint16_t matrix_ptr_6;
    uint16_t matrix_ptr_7;
    uint32_t cosx_cosy_prod;
    uint32_t cosx_cosz_prod;
    uint32_t cosx_siny_prod;
    uint32_t cosy_cosz_prod;
    uint32_t sinx_cosy_prod;
    uint32_t sinx_cosz_prod;
    uint32_t sinx_siny_prod;
    uint32_t siny_cosz_prod;
    uint32_t sinxy_sinz_prod;
    uint32_t cosxcosy_sinz_prod;
    uint32_t cosxsiny_sinz_prod;
    uint32_t sinxcosy_sinz_prod;

    fx_romb(0);
    angle_z = fx_work.angles[0];
    sin_z = fx_sine(angle_z);
    cos_z = fx_cosine(angle_z);
    angle_x = fx_work.angles[1];
    sin_x = fx_sine(angle_x);
    cos_x = fx_cosine(angle_x);
    angle_y = fx_work.angles[2];
    sin_y = fx_sine(angle_y);
    cos_y = fx_cosine(angle_y);
    sinx_cosy_prod = (uint32_t)((int32_t)(int16_t)sin_x * (int16_t)cos_y);
    sinx_cosy = (uint16_t)((uint16_t)(sinx_cosy_prod >> 16) << 1 | (int)(sinx_cosy_prod >> 15 & 1));
    cosx_cosy_prod = (uint32_t)((int32_t)(int16_t)cos_x * (int16_t)cos_y);
    cosx_cosy = (uint16_t)((uint16_t)(cosx_cosy_prod >> 16) << 1 | (int)(cosx_cosy_prod >> 15 & 1));
    sinx_siny_prod = (uint32_t)((int32_t)(int16_t)sin_x * (int16_t)sin_y);
    sinx_siny = (uint16_t)((uint16_t)(sinx_siny_prod >> 16) << 1 | (int)(sinx_siny_prod >> 15 & 1));
    cosx_siny_prod = (uint32_t)((int32_t)(int16_t)cos_x * (int16_t)sin_y);
    cosx_siny = (uint16_t)((uint16_t)(cosx_siny_prod >> 16) << 1 | (int)(cosx_siny_prod >> 15 & 1));
    sinxy_sinz_prod = (uint32_t)((int32_t)(int16_t)sinx_siny * (int16_t)sin_z);
    fx_stw(where_store, (uint16_t)((uint16_t)((uint16_t)(sinxy_sinz_prod >> 16) << 1 | (int)(sinxy_sinz_prod >> 15 & 1)) + cosx_cosy));
    matrix_ptr_1 = (uint16_t)(where_store + 2);
    sinxcosy_sinz_prod = (uint32_t)((int32_t)(int16_t)sinx_cosy * (int16_t)sin_z);
    fx_stw(matrix_ptr_1, (uint16_t)((uint16_t)((uint16_t)(sinxcosy_sinz_prod >> 16) << 1 | (int)(sinxcosy_sinz_prod >> 15 & 1)) - cosx_siny));
    matrix_ptr_2 = (uint16_t)(matrix_ptr_1 + 2);
    sinx_cosz_prod = (uint32_t)((int32_t)(int16_t)sin_x * (int16_t)cos_z);
    fx_stw(matrix_ptr_2, (uint16_t)((uint16_t)(sinx_cosz_prod >> 16) << 1 | (int)(sinx_cosz_prod >> 15 & 1)));
    matrix_ptr_3 = (uint16_t)(matrix_ptr_2 + 2);
    siny_cosz_prod = (uint32_t)((int32_t)(int16_t)sin_y * (int16_t)cos_z);
    fx_stw(matrix_ptr_3, (uint16_t)((uint16_t)(siny_cosz_prod >> 16) << 1 | (int)(siny_cosz_prod >> 15 & 1)));
    matrix_ptr_4 = (uint16_t)(matrix_ptr_3 + 2);
    cosy_cosz_prod = (uint32_t)((int32_t)(int16_t)cos_y * (int16_t)cos_z);
    fx_stw(matrix_ptr_4, (uint16_t)((uint16_t)(cosy_cosz_prod >> 16) << 1 | (int)(cosy_cosz_prod >> 15 & 1)));
    matrix_ptr_5 = (uint16_t)(matrix_ptr_4 + 2);
    fx_stw(matrix_ptr_5, (uint16_t)((uint16_t)~sin_z + 1));
    matrix_ptr_6 = (uint16_t)(matrix_ptr_5 + 2);
    cosxsiny_sinz_prod = (uint32_t)((int32_t)(int16_t)cosx_siny * (int16_t)sin_z);
    fx_stw(matrix_ptr_6, (uint16_t)((uint16_t)((uint16_t)(cosxsiny_sinz_prod >> 16) << 1 | (int)(cosxsiny_sinz_prod >> 15 & 1)) - sinx_cosy));
    matrix_ptr_7 = (uint16_t)(matrix_ptr_6 + 2);
    cosxcosy_sinz_prod = (uint32_t)((int32_t)(int16_t)cosx_cosy * (int16_t)sin_z);
    fx_stw(matrix_ptr_7, (uint16_t)((uint16_t)((uint16_t)(cosxcosy_sinz_prod >> 16) << 1 | (int)(cosxcosy_sinz_prod >> 15 & 1)) + sinx_siny));
    r_t_89 = (uint16_t)(matrix_ptr_7 + 2);
    cosx_cosz_prod = (uint32_t)((int32_t)(int16_t)cos_x * (int16_t)cos_z);
    fx_stw(r_t_89, (uint16_t)((uint16_t)(cosx_cosz_prod >> 16) << 1 | (int)(cosx_cosz_prod >> 15 & 1)));
    return (FxMatrixFromAngles01Result){sin_y, r_t_89};
}


