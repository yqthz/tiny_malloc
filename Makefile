CC = gcc
CFLAGS = -Wall -Wextra -g -pthread

TARGET = test

all: $(TARGET) 

$(TARGET): tiny_malloc.o test.o
	$(CC) $(CFLAGS) -o $@ $^

%.o: %.c tiny_malloc.h
	$(CC) $(CFLAGS) -c -o $@ $<

run: $(TARGET)
	./$(TARGET)

clean:
	rm -f *.o $(TARGET)

.PHONY: all clean run