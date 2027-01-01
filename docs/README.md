# Rayman2Fix — Guide de l'installation

Rayman2Fix modernise l'édition PC GOG de **Rayman 2: The Great Escape**.
La version 1.0.0 prend en charge la version GOG hors ligne uniquement.
Cet exécutable ne contient pas les fichiers commerciaux du jeu.

## Installation neuve uniquement

1. Créer un **nouveau dossier vide** pour Rayman2Fix. Ne pas placer le nouveau
   lanceur dans une installation utilisant l'ancienne arborescence `rayman2/`
   ou `Rayman2Fix/` : aucune migration automatique n'est prise en charge.
2. Copier `Rayman2Fix.exe` et **un seul installateur GOG hors ligne** (`.exe`)
   avec tous ses fichiers `.bin` associés dans ce dossier. Aucun exécutable de
   jeu supplémentaire ni GOG Galaxy requis. Le lanceur utilise innoextract
   intégré sans exécuter le setup d'origine.
3. Exécuter simplement **`Rayman2Fix.exe`** : le lanceur installe,
   vérifie et démarre le jeu automatiquement.
   L'option `--install-only` est facultative : elle sert uniquement à
   installer ou vérifier **sans lancer le jeu**.

Lors de la première installation, la console affiche le nom de l’installateur
GOG, l’espace nécessaire, l’extraction, la copie et les contrôles d’intégrité.
Elle indique le nombre de fichiers, le volume traité et des noms de fichiers
au fil de chaque étape, même avec `Log=0`. L’option `--verbose` affiche
chaque fichier signalé. Le total de l’archive inclut des fichiers que le
lanceur écarte lors de la copie. Le dernier contrôle porte sur les fichiers
du jeu qui doivent rester inchangés.

Si un fichier `.bin` est absent ou illisible, la console indique le nom
demandé par l’extracteur. Conserver les noms d’origine et placer toutes
les parties de la même édition à côté du programme d’installation GOG.

Le lanceur refuse les versions inconnues de l'exécutable ou un installateur
GOG incompatible. L'exécutable original et les fichiers d'installation
GOG sont conservés sans modification. Aucune copie d'un ancien jeu ou de
ses sauvegardes n'est effectuée automatiquement.

## Arborescence

```text
Rayman2Fix.exe
Rayman2Fix.ini
Rayman2Fix_installer.log    (créé à l'installation ; conservé ensuite)
Rayman2Fix.log              (créé au premier lancement ; conservé ensuite)
game/
    rayman2.exe
    fix.dll
    glide2x.dll             (GameFrame Glide 2, vérifié par SHA-256)
    SDL3.dll                (SDL3 x86, vérifiée par SHA-256)
    rayman2.exe.manifest
    ubi.ini
    data/
    dll/
mods/
    textures/
        logo.rgba           (facultatif, fourni par l'utilisateur)
docs/
    LICENSE                   (licence GNU GPLv3 du projet)
    GameFrame-LICENSE-APACHE.txt
    SDL3-LICENSE.txt
    innoextract-notices.txt
    build-info.txt
    README.md
state/
    .rayman2fix-gog-files.tsv
```

- `game/` : fichiers nécessaires à Rayman 2 et DLL native du correctif.
  Toute version inconnue de `game/fix.dll` est remplacée par celle embarquée
  dans le lanceur, sans conserver de `fix.dll.bak`. Les anciens fichiers
  de sauvegarde propres à `fix.dll` sont supprimés après vérification.
  Cette règle ne concerne pas l’exécutable original du jeu.
- `mods/` : ressources facultatives personnelles. Si `Log=1`, le journal
  d'installation contient `MODS: intro_logo=missing`, `invalid-size`,
  `invalid-header` ou `header-valid` pour le fichier facultatif
  `mods/textures/logo.rgba`. `header-valid` vérifie seulement le format du
  fichier : seul un message `RUNTIME-GLIDE: INTRO-LOGO-HD: tile=...`
  dans le journal du jeu confirme le remplacement effectif d'une texture.
- `game/glide2x.dll` : GameFrame intégré au lanceur, installé et vérifié
  à côté de l’exécutable du jeu. Les trois DLL embarquées (`fix.dll`,
  `glide2x.dll`, `SDL3.dll`) sont remplacées sans sauvegarde permanente.
  Le nouveau fichier est préparé avant remplacement ; en cas d'échec,
  l'ancien reste en place. Les anciens fichiers `glide2x.dll.bak` et
  `glide2x.dll.bak.NUMERO` sont supprimés après vérification de la DLL active.
  Les fichiers personnels et l’exécutable original ne sont pas concernés.
  Aucun ajout au `PATH` n’est requis.
- **`docs/` : documentation, licence GNU GPLv3 du projet, notice Apache 2.0
  de GameFrame et `build-info.txt`.** Le lanceur extrait automatiquement
  `docs/LICENSE` et `docs/GameFrame-LICENSE-APACHE.txt` séparément.
- **`state/` : reçus d'installation et d'intégrité SHA-256 uniquement.**
  Ne pas les supprimer : ils sont indispensables à la vérification normale.
- `Rayman2Fix.ini` : unique fichier de configuration utilisateur du correctif.
  Lors d'une installation neuve, `[Debug] Log=1` permet de recueillir
  `Rayman2Fix_installer.log` puis `Rayman2Fix.log` pendant le premier
  lancement **vérifié et terminé normalement**. Après cette première
  session, l'installateur remplace automatiquement `Log=1` par `Log=0`.
  `--install-only`, `--verify` et les échecs de démarrage ne déclenchent
  pas ce changement. Un `Log=1` réactivé manuellement reste activé.
  **Les deux premiers journaux sont conservés**, y compris lors des
  lancements suivants avec `Log=0`. Ces lancements ne créent, ne modifient
  et ne suppriment aucun journal. Pour de nouveaux diagnostics, réactiver
  manuellement `Log=1` (les journaux seront alors remplacés à chaque
  nouvelle session correspondante, et non cumulés).
  La résolution de sortie suit automatiquement celle de l'écran principal ;
  il n'existe plus d'option `Resolution`. Le FOV 3D s'adapte au format
  de l'affichage, sans modifier le mode Glide interne 1024×768 en 4:3.
  `AspectRatio=Auto` conserve le panoramique et `AspectRatio=4:3` centre
  l'image classique. `game/ubi.ini` reste une configuration interne au jeu.
- Les journaux sont conservés à côté du lanceur, jamais dans `state/`
  ni dans `docs/`. L’en-tête de `Rayman2Fix.log` reprend les informations
  détectées au démarrage (Windows natif ou Wine, système hôte, processeur,
  mémoire, écrans, cartes et pilotes graphiques). Le code de sortie du jeu
  figure dans `Rayman2Fix_installer.log`.

## Utilisation et options

- `Rayman2Fix.exe --verify` : vérifier les données locales GOG.
- `Rayman2Fix.exe --verbose` : conserver la console visible et afficher les diagnostics détaillés.
- `Rayman2Fix.exe --help` : consulter les commandes disponibles.
- `[Graphics] FPSLimit=60` (défaut) : limite de 15 à 240 FPS ; 0 désactive
  le limiteur. Ce réglage est indépendant de la synchronisation verticale.
- `[Graphics] VSync=1` (défaut) : synchroniser la présentation OpenGL avec
  le rafraîchissement de l’écran ; 0 demande de la désactiver. Le pilote
  peut refuser ou imposer un autre réglage. Avec `Log=1`, rechercher
  `RUNTIME-GLIDE: VSYNC:` et `status=confirmed` dans le journal du jeu.
  La correction du déchirement a été validée sous Windows natif ; la
  cadence sous Wine et les demandes VSync=0/1 ont également été vérifiées
  dans les journaux du 4 décembre 2026.
- `[Features] SkipCinematics=1` (défaut) : autoriser Espace/Entrée/Échap
  à passer `jail_20` et la cinématique `learn_10` (saut natif F248 protégé).
  La première introduction `jail_10` et les autres cinématiques restent inchangées.
  Pour le débogage uniquement, ajouter manuellement `[Debug] DisableLearn10Skip=1`
  pour désactiver le saut de `learn_10` sans toucher à celui de `jail_20`.
  Cette option cachée n'est jamais générée par l'installateur.
- `[Features] RemoveDialogueBackgrounds=1` (défaut) : masquer les fonds
  natifs noirs derrière les dialogues.
- `[Features] RemoveCinematicBars=1` (défaut) : essayer de retirer les
  bandes cinématiques natives ; fonctionnalité expérimentale encore à
  confirmer visuellement dans le jeu.
- `[Features] MusicInPauseMenu=1` (défaut) : maintenir la musique du
  niveau pendant le menu Échap. Mettre une option à `0` pour la désactiver.
- `[Features] GamepadVibration=1` (défaut) : activer les vibrations de la
  manette. `0` coupe tous les effets moteurs sans désactiver les touches
  ou sticks ; redémarrer le jeu après une modification.

- `[Features] LoadingTransitionDuration=1500` (défaut) : durée indicative
  des écrans de chargement en millisecondes, de 0 à 10000. 0 désactive
  la temporisation ajoutée. La valeur est répartie sur les 34 intervalles
  typiques de progression native ; le temps réel dépend du chargement.
  Une nouvelle pression sur Croix / A, Entrée, Espace ou Échap annule
  uniquement la temporisation de l'écran de chargement en cours.

Les valeurs par défaut sont ajoutées aux installations neuves et aux INI
existants sans écraser les réglages de l'utilisateur.

Le chargement du runtime `game/fix.dll` utilise l'injection validée ; la
bibliothèque GameFrame est chargée depuis `game/glide2x.dll`.
Aucune DLL de substitution `winmm.dll` n'est distribuée par Rayman2Fix.

## En cas d'erreur d'installation

- **Espace disque insuffisant** : libérer au moins l'espace indiqué par
  la console (les valeurs `required_bytes` et `available_bytes` sont
  exprimées en octets), puis relancer. Pour GOG, l'extraction et sa copie
  de préparation coexistent temporairement sur le disque.
- **DLL impossible à remplacer** : fermer le jeu et les autres instances
  de Rayman2Fix, vérifier les droits d'écriture du dossier et relancer.
  Ne pas télécharger de DLL séparément.
- **Installation interrompue** : conserver les dossiers `game/`, `state/`,
  les sauvegardes personnelles et les répertoires temporaires signalés.
  Faire une copie du dossier complet avant toute récupération. Pour une
  installation neuve, utiliser un autre dossier vide et l’installateur GOG original.
- **Mise à jour de l'INI interrompue** : mettre à l'abri l'INI et les fichiers
  `.rayman2fix-new` / `.rayman2fix-previous` présents. Restaurer la version
  voulue sous le nom `Rayman2Fix.ini`, puis déplacer les fichiers temporaires
  hors du dossier d'installation.
- **Vérification en échec** : conserver les données existantes et relever
  le message exact. Ne pas supprimer `state/` ni les sauvegardes de jeu.
  L'installateur refuse de réextraire automatiquement par-dessus les fichiers
  personnels.

En lancement normal, les erreurs d'installation donnent lieu à une boîte
de dialogue, même avec `Log=0`. Après une installation réussie, le lanceur
masque sa propre console au démarrage du jeu. Un terminal déjà ouvert
reste visible. Les lancements suivants vérifient le jeu sans répéter
l’affichage de la première installation. Pour un diagnostic supplémentaire,
activer `[Debug] Log=1` et transmettre les journaux disponibles et le message
exact. Une erreur très précoce peut se produire avant l’ouverture du journal.

## Manettes

La bibliothèque SDL3 3.4.20 x86 est installée automatiquement. Aucune
configuration supplémentaire ni activation par Start n'est nécessaire.
Une seule manette commande le jeu à la fois ; une nouvelle action sur
une autre manette peut prendre le relais lorsque la précédente est au repos.
Le clavier reste utilisable.

Dans Options → Contrôles (menu principal ou pause Échap), le dessin
s'adapte à la famille de manette et les commandes physiques s'illuminent.
Ce menu est informatif : il ne permet pas de modifier le mappage.
Rond/B ou Échap permettent de revenir au menu précédent.

| Action | Xbox | PlayStation |
|---|---|---|
| Déplacement | Stick gauche | Stick gauche |
| Sauter / remonter | A | Croix |
| Tirer | B | Rond |
| Caméra gauche / droite | X ou LB / Y ou RB | Carré ou L1 / Triangle ou R1 |
| Rotation caméra | Stick droit | Stick droit |
| Cibler / plonger | LT | L2 |
| Statistiques | RT | R2 |
| Connaissance du monde* / appeler Murfy | Croix haut / bas | Croix haut / bas |
| Pause | Start | Options |

La nage, la plongée et la remontée ont été validées le 4 décembre 2026
avec les manettes Xbox 360 et PlayStation sous Wine (cf39c061).
Les deux commandes Connaissance du monde et Murfy utilisent la route F1
native du PC ; le contenu exact des écrans ouverts reste à confirmer.
Les indicateurs physiques ne prouvent pas à eux seuls l’effet en jeu.
Des tests ciblés sous Windows natif ont été réalisés (GOG et VSync), sans
prétendre à une couverture exhaustive. La CI Windows x86 reste obligatoire.

La notice zlib de SDL3 est installée dans `docs/SDL3-LICENSE.txt`.

## Documentation complète

La documentation de développement, les recherches et les protocoles d'essai
sont publiés dans le [répertoire docs du dépôt officiel](https://github.com/legluondunet/Rayman2Fix/tree/main/docs).

Le lanceur est distribué en **un seul fichier** et installe lui-même ses
composants libres au premier démarrage. Il ne distribue ni les données du
jeu ni un exécutable commercial. Rayman2Fix est placé sous licence GNU GPL version 3 uniquement
(`GPL-3.0-only`) ; le texte intégral est installé dans `docs/LICENSE`.
La licence Apache 2.0 de GameFrame est fournie séparément. Les notices
innoextract et de ses dépendances sont installées dans
`docs/innoextract-notices.txt`. L'édition GOG conserve son exécutable
original approuvé ; les archives d'origine restent intactes.
