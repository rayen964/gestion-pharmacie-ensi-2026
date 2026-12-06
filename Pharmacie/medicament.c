#include <stdio.h>
#include <stdlib.h>
#include "medicament.h"

Medicament *chercherMed(const Pharmacie *ph, int id) {
    Medicament *m = ph->medicaments;
    while (m && m->id != id) m = m->suivant;
    return m;
}

void insererMed(Pharmacie *ph, Medicament *nouveau) {    /* tri par code */
    Medicament **p = &ph->medicaments;
    while (*p && (*p)->id < nouveau->id) p = &(*p)->suivant;
    nouveau->suivant = *p;
    *p = nouveau;
}

Medicament *choisirMed(const Pharmacie *ph) {
    Medicament *m = chercherMed(ph, lireEntier("Code du medicament : ", 1, ID_MAX));
    if (!m) printf("Medicament introuvable.\n");
    return m;
}

static void saisirFiche(Medicament *m) {
    lireTexte("Nom : ", m->nom, TAILLE);
    lireTexte("Categorie (ex. antalgique) : ", m->categorie, TAILLE);
    lireTexte("Forme (ex. comprime) : ", m->forme, TAILLE);
    m->prix = lirePrix("Prix unitaire : ");
    m->seuil = lireEntier("Seuil d'alerte : ", 0, QTE_MAX);
}

int ajouterMed(Pharmacie *ph) {
    int id = lireEntier("Code (nombre unique) : ", 1, ID_MAX);
    if (chercherMed(ph, id)) { printf("Ce code existe deja.\n"); return 0; }
    Medicament *m = calloc(1, sizeof *m);
    if (!m) { printf("Memoire insuffisante.\n"); return 0; }
    m->id = id;
    saisirFiche(m);
    insererMed(ph, m);
    printf("Medicament ajoute.\n");
    return 1;
}

int modifierMed(Pharmacie *ph) {
    Medicament *m = choisirMed(ph);
    if (!m) return 0;
    saisirFiche(m);
    printf("Fiche modifiee.\n");
    return 1;
}

int supprimerMed(Pharmacie *ph) {
    Medicament *m = choisirMed(ph);
    if (!m) return 0;
    for (Mouvement *v = ph->historique.tete; v; v = v->suivant)
        if (v->idMed == m->id) {
            printf("Impossible : ce medicament figure dans l'historique.\n");
            return 0;
        }
    if (m->lots) { printf("Impossible : ce medicament possede des lots.\n"); return 0; }
    Medicament **p = &ph->medicaments;
    while (*p != m) p = &(*p)->suivant;
    *p = m->suivant;
    free(m);
    printf("Fiche supprimee.\n");
    return 1;
}

static void entete(void) {
    printf("\n%-8s %-18s %-14s %-12s %9s %7s %6s\n",
           "Code", "Nom", "Categorie", "Forme", "Prix", "Stock", "Seuil");
}

static void ligne(const Medicament *m) {
    char p[32];
    printf("%-8d %-18.18s %-14.14s %-12.12s %9s %7d %6d\n", m->id, m->nom,
           m->categorie, m->forme, formater(m->prix, p), stockLots(m->lots), m->seuil);
}

void listerMed(const Pharmacie *ph) {
    if (!ph->medicaments) { printf("Aucun medicament.\n"); return; }
    entete();
    for (Medicament *m = ph->medicaments; m; m = m->suivant) ligne(m);
}

void rechercherMed(const Pharmacie *ph) {
    int critere = lireEntier("Recherche par 1.Nom 2.Code 3.Categorie 4.Forme : ", 1, 4);
    char motif[TAILLE] = "";
    int id = 0, n = 0;
    if (critere == 2) id = lireEntier("Code : ", 1, ID_MAX);
    else lireTexte("Texte recherche : ", motif, TAILLE);

    for (Medicament *m = ph->medicaments; m; m = m->suivant) {
        int ok = critere == 1 ? contient(m->nom, motif)
               : critere == 2 ? m->id == id
               : critere == 3 ? contient(m->categorie, motif)
               : contient(m->forme, motif);
        if (!ok) continue;
        if (n++ == 0) entete();
        ligne(m);
    }
    printf("%d resultat(s).\n", n);
}

void libererPharmacie(Pharmacie *ph) {
    Medicament *m = ph->medicaments;
    while (m) {
        Medicament *s = m->suivant;
        libererLots(m->lots);
        free(m);
        m = s;
    }
    ph->medicaments = NULL;
    libererHistorique(&ph->historique);
}
