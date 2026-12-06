#include <stdio.h>
#include <string.h>
#include "coherence.h"

int verifierCoherence(const Pharmacie *ph, int afficher) {
    int anomalies = 0;
    for (Medicament *m = ph->medicaments; m; m = m->suivant)
        for (Lot *l = m->lots; l; l = l->suivant) {
            long long solde = 0;
            int negatif = 0;
            for (Mouvement *v = ph->historique.tete; v; v = v->suivant) {
                if (v->idMed != m->id || strcmp(v->numeroLot, l->numero) != 0) continue;
                solde += v->type == APPRO ? v->quantite : -v->quantite;
                if (solde < 0) negatif = 1;      /* sortie avant l'entree */
            }
            if (solde == l->quantite && !negatif) continue;
            anomalies++;
            if (afficher)
                printf("Anomalie : %s, lot %s : stock %d, historique %lld%s\n",
                       m->nom, l->numero, l->quantite, solde,
                       negatif ? " (solde negatif en cours de route)" : "");
        }
    /* Mouvements qui ne correspondent a aucun lot */
    for (Mouvement *v = ph->historique.tete; v; v = v->suivant) {
        Medicament *m = chercherMed(ph, v->idMed);
        if (m && chercherLot(m->lots, v->numeroLot)) continue;
        anomalies++;
        if (afficher) printf("Anomalie : mouvement sans lot (%s)\n", v->numeroLot);
    }
    return anomalies;
}
