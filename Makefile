CC = gcc
CFLAGS = -Wall -Wextra -std=c99
TARGET = complac

SRCS = main.c lex.c parser.c symtab.c diag.c opt.c log.c gerador.c
OBJS = $(SRCS:.c=.o)

all: $(TARGET)

$(TARGET): $(OBJS)
	$(CC) $(CFLAGS) -o $(TARGET) $(OBJS)

%.o: %.c
	$(CC) $(CFLAGS) -c $< -o $@

clean:
	rm -f $(OBJS) $(TARGET) complac.exe *.tk *.ts *.trc *.mepa

.PHONY: all clean