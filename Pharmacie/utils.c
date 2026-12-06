#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <time.h>
#include "utils.h"

/* Lit une ligne non vide, sans ';' (separateur du fichier de sauvegarde) */
void lireTexte(const char *msg, char *dest, int taille) {
    char buf[256];
    for (;;) {
        printf("%s", msg);
        fflush(stdout);
        if (!fgets(buf, sizeof buf, stdin)) {
            printf("\nFin de saisie.\n");
            exit(0);                 /* la memoire est liberee par atexit */
        }
        if (!strchr(buf, '\n')) {
            int c;
            while ((c = getchar()) != '\n' && c != EOF) {}
        }
        buf[strcspn(buf, "\r\n")] = '\0';
        if (buf[0] == '\0') continue;
        if (strchr(buf, ';')) { printf("Le caractere ';' est interdit.\n"); continue; }
        if ((int)strlen(buf) >= taille) {
            printf("Texte trop long (%d caracteres maximum).\n", taille - 1);
            continue;
        }
        strcpy(dest, buf);
        return;
    }
}

int lireEntier(const char *msg, int min, int max) {
    char buf[32], reste;
    long v;
    for (;;) {
        lireTexte(msg, buf, sizeof buf);
        if (strlen(buf) < 10 && sscanf(buf, "%ld %c", &v, &reste) == 1 && v >= min && v <= max)
            return (int)v;
        printf("Valeur invalide (%d a %d).\n", min, max);
    }
}

/* Conversion texte -> millimes sans aucun calcul flottant */
int analyserMontant(const char *s, Montant *res) {
    Montant v = 0;
    int chiffres = 0, decimales = -1;
    for (; *s; s++) {
        if ((*s == '.' || *s == ',') && decimales < 0 && chiffres) { decimales = 0; continue; }
        if (!isdigit((unsigned char)*s) || decimales == 3) return 0;
        v = v * 10 + (*s - '0');
        if (v > PRIX_MAX) return 0;
        chiffres++;
        if (decimales >= 0) decimales++;
    }
    if (!chiffres || decimales == 0) return 0;
    for (int i = decimales < 0 ? 0 : decimales; i < 3; i++) v *= 10;
    if (v < 1 || v > PRIX_MAX) return 0;
    *res = v;
    return 1;
}

Montant lirePrix(const char *msg) {
    char buf[32];
    Montant v;
    for (;;) {
        lireTexte(msg, buf, sizeof buf);
        if (analyserMontant(buf, &v)) return v;
        printf("Prix invalide (exemple : 4.500, 3 decimales au maximum).\n");
    }
}

const char *formater(Montant m, char *buf) {
    Montant a = m < 0 ? -m : m;
    snprintf(buf, 32, "%s%lld.%03lld", m < 0 ? "-" : "", a / 1000, a % 1000);
    return buf;
}

/* Numero de lot : lettres, chiffres et tirets uniquement */
int numeroValide(const char *s) {
    if (*s == '\0' || strlen(s) >= TAILLE) return 0;
    for (; *s; s++)
        if (!isalnum((unsigned char)*s) && *s != '-') return 0;
    return 1;
}

/* Les numeros sont mis en majuscules : "ab1" et "AB1" designent le meme lot */
void lireNumeroLot(const char *msg, char *dest) {
    for (;;) {
        lireTexte(msg, dest, TAILLE);
        if (numeroValide(dest)) break;
        printf("Numero invalide (lettres, chiffres et '-').\n");
    }
    for (; *dest; dest++) *dest = (char)toupper((unsigned char)*dest);
}

/* Recherche d'une sous-chaine sans tenir compte de la casse */
int contient(const char *texte, const char *motif) {
    for (; *texte; texte++) {
        size_t i = 0;
        while (motif[i] && texte[i] &&
               tolower((unsigned char)texte[i]) == tolower((unsigned char)motif[i])) i++;
        if (!motif[i]) return 1;
    }
    return 0;
}

int aujourdhui(void) {
    time_t t = time(NULL);
    struct tm *d = localtime(&t);
    return (d->tm_year + 1900) * 10000 + (d->tm_mon + 1) * 100 + d->tm_mday;
}

int dateValide(int j, int m, int a) {
    int jours[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    if (a < 2000 || a > 2100 || m < 1 || m > 12) return 0;
    if ((a % 4 == 0 && a % 100 != 0) || a % 400 == 0) jours[1] = 29;
    return j >= 1 && j <= jours[m - 1];
}

int dateCorrecte(int d) { return d > 0 && dateValide(d % 100, d / 100 % 100, d / 10000); }

int lireDate(const char *msg) {
    char buf[32], reste;
    int j, m, a;
    for (;;) {
        lireTexte(msg, buf, sizeof buf);
        if (sscanf(buf, "%2d/%2d/%4d %c", &j, &m, &a, &reste) == 3 && dateValide(j, m, a))
            return a * 10000 + m * 100 + j;
        printf("Date invalide (format JJ/MM/AAAA).\n");
    }
}

void afficherDate(int d) {
    printf("%02d/%02d/%04d", d % 100, d / 100 % 100, d / 10000);
}

static time_t versTemps(int d) {
    struct tm t = {0};
    t.tm_year = d / 10000 - 1900;
    t.tm_mon = d / 100 % 100 - 1;
    t.tm_mday = d % 100;
    t.tm_hour = 12;
    t.tm_isdst = -1;
    return mktime(&t);
}

int joursRestants(int date) {
    double s = difftime(versTemps(date), versTemps(aujourdhui()));
    return (int)(s / 86400.0 + (s >= 0 ? 0.5 : -0.5));
}
