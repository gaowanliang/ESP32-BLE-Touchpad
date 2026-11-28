# TM2334 enclosure

English · [简体中文](README.zh-CN.md)

![Enclosure and internal layout preview](preview.jpg)

This four-screw CAD prototype is **106.62 × 71.67 × 9.20 mm**, or **72.37 mm** wide including the power slider. The original touch surface forms the front. The frame follows its outline with a 0.48 mm perimeter gap for click movement. The cover sits flush against the bottom and has a 0.53 mm outer chamfer.

## Files

| File | Use |
| --- | --- |
| [Case_frame.stl](Case_frame.stl) / [Service_cover.stl](Service_cover.stl) | Millimeter STL, positioned for printing |
| [Case_frame.step](Case_frame.step) / [Service_cover.step](Service_cover.step) | Editable solid CAD in assembly coordinates |
| [LCD_Window.dxf](LCD_Window.dxf) | 28.80 × 13.90 mm screen cutout with R0.40 corners |
| [tm2334_case.py](tm2334_case.py) | Parametric CadQuery source |

The case has three tactile button positions. Firmware uses A and B. Leave C electrically open when replicating the current design. See the [wiring diagram](../README.md).

## Fit and clearances

| Area | Nominal configuration in millimeters |
| --- | --- |
| Mechanical click | Rear tabs locate the touchpad. Two integral front flexures support it. The front moves toward a post on the cover, with a 0.10 static gap and about 0.39 travel to the stops |
| Cover buttons | 6 × 6 × 2.50 switches on separate seats, 18 center spacing. Flush cantilever leaves are 4.0 wide, with a 0.64 slot, 0.87 thin section, 0.18 plunger gap and an individual stop |
| Power slider | Fit based on an 8.8 × 4.5 body and a 4.0 slider. The tip extends 0.70 beyond the sidewall. The model accommodates 1.7 travel in each direction |
| USB-C | Outer aperture 8.75 × 3.10, R1.15. Inner clearance 9.54 × 3.76. The connector face sits 0.49 inboard, and the cover supplies the upper edge of the port cutout |
| S3 underside | Mounting surfaces are raised by 0.74. Static board-to-pad gap is 1.52, with about 1.15 minimum at the click stop. The wire route to the center accepts a 2.5 × 1.0 envelope |
| S3 locating features | A 4.30 × 3.90 rounded post faces the processor with a 0.15 gap. Fit an approximately 0.20 thin insulating pad. The 1.45 × 2.85 board-end stop leaves 0.10 along the USB-C axis |
| Battery | Nominal protected pack 51 × 34 × 4.2. The thinnest clearance toward the touchpad is about 1.6. Route from the protection-board end into the center |
| Display | 30.00 × 24.04 PCB. Four Ø2.0 holes are spaced 24.80 × 18.80. The 28.40 × 13.50 panel and left flex-tail envelope fit a 28.80 × 13.90 window. Screen face to PCB back is 3.00 on the prototype |
| Display back | Rear parts and the cable are modeled with up to 1.50 protrusion. Check the actual board before assembly |
| Antenna | The antenna faces the open center, away from the screen and battery in plan view. The touchpad overlaps it vertically, so range needs an assembled test |
| Cover fasteners | Use four 90° M2 × 4 countersunk screws. Cover has Ø2.30 holes. Each frame pilot is Ø1.65 × 3.55 for an M2 × 0.4 thread. Nominal head recess is 0.17 and engagement is 2.82 |

## Print and assemble

1. Import the STLs in millimeters. As a starting point, use PETG, a 0.4 nozzle and about 0.16 layer height. Support the flexures, switch seats and upper USB-C cutout locally. Clear the slots and test spring return. Tap and clean the four blind holes before fitting electronics.
2. Fit the touchpad and place thin tape at the two rear locators and front support islands. Leave the perimeter gap free. Route wires from the S3 rear pads through the central opening. Seat the board with the USB-C face in the lower cutout and use an insulating pad at the retaining post.
3. Install the power slider and tactile switches. Keep wires out of the plunger paths and stops. Drop the display into the inner side of the cover with the flex toward the left. Use removable insulating tape and adjust it until the display face sits flush.
4. Fix the battery to the cover with removable tape. Leave enough slack to lift the cover straight up. Seat all four screws, then tighten them lightly in a diagonal pattern.
5. Test the mechanical click. Use thin PET shims under the stop in about 0.05 increments if the click gap needs adjustment. Check that A and B trigger before the stops and return freely when released.

CAD checks confirmed closed solids, watertight STLs and mechanical clearances. Check actual switch travel, solder and wire height, battery dimensions, USB-C plug fit and BLE range on the print.

## Regenerate the CAD

Run from this directory. CadQuery 2.8.0 can export the two case parts and the display DXF directly.

~~~powershell
python -m pip install cadquery==2.8.0
python tm2334_case.py --out export
~~~

To generate a full assembly with third-party component envelopes, provide your own compatible TM2334 and SuperMini STEP references together.

~~~powershell
python tm2334_case.py --touch path/to/tm2334.step --esp path/to/supermini.step --out export
~~~
