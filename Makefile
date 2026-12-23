# pfsynth - build.
# clang on macOS. Core stays portable; host is dev-machine-only.

CC      := clang
CSTD    := -std=c11
WARN    := -Wall -Wextra
CFLAGS  := $(CSTD) $(WARN) -D_DEFAULT_SOURCE -Isrc -O2
LDLIBS  := -lm

# Offline render harness (dependency-free).
SRC     := src/core/pf_string.c src/core/pf_board.c src/core/pf_reverb.c \
           src/host/wav.c src/host/main.c

# Interactive TUI: core + engine + midi + CoreAudio + notcurses.
TUI_SRC := src/core/pf_string.c src/core/pf_board.c src/core/pf_reverb.c \
           src/core/pf_symp.c src/host/midi.c src/host/engine.c src/host/audio.c \
           src/host/au_host.c src/host/wav.c src/host/tui.c

# notcurses lives in its homebrew keg (no pkg-config installed).
NC_PREFIX := /opt/homebrew/opt/notcurses
NC_CFLAGS := -I$(NC_PREFIX)/include
NC_LIBS   := -L$(NC_PREFIX)/lib -lnotcurses -lnotcurses-core
FRAMEWORKS := -framework AudioUnit -framework AudioToolbox \
              -framework CoreAudio -framework CoreFoundation

BUILD   := build
BIN     := $(BUILD)/pfsynth
DBG     := $(BUILD)/pfsynth-debug
TUI     := $(BUILD)/pfsynth-tui
ANALYZE := $(BUILD)/pfsynth-analyze

.PHONY: all run debug tui analyze midirender ltas fdtdtest pfmatch specdiff decay clean

all: $(BIN) $(TUI)

$(BIN): $(SRC) | $(BUILD)
	$(CC) $(CFLAGS) $(SRC) -o $@ $(LDLIBS)

# Address + UB sanitizers for catching memory / numeric trouble.
$(DBG): $(SRC) | $(BUILD)
	$(CC) $(CSTD) $(WARN) -Isrc -O1 -g -fsanitize=address,undefined \
		$(SRC) -o $@ $(LDLIBS)

$(TUI): $(TUI_SRC) | $(BUILD)
	$(CC) $(CFLAGS) $(NC_CFLAGS) -Wno-deprecated-declarations \
		$(TUI_SRC) -o $@ $(LDLIBS) $(NC_LIBS) $(FRAMEWORKS)

debug: $(DBG)
	./$(DBG)

run: $(BIN)
	./$(BIN)

tui: $(TUI)
	@echo "run with: ./$(TUI) [midi-library-dir]"

# Offline analysis tool: measure real piano samples to fit the model.
$(ANALYZE): src/host/analyze.c | $(BUILD)
	$(CC) $(CFLAGS) src/host/analyze.c -o $@ $(LDLIBS)

analyze: $(ANALYZE)
	@echo "run with: ./$(ANALYZE) <file.wav> <midi-note>"

# Offline MIDI -> WAV through the full engine (reproduces live playback exactly).
MR_SRC := src/core/pf_string.c src/core/pf_board.c src/core/pf_reverb.c \
          src/core/pf_symp.c src/host/midi.c src/host/engine.c src/host/au_host.c \
          src/host/wav.c src/host/midirender.c
midirender: $(MR_SRC) | $(BUILD)
	$(CC) $(CFLAGS) $(MR_SRC) -o $(BUILD)/pfsynth-midirender $(LDLIBS) $(FRAMEWORKS)
	@echo "run with: ./$(BUILD)/pfsynth-midirender <file.mid> <out.wav> [secs] [master]"

# Calibration / fidelity tooling (fit the model to real recordings).
#   ltas     - long-term-average-spectrum diff of two WAVs (synth vs reference)
#   fdtdtest - one isolated note: partials, contact time, stability, decay envelope
#   pfmatch  - optimize string/hammer params to match isolated Salamander notes
#              (multi-resolution STFT + decay-envelope loss, random-restart search)
ltas: src/host/ltas.c src/host/wav.c | $(BUILD)
	$(CC) $(CFLAGS) src/host/ltas.c src/host/wav.c -o $(BUILD)/ltas $(LDLIBS)
	@echo "run with: ./$(BUILD)/ltas <a.wav> <b.wav>"

fdtdtest: src/core/pf_string.c src/host/fdtdtest.c | $(BUILD)
	$(CC) $(CFLAGS) src/core/pf_string.c src/host/fdtdtest.c -o $(BUILD)/fdtdtest $(LDLIBS)
	@echo "run with: ./$(BUILD)/fdtdtest <midi-note> <velocity>   (env: REL SKIP ENV COUP DET US HM HK HE PM PK)"

PM_SRC := src/core/pf_string.c src/core/pf_board.c src/host/wav.c src/host/pfmatch.c
pfmatch: $(PM_SRC) | $(BUILD)
	$(CC) $(CFLAGS) $(PM_SRC) -o $(BUILD)/pfmatch $(LDLIBS)
	@echo "run with: ./$(BUILD)/pfmatch [iterations]   (or 'dump' for isolated-note A/B wavs)"

$(BUILD):
	mkdir -p $(BUILD)

clean:
	rm -rf $(BUILD) out.wav

# Time-aligned spectrogram diff (synth vs a real recording of the same performance):
# error by register + attack/sustain. Diagnoses WHERE the model diverges.
specdiff: src/host/specdiff.c src/host/wav.c | $(BUILD)
	$(CC) $(CFLAGS) src/host/specdiff.c src/host/wav.c -o $(BUILD)/specdiff $(LDLIBS)
	@echo "run with: ./$(BUILD)/specdiff <synth.wav> <ref.wav>"

# Per-band decay-rate (T60) analysis - NON-FFT time-domain filterbank. Diagnoses
# "tinkly"/over-sustained treble that an FFT magnitude/LTAS comparison can't see.
decay: src/host/decay.c src/host/wav.c | $(BUILD)
	$(CC) $(CFLAGS) src/host/decay.c src/host/wav.c -o $(BUILD)/decay $(LDLIBS)
	@echo "run with: ./$(BUILD)/decay <a.wav> <b.wav>"

# demo-app support: portable player + CLI renderer (partial model + onset + pedal model)
pfrender: src/core/pf_partial.c src/core/pf_attack.c src/core/pf_resonance.c src/host/midi.c src/host/pfplayer.c src/host/pfrender.c
	$(CC) -O2 -std=c99 -Wall -o build/pfrender $^ -lm
app:
	./app/make_app.sh

# SQTracker: the string quartet tracker (src/sqt). Native app on SDL3 (homebrew), a command-line renderer, the web build.
SQT_CORE := src/sqt/sqt_song.c src/sqt/sqt_compile.c src/sqt/sqt_engine.c src/sqt/sqt_demo.c \
            src/host/pf_violin.c src/core/pf_fiddle.c src/core/pf_reverb.c
SQT_UI   := src/sqt/sqt_font.c src/sqt/sqt_ui.c
SQT_HDRS := $(wildcard src/sqt/*.h) src/sqt/sqt_font_spleen.inc src/host/pf_instrument.h src/host/pf_score.h
SDL3_CFLAGS := $(shell PATH="$$PATH:/opt/homebrew/bin:/usr/local/bin" pkg-config --cflags sdl3 2>/dev/null)
SDL3_LIBS   := $(shell PATH="$$PATH:/opt/homebrew/bin:/usr/local/bin" pkg-config --libs sdl3 2>/dev/null)
.PHONY: sqtracker sqt-render sqt-shot sqt-web
sqtracker: $(BUILD)/sqtracker
sqt-render: $(BUILD)/sqtracker-render
sqt-shot: $(BUILD)/sqt-shot
$(BUILD)/sqtracker: src/sqt/sqt_main.c src/sqt/sqt_hostio.c $(SQT_CORE) $(SQT_UI) $(SQT_HDRS) | $(BUILD)
	$(CC) $(CFLAGS) $(SDL3_CFLAGS) src/sqt/sqt_main.c src/sqt/sqt_hostio.c $(SQT_CORE) $(SQT_UI) -o $@ $(SDL3_LIBS) $(LDLIBS)
$(BUILD)/sqtracker-render: src/sqt/sqt_cli.c src/sqt/sqt_hostio.c $(SQT_CORE) $(SQT_HDRS) | $(BUILD)
	$(CC) $(CFLAGS) src/sqt/sqt_cli.c src/sqt/sqt_hostio.c $(SQT_CORE) -o $@ $(LDLIBS)
$(BUILD)/sqt-shot: src/sqt/sqt_shot.c src/sqt/sqt_hostio.c $(SQT_CORE) $(SQT_UI) $(SQT_HDRS) | $(BUILD)
	$(CC) $(CFLAGS) src/sqt/sqt_shot.c src/sqt/sqt_hostio.c $(SQT_CORE) $(SQT_UI) -o $@ $(LDLIBS)
sqt-web:
	bash src/sqt/web/build.sh

# Every web demo into docs/: make demos (needs wasi-sdk in build/wasi/wasi-sdk).
# The library example (LIBRARY.md): notes on any instrument -> a WAV file.
PFI_SRC := src/host/pf_instrument.c src/host/pf_piano_instrument.c src/host/pf_guitar.c src/host/pf_violin.c src/host/pfplayer.c \
           src/core/pf_partial.c src/core/pf_attack.c src/core/pf_resonance.c src/core/pf_pluck.c src/core/pf_amp.c src/core/pf_fiddle.c
.PHONY: demos example
demos:
	bash tools/build_demos.sh
example: $(BUILD)/render_notes
parameters: | $(BUILD)
	$(CC) -O1 -std=c99 -Wall tools/list_params.c $(PFI_SRC) -o $(BUILD)/list_params -lm && $(BUILD)/list_params > PARAMETERS.md
.DEFAULT_GOAL := example
$(BUILD)/render_notes: examples/render_notes.c $(PFI_SRC) | $(BUILD)
	$(CC) -O2 -std=c99 -Wall examples/render_notes.c $(PFI_SRC) -o $@ -lm
