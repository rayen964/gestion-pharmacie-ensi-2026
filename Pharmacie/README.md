# Gestion d'une pharmacie de quartier (C99)

## Installation
Prerequis : GCC et make (Linux : paquet `build-essential` ; Windows : MinGW-w64).

    make            # compile
    ./pharmacie     # lance l'application

Sans make : compiler tous les `.c` de la racine sauf `web.c`.

## Interface web (HTML + CSS + JS, backend en C)
    make web        # puis ouvrir http://localhost:8080
Sans make, Linux / macOS :
`gcc -std=c99 utils.c lot.c medicament.c historique.c vente.c stats.c sauvegarde.c coherence.c web.c -o pharmacie_web`
Sous Windows (MinGW) : ajouter `-lws2_32` a la fin.
Lancer depuis le dossier du projet, et ouvrir l'adresse http://localhost:8080
(pas les fichiers .html par double-clic). Ne pas utiliser la console et le web en meme temps.

Le dossier `web/` contient `index.html`, `medicaments.html`, `fiche.html`, `appro.html`,
`vente.html`, `historique.html`, `rapport.html`, `style.css` et `app.js`.
Le serveur C fournit ces fichiers et une API JSON (`/api/...`) ; les formulaires
sont traites par le C (POST), qui sauvegarde puis redirige vers la page.

## Fonctionnalites
- Fiches des medicaments ; recherche par nom, code, categorie ou forme
- Lots avec date de peremption ; vente FEFO (le premier perime sort le premier)
- Approvisionnements, ventes, retrait des lots perimes
- Alertes et tableau de bord
- Historique filtrable par medicament, type et periode
- Chiffre d'affaires et top 5 des ventes
- Verification de coherence stock / historique

## Regles
- Montants stockes en entiers (millimes), 3 decimales au maximum.
- Prix d'achat saisi a chaque approvisionnement ; le cout est suivi par lot.
- Le retrait des lots perimes est complet ou nul.
- Un lot est perime a partir de sa date de peremption.
- 1 000 000 unites au maximum par medicament.
- Le caractere `;` est interdit dans les textes.

## Donnees
- Format actuel : PHARMACIE4. Les formats PHARMACIE2 et PHARMACIE3 restent
  lisibles (les lots PHARMACIE2 n'ont pas de prix d'achat).
- `pharmacie.dat` : donnees ; `pharmacie.dat.bak` : version precedente.
- Si `pharmacie.dat` est absent ou invalide, le `.bak` est recupere
  automatiquement (la derniere operation peut manquer). Un fichier abime
  est conserve avec l'extension `.corrompu`.

## Tests
    make test       # tests automatiques
    make asan       # tests avec controle memoire
    make valgrind   # si Valgrind est installe

## Structure
| Fichier | Role |
|---|---|
| main.c | menu console |
| web.c | serveur HTTP, API JSON, actions des formulaires |
| web/*.html, style.css, app.js | pages, design et affichage des donnees |
| medicament | fiches et recherche |
| lot | liste des lots |
| vente | operations de stock |
| historique | mouvements et filtres |
| stats | tableau de bord et ventes |
| coherence | controle stock / historique |
| sauvegarde | fichiers et recuperation |
| utils | saisie et dates |
| tests/test.c | tests automatiques |

## Limites
Application console, un seul utilisateur a la fois. La sauvegarde ne force pas l'ecriture physique
(pas de fsync) : une coupure de courant reste un risque.
