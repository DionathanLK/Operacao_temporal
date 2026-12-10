CC         = gcc
CFLAGS     = -std=c11 -Wall -Wextra -pedantic -g
TARGET     = op_temporal
GEN_TARGET = gerador
HEADER     = OpTemporal.h
SRCS       = main.c entidades.c avl.c chamados.c equipes.c historico.c central.c
OBJS       = $(SRCS:.c=.o)
GEN_SRC    = gerador.c
GEN_OBJ    = $(GEN_SRC:.c=.o)

ifeq ($(OS),Windows_NT)
    EXT = .exe
    ifeq ($(findstring sh.exe,$(SHELL)),sh.exe)
        RM         = rm -f
        RUN_PREFIX = ./
    else
        RM         = del /Q /F
        RUN_PREFIX =
    endif
else
    EXT        =
    RM         = rm -f
    RUN_PREFIX = ./
endif

BIN     = $(TARGET)$(EXT)
GEN_BIN = $(GEN_TARGET)$(EXT)

.PHONY: all dados run run-dados valgrind clean

all: $(BIN) $(GEN_BIN)

$(BIN): $(OBJS)
	$(CC) $(CFLAGS) -o $@ $(OBJS)

$(GEN_BIN): $(GEN_OBJ)
	$(CC) $(CFLAGS) -o $@ $(GEN_OBJ)

gerador.o: $(GEN_SRC)
	$(CC) $(CFLAGS) -c $< -o $@

%.o: %.c $(HEADER)
	$(CC) $(CFLAGS) -c $< -o $@

dados: $(GEN_BIN)
	$(RUN_PREFIX)$(GEN_BIN) dados.txt

run: $(BIN)
	$(RUN_PREFIX)$(BIN)

run-dados: $(BIN) dados
	$(RUN_PREFIX)$(BIN) dados.txt

valgrind: $(BIN)
	valgrind --leak-check=full --show-leak-kinds=all --track-origins=yes ./$(BIN)

clean:
	-$(RM) $(OBJS) $(GEN_OBJ) $(BIN) $(GEN_BIN)
