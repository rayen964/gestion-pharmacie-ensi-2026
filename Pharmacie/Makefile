CC = gcc
CFLAGS = -std=c99 -Wall -Wextra -Werror -pedantic
MODULES = utils.c lot.c medicament.c historique.c vente.c stats.c sauvegarde.c coherence.c
TESTS = $(MODULES) tests/test.c

pharmacie: main.c $(MODULES) *.h
	$(CC) $(CFLAGS) main.c $(MODULES) -o $@

# Interface web (HTML + CSS)
ifeq ($(OS),Windows_NT)
LIBS = -lws2_32
endif

pharmacie_web: web.c $(MODULES) *.h
	$(CC) $(CFLAGS) web.c $(MODULES) -o $@ $(LIBS)

web: pharmacie_web
	./pharmacie_web

test: $(TESTS) *.h
	rm -rf build && mkdir build
	$(CC) $(CFLAGS) -DTEST -I. $(TESTS) -o build/tests
	cd build && ./tests

# AddressSanitizer + UndefinedBehaviorSanitizer (Linux / macOS)
asan: $(TESTS) *.h
	rm -rf build && mkdir build
	$(CC) $(CFLAGS) -g -fsanitize=address,undefined -fno-sanitize-recover=all -DTEST -I. $(TESTS) -o build/tests
	cd build && ./tests

valgrind: $(TESTS) *.h
	rm -rf build && mkdir build
	$(CC) $(CFLAGS) -g -DTEST -I. $(TESTS) -o build/tests
	cd build && valgrind --leak-check=full --error-exitcode=1 ./tests

clean:
	rm -rf pharmacie pharmacie_web build

.PHONY: web test asan valgrind clean
