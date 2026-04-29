CC = gcc
FLEX = flex
BISON = bison

TARGET = compiler

SRC_DIR = src
INC_DIR = include

SRCS = $(SRC_DIR)/lex.l $(SRC_DIR)/parser.y
OBJS = lex.yy.o parser.tab.o

$(TARGET): $(OBJS)
	$(CC) -o $@ $^

lex.yy.c: $(SRC_DIR)/lex.l parser.tab.h
	$(FLEX) $<

parser.tab.c parser.tab.h: $(SRC_DIR)/parser.y
	$(BISON) -d $<

%.o: %.c
	$(CC) -I$(INC_DIR) -c $<

clean:
	rm -f $(TARGET) *.o lex.yy.c parser.tab.c parser.tab.h

.PHONY: clean