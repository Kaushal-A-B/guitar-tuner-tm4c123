CC      ?= gcc
CFLAGS  ?= -O2 -Wall -Wextra -Istubs
host_test: host_test.c stubs/regs.c ../firmware/main.c stubs/tm4c123gh6pm.h
	$(CC) $(CFLAGS) -o $@ host_test.c stubs/regs.c -lm

run: host_test
	./host_test

clean:
	rm -f host_test
.PHONY: run clean
