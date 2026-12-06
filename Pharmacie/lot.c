#include <stdlib.h>
#include <string.h>
#include "lot.h"

Lot *chercherLot(Lot *l, const char *numero) {
    while (l && strcmp(l->numero, numero) != 0) l = l->suivant;
    return l;
}

Lot *creerLot(const char *numero, int quantite, int peremption) {
    Lot *l = malloc(sizeof *l);
    if (!l) return NULL;
    strncpy(l->numero, numero, TAILLE - 1);
    l->numero[TAILLE - 1] = '\0';
    l->quantite = quantite;
    l->peremption = peremption;
    l->cout = 0;
    l->suivant = NULL;
    return l;
}

/* La liste reste triee : le premier lot est celui qui perime le plus tot */
void insererLot(Lot **tete, Lot *nouveau) {
    while (*tete && (*tete)->peremption <= nouveau->peremption)
        tete = &(*tete)->suivant;
    nouveau->suivant = *tete;
    *tete = nouveau;
}

int estPerime(const Lot *l) { return l->peremption <= aujourdhui(); }

int prochePeremption(const Lot *l) {
    return l->quantite > 0 && !estPerime(l) && joursRestants(l->peremption) <= ALERTE_JOURS;
}

int stockLots(const Lot *l) {
    int total = 0;
    for (; l; l = l->suivant)
        if (!estPerime(l)) total += l->quantite;
    return total;
}

long quantitePhysique(const Lot *l) {
    long total = 0;
    for (; l; l = l->suivant) total += l->quantite;
    return total;
}

Montant partCout(const Lot *l, int q) {
    if (l->quantite <= 0) return 0;
    Montant n = l->quantite;
    return l->cout / n * q + (l->cout % n * q + n / 2) / n;
}

void sortirDuLot(Lot *l, int q) {
    l->cout -= partCout(l, q);
    l->quantite -= q;
}

void libererLots(Lot *l) {
    while (l) {
        Lot *s = l->suivant;
        free(l);
        l = s;
    }
}
