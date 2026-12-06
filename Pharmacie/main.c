#include <stdio.h>
#include <stdlib.h>
#include "medicament.h"
#include "vente.h"
#include "stats.h"
#include "sauvegarde.h"
#include "coherence.h"

static Pharmacie ph;

static void nettoyer(void) { libererPharmacie(&ph); }

int main(void) {
    atexit(nettoyer);
    if (!charger(&ph)) return 1;
    printf("=== PHARMACIE DE QUARTIER ===\n");
    if (verifierCoherence(&ph, 1))
        printf("ATTENTION : stock et historique ne concordent pas.\n");
    alertes(&ph);
    for (;;) {
        printf("\n 1. Ajouter un medicament      7. Voir les lots\n"
               " 2. Modifier une fiche         8. Alertes\n"
               " 3. Supprimer une fiche        9. Retirer les lots perimes\n"
               " 4. Liste et stocks           10. Historique\n"
               " 5. Approvisionnement         11. Rechercher\n"
               " 6. Vente                     12. Tableau de bord\n"
               " 13. Rapport des ventes       14. Verifier la coherence\n"
               " 0. Quitter\n");
        int modifie = 0;
        switch (lireEntier("Choix : ", 0, 14)) {
            case 1:  modifie = ajouterMed(&ph);     break;
            case 2:  modifie = modifierMed(&ph);    break;
            case 3:  modifie = supprimerMed(&ph);   break;
            case 4:  listerMed(&ph);                break;
            case 5:  modifie = approvisionner(&ph); break;
            case 6:  modifie = vendre(&ph);         break;
            case 7:  voirLots(&ph);                 break;
            case 8:  alertes(&ph);                  break;
            case 9:  modifie = retirerPerimes(&ph); break;
            case 10: afficherHistorique(&ph);       break;
            case 11: rechercherMed(&ph);            break;
            case 12: tableauDeBord(&ph);            break;
            case 13: rapportVentes(&ph);            break;
            case 14: {
                int n = verifierCoherence(&ph, 1);
                printf(n ? "%d anomalie(s).\n" : "Stock et historique coherents.\n", n);
                break;
            }
            case 0:
                if (sauvegarder(&ph)) { printf("Au revoir.\n"); return 0; }
                if (lireEntier("Quitter sans sauvegarder ? (1 oui, 0 non) : ", 0, 1)) return 1;
                break;
        }
        if (modifie && !sauvegarder(&ph))
            printf("ATTENTION : modification non enregistree sur le disque.\n");
    }
}
