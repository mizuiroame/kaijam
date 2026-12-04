# Renders UI screenshots on the host and checks every touch target:
#   make -C tests/preview
# With SAN="-fsanitize=address,undefined" it takes minutes instead.
# Writes build/en/*.png and build/<language>/*.png.
CC      ?= gcc
SRC     := ../../source
OUT     := build
IMAGES  := /tmp/kaijam_images
SAN     ?=
CFLAGS  := -std=gnu11 -O2 -g -Wall -Wextra -Werror -fwrapv $(SAN) -DKAIJAM_VERSION=\"1.0.0\" -I$(SRC) -I../../third_party -I$(OUT) -I. -I..
UI_SRC  := ui.c ui_common.c ui_keys.c app_keys.c keys.c ui_midi.c app_midi.c midilist.c approot.c ui_metro.c ui_setups.c ui_tones.c ui_tuner.c ui_settings.c ui_brand.c ui_buttons.c ui_hit.c ui_notice.c \
           app.c app_metro.c practice.c noteglyph.c app_setups.c setups.c drone.c app_tones.c app_tuner.c app_settings.c app_update.c update.c config.c settings.c theme.c background.c lang.c \
           languages.c notice.c touch.c util.c gfx.c font.c spsc.c meter.c metronome.c taptempo.c synth.c engine.c \
           beatlight.c playclock.c tuning.c micring.c pitch.c pluck.c tuner.c \
           midifile.c gm.c gm_sounds.c gm_drums.c midiplayer.c
LANGS   := $(patsubst ../../data/lang_%.txt,%,$(wildcard ../../data/lang_*.txt))
DATA    := about_icon_png brand_seal_png brand_word_png font_regular_ttf font_bold_ttf $(addprefix lang_,$(addsuffix _txt,$(LANGS)))
EMBED   := $(addprefix $(OUT)/,$(addsuffix .c,$(DATA)))
NOASLR  := setarch $$(uname -m) -R

.PHONY: run clean

run: $(OUT)/preview
	@mkdir -p $(IMAGES)
	$(NOASLR) $(abspath $(OUT)/preview) $(IMAGES)
	python3 topng.py $(IMAGES) $(OUT)/en
	@for l in $(LANGS); do mkdir -p $(IMAGES)/$$l && KAI_LANG_FILE=../../data/lang_$$l.txt $(NOASLR) $(abspath $(OUT)/preview) $(IMAGES)/$$l && 		python3 topng.py $(IMAGES)/$$l $(OUT)/$$l || exit 1; done

$(OUT)/%_png.c: ../../data/%.png embed.py
	python3 embed.py $< $(OUT) $*_png

$(OUT)/%_ttf.c: ../../data/%.ttf embed.py
	python3 embed.py $< $(OUT) $*_ttf

$(OUT)/%_txt.c: ../../data/%.txt embed.py
	python3 embed.py $< $(OUT) $*_txt

$(OUT)/image_impl.o: $(SRC)/image_impl.c
	@mkdir -p $(OUT)
	$(CC) -O2 -w -I$(SRC) -I../../third_party -c $< -o $@

$(OUT)/preview: $(EMBED) $(OUT)/image_impl.o preview.c preview.h preview_settings.c preview_practice.c preview_setups.c preview_drone.c preview_midi.c preview_keys.c preview_buttons.c ../midi_build.h stubs.c stubs.h font_system_host.c $(addprefix $(SRC)/,$(UI_SRC)) $(wildcard $(SRC)/*.h) Makefile
	$(CC) $(CFLAGS) preview.c preview_settings.c preview_practice.c preview_setups.c preview_drone.c preview_midi.c preview_keys.c preview_buttons.c stubs.c font_system_host.c $(addprefix $(SRC)/,$(UI_SRC)) $(EMBED) $(OUT)/image_impl.o -o $@ -lm

clean:
	rm -rf $(OUT)
