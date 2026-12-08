CC = cc
UNP_DIR = ../unpv13e
CPPFLAGS = -Iinclude -I.. -I$(UNP_DIR)/lib
MAKEFILE_DIR := $(dir $(abspath $(lastword $(MAKEFILE_LIST))))
MAP_PATH := $(abspath $(MAKEFILE_DIR)/../maps/arena.txt)
CPPFLAGS += -DMAP_PATH='"$(MAP_PATH)"'
CFLAGS = -Wall -Wextra
UNP_LIB = $(UNP_DIR)/libunp.a

SRCS = $(wildcard src/*.c)
HEADERS = $(wildcard include/*.h) ../common.h

main: $(SRCS) $(HEADERS) $(UNP_DIR)/lib/unp.h $(UNP_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) -o $@ $(SRCS) $(UNP_LIB)

.PHONY: clean
clean:
	rm -f main
