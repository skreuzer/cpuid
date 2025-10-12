CFLAGS += -std=c11 -Wall -Wextra -I. -g -D_DEFAULT_SOURCE
PREFIX ?= /var/cfengine/modules

SRC = cpuid.c

OBJ = $(SRC:.c=.o)
EXE = $(SRC:.c=)

.PHONY: all install clean

all: $(EXE)

%.o: %.c
	$(CC) $(CFLAGS) -c $< -o $@

$(EXE): $(OBJ)
	$(CC) $(CFLAGS) -o $@ $(OBJ)

install: $(EXE)
	install -m 755 $(EXE) $(PREFIX)

clean:
	rm -f $(OBJ) $(EXE)
