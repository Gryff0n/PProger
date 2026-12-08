#include <iostream>
#include <stdio.h>
#include <stdlib.h>
#include <mpi.h>
#include <cmath>
#include <cfloat>
#include <chrono>
#include <math.h>
#include <iomanip>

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
    for (int i=0; i<ile->nb_hab; i++) {
        if (ile->liste_hab[i]!=0)
            return ile->liste_hab[i+((ile->nb_hab-i)/2)]->revenu; // On prends la personne majeur au centre du tableau
    }
    return 0.0; // il n'y a que des enfants
}

/** Calcule la différence entre deux floats pour voir s'ils diffèrent de 50% ou plus

    @param float x,y - floats à comparer
    @return int - si x < y de 5%+ alors -1, si équivalent 0, si suppérieur de 5%+ alors 1
*/
static int diff(float x, float y) {
    float d = x - y;
    float max = fmaxf(x,y);
    if (fabs(d) <= 0.05 * max)
        return 0;
    return (d > 0.0) ? 1 : -1;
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

/** @brief Calcule le revenu moyen et l'âge moyen des habitants d'une ile.

    @param const ile* ile - ile à analyser
    @param float* revenuMoyen - [out] revenu moyen
    @param float* ageMoyen - [out] âge moyen
*/
static void calculMoyennes(const ile* ile, float* revenuMoyen, float* ageMoyen) {
    int n = ile->nb_hab;
    if (n <= 0) {
        *revenuMoyen = 0.0f;
        *ageMoyen = 0.0f;
        return;
    }
    double sommeRevenu = 0.0, sommeAge = 0.0;
    for (int i = 0; i < n; i++) {
        sommeRevenu += ile->liste_hab[i]->revenu;
        sommeAge    += ile->liste_hab[i]->age;
    }
    *revenuMoyen = (float)(sommeRevenu / n);
    *ageMoyen    = (float)(sommeAge / n);
}

/** @brief Renvoie le nombre ponts dans une matrie d'adjacence

    @param int taille - Longueur d'une arête de la matrice
    @param int* mat_adj - Tableau d'entiers dont on souhaite compter les ponts (représentés par un 1)
*/
static int nbPonts(int taille, const int* mat_adj) {
    int nb = 0;
    for (int i=0; i<taille; i++) {
        for (int j=0; j<taille; j++) {
            if (mat_adj[i*taille + j]==1)
                nb++;
        }
    }
    return nb/2;
}

/** @brief Fonction pour le qsort
*/
int compareIle(const void* a, const void* b) {
    const struct ile* ia = *(const struct ile * const *)a;
    const struct ile* ib = *(const struct ile * const *)b;
    // ne pas renvoyer directement ha->revenu - hb->revenu à cause du cast float > int
    return ia->nb_hab < ib->nb_hab ? 1 : -1;
}

/** @brief Réorganise la mat_adj d'un monde et enregistre les permutations dans un tableau donné

    @param monde* mm - Struct Monde dont il faut réordonner la matrice
    @param int* permutations - Tableau [mm->nb_iles*nb_iles] déjà initialisé
 */
void reorganiser(monde* mm, int* permutations) {
    int n = mm->nb_iles;
    int* copie = new int[n*n];
    for (int i=0; i<n*n; i++)
        copie[i] = mm->mat_adj[i];
    for (int i=0; i<n; i++) {
        int idLigne = mm->mes_iles[i]->num;
        permutations[idLigne] = i;
        for (int j=0; j<n; j++) {
            mm->mat_adj[i*n+j] = copie[idLigne*n + j];
        }
    }
    delete [] copie;
}

/** @brief Effectue une distribution 'round robin' sur une liste mes_iles préalablement triées

    @param ile** mes_iles - liste d'iles déjà ordonées qu'il faut rétablir équitablement
    @param int nb_iles - la taille de la liste mes_iles
    @param int nprocs - le nombre de groupes/processus pour déterminer la répartition
 */
void shuffle(ile** mes_iles, int nb_iles, int nprocs) {
    struct ile** copie = (struct ile**) malloc(nb_iles*sizeof(struct ile*)); // Récup monde.cpp

    int surplus = (nb_iles%nprocs);
    int* groupes = new int[nprocs];

    for (int i=0; i<nprocs; i++) 
        groupes[i] = nb_iles/nprocs + (i < surplus ? 1 : 0);
    
    for (int i=0; i<nb_iles; i++)
        copie[i] = mes_iles[i];
    
    int disp=0;
    for (int i=0; i<nprocs; i++) {
        for (int j=0; j<groupes[i]; j++)
            mes_iles[disp+j] = copie[i+j*nprocs];
        disp += groupes[i];
    }
    
    delete [] groupes;
    free(copie);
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
    int annee = 1, maxAnnee = (argc==4) ? atoi(argv[3]) : 30;
    int max = 50; // Valeur à changer pour décider de la limite de print des affichages
    srand(time(nullptr) + pid);
    cout << setprecision(3);
// Tableau des informations utiles [0-tailleDuTableau, 1-nombreTotalIles]
    int tinfos = 2;
    int* infos = new int[tinfos];
// Lecture du fichier par le precessus root et initialisation du MegaMonde
    auto debut = chrono::steady_clock::now();
    if (pid==root) {
        mm = generation(fichier/*"monde1.txt"*/);
        infos[0] = tinfos;
        infos[1] = mm->nb_iles;
    }   MPI_Bcast(infos, tinfos, MPI_INT, root, MPI_COMM_WORLD);

// Tri décroissant des iles selon nb_hab
    int* p = new int[infos[1]];
// Affichage du monde à l'origine
    if (pid==root) {
        cout << endl << "/!\\ Simulation d'un monde de " << infos[1] << " îles sur " << maxAnnee << " années. /!\\" << endl;
        cout << "Monde généré à partir du fichier :" << endl;
        cout << nbPonts(infos[1], mm->mat_adj) << " Ponts à l'origine" << endl;
        cout << "[matrice adjacence] : ile->num(ile->nom) ile->nb_hab" << endl;
        for (int i=0; i<infos[1]; i++) {
            for (int j=0; j<infos[1]; j++) 
                cout << mm->mat_adj[i*infos[1] + j];
            cout << " : " << mm->mes_iles[i]->num << "(" << mm->mes_iles[i]->nom << ") " << mm->mes_iles[i]->nb_hab << " habitants." << endl;
        }
    }

    if (pid==root) { // Réorganisation des iles, puis swap matrice d'adjacence et partage du tableaau des permutations
        qsort(mm->mes_iles, infos[1], sizeof(struct ile *), compareIle); // tri décroissant des iles par nb_hab
        shuffle(mm->mes_iles, infos[1], nprocs);    // répartition équilibrée par round robin
        reorganiser(mm, p); // alignement de mat_adj selon la nouvelle répartition
    }   MPI_Bcast(p, infos[1], MPI_INT, root, MPI_COMM_WORLD); // i = ligne de mat_adj , p[i] = ile->num correspondant


    if (pid==root) {
        cout << endl << "Une fois réorganisés :" << endl;
        if (infos[1] <= max)
        for (int i=0; i<infos[1]; i++) {
            for (int j=0; j<infos[1]; j++) 
                cout << mm->mat_adj[i*infos[1] + j];
            cout << " : " << mm->mes_iles[i]->num << "(" << mm->mes_iles[i]->nom << ") " << mm->mes_iles[i]->nb_hab << " habitants." << endl;
        }
        cout << endl;
    }   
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
        mondeLocal->mat_adj[i] = 0;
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


    while (annee <= maxAnnee) {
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

    for (int i=0; i<monNbIle[pid]; i++) {
        bool voisineSuperieure = false;
        for (int j=0; j<nbTotal && !voisineSuperieure; j++)
            if (mondeLocal->mat_adj[i*nbTotal + j] == 1 && giniGlobal[p[j]] > monIle[i]->gini)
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
                matLocal[i*nbTotal+j] = 0;
                if (mondeLocal->mat_adj[i*nbTotal+j]==1) {// S'il y a un pont
                    int d = diff(medianLocal[i],medianGlobal[p[j]]);
                    if (d==1)
                        matLocal[i*nbTotal + j] = roll(6,4);
                    if (d==-1)
                        matLocal[i*nbTotal + j] = roll(6,2);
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
            for (int j=0; j<nbTotal; j++) {
                if (matLocal[i*nbTotal + j]!=0) { // Si j'ai effectué un roll, alors il y a conflit avec l'ile voisine num j
                    int d = diff(medianLocal[i],medianGlobal[p[j]]);
                    if (d==1 && matLocal[i*nbTotal + j] > matGlobal[p[j]*nbTotal+monIle[i]->num]) 
                        mondeLocal->mat_adj[i*nbTotal + j] = 0;
                    if (d==-1 && matLocal[i*nbTotal + j] < matGlobal[p[j]*nbTotal+monIle[i]->num]) 
                        mondeLocal->mat_adj[i*nbTotal + j] = 0;
                }
            }
        
        }

        int* recvBuff2 = (pid==root) ? mm->mat_adj : NULL;
        p0 = 0;
        for (int p=0; p<nprocs; p++) {
            countsG[p] = monNbIle[p]*nbTotal;
            displsG[p] = p0;
            p0 += countsG[p];
        }   MPI_Gatherv(mondeLocal->mat_adj, monNbIle[pid]*nbTotal, MPI_INT, recvBuff2, countsG, displsG, MPI_INT, root, MPI_COMM_WORLD);

        p0 = 0; // JE SAIS PLUS POURQUOI MAIS FAUT PAS Y TOUCHER
        for (int p = 0; p < nprocs; p++) {
            countsG[p] = monNbIle[p];
            displsG[p] = p0;
            p0 += monNbIle[p];
        }
    }

    //niveau 3, classification des iles tout les 10 ans

    if(annee % 10 == 0) {
        // 3 floats par ile locale : [gini, revenuMoyen, ageMoyen]
        float* vecLocal = new float[monNbIle[pid] * 3];

        for (int i = 0; i < monNbIle[pid]; i++) {
            float revMoy, ageMoy;
            calculMoyennes(monIle[i], &revMoy, &ageMoy);
            vecLocal[i*3 + 0] = monIle[i]->gini;
            vecLocal[i*3 + 1] = revMoy;
            vecLocal[i*3 + 2] = ageMoy;
        }

        // min/max locaux par colonne
        float minLoc[3] = { FLT_MAX,  FLT_MAX,  FLT_MAX};
        float maxLoc[3] = {-FLT_MAX, -FLT_MAX, -FLT_MAX};
        for (int i = 0; i < monNbIle[pid]; i++)
            for (int k = 0; k < 3; k++) {
                float v = vecLocal[i*3 + k];
                if (v < minLoc[k]) minLoc[k] = v;
                if (v > maxLoc[k]) maxLoc[k] = v;
            }

        // min/max globaux 
        float minGlob[3], maxGlob[3];
        MPI_Allreduce(minLoc, minGlob, 3, MPI_FLOAT, MPI_MIN, MPI_COMM_WORLD);
        MPI_Allreduce(maxLoc, maxGlob, 3, MPI_FLOAT, MPI_MAX, MPI_COMM_WORLD);

        // normalisation dans une copie
        float* vecNorm = new float[monNbIle[pid] * 3];
        for (int i = 0; i < monNbIle[pid]; i++)
            for (int k = 0; k < 3; k++) {
                float etendue = maxGlob[k] - minGlob[k];
                vecNorm[i*3 + k] = (etendue > 0.0f)
                                ? (vecLocal[i*3 + k] - minGlob[k]) / etendue
                                : 0.0f;   // garde-fou : colonne constante
            }

        float centres[9] = {0};   // 3 centres x 3 caractéristiques [gini, revenu, age]

        // centres
        for (int i = 0; i < monNbIle[pid]; i++)
            if (monIle[i]->num <= 2)
                for (int k = 0; k < 3; k++)
                    centres[monIle[i]->num * 3 + k] = vecNorm[i*3 + k];

        MPI_Allreduce(MPI_IN_PLACE, centres, 9, MPI_FLOAT, MPI_SUM, MPI_COMM_WORLD);


        //algo Kmeans
        int* label = new int[monNbIle[pid]];
        for (int i = 0; i < monNbIle[pid]; i++) label[i] = -1;

        for (int iter = 0; iter < 100; iter++) {
            float sommes[9] = {0};
            int   comptes[3] = {0};
            int   changement = 0;

            // chaque ile va vers le centre le plus proche (local)
            for (int i = 0; i < monNbIle[pid]; i++) {
                int best = 0;
                float bestD = FLT_MAX;
                for (int c = 0; c < 3; c++) {
                    float d = 0.0f;
                    for (int k = 0; k < 3; k++) {
                        float diff = vecNorm[i*3 + k] - centres[c*3 + k];
                        d += diff * diff;      //pas besoin de sqrt
                    }
                    if (d < bestD) { bestD = d; best = c; }
                }
                if (label[i] != best) changement = 1;
                label[i] = best;

                comptes[best]++;
                for (int k = 0; k < 3; k++)
                    sommes[best*3 + k] += vecNorm[i*3 + k];
            }

            // mise en commun sommes, comptes et est ce qu'il y a eu un changement"
            MPI_Allreduce(MPI_IN_PLACE, sommes,      9, MPI_FLOAT, MPI_SUM, MPI_COMM_WORLD);
            MPI_Allreduce(MPI_IN_PLACE, comptes,     3, MPI_INT,   MPI_SUM, MPI_COMM_WORLD);
            MPI_Allreduce(MPI_IN_PLACE, &changement, 1, MPI_INT,   MPI_MAX, MPI_COMM_WORLD);

            // nouveaux centres = moyenne des vecteurs du cluster
            for (int c = 0; c < 3; c++)
                if (comptes[c] > 0)                       // sinon le centre ne bouge pas
                    for (int k = 0; k < 3; k++)
                        centres[c*3 + k] = sommes[c*3 + k] / comptes[c];

            // arrêt
            if (!changement) break;
        }

        float delta[3];                     // ajustement d'inflation par cluster
        for (int c = 0; c < 3; c++) {
            int rang = 0;                   // nombre de centres avec un Gini plus élevé
            for (int c2 = 0; c2 < 3; c2++)
                if (centres[c2*3] > centres[c*3]) rang++;
            delta[c] = (rang == 0) ? -0.5f : (rang == 1 ? 0.0f : 0.5f);
        }

        for (int i = 0; i < monNbIle[pid]; i++)
            monIle[i]->inflation += delta[label[i]];


        for (int i = 0; i < monNbIle[pid]; i++)
            printf("Ile %d (%s) : %d hab, gini %.3f, inflation %.1f\n",
            monIle[i]->num, monIle[i]->nom, monIle[i]->nb_hab,
            monIle[i]->gini, monIle[i]->inflation);

        delete[] vecLocal;
        delete[] vecNorm;
        delete[] label;


    }

    if (nbTotal<=max && pid == root) { // Print récap fin d'année
        cout << endl << "ANNÉE n°" << annee << endl << "Coefs de gini :" << endl;
        for (int i=0; i<nbTotal; i++) {
            cout << mm->mes_iles[p[i]]->nom << "(" << giniGlobal[p[i]] << ") ";
            if (i%10==0 && i!=0) cout << endl;
        }   cout << endl; 

        if (annee%5==0) {
            int reste = nbPonts(nbTotal, mm->mat_adj);
            if (reste==0) 
                cout << "Il n'y a plus aucun ponts encore en état dans ce monde.";
            else {  
                cout << "Il reste " << reste << " pont"; 
                if(reste>1) cout << "s";
                cout << "   (mat_adj| ile revenu médian |mat_roll)" << endl;
                for (int i=0; i<nbTotal*nbTotal; i++) {
                    cout << mm->mat_adj[i];
                    if ((i+1)%nbTotal==0) {
                        cout << "| " << mm->mes_iles[i/nbTotal]->num << "(" << mm->mes_iles[i/nbTotal]->nom << ")";
                        cout << " Revenu médian : " << (int) (medianGlobal[p[i/nbTotal]]*1000) << "€ |";
                        for (int r=nbTotal-1; r>=0; r--)
                            cout << matGlobal[i-r];
                        cout << endl;
                    }
                }

            }
        }

        if (annee%10==0) {
            auto top = chrono::steady_clock::now();
            chrono::duration<double> s = top - debut;
            cout << endl << "    Temps pour simuler jusqu'à fin de l'année " << annee << " : "<< s.count() << " secondes."<< endl;
        }
    }

    annee++;
}   
    if (pid==root){
        auto top = chrono::steady_clock::now();
        chrono::duration<double> s = top - debut;
        cout << endl << "    Temps final pour simuler jusqu'à fin de l'année " << maxAnnee << " : "<< s.count() << " secondes."<< endl;
    }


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
