CC      := gcc
CFLAGS  := -O2 -Wall -Wextra -std=c11 $(shell pkg-config --cflags x11 cairo pangocairo)
LDFLAGS := $(shell pkg-config --libs x11 cairo pangocairo) -lm -ldl

TARGET  := mint-toolbox
SRCS    := src/main.c

.PHONY: all clean preview

all: $(TARGET)

$(TARGET): $(SRCS) src/items.h
	$(CC) $(CFLAGS) -o $@ $(SRCS) $(LDFLAGS)

preview: $(TARGET)
	./$(TARGET) --tab 0 --render-preview /tmp/mint-toolbox-emoji.png
	./$(TARGET) --tab 1 --render-preview /tmp/mint-toolbox-kaomoji.png
	./$(TARGET) --tab 3 --render-preview /tmp/mint-toolbox-time.png

clean:
	rm -f $(TARGET)
