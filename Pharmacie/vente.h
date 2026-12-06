#ifndef VENTE_H
#define VENTE_H
#include "medicament.h"

typedef enum {
    OP_OK, OP_QUANTITE, OP_STOCK, OP_PERIME, OP_DATE, OP_NUMERO, OP_PRIX, OP_MEMOIRE
} Resultat;

/* Logique metier sans saisie clavier : utilisee par le menu et par les tests */
Resultat enregistrerAppro(Pharmacie *ph, Medicament *m, const char *num, int date, int q,
                          Montant prixAchat);
Resultat enregistrerVente(Pharmacie *ph, Medicament *m, int q);
int retirerLotsPerimes(Pharmacie *ph, int *erreur);   /* nombre de lots retires */

/* Les fonctions int renvoient 1 si les donnees ont change */
int approvisionner(Pharmacie *ph);
int vendre(Pharmacie *ph);
int retirerPerimes(Pharmacie *ph);
void voirLots(const Pharmacie *ph);
void alertes(const Pharmacie *ph);
void afficherHistorique(const Pharmacie *ph);   /* avec filtres */

#endif
