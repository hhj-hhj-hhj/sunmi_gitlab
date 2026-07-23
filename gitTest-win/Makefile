CXX = clang++
CXXFLAGS = -Wall -std=c++2b -g -O0

TARGET = main
SRC = *.cpp

.PHONY: all clean

all: $(TARGET)

$(TARGET): $(SRC) 
	$(CXX) $(CXXFLAGS) -o $(TARGET) $(SRC)

clean:
	rm -f $(TARGET)
