CC = gcc
CFLAGS = -Wall -Wextra -std=c11 -pthread -O2 -g
LDFLAGS = -lncurses -lpthread

TARGET = diskutil
SOURCES = $(wildcard *.c)
OBJECTS = $(SOURCES:.c=.o)

.PHONY: all clean install

all: $(TARGET)

$(TARGET): $(OBJECTS)
	$(CC) $(OBJECTS) -o $@ $(LDFLAGS)

%.o: %.c
	$(CC) $(CFLAGS) -c $< -o $@

clean:
	rm -f *.o $(TARGET)

install: $(TARGET)
	sudo cp $(TARGET) /usr/local/bin/

debug: CFLAGS += -DDEBUG -fsanitize=address
debug: $(TARGET)

.PHONY: test
test: $(TARGET)
	./$(TARGET) .