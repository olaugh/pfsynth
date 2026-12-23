# How to use the pages

Every sound is calculated in your browser. Files you open stay on your computer. Browsers only start sound after a click or a key press.
All pages show how much CPU the sound needs. If it breaks up, choose **Lighter** or **Lightest** under Quality.

## Piano: https://olaugh.github.io/pfsynth/

1. Pick a piece on the left, or type a composer or title in the search box (`/`).
2. Press **Play** or `Space`. The score follows, and the keys light up below it.
3. Click a note in the score, or drag the slider, to jump.
4. To hear your own music, drop `.mid` files on the page or press **Open MIDI…**. They play with a piano roll instead of a score.

`⌘K` / `Ctrl+K` opens **Settings**: gain, resonance, hammer and pedal. **Reset all to defaults** undoes everything. The older mono pianos are under
*Legacy → Piano model*.

## Classical guitar: https://olaugh.github.io/pfsynth/guitar/

1. Choose a performance, then **Play**. Notes light up in the score, the tab and on the fretboard; the colour shows how strongly each is plucked.
2. Click a note to play from there. **Previous** and **Next** turn the page.
3. **Tempo** slows the piece down for practice without changing the pitch.
4. **Body** chooses the measured guitar, **Room** the space around it.
5. **Open MusicXML, MIDI or pfsynth JSON** plays your own score. Strings and frets come from the tab if there is one; otherwise the guitar chooses them.
   The JSON format is described in [guitar/FORMAT.md](guitar/FORMAT.md).

## Sounds: https://olaugh.github.io/pfsynth/sounds/

Press **Play** on an instrument to hear a phrase. Press **Use keyboard**, then click the keys at the bottom or play them on your computer's keyboard.

## SQTracker: https://olaugh.github.io/pfsynth/sqtracker/

A tracker lists the music from top to bottom: one row per moment, one column per player. It needs a desktop browser and a keyboard.

**Listen:** press **Open**, choose a song, then `Space` to play or stop.

**Write your first bar:**

1. Press **New** twice: the first press only asks, so that you don't lose an open song. If the line at the bottom doesn't say EDIT, press `Esc`.
2. Click a row in a player's column and type notes: `Z S X D C V G B H N J M` is an octave of piano keys, `Q 2 W 3 E R…` the octave above. `A` ends a note.
3. Move right with the arrow keys to add a bow direction, a dynamic (`p`, `mf`, `ff`, `<`, `>`), marks and commands such as `pizz` or `trem`.
4. `Ctrl+Enter` opens everything written on the row.
5. **Save** downloads the song as a text file. **Render** makes a high-quality WAV.

`F1` is the full help. `F2`, or a click on a player's name, opens that player's settings. The song you edit is also saved automatically in your browser, and **Open** lists
the last few; keep the file as well, because clearing the browser's data removes that copy. More: [the SQTracker guide](../src/sqt/README.md).

## More ways to make music

[PFRock](https://olaugh.github.io/pfsynth/riffs/) edits riffs and arrangements for a band and orchestral parts. [PFTracker](https://olaugh.github.io/pfsynth/pftracker/) edits patterns for synthesizers, drums and sampled parts. [PFScratch](https://olaugh.github.io/pfsynth/scratch/) is a turntable and scratch studio. Each page has built-in help.

The [score-making guide](../SCORES.md) covers creating and rendering song files for people and coding agents.
