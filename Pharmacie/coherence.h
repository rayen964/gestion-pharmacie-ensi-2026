#ifndef COHERENCE_H
#define COHERENCE_H
#include "medicament.h"

/* Verifie que stock de chaque lot = appros - ventes - retraits.
   Renvoie le nombre d'anomalies ; afficher != 0 pour les detailler. */
int verifierCoherence(const Pharmacie *ph, int afficher);

#endif
