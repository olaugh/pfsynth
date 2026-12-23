# pfsynth

Physically modelled instruments in small, portable C: piano, guitars, electric bass and bowed strings, with no recorded samples.

## Try it in the browser

| Page | What it is |
|---|---|
| [Piano](https://olaugh.github.io/pfsynth/) | a stereo grand playing real performances while the score follows; opens your MIDI files |
| [Classical guitar](https://olaugh.github.io/pfsynth/guitar/) | performances with score, tab and a moving fretboard; opens MusicXML, MIDI and pfsynth JSON |
| [Sounds](https://olaugh.github.io/pfsynth/sounds/) | every instrument, with a phrase to play and a keyboard to try it |
| [SQTracker](https://olaugh.github.io/pfsynth/sqtracker/) | a string-quartet tracker: bowings, dynamics, playing techniques; 16 songs. Needs a desktop browser and a keyboard |

**[How to use each page](docs/GUIDE.md).** Everything is calculated on your computer; nothing you open is uploaded.

## Use it in your own program

- **[LIBRARY.md](LIBRARY.md)**: from a clean checkout to a WAV file, then C, Python and the browser.
- **[API.md](API.md)**: the reference: the score format, every parameter, the bindings.

## Build

`make demos` rebuilds the web pages (needs [wasi-sdk](https://github.com/WebAssembly/wasi-sdk/releases) in `build/wasi/wasi-sdk`), and
`python3 -m http.server -d docs 8080` serves them. `make sqt-render` builds SQTracker's command-line renderer, `make sqtracker` the native app (needs SDL3).

## License

pfsynth is released under the MIT License (see `LICENSE`).

Guitar demo data (`docs/guitar/`): performance timing and scores from GAPS (Riley, Guo, Edwards &
Dixon, ISMIR 2024; CC BY-NC-SA 4.0) with dynamics fitted by pfsynth — no recordings are included;
Stefan Apke's BWV 1006a arrangement (IMSLP, CC BY-SA 4.0); guitar body responses measured by
Robert Mores (Zenodo 4604577, CC BY 4.0).

The string quartets in `src/sqt/songs/quartets` come from the OpenScore String Quartets corpus (CC0). Instrument bodies: see
`docs/sounds/CREDITS.md` and `src/sqt/bodies/CREDITS.md` (CC BY sources, University of Iowa samples, public-domain Musopen recordings). SQTracker's fonts carry their licences in the source.

Fitted parameter sets under `experiments/` were derived by measuring third-party sources, none
of which are redistributed here: the Salamander Grand Piano samples by Alexander Holm (CC BY 3.0)
and headless renders of Pianoteq 6 (Modartt), used as a black-box measurement target. Piece
lists and pedal statistics refer to MAESTRO v3 and ASAP/(n)ASAP performances (CC BY-NC-SA 4.0)
by path only; the MIDI and audio stay in their own datasets.
