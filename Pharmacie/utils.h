#ifndef UTILS_H
#define UTILS_H

#define TAILLE 50
#define QTE_MAX 1000000      /* quantite maximale par lot et par medicament */
#define ID_MAX 1000000
#define PRIX_MAX 1000000000LL         /* 1 000 000.000 */
#define MONTANT_MAX (PRIX_MAX * QTE_MAX)

typedef long long Montant;            /* en millimes : 4.500 = 4500 */

void lireTexte(const char *msg, char *dest, int taille);
int lireEntier(const char *msg, int min, int max);
Montant lirePrix(const char *msg);
int analyserMontant(const char *s, Montant *res);    /* 1 si valide */
const char *formater(Montant m, char *buf);          /* buf : 32 caracteres */
void lireNumeroLot(const char *msg, char *dest);
int numeroValide(const char *s);
int contient(const char *texte, const char *motif);

int aujourdhui(void);
int dateValide(int j, int m, int a);
int dateCorrecte(int date);          /* date au format AAAAMMJJ */
int lireDate(const char *msg);
void afficherDate(int date);
int joursRestants(int date);

#endif
