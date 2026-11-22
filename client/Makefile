CC = cc
UNP_DIR = ../unpv13e
CPPFLAGS = -Iinclude -I$(UNP_DIR)/lib
CFLAGS = -Wall -Wextra
UNP_LIB = $(UNP_DIR)/libunp.a

SRCS = $(wildcard src/*.c)
HEADERS = $(wildcard include/*.h)

main: $(SRCS) $(HEADERS) $(UNP_DIR)/lib/unp.h $(UNP_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) -o $@ $(SRCS) $(UNP_LIB)

.PHONY: clean
clean:
	rm -f main
