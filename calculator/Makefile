# Makefile for calculator program
# Targets: all (build), clean (cleanup)

all: calculator.out

calculator.out: lex.yy.c calculator.tab.c
	@if [ ! -d ../compiler/bin ]; then mkdir -p ../compiler/bin; fi
	gcc -o calculator.out calculator.tab.c lex.yy.c -ly

calculator.tab.c calculator.tab.h: calculator.y
	bison -d calculator.y

lex.yy.c: calculator.l calculator.tab.h
	flex calculator.l

clean:
	rm -f calculator.tab.c calculator.tab.h lex.yy.c calculator.out
