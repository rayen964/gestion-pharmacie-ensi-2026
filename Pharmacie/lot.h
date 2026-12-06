#ifndef LOT_H
#define LOT_H
#include "utils.h"

#define ALERTE_JOURS 90

typedef struct Lot {
    char numero[TAILLE];
    int quantite;
    int peremption;              /* AAAAMMJJ */
    Montant cout;                /* cout d'achat du stock restant ; 0 = inconnu */
    struct Lot *suivant;
} Lot;

Lot *chercherLot(Lot *tete, const char *numero);
Lot *creerLot(const char *numero, int quantite, int peremption);
void insererLot(Lot **tete, Lot *nouveau);     /* tri par peremption */
int estPerime(const Lot *l);
int prochePeremption(const Lot *l);
int stockLots(const Lot *tete);                /* lots non perimes */
long quantitePhysique(const Lot *tete);        /* tous les lots */
/* Part du cout correspondant a q unites (arrondie, sans debordement) */
Montant partCout(const Lot *l, int q);
void sortirDuLot(Lot *l, int q);               /* retire quantite et cout */
void libererLots(Lot *tete);

#endif
