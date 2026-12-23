# pfsynth

Play, write and hear music made by physical models and synthesizers in your browser.

[![PFRock editor](docs/screenshots/pfrock.jpg)](https://olaugh.github.io/pfsynth/riffs/)

**[PFRock](https://olaugh.github.io/pfsynth/riffs/)** is a band and riff editor for guitars, bass, drums and orchestral parts. **[PFTracker](https://olaugh.github.io/pfsynth/pftracker/)** is a pattern tracker with synths, drums and a sampler. **[PFScratch](https://olaugh.github.io/pfsynth/scratch/)** is a turntable and scratch studio.

[![SQTracker editor](docs/screenshots/sqtracker.jpg)](https://olaugh.github.io/pfsynth/sqtracker/)

**[SQTracker](https://olaugh.github.io/pfsynth/sqtracker/)** is a tracker for a string quartet. Try the [piano](https://olaugh.github.io/pfsynth/), [classical guitar](https://olaugh.github.io/pfsynth/guitar/) and [sounds](https://olaugh.github.io/pfsynth/sounds/) pages too.

The [score-making guide](SCORES.md) helps people and coding agents create and verify songs. The [page guide](docs/GUIDE.md) explains the controls. [LIBRARY.md](LIBRARY.md), [API.md](API.md) and [PARAMETERS.md](PARAMETERS.md) cover the C library and its instruments.

To build locally, run `make demos` with [wasi-sdk](https://github.com/WebAssembly/wasi-sdk/releases) installed at `build/wasi/wasi-sdk`, then serve `docs/` with a local web server. See the individual guides for native builds.

The code is MIT licensed. Some scores, performances and body responses have separate licenses. See [LICENSE](LICENSE), [sound credits](docs/sounds/CREDITS.md), [quartet credits](src/sqt/bodies/CREDITS.md) and the source notes in each score collection.
