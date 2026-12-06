/* Tests automatiques : "make test" (executes dans un dossier temporaire) */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "vente.h"
#include "stats.h"
#include "sauvegarde.h"
#include "coherence.h"

static int total, echecs;
#define VERIFIER(c) do { total++; if (!(c)) { echecs++; \
    printf("ECHEC ligne %d : %s\n", __LINE__, #c); } } while (0)

static Medicament *nouveauMed(Pharmacie *ph, int id, Montant prix) {
    Medicament *m = calloc(1, sizeof *m);
    if (!m) exit(2);
    m->id = id;
    strcpy(m->nom, "Test");
    strcpy(m->categorie, "Cat");
    strcpy(m->forme, "Sirop");
    m->prix = prix;
    insererMed(ph, m);
    return m;
}

static int existe(const char *nom) {
    FILE *f = fopen(nom, "r");
    if (f) fclose(f);
    return f != NULL;
}

static void ecrireTexte(const char *texte) {
    FILE *f = fopen(FICHIER, "w");
    if (!f) exit(2);
    fputs(texte, f);
    fclose(f);
}

static void abimer(void) {
    FILE *f = fopen(FICHIER, "w");
    if (!f) exit(2);
    fputs("PHARMACIE4\nM;1;coupe", f);
    fclose(f);
}

static void contenu(const char *nom, char *buf, size_t taille) {
    FILE *f = fopen(nom, "r");
    size_t n = f ? fread(buf, 1, taille - 1, f) : 0;
    buf[n] = '\0';
    if (f) fclose(f);
}

#define V(prix) "PHARMACIE4\nM;1;A;B;C;" prix ";0\nFIN\n"

/* FICHIER = version 2, BAK = version 1, memoire = version 3 */
static void preparer(Pharmacie *ph) {
    remove(FICHIER); remove(FICHIER ".bak"); remove(FICHIER ".tmp");
    nouveauMed(ph, 1, 1);
    strcpy(ph->medicaments->nom, "A");
    strcpy(ph->medicaments->categorie, "B");
    strcpy(ph->medicaments->forme, "C");
    VERIFIER(sauvegarder(ph));
    ph->medicaments->prix = 2;
    VERIFIER(sauvegarder(ph));
    ph->medicaments->prix = 3;
}

static void intacts(void) {
    char d[200], b[200];
    contenu(FICHIER, d, sizeof d);
    contenu(FICHIER ".bak", b, sizeof b);
    VERIFIER(strcmp(d, V("2")) == 0);
    VERIFIER(strcmp(b, V("1")) == 0);
}

static void testerPannes(void) {
    Pharmacie ph = {0};
    /* Ecriture : ouverture puis disque plein */
    preparer(&ph);
    panneOuverture = 0; VERIFIER(!sauvegarder(&ph)); intacts();
    panneEcriture = 0;  VERIFIER(!sauvegarder(&ph)); intacts();
    VERIFIER(!existe(FICHIER ".tmp"));
    /* Echec de chacun des trois renommages */
    for (int i = 0; i < 3; i++) {
        panneRenommage = i;
        VERIFIER(!sauvegarder(&ph));
        panneRenommage = -1;
        intacts();
    }
    VERIFIER(sauvegarder(&ph));
    VERIFIER(!existe(FICHIER ".bak.old"));
    libererPharmacie(&ph);

    /* Lecture : une panne ne doit ni ecarter ni modifier les fichiers */
    preparer(&ph);
    libererPharmacie(&ph);
    panneOuverture = 0; VERIFIER(!charger(&ph)); intacts();
    panneLecture = 0;   VERIFIER(!charger(&ph)); intacts();
    VERIFIER(ph.medicaments == NULL);

    /* Recuperation qui echoue, puis qui reussit au lancement suivant */
    abimer();
    panneEcriture = 0;
    VERIFIER(!charger(&ph));
    VERIFIER(existe(FICHIER ".bak"));
    VERIFIER(charger(&ph));
    VERIFIER(ph.medicaments && ph.medicaments->prix == 1);
    libererPharmacie(&ph);
    remove(FICHIER); remove(FICHIER ".bak");
}

int main(void) {
    if (existe(FICHIER) || existe(FICHIER ".bak")) {
        printf("Refus : des donnees existent dans ce dossier.\n");
        return 2;
    }
    Pharmacie ph = {0};
    Medicament *a = nouveauMed(&ph, 1, 2000), *b = nouveauMed(&ph, 2, 10000);

    /* Approvisionnements */
    VERIFIER(enregistrerAppro(&ph, a, "L2", 20990601, 10, 1000) == OP_OK);
    VERIFIER(enregistrerAppro(&ph, a, "L1", 20990101, 5, 1000) == OP_OK);
    VERIFIER(enregistrerAppro(&ph, a, "L1", 20990202, 5, 1000) == OP_DATE);
    VERIFIER(enregistrerAppro(&ph, a, "L3", 20200101, 5, 1000) == OP_PERIME);
    VERIFIER(enregistrerAppro(&ph, a, "L3", 20990230, 5, 1000) == OP_DATE);
    VERIFIER(enregistrerAppro(&ph, a, "a;b", 20990101, 5, 1000) == OP_NUMERO);
    VERIFIER(enregistrerAppro(&ph, a, "L3", 20990101, 0, 1000) == OP_QUANTITE);
    VERIFIER(enregistrerAppro(&ph, a, "L3", 20990101, QTE_MAX, 1000) == OP_QUANTITE);
    VERIFIER(stockLots(a->lots) == 15);

    /* Ventes : refus sans effet, puis FEFO */
    VERIFIER(enregistrerVente(&ph, a, 16) == OP_STOCK);
    VERIFIER(enregistrerVente(&ph, a, -1) == OP_QUANTITE);
    VERIFIER(stockLots(a->lots) == 15);
    VERIFIER(enregistrerVente(&ph, a, 7) == OP_OK);
    VERIFIER(chercherLot(a->lots, "L1")->quantite == 0);
    VERIFIER(chercherLot(a->lots, "L2")->quantite == 8);
    VERIFIER(enregistrerAppro(&ph, b, "X", 20990101, 20, 1000) == OP_OK);
    VERIFIER(enregistrerVente(&ph, b, 3) == OP_OK);
    VERIFIER(verifierCoherence(&ph, 0) == 0);

    /* Statistiques et filtres */
    VenteMed *t;
    VERIFIER(chiffreAffaires(&ph, 0, DATE_MAX) == 44000);
    VERIFIER(classementVentes(&ph, 0, DATE_MAX, &t) == 2);
    VERIFIER(t[0].idMed == 1 && t[0].unites == 7 && t[1].unites == 3);
    free(t);
    VERIFIER(chiffreAffaires(&ph, 20000101, 20000131) == 0);
    Mouvement *v = ph.historique.tete;
    Filtre f = {0, APPRO, v->date, v->date};
    VERIFIER(correspond(v, &f));
    f.type = VENTE;
    VERIFIER(!correspond(v, &f));
    f.type = -1; f.debut = v->date + 1; f.fin = DATE_MAX;
    VERIFIER(!correspond(v, &f));

    /* Lot perime : non vendable puis retire */
    chercherLot(a->lots, "L2")->peremption = 20200101;
    VERIFIER(enregistrerVente(&ph, a, 1) == OP_STOCK);
    int erreur;
    VERIFIER(retirerLotsPerimes(&ph, &erreur) == 1 && !erreur);
    VERIFIER(verifierCoherence(&ph, 0) == 0);

    /* Incoherence detectee */
    b->lots->quantite++;
    VERIFIER(verifierCoherence(&ph, 0) == 1);
    b->lots->quantite--;

    /* Sauvegarde, rechargement et recuperation */
    VERIFIER(sauvegarder(&ph));
    VERIFIER(sauvegarder(&ph));              /* cree le .bak */
    libererPharmacie(&ph);
    VERIFIER(charger(&ph));
    VERIFIER(chiffreAffaires(&ph, 0, DATE_MAX) == 44000);
    VERIFIER(verifierCoherence(&ph, 0) == 0);
    libererPharmacie(&ph);

    abimer();
    VERIFIER(charger(&ph));                  /* fichier abime */
    VERIFIER(chercherMed(&ph, 2) && stockLots(chercherMed(&ph, 2)->lots) == 17);
    VERIFIER(existe(FICHIER) && existe(FICHIER ".bak"));
    libererPharmacie(&ph);

    remove(FICHIER);
    VERIFIER(charger(&ph));                  /* fichier absent */
    VERIFIER(existe(FICHIER));
    libererPharmacie(&ph);

    abimer();
    remove(FICHIER ".bak");
    VERIFIER(!charger(&ph));                 /* aucune copie : refus */
    VERIFIER(ph.medicaments == NULL);

    /* En-tete : egalite exacte exigee */
    ecrireTexte("PHARMACIE4xyz\nFIN\n");
    VERIFIER(!charger(&ph));
    ecrireTexte("PHARMACIE40\nFIN\n");
    VERIFIER(!charger(&ph));
    ecrireTexte("PHARMACIE4\r\nFIN\r\n");
    VERIFIER(charger(&ph));

    /* Ancien format : lisible, prix d'achat inconnu */
    ecrireTexte("PHARMACIE2\nM;1;A;B;C;2;0\nL;1;Z;4;20990101\n"
                "H;20260101;0;1;Z;4;0\nFIN\n");
    VERIFIER(charger(&ph));
    VERIFIER(chercherMed(&ph, 1)->lots->cout == 0);
    libererPharmacie(&ph);

    /* Ancien format v3 : decimaux convertis en millimes */
    ecrireTexte("PHARMACIE3\nM;1;A;B;C;4.5;0\nL;1;Z;4;20990101;1.25\n"
                "H;20260101;0;1;Z;4;5\nFIN\n");
    VERIFIER(charger(&ph));
    VERIFIER(chercherMed(&ph, 1)->prix == 4500);
    VERIFIER(chercherMed(&ph, 1)->lots->cout == 5000);
    libererPharmacie(&ph);

    /* Montants : saisie sans calcul flottant */
    Montant x = 0;
    char buf[32];
    VERIFIER(analyserMontant("4.5", &x) && x == 4500);
    VERIFIER(analyserMontant("0,001", &x) && x == 1);
    VERIFIER(analyserMontant("12", &x) && x == 12000);
    VERIFIER(!analyserMontant("1.2345", &x));
    VERIFIER(!analyserMontant("-1", &x));
    VERIFIER(!analyserMontant("0", &x));
    VERIFIER(!analyserMontant("1.", &x));
    VERIFIER(!analyserMontant("99999999999999999999", &x));
    VERIFIER(strcmp(formater(-1050, buf), "-1.050") == 0);

    /* Cout du stock : aucun millime perdu ni cree */
    a = nouveauMed(&ph, 1, 5000);
    VERIFIER(enregistrerAppro(&ph, a, "P", 20990101, 10, 0) == OP_PRIX);
    VERIFIER(enregistrerAppro(&ph, a, "P", 20990101, 1, 1000) == OP_OK);
    VERIFIER(enregistrerAppro(&ph, a, "P", 20990101, 2, 1001) == OP_OK);
    VERIFIER(a->lots->cout == 3002);
    VERIFIER(enregistrerVente(&ph, a, 1) == OP_OK);
    VERIFIER(a->lots->cout == 2001);
    VERIFIER(sauvegarder(&ph));
    libererPharmacie(&ph);
    VERIFIER(charger(&ph));
    VERIFIER(chercherMed(&ph, 1)->lots->cout == 2001);
    VERIFIER(enregistrerVente(&ph, chercherMed(&ph, 1), 2) == OP_OK);
    VERIFIER(chercherMed(&ph, 1)->lots->cout == 0);
    libererPharmacie(&ph);

    testerPannes();

    /* Retrait atomique : panne memoire sur le 2e mouvement */
    a = nouveauMed(&ph, 1, 5000);
    VERIFIER(enregistrerAppro(&ph, a, "P1", 20990101, 3, 1000) == OP_OK);
    VERIFIER(enregistrerAppro(&ph, a, "P2", 20990102, 4, 1000) == OP_OK);
    for (Lot *l = a->lots; l; l = l->suivant) l->peremption = 20200101;
    Mouvement *queue = ph.historique.queue;
    echecDans = 1;
    VERIFIER(retirerLotsPerimes(&ph, &erreur) == 0 && erreur);
    VERIFIER(quantitePhysique(a->lots) == 7);
    VERIFIER(ph.historique.queue == queue && queue->suivant == NULL);
    echecDans = -1;
    VERIFIER(retirerLotsPerimes(&ph, &erreur) == 2 && !erreur);
    VERIFIER(quantitePhysique(a->lots) == 0);
    VERIFIER(verifierCoherence(&ph, 0) == 0);
    libererPharmacie(&ph);

    printf("\n%d verifications, %d echec(s).\n", total, echecs);
    return echecs != 0;
}
