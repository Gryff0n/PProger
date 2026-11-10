#include <iostream>
#include <stdio.h>
#include <stdlib.h>
#include <mpi.h>

#include "monde.hpp"

using namespace std;

// Taille de la partie 'utile' de la Struct Ile générée par root 'mise à plat' : (int, char[10], int) 
#define sheet (2*sizeof(int)+10)

/** @brief Sert à 'aplatir' les informations d'ile dans un char* colis.

  @param const Ile* ile - Ile dont on souhaite récupérer l'id (num), le nom et son nb_hab.
  @param char* colis - Pointeur vers l'emplacement où écrire ces informations.
*/
static void emballer(const ile* ile, char* colis) {
    memcpy(colis, &ile->num, sizeof(int));
    memcpy(colis+sizeof(int), ile->nom, 10);
    memcpy(colis+sizeof(int)+10, &ile->nb_hab, sizeof(int));
}

/** @brief Sert à récupérer les informations d'un char* colis et les stocker dans l'ile.

  @param char* colis - Pointeur vers l'emplacement trouver les informations.
  @param const Ile* ile - Ile dans laquelle on souhaite stocker l'id (num), le nom et son nb_hab.
*/
static void deballer(const char* colis, ile* ile) {
    memcpy(&ile->num, colis, sizeof(int));
    memcpy(ile->nom, colis+sizeof(int), 10);
    memcpy(&ile->nb_hab, colis+sizeof(int)+10, sizeof(int));
}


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
// Tableau des informations utiles [0-tailleDuTableau, 1-nombreTotalIles]
    int tinfos = 2;
    int* infos = new int[tinfos];
// Lecture du fichier par le precessus root et initialisation du MegaMonde
    if (pid==root) {
        mm = generation(fichier/*"monde1.txt"*/);
        infos[0] = tinfos;
        infos[1] = mm->nb_iles;
    }   MPI_Bcast(infos, tinfos, MPI_INT, root, MPI_COMM_WORLD);

// Tableau des données du MegaMonde 'mises à plat', utile uniquement pour root
    char* sendBuff = new char[infos[1]*sheet];
    if (pid==root) {
        for (int i=0; i<infos[1]; i++)
            emballer(mm->mes_iles[i], sendBuff+(i*sheet));
    }

// Calcul du nombre d'iles que le processus va devoir gérer (nombre d'iles/nprocs) + excedant pour Scatterv
    int nbIles = (infos[1]/nprocs), surplus = (infos[1]%nprocs), pos = 0;

    int* sendCounts = new int[nprocs]; //BYTE
    int* displs = new int(nprocs); //BYTE
    int* monNbIle = new int(nprocs);

    for (int i=0; i<nprocs; i++) {
        monNbIle[i] = nbIles + (i < surplus ? 1 : 0);
        sendCounts[i] = monNbIle[i] * (int) sheet;
        displs[i] = pos;
        pos += sendCounts[i];
    }   char* recvBuff = new char[sendCounts[pid]];

// Génération du monde local
    struct monde* mondeLocal = (struct monde*) malloc(sizeof(struct monde));  // Récup monde.cpp
    mondeLocal->mes_iles = (struct ile**) malloc(monNbIle[pid]*sizeof(struct ile*)); // Récup monde.cpp
    for (int i=0; i<monNbIle[pid]; i++) {
        mondeLocal->mes_iles[i] = (struct ile*)malloc(sizeof(struct ile)); // Récup monde.cpp
    }

// Partage du tableau sendBuff
    MPI_Scatterv(sendBuff, sendCounts, displs, MPI_BYTE, recvBuff, sendCounts[pid], MPI_BYTE, root, MPI_COMM_WORLD);
    for (int i=0; i<monNbIle[pid]; i++) {
        deballer(recvBuff+(i*sheet), mondeLocal->mes_iles[i]);
    }
    for (int i=0; i<monNbIle[pid]; i++)
        cout << "PID : " << pid << " : " << mondeLocal->mes_iles[i]->num << " " << mondeLocal->mes_iles[i]->nom << " " << mondeLocal->mes_iles[i]->nb_hab << endl;


//  affichage_monde(mm); - Désactivé, ne sera pas utilisé tant qu'on ne regroupe pas les informations
    delete [] infos, sendBuff, sendCounts, displs, monNbIle, recvBuff;
    liberer_monde(&mondeLocal);
    if (pid==root)
        liberer_monde(&mm);
    MPI_Finalize();
    return EXIT_SUCCESS;
}