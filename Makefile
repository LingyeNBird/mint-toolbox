CC      := gcc
PREFIX  ?= $(HOME)/.local
BINDIR  := $(PREFIX)/bin
VERSION ?=

VER_FLAG := $(if $(VERSION),-DAPP_VERSION=\"$(VERSION)\",)
CFLAGS  := -O2 -Wall -Wextra -std=c11 $(VER_FLAG) $(shell pkg-config --cflags x11 cairo pangocairo)
LDFLAGS := $(shell pkg-config --libs x11 cairo pangocairo) -lm -ldl

TARGET  := mint-toolbox
SRCS    := src/main.c
HEADERS := src/items.h src/emoji_data.h src/nerdfont_data.h

.PHONY: all install uninstall clean preview hero themes audit

all: $(TARGET)

$(TARGET): $(SRCS) $(HEADERS)
	$(CC) $(CFLAGS) -o $@ $(SRCS) $(LDFLAGS)

install: $(TARGET)
	install -d $(BINDIR)
	install -m 755 $(TARGET) $(BINDIR)/$(TARGET)

uninstall:
	rm -f $(BINDIR)/$(TARGET)

audit: $(TARGET)
	./$(TARGET) --audit-glyphs

preview: $(TARGET)
	install -d assets
	./$(TARGET) --tab emoji    --render-preview assets/preview-emoji.png
	./$(TARGET) --tab nerdfont --render-preview assets/preview-nerdfont.png
	./$(TARGET) --tab recent   --render-preview assets/preview-recent.png
	./$(TARGET) --tab phrases  --render-preview assets/preview-phrases.png
	./$(TARGET) --tab phrases  --preview-modal --render-preview assets/preview-modal.png
	./$(TARGET) --tab emoji    --preview-settings --render-preview assets/preview-settings.png
	./$(TARGET) --search "火箭" --render-preview assets/preview-search.png
	./$(TARGET) --tab emoji --theme mint-light-green --render-preview assets/preview-light.png

hero: preview
	$(CC) -O2 -Wall -Wextra -std=c11 $(shell pkg-config --cflags cairo pangocairo) scripts/gen_hero.c -o /tmp/mint-gen-hero $(shell pkg-config --libs cairo pangocairo) -lm
	/tmp/mint-gen-hero
	rm -f /tmp/mint-gen-hero

themes: $(TARGET)
	install -d assets
	for t in mint-dark-green mint-dark-blue mojave-dark mint-light-green mint-light-blue nord; do \
		./$(TARGET) --tab emoji --theme $$t --render-preview /tmp/mint-th-$$t.png; \
	done
	$(CC) -O2 -Wall -Wextra -std=c11 $(shell pkg-config --cflags cairo pangocairo) scripts/gen_themes.c -o /tmp/mint-gen-themes $(shell pkg-config --libs cairo pangocairo) -lm
	/tmp/mint-gen-themes
	rm -f /tmp/mint-gen-themes /tmp/mint-th-*.png

clean:
	rm -f $(TARGET)
