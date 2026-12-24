# String quartets for SQTracker

Imported with `tools/sqt_import.py` from the **OpenScore String Quartets** corpus (https://github.com/OpenScore/StringQuartets),
released under **CC0 1.0** (public domain dedication). One song per movement; repeats and da capo are in each song's order list.


- Haydn: Op. 20 No. 5; Op. 64 No. 5 "Lark"; Op. 74 No. 3 "Rider"; Op. 76 Nos. 1, 2 "Fifths", 3 "Emperor", 4 "Sunrise".
- Mozart: all the quartets OpenScore holds, K. 80 to K. 590, among them the six "Haydn" quartets (K. 387, 421, 428, 458 "Hunt",
  464, 465 "Dissonance"), K. 499 "Hoffmeister" and the three "Prussian" quartets (K. 575, 589, 590).
- Beethoven: Op. 18 Nos. 1-6, Op. 59 No. 3, Op. 127, Op. 130, Op. 131, Op. 133 "Grosse Fuge", Op. 135.

Each song keeps the score's notes and their spelling, key and time signatures, slurs (as slurred bowing), bow marks, dynamics and
hairpins, articulations, pizzicato / arco and the other written techniques, trills, tremolo, fermatas and tempo changes. Tuplets
and the odd 32nd use the `sub` command over the movement's usual grid. Interpretation (rubato, balance) is not in the scores.

## Harder repertoire and other scorings (added 2026-10-04, as test cases)

- `bartok/`, `berg/`, `debussy/`, `janacek/`, `nielsen/`, `ravel/`, `schulhoff/`, `strauss/`, `zemlinsky/`: 46 movements from the same OpenScore String
  Quartets corpus (CC0 transcriptions of public-domain works; Bartok Nos. 1-2, Berg Op. 3, Debussy Op. 10, Janacek Nos. 1-2, Nielsen Op. 13,
  Ravel in F, Schulhoff No. 1, R. Strauss Op. 2, Zemlinsky Nos. 1-3) imported with `tools/sqt_import.py`. They stress the format: dense changing subdivisions (Berg: 550 in one movement), unusual
  meters, harmonics, tremolo, many tempo changes; Zemlinsky Op. 15 is one 45-minute movement of 17,000 notes.
- `arrangements/`: the same songs played on other instruments, rescored locally (each part moved by whole octaves into its new
  instrument's range): Haydn Op. 76/3 II for four cellos, Debussy Op. 10 II for four violas, Mozart K. 421 III for violin + two violas +
  cello and for two violins + viola + double bass, Beethoven Op. 18/1 IV and Ravel I with double bass. The tracker takes any four of violin,
  viola, cello and double bass (player view, or `/instrument`).
