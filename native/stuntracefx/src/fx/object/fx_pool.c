/*
 * fx_pool.c: the Super FX code of asm/stuntracefx/object/fx_pool.asm, written from it by
 * the generator.
 *
 * fx_pool.asm: the Super FX's two pools of record memory.
 *
 * Each pool is a chain of blocks: a block's first word links to the next
 * block (0 ends the chain), its second word is its size in bytes, negative
 * while the block is in use. The first pool's chain starts at the word at
 * $70:1098, the second's at $70:1D70 (the S-CPU's side: GsuRecordNew* in
 * object/fx_record.asm). Records in use sit on lists linked through +$0E,
 * with bit 0 of +$10 marking those still wanted.
 * C: src/stuntracefx/object/fx_pool.c.
 */

#include <string.h>
#include "fx/fx.h"

FxPool fx_pool;

/* a block's header words by its place; a place outside the pools (never one the chains reach) a word of nothing */
static uint16_t *pool_word(uint16_t *words, uint16_t block)
{
    static uint16_t none;
    int p = fx_pool_place(block);

    if (p >= 0)
        return &words[p];
    none = 0;
    return &none;
}

static uint16_t *pool_link(uint16_t block) { return pool_word(fx_pool.link, block); }
static uint16_t *pool_size(uint16_t block) { return pool_word(fx_pool.size, block); }

/* an entry for a record or contact taken at a place: the first not in use, cleared; entry 0 when all are */
static uint8_t pool_entry(uint8_t *used, int n)
{
    int i;

    for (i = 1; i < n; i++)
        if (!used[i]) {
            used[i] = 1;
            return (uint8_t)i;
        }
    return 0;
}

/* The pools as the chip's start leaves them: each one block, free, the whole pool */
void fx_pool_reset(void)
{
    memset(&fx_pool, 0, sizeof fx_pool);
    *pool_size(FX_POOL_FIRST) = 0x0CD8;
    *pool_size(FX_POOL_SECOND) = 0x05BE;
}

/* The pools as cleared RAM leaves them: no block at all */
void fx_pool_clear(void)
{
    memset(&fx_pool, 0, sizeof fx_pool);
}

void fx_save(FxSaved *s)
{
    s->far_list = fx_far_list;
    s->pool = fx_pool;
    s->work = fx_work;
}

void fx_restore(const FxSaved *s)
{
    fx_far_list = s->far_list;
    fx_pool = s->pool;
    fx_work = s->work;
}

/*
 * @routine 04:893A FxPoolTake
 * The record pool's first-fit allocator over the pools at $1098 and $1D70.
 */
/* A block of the pool whose first block is pool: first a free block of exactly the size wanted, else the end of the
   first one big enough (all of it, if what would be left is under 4 bytes). Its size says what it holds: the size
   negated for an exact or whole block, the size for a block cut from a bigger one. 0 when none is big enough. */
uint16_t fx_pool_block(uint16_t pool, uint16_t bytes)
{
    uint16_t block, size, spare;

    for (block = pool; block != 0; block = *pool_link(block))
        if (*pool_size(block) == bytes) {
            *pool_size(block) = (uint16_t)-bytes;
            return block;
        }
    for (block = pool; block != 0; block = *pool_link(block)) {
        size = *pool_size(block);
        spare = (uint16_t)(size - bytes);
        if (spare & 0x8000)
            continue;
        if ((uint16_t)(spare - 4) & 0x8000) {
            *pool_size(block) = (uint16_t)-size;
            return block;
        }
        *pool_size(block) = spare;
        *pool_size((uint16_t)(block + spare)) = bytes;
        return (uint16_t)(block + spare);
    }
    return 0;
}

/* A record from a pool: a block (fx_pool_block) and a cleared entry for it, its pool noted, put at the head of the
   list of all records, and flags1c's bit 2 set */
uint16_t FxPoolTake(uint16_t pool, uint16_t bytes)
{
    uint16_t record = fx_pool_block(pool, bytes), records;
    FxRecord *r;

    if (record == 0)
        return 0;
    fx_pool.record_at[fx_pool_place(record)] = pool_entry(fx_pool.record_used, FX_RECORDS);
    r = fx_rec(record);
    memset(r, 0, sizeof *r);
    r->pool = pool;
    records = fx_work.records;
    r->all_next = records;
    fx_work.records = record;
    if (records != 0)
        fx_rec(records)->all_prev = record;
    r->flags1c |= 4;
    return record;
}

/* A contact's block from the first pool, with an entry (FxContactNote fills it); 0 when none is free */
uint16_t FxContactTake(void)
{
    uint16_t contact = fx_pool_block(FX_POOL_FIRST, FX_CONTACT_BYTES);

    if (contact != 0)
        fx_pool.contact_at[fx_pool_place(contact)] = pool_entry(fx_pool.contact_used, FX_CONTACTS);
    return contact;
}

/* A block given back: a block on the chain (its size negative) is free where it is; one cut from another goes on
   the front of its pool's chain, after the pool's first block */
static void pool_give(uint16_t block, uint16_t pool)
{
    uint16_t size = *pool_size(block);

    if (size & 0x8000) {
        *pool_size(block) = (uint16_t)-size;
    } else {
        *pool_link(block) = *pool_link(pool);
        *pool_link(pool) = block;
    }
}


/*
 * @routine 04:888E FxPoolsMergeProgram
 * WHAT IT DOES: A program: FxPoolsMerge.
 * HOW: R10 = $0240 for the stack, then the call.
 * Entry: the S-CPU starts it. Exit: (at its STOP) as FxPoolsMerge; R10 =
 * $0240; R11 = $8896.
 */
void FxPoolsMergeProgram(void)
{

    FxPoolsMerge();
    return;
}


/*
 * @routine 04:8898 FxPoolsMerge
 * Merges neighbouring free blocks in both pools, the first pool's chain and then the second's: a free block whose
 * place plus size is the next block's, that one free too, takes the sum of the sizes and the next block's link. The
 * walk goes on from the block merged in, so a run of three free blocks merges only the first two in one pass.
 */
static void pool_merge(uint16_t block)
{
    uint16_t next, size;

    for (; (next = *pool_link(block)) != 0; block = next) {
        size = *pool_size(block);
        if ((size & 0x8000) || (uint16_t)(block + size) != next || (*pool_size(next) & 0x8000))
            continue;
        *pool_size(block) = (uint16_t)(size + *pool_size(next));
        *pool_link(block) = *pool_link(next);
    }
}

void FxPoolsMerge(void)
{
    pool_merge(FX_POOL_FIRST);
    pool_merge(FX_POOL_SECOND);
}


/*
 * @routine 04:A462 FxListSweep
 * WHAT IT DOES: Sweeps the list whose head is at +$18 of record R6: each
 * record with bit 0 of +$10 set stays and has the bit cleared; each with it
 * clear is unlinked and its memory given back. A block with a positive size
 * goes on the front of the first pool's chain ($1098); one with a negative
 * size has the size negated in place.
 * HOW: R2 follows the last record kept (0 before any), so an unlinked
 * record's successor goes to R2's +$0E or to the head. The successor is
 * pushed on the R10 stack around the freeing. The freeing first negates the
 * size into R7 (when negative), a value overwritten at once by $1098.
 * Entry: R6 = the record holding the list; R10 = stack; R11 = return
 * address. Exit: R8 = 0; with records: R0 = 0, R12 = 1, R2 = the last
 * record kept or 0, R9 and R7 from the last record seen; OV, S clear, Z
 * set; the last RAM address the last word read or written.
 */
FxListSweepResult FxListSweep(uint16_t record_holding, uint16_t prior_next_rec, uint16_t prior_keep_bit)
{
    uint16_t list;
    uint16_t next;
    uint16_t next_2;
    uint16_t flags10;
    uint16_t rec_ptr;
    uint16_t kept_rec;
    uint16_t next_rec;
    uint16_t keep_bit_copy;
    uint16_t kept_rec_copy;

    list = fx_rec(record_holding)->contacts;
    rec_ptr = list;
    if (list == 0) {
    } else {
        kept_rec = 0;
        for (;;) {
            flags10 = fx_contact(rec_ptr)->flags;
            keep_bit_copy = (flags10 & 1);
            prior_keep_bit = keep_bit_copy;
            if (keep_bit_copy == 0) {
                next = fx_contact(rec_ptr)->next;
                kept_rec_copy = kept_rec;
                kept_rec = kept_rec_copy;
                if (kept_rec_copy != 0) {
                    fx_contact(kept_rec)->next = next;
                } else {
                    fx_rec(record_holding)->contacts = next;
                }
                fx_pool.contact_used[fx_pool.contact_at[fx_pool_place(rec_ptr)]] = 0;
                pool_give(rec_ptr, FX_POOL_FIRST);
                prior_keep_bit = (uint16_t)(rec_ptr + 2);     /* the chip's R7, carried on */
                prior_next_rec = next;
                next_2 = prior_next_rec;
            } else {
                fx_contact(rec_ptr)->flags = (uint16_t)(flags10 & ~1);
                kept_rec = rec_ptr;
                next_2 = fx_contact(rec_ptr)->next;
            }
            next_rec = next_2;
            rec_ptr = next_rec;
            if (next_rec != 0) {
                continue;
            } else {
                break;
            }
        }
    }
    return (FxListSweepResult){prior_next_rec, prior_keep_bit};
}


/*
 * @routine 04:8B33 FxRecordNewPart
 * WHAT IT DOES: A program: a new $34-byte record from the first pool with
 * mass +$2A = $40, flags +$16 = 8 and mode +$1A = $0426; its address (or
 * 0) to $238E. The S-CPU side is GsuRecordNewFallingPart (object/fx_record.asm).
 * HOW: FxPoolTake with R10 = $0240, then three STWs through R2 and R0.
 * Entry: the S-CPU starts it. Exit: (at its STOP) R1 = the record; R0 = R1
 * + $1A; R2 = $0426; R11 = $8B41; OV, S, CY, Z from the last ADD; the last
 * RAM address R1 + $1A. No record: R1 = 0; Z set from R1.
 */
void FxRecordNewPart(void)
{
    uint16_t record;

    record = FxPoolTake(FX_POOL_FIRST, 0x0034);
    fx_work.record_arg = record;
    if (record == 0) {
    } else {
        fx_rec(record)->mass = 0x0040;
        fx_rec(record)->flags16 = 8;
        fx_rec(record)->mode = 0x0426;
    }
    return;
}


/*
 * @routine 04:8B64 FxRecordNewStill
 * WHAT IT DOES: A program: a new $2A-byte record from the second pool with
 * mode +$1A = $0422 and bits $0181 set in its flags +$16; it is counted at
 * $2482 and put at the head of the list at $2398 (the old head's +$26
 * pointing to it); its address (or 0) to $238E. The S-CPU side is
 * GsuRecordNewStill (object/fx_record.asm).
 * HOW: FxPoolTake with R10 = $0240; the count is LM, INC, SBK; the flags
 * an LDW, OR and STW.
 * Entry: the S-CPU starts it. Exit: (at its STOP) R1 = the record; R0 = R1
 * + $1A; R2 = $0422; R11 = $8B72; OV, S, CY, Z from the last ADD; the last
 * RAM address R1 + $1A. No record: R1 = 0; Z set from R1.
 */
void FxRecordNewStill(void)
{
    uint16_t record;
    uint16_t flags16;
    uint16_t list_422;
    uint16_t pool_fail_count;

    record = FxPoolTake(FX_POOL_SECOND, 0x002A);
    fx_work.record_arg = record;
    if (record == 0) {
    } else {
        pool_fail_count = fx_work.still_count;
        fx_work.still_count = (uint16_t)(pool_fail_count + 1);
        list_422 = fx_work.stills;
        if (list_422 == 0) {
        } else {
            fx_rec(list_422)->still_next = record;
        }
        fx_work.stills = record;
        flags16 = fx_rec(record)->flags16;
        fx_rec(record)->flags16 = (0x0181 | flags16);
        fx_rec(record)->mode = 0x0422;
    }
    return;
}


/*
 * @routine 04:8C0A FxRecordNewSolid
 * WHAT IT DOES: A program: as FxRecordNewPart with mode $0424. The S-CPU
 * side is GsuRecordNewFalling (object/fx_record.asm).
 * HOW: As FxRecordNewPart.
 * Entry: the S-CPU starts it. Exit: (at its STOP) as FxRecordNewPart; R2 =
 * $0424; R11 = $8C18.
 */
void FxRecordNewSolid(void)
{
    uint16_t record;

    record = FxPoolTake(FX_POOL_FIRST, 0x0034);
    fx_work.record_arg = record;
    if (record == 0) {
    } else {
        fx_rec(record)->mass = 0x0040;
        fx_rec(record)->flags16 = 8;
        fx_rec(record)->mode = 0x0424;
    }
    return;
}


/*
 * @routine 04:8C6C FxRecordNewCamera
 * WHAT IT DOES: A program: a new $34-byte record from the first pool with
 * flags +$16 = $20 and mode +$1A = $042E, its mass left as the pool had
 * it; its address (or 0) to $238E. The S-CPU side is GsuRecordNewCamera
 * (object/fx_record.asm), the record of a replay camera's follower.
 * HOW: FxPoolTake with R10 = $0240, then two STWs through R2 and R0.
 * Entry: the S-CPU starts it. Exit: (at its STOP) R1 = the record; R0 = R1
 * + $1A; R2 = $042E; R11 = $8C7A; OV, S, CY, Z from the last ADD; the last
 * RAM address R1 + $1A. No record: R1 = 0; Z set from R1.
 */
void FxRecordNewCamera(void)
{
    uint16_t record;

    record = FxPoolTake(FX_POOL_FIRST, 0x0034);
    fx_work.record_arg = record;
    if (record == 0) {
    } else {
        fx_rec(record)->flags16 = 0x0020;
        fx_rec(record)->mode = 0x042E;
    }
    return;
}


/*
 * @routine 04:8C95 FxRecordNewTrigger
 * WHAT IT DOES: A program: as FxRecordNewPart with mass 0, flags $20 and
 * mode $042D. The S-CPU side is GsuRecordNewTrigger (object/fx_record.asm).
 * HOW: As FxRecordNewPart.
 * Entry: the S-CPU starts it. Exit: (at its STOP) as FxRecordNewPart; R2 =
 * $042D; R11 = $8CA3.
 */
void FxRecordNewTrigger(void)
{
    uint16_t record;

    record = FxPoolTake(FX_POOL_FIRST, 0x0034);
    fx_work.record_arg = record;
    if (record == 0) {
    } else {
        fx_rec(record)->mass = 0;
        fx_rec(record)->flags16 = 0x0020;
        fx_rec(record)->mode = 0x042D;
    }
    return;
}


/*
 * @routine 04:8A08 FxObjectFree
 * WHAT IT DOES: Frees Super FX object R1: sweeps its list when its word
 * +$18 is set (FxListClearBit0, FxListSweep), frees its children when bit
 * 1 of +$16 is set (FxObjectFreeChildren), takes it out of the used list
 * (previous +$06, next +$04; the head at $2332), then, when its word +$02
 * is negative, negates it, otherwise pushes the object on the free list
 * its +$08 points at (+$00 = the old first).
 * HOW: The return address (and R8 around the sweep) on the R10 stack.
 * Two compares of +$08 with $1098 and $1D70 branch to the next
 * instruction either way. The children are not freed in the traces so
 * far.
 * Entry: R1 = the object; R10 = stack; R11 = return address. Exit: R1 as
 * on entry; R2 = the object + 2 (R3 = +$08) or, negated, the object + 2
 * with R0 its new +$02; CY from the $1D70 compare; S, Z from R10; the
 * last RAM address R10.
 */
FxObjectFreeResult FxObjectFree(uint16_t object, uint16_t in_scratch_4, uint16_t in_scratch_7, uint16_t in_scratch_9)
{
    uint16_t list;
    uint16_t pool;
    uint16_t flags16;
    uint16_t all_next;
    uint16_t all_prev;

    list = fx_rec(object)->contacts;
    if (list == 0) {
    } else {
        FxListClearBit0(object);
        { FxListSweepResult r_ = FxListSweep(object, in_scratch_7, in_scratch_9); in_scratch_7 = r_.last_next_rec; in_scratch_9 = r_.last_size_addr; };
    }
    flags16 = fx_rec(object)->flags16;
    if ((flags16 & 2) == 0) {
    } else {
        { FxObjectFreeChildrenResult r_ = FxObjectFreeChildren(object, in_scratch_7, in_scratch_9); in_scratch_4 = r_.last_child_ptr; in_scratch_7 = r_.last_swept_record_out; in_scratch_9 = r_.last_swept_value_out; };
    }
    all_prev = fx_rec(object)->all_prev;
    all_next = fx_rec(object)->all_next;
    if (all_prev == 0) {
        fx_work.records = all_next;
    } else {
        fx_rec(all_prev)->all_next = all_next;
    }
    if (all_next == 0) {
    } else {
        fx_rec(all_next)->all_prev = all_prev;
    }
    pool = fx_rec(object)->pool;
    fx_pool.record_used[fx_pool.record_at[fx_pool_place(object)]] = 0;
    pool_give(object, pool);
    return (FxObjectFreeResult){in_scratch_4, in_scratch_7, in_scratch_9};
}


/*
 * @routine 04:8AA2 FxObjectFreeChildren
 * WHAT IT DOES: Frees each Super FX object linked from object R1's +$3E
 * (through each one's +$34) with FxObjectFree, which frees their own
 * children in turn.
 * HOW: The next link is read before each free; the return address and R1
 * are kept on the R10 stack. Not reached in the traces so far.
 * Entry: R1 = the object; R10 = stack; R11 = return address. Exit: R1 as
 * on entry; R4 = 0; R11 = $8AC2 when any was freed; S, Z from R10; the
 * last RAM address R10.
 */
FxObjectFreeChildrenResult FxObjectFreeChildren(uint16_t object, uint16_t last_swept_record, uint16_t last_swept_value)
{
    uint16_t child_ptr;
    uint16_t next_child_ptr;
    uint16_t children_result;

    children_result = fx_rec(object)->parts;
    for (;;) {
        child_ptr = children_result;
        if (child_ptr == 0) {
            break;
        } else {
            next_child_ptr = fx_rec(child_ptr)->part_next;
            { FxObjectFreeResult r_ = FxObjectFree(child_ptr, next_child_ptr, last_swept_record, last_swept_value); children_result = r_.children_result; last_swept_record = r_.sweep_result_7; last_swept_value = r_.sweep_result_9; };
            continue;
        }
    }
    return (FxObjectFreeChildrenResult){child_ptr, last_swept_record, last_swept_value};
}


#ifdef FX_CHECK_RECORDS
#include <stdio.h>
#include <stdlib.h>
void fx_check_record(uint16_t h, const char *file, int line)
{
    if (fx_pool_place(h) < 0) {
        fprintf(stderr, "record %04X at %s:%d\n", h, file, line);
        abort();
    }
}
#endif
