#include <stdio.h>
#include <stdlib.h>
#include "vente.h"

Resultat enregistrerAppro(Pharmacie *ph, Medicament *m, const char *num, int date, int q,
                          Montant prixAchat) {
    if (!numeroValide(num)) return OP_NUMERO;
    if (!dateCorrecte(date)) return OP_DATE;
    if (date <= aujourdhui()) return OP_PERIME;
    Lot *l = chercherLot(m->lots, num);
    if (l && l->peremption != date) return OP_DATE;
    if (q < 1 || q > QTE_MAX - quantitePhysique(m->lots)) return OP_QUANTITE;

    if (!(prixAchat > 0 && prixAchat <= PRIX_MAX)) return OP_PRIX;

    /* Toute la memoire est reservee AVANT de modifier le stock */
    Mouvement *v = creerMouvement(aujourdhui(), APPRO, m->id, num, q, q * prixAchat);
    Lot *nouveau = l ? NULL : creerLot(num, 0, date);
    if (!v || (!l && !nouveau)) {
        free(v);
        free(nouveau);
        return OP_MEMOIRE;
    }
    if (!l) { insererLot(&m->lots, nouveau); l = nouveau; }
    /* On cumule le cout total ; il reste inconnu si l'ancien stock n'en a pas */
    if (l->quantite == 0) l->cout = q * prixAchat;
    else if (l->cout > 0) l->cout += q * prixAchat;
    l->quantite += q;
    ajouterMouvement(&ph->historique, v);
    return OP_OK;
}

/* Vente FEFO "tout ou rien" : la liste des lots est triee par peremption */
Resultat enregistrerVente(Pharmacie *ph, Medicament *m, int q) {
    if (q < 1) return OP_QUANTITE;
    if (q > stockLots(m->lots)) return OP_STOCK;

    /* Etape 1 : preparer tous les mouvements (historique temporaire) */
    Historique prepare = {NULL, NULL};
    int reste = q, date = aujourdhui();
    for (Lot *l = m->lots; l && reste > 0; l = l->suivant) {
        if (estPerime(l) || l->quantite == 0) continue;
        int pris = reste < l->quantite ? reste : l->quantite;
        Mouvement *v = creerMouvement(date, VENTE, m->id, l->numero, pris, pris * m->prix);
        if (!v) { libererHistorique(&prepare); return OP_MEMOIRE; }
        ajouterMouvement(&prepare, v);
        reste -= pris;
    }
    /* Etape 2 : appliquer */
    for (Mouvement *v = prepare.tete; v; v = v->suivant)
        sortirDuLot(chercherLot(m->lots, v->numeroLot), v->quantite);
    transferer(&ph->historique, &prepare);
    return OP_OK;
}

/* Retrait "tout ou rien" */
int retirerLotsPerimes(Pharmacie *ph, int *erreur) {
    Historique prepare = {NULL, NULL};
    int n = 0, date = aujourdhui();
    *erreur = 0;
    /* Etape 1 : allouer tous les mouvements, sans toucher au stock */
    for (Medicament *m = ph->medicaments; m; m = m->suivant)
        for (Lot *l = m->lots; l; l = l->suivant) {
            if (l->quantite == 0 || l->peremption > date) continue;
            Mouvement *v = creerMouvement(date, RETRAIT, m->id, l->numero, l->quantite, 0);
            if (!v) {
                libererHistorique(&prepare);
                *erreur = 1;
                return 0;
            }
            ajouterMouvement(&prepare, v);
            n++;
        }
    /* Etape 2 : appliquer (plus aucune allocation, donc aucun echec) */
    for (Mouvement *v = prepare.tete; v; v = v->suivant)
        sortirDuLot(chercherLot(chercherMed(ph, v->idMed)->lots, v->numeroLot), v->quantite);
    transferer(&ph->historique, &prepare);
    return n;
}

int approvisionner(Pharmacie *ph) {
    Medicament *m = choisirMed(ph);
    if (!m) return 0;
    char num[TAILLE];
    lireNumeroLot("Numero du lot : ", num);
    int date = lireDate("Date de peremption (JJ/MM/AAAA) : ");
    if (date <= aujourdhui()) { printf("Refuse : lot deja perime.\n"); return 0; }
    Lot *l = chercherLot(m->lots, num);
    if (l && l->peremption != date) {
        printf("Refuse : ce lot existe avec une autre date.\n");
        return 0;
    }
    long place = QTE_MAX - quantitePhysique(m->lots);
    if (place <= 0) { printf("Refuse : quantite maximale atteinte.\n"); return 0; }
    int q = lireEntier("Quantite recue : ", 1, (int)place);
    Montant achat = lirePrix("Prix d'achat unitaire : ");
    if (enregistrerAppro(ph, m, num, date, q, achat) != OP_OK) {
        printf("Approvisionnement impossible.\n");
        return 0;
    }
    printf("Approvisionnement enregistre.\n");
    return 1;
}

int vendre(Pharmacie *ph) {
    Medicament *m = choisirMed(ph);
    if (!m) return 0;
    int dispo = stockLots(m->lots);
    printf("%s : %d unite(s) disponible(s).\n", m->nom, dispo);
    if (dispo == 0) { printf("Vente impossible.\n"); return 0; }
    int q = lireEntier("Quantite demandee : ", 1, QTE_MAX);
    Mouvement *avant = ph->historique.queue;
    Resultat r = enregistrerVente(ph, m, q);
    if (r != OP_OK) {
        printf(r == OP_STOCK ? "Vente refusee : stock insuffisant.\n"
                             : "Vente annulee.\n");
        return 0;
    }
    for (Mouvement *v = avant ? avant->suivant : ph->historique.tete; v; v = v->suivant)
        printf("  %d pris sur le lot %s\n", v->quantite, v->numeroLot);
    char total[32];
    printf("Vente enregistree. Total : %s\n", formater(q * m->prix, total));
    if (stockLots(m->lots) <= m->seuil) printf("ALERTE : stock bas.\n");
    return 1;
}

int retirerPerimes(Pharmacie *ph) {
    int erreur, n = retirerLotsPerimes(ph, &erreur);
    if (erreur) { printf("Memoire insuffisante : aucun lot retire.\n"); return 0; }
    printf("%d lot(s) perime(s) retire(s).\n", n);
    return n > 0;
}

void voirLots(const Pharmacie *ph) {
    Medicament *m = choisirMed(ph);
    if (!m) return;
    int n = 0;
    for (Lot *l = m->lots; l; l = l->suivant) {
        if (l->quantite == 0) continue;
        printf("Lot %-12s qte %7d  peremption ", l->numero, l->quantite);
        afficherDate(l->peremption);
        printf("%s\n", estPerime(l) ? "  [PERIME]" : "");
        n++;
    }
    if (!n) printf("Aucun lot en stock.\n");
}

void alertes(const Pharmacie *ph) {
    int n = 0;
    printf("\n--- Alertes ---\n");
    for (Medicament *m = ph->medicaments; m; m = m->suivant) {
        int s = stockLots(m->lots);
        if (s <= m->seuil) {
            printf("Stock bas : %s (%d, seuil %d)\n", m->nom, s, m->seuil);
            n++;
        }
        for (Lot *l = m->lots; l; l = l->suivant) {
            if (l->quantite > 0 && estPerime(l))
                printf("PERIME : %s, lot %s, qte %d\n", m->nom, l->numero, l->quantite);
            else if (prochePeremption(l))
                printf("Bientot perime : %s, lot %s, %d jour(s)\n",
                       m->nom, l->numero, joursRestants(l->peremption));
            else continue;
            n++;
        }
    }
    if (!n) printf("Aucune alerte.\n");
}

void afficherHistorique(const Pharmacie *ph) {
    static const char *noms[] = {"APPRO", "VENTE", "RETRAIT"};
    Filtre f = {0, -1, 0, DATE_MAX};
    f.idMed = lireEntier("Code du medicament (0 = tous) : ", 0, ID_MAX);
    f.type = lireEntier("Type 0.Tous 1.Appro 2.Vente 3.Retrait : ", 0, 3) - 1;
    lirePeriode(&f.debut, &f.fin);
    int n = 0;
    for (Mouvement *v = ph->historique.tete; v; v = v->suivant) {
        if (!correspond(v, &f)) continue;
        Medicament *m = chercherMed(ph, v->idMed);
        afficherDate(v->date);
        printf("  %-8s %-18.18s lot %-10s qte %7d", noms[v->type],
               m ? m->nom : "?", v->numeroLot, v->quantite);
        char somme[32];
        if (v->type == VENTE) printf("  %s", formater(v->montant, somme));
        printf("\n");
        n++;
    }
    printf("%d mouvement(s).\n", n);
}
