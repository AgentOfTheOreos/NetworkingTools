# Compiler and flags
CC = gcc
CFLAGS = -Wall -Wextra

# Directories
SRC_DIR = src
OBJ_DIR = obj

# Source files
SRCS = $(wildcard $(SRC_DIR)/*.c)
OBJS = $(SRCS:$(SRC_DIR)/%.c=$(OBJ_DIR)/%.o)

# Executable names
MAIN = nettools
PING = ping
TRACEROUTE = traceroute
DISCOVERY = discovery
TUNNEL = tunnel

# All executables
EXECUTABLES = $(MAIN) $(PING) $(TRACEROUTE) $(DISCOVERY) $(TUNNEL)

# Default target
all: $(OBJ_DIR) $(EXECUTABLES)

# Create object directory
$(OBJ_DIR):
	mkdir -p $(OBJ_DIR)

# Main program
$(MAIN): $(OBJ_DIR)/main.o $(OBJ_DIR)/ping.o $(OBJ_DIR)/traceroute.o $(OBJ_DIR)/discovery.o $(OBJ_DIR)/tunnel.o
	$(CC) $(CFLAGS) $^ -o $@

# Individual tools
$(PING): $(OBJ_DIR)/ping_standalone.o
	$(CC) $(CFLAGS) $^ -o $@

$(TRACEROUTE): $(OBJ_DIR)/traceroute_standalone.o
	$(CC) $(CFLAGS) $^ -o $@

$(DISCOVERY): $(OBJ_DIR)/discovery_standalone.o
	$(CC) $(CFLAGS) $^ -o $@

$(TUNNEL): $(OBJ_DIR)/tunnel_standalone.o
	$(CC) $(CFLAGS) $^ -o $@

# Rule for regular object files (non-standalone)
$(OBJ_DIR)/%.o: $(SRC_DIR)/%.c
	$(CC) $(CFLAGS) -c $< -o $@

# Rule for standalone object files
$(OBJ_DIR)/%_standalone.o: $(SRC_DIR)/%.c
	$(CC) $(CFLAGS) -DSTANDALONE -c $< -o $@

# Clean target
clean:
	rm -rf $(OBJ_DIR) $(EXECUTABLES)

# Run target
run: $(MAIN)
	sudo ./$(MAIN)

# Help target
help:
	@echo "Available targets:"
	@echo "  make        - Build all executables"
	@echo "  make clean  - Remove all generated files"
	@echo "  make run    - Build and run the main program"
	@echo "  make help   - Show this help message"

.PHONY: all clean run help