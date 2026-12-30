# ghost tape fix

An [open-field](https://github.com/LaP0573/open-field) pack for the OP-1 Field (OS 1.7.3). It stops an old tape from playing on the empty tracks of a tape you imported, and repairs the tapes that already have the problem.

<img src="picture.png" alt="A cassette that is also a ghost, with a check mark" width="300">

## The problem

You import a tape over MTP. One of its tracks is empty on the screen, yet it plays sound: a tape that was in the same place before, sometimes deleted long ago. Lifts, drops and exports can take that sound along.

The OP-1 Field keeps two lists for each tape: the clips you see, and a map of the pieces of storage to play. The sound follows the map only. An import can leave old entries in it, in two ways:

1. **A new tape folder** keeps the map of the tape that was there before. Only the tracks you send replace their part of it.
2. **An empty track**, sent as an empty WAV, removes the clip but not the sound under it.

## What the pack does

- **When a tape folder is made over MTP**, its map starts empty, as with the unit's own NEW.
- **The first time a tape is loaded**, at start or from the list, the parts of the map that no clip reaches are taken out. The pack then marks the tape as repaired and leaves it alone.
- **When a computer writes to a tape** (a track or `tape.json`), the mark goes, and the next load repairs the tape again. Reading from it changes nothing.

The repair is saved with the tape: it stays if you remove the pack.

## Install

The pack needs open-field's base pack (`base.pack`).

1. **Export the tapes you care about first.** The repair cannot be undone: sound without a clip is gone from the tape.
2. Copy [`out/ghost tape fix.pack`](out/ghost%20tape%20fix.pack) into `packs/`, in disk mode.
3. Restart the unit.

There is nothing to set. If the unit does not start, hold `Help` at boot to disable all packs, then delete the file.

## Good to know

- The map works in pieces of 0.37 seconds. If you recorded over old sound before you installed the pack, up to about 0.4 seconds of it can remain on each side of the clip.
- Old sound already mixed into a clip stays in it.
- If the tape's file is cut short (a damaged disk, half a `tape.json` copied from a computer), the pack changes nothing and does not mark the tape. Until the whole file is back, the OS can leave the tape out of its list, with or without the pack. Send the whole file again: the tape is then repaired as usual. The same goes for a `tape.json` without `tape_type`.
- If the tape's file has no list of clips, or has a clip the OS refuses, the pack leaves the map as it is, and marks the tape.
- A take cut by a freeze or a power loss has sound but no clip. On a repaired tape the pack leaves it there, and it plays as without the pack. It is taken out if a computer then writes to that tape, or if it was already there before the tape's first repair.
- After a repair, a lift's undo works as usual, also with `scratch tape`.

## State

**Version 3, 30 December 2026.** Works on one OP-1 Field: a `tape.json` cut short, then sent whole again. Tried there with version 2: an import with empty tracks, a take cut by switching the unit off, and an undo after a trip to `scratch tape`. In the [op1emu](https://github.com/atticusmas/op1emu) emulator:

| Case | Without the pack | With the pack |
|---|---|---|
| One track sent to a new folder, in a place used before | tracks 2 to 4 keep the old tape | tracks 2 to 4 are empty |
| Empty WAV sent over a recorded track of a repaired tape | the clip goes, the sound stays | both go |
| `tape.json` sent to a repaired tape, itself with the mark | old sound stays | old sound goes |
| Take cut while recording, then a restart | the take plays | the take plays |
| Lift, `scratch tape` and back, undo | the clip is back | the clip is back |
| Half a `tape.json` sent, then the whole file | nothing is lost, old sound stays | nothing is lost, old sound goes |
| Tape file cut at seven other points, then the whole file | nothing is lost, old sound stays | nothing is lost, old sound goes |
| Files only read from a repaired tape | nothing changes | nothing changes |

Imports also tested with `8 tracks`, `op-1 tape`, `scratch tape`, `tape recall`, `tape automation`, `tape operations`, `tape tricks`, `tape mixdowns`, `mtp mode fix` and `disk mode fix` installed together. Not tested: old sound on tracks 5 to 8 of `8 tracks`, and `vtape`.

## How it works

The pack changes four places of OS 1.7.3:

| Address | Role |
|---|---|
| `0x8d4eeca0` | End of the load of a tape's clips. If the tape's document has `tape_type`, which the OS writes after the clips, and no mark, each piece of the map that no clip reaches, with a margin of 1,024 frames for the fades, is taken out by the OS's own function (`0x8fc22750`), with the tape's lock held. The tape is then marked: `"ghost_tape_fix": 1` in its `tapeNN.json` |
| `0x8fcbbefc` | A tape folder is made over MTP. The OS asks for the new tape's files (`0x8d4fb720`) without emptying the map; the pack asks for an empty one |
| `0x8fcad9f8` | A track is opened for writing over MTP. The pack sets the tape's mark to 0 |
| `0x8fcbb820` | The file object of a `tape.json` is made for MTP. The pack gives it a close of its own, which sets the mark to 0 in a file just sent |

The recorded audio itself is not written to. Its storage becomes free for new recordings.

## Build

In an open-field checkout with the open-xy toolchain, copy `examples/ghost-tape-fix/` into its `examples/`, then:

```bash
python3 -I tools/table_build.py --all \
    --profile examples/ghost-tape-fix/profile.json
python3 -I tools/pack_build.py card \
    --recipe examples/ghost-tape-fix/recipe.json \
    --out examples/ghost-tape-fix/ghost_tape_fix_card.s
python3 -I tools/pack_build.py build3 \
    --recipe examples/ghost-tape-fix/recipe.json \
    --profile profiles/op1f-1.7.3.json \
    --out "out/ghost tape fix.pack"
```

Built with open-field commit `f5b478f` and open-xy commit `f10f6bd`.

No firmware binary is in this repository.

## License

MIT, see [LICENSE](LICENSE). By Reverdy-Carrasco, on top of [open-field](https://github.com/LaP0573/open-field).
