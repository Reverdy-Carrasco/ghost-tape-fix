/* ghost tape fix: the place that needs a register by hand, and the room of a trampoline. No instruction of the firmware
 * is in this file. */
.text
.align 2
.global ghost_tape_fix_track_here               /* the disk mode opens a track to write: R0 the bytes, P5 its file object */
.type ghost_tape_fix_track_here, STT_FUNC
ghost_tape_fix_track_here:
    R1 = [P5 + 0x80];                           /* the tape's place */
    P1.H = ghost_tape_fix_track;
    P1.L = ghost_tape_fix_track;
    JUMP (P1);
.size ghost_tape_fix_track_here, .-ghost_tape_fix_track_here

/* The first instructions of the maker of a tape.json's file object, put here by the loader. */
.section .bss
.balign 4
.global ghost_tape_fix_json_stock
ghost_tape_fix_json_stock: .space 16
