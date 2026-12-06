#ifndef MEDICAMENT_H
#define MEDICAMENT_H
#include "lot.h"
#include "historique.h"

typedef struct Medicament {
    int id;
    char nom[TAILLE];
    char categorie[TAILLE];
    char forme[TAILLE];
    Montant prix;
    int seuil;
    Lot *lots;                       /* chaque medicament possede ses lots */
    struct Medicament *suivant;
} Medicament;

typedef struct {
    Medicament *medicaments;
    Historique historique;
} Pharmacie;

Medicament *chercherMed(const Pharmacie *ph, int id);
void insererMed(Pharmacie *ph, Medicament *m);
Medicament *choisirMed(const Pharmacie *ph);
int ajouterMed(Pharmacie *ph);       /* ces 3 fonctions renvoient 1 si modification */
int modifierMed(Pharmacie *ph);
int supprimerMed(Pharmacie *ph);
void listerMed(const Pharmacie *ph);
void rechercherMed(const Pharmacie *ph);
void libererPharmacie(Pharmacie *ph);

#endif
