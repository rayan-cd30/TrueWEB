CC       = gcc
CFLAGS   = -O2 -Wall -Wextra -std=c11 -Iinclude -Isrc
TARGET   = log_parser
BUILDDIR = build

SRCS = src/main.c \
       src/line_parser/line_parser.c \
       src/json_writer/json_writer.c \
       src/file_processor/file_processor.c \
       src/manifest/manifest.c \
       src/log_helper/log_helper.c

OBJS = $(patsubst src/%.c, $(BUILDDIR)/%.o, $(SRCS))

all: $(TARGET)

$(TARGET): $(OBJS)
	$(CC) $(CFLAGS) -o $@ $^

$(BUILDDIR)/%.o: src/%.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c -o $@ $<

clean:
	rm -rf $(BUILDDIR) $(TARGET)

.PHONY: all clean