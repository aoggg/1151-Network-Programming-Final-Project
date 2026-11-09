CC = gcc

UNP_DIR = ../unpv13e

CFLAGS = -Wall -Wextra -I$(UNP_DIR)/lib
LIBS = $(UNP_DIR)/libunp.a

TARGET = server
SRCS = main.c network.c
OBJS = $(SRCS:.c=.o)

all: $(TARGET)

$(TARGET): $(OBJS) $(LIBS)
	$(CC) $(CFLAGS) -o $@ $(OBJS) $(LIBS)

$(OBJS): network.h

%.o: %.c
	$(CC) $(CFLAGS) -c $< -o $@

clean:
	rm -f $(TARGET) $(OBJS)

.PHONY: all clean