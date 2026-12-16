/*
 * fx_rank.c: the Super FX code of asm/stuntracefx/race/fx_rank.asm, written from it by
 * the generator.
 *
 * fx_rank.asm: the Super FX ranks the cars into race positions.
 *
 * The cars' Super FX records are a list from the word at $70:262E, linked
 * through +$74. A car's rank goes to +$88 (1 = leading, 0 = not ranked
 * yet); it is ordered by laps (+$7A), then the last segment counted
 * (+$86), both higher first, then +$84, lower first.
 * C: src/stuntracefx/race/fx_rank.c.
 */

#include "fx/fx.h"

/*
 * @routine 04:CE1D FxRankCars
 * WHAT IT DOES: Ranks all the cars: clears every +$88, then FxRankNext once
 * per car with ranks 1, 2, 3, ...
 * HOW: Two walks of the list; the second keeps the walking car on the R10
 * stack across each call, as the return address is kept across the
 * routine. It runs under CACHE (the code cache only; nothing the C has to
 * do).
 * Entry: R10 = stack; R11 = return address. Exit: R0 = R8 = 0; R5 = 0;
 * with cars: R9 = their number + 1, R1-R7 from the last FxRankNext, R11 =
 * $CE54; S, Z from R10; the last RAM address R10.
 */
uint16_t FxRankCars(uint16_t candidate_car_in, uint16_t *stack)
{
    uint16_t cars;
    uint16_t rank;
    uint16_t cars_2;
    uint16_t next_car;
    uint16_t rank_car;
    uint16_t clear_car;
    uint16_t pulled_car;

    fx_spill(stack);
    cars = fx_work.cars;
    next_car = cars;
    if (cars == 0) {
    } else {
        for (;;) {
            clear_car = next_car;
            if (clear_car == 0) {
                break;
            } else {
                fx_rec(clear_car)->rank = 0;
                next_car = fx_rec(clear_car)->next_car;
                continue;
            }
        }
        cars_2 = fx_work.cars;
        rank = 1;
        for (;;) {
            rank_car = cars_2;
            if (rank_car == 0) {
                break;
            } else {
                candidate_car_in = FxRankNext(candidate_car_in, rank);
                pulled_car = rank_car;
                rank = (uint16_t)(rank + 1);
                cars_2 = fx_rec(pulled_car)->next_car;
                continue;
            }
        }
    }
    fx_unspill(stack);
    return candidate_car_in;
}


/*
 * @routine 04:CE65 FxRankNext
 * WHAT IT DOES: Gives rank R9 to the leading car not ranked yet (the first
 * car when none is).
 * HOW: A walk of the list keeping the best keys in R1-R3 (starting at -1,
 * 0, 0) and its car in R4; each unranked car's keys go to R5-R7 and are
 * compared in turn with CMP and the sign (BMI). A car on lap 0 has a
 * correction (its lap count lowered when +$86 - +$86 + 5 is negative,
 * which it never is: FxRankNextLapZero, 04:CEA5).
 * Entry: R9 = the rank; R11 = return address. Exit: R0 = the car + $88; R4
 * = the car; R1-R3 = its keys; R5-R7 = the last unranked car's keys; R8 =
 * 0; OV, S, CY, Z from the ADD of R0; the last RAM address the car + $88.
 */
uint16_t FxRankNext(uint16_t in_scratch_7, uint16_t rank)
{
    uint16_t cars;
    uint16_t laps;
    uint16_t rank_2;
    uint16_t car_ptr;
    uint16_t counted;
    uint16_t best_car;
    uint16_t best_laps;
    uint16_t counted_2;
    uint16_t best_to_go;
    uint16_t best_counted;
    uint16_t laps_vs_best;
    uint16_t counted_vs_best;
    uint16_t car_laps_adjusted;

    best_counted = 0;
    best_to_go = 0;
    best_laps = 0xFFFF;
    cars = fx_work.cars;
    best_car = cars;
    for (;;) {
        car_ptr = cars;
        if (car_ptr == 0) {
            break;
        } else {
            rank_2 = fx_rec(car_ptr)->rank;
            if (rank_2 != 0) {
            } else {
                laps = fx_rec(car_ptr)->laps;
                counted = fx_rec(car_ptr)->counted;
                in_scratch_7 = fx_rec(car_ptr)->to_go;
                car_laps_adjusted = laps;
                if (laps != 0) {
                } else {
                    counted_2 = fx_rec(car_ptr)->counted;
                    if (!((uint16_t)((uint16_t)(counted_2 - counted) + 5) & 0x8000)) {
                    } else {
                        car_laps_adjusted = (uint16_t)(car_laps_adjusted - 1);
                    }
                }
                laps_vs_best = (uint16_t)(car_laps_adjusted - best_laps);
                if (laps_vs_best & 0x8000) {
                } else {
                    if (laps_vs_best != 0) {
                        best_car = car_ptr;
                        best_laps = car_laps_adjusted;
                        best_counted = counted;
                        best_to_go = in_scratch_7;
                    } else {
                        counted_vs_best = (uint16_t)(counted - best_counted);
                        if (counted_vs_best & 0x8000) {
                        } else {
                            if (counted_vs_best != 0) {
                                best_car = car_ptr;
                                best_laps = car_laps_adjusted;
                                best_counted = counted;
                                best_to_go = in_scratch_7;
                            } else {
                                if (!((uint16_t)(in_scratch_7 - best_to_go) & 0x8000)) {
                                } else {
                                    best_car = car_ptr;
                                    best_laps = car_laps_adjusted;
                                    best_counted = counted;
                                    best_to_go = in_scratch_7;
                                }
                            }
                        }
                    }
                }
            }
            cars = fx_rec(car_ptr)->next_car;
            continue;
        }
    }
    fx_rec(best_car)->rank = rank;
    return in_scratch_7;
}


