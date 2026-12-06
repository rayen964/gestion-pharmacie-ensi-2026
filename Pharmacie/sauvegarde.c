#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <time.h>
#include "sauvegarde.h"

#define TMP FICHIER ".tmp"
#define BAK FICHIER ".bak"
#define ANCIEN FICHIER ".bak.old"    /* ancienne copie, le temps du remplacement */
#define ENTETE "PHARMACIE4"          /* montants en millimes */
#define ENTETE_V3 "PHARMACIE3"       /* anciens formats : montants decimaux */
#define ENTETE_V2 "PHARMACIE2"

#ifdef TEST
int panneOuverture = -1, panneEcriture = -1, panneRenommage = -1, panneLecture = -1;

static int panne(int *compteur) {
    if (*compteur < 0) return 0;
    return (*compteur)-- == 0;
}
#else
#define panne(compteur) 0
#endif

static FILE *ouvrir(const char *nom, const char *mode) {
    if (panne(&panneOuverture)) { errno = EACCES; return NULL; }
    return fopen(nom, mode);
}

static int renommer(const char *de, const char *vers) {
    if (panne(&panneRenommage)) return -1;
    return rename(de, vers);
}

/* 1 si le fichier existe (meme illisible) */
static int present(const char *nom) {
    FILE *f = fopen(nom, "r");
    if (f) { fclose(f); return 1; }
    return errno != ENOENT;
}

static int ecrire(FILE *f, const Pharmacie *ph) {
    fprintf(f, "%s\n", ENTETE);
    for (Medicament *m = ph->medicaments; m; m = m->suivant) {
        fprintf(f, "M;%d;%s;%s;%s;%lld;%d\n",
                m->id, m->nom, m->categorie, m->forme, m->prix, m->seuil);
        for (Lot *l = m->lots; l; l = l->suivant)
            fprintf(f, "L;%d;%s;%d;%d;%lld\n", m->id, l->numero, l->quantite,
                    l->peremption, l->cout);
    }
    for (Mouvement *v = ph->historique.tete; v; v = v->suivant)
        fprintf(f, "H;%d;%d;%d;%s;%d;%lld\n", v->date, (int)v->type, v->idMed,
                v->numeroLot, v->quantite, v->montant);
    fprintf(f, "FIN\n");                 /* permet de detecter un fichier tronque */
    return !ferror(f);
}

static int ecrireVers(const Pharmacie *ph, const char *nom) {
    FILE *f = ouvrir(nom, "w");
    if (!f) return 0;
    int ok = ecrire(f, ph);
    if (panne(&panneEcriture)) ok = 0;       /* disque plein, par exemple */
    if (fclose(f) != 0) ok = 0;
    if (!ok) remove(nom);
    return ok;
}

/* A tout instant, FICHIER ou BAK contient une version complete.
   Aucune copie n'est effacee avant la reussite de tous les renommages. */
int sauvegarder(const Pharmacie *ph) {
    if (!ecrireVers(ph, TMP)) { printf("ERREUR : sauvegarde impossible.\n"); return 0; }

    if (!present(FICHIER)) {                 /* rien a archiver : BAK intact */
        if (renommer(TMP, FICHIER) == 0) return 1;
        printf("ERREUR : remplacement impossible.\n");
        return 0;
    }
    /* 1. mettre l'ancienne copie de cote */
    int ecartee = 0;
    if (present(BAK)) {
        remove(ANCIEN);                      /* superflu puisque BAK existe */
        if (renommer(BAK, ANCIEN) != 0) {
            printf("ERREUR : copie de securite impossible.\n");
            return 0;
        }
        ecartee = 1;
    }
    /* 2. le fichier actuel devient la copie */
    if (renommer(FICHIER, BAK) != 0) {
        if (ecartee && renommer(ANCIEN, BAK) != 0)
            printf("Ancienne copie conservee dans %s\n", ANCIEN);
        printf("ERREUR : copie de securite impossible.\n");
        return 0;
    }
    /* 3. installer le nouveau fichier */
    if (renommer(TMP, FICHIER) != 0) {
        if (renommer(BAK, FICHIER) != 0)
            printf("Version precedente conservee dans %s\n", BAK);
        else if (ecartee && renommer(ANCIEN, BAK) != 0)
            printf("Ancienne copie conservee dans %s\n", ANCIEN);
        printf("ERREUR : remplacement impossible.\n");
        return 0;
    }
    if (ecartee) remove(ANCIEN);             /* tout a reussi */
    return 1;
}

/* Montant : entier en millimes (v4) ou decimal des anciens formats */
static int lireMontant(const char *s, int version, Montant *res) {
    char reste;
    if (version == 4) return sscanf(s, "%lld%c", res, &reste) == 1 && *res >= 0 && *res <= MONTANT_MAX;
    double d;
    if (sscanf(s, "%lf%c", &d, &reste) != 1 || !(d >= 0 && d <= (double)MONTANT_MAX / 1000)) return 0;
    *res = (Montant)(d * 1000 + 0.5);
    return 1;
}

typedef enum { LIGNE_OK, LIGNE_INVALIDE, LIGNE_MEMOIRE } Ligne;

static Ligne lireLigne(Pharmacie *ph, const char *s, int version) {
    int fin = 0;
    char x[40];
    if (s[0] == 'M') {
        Medicament t = {0};
        if (sscanf(s, "M;%d;%49[^;];%49[^;];%49[^;];%39[^;];%d %n", &t.id, t.nom,
                   t.categorie, t.forme, x, &t.seuil, &fin) != 6 || s[fin] ||
            !lireMontant(x, version, &t.prix))
            return LIGNE_INVALIDE;
        if (t.id < 1 || t.id > ID_MAX || chercherMed(ph, t.id) || t.prix < 1 ||
            t.prix > PRIX_MAX || t.seuil < 0 || t.seuil > QTE_MAX)
            return LIGNE_INVALIDE;
        Medicament *m = malloc(sizeof *m);
        if (!m) return LIGNE_MEMOIRE;
        *m = t;
        insererMed(ph, m);
        return LIGNE_OK;
    }
    if (s[0] == 'L') {
        int id, q, d;
        char num[TAILLE];
        Montant cout = 0;
        if (version == 2) {
            if (sscanf(s, "L;%d;%49[^;];%d;%d %n", &id, num, &q, &d, &fin) != 4 || s[fin])
                return LIGNE_INVALIDE;
        } else if (sscanf(s, "L;%d;%49[^;];%d;%d;%39[^;]%n", &id, num, &q, &d, x, &fin) != 5 ||
                   s[fin] || !lireMontant(x, version, &cout))
            return LIGNE_INVALIDE;
        Medicament *m = chercherMed(ph, id);
        if (!m || !numeroValide(num) || chercherLot(m->lots, num) || !dateCorrecte(d) ||
            q < 0 || q > QTE_MAX || quantitePhysique(m->lots) + q > QTE_MAX)
            return LIGNE_INVALIDE;
        if (version == 3) {                  /* v3 : prix unitaire -> cout total */
            if (cout > PRIX_MAX) return LIGNE_INVALIDE;
            cout *= q;
        }
        Lot *l = creerLot(num, q, d);
        if (!l) return LIGNE_MEMOIRE;
        l->cout = cout;
        insererLot(&m->lots, l);
        return LIGNE_OK;
    }
    if (s[0] == 'H') {
        int d, type, id, q;
        char num[TAILLE];
        Montant montant;
        if (sscanf(s, "H;%d;%d;%d;%49[^;];%d;%39[^;]%n", &d, &type, &id, num, &q, x,
                   &fin) != 6 || s[fin] || !lireMontant(x, version, &montant))
            return LIGNE_INVALIDE;
        Medicament *m = chercherMed(ph, id);
        if (!m || !chercherLot(m->lots, num) || !dateCorrecte(d) || type < APPRO ||
            type > RETRAIT || q < 1 || q > QTE_MAX)
            return LIGNE_INVALIDE;
        Mouvement *v = creerMouvement(d, (TypeMvt)type, id, num, q, montant);
        if (!v) return LIGNE_MEMOIRE;
        ajouterMouvement(&ph->historique, v);
        return LIGNE_OK;
    }
    return LIGNE_INVALIDE;
}

/* INACCESSIBLE : panne de lecture ou de memoire, le fichier n'est pas juge abime */
typedef enum { LU, ABSENT, INVALIDE, INACCESSIBLE } Etat;

static Etat lireFichier(Pharmacie *ph, const char *nom) {
    FILE *f = ouvrir(nom, "r");
    if (!f) return errno == ENOENT ? ABSENT : INACCESSIBLE;
    char s[512];
    int n = 1, complet = 0, version = 0, memoire = 0;
    if (fgets(s, sizeof s, f)) {
        s[strcspn(s, "\r\n")] = '\0';
        if (strcmp(s, ENTETE) == 0) version = 4;          /* egalite exacte */
        else if (strcmp(s, ENTETE_V3) == 0) version = 3;
        else if (strcmp(s, ENTETE_V2) == 0) version = 2;
    }
    int ok = version != 0, erreurLecture = 0;
    while (ok && fgets(s, sizeof s, f)) {
        if (panne(&panneLecture)) { erreurLecture = 1; break; }
        n++;
        s[strcspn(s, "\r\n")] = '\0';
        if (complet) ok = 0;
        else if (strcmp(s, "FIN") == 0) complet = 1;
        else {
            Ligne r = lireLigne(ph, s, version);
            memoire = r == LIGNE_MEMOIRE;
            ok = r == LIGNE_OK;
        }
    }
    if (ferror(f)) erreurLecture = 1;
    fclose(f);
    if (erreurLecture || memoire) {
        printf("ERREUR : lecture de %s interrompue.\n", nom);
        libererPharmacie(ph);
        return INACCESSIBLE;
    }
    if (!ok || !complet) {
        printf("ERREUR : %s invalide (ligne %d).\n", nom, n);
        libererPharmacie(ph);
        return INVALIDE;
    }
    return LU;
}

int charger(Pharmacie *ph) {
    Etat principal = lireFichier(ph, FICHIER);
    if (principal == LU) return 1;
    if (principal == INACCESSIBLE) { printf("ERREUR : %s inaccessible.\n", FICHIER); return 0; }

    Etat copie = lireFichier(ph, BAK);
    if (principal == ABSENT && copie == ABSENT) return 1;     /* premier lancement */
    if (copie != LU) {
        printf("ERREUR : aucune copie de securite utilisable.\n");
        return 0;
    }
    /* Le fichier abime est mis de cote, jamais efface */
    if (principal == INVALIDE) {
        char ecarte[80];
        snprintf(ecarte, sizeof ecarte, "%s.%ld.corrompu", FICHIER, (long)time(NULL));
        if (renommer(FICHIER, ecarte) != 0) {
            printf("ERREUR : impossible d'ecarter le fichier abime.\n");
            libererPharmacie(ph);
            return 0;
        }
        printf("Fichier abime conserve sous le nom %s\n", ecarte);
    }
    /* La copie .bak reste en place ; on reconstruit le fichier principal */
    if (!ecrireVers(ph, TMP) || renommer(TMP, FICHIER) != 0) {
        printf("ERREUR : restauration impossible.\n");
        libererPharmacie(ph);
        return 0;
    }
    printf("RECUPERATION depuis %s : verifiez les dernieres operations,\n"
           "la plus recente peut manquer.\n", BAK);
    return 1;
}
