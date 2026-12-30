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
- **When a tape is loaded**, at start or from the list, the parts of the map that no clip reaches are taken out. Tapes that already have the problem are repaired the first time you load them.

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
- If the tape's file has no list of clips, or has a clip the OS refuses, the pack leaves the map as it is.
- If the unit loses power before a new recording's clip is saved, the recording has no clip and is taken out at the next load.

## State

**Version 1, 30 December 2026.** Works on one OP-1 Field. In the [op1emu](https://github.com/atticusmas/op1emu) emulator:

| Case | Without the pack | With the pack |
|---|---|---|
| One track sent to a new folder, in a place used before | tracks 2 to 4 keep the old tape | tracks 2 to 4 are empty |
| Empty WAV sent over a recorded track | the clip goes, the sound stays | both go |
| Clips removed by hand from `tape.json` | the sound plays | silence |
| Drop with OVERDUB (`tape operations`) over old sound | old sound mixed in | only the clip below is mixed in |
| New recording, then a restart | not tested | clip and sound unchanged |

Also tested with `8 tracks`, `tape recall`, `tape operations` and `tape tricks` installed. Not tested: old sound on tracks 5 to 8 of `8 tracks`, and `vtape`.

## How it works

The pack changes two calls of OS 1.7.3:

| Address | Role |
|---|---|
| `0x8d4eeca0` | End of the load of a tape's clips. Each piece of the map that no clip reaches, with a margin of 1,024 frames for the fades, is taken out by the OS's own function (`0x8fc22750`), with the tape's lock held |
| `0x8fcbbefc` | A tape folder is made over MTP. The OS asks for the new tape's files (`0x8d4fb720`) without emptying the map; the pack asks for an empty one |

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

Built with open-field commit `f30430a` and open-xy commit `f10f6bd`.

No firmware binary is in this repository.

## License

MIT, see [LICENSE](LICENSE). By Reverdy-Carrasco, on top of [open-field](https://github.com/LaP0573/open-field).
