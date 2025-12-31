# 🚀 Space Invaders Ultimate

Une implémentation moderne et complète du classique Space Invaders en C, avec support double interface (Terminal/Graphique) et architecture MVC stricte.


## 🎮 Présentation

**Space Invaders Ultimate** est une adaptation poussée du jeu d'arcade légendaire de 1978, développée en langage C avec une architecture MVC (Modèle-Vue-Contrôleur). 
Le projet propose deux interfaces utilisateur interchangeables:

- 🖥️ **Interface Terminal (Ncurses)** : Rendu ASCII/couleurs pour une expérience rétro dans le terminal
- 🎨 **Interface Graphique (SDL3)** : Rendu pixel-art haute résolution avec effets visuels et audio

### Points forts du projet

✅ **Architecture MVC stricte** : Séparation complète Modèle/Vue/Contrôleur avec injection de dépendances
✅ **Double interface** : Bascule au lancement entre mode texte et graphique
✅ **Mode Aventure** : Campagne de 15 niveaux répartis en 5 mondes thématiques avec boss
✅ **Mode Arcade** : Mode de jeu classique infini avec difficulté croissante
✅ **Support manettes** : Détection automatique et hotplug des contrôleurs de jeu
✅ **Effets audio** : Musiques adaptatives et effets sonores (SDL uniquement)
✅ **Sauvegarde** : Persistence des scores et de la progression aventure
✅ **Zéro fuite mémoire** : Code validé avec Valgrind

---

### 🏗️ Architecture

Le projet suit une architecture MVC stricte
Organisation des fichiers

1. Le Modèle (src/model/)

    Indépendance totale : Indépendant de toute bibliothèque graphique, ne contient aucun include lié à SDL ou Ncurses.

    Responsabilité : Gère l'état interne du jeu (positions des entités, calculs de collisions, gestion des niveaux et progression du mode aventure).

    Physique : Utilise un système de coordonnées logiques identique pour les deux vues.

2. Les Vues (src/view/) Sorties visuelles et sonores. Synchronise le matériel avec le Modèle.

    Polymorphisme : Utilise une interface générique (view.h) via des pointeurs de fonctions.

    Responsabilité : Observe le modèle et traduit les données en pixels (SDL) ou en caractères (Ncurses).

    Audio : Le module audio.c est piloté par la Vue SDL pour synchroniser les sons avec les événements du modèle.

3. Le Contrôleur (src/controller/)

    Abstraction : Reçoit les entrées brutes de la Vue et les traduit en commandes abstraites 

    Injection de dépendances : Utilise des callbacks pour interagir avec la vue (comme le remapping de touches) sans créer de dépendance circulaire.

include/ : Interfaces et configurations globales.

assets/ : Ressources audio, configurations de touches et sauvegardes


┌──────────────────────────────────────────────────────────────┐
│                       CONTRÔLEUR                             │
│  ┌────────────────────────────────────────────────────────┐ │
│  │  • Capture des événements (SDL/Ncurses)               │ │
│  │  • Traduction : Input → Commande abstraite            │ │
│  │  • Injection de dépendances (Callbacks void*)         │ │
│  │  • Débouncing et gestion des timers                   │ │
│  └────────────────────────────────────────────────────────┘ │
└───────────────┬──────────────────────────┬──────────────────┘
                │                          │
          Commandes                   Observation
          (write)                      (read-only)
                │                          │
                ▼                          ▼
┌───────────────────────────┐    ┌─────────────────────────────┐
│         MODÈLE            │    │          VUES               │
│  ┌─────────────────────┐  │    │  ┌───────────────────────┐ │
│  │ Physique (pure)     │  │    │  │  View Ncurses         │ │
│  │ Collisions          │  │    │  │  ┌─────────────────┐  │ │
│  │ États de jeu        │  │    │  │  │ Rendu ASCII     │  │ │
│  │ Mode Aventure       │  │    │  │  │ Input Terminal  │  │ │
│  │ Systèmes bonus      │  │    │  │  └─────────────────┘  │ │
│  │ Événements (flags)  │  │    │  └───────────────────────┘ │
│  └─────────────────────┘  │    │  ┌───────────────────────┐ │
│                           │    │  │  View SDL             │ │
│  NO DEPENDENCIES:         │    │  │  ┌─────────────────┐  │ │
│  ✗ SDL.h                  │    │  │  │ Rendu 2D        │  │ │
│  ✗ ncurses.h              │    │  │  │ Input Clavier   │  │ │
│  ✗ audio.h                │    │  │  │ Input Manette   │  │ │
│                           │    │  │  │ Effets visuels  │  │ │
└───────────────────────────┘    │  │  └─────────────────┘  │ │
                                 │  │  ┌─────────────────┐  │ │
                                 │  │  │ Audio           │  │ │
                                 │  │  │ (SDL_mixer)     │  │ │
                                 │  │  └─────────────────┘  │ │
                                 │  └───────────────────────┘ │
                                 └─────────────────────────────┘
### Principes respectés

- ✅ Le **Modèle** ne dépend d'aucune bibliothèque graphique (pas d'includes SDL/Ncurses)
- ✅ Les **Vues** observent le Modèle mais ne contiennent pas de logique métier
- ✅ Le **Contrôleur** traduit les inputs en commandes abstraites 



## 🌟 Fonctionnalités

### Modes de jeu

#### 🎯 Mode Arcade
- **Vagues infinies** d'ennemis avec difficulté progressive
- **3 niveaux de difficulté** (Facile/Normal/Difficile)
- Modes **1D** (horizontal) et **2D** (déplacement libre)
- Multijoueur local (**2 joueurs simultanés**)
- Système de **high scores** persistant

#### 🗺️ Mode Aventure
- **15 niveaux** répartis en **5 mondes** :
- 🌍 Terre (Défense spatiale)
- 🌙 Lune (Base alien)
- ☄️ Astéroïdes (Champ de mines)
- 🌌 Portail Galactique
- 🕳️ Le Vide (Boss final)
- Chaque monde a des aliens d'**apparence différente**
- **5 boss uniques** avec patterns d'attaque spéciaux
- **Cinématiques** uniques narratives entre les mondes entièrement faites à la main, aucune photo ni aucune vidéo

- **Sauvegarde** automatique de la progression
- **Vagues infinies** d'ennemis avec difficulté progressive
- **3 niveaux de difficulté** (Facile/Normal/Difficile)
- Modes **1D** (horizontal) et **2D** (déplacement libre)
- Multijoueur local (**2 joueurs simultanés**)


 * **Système de Boss :** Le boss possède une barre de vie, des mouvements et des patterns de tir uniques.
 * **Audio (SDL) :** Musique de fond, bruitages de tir et d'explosion (via SDL_mixer).
 * **Persistance :** Sauvegarde automatique du meilleur score (High Score) dans un fichier local.
 * **Animations :** Sprites animés pour les ennemis et effets de particules pour le moteur du joueur.
 
 Possibilité de jouer avec 1 ou 2 manettes, et 1 ou 2 claviers (et 1 manette 1 clavier)
 
 
### Powerups

- **Boucliers destructibles** : Protection progressive par bloc
- **7 types de bonus** :
- ❤️ Vie supplémentaire
- 🛡️ Bouclier temporaire
- 🔧 Réparation des bunkers
-  ⁝  Tir rapide
- 🔱 Triple tir
- ⚡ Boost de vitesse
- 💣 Bombe nucléaire (détruit tous les ennemis)

### Personnalisation

- **4 skins de vaisseau** (Classic/Heavy/Stealth/Alien)
- **Configuration des touches** : Remapping complet joueur 1 et 2
- **Réglage du volume** dans le menu principal ou en plein jeu (SDL)
- **Paramètres de difficulté** : Ajustement de la vitesse, cadence de tir, drop rate

---

---

## 💻 Prérequis

### Système d'exploitation
- Linux (Debian/Ubuntu recommandé)

### Outils de compilation et de base 
```bash
sudo apt update
sudo apt install build-essential gcc make pkg-config -y
```

### Bibliothèques requises

#### Pour la version Terminal (Ncurses)
```bash
sudo apt install libncurses5-dev libncursesw5-dev -y
```

#### Pour la version Graphique (SDL3)

(si on part de 0)
```bash
sudo apt install build-essential git cmake pkg-config \
libasound2-dev libpulse-dev libdbus-1-dev libudev-dev \
libx11-dev libxcursor-dev libxext-dev libxi-dev \
libxinerama-dev libxrandr-dev libxss-dev libxtst-dev \
libwayland-dev libxkbcommon-dev libegl1-mesa-dev libgles2-mesa-dev -y
```
```bash

# Aller dans un dossier temporaire
cd /tmp

# Cloner SDL3
git clone https://github.com/libsdl-org/SDL.git
cd SDL

# Créer un dossier de build
mkdir build && cd build

# Configurer, compiler et installer
cmake ..
make -j$(nproc)
sudo make install

cd /tmp

# Cloner SDL3_mixer
git clone https://github.com/libsdl-org/SDL_mixer.git
cd SDL_mixer

# Créer un dossier de build
mkdir build && cd build

# Configurer (SDL3_mixer trouvera automatiquement SDL3 installé précédemment)
cmake ..
make -j$(nproc)
sudo make install


sudo ldconfig

#si le nom et different, faire un lien symbolique
sudo ln -s /usr/local/lib/pkgconfig/sdl3-mixer.pc /usr/local/lib/pkgconfig/SDL3_mixer.pc

```

#### Vérification des dépendances
```bash
# Test ncurses
pkg-config --modversion ncurses

# Test SDL3
pkg-config --modversion sdl3
```

### Optionnel : Tests mémoire, manette,...
```bash
sudo apt install valgrind
```

---

## 📦 Installation

### 1. Télécharger le projet


### 2. Compiler les deux versions
```bash
make
```

Cette commande génère :
- `bin/space_invaders_sdl` (version graphique)
- `bin/space_invaders_ncurses` (version terminal)


### 3. Nettoyage
```bash
# Supprimer les fichiers temporaires
make clean

---

## 🚀 Utilisation

### Lancement rapide

#### Version graphique (SDL)
```bash
make run-sdl

```

#### Version terminal (Ncurses)
```bash
make run-ncurses

```



### Taille minimale du terminal (Ncurses)

Pour la version terminal, assurez-vous que votre terminal fait au minimum :
- **Largeur** : 82 caractères
- **Hauteur** : 28 lignes

---

## 🎮 Contrôles

### Configuration par défaut

#### Joueur 1
| Action | Clavier | Manette |
|--------|---------|---------|
| ⬅️ Gauche | `←` / `A` | D-Pad Gauche / Stick Gauche |
| ➡️ Droite | `→` / `D` | D-Pad Droite / Stick Droite |
| ⬆️ Haut (Mode 2D) | `↑` / `W` | D-Pad Haut / Stick Haut |
| ⬇️ Bas (Mode 2D) | `↓` / `S` | D-Pad Bas / Stick Bas |
| 🔫 Tirer | `Espace` | Bouton A (Sud) |

#### Joueur 2 (Coop)
| Action | Clavier |
|--------|---------|
| ⬅️ Gauche | `Q` |
| ➡️ Droite | `D` |
| ⬆️ Haut | `Z` |
| ⬇️ Bas | `S` |
| 🔫 Tirer | `E` |

#### Système
| Action | Touche 
|--------|--------
| ⏸️ Pause | `P` | 
| 🔄 Redémarrer | `R` |
| ❌ Quitter | `Échap` |
| 🔊 Volume - | `←` (dans le menu ou en pause) |
| 🔊 Volume + | `→` (dans le menu ou en pause) |

### Remapping des touches

1. Dans le menu principal, sélectionner **"CONTROLS"**
2. Naviguer avec `↑` / `↓`
3. Appuyer sur `Espace` sur l'action à modifier
4. Presser la nouvelle touche souhaitée
5. Appuyer sur `R` pour revenir au menu

**Note** : Les configurations sont sauvegardées automatiquement dans :
- `assets/keybindings.cfg` (SDL)
- `assets/keybindings_ncurses.cfg` (Ncurses)

---

## 🗺️ Mode Aventure

### Progression

Le mode Aventure propose une campagne narrative de **15 niveaux** :

```
Monde 1 : TERRE 🌍
├─ Niveau 1-1  
├─ Niveau 1-2 
└─ Niveau 1-3 : 🔴 BOSS - Commandant (Tir Rapide)

Monde 2 : LUNE 🌙
├─ Niveau 2-1 
├─ Niveau 2-2 
└─ Niveau 2-3 : 🔴 BOSS - Extracteur (Bouclier)

Monde 3 : ASTÉROÏDES ☄️
├─ Niveau 3-1 
├─ Niveau 3-2 
└─ Niveau 3-3 : 🔴 BOSS - Destroyer (Téléportation + Tir Rapide)

Monde 4 : PORTAIL GALACTIQUE 🌌
├─ Niveau 4-1 
├─ Niveau 4-2 
└─ Niveau 4-3 : 🔴 BOSS - Gardien (Invocation Sbires + Bouclier)

Monde 5 : LE VIDE 🕳️
├─ Niveau 5-1  
├─ Niveau 5-2 
└─ Niveau 5-3 : 🔴 BOSS FINAL - Empereur (Toutes capacités, variables selon sa vie)
```

### Capacités des Boss

Chaque boss possède des mécaniques uniques :

| Boss | Capacités | Stratégie |
|------|-----------|-----------|
| **Commandant** | Tir Rapide | Mouvement constant, tirs fréquents |
| **Extracteur** | Bouclier Cyclique | Invulnérable 50% du temps, visez les phases sans bouclier |
| **Destroyer** | Téléportation + Tir Rapide | Apparaît aléatoirement, tirs en rafales |
| **Gardien** | Invocation + Bouclier | Détruisez les sbires orbitaux en priorité |
| **Empereur** | Toutes + 3 Phases | Adapte son pattern selon ses PV restants |

### Cinématiques

Des scènes narratives en 3D procédural jouent automatiquement :
- 🎬 Ouverture : Invasion alien de la Terre
- 🎬 Transitions : Voyage spatial entre chaque monde
- 🎬 Victoire : Séquence de fin épique avec explosion du boss final



### Sauvegarde

La progression est automatiquement sauvegardée dans `assets/adventure_progress.dat` après chaque niveau complété.


---

## 📁 Structure du projet


space-invaders-ultimate/
├── assets/ # Ressources (sons, configs, saves)
│ ├── sounds/ # Effets sonores et musiques (WAV/OGG/MP3)
│ ├── keybindings.cfg # Config touches SDL
│ ├── keybindings_ncurses.cfg # Config touches Ncurses
│ ├── scores.txt# High scores (mode arcade)
│ └── adventure_progress.dat# Sauvegarde aventure (binaire)
│
├── include/# En-têtes (.h)
│ ├── model.h # Interface du modèle
│ ├── adventure.h # Système du mode aventure
│ ├── controller.h# Interface du contrôleur
│ ├── view.h# Interface générique des vues
│ ├── audio.h # Système audio
│ ├── keybindings.h # Gestion des touches
│ ├── config.h# Constantes globales
│ ├── view_sdl.h# vue sdl
│ ├── view_ncurses.h# vue ncurses
│ └── utils.h # Fonctions utilitaires (temps)
│
├── src/# Sources (.c)
│ ├── main.c# Point d'entrée + injection dépendances
│ ├── utils.c # Implémentation utils (get_time_ms, sleep_ms)
│ │
│ ├── model/
│ │ ├── model.c # Logique métier pure
│ │ └── adventure.c # Boss, niveaux, cinématiques
│ │
│ ├── controller/
│ │ ├── controller.c# Traduction Input → Commande
│ │ └── keybindings.c # Chargement/Sauvegarde touches
│ │
│ └── view/
│ ├── view_sdl.c# Rendu SDL3 + Inputs
│ ├── view_ncurses.c# Rendu Ncurses + Inputs
│ └── audio.c # Moteur audio (SDL_mixer)
│
├── build/# Fichiers objets (.o) générés
│ ├── sdl/# Objets version SDL
│ └── ncurses/# Objets version Ncurses
│
├── bin/# Exécutables générés
│ ├── space_invaders_sdl
│ └── space_invaders_ncurses
│
├── Makefile# Système de build
├── sdl_valgrind.supp # Suppressions Valgrind (SDL)
├── README.md # Ce fichier
└── LICENSE # Licence MIT


---

## 🧪 Tests mémoire

Le projet a été validé **sans fuite mémoire** avec Valgrind.

### Lancer les tests

```bash
# Analyse complète (Ncurses + SDL)
make valgrind

# Ou séparément :
make valgrind-ncurses# Génère valgrind-ncurses.txt
make valgrind-sdl# Génère valgrind-sdl.txt
```



---


### Bibliothèques utilisées
- [SDL3] Graphisme/Audio/Input
- [SDL3_mixer] Gestion de l'audio
- [Ncurses] Interface terminal avancée

### Ressources sonores
- Effets sonores et musiques : opengameart, freesound et bfxr


---

## 📄 Licence

Ce projet est distribué sous licence **MIT**.


