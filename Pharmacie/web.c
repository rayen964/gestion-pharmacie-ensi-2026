/* Backend web : serveur HTTP local (API JSON + fichiers du dossier web/).
   Reutilise la logique metier de l'application console. */
#ifndef _WIN32
#define _POSIX_C_SOURCE 200112L
#endif
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include <ctype.h>
#include <time.h>
#ifdef _WIN32
#include <winsock2.h>
typedef int socklen_t;
#else
#include <signal.h>
#include <unistd.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <netinet/in.h>
#include <arpa/inet.h>
typedef int SOCKET;
#define INVALID_SOCKET (-1)
#define closesocket close
#endif
#include "medicament.h"
#include "vente.h"
#include "stats.h"
#include "sauvegarde.h"
#include "coherence.h"

#define PORT_DEFAUT 8080
#define REQ_MAX 8192

static Pharmacie ph;
static SOCKET client;
static char jeton[33];          /* protege les formulaires contre les autres sites */

/* ---------- sortie ---------- */
static void envoyer(const char *s, size_t n) {
    while (n > 0) {
        int e = (int)send(client, s, (int)n, 0);
        if (e <= 0) return;
        s += e;
        n -= (size_t)e;
    }
}

static void out(const char *fmt, ...) {
    char buf[4096];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(buf, sizeof buf, fmt, ap);
    va_end(ap);
    envoyer(buf, strlen(buf));
}

static const char *argent(Montant m) {
    static char t[8][32];
    static int i;
    return formater(m, t[i = (i + 1) % 8]);
}

static const char *jour(int d) {
    static char t[4][16];
    static int i;
    char *b = t[i = (i + 1) % 4];
    snprintf(b, 16, "%02d/%02d/%04d", d % 100, d / 100 % 100, d / 10000);
    return b;
}

/* ---------- parametres des formulaires ---------- */
static int hexa(int c) { return isdigit(c) ? c - '0' : tolower(c) - 'a' + 10; }

/* Extrait et decode un champ ; 0 s'il est absent ou trop long */
static int champ(const char *donnees, const char *nom, char *dest, size_t taille) {
    size_t n = strlen(nom);
    const char *p = donnees;
    dest[0] = '\0';
    while (p && *p) {
        if (strncmp(p, nom, n) == 0 && p[n] == '=') {
            size_t k = 0;
            for (p += n + 1; *p && *p != '&'; p++) {
                int c = (unsigned char)*p;
                if (c == '+') c = ' ';
                else if (c == '%' && isxdigit((unsigned char)p[1]) && isxdigit((unsigned char)p[2])) {
                    c = hexa((unsigned char)p[1]) * 16 + hexa((unsigned char)p[2]);
                    p += 2;
                }
                if (c == 0 || k + 1 >= taille) { dest[0] = '\0'; return 0; }
                dest[k++] = (char)c;
            }
            dest[k] = '\0';
            return 1;
        }
        p = strchr(p, '&');
        if (p) p++;
    }
    return 0;
}

/* Memes regles que la saisie console : non vide, sans ';' ni retour a la ligne */
static int texte(const char *d, const char *nom, char *dest) {
    if (!champ(d, nom, dest, TAILLE) || !dest[0]) return 0;
    for (const char *p = dest; *p; p++)
        if (*p == ';' || (unsigned char)*p < 32 || *p == 127) return 0;
    return 1;
}

static int entier(const char *d, const char *nom, int min, int max, int *res) {
    char b[12];
    if (!champ(d, nom, b, sizeof b) || !b[0] || strlen(b) > 9) return 0;
    for (const char *p = b; *p; p++)
        if (!isdigit((unsigned char)*p)) return 0;
    long v = atol(b);
    if (v < min || v > max) return 0;
    *res = (int)v;
    return 1;
}

static int prix(const char *d, const char *nom, Montant *res) {
    char b[32];
    return champ(d, nom, b, sizeof b) && analyserMontant(b, res);
}

static int dateChamp(const char *d, const char *nom, int *res) {  /* AAAA-MM-JJ */
    char b[16], reste;
    int a, m, j;
    if (!champ(d, nom, b, sizeof b) || sscanf(b, "%4d-%2d-%2d%c", &a, &m, &j, &reste) != 3 ||
        !dateValide(j, m, a)) return 0;
    *res = a * 10000 + m * 100 + j;
    return 1;
}

/* ---------- API JSON (les pages HTML sont dans web/) ---------- */
enum { M_RIEN, M_OK, M_VENTE, M_SAISIE, M_EXISTE, M_ABSENT, M_STOCK, M_PERIME,
       M_DATE, M_QUANTITE, M_MEMOIRE, M_SUPPR, M_DISQUE, M_NB };

static void entete(const char *type) {
    out("HTTP/1.1 200 OK\r\nContent-Type: %s\r\nCache-Control: no-store\r\n"
        "Connection: close\r\n\r\n", type);
}

/* Ecrit une chaine JSON echappee */
static void jstr(const char *s) {
    char b[TAILLE * 6 + 3];
    size_t k = 0;
    b[k++] = '"';
    for (; *s && k < sizeof b - 8; s++) {
        unsigned char c = (unsigned char)*s;
        if (c == '"' || c == '\\') { b[k++] = '\\'; b[k++] = (char)c; }
        else if (c < 32) k += (size_t)snprintf(b + k, 8, "\\u%04x", c);
        else b[k++] = (char)c;
    }
    b[k++] = '"';
    envoyer(b, k);
}

static void cle(const char *nom, const char *valeur, int virgule) {
    out("%s\"%s\":", virgule ? "," : "", nom);
    jstr(valeur);
}

static void apiSession(void) {
    entete("application/json; charset=utf-8");
    out("{\"jeton\":\"%s\"}", jeton);
}

static void apiAccueil(void) {
    long meds = 0, lots = 0, ruptures = 0, proches = 0, perimes = 0, inconnues = 0;
    Montant achat = 0, vente = 0, marge = 0;
    for (Medicament *m = ph.medicaments; m; m = m->suivant) {
        meds++;
        if (stockLots(m->lots) == 0) ruptures++;
        for (Lot *l = m->lots; l; l = l->suivant) {
            if (l->quantite == 0) continue;
            lots++;
            if (estPerime(l)) { perimes++; continue; }
            vente += l->quantite * m->prix;
            if (l->cout > 0) { achat += l->cout; marge += l->quantite * m->prix - l->cout; }
            else inconnues += l->quantite;
            if (prochePeremption(l)) proches++;
        }
    }
    entete("application/json; charset=utf-8");
    out("{\"meds\":%ld,\"lots\":%ld,\"ruptures\":%ld,\"proches\":%ld,\"perimes\":%ld,"
        "\"inconnues\":%ld,\"anomalies\":%d,", meds, lots, ruptures, proches, perimes,
        inconnues, verifierCoherence(&ph, 0));
    out("\"achat\":\"%s\",\"vente\":\"%s\",\"marge\":\"%s\",\"alertes\":[",
        argent(achat), argent(vente), argent(marge));
    int n = 0;
    for (Medicament *m = ph.medicaments; m; m = m->suivant) {
        char d[200];
        if (stockLots(m->lots) <= m->seuil) {
            snprintf(d, sizeof d, "Stock %d (seuil %d)", stockLots(m->lots), m->seuil);
            out("%s{", n++ ? "," : "");
            cle("nom", m->nom, 0); cle("detail", d, 1); cle("etat", "Stock bas", 1);
            out(",\"niveau\":\"orange\"}");
        }
        for (Lot *l = m->lots; l; l = l->suivant) {
            int perime = l->quantite > 0 && estPerime(l);
            if (!perime && !prochePeremption(l)) continue;
            snprintf(d, sizeof d, "Lot %s, quantite %d, %s", l->numero, l->quantite, jour(l->peremption));
            out("%s{", n++ ? "," : "");
            cle("nom", m->nom, 0); cle("detail", d, 1);
            cle("etat", perime ? "Périmé" : "Bientôt périmé", 1);
            out(",\"niveau\":\"%s\"}", perime ? "rouge" : "orange");
        }
    }
    out("]}");
}

static void apiMedicaments(const char *q) {
    char motif[TAILLE];
    champ(q, "q", motif, sizeof motif);
    entete("application/json; charset=utf-8");
    out("[");
    int n = 0;
    for (Medicament *m = ph.medicaments; m; m = m->suivant) {
        char code[16];
        snprintf(code, sizeof code, "%d", m->id);
        if (motif[0] && strcmp(code, motif) && !contient(m->nom, motif) &&
            !contient(m->categorie, motif) && !contient(m->forme, motif)) continue;
        out("%s{\"id\":%d,", n++ ? "," : "", m->id);
        cle("nom", m->nom, 0); cle("categorie", m->categorie, 1); cle("forme", m->forme, 1);
        out(",\"prix\":\"%s\",\"stock\":%d,\"seuil\":%d}", argent(m->prix), stockLots(m->lots), m->seuil);
    }
    out("]");
}

static void apiFiche(const char *q) {
    int id;
    Medicament *m = entier(q, "id", 1, ID_MAX, &id) ? chercherMed(&ph, id) : NULL;
    entete("application/json; charset=utf-8");
    if (!m) { out("{\"ok\":false}"); return; }
    out("{\"ok\":true,\"id\":%d,", m->id);
    cle("nom", m->nom, 0); cle("categorie", m->categorie, 1); cle("forme", m->forme, 1);
    out(",\"prix\":\"%s\",\"seuil\":%d,\"lots\":[", argent(m->prix), m->seuil);
    int n = 0;
    for (Lot *l = m->lots; l; l = l->suivant) {
        if (l->quantite == 0) continue;
        out("%s{", n++ ? "," : "");
        cle("numero", l->numero, 0);
        out(",\"quantite\":%d,\"peremption\":\"%s\",\"cout\":\"%s\",\"niveau\":\"%s\"}",
            l->quantite, jour(l->peremption), l->cout ? argent(l->cout) : "inconnu",
            estPerime(l) ? "rouge" : prochePeremption(l) ? "orange" : "vert");
    }
    out("]}");
}

static void periode(const char *q, int *d, int *f) {
    if (!dateChamp(q, "du", d)) *d = 0;
    if (!dateChamp(q, "au", f)) *f = DATE_MAX;
}

static void apiHistorique(const char *q) {
    static const char *noms[] = {"Appro", "Vente", "Retrait"};
    Filtre f = {0, -1, 0, DATE_MAX};
    int t;
    if (entier(q, "type", 1, 3, &t)) f.type = t - 1;
    periode(q, &f.debut, &f.fin);
    entete("application/json; charset=utf-8");
    out("[");
    int n = 0;
    for (Mouvement *v = ph.historique.tete; v; v = v->suivant) {
        if (!correspond(v, &f)) continue;
        Medicament *m = chercherMed(&ph, v->idMed);
        out("%s{\"date\":\"%s\",\"type\":\"%s\",", n++ ? "," : "", jour(v->date), noms[v->type]);
        cle("nom", m ? m->nom : "?", 0); cle("lot", v->numeroLot, 1);
        out(",\"quantite\":%d,\"montant\":\"%s\"}", v->quantite,
            v->type == RETRAIT ? "-" : argent(v->montant));
    }
    out("]");
}

static void apiRapport(const char *q) {
    int d, f;
    periode(q, &d, &f);
    VenteMed *t;
    int n = classementVentes(&ph, d, f, &t);
    entete("application/json; charset=utf-8");
    out("{\"ca\":\"%s\",\"top\":[", argent(chiffreAffaires(&ph, d, f)));
    for (int i = 0; i < n && i < 5; i++) {
        out("%s{", i ? "," : "");
        cle("nom", chercherMed(&ph, t[i].idMed)->nom, 0);
        out(",\"unites\":%ld,\"montant\":\"%s\"}", t[i].unites, argent(t[i].montant));
    }
    if (n >= 0) free(t);
    out("]}");
}

/* ---------- actions (POST) ---------- */
static int code(Resultat r) {
    return r == OP_OK ? M_OK : r == OP_STOCK ? M_STOCK : r == OP_PERIME ? M_PERIME
         : r == OP_DATE ? M_DATE : r == OP_QUANTITE ? M_QUANTITE
         : r == OP_MEMOIRE ? M_MEMOIRE : M_SAISIE;
}

static int enregistrerFiche(const char *d, int ajout) {
    Medicament t = {0};
    if (!entier(d, "id", 1, ID_MAX, &t.id) || !texte(d, "nom", t.nom) ||
        !texte(d, "categorie", t.categorie) || !texte(d, "forme", t.forme) ||
        !prix(d, "prix", &t.prix) || !entier(d, "seuil", 0, QTE_MAX, &t.seuil))
        return M_SAISIE;
    Medicament *m = chercherMed(&ph, t.id);
    if (ajout) {
        if (m) return M_EXISTE;
        if (!(m = malloc(sizeof *m))) return M_MEMOIRE;
        *m = t;
        insererMed(&ph, m);
    } else {
        if (!m) return M_ABSENT;
        t.lots = m->lots;
        t.suivant = m->suivant;
        *m = t;
    }
    return M_OK;
}

static int supprimer(const char *d) {
    int id;
    if (!entier(d, "id", 1, ID_MAX, &id)) return M_SAISIE;
    Medicament **p = &ph.medicaments;
    while (*p && (*p)->id != id) p = &(*p)->suivant;
    if (!*p) return M_ABSENT;
    if ((*p)->lots) return M_SUPPR;      /* un historique implique des lots */
    Medicament *m = *p;
    *p = m->suivant;
    free(m);
    return M_OK;
}

static int operation(const char *d, int vente) {
    int id, q, date;
    if (!entier(d, "id", 1, ID_MAX, &id) || !entier(d, "qte", 1, QTE_MAX, &q)) return M_SAISIE;
    Medicament *m = chercherMed(&ph, id);
    if (!m) return M_ABSENT;
    if (vente) {
        Resultat r = enregistrerVente(&ph, m, q);
        return r == OP_OK ? M_VENTE : code(r);
    }
    char lot[TAILLE];
    Montant achat;
    if (!texte(d, "lot", lot) || !numeroValide(lot) || !dateChamp(d, "date", &date) ||
        !prix(d, "achat", &achat)) return M_SAISIE;
    for (char *c = lot; *c; c++) *c = (char)toupper((unsigned char)*c);
    return code(enregistrerAppro(&ph, m, lot, date, q, achat));
}

static void rediriger(const char *page, int msg) {
    out("HTTP/1.1 303 See Other\r\nLocation: %s?msg=%d\r\nContent-Length: 0\r\n"
        "Connection: close\r\n\r\n", page, msg);
}

static void erreurHttp(const char *statut) {
    out("HTTP/1.1 %s\r\nContent-Type: text/plain\r\nConnection: close\r\n\r\n%s\n", statut, statut);
}

static void traiterPost(const char *chemin, const char *d) {
    char j[40];
    if (!champ(d, "jeton", j, sizeof j) || strcmp(j, jeton)) { erreurHttp("403 Forbidden"); return; }
    const char *retour = "/medicaments.html";
    int msg, ancien;
    if (!strcmp(chemin, "/medicaments/ajouter")) msg = enregistrerFiche(d, 1);
    else if (!strcmp(chemin, "/medicaments/modifier")) msg = enregistrerFiche(d, 0);
    else if (!strcmp(chemin, "/medicaments/supprimer")) msg = supprimer(d);
    else if (!strcmp(chemin, "/appro")) { retour = "/appro.html"; msg = operation(d, 0); }
    else if (!strcmp(chemin, "/vente")) { retour = "/vente.html"; msg = operation(d, 1); }
    else if (!strcmp(chemin, "/retirer")) {
        retour = "/index.html";
        retirerLotsPerimes(&ph, &ancien);
        msg = ancien ? M_MEMOIRE : M_OK;
    } else { erreurHttp("404 Not Found"); return; }
    if ((msg == M_OK || msg == M_VENTE) && !sauvegarder(&ph)) msg = M_DISQUE;
    rediriger(retour, msg);
}

/* Pages HTML, CSS et JavaScript : fichiers du dossier web/ (liste fermee) */
static const struct { const char *url, *fichier, *type; } STATIQUES[] = {
    {"/", "index.html", "text/html; charset=utf-8"},
    {"/index.html", "index.html", "text/html; charset=utf-8"},
    {"/medicaments.html", "medicaments.html", "text/html; charset=utf-8"},
    {"/fiche.html", "fiche.html", "text/html; charset=utf-8"},
    {"/appro.html", "appro.html", "text/html; charset=utf-8"},
    {"/vente.html", "vente.html", "text/html; charset=utf-8"},
    {"/historique.html", "historique.html", "text/html; charset=utf-8"},
    {"/rapport.html", "rapport.html", "text/html; charset=utf-8"},
    {"/style.css", "style.css", "text/css; charset=utf-8"},
    {"/app.js", "app.js", "text/javascript; charset=utf-8"},
};

static int envoyerStatique(const char *url) {
    for (size_t i = 0; i < sizeof STATIQUES / sizeof *STATIQUES; i++) {
        if (strcmp(url, STATIQUES[i].url)) continue;
        char chemin[64];
        snprintf(chemin, sizeof chemin, "web/%s", STATIQUES[i].fichier);
        FILE *f = fopen(chemin, "rb");
        if (!f) { erreurHttp("404 Not Found"); return 1; }
        entete(STATIQUES[i].type);
        char b[1024];
        size_t n;
        while ((n = fread(b, 1, sizeof b, f)) > 0) envoyer(b, n);
        fclose(f);
        return 1;
    }
    return 0;
}

/* Lit la requete complete (en-tetes puis corps) */
static void servir(void) {
    char req[REQ_MAX + 1];
    int n = 0, total = -1;
    char *corps = NULL;
    while (n < REQ_MAX && (total < 0 || n < total)) {
        int r = (int)recv(client, req + n, REQ_MAX - n, 0);
        if (r <= 0) return;
        n += r;
        req[n] = '\0';
        if (total < 0 && (corps = strstr(req, "\r\n\r\n")) != NULL) {
            corps += 4;
            const char *cl = strstr(req, "Content-Length:");
            if (!cl) cl = strstr(req, "content-length:");
            long taille = cl && cl < corps ? atol(cl + 15) : 0;
            if (taille < 0 || taille > REQ_MAX - (corps - req)) { erreurHttp("413 Payload Too Large"); return; }
            total = (int)(corps - req + taille);
        }
    }
    if (total < 0 || n < total) return;
    req[total] = '\0';
    char methode[8], url[512];
    if (sscanf(req, "%7s %511s", methode, url) != 2) { erreurHttp("400 Bad Request"); return; }
    char *q = strchr(url, '?');
    if (q) *q++ = '\0';
    else q = "";
    if (!strcmp(methode, "POST")) traiterPost(url, corps);
    else if (strcmp(methode, "GET")) erreurHttp("405 Method Not Allowed");
    else if (!strcmp(url, "/api/session")) apiSession();
    else if (!strcmp(url, "/api/accueil")) apiAccueil();
    else if (!strcmp(url, "/api/medicaments")) apiMedicaments(q);
    else if (!strcmp(url, "/api/fiche")) apiFiche(q);
    else if (!strcmp(url, "/api/historique")) apiHistorique(q);
    else if (!strcmp(url, "/api/rapport")) apiRapport(q);
    else if (envoyerStatique(url)) {}
    else erreurHttp("404 Not Found");
}

static void creerJeton(void) {
    unsigned char o[16];
    FILE *f = fopen("/dev/urandom", "rb");
    if (!f || fread(o, 1, sizeof o, f) != sizeof o) {
        srand((unsigned)time(NULL) ^ (unsigned)clock());
        for (int i = 0; i < 16; i++) o[i] = (unsigned char)(rand() >> 4);
    }
    if (f) fclose(f);
    for (int i = 0; i < 16; i++) snprintf(jeton + 2 * i, 3, "%02x", o[i]);
}

int main(void) {
    const char *portEnv = getenv("PORT");
    int port = PORT_DEFAUT;
    if (portEnv && *portEnv) {
        char *fin;
        long valeur = strtol(portEnv, &fin, 10);
        if (*fin == '\0' && valeur >= 1 && valeur <= 65535) port = (int)valeur;
    }
#ifdef _WIN32
    WSADATA w;
    if (WSAStartup(MAKEWORD(2, 2), &w) != 0) return 1;
#else
    signal(SIGPIPE, SIG_IGN);
#endif
    if (!charger(&ph)) return 1;
    creerJeton();
    SOCKET serveur = socket(AF_INET, SOCK_STREAM, 0);
    if (serveur == INVALID_SOCKET) { printf("Erreur socket.\n"); return 1; }
#ifndef _WIN32
    int un = 1;
    setsockopt(serveur, SOL_SOCKET, SO_REUSEADDR, &un, sizeof un);
#endif
    struct sockaddr_in a;
    memset(&a, 0, sizeof a);
    a.sin_family = AF_INET;
    a.sin_port = htons((unsigned short)port);
    a.sin_addr.s_addr = htonl(INADDR_ANY);           /* accessible depuis Render */
    if (bind(serveur, (struct sockaddr *)&a, sizeof a) != 0 || listen(serveur, 16) != 0) {
        printf("Port %d indisponible (application deja lancee ?).\n", port);
        return 1;
    }
    printf("Serveur demarre sur le port %d.\n", port);
    fflush(stdout);
    for (;;) {
        client = accept(serveur, NULL, NULL);
        if (client == INVALID_SOCKET) continue;
        /* delai maximal : une connexion muette ne doit pas bloquer le serveur */
#ifdef _WIN32
        DWORD delai = 2000;
#else
        struct timeval delai = {2, 0};
#endif
        setsockopt(client, SOL_SOCKET, SO_RCVTIMEO, (const char *)&delai, sizeof delai);
        servir();
        closesocket(client);
    }
}
