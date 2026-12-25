# FSound - Copyright (c) 2026 Francis C Bullen. SPDX-License-Identifier: MIT (see LICENSE)
#
#   make            FSOUND.PRG (68000) and FSND030.PRG (68030 to 68060)
#   make test       runs test/run.py on the simulated Atari
#   make clean
#
# FSound is a SpIDE project. It is built with spcc and spasm from the spasm
# project beside this folder (SPASM to change that), so that all it needs is
# this computer's C compiler. FSOUND.PRJ opens in SpIDE on the Atari too.

SPASM  ?= ../spasm
PYTHON ?= python3
BIN     = $(abspath $(SPASM))/bin
LIB     = $(abspath $(SPASM))/lib
SRC     = $(wildcard *.C *.H *.FRM *.IMG) FSOUND.PRJ
STACK   = 32768
PRGS    = FSOUND.PRG FSND030.PRG

all: $(PRGS)

FLAGS_FSOUND    =
FLAGS_FSND030 = -m68030

%.PRG: $(SRC) $(wildcard $(LIB)/*.c $(LIB)/*.h)
	@test -x $(BIN)/spcc || $(MAKE) -C $(SPASM) tools library
	@mkdir -p build/$*
	@cp $(SRC) build/$*/
	cd build/$* && $(BIN)/spform "-L$(LIB)" FSOUND.PRJ
	cd build/$* && $(BIN)/spcc $(FLAGS_$*) @BUILD.RSP
	$(BIN)/spasm -quiet -nosym -DSTACK=$(STACK) -Ftos -tos-flags=7 -o $@ build/$*/BUILD.S
	@ls -l $@

test: all
	$(PYTHON) -W ignore test/run.py "$(abspath $(SPASM))" FSOUND.PRG
	EMU_CPU=68030 $(PYTHON) -W ignore test/run.py "$(abspath $(SPASM))" FSND030.PRG


clean:
	rm -rf build $(PRGS)

