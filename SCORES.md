# Making scores with pfsynth

Choose an editor for the kind of music you want to make. All three editors save editable song files and can export audio in the browser.

| Music | Editor | Editable file |
|---|---|---|
| String quartet, bowing and dynamics | [SQTracker](https://olaugh.github.io/pfsynth/sqtracker/) | `.sqt` text |
| Guitars, bass, drums and orchestral parts | [PFRock](https://olaugh.github.io/pfsynth/riffs/) | `.rock` JSON |
| Synths, drum machines and patterns | [PFTracker](https://olaugh.github.io/pfsynth/pftracker/) | `.pft` text |

The [piano](https://olaugh.github.io/pfsynth/) page opens MIDI. The [guitar](https://olaugh.github.io/pfsynth/guitar/) page opens MusicXML, MIDI and its own [JSON format](docs/guitar/FORMAT.md). The [page guide](docs/GUIDE.md) covers playback and controls.

## Write a quartet

Open SQTracker, choose **New** twice, and press Escape if needed to enter edit mode. A row is one moment and each column belongs to a player. Use the keyboard to enter pitches, then move right to add bow direction, dynamics and articulations. Press F1 for help and F2 for player settings. Save the `.sqt` file before closing the browser. Render exports a WAV.

For an existing score, the importer takes MusicXML files and creates one song per movement.

```sh
python3 tools/sqt_import.py path/to/movement.musicxml --out /tmp/quartet-songs
make sqt-render
build/sqtracker-render /tmp/quartet-songs/movement.sqt /tmp/quartet.wav
```

The output filename depends on the input metadata. List the output directory before rendering. Check the imported notes, repeats, dynamics and bowing against the source. The importer does not replace a musical review. SQTracker supports up to four players. The [full tracker guide](src/sqt/README.md) explains the format and commands. [Example scores](src/sqt/songs/) show complete files.

## Write a band arrangement

Open PFRock and choose **New**. Set the time signature and grid, click a string and enter a fret. Add a drum beat, create more riffs, and put them in the song order. **Add part…** adds piano, strings, choir, organ, bells and other parts. **Save .rock file** downloads the editable song. **Export WAV** renders the arrangement.

For text editing, a `.rock` file is JSON. Its riffs describe notes as step, string and fret, with marks for techniques. Open a saved example to see a working file. [PFRock's guide](src/rock/README.md) documents parts, technique marks, dynamics and file fields.

## Write a tracker song

In PFTracker choose **New**, add an instrument and enable **Edit**. Enter notes in the pattern, add or copy patterns in the order list, then save the `.pft` file. The [tracker guide](src/trk/README.md) describes effects, instruments, sampler parts and the text format. The [scratch studio guide](src/scratch/README.md) covers record and crossfader patterns.

PFTracker songs can be rendered from the command line with the browser engine.

```sh
node tools/trk_render.mjs src/trk/songs/glasshouse.pft /tmp/glasshouse.wav
```

The native `pftracker-render` renders the tracker engine alone. Sampler and turntable parts need the browser-based renderer.

## Instructions for coding agents

1. Identify the requested editor, source file, meter, tempo, instrumentation and desired output. Keep the original score and its source alongside any working copy.
2. Start from a valid example for the target format. Preserve the song header, instrument declarations and order list. Follow the format guide rather than guessing field names or note durations.
3. Encode notes, rests, dynamics, techniques and repeats. State any uncertain pitches or omitted notation. Check each player's range and playable simultaneous notes.
4. Open the result in the target editor, play representative transitions and export or render a WAV. Check the duration, silence, clipping and the final release. Compare the result with the written source and listen for musical errors.
5. Return the editable file, rendered audio and any known limitations. Keep attribution and source information with shared material.

Browser autosave is convenient, but a downloaded project file is the portable copy.
