#ifndef HISTORIQUE_H
#define HISTORIQUE_H
#include "utils.h"

typedef enum { APPRO, VENTE, RETRAIT } TypeMvt;

typedef struct Mouvement {
    int date;
    TypeMvt type;
    int idMed;
    char numeroLot[TAILLE];
    int quantite;
    Montant montant;
    struct Mouvement *suivant;
} Mouvement;

typedef struct {
    Mouvement *tete, *queue;
} Historique;

#define DATE_MAX 99999999

typedef struct {
    int idMed;                   /* 0 = tous */
    int type;                    /* -1 = tous */
    int debut, fin;              /* AAAAMMJJ, bornes incluses */
} Filtre;

#ifdef TEST
extern int echecDans;        /* -1 : jamais ; n : echec apres n allocations */
#endif

int correspond(const Mouvement *m, const Filtre *f);
void lirePeriode(int *debut, int *fin);

Mouvement *creerMouvement(int date, TypeMvt type, int idMed, const char *lot,
                          int quantite, Montant montant);
void ajouterMouvement(Historique *h, Mouvement *m);
/* Deplace tous les mouvements de src a la fin de h (sans allocation) */
void transferer(Historique *h, Historique *src);
void libererHistorique(Historique *h);

#endif
