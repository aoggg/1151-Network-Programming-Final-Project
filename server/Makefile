CC = gcc

UNP_DIR = ../unpv13e

CFLAGS = -Wall -Wextra -I$(UNP_DIR)/lib -I..

MAKEFILE_DIR := $(dir $(abspath $(lastword $(MAKEFILE_LIST))))
PROJECT_DIR := $(abspath $(MAKEFILE_DIR)/..)

MAP_DIR := $(PROJECT_DIR)/maps
MAP_COUNT := $(words $(wildcard $(MAP_DIR)/map*.txt))
CFLAGS += -DMAP_DIR='"$(MAP_DIR)"' -DMAP_COUNT=$(MAP_COUNT)

LIBS = $(UNP_DIR)/libunp.a

TARGET = server
SRCS = $(wildcard *.c)
OBJS = $(SRCS:.c=.o)
TEST_PROTOCOL = test_protocol
TEST_ROOM = test_room
TEST_GAME = test_game

all: $(TARGET)

$(TARGET): $(OBJS) $(LIBS)
	$(CC) $(CFLAGS) -o $@ $(OBJS) $(LIBS)

$(OBJS): network.h ../common.h

%.o: %.c
	$(CC) $(CFLAGS) -c $< -o $@

$(TEST_PROTOCOL): ../tests/test_protocol.c protocol.o
	$(CC) $(CFLAGS) -I. -o $@ ../tests/test_protocol.c protocol.o

$(TEST_ROOM): ../tests/test_room.c room.o
	$(CC) $(CFLAGS) -I. -o $@ ../tests/test_room.c room.o

$(TEST_GAME): ../tests/test_game.c game.o movement.o map.o
	$(CC) $(CFLAGS) -I. -o $@ ../tests/test_game.c game.o movement.o map.o

test-game: $(TEST_GAME)
	./$(TEST_GAME)

test-network: $(TARGET)
	python3 ../tests/network_client.py

test: $(TEST_PROTOCOL) $(TEST_ROOM)
	./$(TEST_PROTOCOL)
	./$(TEST_ROOM)

clean:
	rm -f $(TARGET) $(OBJS) $(TEST_PROTOCOL) $(TEST_ROOM) $(TEST_GAME)

.PHONY: all test test-game test-network clean
