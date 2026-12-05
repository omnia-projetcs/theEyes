# Compact clip-in stand for Bob

This stand fits the **Waveshare ESP32-S3-Touch-LCD-1.85C-BOX-EN V2** (Ø58 × 51.1 mm) with its original speaker and enclosure. The display stands upright with its center 54 mm above the table. The assembled stand is **84.8 mm tall** with a **72 × 65 mm** footprint. Two built-in clips grip the cylindrical enclosure. The removable bezel holds a Ø50 mm Dophee glass cabochon.

| Part | Dimensions in the slicer |
| --- | --- |
| [Base with clips](base-compact.stl) | 72 × 65 × 68 mm |
| [Cabochon bezel](facade-compact.stl) | 61.6 × 80 × 5.2 mm |
| [Clip fit gauge](gabarit-compact.stl) | 72 × 15.8 × 68 mm |

![Assembled compact stand and clip-in cradle](apercu-compact.png)

## Printing and assembly

1. Print the fit gauge in **PETG** in the supplied STL orientation with a 0.4 mm nozzle, 0.2 mm layers, and five perimeters. The gauge reproduces the stand's clips. Press the enclosure into the gauge and check that both arms spring back into place. Print the stand with the same settings and 15–20% infill. All parts are designed to print without supports.
2. Insert the cabochon from the front with its flat side facing the display. The bezel has a Ø50.65 mm recess with a 3.5 mm depth to the ledge. Dry-fit the glass, then secure it with three small dots of clear, neutral-cure silicone on the ledge and follow the silicone manufacturer's curing instructions. Place three soft pads about 1.2 mm thick on the back of the ring, centered 27 mm from the axis. The pads rest against the original black rim of the Waveshare display.
3. Attach the bezel to the base using **two M3 × 14 mm cap-head or button-head screws** with heads up to Ø6 mm and two M3 nuts. Insert Bob from above with the display facing the cabochon and the USB-C port pointing down. Press on the edges of the enclosure until the clips spring back into place. To remove Bob, unplug the cable, spread the two arms, and lift the enclosure.
4. Connect USB-C through the front cutout. The port sits about **25 mm above the table**. A short straight plug works if the plug and cable bend fit within that clearance. For a longer plug, use a right-angle connector that routes the cable forward. **BOOT** triggers the usual action and **RESET** restarts Bob. Both buttons are accessible on the right side.

## Fit and export

The STL meshes and clearances were checked digitally. Use the gauge to check clip flexibility and grip with your enclosure and PETG. If the snap fit is too tight, increase `clip_throat` by 0.2 mm in the OpenSCAD model and export the gauge again. If the glass does not fit during the dry fit, measure its diameter and adjust `glass_diameter`. [OpenSCAD model](socle-bob-compact.scad)

Run these commands from this directory to export the print-ready parts with OpenSCAD.

```bash
openscad --export-format binstl -D 'part="base"' -o base-compact.stl socle-bob-compact.scad
openscad --export-format binstl -D 'part="facade"' -o facade-compact.stl socle-bob-compact.scad
openscad --export-format binstl -D 'part="gabarit"' -o gabarit-compact.stl socle-bob-compact.scad
```
