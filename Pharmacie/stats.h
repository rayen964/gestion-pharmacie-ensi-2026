#ifndef STATS_H
#define STATS_H
#include "medicament.h"

typedef struct {
    int idMed;
    long unites;
    Montant montant;
} VenteMed;

/* Les valeurs du stock ne comptent que les lots non perimes */
void tableauDeBord(const Pharmacie *ph);
/* Ventes par medicament sur la periode, triees par unites decroissantes.
   Renvoie le nombre d'elements (-1 si memoire insuffisante). Liberer *res avec free. */
int classementVentes(const Pharmacie *ph, int debut, int fin, VenteMed **res);
Montant chiffreAffaires(const Pharmacie *ph, int debut, int fin);
void rapportVentes(const Pharmacie *ph);

#endif
