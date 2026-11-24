#include "monde.hpp"

struct habitant* creation_habitant(char* nom, int suffixe) {
    struct habitant* h = (struct habitant*) malloc(sizeof(struct habitant));
    h->age = rand()%50;
    sprintf(h->nom, "%d", suffixe);
    strcat(h->nom,nom);
    h->revenu = 0.0; //revenu_min + ((float)rand()/(float)RAND_MAX)*(float)(revenu_max-revenu_min);
    return h;
}

struct monde* generation(const char* filename) {

    struct monde* m = (struct monde*)malloc(sizeof(struct monde));

    ifstream f(filename);

    f >> m->nb_iles;
    int nb = m->nb_iles;
    m->mes_iles = (struct ile**)malloc(m->nb_iles*sizeof(struct ile*));


    for (int i=0; i<nb; i++) {
        m->mes_iles[i] = (struct ile*)malloc(sizeof(struct ile));
        m->mes_iles[i]->liste_hab = NULL; //patch fuite memoire habitants
        f>>(m->mes_iles[i])->num>>(m->mes_iles[i])->nom >> (m->mes_iles[i])->nb_hab;
/* Désactivé car c'est au processus qui reçoit d'initialiser son ile
        m->mes_iles[i]->liste_hab = (struct habitant**)malloc(m->mes_iles[i]->nb_hab*sizeof(struct habitant*));
        for (int j=0; j<m->mes_iles[i]->nb_hab; j++)
            m->mes_iles[i]->liste_hab[j] = creation_habitant(m->mes_iles[i]->nom,j);    */
    }
    m->mat_adj = (int*)calloc(nb*nb,sizeof(int));

    int nb_arete;
    f>>nb_arete;

    int a, b;
    for (int i=0; i<nb_arete; i++) {
        f>>a>>b;
        m->mat_adj[a*nb+b] = 1;
        m->mat_adj[b*nb+a] = 1;
    }

    m->inflation = inflation_initiale;

    return m;
}






// Ajout de l'affichage du numéro (ID) de l'ile
void affichage_ile(struct ile* ile) {
    cout << ile->num << " " << ile->nom << "->" << ile->nb_hab << " habitants : ";
    cout << "[gini = " << ile->gini << "] ";
    for (int i=0; i<ile->nb_hab; i++) {
        affichage_habitant(ile->liste_hab[i]);
        cout << endl;
    }
}

void affichage_monde(struct monde* m) {
    cout << m->nb_iles << " iles dans ce monde :" << endl;
    for (int i=0; i<m->nb_iles; i++)
        affichage_ile(m->mes_iles[i]);
    cout << "connectivité : " << endl;
    for (int i=0; i<m->nb_iles; i++) {
        for (int j=0; j<10/*m->nb_iles*/; j++)
            cout << m->mat_adj[i*m->nb_iles+j] << " ";
        cout << endl;
    }
}

void affichage_habitant(struct habitant* h) {
    cout << h->nom << " \t" << h->age << " ans \t(" << h->revenu << "€)";
}

void liberer_monde(struct monde** m){
    for (int i=0; i<(*m)->nb_iles; i++) {
        struct ile* il = (*m)->mes_iles[i];
        if (il->liste_hab) {
            for (int j=0; j<il->nb_hab; j++) free(il->liste_hab[j]);
            free(il->liste_hab);
        }
        free(il);
        (*m)->mes_iles[i] = NULL;
    }
    free((*m)->mes_iles);
    free((*m)->mat_adj);
    free(*m);
    *m = NULL;
}
