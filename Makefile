CC      := gcc
PREFIX  ?= $(HOME)/.local
BINDIR  := $(PREFIX)/bin

CFLAGS  := -O2 -Wall -Wextra -std=c11 $(shell pkg-config --cflags x11 cairo pangocairo)
LDFLAGS := $(shell pkg-config --libs x11 cairo pangocairo) -lm -ldl

TARGET  := mint-toolbox
SRCS    := src/main.c
HEADERS := src/items.h src/emoji_data.h src/nerdfont_data.h

.PHONY: all install uninstall clean preview audit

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
	./$(TARGET) --tab emoji --theme mint-light-green --render-preview assets/preview-light.png

clean:
	rm -f $(TARGET)
