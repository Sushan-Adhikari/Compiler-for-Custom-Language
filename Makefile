CC     ?= cc
CFLAGS ?= -std=c11 -O1 -g -Wall -Wextra -D_POSIX_C_SOURCE=200809L
BISON  ?= bison
GEN    := build/sil.tab.c build/lex.yy.c
SRC    := src/ast.c src/ir.c src/optimise.c src/mips.c $(GEN)
N      ?= 1000

all: build/sil

build/sil.tab.c: src/sil.y
	@mkdir -p build
	$(BISON) -Werror=conflicts-sr -Werror=conflicts-rr -d -o $@ $<
build/lex.yy.c: src/sil.l build/sil.tab.c
	flex -o $@ $<
build/sil: $(SRC) src/ast.h src/ir.h
	$(CC) $(CFLAGS) -Isrc -Ibuild $(SRC) -o $@

# the same programs, checked in the simulator that the web page uses
test: build/sil
	python3 tests/random_programs.py $(N)
	node --test tests/simulator.test.mjs
# and as real MIPS programs (needs gcc-mips-linux-gnu and qemu-user)
test-mips: build/sil
	python3 tests/random_programs.py $(N)
	python3 tests/real_mips.py

web: $(SRC) src/ast.h src/ir.h
	@mkdir -p site/examples
	cp web/* site/ && cp examples/*.sil site/examples/
	emcc -O2 -D_POSIX_C_SOURCE=200809L -Isrc -Ibuild $(SRC) -o site/sil.js -sMODULARIZE=1 -sEXPORT_ES6=1 -sENVIRONMENT=web,node \
	  -sINVOKE_RUN=0 -sEXPORTED_RUNTIME_METHODS=callMain,FS

serve: web
	python3 -m http.server 8016 --directory site

clean:
	rm -rf build site
.PHONY: all test test-mips web serve clean
