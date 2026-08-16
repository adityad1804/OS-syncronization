CXX      ?= g++
CXXFLAGS ?= -std=c++17 -Wall -Wextra -O2 -pthread -Iinclude
LDFLAGS  ?= -pthread

SRC_DIR  := src
BIN_DIR  := bin

SOURCES  := $(wildcard $(SRC_DIR)/*.cpp)
BINARIES := $(patsubst $(SRC_DIR)/%.cpp,$(BIN_DIR)/%,$(SOURCES))

.PHONY: all clean run tsan asan

all: $(BINARIES)

$(BIN_DIR)/%: $(SRC_DIR)/%.cpp include/semaphore.hpp include/util.hpp
	@mkdir -p $(BIN_DIR)
	$(CXX) $(CXXFLAGS) $< -o $@ $(LDFLAGS)

# Run every solution in sequence.
run: all
	@for b in $(BINARIES); do \
		echo ""; \
		./$$b; \
	done

# Rebuild under ThreadSanitizer to check for data races.
tsan: CXXFLAGS += -fsanitize=thread -g -O1
tsan: LDFLAGS  += -fsanitize=thread
tsan: clean all

# Rebuild under AddressSanitizer.
asan: CXXFLAGS += -fsanitize=address,undefined -g -O1
asan: LDFLAGS  += -fsanitize=address,undefined
asan: clean all

clean:
	rm -rf $(BIN_DIR)
