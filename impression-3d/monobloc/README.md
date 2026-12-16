# One-piece 45° stands for Bob

The display looks **45° above horizontal**. Choose one STL and print it in one piece, including the bezel, feet or stand, and two rear clips. All three versions take the Waveshare ESP32-S3-Touch-LCD-1.85C-BOX-EN V2 with its original Ø58 × 51.1 mm speaker enclosure and a Ø50 mm glass cabochon.

![Bob on two ogre feet, front and three-quarter views](apercu-ogre.png)

The **ogre** has two compact feet joined directly to the head. The screen centre sits about 57 mm above the table. The lower edge of the original speaker enclosure rests on the table between the heels in the nominal model. The grille stays clear. The button openings are on the right when facing Bob.

![Right side and rear of the ogre with the cable passing beside the speaker](arriere-ogre.png)

| Front view | Print dimensions, W × D × H | Estimated PETG including supports | Supports alone |
| --- | --- | --- | --- |
| [Ogre feet](bob-ogre.stl) | 84.8 × 113.5 × 87.9 mm | 126 g | 3 g |
| [Centred upright](bob-centre.stl) | 114.4 × 107.3 × 180.8 mm | 197 g | 8 g |
| [Inverted L](bob-monobloc.stl) | 148.7 × 107.3 × 180.8 mm | 235 g | 24 g |

The [two taller stands](apercu-monobloc.png) have a low oval foot. The inverted L offsets the head 64 mm to the right of the upright. Both use a compact right-angle USB-C plug.

## Check the cable before printing

The ogre takes a **straight USB-C plug**. Measure the rigid length protruding from the case while connected, including the strain relief. The model was checked with **25 mm exposed**, a 14 × 10 mm plug body and a flexible Ø4.9 mm lead. The cable must curve sideways immediately after the rigid end and follow a 14 mm centreline bend radius. Check that the cable can take this bend without springing back or pulling on the port. A longer rigid sleeve or a stiff braided cable may prevent the feet from sitting flat.

![Underside of the bare print and the assembled ogre with the lead routed under the right foot](passage-usb-ogre.png)

## Print

1. Keep **both soles or the oval base flat on the build plate**. Start with PETG, a 0.4 mm nozzle, 0.2 mm layers, five perimeters, five top and bottom layers and 20% gyroid infill.
2. The estimates above use PrusaSlicer 2.9.6 with **Snug supports**, 25° overhang threshold, 4 mm pattern spacing, two interface layers and 0.25 mm top contact distance. Allow supports on the part. Inspect the underside of the head and the offset arm in the layer preview.
3. Remove supports under the head, inside the bore, around the two clips and throughout the cable groove. Check that the clips flex independently and return to position before fitting the electronics.

## Fit and assemble

1. Set the switch on the left before insertion. With the cable disconnected from power, plug it into Bob. For the [taller stands](arriere-monobloc.png) only, point the elbow towards the speaker. Those models were checked with a 14 mm wide elbow protruding 13 mm and a Ø4.9 mm lead.
2. Hold the print off the table. Slide Bob in from the rear, screen first and USB-C down. Guide the plug through the notch with the lead hanging freely. Align BOOT and RESET with the two openings and ease the clips apart. Stop if anything catches.
3. Check that **both clips overlap the rear rim**. On the ogre, follow the groove around the big toe on the right as viewed from the front. Lay the cable along the sole and out behind the heel, clear of the speaker rim. On the taller stands, use the rear groove. Leave slack and check that both feet sit flat without rocking. To remove Bob, free the cable, support the case and gently spread both clips.
4. Dry-fit the glass from the front, flat face towards the display. The Ø50.65 mm recess is 2.5 mm deep with a Ø47.8 mm clear opening. Test the buttons, microphone and touch response before bonding. The left wall covers the switch and can affect sound pickup.
5. Disconnect power. Put three tiny dots of clear, neutral-cure silicone on the printed ledge, clear of the screen. Rest the stand so the opening faces up, seat the glass and follow the silicone manufacturer's curing instructions.

The sliced ogre has about 123 g of PETG after support removal. With a centred 300 g device and a 30 g glass as test loads, the calculated centre of gravity projects about 33 mm ahead of the back of the heels on a flat table. This estimate excludes cable tension. The model allows 1.2 mm of axial travel. The actual rim shape and print tolerances affect contact with the table. Check the clips, contact, cable flexibility, balance and touch response on the physical assembly before bonding the glass.

## Export

The [OpenSCAD source](socle-bob-monobloc.scad) defaults to the ogre feet. Choose `part="assemblage"` to preview the hardware. Adjust `glass_diameter` if needed.

```bash
openscad --export-format binstl -o bob-ogre.stl socle-bob-monobloc.scad
openscad --export-format binstl -D 'layout="decale"' -o bob-monobloc.stl socle-bob-monobloc.scad
openscad --export-format binstl -D 'layout="centre"' -o bob-centre.stl socle-bob-monobloc.scad
```
