CC = gcc
CFLAGS = -std=c11 -Wall -Wextra -g

# nazov finalneho programu
TARGET = ifj_projekt

# subory v aktualnom priecinku
SRCS = $(wildcard src/*.c)
HEADERS = $(wildcard src/*.h)

# odvodi nazvy .o suborov
OBJS = $(SRCS:.c=.o)

.PHONY: all build check build-check format clean help

all: build

build: $(TARGET)

# spojenie vsetkych .o suborov do jedneho programu
$(TARGET): $(OBJS)
	$(CC) $(CFLAGS) -o $(TARGET) $(OBJS)

# preklad .c suborov na .o soubor
src/%.o: src/%.c $(HEADERS)
	$(CC) $(CFLAGS) -c $< -o $@

check:
	clang-format --dry-run --Werror $(SRCS) $(HEADERS)

build-check: check build

format:
	clang-format -i $(SRCS) $(HEADERS)

clean:
	rm -f src/*.o $(OBJS) $(TARGET)

help:
	@echo "=== Dostupne prikazy: ==="
	@echo "make			- Prevede cil 'build'"
	@echo "make build	- Zkompiluje projekt do programu 'ifj_projekt'"
	@echo "make check	- Skontroluje kod"
	@echo "make build-check	- Skontroluje kod a nasledne ho skompiluje"
	@echo "make format	- Automaticky sformatuje vsetky .c a .h subory"
	@echo "make clean	- Smaze vsechny .o soubory a samotny program"
	@echo "make help	- Zobrazi napovedu"
	