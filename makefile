CC = g++
CFLAGS = -std=c++17 -g

OBJ = main.o emulate.o 3d.o layer.o
TARGET = main

$(TARGET): $(OBJ)
	$(CC) $(CFLAGS) -o $@ $(OBJ)

all: $(TARGET)

clean:
	rm -f *.o
	rm -f $(TARGET)