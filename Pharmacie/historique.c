#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "historique.h"

#ifdef TEST
int echecDans = -1;
#endif

Mouvement *creerMouvement(int date, TypeMvt type, int idMed, const char *lot,
                          int quantite, Montant montant) {
#ifdef TEST
    if (echecDans == 0) return NULL;
    if (echecDans > 0) echecDans--;
#endif
    Mouvement *m = malloc(sizeof *m);
    if (!m) return NULL;
    m->date = date;
    m->type = type;
    m->idMed = idMed;
    strncpy(m->numeroLot, lot, TAILLE - 1);
    m->numeroLot[TAILLE - 1] = '\0';
    m->quantite = quantite;
    m->montant = montant;
    m->suivant = NULL;
    return m;
}

void ajouterMouvement(Historique *h, Mouvement *m) {
    if (h->queue) h->queue->suivant = m;
    else h->tete = m;
    h->queue = m;
}

void transferer(Historique *h, Historique *src) {
    if (!src->tete) return;
    if (h->queue) h->queue->suivant = src->tete;
    else h->tete = src->tete;
    h->queue = src->queue;
    src->tete = src->queue = NULL;
}

void libererHistorique(Historique *h) {
    Mouvement *m = h->tete;
    while (m) {
        Mouvement *s = m->suivant;
        free(m);
        m = s;
    }
    h->tete = h->queue = NULL;
}

int correspond(const Mouvement *m, const Filtre *f) {
    return (f->idMed == 0 || m->idMed == f->idMed) &&
           (f->type < 0 || (int)m->type == f->type) &&
           m->date >= f->debut && m->date <= f->fin;
}

void lirePeriode(int *debut, int *fin) {
    *debut = 0;
    *fin = DATE_MAX;
    if (!lireEntier("Filtrer par periode ? (1 oui, 0 non) : ", 0, 1)) return;
    *debut = lireDate("Du (JJ/MM/AAAA) : ");
    while ((*fin = lireDate("Au (JJ/MM/AAAA) : ")) < *debut)
        printf("La date de fin doit suivre la date de debut.\n");
}
