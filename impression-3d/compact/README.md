# Socle compact à clips pour Bob

Ce socle reçoit le **Waveshare ESP32-S3-Touch-LCD-1.85C-BOX-EN V2** (Ø58 × 51,1 mm), avec son haut-parleur et son boîtier d’origine. L’écran est vertical à 90°, à 54 mm de la table. Le montage fait **84,8 mm de haut** sur une base de **72 × 65 mm**. Deux clips intégrés saisissent le cylindre. La façade amovible reçoit le cabochon Dophee Ø50 mm.

| Pièce | Dimensions dans le trancheur |
| --- | --- |
| [Base avec clips](base-compact.stl) | 72 × 65 × 68 mm |
| [Façade pour le cabochon](facade-compact.stl) | 61,6 × 80 × 5,2 mm |
| [Gabarit des clips](gabarit-compact.stl) | 72 × 15,8 × 68 mm |

![Socle compact monté et berceau à clips](apercu-compact.png)

## Impression et montage

1. Imprimer le gabarit en **PETG** dans l’orientation du STL, avec une buse de 0,4 mm, des couches de 0,2 mm et 5 parois. Il reproduit les clips du socle. Enfoncer le cylindre et vérifier que les deux bras reviennent en place. Imprimer ensuite le socle avec les mêmes réglages et 15 à 20 % de remplissage. Les trois pièces sont conçues pour une impression sans supports.
2. Essayer le cabochon à sec dans le logement de Ø50,65 mm, face plate vers l’écran. Le fixer avec trois petits points de silicone neutre transparent sur l’épaulement et le laisser durcir selon la notice. Au dos de la bague, poser trois petites pastilles souples d’environ 1,2 mm, centrées à 27 mm de l’axe, en appui sur le cadre noir du Waveshare.
3. Monter la façade sur la base avec **deux vis M3 × 14 mm à tête cylindrique ou bombée** (tête Ø6 mm maximum) et deux écrous M3. Présenter Bob par le haut, écran tourné vers le cabochon et port USB-C vers le bas. Descendre le boîtier à la verticale en appuyant sur ses bords jusqu’à ce que les clips reviennent en place. Pour le retirer, débrancher le câble, écarter les deux bras et soulever le boîtier.
4. Brancher l’USB-C par l’encoche avant. La hauteur disponible sous la prise est d’environ **25 mm jusqu’à la table**. Une fiche droite courte convient si sa fiche et son départ de câble tiennent dans cette hauteur. Pour une fiche plus longue, prévoir un connecteur coudé qui fait partir le câble vers l’avant. **BOOT** (action) et **RESET** (redémarrage) restent accessibles sur le côté droit.

## Ajustement

Les STL et les dégagements ont été contrôlés numériquement. Le gabarit permet de valider la souplesse et le serrage avec le boîtier et le PETG réels. Si l’encliquetage est trop serré, augmenter `clip_throat` de 0,2 mm dans [le modèle OpenSCAD](socle-bob-compact.scad), puis réexporter le gabarit. Si le verre ne s’emboîte pas à sec, mesurer son diamètre et ajuster `glass_diameter`.

```bash
openscad --export-format binstl -D 'part="base"' -o base-compact.stl socle-bob-compact.scad
openscad --export-format binstl -D 'part="facade"' -o facade-compact.stl socle-bob-compact.scad
openscad --export-format binstl -D 'part="gabarit"' -o gabarit-compact.stl socle-bob-compact.scad
```
