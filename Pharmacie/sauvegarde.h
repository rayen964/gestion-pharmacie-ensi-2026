#ifndef SAUVEGARDE_H
#define SAUVEGARDE_H
#include "medicament.h"

#define FICHIER "pharmacie.dat"

#ifdef TEST
/* Pannes simulees : -1 jamais ; n = la (n+1)e operation echoue */
extern int panneOuverture, panneEcriture, panneRenommage, panneLecture;
#endif

int sauvegarder(const Pharmacie *ph);    /* 1 si reussite */
/* Charge FICHIER ; s'il est absent ou invalide, recupere la copie .bak.
   Renvoie 0 si aucune donnee fiable ne peut etre chargee. */
int charger(Pharmacie *ph);

#endif
