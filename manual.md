# ghost tape fix

Stops an old tape from playing on the empty tracks of an imported tape. There is nothing to set.

## Before you install

Export the tapes you care about. The repair cannot be undone: sound without a clip is gone from the tape.

## What it fixes

- **New imports:** a tape folder you copy over MTP no longer keeps the sound of the tape that was there before.
- **Tapes you already have:** each one is repaired the first time you load it. Tracks without clips become silent.

A tape is repaired once, then again only after you copy a track or `tape.json` to it from a computer. Otherwise the pack leaves it alone: a take cut by a power loss stays, and so do your undo steps on a scratch tape.

The repair stays if you remove the pack.

## Good to know

- If you recorded over old sound before, up to about 0.4 seconds of it can remain on each side of the clip.
- If a tape's file is cut short, for example a `tape.json` copied halfway, the pack leaves the tape alone. Copy the whole file again, and the tape is repaired.
- To keep a cut take, don't copy anything to that tape from a computer: the next repair would take it out.
- Old sound already mixed into a clip stays in it.
