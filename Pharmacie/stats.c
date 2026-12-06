#include <stdio.h>
#include <stdlib.h>
#include "stats.h"

void tableauDeBord(const Pharmacie *ph) {
    int meds = 0, lots = 0, ruptures = 0, proches = 0, perimes = 0;
    Montant achat = 0, vente = 0, marge = 0;
    long inconnues = 0;
    for (Medicament *m = ph->medicaments; m; m = m->suivant) {
        meds++;
        if (stockLots(m->lots) == 0) ruptures++;
        for (Lot *l = m->lots; l; l = l->suivant) {
            if (l->quantite == 0) continue;
            lots++;
            if (estPerime(l)) { perimes++; continue; }
            vente += l->quantite * m->prix;
            if (l->cout > 0) {
                achat += l->cout;
                marge += l->quantite * m->prix - l->cout;
            } else inconnues += l->quantite;
            if (prochePeremption(l)) proches++;
        }
    }
    printf("\n========= TABLEAU DE BORD =========\n");
    printf("Medicaments                : %d\n", meds);
    printf("Lots en stock              : %d\n", lots);
    char a[32], v[32], g[32];
    printf("Stock au prix d'achat      : %s\n", formater(achat, a));
    printf("Stock au prix de vente     : %s\n", formater(vente, v));
    printf("Marge potentielle          : %s\n", formater(marge, g));
    if (inconnues)
        printf("  (%ld unite(s) sans prix d'achat : exclues du cout et de la marge)\n", inconnues);
    printf("Medicaments en rupture     : %d\n", ruptures);
    printf("Lots proches (<= %d jours) : %d\n", ALERTE_JOURS, proches);
    printf("Lots perimes a retirer     : %d\n", perimes);
}

Montant chiffreAffaires(const Pharmacie *ph, int debut, int fin) {
    Filtre f = {0, VENTE, debut, fin};
    Montant total = 0;
    for (Mouvement *v = ph->historique.tete; v; v = v->suivant)
        if (correspond(v, &f)) total += v->montant;
    return total;
}

static int comparer(const void *a, const void *b) {
    const VenteMed *x = a, *y = b;
    if (x->unites != y->unites) return x->unites < y->unites ? 1 : -1;
    return (x->idMed > y->idMed) - (x->idMed < y->idMed);
}

int classementVentes(const Pharmacie *ph, int debut, int fin, VenteMed **res) {
    int total = 0, n = 0;
    *res = NULL;
    for (Medicament *m = ph->medicaments; m; m = m->suivant) total++;
    if (total == 0) return 0;
    VenteMed *t = malloc((size_t)total * sizeof *t);
    if (!t) return -1;
    for (Medicament *m = ph->medicaments; m; m = m->suivant) {
        VenteMed x = {m->id, 0, 0};
        Filtre f = {m->id, VENTE, debut, fin};
        for (Mouvement *v = ph->historique.tete; v; v = v->suivant)
            if (correspond(v, &f)) { x.unites += v->quantite; x.montant += v->montant; }
        if (x.unites > 0) t[n++] = x;
    }
    qsort(t, (size_t)n, sizeof *t, comparer);
    *res = t;
    return n;
}

void rapportVentes(const Pharmacie *ph) {
    int debut, fin;
    lirePeriode(&debut, &fin);
    VenteMed *t;
    int n = classementVentes(ph, debut, fin, &t);
    if (n < 0) { printf("Memoire insuffisante.\n"); return; }
    long unites = 0;
    for (int i = 0; i < n; i++) unites += t[i].unites;
    printf("\n======= RAPPORT DES VENTES =======\n");
    char somme[32];
    printf("Chiffre d'affaires : %s\n", formater(chiffreAffaires(ph, debut, fin), somme));
    printf("Unites vendues     : %ld\n", unites);
    if (n) printf("\nTop 5 des medicaments les plus vendus :\n");
    for (int i = 0; i < n && i < 5; i++) {
        Medicament *m = chercherMed(ph, t[i].idMed);
        printf("%d. %-18.18s %7ld unite(s)  %14s\n", i + 1, m->nom, t[i].unites,
               formater(t[i].montant, somme));
    }
    free(t);
}
