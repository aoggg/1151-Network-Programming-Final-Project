CC = gcc

UNP_DIR = ../unpv13e

CFLAGS = -Wall -Wextra -I$(UNP_DIR)/lib
LIBS = $(UNP_DIR)/libunp.a

TARGET = server
SRCS = $(wildcard *.c)
OBJS = $(SRCS:.c=.o)
TEST_PROTOCOL = test_protocol
TEST_ROOM = test_room

all: $(TARGET)

$(TARGET): $(OBJS) $(LIBS)
	$(CC) $(CFLAGS) -o $@ $(OBJS) $(LIBS)

$(OBJS): network.h

%.o: %.c
	$(CC) $(CFLAGS) -c $< -o $@

$(TEST_PROTOCOL): ../tests/test_protocol.c protocol.o
	$(CC) $(CFLAGS) -I. -o $@ ../tests/test_protocol.c protocol.o

$(TEST_ROOM): ../tests/test_room.c room.o
	$(CC) $(CFLAGS) -I. -o $@ ../tests/test_room.c room.o

test: $(TEST_PROTOCOL) $(TEST_ROOM)
	./$(TEST_PROTOCOL)
	./$(TEST_ROOM)

clean:
	rm -f $(TARGET) $(OBJS) $(TEST_PROTOCOL) $(TEST_ROOM)

.PHONY: all test clean
