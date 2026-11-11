CC = gcc
CFLAGS = -std=gnu11 -Wall -Wextra -Wno-unused-parameter -Wno-sign-compare 	-I../../common/inc 	-I$(SDK_TOP)/osdrv/interdrv/include/chip/cv190x/uapi/isp 	-I$(SDK_TOP)/osal/include 	-I.
LDFLAGS =

SDK_TOP ?= $(abspath ../../../../../..)

SRC = ../vi_tile_calc.c
TARGET = vi_tile_calc_test
PROGS = $(TARGET) ae_probe drc_probe

all: $(PROGS)

$(TARGET): $(SRC) vi_tile_calc_test.c vi_tile_shim.h
	$(CC) $(CFLAGS) $(LDFLAGS) -o $@ $(SRC) vi_tile_calc_test.c

ae_probe: $(SRC) ae_probe.c
	$(CC) $(CFLAGS) $(LDFLAGS) -o $@ $(SRC) ae_probe.c

drc_probe: $(SRC) drc_probe.c
	$(CC) $(CFLAGS) $(LDFLAGS) -o $@ $(SRC) drc_probe.c

test: $(TARGET)
	./$(TARGET)

clean:
	rm -f $(PROGS)

.PHONY: all test clean
#8 tile drc ldci lsc clsc ae cnr
