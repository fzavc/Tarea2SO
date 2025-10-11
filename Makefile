CXX = g++
CXXFLAGS = -std=c++17 -Wall -Wextra -pthread -Wno-deprecated-declarations
TARGET = lab2
SRC = LAB2_Flores_Zavala.cpp

all: $(TARGET)

$(TARGET): $(SRC)
	$(CXX) $(CXXFLAGS) $(SRC) -o $(TARGET)

clean:
	rm -f $(TARGET) *.o

run: $(TARGET)
	@echo "Ejecutando con 12 dias por defecto..."
	./$(TARGET) 12
