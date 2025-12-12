# Compiler and flags
CC = gcc
CFLAGS = -Wall -Wextra -pthread
SRC_DIR = src
BUILD_DIR = build
TARGET = webserver

# Source files and object files
SRCS = $(wildcard $(SRC_DIR)/*.c)
OBJS = $(patsubst $(SRC_DIR)/%.c, $(BUILD_DIR)/%.o, $(SRCS))
DEPS = $(OBJS:.o=.d)

# Default target
all: $(TARGET)

# Release target
release: CFLAGS += -O3
release: clean all

# Debug target
debug: CFLAGS += -g
debug: clean all

# Build target
$(TARGET): $(OBJS)
	$(CC) $(CFLAGS) -o $@ $^

# Compiling source files
$(BUILD_DIR)/%.o: $(SRC_DIR)/%.c
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) -MMD -MP -c $< -o $@

# Clean up
clean:
	rm -rf $(BUILD_DIR) $(TARGET)

# Run the server
run: all
	./$(TARGET)

# Test placeholder
test:
	@echo "No tests defined yet."

# Valgrind
valgrind: all
	valgrind --leak-check=full ./$(TARGET)

# Helgrind
helgrind: all
	valgrind --tool=helgrind ./$(TARGET)

-include $(DEPS)

.PHONY: all clean run test debug release valgrind helgrind
