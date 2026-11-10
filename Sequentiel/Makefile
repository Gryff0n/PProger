MPICXX = mpic++
CFLAGS = 
all: main

%.o: %.cpp 
	$(MPICXX) -o $@ -c $< 

main: main.o monde.o
	$(MPICXX) -o $@ $^ 

run:
	@mpirun -np 4 ./main ./monde1.txt 0

clean:
	@rm -rf *.o

cleanall: clean
	@rm -rf main