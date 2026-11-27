#include <iostream>
#include <stdio.h>
#include <stdlib.h>
#include <mpi.h>
#include <cmath>

#include "monde.hpp"

using namespace std;

// Taille de la partie 'utile' de la Struct Ile générée par root 'mise à plat' : (int, char[10], int)
#define sheet (2*sizeof(int)+10)
#define monIle (mondeLocal->mes_iles)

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

static void calculGini(ile* ile){
    int n = ile->nb_hab;
    //si une ile est inhabittée ¯\(ツ)/¯
    if(n<=0) {
      ile->gini = 0.0f;
      return;
    }
    double somme = 0.0;
    double ecarts = 0.0;

    //pour chaque habitant
    for(int i = 0; i<n; i++) {
      double ri = ile-> liste_hab[i] -> revenu;
      somme += ri;  //on ajoute son revenu a la somme
      for(int j=0; j<n; j++) {
        // fabs(x) <=> valeur absolu du float x
        ecarts += fabs(ri - ile->liste_hab[j]->revenu); //et on ajoute son écart de revenu par rapport aux autres habitants
      }
    }

    double M = somme / n;  //donc le revenu moyen
    double E = ecarts / ((double)n*n); //l'écart moyen entre 2 habitants

    ile->gini = (M > 0.0) ? (float)(E / (2.0 * M)) : 0.0f; //garde fou pour éviter une potentielle division par 0.
}

/** @brief Fonction compareTo pour le QuickSort
    DISCLAIMER : source aide Claude car je galérais avec les pointeurs

    @param Quicksort qui gère
 */
int compare(const void* a, const void* b) {
    const struct habitant* ha = *(const struct habitant * const *)a;
    const struct habitant* hb = *(const struct habitant * const *)b;
    // ne pas renvoyer directement ha->revenu - hb->revenu à cause du cast float > int
    return ha->revenu > hb->revenu ? 1 : -1;
}

/** @brief Fonction qui trie ile->liste_hab selon leur revenu et renvoie la médiane

    @param ile* ile - pointeur vers l'ile dont on souhaite trier et calculer la médiane
*/
static float median(ile* ile) {
    qsort(ile->liste_hab, ile->nb_hab , sizeof(struct habitant *), compare); // On trie liste_hab
    return ile->liste_hab[ile->nb_hab/2]->revenu; // On prends la personne au centre du tableau
}

/** @brief Renvoie le plus grand jet d'un dé de valeur dice sur nb lancés

    @param int dice : Nombre de faces du dé
    @param int nb : nombre de lancés à effectuer
 */
static int roll(int dice, int nb) {
    int res = 0;
    for (int i=0; i<nb; i++) {
        int roll = 1 + (int) (rand() % dice);
        if (res<roll)
            res = roll;
    }
    return res;        
}

int main(int argc, char** argv) {
// Initialisation de l'environnement MPI
    int pid, nprocs;
    MPI_Init(&argc, &argv);
    MPI_Comm_rank(MPI_COMM_WORLD, &pid);
    MPI_Comm_size(MPI_COMM_WORLD, &nprocs);

    if (argc < 3) {
      if (pid == 0) fprintf(stderr, "usage: %s fichier root\n", argv[0]);
      MPI_Finalize();
      return EXIT_FAILURE;
    }

// Récupération des variables en ligne de commande
    char* fichier = argv[1];
    int root = atoi(argv[2]);
    struct monde* mm;
    int annee = 1;
    srand(time(nullptr) + pid);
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
    int* displs = new int[nprocs]; //BYTE
    int* monNbIle = new int[nprocs];

    for (int i=0; i<nprocs; i++) {
        monNbIle[i] = nbIles + (i < surplus ? 1 : 0);
        sendCounts[i] = monNbIle[i] * (int) sheet;
        displs[i] = pos;
        pos += sendCounts[i];
    }   char* recvBuff = new char[sendCounts[pid]];

// Génération du monde local
    struct monde* mondeLocal = (struct monde*) malloc(sizeof(struct monde));  // Récup monde.cpp
    mondeLocal->mes_iles = (struct ile**) malloc(monNbIle[pid]*sizeof(struct ile*)); // Récup monde.cpp
    mondeLocal->nb_iles = monNbIle[pid];
    mondeLocal->mat_adj = (int*) malloc(monNbIle[pid] * infos[1] * sizeof(int));
    for (int i=0; i<monNbIle[pid]*infos[1]; i++)
        mondeLocal->mat_adj[i] = 7;
    mondeLocal->inflation = inflation_initiale;
    for (int i=0; i<monNbIle[pid]; i++) {
        monIle[i] = (struct ile*)malloc(sizeof(struct ile)); // Récup monde.cpp
        monIle[i]->inflation = inflation_initiale;
    }

// Partage du tableau sendBuff
    MPI_Scatterv(sendBuff, sendCounts, displs, MPI_BYTE, recvBuff, sendCounts[pid], MPI_BYTE, root, MPI_COMM_WORLD);
    for (int i=0; i<monNbIle[pid]; i++)
        deballer(recvBuff+(i*sheet), monIle[i]);

    pos = 0;
    for (int i=0; i<nprocs; i++) { // Réutilisation de sendCounts et displs pour le nouveau scatter mat_adj
        sendCounts[i] = monNbIle[i]*infos[1];
        displs[i] = pos;
        pos += sendCounts[i];
    }
    int* sendMatrice = NULL;
    if (pid==root)
        sendMatrice = mm->mat_adj;
    MPI_Scatterv(sendMatrice, sendCounts, displs, MPI_INT, mondeLocal->mat_adj, sendCounts[pid], MPI_INT, root, MPI_COMM_WORLD);


// Initialisation du monde local
    for (int i=0; i<monNbIle[pid]; i++){
        monIle[i]->liste_hab = (struct habitant**) malloc(monIle[i]->nb_hab*sizeof(struct habitant*));
        for (int j=0; j<monIle[i]->nb_hab; j++)
            monIle[i]->liste_hab[j] = creation_habitant(monIle[i]->nom,j);
    }

    //variables ajoutées pour le 2.1

    int nbTotal = infos[1];
    float* giniLocal  = new float[monNbIle[pid]];
    float* giniGlobal = new float[nbTotal];
    int*   countsG    = new int[nprocs];
    int*   displsG    = new int[nprocs];
    float* medianLocal = new float[monNbIle[pid]];
    float* medianGlobal = new float[infos[1]];
    int* matLocal = new int[monNbIle[pid]*infos[1]];
    int* matGlobal = new int[infos[1]*infos[1]];

    int p0 = 0;
    for (int p=0; p<nprocs; p++) {
        countsG[p] = monNbIle[p];
        displsG[p] = p0;
        p0 += monNbIle[p];
    }


    while (annee < 6) {
// Niveau 1 Fait [1,2,3,4,5,6]
    for (int i=0; i<monNbIle[pid]; i++){ // Pour chacune de mes iles
     // Mort puis naissance de 5% max des habitants
       int maxMorts = (int)(monIle[i]->nb_hab * 0.05);
       int nbMorts  = (maxMorts > 0) ? rand() % (maxMorts + 1) : 0;

        for (int a=0; a<nbMorts; a++) {
            int idMort = rand()%monIle[i]->nb_hab;
            struct habitant* h = monIle[i]->liste_hab[idMort];
            size_t len = strlen(h->nom);
            snprintf(h->nom + len, sizeof(h->nom) - len, "%d", annee);
            h->age = -1;
            h->revenu = 0.0;                       // changement du nom, peut etre à revoir
        }

        // 5 : indexation des revenu sur l'inflation
        for (int a=0; a<monIle[i]->nb_hab; a++) {
            struct habitant* h = monIle[i]->liste_hab[a];
            if (h->age >= 18)
                h->revenu *= (1.0f + monIle[i]->inflation / 100.0f);
        }

     // Vieillissement à la fin d'une itération
        for (int a=0; a<monIle[i]->nb_hab; a++) { // Pour chaque habitant de cette ile
            monIle[i]->liste_hab[a]->age++;
            if (monIle[i]->liste_hab[a]->age >= 18 && monIle[i]->liste_hab[a]->revenu == 0) // S'il devient majeur on initialise son revenu
                monIle[i]->liste_hab[a]->revenu = revenu_min + ((float)rand()/(float)RAND_MAX)*(float)(revenu_max-revenu_min); // Récup monde.cpp
        }
        calculGini(monIle[i]); // MaJ du coef de gini pour l'ile
    }

// Niveau 2
    // Exo 2.1 si une île voisine a un Gini supérieur, +5 % pour les moins de 25 ans
    for (int i=0; i<monNbIle[pid]; i++)
        giniLocal[i] = monIle[i]->gini;

    MPI_Allgatherv(giniLocal, monNbIle[pid], MPI_FLOAT,
                giniGlobal, countsG, displsG, MPI_FLOAT, MPI_COMM_WORLD);

    if (pid == 0) {
        printf("Annee %d, Gini :", annee);
        for (int j=0; j<nbTotal; j++) printf(" %d:%.3f", j, giniGlobal[j]);
        printf("\n");
    }

    for (int i=0; i<monNbIle[pid]; i++) {
        bool voisineSuperieure = false;
        for (int j=0; j<nbTotal && !voisineSuperieure; j++)
            if (mondeLocal->mat_adj[i*nbTotal + j] == 1 && giniGlobal[j] > monIle[i]->gini)
                voisineSuperieure = true;

        if (voisineSuperieure)
            for (int a=0; a<monIle[i]->nb_hab; a++) {
                struct habitant* h = monIle[i]->liste_hab[a];
                if (h->age < 25)
                    h->revenu *= 1.05f;
            }
    }

    // 2.2 Tous les 5 ans, calcul médiane et si diff entre voisin alors roll des ponts
    if (annee%5==0) {
        for (int i=0; i<monNbIle[pid]; i++)  // Pour chacune de mes iles je trie et calcule la médiane
            medianLocal[i] = median(monIle[i]);
        MPI_Allgatherv(medianLocal, monNbIle[pid], MPI_FLOAT, medianGlobal, countsG, displsG, MPI_FLOAT, MPI_COMM_WORLD);
    // Toutes les médiannes sont maintenant connues, on peux comparer
        for (int i=0; i<monNbIle[pid]; i++) {
            for (int j=0; j<nbTotal; j++) {
                matLocal[i*nbTotal + j] = 0;
                if (mondeLocal->mat_adj[i*nbTotal + j]==1) { // S'il y a un pont
                    if (medianLocal[i] > medianGlobal[j]*1.05) // Si ma médiane > 105% celle du voisin
                        matLocal[i*nbTotal + j] = roll(6,4); // 4 rolls pour essayer de détruire le pont
                    else if (medianLocal[i] < medianGlobal[j]*0.95) // Si ma médiane < 95% celle du voisin
                        matLocal[i*nbTotal + j] = roll(6,2); // 2 rolls pour essayer de sauver le pont
                } 
            }
        }
        
        p0 = 0; // Réutilisation de countsG et displs pour créer la matrice globale des lancés de dés
        for (int p=0; p<nprocs; p++) {
            countsG[p] = monNbIle[p]*infos[1];
            displsG[p] = p0;
            p0 += countsG[p];
        }   MPI_Allgatherv(matLocal, monNbIle[pid]*infos[1], MPI_INT, matGlobal, countsG, displsG, MPI_INT, MPI_COMM_WORLD);

        for (int i=0; i<monNbIle[pid]; i++) {
            for (int j=0; j<nbTotal; j++)
                if (matGlobal[monIle[i]->num*nbTotal + j]!=0) {
                 // Si ma médiane > 105% celle du voisin && que mon score est supérieur au sien
                    if (medianLocal[i] > medianGlobal[j]*1.05 && matGlobal[monIle[i]->num*nbTotal + j]>matGlobal[j*nbTotal + monIle[i]->num])
                        mondeLocal->mat_adj[i*nbTotal + j]=0; // retire le pont
                 // Si ma médiane < 95% celle du voisin && que mon score est inférieur au sien
                    else if (medianLocal[i] < medianGlobal[j]*0.95 && matGlobal[monIle[i]->num*nbTotal + j]<matGlobal[j*nbTotal + monIle[i]->num])
                        mondeLocal->mat_adj[i*nbTotal + j]=0; // retire le pont
                }
        }
    }



    if (pid==0 && monNbIle[pid] > 0) {
    //    cout << annee << " [" << medianGlobal[0] << ", " << medianGlobal[1] << ", "  << medianGlobal[2] << ", "<< medianGlobal[3] << ", " << medianGlobal[4] << ", " << medianGlobal[5] << ", " << medianGlobal[6] << ", "<< medianGlobal[7] << ", " << medianGlobal[8] << ", " << medianGlobal[9] << "]" << endl << endl;
    //    affichage_ile(monIle[0]);
    //    affichage_monde(mondeLocal);
    }
    annee++;
}   
 // Tests et print des matrices d'adjacences & rolls
/*        int* recvBuff2 = (pid==root) ? mm->mat_adj : NULL;
        p0 = 0;
        for (int p=0; p<nprocs; p++) {
            countsG[p] = monNbIle[p]*nbTotal;
            displsG[p] = p0;
            p0 += countsG[p];
        }   MPI_Gatherv(mondeLocal->mat_adj, monNbIle[pid]*nbTotal, MPI_INT, recvBuff2, countsG, displsG, MPI_INT, root, MPI_COMM_WORLD);
    if (pid==3)
        cout << "Ile 9 : " << median(mondeLocal->mes_iles[1]) << endl;
    if (pid==0) {
        cout << "Ile 0 : " << median(mondeLocal->mes_iles[0]) << endl;
        cout << "MATRICE ROLL GLOBALE : " << endl;
        for (int i=0; i<nbTotal; i++) {
            for (int j=0; j<nbTotal; j++) 
                cout << matGlobal[i*nbTotal + j];
            cout << endl;
        }
        cout << "MATRICE ADJ : " << endl;
        for (int i=0; i<nbTotal; i++) {
            for (int j=0; j<nbTotal; j++) 
                cout << mm->mat_adj[i*nbTotal + j];
            cout << endl;
        }
    }
*/


//  affichage_monde(mm); - Désactivé, ne sera pas utilisé tant qu'on ne regroupe pas les informations
    delete[] infos;
    delete[] sendBuff;
    delete[] sendCounts;
    delete[] displs;
    delete[] monNbIle;
    delete[] recvBuff;
    delete[] giniLocal;
    delete[] giniGlobal;
    delete[] countsG;
    delete[] displsG;
    delete[] medianLocal;
    delete[] medianGlobal;
    delete[] matLocal;
    delete[] matGlobal;

    liberer_monde(&mondeLocal);
    if (pid==root)
        liberer_monde(&mm);
    MPI_Finalize();
    return EXIT_SUCCESS;
}
