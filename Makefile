CXX      = g++
CXXFLAGS = -std=c++17 -Wall -Wextra -g
SRC_DIR  = src
SRCS     = $(SRC_DIR)/main.cpp \
           $(SRC_DIR)/board.cpp \
           $(SRC_DIR)/movegen.cpp \
           $(SRC_DIR)/notation.cpp
TARGET   = chess

.PHONY: all clean

all: $(TARGET)

$(TARGET): $(SRCS)
	$(CXX) $(CXXFLAGS) -o $@ $^

clean:
	rm -f $(TARGET)
