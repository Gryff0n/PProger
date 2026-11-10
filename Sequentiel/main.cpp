#include <iostream>
#include <stdio.h>
#include <stdlib.h>
#include <mpi.h>

#include "monde.hpp"

using namespace std;

int main(int argc, char** argv) {
// Initialisation de l'environnement MPI
    int pid, nprocs;
    MPI_Init(&argc, &argv);
    MPI_Comm_rank(MPI_COMM_WORLD, &pid);
    MPI_Comm_size(MPI_COMM_WORLD, &nprocs);
// Récupération des variables en ligne de commande
    char* fichier = argv[1];
    int root = atoi(argv[2]);
    struct monde* mm;
// Lecture du fichier par le precessus root et initialisation du MegaMonde
    if (pid==root) {
        mm = generation(fichier/*"monde1.txt"*/);
    }




//  affichage_monde(mm); - Désactivé, ne sera pas utilisé tant qu'on ne regroupe pas les informations
    if (pid==root)
        liberer_monde(&mm);
    MPI_Finalize();
    return EXIT_SUCCESS;
}