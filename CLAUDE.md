# Flèche

- Type : application Windows native, un seul fichier (`fleche.cpp`, Win32 + GDI+). Ni serveur, ni port, ni sous-domaine.
- Compiler : `.\build.bat`. Tester : lancer `fleche.exe`, puis `test.ps1` (prend la souris quelques secondes, `-Screen 1` pour le deuxième écran).
- Publier : `gh release create vX.Y.Z fleche.exe`. L'exe n'est jamais dans Git.
- Quatre outils : flèche (par défaut), rectangle, ligne, numéros (le numéro vient de l'ordre de pose). Pas de dessin libre.
- Le crochet clavier reste sur son propre fil : Windows le retire s'il répond trop lentement.
