all: compiler.out

compiler.out: y.tab.c lex.yy.c src/ast.c include/ast.h
	mkdir -p bin
	gcc lex.yy.c y.tab.c src/ast.c -o bin/compiler.out

lex.yy.c: src/compiler.l
	flex src/compiler.l

y.tab.c y.tab.h: src/compiler.y
	yacc -d src/compiler.y

clean:
	rm -f bin/compiler.out lex.yy.c y.tab.c y.tab.h
