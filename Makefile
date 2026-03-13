# ============================================
# BLAHAJ.EXE - Blahaj Shark Tomodachi
# DOS-Style Virtual Pet Game Makefile
# ============================================

CC      = gcc
CFLAGS  = -Wall -Wextra -O2 -std=c99
LDFLAGS = -lm
TARGET  = blahaj
SRC     = blahaj.c

.PHONY: all clean run

all: $(TARGET)

$(TARGET): $(SRC)
	$(CC) $(CFLAGS) -o $@ $< $(LDFLAGS)

run: $(TARGET)
	./$(TARGET)

clean:
	rm -f $(TARGET) .blahaj.sav
