<div align="center">

# ↗ Flèche

**La capture d'écran Windows où la flèche est déjà dans votre main.**

`Win` + `Maj` + `S` → on choisit la zone → on trace → `Entrée`. C'est fini.

[**Télécharger fleche.exe**](https://github.com/janjawish/fleche/releases/latest/download/fleche.exe) · 164 Ko · Windows 10 et 11 · rien à installer

<img src="docs/demo.gif" alt="Démonstration : on choisit une zone, on trace une flèche un rectangle autour d'un total erroné et deux numéros, puis on valide" width="820">

</div>

## Pourquoi

Des fois, la capture de Windows bug. On appuie sur `Win` + `Maj` + `S`, et rien ne vient, ou trop tard.

Et quand elle marche, montrer un simple détail demande d'ouvrir la capture, de cliquer sur « Formes », de choisir la flèche, puis enfin de la tracer.

Alors j'ai fait ça. Même raccourci, et **la flèche est sélectionnée d'office**.

## Ce que ça fait

| | |
|---|---|
| ↗ **Flèche** | Prête dès que la zone est choisie |
| ▭ **Rectangle** | Pour entourer |
| ╱ **Ligne** | Pour souligner |
| ① **Numéros** | Pour expliquer des étapes : un clic pose ①, le suivant ②, et ainsi de suite |

À la validation, l'image part à deux endroits en même temps :

- dans le **presse-papiers**, prête à coller ;
- dans le **dossier Captures d'écran de Windows**, le même que d'habitude, avec le même genre de nom.

Pas de pinceau, pas de palette, pas de compte, pas de réseau. C'est voulu.

<div align="center">
<img src="docs/resultat.png" alt="Image obtenue : une flèche et un rectangle rouges désignent « NaN € » dans un panier, avec les numéros 1 et 2" width="700">
</div>

## Installer

1. Téléchargez [`fleche.exe`](https://github.com/janjawish/fleche/releases/latest/download/fleche.exe) et rangez-le où vous voulez.
2. Double-cliquez dessus.

`Win` + `Maj` + `S` ouvre maintenant Flèche, et Flèche se lancera avec Windows.

> Le fichier n'est pas signé : Windows SmartScreen peut afficher un avertissement au premier lancement. Si vous préférez, [compilez-le vous-même](#compiler), c'est un seul fichier source.

## Raccourcis

| Touche | Action |
|---|---|
| `Win` + `Maj` + `S` | Capturer |
| `F` `R` `L` `N` | Flèche, rectangle, ligne, numéros |
| `Ctrl` + `Z` | Annuler le dernier tracé |
| `Entrée`, `Ctrl` + `C` ou ✓ | Enregistrer et copier |
| `Échap` ou ✕ | Abandonner, rien n'est gardé |

## Léger, en chiffres

| | |
|---|---|
| Programme | 1 fichier, 164 Ko |
| Mémoire privée au repos | environ 1,5 Mo |
| Dépendances | aucune, tout vient de Windows |
| Code | 1 fichier C++ |

Mesuré sous Windows 11. Au repos, Flèche attend le raccourci et ne fait rien d'autre. Les images de l'écran ne sont en mémoire que pendant la capture.

## Comment ça marche

- **Le raccourci.** Flèche intercepte `Win` + `Maj` + `S` avant Windows. L'outil de Microsoft n'est ni modifié ni supprimé : fermez Flèche et il revient aussitôt.
- **Un fil réservé au clavier.** Windows débranche sans prévenir un programme qui répond trop lentement au clavier. Le raccourci a donc son propre fil : enregistrer une grande image ne peut pas le bloquer.
- **L'écran est figé d'abord.** La photo est prise avant que quoi que ce soit s'affiche : ce que vous voyiez est ce que vous obtenez.
- **Plusieurs écrans.** Une capture peut couvrir tous les écrans, même s'ils n'ont pas la même mise à l'échelle.

## Arrêter ou désinstaller

```powershell
.\fleche.exe /off
```

Flèche s'arrête, ne se lance plus au démarrage, et l'outil de Windows reprend son raccourci. Il ne reste qu'à supprimer le fichier.

## Bon à savoir

- Si une fenêtre **lancée en administrateur** est au premier plan, Windows ne transmet pas le raccourci à Flèche. C'est l'outil de Microsoft qui s'ouvre.
- La touche `Impr. écran` n'est pas modifiée.

## Compiler

Il faut les outils C++ de Visual Studio ([Build Tools](https://visualstudio.microsoft.com/fr/downloads/) suffit).

```powershell
.\build.bat
```

Pour vérifier que tout marche, lancez `fleche.exe`, puis :

```powershell
powershell -STA -ExecutionPolicy Bypass -File .\test.ps1
```

L'essai prend la souris quelques secondes, fait une vraie capture avec les quatre outils, puis contrôle l'image enregistrée et le presse-papiers. Ajoutez `-Screen 1` pour le deuxième écran.
