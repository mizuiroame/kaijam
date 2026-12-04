# Host builds of the tests, with sanitizers.
#   make -C tests run        unit tests (address and undefined-behavior sanitizers)
#   make -C tests coverage   the same, then line coverage per file
#   make -C tests accuracy   the tuner on every string, without sanitizers (they take minutes)
#   make -C tests weak       how faint a string the tuner reads
#   make -C tests ringing    how steady it is while a string rings, and how soon it follows
#   make -C tests session    a minute of tuning in Auto: which plucks were never shown
#   make -C tests levels     the level of every note with every sound
#   make -C tests tsan       the threads' tests with the thread sanitizer
#   make -C tests speed      how long the sound and the tuner take, without sanitizers
#   make -C tests kits       the Pads' two kits as WAV files in KITS (default build/kits), and their cost
#   make -C tests fuzz       a million changed MIDI files read and played (ASan, UBSan); FUZZ=n for another count
CC      ?= gcc
SRC     := ../source
SAN     := -fsanitize=address,undefined -fno-omit-frame-pointer
WARN    := -Wall -Wextra -Werror
BASE    := -DKAIJAM_VERSION=\"test\" -std=gnu11 -g $(WARN) -fwrapv -pthread -I$(SRC) -I../third_party -I.
OBJDIR  := build

TESTED  := keys.c midifile.c gm.c gm_sounds.c gm_drums.c midiplayer.c spsc.c meter.c metronome.c practice.c noteglyph.c setups.c drone.c taptempo.c synth.c engine.c beatlight.c livetap.c playclock.c tuning.c micring.c pitch.c pluck.c tuner.c lang.c config.c settings.c theme.c background.c approot.c notice.c touch.c util.c gfx.c update.c updaterelease.c
TESTS   := test_main.c test_keys.c test_midi.c test_gm.c test_drums.c test_metronome.c test_practice.c test_setups.c test_drone.c test_poly.c test_engine.c test_live.c test_tuner.c ringing.c test_config.c test_approot.c test_lang.c test_notice.c test_update.c test_updaterelease.c signals.c
THREADED := test_threads.c
SHARED  := spsc.c meter.c metronome.c synth.c engine.c midifile.c gm.c gm_sounds.c gm_drums.c midiplayer.c playclock.c micring.c pitch.c pluck.c tuner.c

# GCC 12's ASan and TSan can hang on kernels with high mmap entropy, so ASLR
# is off. In Docker this needs --security-opt seccomp=unconfined.
NOASLR  := setarch $$(uname -m) -R

accuracy: $(OBJDIR)/image_impl.o $(OBJDIR)/cjson.o
	@mkdir -p $(OBJDIR)
	$(CC) $(BASE) -O2 $(TESTS) $(addprefix $(SRC)/,$(TESTED)) $(OBJDIR)/image_impl.o $(OBJDIR)/cjson.o -o $(OBJDIR)/accuracy -lm
	./$(OBJDIR)/accuracy tuner

weak:
	@mkdir -p $(OBJDIR)
	$(CC) $(BASE) -Wno-unused-function -O2 weak.c ringing.c signals.c $(addprefix $(SRC)/,micring.c pitch.c pluck.c tuner.c tuning.c spsc.c lang.c) -o $(OBJDIR)/weak -lm
	./$(OBJDIR)/weak

ringing:
	@mkdir -p $(OBJDIR)
	$(CC) $(BASE) -O2 ringing_main.c ringing.c signals.c $(addprefix $(SRC)/,micring.c pitch.c pluck.c tuner.c tuning.c spsc.c lang.c) -o $(OBJDIR)/ringing -lm
	for m in 0 1 2 3; do ./$(OBJDIR)/ringing $$m > $(OBJDIR)/ringing$$m.txt & done; wait; cat $(OBJDIR)/ringing?.txt

session:
	@mkdir -p $(OBJDIR)
	$(CC) $(BASE) -O2 -DRING_SECONDS=70 session.c ringing.c signals.c $(addprefix $(SRC)/,micring.c pitch.c pluck.c tuner.c tuning.c spsc.c lang.c) -o $(OBJDIR)/session -lm
	for m in 0 1 2 3; do for l in 0 1; do ./$(OBJDIR)/session $$m $(or $(SESSIONS),6) $$l > $(OBJDIR)/session$$m$$l.txt & done; done; wait; cat $(OBJDIR)/session??.txt

levels:
	@mkdir -p $(OBJDIR)
	$(CC) $(BASE) -O2 levels.c $(addprefix $(SRC)/,spsc.c meter.c metronome.c synth.c engine.c midifile.c gm.c gm_sounds.c gm_drums.c midiplayer.c) -o $(OBJDIR)/levels -lm
	./$(OBJDIR)/levels

.PHONY: accuracy weak ringing session levels kits run coverage tsan speed fuzz clean

KITS    ?= $(OBJDIR)/kits
kits:
	@mkdir -p $(OBJDIR)
	$(CC) $(BASE) -O2 kits.c $(addprefix $(SRC)/,gm.c gm_sounds.c gm_drums.c keys.c) -o $(OBJDIR)/kits_tool -lm
	mkdir -p "$(KITS)" && ./$(OBJDIR)/kits_tool "$(KITS)"

FUZZ    ?= 1000000
fuzz: $(OBJDIR)/fuzz_midi
	$(NOASLR) ./$(OBJDIR)/fuzz_midi $(FUZZ)

$(OBJDIR)/fuzz_midi: fuzz_midi.c midi_build.h $(addprefix $(SRC)/,midifile.c gm.c gm_sounds.c gm_drums.c midiplayer.c) $(wildcard $(SRC)/*.h) Makefile
	@mkdir -p $(OBJDIR)
	$(CC) $(BASE) -O1 $(SAN) fuzz_midi.c $(addprefix $(SRC)/,midifile.c gm.c gm_sounds.c gm_drums.c midiplayer.c) -o $@ $(SAN) -lm

run: $(OBJDIR)/test_main
	$(NOASLR) ./$(OBJDIR)/test_main

coverage: run
	cd $(OBJDIR) && gcov -n *.gcda 2>/dev/null | grep -A1 "File '.*source/" | grep -v "^--"

# The image library and cJSON are built without instrumentation.
$(OBJDIR)/image_impl.o: $(SRC)/image_impl.c
	@mkdir -p $(OBJDIR)
	$(CC) -O2 -w -I$(SRC) -I../third_party -c $< -o $@

$(OBJDIR)/cjson.o: ../third_party/cJSON.c
	@mkdir -p $(OBJDIR)
	$(CC) -O2 -w -I../third_party -c $< -o $@

$(OBJDIR)/test_main: $(OBJDIR)/image_impl.o $(OBJDIR)/cjson.o $(TESTS) check.h signals.h midi_build.h $(addprefix $(SRC)/,$(TESTED)) $(wildcard $(SRC)/*.h) Makefile
	@mkdir -p $(OBJDIR)
	cd $(OBJDIR) && rm -f *.gcda *.gcno && $(CC) $(BASE:-I%=-I../%) -O2 $(SAN) --coverage -fprofile-update=single \
		$(addprefix ../,$(TESTS)) $(addprefix ../$(SRC)/,$(TESTED)) image_impl.o cjson.o -o test_main $(SAN) --coverage -pthread -lm

tsan: $(OBJDIR)/test_threads
	$(NOASLR) ./$(OBJDIR)/test_threads

$(OBJDIR)/test_threads: $(THREADED) check.h $(addprefix $(SRC)/,$(SHARED)) $(wildcard $(SRC)/*.h) Makefile
	@mkdir -p $(OBJDIR)
	$(CC) $(BASE) -O1 -fsanitize=thread $(THREADED) $(addprefix $(SRC)/,$(SHARED)) -o $@ -fsanitize=thread -pthread -lm

speed: speed.c
	@mkdir -p $(OBJDIR)
	$(CC) $(BASE) -O2 speed.c $(addprefix $(SRC)/,$(SHARED)) -o $(OBJDIR)/speed -lm
	./$(OBJDIR)/speed

clean:
	rm -rf $(OBJDIR)
