CC      = gcc
CFLAGS  = -std=c99 -Wall -Wextra
SRC     = src/main.c src/util.c src/students.c src/library.c src/complaints.c src/reports.c src/storage.c
LIB     = src/util.c src/students.c src/library.c src/complaints.c

campus: $(SRC) src/campus.h
	$(CC) $(CFLAGS) -o campus $(SRC)

bench: tools/benchmark.c $(LIB) src/campus.h
	$(CC) -std=c99 -O2 -Wall -Isrc -o bench tools/benchmark.c $(LIB)

# Runs the app in ./run so the sample data in ./data is never changed
run: campus
	mkdir -p run
	cp -n data/*.txt run/
	cd run && ../campus

test: campus
	sh tests/run_tests.sh

clean:
	rm -rf campus bench run

.PHONY: run test clean
