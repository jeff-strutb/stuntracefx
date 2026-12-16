/*
 * fx_course.c: the Super FX code of asm/stuntracefx/race/fx_course.asm, written from it by
 * the generator.
 *
 * fx_course.asm: the Super FX's reads of the course's segment table and the
 * lap count it keeps from them.
 *
 * The table is the course's track table (fx_work.track_table, data/
 * object_tables.h's TrackTable): a point and a fourth word for each segment,
 * numbered from 1. A car's record holds its current segment at +$58, the
 * last segment it was counted through at +$86, and its laps at +$7A.
 * C: src/stuntracefx/race/fx_course.c.
 */

#include "data/object_tables.h"
#include "data/race_tables.h"
#include "fx/fx.h"

/*
 * @routine 04:C378 FxRecordHeadingAhead
 * WHAT IT DOES: The bearing (FxBearingTo) from record R8 to the segment
 * after the one nearest it (FxCourseNearest, FxCourseNextEntry): R0 = the
 * negated angle.
 * HOW: The position into R1-R3, then the three calls in a row; the return
 * address is kept on the R10 stack.
 * Entry: R8 = the record; R10 = stack; R11 = return address. Exit: as
 * FxBearingTo leaves them (R11 = $C39D when it did not divide); S, Z from
 * R10; the last RAM address R10.
 */
FxRecordHeadingAheadResult FxRecordHeadingAhead(uint16_t stale_entry_number, uint16_t stale_entry_ptr, uint16_t nearest_number, uint16_t record, uint16_t nearest_dist_x)
{
    uint16_t y;
    uint16_t angle;
    uint16_t half_x;
    uint16_t point_z;
    uint16_t words_1;
    uint16_t words_3;
    uint16_t number_1;
    uint16_t number_2;
    uint16_t rom_at_2;
    uint16_t last_dist_sum;
    uint16_t swap_mark_out;
    uint16_t angle_sign_xor_2;

    half_x = fx_rec(record)->pos_x;
    y = fx_rec(record)->pos_y;
    point_z = fx_rec(record)->pos_z;
    { FxCourseNearestResult r_ = FxCourseNearest(half_x, y, point_z, stale_entry_number, stale_entry_ptr, nearest_number, nearest_dist_x); number_1 = r_.number_1; number_2 = r_.number_2; last_dist_sum = r_.last_dist_sum; rom_at_2 = r_.rom_at; };
    { FxCourseNextEntryResult r_ = FxCourseNextEntry(number_1, record); words_1 = r_.words_1; words_3 = r_.words_3; };
    { FxBearingToResult r_ = FxBearingTo(words_1, words_3, number_1, record); angle = r_.angle; angle_sign_xor_2 = r_.angle_sign_xor; swap_mark_out = r_.swap_mark_out; };
    return (FxRecordHeadingAheadResult){angle, angle_sign_xor_2, swap_mark_out, number_2, last_dist_sum, rom_at_2};
}


/*
 * @routine 04:C3B5 FxRecordSegment
 * WHAT IT DOES: FxCourseNearest for record R8's position.
 * HOW: The position (+$1E, +$20, +$22) into R1-R3, then the call; the
 * return address is kept on the R10 stack.
 * Entry: R8 = the record; R10 = stack; R11 = return address. Exit: as
 * FxCourseNearest; R11 = $C3D0; S, Z from R10; the last RAM address R10.
 */
FxRecordSegmentResult FxRecordSegment(uint16_t entry_scratch_a, uint16_t entry_scratch_b, uint16_t prev_best_number, uint16_t record, uint16_t prev_dist_sum)
{
    uint16_t y;
    uint16_t count;
    uint16_t entry;
    uint16_t half_x;
    uint16_t point_z;
    uint16_t number_1;
    uint16_t rom_at_2;
    uint16_t last_dist_sum_2;

    half_x = fx_rec(record)->pos_x;
    y = fx_rec(record)->pos_y;
    point_z = fx_rec(record)->pos_z;
    { FxCourseNearestResult r_ = FxCourseNearest(half_x, y, point_z, entry_scratch_a, entry_scratch_b, prev_best_number, prev_dist_sum); number_1 = r_.number_1; count = r_.count; entry = r_.entry; last_dist_sum_2 = r_.last_dist_sum; rom_at_2 = r_.rom_at; };
    return (FxRecordSegmentResult){number_1, count, entry, last_dist_sum_2, rom_at_2};
}


/*
 * @routine 04:CC06 FxCourseNearest
 * WHAT IT DOES: Finds the track table's segment nearest the point (x, y, z)
 * by |dx| + 4|dy| + |dz|: its number (from 1, given as `entry` too) and its
 * z. An entry whose sums overflow is passed over. With no entries, or none
 * near enough, number 0.
 */
FxCourseNearestResult FxCourseNearest(uint16_t point_x, uint16_t point_y, uint16_t point_z, uint16_t prev_entry_count, uint16_t prev_entry_ptr, uint16_t prev_best_number, uint16_t prev_dist_sum)
{
    const TrackTable *table = track_table(fx_work.track_table);
    uint16_t best_sum = 0x7FFF, best_number = 0, n;

    if (!table->count)
        return (FxCourseNearestResult){0, point_z, prev_entry_count, prev_entry_ptr, prev_best_number, prev_dist_sum, 0};
    for (n = 1; n <= table->count; n++) {
        const TrackPoint *e = &table->point[n - 1];
        uint16_t dx = (uint16_t)(e->x - point_x), dy = (uint16_t)(e->y - point_y), dz = (uint16_t)(e->z - point_z);
        uint16_t abs_dy_x4, total;

        /* the sum |dx| + 4|dy| + |dz|, an entry skipped where a difference or the sum overflows */
        if ((e->x ^ point_x) & (e->x ^ dx) & 0x8000)
            continue;
        if (dx & 0x8000)
            dx = (uint16_t)-dx;
        if (dy & 0x8000)
            dy = (uint16_t)-dy;
        abs_dy_x4 = (uint16_t)(4 * dy);
        prev_dist_sum = (uint16_t)(dx + abs_dy_x4);
        if (~(dx ^ abs_dy_x4) & (abs_dy_x4 ^ prev_dist_sum) & 0x8000)
            continue;
        if ((e->z ^ point_z) & (e->z ^ dz) & 0x8000)
            continue;
        if (dz & 0x8000)
            dz = (uint16_t)-dz;
        total = (uint16_t)(dz + prev_dist_sum);
        if (~(dz ^ prev_dist_sum) & (prev_dist_sum ^ total) & 0x8000)
            continue;
        if (total < best_sum) {
            best_sum = total;
            best_number = n;
        }
    }
    return (FxCourseNearestResult){best_number, track_point(fx_work.track_table, best_number).z, table->count,
                                   best_number, best_number, prev_dist_sum, 0};
}


/*
 * @routine 04:CCA4 FxCourseNextEntry
 * WHAT IT DOES: Steps the car on one segment from segment `number` (from
 * the last to the first): the new number and its words. A car going the
 * wrong way (bit 1 of +$70) steps back instead (FxCoursePrevEntry).
 */
FxCourseNextEntryResult FxCourseNextEntry(uint16_t number, uint16_t car_record)
{
    uint16_t next;
    TrackPoint e;

    if (fx_rec(car_record)->direction & 2) {
        FxCoursePrevEntryResult r = FxCoursePrevEntry(number);

        return (FxCourseNextEntryResult){r.number_1, r.words_1, r.words_3, r.words_4};
    }
    next = number == track_table(fx_work.track_table)->count ? 1 : (uint16_t)(number + 1);
    e = track_point(fx_work.track_table, next);
    return (FxCourseNextEntryResult){next, e.x, e.z, e.word4};
}


/*
 * @routine 04:CD05 FxCoursePrevEntry
 * WHAT IT DOES: Steps back one segment from segment `number` (from the
 * first to the last): the new number and its words.
 */
FxCoursePrevEntryResult FxCoursePrevEntry(uint16_t number)
{
    uint16_t prev = number > 1 ? (uint16_t)(number - 1) : track_table(fx_work.track_table)->count;
    TrackPoint e = track_point(fx_work.track_table, prev);

    return (FxCoursePrevEntryResult){prev, e.x, e.z, e.word4};
}


/*
 * @routine 04:CD56 FxCourseEntryRead
 * WHAT IT DOES: The four words of the track table's segment `number`.
 */
FxCourseEntryReadResult FxCourseEntryRead(uint16_t number)
{
    TrackPoint e = track_point(fx_work.track_table, number);

    return (FxCourseEntryReadResult){e.x, e.y, e.z, e.word4};
}


/*
 * @routine 04:CDCA FxLapSegment
 * WHAT IT DOES: Counts car R8 through its current segment: when +$58 has
 * moved on from +$86 by 1 to 4 segments, or has wrapped from the last
 * segment (+$86 = the table's count) to a lower one, +$86 takes it; when
 * the segment counted is 1, the lap count +$7A goes up by one.
 */
FxLapSegmentResult FxLapSegment(uint16_t car_record, uint16_t rom_at)
{
    uint16_t segment = fx_rec(car_record)->segment;
    uint16_t counted = fx_rec(car_record)->counted;
    uint16_t advance = (uint16_t)(segment - counted);

    if (segment != counted && fx_work.track_table &&
        (!(advance & 0x8000) ? ((uint16_t)(advance - 5) & 0x8000) != 0
                             : counted == track_table(fx_work.track_table)->count)) {
        fx_rec(car_record)->counted = segment;
        if (segment == 1)
            fx_rec(car_record)->laps++;
    }
    return (FxLapSegmentResult){segment, rom_at};
}


/*
 * @routine 04:CED6 FxCourseNextDistance
 * WHAT IT DOES: Finds the segment after entry R0 for car R8 (FxCourseNextEntry) and returns how far the car is from it: R0 = |car x
 * (+$1E) - R1| / 4 + |car z (+$22) - R3| / 4.
 * HOW: The return address is kept on the R10 stack; each difference is made
 * positive with NOT and INC and halved twice with DIV2.
 * Entry: R0 = entry; R8 = the car's record; R10 = stack; R11 = return
 * address. Exit: R0 = the distance; R4 = the x part; R1-R3, R5, R6 as
 * FxCourseNextEntry leaves them; R11 = $CEE4; OV, CY from the final add; S,
 * Z from R10; the last RAM address R10.
 */
FxCourseNextDistanceResult FxCourseNextDistance(uint16_t entry, uint16_t car_record, uint16_t rom_at)
{
    uint16_t car_z;
    uint16_t dx_abs;
    uint16_t dz_abs;
    uint16_t half_x;
    uint16_t next;
    uint16_t words_1;
    uint16_t words_3;
    uint16_t dx_signed;
    uint16_t dz_signed;
    uint16_t dx_abs_quarter;

    { FxCourseNextEntryResult r_ = FxCourseNextEntry(entry, car_record); words_1 = r_.words_1; words_3 = r_.words_3; next = r_.number_1; };
    half_x = fx_rec(car_record)->pos_x;
    dx_signed = (uint16_t)(half_x - words_1);
    dx_abs = dx_signed;
    if (!(dx_signed & 0x8000)) {
    } else {
        dx_abs = (uint16_t)((uint16_t)~dx_abs + 1);
    }
    dx_abs_quarter = fx_div2(fx_div2(dx_abs));
    car_z = fx_rec(car_record)->pos_z;
    dz_signed = (uint16_t)(car_z - words_3);
    dz_abs = dz_signed;
    if (!(dz_signed & 0x8000)) {
    } else {
        dz_abs = (uint16_t)((uint16_t)~dz_abs + 1);
    }
    return (FxCourseNextDistanceResult){(uint16_t)(fx_div2(fx_div2(dz_abs)) + dx_abs_quarter), dx_abs_quarter, next, rom_at};
}


/*
 * @routine 04:C595 FxCarCatchUp
 * WHAT IT DOES: The rubber band for car R8: picks a pair of words from the
 * table for $26F4 (at $04:C4D1, pointing into bank 4) by how far the car
 * is ahead of the player (+$88 against the player's, $2476). The car's
 * count +$72 goes up by one; when it reaches the first word (or wraps
 * from $FFFF to 0) it restarts at 0 and the car is moved on to its next
 * segment entry (FxCourseNextEntry, into +$58) and put
 * there (FxCarPlaceOnSegment).
 * Then its position +$1E/+$20/+$22 gets its velocity +$2E/+$30/+$32
 * times the second word (FMULT) added, and every object linked from +$3E
 * (through +$34) is put at the same position.
 * HOW: ROM bank 4 for the GETBs; the second word is kept on the R10 stack
 * with the return address. The 0 entry jump is not reached in the traces
 * so far.
 * Entry: R8 = the car's record; R10 = stack; R11 = return address. Exit:
 * R1-R3 the new position; R6 = 0 (the end of the links); R14 past the
 * pair; S, Z from R10; the last RAM address R10.
 */
FxCarCatchUpResult FxCarCatchUp(uint16_t prior_word4, uint16_t entry, uint16_t segment_scratch_a, uint16_t car_record, uint16_t segment_scratch_b)
{
    CatchUp catch_up;
    uint16_t y;
    uint16_t rank;
    uint16_t car_z;
    uint16_t parts;
    uint16_t half_x;
    uint16_t rank_2;
    uint16_t segment;
    uint16_t number_1;
    uint16_t words_4_2;
    uint16_t rom_at_out = 0;
    uint16_t velocity_x;
    uint16_t velocity_y;
    uint16_t velocity_z;
    uint16_t catchup_count;
    uint16_t player_record;
    uint16_t restart_limit;
    uint16_t position_scale;
    uint16_t linked_part_ptr;
    uint16_t next_catchup_count;
    uint16_t restored_position_scale;

    player_record = fx_work.player1;
    rank = fx_rec(player_record)->rank;
    rank_2 = fx_rec(car_record)->rank;
    catch_up = race_catch_up((uint8_t)fx_work.drive_level, (uint16_t)(rank_2 - rank));
    restart_limit = catch_up.restart_limit;
    position_scale = catch_up.position_scale;
    catchup_count = fx_rec(car_record)->catch_up;
    next_catchup_count = (uint16_t)(catchup_count + 1);
    fx_rec(car_record)->catch_up = next_catchup_count;
    if (next_catchup_count == 0) {
        segment = fx_rec(car_record)->segment;
        if (segment != 0) {
            { FxCourseNextEntryResult r_ = FxCourseNextEntry(segment, car_record); number_1 = r_.number_1; words_4_2 = r_.words_4; };
            fx_rec(car_record)->segment = number_1;
            { FxCarPlaceOnSegmentResult r_ = FxCarPlaceOnSegment(words_4_2, number_1, segment_scratch_a, car_record, segment_scratch_b, rom_at_out); prior_word4 = r_.angle_sign_xor; entry = r_.swap_mark_out; segment_scratch_a = r_.last_next_rec; segment_scratch_b = r_.last_size_addr; rom_at_out = r_.rom_at_out; };
        } else {
        }
    } else {
        if (!((uint16_t)(next_catchup_count - restart_limit) & 0x8000)) {
            fx_rec(car_record)->catch_up = 0;
            segment = fx_rec(car_record)->segment;
            if (segment != 0) {
                { FxCourseNextEntryResult r_ = FxCourseNextEntry(segment, car_record); number_1 = r_.number_1; words_4_2 = r_.words_4; };
                fx_rec(car_record)->segment = number_1;
                { FxCarPlaceOnSegmentResult r_ = FxCarPlaceOnSegment(words_4_2, number_1, segment_scratch_a, car_record, segment_scratch_b, rom_at_out); prior_word4 = r_.angle_sign_xor; entry = r_.swap_mark_out; segment_scratch_a = r_.last_next_rec; segment_scratch_b = r_.last_size_addr; rom_at_out = r_.rom_at_out; };
            } else {
            }
        } else {
        }
    }
    restored_position_scale = position_scale;
    velocity_x = fx_rec(car_record)->vel_x;
    half_x = fx_rec(car_record)->pos_x;
    fx_rec(car_record)->pos_x = (uint16_t)((uint16_t)((uint32_t)((int32_t)(int16_t)velocity_x * (int16_t)restored_position_scale) >> 16) + half_x);
    velocity_y = fx_rec(car_record)->vel_y;
    y = fx_rec(car_record)->pos_y;
    fx_rec(car_record)->pos_y = (uint16_t)((uint16_t)((uint32_t)((int32_t)(int16_t)velocity_y * (int16_t)restored_position_scale) >> 16) + y);
    velocity_z = fx_rec(car_record)->vel_z;
    car_z = fx_rec(car_record)->pos_z;
    fx_rec(car_record)->pos_z = (uint16_t)((uint16_t)((uint32_t)((int32_t)(int16_t)velocity_z * (int16_t)restored_position_scale) >> 16) + car_z);
    parts = fx_rec(car_record)->parts;
    for (;;) {
        linked_part_ptr = parts;
        if (linked_part_ptr == 0) {
            break;
        } else {
            fx_rec(linked_part_ptr)->pos_x = half_x;
            fx_rec(linked_part_ptr)->pos_y = y;
            fx_rec(linked_part_ptr)->pos_z = car_z;
            parts = fx_rec(linked_part_ptr)->part_next;
            continue;
        }
    }
    return (FxCarCatchUpResult){prior_word4, entry, segment_scratch_a, segment_scratch_b, rom_at_out};
}


/*
 * @routine 04:C65A FxCarPlaceOnSegment
 * WHAT IT DOES: Puts car R8 back on its segment entry +$58 (unless that is
 * 0): reads the entry (FxCourseEntryRead), keeps its
 * point at $26F6/$26F8/$26FA with y lowered by $A0, sets the car's
 * velocity +$2E/+$30/+$32 to point minus position (+$1E/+$20/+$22), clears
 * +$26, +$28, +$36, +$34 and +$38, steps to the next entry
 * (FxCourseNextEntry) and turns the car to face it (FxBearingTo into
 * +$24); then, for each object linked from +$3E (through +$34) and for
 * the car itself, when its word +$18 is set, FxListClearBit0 and
 * FxListSweep.
 * HOW: The return address, the entry number and R8 are kept on the R10
 * stack. The 0 entry exit and the sweep inside the loop are not reached in
 * the traces so far.
 * Entry: R8 = the car's record; R10 = stack; R11 = return address. Exit:
 * R8 restored; R6 = the car; R11 = $C726 or as before the last sweep; S, Z
 * from R10; the last RAM address R10.
 */
FxCarPlaceOnSegmentResult FxCarPlaceOnSegment(uint16_t prior_word4, uint16_t swap_mark, uint16_t in_scratch_7, uint16_t car_record, uint16_t in_scratch_9, uint16_t rom_at)
{
    uint16_t y;
    uint16_t list;
    uint16_t angle;
    uint16_t car_z;
    uint16_t parts;
    uint16_t half_x;
    uint16_t list_2;
    uint16_t number;
    uint16_t next;
    uint16_t segment;
    uint16_t words_1;
    uint16_t words_2;
    uint16_t words_3;
    uint16_t car_vel_z;
    uint16_t words_1_2;
    uint16_t words_3_2;
    uint16_t part_record;
    uint16_t record_holding;
    uint16_t entry_point_y_lowered;

    segment = fx_rec(car_record)->segment;
    if (segment != 0) {
        { FxCourseEntryReadResult r_ = FxCourseEntryRead(segment); words_1 = r_.words_1; words_2 = r_.words_2; words_3 = r_.words_3; };
        entry_point_y_lowered = (uint16_t)(words_2 - 0x00A0);
        fx_work.turned_point[0] = words_1;
        fx_work.turned_point[1] = entry_point_y_lowered;
        fx_work.turned_point[2] = words_3;
        half_x = fx_rec(car_record)->pos_x;
        fx_rec(car_record)->vel_x = (uint16_t)((uint16_t)~(uint16_t)(half_x - words_1) + 1);
        y = fx_rec(car_record)->pos_y;
        fx_rec(car_record)->vel_y = (uint16_t)((uint16_t)~(uint16_t)(y - entry_point_y_lowered) + 1);
        car_z = fx_rec(car_record)->pos_z;
        car_vel_z = (uint16_t)((uint16_t)~(uint16_t)(car_z - words_3) + 1);
        fx_rec(car_record)->vel_z = car_vel_z;
        fx_rec(car_record)->pitch = 0;
        fx_rec(car_record)->roll = 0;
        fx_rec(car_record)->part_world_x = 0;
        fx_rec(car_record)->heading_rate = 0;
        fx_rec(car_record)->roll_rate = 0;
        number = segment;
        { FxCourseNextEntryResult r_ = FxCourseNextEntry(number, car_record); words_1_2 = r_.words_1; words_3_2 = r_.words_3; next = r_.number_1; };
        { FxBearingToResult r_ = FxBearingTo(words_1_2, words_3_2, next, car_record); angle = r_.angle; prior_word4 = r_.angle_sign_xor; swap_mark = r_.swap_mark_out; };
        fx_rec(car_record)->heading = angle;
        parts = fx_rec(car_record)->parts;
        for (;;) {
            part_record = parts;
            if (part_record == 0) {
                break;
            } else {
                list = fx_rec(part_record)->contacts;
                if (list == 0) {
                } else {
                    FxListClearBit0(part_record);
                    { FxListSweepResult r_ = FxListSweep(part_record, in_scratch_7, in_scratch_9); in_scratch_7 = r_.last_next_rec; in_scratch_9 = r_.last_size_addr; };
                }
                parts = fx_rec(part_record)->part_next;
                continue;
            }
        }
        record_holding = car_record;
        list_2 = fx_rec(record_holding)->contacts;
        if (list_2 == 0) {
        } else {
            FxListClearBit0(record_holding);
            { FxListSweepResult r_ = FxListSweep(record_holding, in_scratch_7, in_scratch_9); in_scratch_7 = r_.last_next_rec; in_scratch_9 = r_.last_size_addr; };
        }
    } else {
    }
    return (FxCarPlaceOnSegmentResult){prior_word4, swap_mark, in_scratch_7, in_scratch_9, rom_at};
}


/*
 * @routine 04:C72F FxCarVelocityFromSegment
 * WHAT IT DOES: Takes the saved R11 back off the R10 stack and, unless
 * car R8's word +$58 (its entry) is 0, sets the car's velocity
 * +$2E/+$30/+$32 to a vector along its heading +$24 whose length is
 * twice word 4 of the entry (FxCourseEntryRead)
 * times the course's drive factor (race_drive_factor; FMULT). It
 * aims a fallen car along the course.
 * HOW: Entered by LINK from 04:C451 (FxCarFollowCourse), but it never
 * returns to that R11: it pulls the R11 04:C3D5 saved and returns
 * through the word under it, two levels up, into its caller's caller.
 * Its C is the physics program's from here, to that return (the jump
 * with the R10 stack two words below its entry, where the checks end
 * such a call too). FxAngleVector makes the vector.
 * Entry: R8 = the car's record; R10 = stack (FxCarFollowCourse's saved
 * R11 on top of the return address).
 * Exit: R11 = $C76D (or the saved R11 for a 0 entry); R1-R3 the vector;
 * R10 two words below its entry; S, Z from R10; the last RAM address
 * R10.
 */
FxCarVelocityFromSegmentResult FxCarVelocityFromSegment(uint16_t in_scratch_4, uint16_t in_scratch_5, uint16_t car_record, uint16_t rom_at)
{
    uint16_t pitch;
    uint16_t segment;
    uint16_t words_4;
    uint16_t vector_x;
    uint16_t vector_y;
    uint16_t vector_z;
    uint16_t drive_factor;
    uint16_t course_followed_2;

    segment = fx_rec(car_record)->segment;
    course_followed_2 = segment;
    if (segment != 0) {
        in_scratch_5 = segment;
        { FxCourseEntryReadResult r_ = FxCourseEntryRead(segment); words_4 = r_.words_4; };
        drive_factor = race_drive_factor((uint8_t)fx_work.drive_level);
        in_scratch_4 = (uint16_t)((uint32_t)((int32_t)(int16_t)(uint16_t)(words_4 + words_4) * (int16_t)drive_factor) >> 16);
        pitch = fx_rec(car_record)->heading;
        { FxVec3 v = FxAngleVector(pitch, (int16_t)in_scratch_4); vector_x = (uint16_t)v.x; vector_y = (uint16_t)v.y; vector_z = (uint16_t)v.z; };
        fx_rec(car_record)->vel_x = vector_x;
        fx_rec(car_record)->vel_y = vector_y;
        fx_rec(car_record)->vel_z = vector_z;
        course_followed_2 = (uint16_t)(car_record + offsetof(FxRecord, vel_z));     /* the chip's R1, carried on */
    } else {
    }
    return (FxCarVelocityFromSegmentResult){course_followed_2, in_scratch_4, in_scratch_5, rom_at};
}

