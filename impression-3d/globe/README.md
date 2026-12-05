# Spherical eye enclosure for Bob

The **Ø86 mm** sphere sits on a flat base. It fits the Waveshare ESP32-S3-Touch-LCD-1.85C-BOX-EN V2 with its original enclosure and speaker, and holds the display upright. The assembled enclosure is **92 mm tall**.

| Part | Dimensions in the slicer |
| --- | --- |
| [Front shell](globe-avant.stl) | 86 × 83.5 × 32.0 mm |
| [Rear shell with clips](globe-arriere.stl) | 86 × 83.5 × 58.6 mm |
| [Base with rear USB-C cable exit](globe-pied.stl) | 60 × 56.4 × 8.5 mm |

![Assembled sphere with the cable exiting at the rear and an underside view of the cable groove](apercu-globe.png)

## Printing and assembly

1. Print all three STL files in the supplied orientation in **PETG** with a 0.4 mm nozzle, 0.2 mm layers, and four to five perimeters. Enable organic supports from the build plate for the front shell, especially around the side opening. Check the rear shell's nut pocket overhangs in the slicer.
2. Dry-fit the **Ø50 mm** cabochon in the **Ø50.65 mm** front recess. The ledge sits **2.5 mm** below the opening. Face the flat side toward the display. Secure the glass with three small dots of clear, neutral-cure silicone around the ledge. The dome protrudes from the front of the sphere.
3. Place an M3 nut in each hexagonal pocket. Attach the rear shell to the base from underneath with **two M3 × 14 mm screws** with heads up to Ø6 mm. Slide the Waveshare enclosure into the rear shell, speaker first and USB-C port down. The two clips grip the black bezel around the display. Use all three STL files from this version so the mounting holes line up on either side of the cable groove.
4. Insert a compact right-angle USB-C plug with the cable pointing **toward the rear**. Feed the cable through the opening below the port, lay it in the groove under the base, and route it out the back. The exit has **6.5 mm of vertical clearance**. Attach the front shell with the remaining two M3 × 14 mm screws.
5. Use the side opening to access **BOOT** (action) and **RESET** (restart). The rear opening lets sound from the speaker pass through.

The STL meshes, glass recess, clearances, and routing for a Ø4.9 mm cable with a compact right-angle plug were checked digitally. Check the snap fit and cable clearance with your parts during assembly. The render shows a simulated iris.

## Export from OpenSCAD

```bash
openscad --export-format binstl -D 'part="avant"' -o globe-avant.stl socle-bob-globe.scad
openscad --export-format binstl -D 'part="arriere"' -o globe-arriere.stl socle-bob-globe.scad
openscad --export-format binstl -D 'part="pied"' -o globe-pied.stl socle-bob-globe.scad
```
