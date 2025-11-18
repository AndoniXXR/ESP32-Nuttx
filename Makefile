CC = gcc
CFLAGS = -Wall -O2
TARGET = calcclient

all: $(TARGET)

$(TARGET): calcclient_pc.c
	$(CC) $(CFLAGS) -o $(TARGET) calcclient_pc.c

clean:
	rm -f $(TARGET)

.PHONY: all clean
