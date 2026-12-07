MPICXX = mpic++
CFLAGS = -std=c++17 -g -O0 -Wall
NP_VG    = 2
VG_FLAGS = --leak-check=full --show-leak-kinds=definite,indirect \
					 --track-origins=yes --log-file=valgrind.%p.log

all: main

%.o: %.cpp monde.hpp
	$(MPICXX) $(CFLAGS) -o $@ -c $<

main: main.o monde.o
	$(MPICXX) $(CFLAGS) -o $@ $^

run: main
	@clear
	@mpirun -np 4 ./main ./monde1.txt 0
	
run100: main
	@mpirun -np 4 ./main ./monde100.txt 0

valgrind: main
	@rm -f valgrind.*.log valgrind.out
	@echo ">>> valgrind sur $(NP_VG) processus (sortie du programme dans valgrind.out)..."
	@mpirun -np $(NP_VG) valgrind $(VG_FLAGS) ./main ./monde1.txt 0 > valgrind.out 2>&1
	@echo
	@echo "=== Fuites mémoire (totaux par processus) ==="
	@grep -H "definitely lost:" valgrind.*.log
	@echo "(les fuites de MPI_Init / MPI_Finalize viennent d'OpenMPI : à ignorer)"
	@echo
	@echo "=== Erreurs mémoire dans votre code ==="
	@if grep -H -E "Invalid|Mismatched|Conditional jump|Use of uninitialised" valgrind.*.log; then \
	    echo ">>> ERREURS TROUVÉES : détails dans valgrind.<pid>.log"; \
	else \
	    echo "Aucune : OK"; \
	fi

clean:
	@rm -rf *.o valgrind.*.log valgrind.out

cleanall: clean
	@rm -rf main

.PHONY: all run valgrind clean cleanall
