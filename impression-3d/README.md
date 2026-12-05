# 90° stand for Bob

The cradle fits the **Waveshare ESP32-S3-Touch-LCD-1.85C-BOX-EN V2** with its Ø58 × 51.1 mm speaker enclosure. The display stands upright with its center 80 mm above the table. The separate bezel holds a Ø50 mm Dophee glass cabochon with its flat side facing the display.

| File | Print dimensions |
| --- | --- |
| [base-bob.stl](base-bob.stl) | 84 × 82 × 67 mm |
| [facade-cabochon-50.stl](facade-cabochon-50.stl) | 64 × 104.3 × 5.2 mm |

The STL files are oriented for the build plate. Print in **PETG** with a 0.4 mm nozzle, 0.2 mm layers, and four perimeters. Use 15–20% infill for the stand. Both parts print without supports. Keep the bezel flat as it cools.

## Assembly

1. Dry-fit the cabochon in the bezel. The recess is Ø50.65 mm and the visible opening is Ø47.8 mm. Once the glass fits, secure it with three small dots of clear, neutral-cure silicone on the ledge. Follow the silicone manufacturer's curing instructions.
2. Fasten the bezel to the stand with **two M3 × 14 mm cap-head or button-head screws** with heads up to Ø6 mm and two M3 nuts. Seat the screw heads in the front counterbores. Space three small, 1.2 mm thick soft pads around the back of the ring, with their centers about 27 mm from the axis. The pads rest against the original black rim around the display.
3. Thread a hook-and-loop strap **12–15 mm wide and about 350 mm long** through the tunnel in the stand. Set Bob in the cradle with the display facing forward and the USB-C port pointing down. Slide the enclosure forward until it touches the pads, then fasten the strap around the cylindrical speaker enclosure. Keep the back of the speaker clear.
4. Plug in the USB-C cable from below. There is about 43 mm of clearance between the bottom of the enclosure and the top of the base. On the right side, the upper **BOOT** button triggers the usual action and the lower **RESET** button restarts Bob. Check touch response through the actual glass after assembly.

## Fit and export

The meshes were checked digitally. Verify the strap fit, USB-C plug clearance, and actual cabochon diameter during assembly. If the glass fits too tightly, measure its diameter and adjust `glass_diameter` or `glass_diametral_clearance` in the OpenSCAD model. The dome can protrude freely at the front. [OpenSCAD model](socle-bob.scad)

Run these commands from this directory to export the print-ready parts with OpenSCAD.

```bash
openscad --export-format binstl -D 'part="base"' -o base-bob.stl socle-bob.scad
openscad --export-format binstl -D 'part="facade"' -o facade-cabochon-50.stl socle-bob.scad
```

The Waveshare drawing specifies the front housing diameter and shows where the USB-C port and both buttons sit. [Waveshare dimension drawing](https://files.waveshare.com/wiki/ESP32-S3-Touch-LCD-1.85C/ESP32-S3-Touch-LCD-1_85C-dimension.pdf)
