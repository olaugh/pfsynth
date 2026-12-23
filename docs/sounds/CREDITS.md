# Credits for the sound page

The page contains no recordings. The files in `bodies/` are short filters (instrument body responses).


`selmer-cc-g18.wav`, `selmer-cc-g11.wav`, `selmer-cc-g25.wav` are measured guitar bodies reshaped
to the average response of three Selmer-pattern guitars, fitted from these recordings
(Creative Commons Attribution, as declared on YouTube; checked 2026-10-02):

- "2018 StringPhonic #503 Basic Nr. 90", DjangoGuitars.com - https://www.youtube.com/watch?v=jcigDV2R14w
- "ALTAMIRA M01 ...", MusicMaxEu - https://www.youtube.com/watch?v=QZtxLpY3Jrk
- "Eastman Guitars - Jazz Manouche", Boullard Musique - https://www.youtube.com/watch?v=t-8b04jzmGM

Base bodies: Robert Mores, measured guitars (Zenodo 4604577), CC BY 4.0 - g18 (Lester DeVoe 2018),
g11 (Mauricio Bellido no 14, 2018), g25 (HNOS Sandiz Lopez 1F extra, 2018).

## Violin

`violin-cc.wav` is a synthetic dense modal body (200 modes, violin-like spacing and damping)
shaped to the average response of six recordings (Creative Commons Attribution, as declared on
YouTube; checked 2026-10-02): CNI4tbEHlyo and F-5cBbldqHw (Mikes Conservatory), ETq3kbmYFGk
(Anton Shcherbinin), hJe16b6sgC8 and z2M0PVTu3Nc (old-violin-international), DrEjxQIbz2E
(Jeremy Cohen); each id opens at https://www.youtube.com/watch?v=<id>. The clips agree within
3.3 dB on average.

## Viola, cello, double bass

`viola-wood.wav` (its tone balance), `cello-wood.wav` and `doublebass-wood.wav` (their tone balance): average tone of the anechoic notes in the University of Iowa Musical Instrument Samples
(free to use without restriction), turned into minimum-phase filters.
Their wood resonances are those of `violin-cc.wav` (six recordings, above), scaled to each instrument's size.

`doublebass-jazz.wav` is a double bass body matched to the average tone of three jazz recordings (Creative Commons Attribution, as declared on YouTube):
Jorge Roeder for Audeze (-oay5QaSclc) and Mischa Frey (E1-zH_4M8mA, gLrEWdT09Tk); each id opens at https://www.youtube.com/watch?v=<id>.

## Electric bass

No recording and no body file. Its string, pickup and pluck settings were fitted by measuring notes of the IDMT-SMT-Bass dataset
(Fraunhofer IDMT; Abeßer, Lukashevich and Schuller).
