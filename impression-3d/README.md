# Socle 90° pour Bob

Le berceau reçoit le **Waveshare ESP32-S3-Touch-LCD-1.85C-BOX-EN V2**, avec son boîtier de haut-parleur de Ø58 × 51,1 mm. L’écran reste vertical, avec son centre à 80 mm de la table. Le cabochon Dophee Ø50 mm se monte face plate vers l’écran, dans une façade indépendante.

| Fichier | Dimensions d’impression |
| --- | --- |
| [base-bob.stl](base-bob.stl) | 84 × 82 × 67 mm |
| [facade-cabochon-50.stl](facade-cabochon-50.stl) | 64 × 104,3 × 5,2 mm |

Les STL sont orientés pour le plateau. Imprimer en **PETG**, avec une buse de 0,4 mm, des couches de 0,2 mm, 4 parois et 15 à 20 % de remplissage pour le socle. Les pièces sont conçues pour une impression sans supports. Garder la façade à plat jusqu’à son refroidissement.

## Montage

1. Poser le cabochon dans la façade, à sec. Le logement fait Ø50,65 mm et l’ouverture visible Ø47,8 mm. Une fois l’ajustement vérifié, fixer le verre avec trois petits points de silicone neutre transparent sur l’épaulement périphérique. Le laisser durcir selon la notice.
2. Fixer la façade au socle avec **2 vis M3 × 14 mm à tête cylindrique ou bombée** (tête Ø6 mm maximum) et 2 écrous M3. Les têtes se placent dans les lamages à l’avant. Au dos de la bague, répartir trois petites pastilles souples de 1,2 mm d’épaisseur, centrées à environ 27 mm de l’axe. Elles prennent appui sur le cadre noir d’origine, autour de l’écran.
3. Passer une sangle autoagrippante de **12 à 15 mm de large, environ 350 mm de long**, dans le tunnel du socle. Poser Bob dans le berceau, écran vers l’avant et USB-C en bas. Avancer le boîtier jusqu’aux pastilles, puis fermer la sangle autour de la partie cylindrique du haut-parleur. Garder sa face arrière dégagée.
4. Brancher le câble USB-C par dessous. Le socle laisse environ 43 mm entre le point bas du boîtier et le dessus de la base. Sur le côté droit, **BOOT** en haut déclenche l’action habituelle et **RESET** en bas redémarre Bob. Le tactile à travers le cabochon reste à vérifier avec le verre réel.

## Ajustement

Les maillages ont été vérifiés numériquement. Le serrage, le passage de la fiche du câble et la cote réelle du cabochon restent à valider au montage. Si le verre est trop serré, mesurer son diamètre et corriger `glass_diameter` ou `glass_diametral_clearance` dans [socle-bob.scad](socle-bob.scad). La profondeur du dôme est libre côté avant.

Pour réexporter les pièces avec OpenSCAD depuis ce dossier, utiliser les commandes suivantes.

```bash
openscad --export-format binstl -D 'part="base"' -o base-bob.stl socle-bob.scad
openscad --export-format binstl -D 'part="facade"' -o facade-cabochon-50.stl socle-bob.scad
```

Le plan Waveshare fixe le diamètre du boîtier avant et montre la disposition du port USB-C et des deux boutons. [Plan coté Waveshare](https://files.waveshare.com/wiki/ESP32-S3-Touch-LCD-1.85C/ESP32-S3-Touch-LCD-1_85C-dimension.pdf)
