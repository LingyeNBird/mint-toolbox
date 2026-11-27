CC      := gcc
CFLAGS  := -O2 -Wall -Wextra -std=c11 $(shell pkg-config --cflags x11 cairo pangocairo)
LDFLAGS := $(shell pkg-config --libs x11 cairo pangocairo) -lm -ldl

TARGET  := mint-toolbox
SRCS    := src/main.c
HEADERS := src/items.h src/emoji_data.h src/nerdfont_data.h

.PHONY: all clean preview audit

all: $(TARGET)

$(TARGET): $(SRCS) $(HEADERS)
	$(CC) $(CFLAGS) -o $@ $(SRCS) $(LDFLAGS)

audit: $(TARGET)
	./$(TARGET) --audit-glyphs

preview: $(TARGET)
	./$(TARGET) --tab 0 --render-preview /tmp/mint-toolbox-recent.png
	./$(TARGET) --tab 1 --render-preview /tmp/mint-toolbox-emoji.png
	./$(TARGET) --tab 4 --render-preview /tmp/mint-toolbox-nerdfont.png

clean:
	rm -f $(TARGET)
