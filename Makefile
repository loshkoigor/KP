CC      = gcc
CFLAGS  = -std=c11 -Wall -Wextra -Wpedantic -O2

.PHONY: test unit clean

archive: src/main.c
	$(CC) $(CFLAGS) -o archive src/main.c

test: archive
	sh tests/run_tests.sh

unit_tests: tests/unit_tests.c src/main.c
	$(CC) $(CFLAGS) -o unit_tests tests/unit_tests.c

unit: unit_tests
	./unit_tests

clean:
	rm -f archive archive.exe archive.txt unit_tests
