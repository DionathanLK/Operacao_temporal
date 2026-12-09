CC      = gcc
CFLAGS  = -std=c11 -Wall -Wextra -pedantic -g
TARGET  = op_temporal
HEADER  = OpTemporal.h
SRCS    = main.c entidades.c avl.c chamados.c equipes.c historico.c central.c
OBJS    = $(SRCS:.c=.o)

ifeq ($(OS),Windows_NT)
    EXT = .exe
    ifeq ($(findstring sh.exe,$(SHELL)),sh.exe)
        RM = rm -f
    else
        RM = del /Q /F
    endif
else
    EXT =
    RM  = rm -f
endif

BIN = $(TARGET)$(EXT)

.PHONY: all run valgrind clean

all: $(BIN)

$(BIN): $(OBJS)
	$(CC) $(CFLAGS) -o $@ $(OBJS)

%.o: %.c $(HEADER)
	$(CC) $(CFLAGS) -c $< -o $@

run: $(BIN)
	./$(BIN)

valgrind: $(BIN)
	valgrind --leak-check=full --show-leak-kinds=all --track-origins=yes ./$(BIN)

clean:
	-$(RM) $(OBJS) $(BIN)
