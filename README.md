# WSG

Simulation en VST3 du *Weird Sound Generator* (Ray Wilson, Music From Outer Space, 2007), écrite avec [JUCE](https://juce.com)
d'après le schéma et la façade. Projet personnel, sans lien avec Music From Outer Space.

![Interface](interface.png)

## Ce qui est simulé

- **Les six oscillateurs** (Wacky, Zany et Weird pour chaque voix) avec les valeurs du schéma et les seuils typiques du CD40106 sous 9 V.
- **Le transistor Q1** (2N3904), qui conduit dans les deux sens, et la diode de Wackiness.
- **Le filtre Oddness** complet, avec la vitesse limitée du LM741.
- **L'extinction** : le condensateur d'alimentation se vide en une seconde environ.

Ce circuit ne se prête pas à Faust (basculements entre deux échantillons, transistor à résoudre) : le son est écrit
directement en C++ dans `src/WsgEngine.h`. Comparé au simulateur électronique ngspice : hauteurs à moins de 0,5 %,
filtre à moins de 0,5 dB jusqu'à 5 kHz.

## Suppositions

- LM741 dans le filtre (le schéma autorise aussi TL071 et LF411, plus rapides).
- Seuils typiques du CD40106 : d'une puce à l'autre, les hauteurs réelles peuvent s'écarter nettement.
- Condensateurs des deux voix légèrement dépareillés, comme des vrais.
- Pas simulés : souffle, influence des oscillateurs entre eux par l'alimentation, « ploc » de mise en marche.

## Ajouts du plugin

- **Clavier** : Libre (comme l'appareil), Les notes allument, Notes + hauteur (do3 = hauteur des boutons).
- **Volume** de sortie.

## Numéros de contrôleurs MIDI (CC)

Tous les canaux MIDI sont acceptés. Interrupteurs : 0 à 63 = Off, 64 à 127 = On.

| Commande | Voix A | Voix B |
|---|---|---|
| Wacky Freq | 20 | 102 |
| Zany Freq | 21 | 103 |
| Zaniness | 22 | 104 |
| Weird Freq | 23 | 105 |
| Wackiness | 24 | 106 |
| Wacky Too | 25 | 107 |
| Unusual | 26 | 108 |

| Filtre et général | CC |
|---|---|
| Coarse | 27 |
| Fine | 28 |
| Reson. | 29 |
| Twighlight Zone | 30 |
| Clavier | 31 |
| Volume | 109 |

## Récupérer le plugin compilé

Onglet **Actions** → dernière exécution réussie → **Artifacts** → **WSG-Windows**, puis suivre `INSTALLATION.txt`.

`outils/` contient les contrôles du moteur (`mesure.cpp`), la démonstration sonore (`demo.cpp`) et la capture de l'interface (`capture.cpp`).
