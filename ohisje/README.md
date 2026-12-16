**English** | [Slovensko](README.sl.md)

# ADF tester enclosure

The current version is the **head** (`glava/`): you put the welding helmet on a printed head, the PCB lies in the head
at eye level, and the LED plate stands on a stand in front of the helmet. The previous version (tower, `fusion/`) is
described at the end.

## Head

- The **head** is a simple "egg" on a neck. At the height of the headgear band it measures 200 × 160 mm (circumference
  ~57 cm). You put the helmet on with its own headgear, as if you were wearing it, so any helmet fits.
  The head is made of three pieces: the lower part with the neck and foot, the shelf at eye level, and the dome.
  The dome has a ring at band level and a solid crown, so it withstands tightened headgear and prints without supports.
- The **PCB** lies on a **sled** on the shelf. A **lead screw** under the shelf moves it through a cutout in the face up
  to **100 mm** forward, so that the foam on the **nose** around the BPW21 touches the inner lens of the ADF. The lead
  screw knob is at the back of the head, so you can reach it even with the helmet on.
- The **LED plate** stands on a **stand** in front of the helmet:
  - the white LED shines through a tube (Ø16 mm) that touches the outer lens with foam, so the light only gets through
    the viewing window and not onto the ADF sensors. The tube is 45 mm long so that the plate stays in front of the
    shell even on helmets where the lens sits deep in the shell (Optrel Panoramaxx);
  - the IR LEDs (32.5 mm apart) shine straight into the cassette, past the tube.
- Since both sides of the window are sealed, no box is needed. If the firmware reports ambient light, seal the grooves
  for the BPW21 leads (see Assembly, step 6) or cover everything with a black cloth.
- The **Nextion** sits in its own housing on two small feet (65° tilt); extend its cable to the head.

The model is in Fusion, in the document **Nosilec - glava** (folder *ADF tester*). You can always rebuild it with the
scripts in `glava/` from the user parameters (*Modify → Change Parameters*).

### Parts

The STEP files are in `glava/step/`, positioned as they sit in the assembly. In the slicer, orient them as given in the
Print column.

| Part | STEP | Print | Note |
|---|---|---|---|
| Head, lower part | `glava_spodaj.step` | upright, foot on the bed, no supports | 4 bosses with inserts under the rim, filleted into the wall (r 3 mm), lead screw block at the back with a groove for the pin, lead screw bearing in the face, cable exit at the back of the neck, neck filleted into the foot, foot with 4 holes |
| Shelf | `polica.step` | flat | rails for the sled (dovetail, 45° underneath, no supports), long slot for the carriage, slot for the pin at the back, 2 cable holes, 2 blocks for the dome with nut slots from above, 4 lips that locate the dome |
| Dome | `kupola.step` | rim on the bed, **no supports** (see below) | ring at band level, solid crown above a 35° ceiling, cutout in the face for the sled, holes for the screws at the temples |
| Sled | `sani.step` | flat | side edges of the base shaped as a dovetail (1 mm vertical, then 45°), front corners next to the nose cut off (only the nose reaches the lens), 5 standoffs (H1–H5) with nut pockets on the underside, lower half of the nose with grooves for the leads and nut slots from the side, slot with a channel for the head of the carriage screw |
| Nose | `nos.step` | parting face on the bed | upper half of the BPW21 chamber, 2 counterbores for screws |
| Lead screw | `vreteno.step` | upright, knob on the bed, with a brim | TR16×4 trapezoidal thread, **left-hand**, Ø10 journal at the front, groove for the pin (front wall at 45° to avoid an overhang), ribbed Ø30 knob |
| Carriage | `vozicek.step` | front face on the bed (thread vertical) | lead screw nut, riser through the shelf with a screw hole and a nut slot from the side |
| Pin | `zatic.step` | flat | 2 mm plate with straight prongs (fork), holds the lead screw in the block |
| LED plate | `ploscica_led.step` | flipped (back face on the bed), **no supports** (see below) | rounded free corners (R20), pocket for the white LED, tube (45 mm), holes for the IR LEDs (chamfered 3.5 mm at the front for a wider beam), 2 inserts for the cap at the back (diagonally), tab with a horizontal insert for the post and a rib that keeps the plate vertical in the slot of the post |
| LED cap | `pokrovcek_led.step` | flat | 4 mm, carries the white LED, 2 holes diagonally |
| LED stand | `stojalo_led.step` | upright, with a brim | foot with slots (±40 mm forward-back), post with a slot (±25 mm in height; the slot is 10 mm longer at each end so that the rib of the plate can slide in it) |
| Nextion front | `nextion_spredaj.step` | flipped (front face on the bed) | window over the active area, 4 bosses joined to the side walls with **short** inserts (3 mm) |
| Nextion rear | `nextion_zadaj.step` | base on the bed | 4 counterbores for screws, cable cutout on the connector side |
| Nextion foot | `nextion_nogica.step` | on its side, **print 2×** | angled slot for the lower edge of the housing |
| Rail test | `test_vodila.step` | flat, **print first** | 5 short rail channels (clearance 0.10 / 0.15 / 0.20 / 0.25 / 0.30 mm, debossed at the front) and a 30 mm piece of the sled |
| Thread test | `test_navoja.step` | thread vertical, all at once, **print first** | 30 mm piece of the lead screw (left-hand TR16×4) on a hexagonal base and five 12 mm nuts (clearance 0.15 / 0.20 / 0.25 / 0.30 / 0.35 mm, debossed on top) |

Material: PETG. **Print the nose, the LED plate and the cap in black** so that they don't let light through. Black is
a good choice for the head as well.

The **LED plate** prints without supports if you lay it with its back face on the bed (in Bambu Studio, *Lay on face*
on the flat back face, tube pointing up). Turn supports off:
- the ceiling of the white LED pocket is a 45° chamfer (2.5 mm) up to the tube opening; the only bridges left are in the
  corners of the pocket and at the bottom of the insert holes (Ø4);
- the cable channel has a 45° roof, the IR LED counterbores have a 45° step, and the insert hole in the tab is a
  teardrop (tip up).

The **dome** is designed to print without supports inside:
- **Crown:** the head is too flat on top for the ceiling under the crown to print by itself. The cavity therefore ends
  20 mm above the band with a "roof" that rises from the wall at 35° (overhang at most 55°) to a short ridge ~12 mm
  below the top. The crown above the roof is solid in the model, and the slicer fills it with infill. The solid crown
  also stiffens the dome against tightened headgear.
- **Ring:** at band level, from the top of the cutout to 18 mm above the band, the wall is 3 mm thicker. The ring
  spreads the pressure of the headgear and acts as a lintel above the cutout in the face. Its lower edge has a 45°
  chamfer.
- **Face cutout:** its upper corners are chamfered at 45°, which leaves a ~42 mm bridge above it.
  Only this bridge needs support (*Support on build plate only* or a hand-painted support).
- **Slicer:** the model is 602 cm³; with 10–15% infill (gyroid) the dome will weigh ~300–400 g (the slicer shows the
  exact figure). Set the support threshold (*Threshold angle*) to 30° (the Bambu Studio default). If you use a higher
  one, set `crown_slope` to 40° and `crown_z0` to 10 mm. The roof will be steeper and the dome somewhat heavier.

The **rails** hold the sled as a dovetail:
- **Why:** at full travel ~100 mm of the sled is outside the face and only ~65 mm between the rails (the rails reach
  82 mm in front of the head axis). The rails hold the sled down along their whole length, so the nose sags by at most
  ~0.3 mm. The carriage only pushes the sled.
- **Shape:** the edge of the sled base is vertical for 1 mm at the bottom (`rail_land`), then runs inward at 45° up to
  the top of the base. The rail follows it with a gap of `rail_cl`, measured perpendicular to the faces. The sled can
  lift by at most `rail_cl` × 1.41 and shift sideways by `rail_cl` to each side.
- **Test piece:** before printing the shelf and the sled, print `test_vodila.step` (~30 min, in the same material).
  Push the sled piece into all five channels. Pick the narrowest one in which it slides without catching, and set
  `rail_cl` (default 0.25 mm). Then rebuild the shelf and the sled. On the X1-C, the 0.15 mm channel was good on
  20 November 2026, so `rail_cl` is now 0.15 mm.

The **lead screw** moves the sled from the back:
- **Drive:** the lead screw runs under the shelf along the head axis, in the block at the back and in the bearing in the
  face. The carriage on the lead screw reaches with its riser through the slot in the shelf and is screwed to the sled.
- **Speed:** one turn moves the sled by 4 mm; the full travel (100 mm) is 25 turns. The thread is self-locking, so the
  sled stays where you leave it.
- **Direction:** the thread is left-hand, so the sled moves forward when you turn the knob clockwise (viewed from the
  back).
- **Pin:** holds the lead screw in both directions. The front wall of the groove is at 45° so that the lead screw prints
  without an overhang. That is why the pin has straight prongs (a fork): the groove touches them only at the sides, at
  the height of the axis, and cannot push the pin up. The clearance is 0.2 mm in each direction.
- **Clearance:** the carriage nut has 0.25 mm of thread clearance (`thread_cl`), so the lead screw has ~0.7 mm of
  backlash (~60° of the knob when reversing). Backlash doesn't matter here, because you turn until the nose rests on
  the glass, so loose is better than tight.
- **Test piece:** printed upright, the thread flanks are only 15° from horizontal and sag a little. How much clearance
  this eats up depends on the printer and the material, so before the lead screw and the carriage, print
  `test_navoja.step` (in the same material, all 6 pieces at once). Screw the nuts onto the lead screw piece. Pick the
  tightest one that runs smoothly by hand over the whole thread, add 0.10 mm (the carriage is 18 mm long, the test nut
  12 mm, and the real lead screw is long) and set `thread_cl`. Then rebuild the carriage. The backlash is ~0.5 mm at
  0.15 mm and ~0.9 mm at 0.35 mm. On the X1-C on 20 November 2026, the 0.15 mm test nut was good, but a carriage with
  0.15 mm bound on the real lead screw, so `thread_cl` is now 0.25 mm.
- **Printing the lead screw:** it is ~205 mm tall, so use a brim and 3–4 walls. That way the thread will be solid too.

### Assembly materials

- **M3 heat-set inserts** (CNC Kitchen), holes Ø4.0 mm (`ins_d`):
  - 7 standard (5.7 mm): 4 lower head part, 2 + 1 LED plate;
  - 4 short (3 mm): Nextion front (a standard one would reach almost to the front face).
- **M3 nuts**, 10 pcs: 2 shelf, 5 + 2 sled, 1 carriage.
  - All nut slots and pockets are 5.8 mm wide and 2.6 mm thick (`nut_s`, `nut_h`).
  - A hex nut (ISO 4032: 5.5 mm across flats, 2.4 mm thick) or a square nut (DIN 562: 5.5 mm, 1.8 mm) fits, mixed is fine too.
  - Insert a hex nut with a flat against the bottom of the slot. Neither kind can turn in the slot.
- **M3 × 10 screws**, 16 pcs: 4 shelf, 2 dome, 5 PCB, 2 nose, 1 carriage, 2 LED cap.
- **M3 × 20**, 5 pcs: 1 LED plate to the post (with a washer), 4 Nextion.
- Screws for the base plate: 4 for the head foot and 2 with washers for the stand. The length depends on the base plate.
- **EVA foam** 3–5 mm:
  - ring for the nose: 28 × 22 mm, hole Ø8;
  - ring for the tube: Ø16, hole Ø10.5.
- Double-sided (thermal) tape for the white LED.

### Assembly

1. **Inserts** (soldering iron, ~240 °C for PETG):
   - 4 from above into the bosses of the lower part;
   - 2 into the back of the LED plate and 1 from the side into the tab;
   - 4 short ones into the bosses of the Nextion front.
2. **Nuts:**
   - 2 from above into the slots of the shelf blocks;
   - 2 from the side into the slots of the sled nose;
   - 1 from the side into the slot of the carriage riser (push it all the way in);
   - If a nut falls out of its slot, secure it with a drop of glue or a bit of tape.
3. **Shelf, sled and carriage** (on the bench):
   - put the shelf on two small boxes so that the carriage can hang beneath it;
   - put 5 nuts into the pockets on the underside of the sled. Slide the sled into the rails from the front of the shelf
     (it won't go in from above, because the rails hold it) all the way back. The nuts stay in their pockets because the
     shelf closes them from below;
   - push the carriage riser from below into the long slot of the shelf;
   - drop an M3 × 10 screw from above into the channel in the middle of the sled, 2 mm in front of the rear end of the
     channel. Screw it through the shelf into the riser nut (hold the carriage from below while doing so).
4. **Shelf** onto the lower part: 4 × M3 × 10. The carriage now hangs inside the head.
5. **Lead screw:**
   - push it from the back through the block in the head up to the carriage;
   - screw it through the carriage (~30 turns) until the journal slides into the bearing in the face. Hold the sled by
     hand while doing so;
   - drop the pin through the slot at the back of the shelf into the block so that it straddles the lead screw groove.
     If it doesn't slide all the way down, move the lead screw back and forth a little.
6. **PCB** onto the sled:
   - lay the BPW21 leads into the grooves on the sled nose and screw the PCB down with 5 × M3 × 10 (H1–H5);
   - screw on the **nose** (2 × M3 × 10), which clamps the leads;
   - seal the lead grooves from the back with black putty or tape;
   - stick the foam ring onto the front face of the nose.
7. **Cables:**
   - power and Nextion go through the side holes in the shelf, down the neck and out at the back;
   - the LED (J5, J6) and NTC (J4) cables go forward with the sled through the face. Leave enough cable for 100 mm of
     travel.
8. **Dome:** seat it on the shelf over the 4 lips and screw in 2 × M3 × 10 at the temples.
9. **Base plate:** the drilling is in the table below. Screw down the head foot with 4 screws, and the stand with
   2 screws and washers through the slots.
10. **LED plate:**
   - stick the white LED onto the cap with double-sided tape (back of the LED on the cap, cable down);
   - screw on the cap with 2 × M3 × 10 so that the LED sits in the pocket;
   - push the IR LEDs in from the back (flange into the counterbore);
   - put the tab against the post so that the rib sits in the slot, and screw it on with M3 × 20 and a washer through
     the slot.
11. **Nextion:**
   - lay the PCB into the front part;
   - lay the cable into the cutout;
   - screw on the rear part with 4 × M3 × 20.

### Use

1. Turn the knob at the back counterclockwise (viewed from the back) to retract the sled.
2. With the visor raised, put the helmet on the head, adjust the band and lower the visor.
3. Turn the knob clockwise until the nose foam lightly touches the inner lens.
   One turn is 4 mm; the sled stays in place without a lock.
4. Slide the stand toward the helmet until the foam on the tube touches the outer lens.
   You set the height of the plate with the screw on the post. The rib on the tab keeps the plate vertical
   (perpendicular to the BPW21 axis), so there is no tilt to adjust.
5. The sled and stand setting applies to this helmet. Repeat it for another helmet.

### Base plate and drilling

The base plate should be at least **450 × 200 mm**; material and thickness are up to you.
- The head axis is in the middle of the width, 90 mm from the rear edge.
- Dimensions in the table are from the head axis. For X, + is right, viewed from the front; for Y, − is forward,
  toward the stand.

| Hole | X | Y |
|---|---|---|
| Head foot (4×) | ±55 | ±65 |
| Stand (2×) | −63 and −33 | −239 |

The stand is to the left of the axis, viewed from the front, because the post is at the left edge of the LED plate. It
moves ±40 mm in the slots.

### Parameters (selection)

| Parameter | Default | Meaning |
|---|---|---|
| `head_l`, `head_w` | 200 / 160 mm | head at band height (circumference ~57 cm) |
| `eye_z` | 190 mm | eye height (BPW21 axis) above the base plate |
| `band_dz`, `crown_h` | 35 / 85 mm | band above the eyes, crown above the band |
| `travel` | 100 mm | sled travel out of the face |
| `screw_dz`, `knob_d`, `thread_cl` | 16 / 30 / 0.25 mm | lead screw: axis below the shelf, knob diameter, thread clearance in the carriage (try it with `test_navoja`) |
| `dome_lip` | 3 mm | height of the lips on the shelf that locate the dome |
| `sled_pos` | 0 mm | displayed sled position (for viewing only) |
| `bpw_gap`, `bpw_len`, `bpw_z` | 5 / 3.7 / 0.25 mm | BPW21: from the PCB edge to the flange, from the back of the flange to the window face, axis above the PCB |
| `nose_w`, `nose_ch`, `nose_ap` | 28 / 12 / 7 mm | nose width, BPW21 chamber and aperture in front of the window |
| `notch_up`, `notch_ch` | 28 / 10 mm | face cutout above the eyes (for the cables on the connectors) and its chamfered upper corners |
| `ring_t`, `ring_up` | 3 / 18 mm | ring in the dome: wall thickening and how far it extends above the band |
| `crown_z0`, `crown_slope` | 20 mm / 35° | roof under the solid crown: start above the band and slope from horizontal |
| `tube_l`, `tube_od`, `tube_id` | 45 / 16 / 10.5 mm | white LED tube (25 mm was 15 mm too short for the Panoramaxx) |
| `ir_dx` | 32.5 mm | IR LED spacing |
| `led_y`, `led_dz` | 235 / 0 mm | displayed LED plate position in front of the head axis and above the eyes |
| `post_adj`, `sfoot_slot` | 25 / 80 mm | stand height adjustment (±) and length of the slots in the foot |
| `nx_tilt` | 65° | Nextion tilt on its feet |
| `rail_cl`, `rail_land` | 0.15 / 1 mm | rails: dovetail gap (perpendicular to the faces) and vertical part at the bottom |
| `slide` | 0.4 mm | clearance of sliding parts (carriage in the slot, pin) |
| `ins_d`, `ins_l`, `ins_ls` | 4.0 / 6 / 3 mm | M3 inserts: hole, standard (hole `ins_l` + 1 mm), short |
| `nut_s`, `nut_h` | 5.8 / 2.6 mm | M3 nut slots and pockets: width and thickness |

**BPW21:** the package dimensions are from the datasheet (the manufacturer's `BPW_21_EN.pdf`, page 8; not in the
repository):
- from the back of the flange to the front face of the can 3.0–3.4 mm, and the window glass protrudes up to another
  0.3 mm, so `bpw_len` = 3.7 mm;
- flange Ø9.0–9.5 mm, the tab extends 0.65–0.85 mm beyond it (to a radius of 5.6 mm), so the chamber is Ø12 mm;
- window Ø5.8–6.0 mm.

`bpw_gap` is estimated from a photo, because it depends on where the leads are bent. Measure how far the back of the
flange is in front of the PCB edge (default 5 mm). The chamber has 1 mm of reserve at the back and 0.8–1.5 mm at the
front. If your measurement differs by more than that, correct the parameter and rebuild the sled and the nose.

The Nextion dimensions are from `NX4832K035_dimension.pdf`:
- PCB 100.5 × 54.94 mm, holes Ø3.2 on a 94.1 × 48.54 mm grid;
- the 73.44 × 48.96 mm active area is offset by 2.42 mm toward the connector side.

### Scripts

- `glava/lib.py` contains the shared functions, the parameters, the head shape (elliptical sections, loft) and the
  positions of the PCB and the LED plate.
- Each part has its own script (`glava_spodaj.py`, `polica.py`, `kupola.py`, `sani.py`, `nos.py`, `vreteno.py` (lead
  screw and pin), `vozicek.py`, `ploscica.py`, `pokrovcek.py`, `stojalo.py`, `nextion_spredaj.py`, `nextion_zadaj.py`,
  `nextion_stojalo.py`, `test_vodila.py`, `test_navoja.py`).
- `run_part.py` builds the part you set in `PART`; the old part is deleted in the process. `PART` values:
  - `vse`: all parts;
  - `tiskanina`: PCB model for interference checking; needs `hardware/ADF_tester.step`, which is not in git;
  - `izvoz_step`: STEP export.
- You run a script in Fusion (*Utilities → Scripts and Add-Ins → Create*, Python), or ask Claude to run it.
- After changing a parameter, run the part's script again. Some dimensions (rails, blocks, bosses) are computed
  from the head shape at build time.
- In the STEP from KiCad the BPW21 model is still bent upright, so the interference check reports a collision at the
  nose. This is expected.

## Previous version: tower (`fusion/`)

A tower with the PCB upright (BPW21 at the top, window facing up) on a base. You lay the helmet or the cassette on top
of the tower, with EVA foam around the sensor. The Nextion display is in its own housing on a cable. The model is in
Fusion (document **ADF Tester**) and is built by the scripts in `fusion/`.

| Part | Print (orientation) | Note |
|---|---|---|
| Front shell | on the front face, open side up | top wall with an opening for the BPW21, front standoffs with inserts, hole for trimmer RV1 |
| Rear shell | on the rear face | rear standoffs, counterbores for screw heads at the back |
| Base | upside down (top plate on the bed) | cable opening, threads for M20 × 1.5 cable glands at the back, slots for the ambient light sensor on the right |
| Base bottom | flat | pockets for square nuts underneath |

Assembly:
1. Insert 9 M3 inserts.
2. Screw the PCB onto the rear standoffs (H5: M3 × 10 from the front).
3. Fit the front shell. Screw in 4 × M3 × 12 from the back (H1–H4).
4. Screw the M20 × 1.5 cable glands into the threads of the base (`gland_clear` for the fit).
   Screw the tower onto the base with 4 × M3 × 10.
5. Screw on the bottom with 4 × M3 × 35 into the square nuts.

`fusion/lib.py` contains the shared functions, and `front.py`, `rear.py`, `base.py` and `plate.py` the individual parts;
`run_part.py` builds the part set in `PART`.
