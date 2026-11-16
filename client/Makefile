CC = cc
UNP_DIR = ../unpv13e
CPPFLAGS = -I$(UNP_DIR)/lib
CFLAGS = -Wall -Wextra
UNP_LIB = $(UNP_DIR)/libunp.a

main: main.c $(UNP_DIR)/lib/unp.h $(UNP_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) -o $@ main.c $(UNP_LIB)

.PHONY: clean
clean:
	rm -f main