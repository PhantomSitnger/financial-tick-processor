
CXX = g++
CXXFLAGS = -Wall -Wextra -pthread -std=c++11
LDFLAGS = -lrt -pthread

SRC_DIR = src
BIN_DIR = .

TARGETS = $(BIN_DIR)/dispatcher $(BIN_DIR)/ingester $(BIN_DIR)/processor $(BIN_DIR)/reporter

.PHONY: all clean directories

all: directories $(TARGETS)

directories:
	mkdir -p logs

$(BIN_DIR)/dispatcher: $(SRC_DIR)/dispatcher.cpp $(SRC_DIR)/common/common.h
	$(CXX) $(CXXFLAGS) -o $@ $< $(LDFLAGS)

$(BIN_DIR)/ingester: $(SRC_DIR)/ingester.cpp $(SRC_DIR)/common/common.h
	$(CXX) $(CXXFLAGS) -o $@ $< $(LDFLAGS)

$(BIN_DIR)/processor: $(SRC_DIR)/processor.cpp $(SRC_DIR)/common/common.h
	$(CXX) $(CXXFLAGS) -o $@ $< $(LDFLAGS)

$(BIN_DIR)/reporter: $(SRC_DIR)/reporter.cpp $(SRC_DIR)/common/common.h
	$(CXX) $(CXXFLAGS) -o $@ $< $(LDFLAGS)

clean:
	rm -f $(TARGETS)
	rm -f logs/*.log
	@echo "Note: Use 'make clean-all' to clean IPC resources"

clean-all: clean
	rm -f /tmp/os_fifo
	-shm_unlink /os_shm 2>/dev/null || true
	-sem_unlink /os_sem 2>/dev/null || true
	@echo "IPC resources cleaned"
