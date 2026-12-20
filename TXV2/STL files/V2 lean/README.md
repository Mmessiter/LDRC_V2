# The new case (the lean case, revision 3)

A new case for the Version 2 transmitter, published in December 2026. It holds the same parts as the Version 2 case: the 5-inch 16 MB screen, the two sticks, the switches, the main board, the battery, and an ELRS module if you want one. It is a little smaller and lighter. Its sides curve outwards and the back has deep finger grooves, so it sits well in the hand. Malcolm flies two transmitters in it, Blue and Red, and it is his favourite.

**For a new transmitter, print this case.** The Version 2 case in [`../V2`](../V2) is unchanged and stays. Choose one case: the parts of the two cases do not mix.

<img src="lean-case-front.jpg" width="600" alt="A transmitter in the new case, printed in red: the screen on the left, the two sticks, the switches along the top, the aerial on the right.">

<img src="lean-case-back.jpg" width="450" alt="The back of the red transmitter: the handle, the ELRS module in its bay under two bars, the gate with its two screws across the module's top, the charger's USB-C socket below, and a finger groove on each side.">

## Two backs: choose one

- **The ELRS back**: for a transmitter with an ELRS module inside. The module is **screwed in**: a small gate across its top, held by two screws, so it cannot work loose.
- **The charger-only back**: no module. It takes the Version 2 charger bay [`../V2/CHARGERBAY.stl`](../V2/CHARGERBAY.stl) unchanged.

Everything else is the same for both.

## The files

Each part is here twice: an STL lying as it prints (`print_stl/`), and the same part as STEP (`print_step/`), for looking and editing. **Print from the STL.**

| File | What it is | How it prints |
|---|---|---|
| `REV3_front_FACE_DOWN` | **The front.** Holds the screen, sticks, trims, switches, button, light and speaker. Four screw holes (4.2 mm) for M3 heat-set inserts. | Face down, no supports. |
| `REV3_carrier_FLAT` | **The carrier**: one flat plate inside. It holds the main board, the battery and a rest for the radio module. | Flat, no supports. |
| `REV3_back_ELRS_OUTSIDE_DOWN` | **The ELRS back.** Two small towers inside, above the bay's opening, take the gate's two inserts. | Outside down, no supports. |
| `ELRS_CHARGER_BAY_GATE` | **The module and charger bay** for the ELRS back. The module slides in from the top, under two bars. The charger board sits at the bottom. | As it lies (flange down). **Slicer supports on**, for the charger's two risers. |
| `ELRS_GATE` | **The gate.** It goes over the aerial, across the module's top. Its two prongs sit just above the module's shoulders. | As it lies (prongs up), no supports. |
| `REV3_back_CHARGER_ONLY_OUTSIDE_DOWN` | **The charger-only back.** | Outside down, no supports. |
| `REV3_handle_legs_plus10_ON_SIDE` | **The handle with longer legs**: more room for your fingers over the module's aerial. For the ELRS back. | On its side, no supports. |
| `REV3_handle_ON_SIDE` | **The handle**: enough when no aerial is under it. For the charger-only back. | On its side, no supports. |

Both handles fit both backs.

Also print, from the other folders:

- the **LED mount** [`../../LEDMOUNT.stl`](../../LEDMOUNT.stl);
- for the ELRS back, from [`../V2/ELRS`](../V2/ELRS): the **pin strip jig**, the **dummy module** (the gate holds it too) and, if you like, the **storage box** and its lid. Do **not** print that folder's back or its click bay for this case;
- for the charger-only back: the **charger bay** [`../V2/CHARGERBAY.stl`](../V2/CHARGERBAY.stl).

## Print settings

- **PETG** for every part. The handle too: in soft TPU its nut pulls through.
- Malcolm uses 0.16 mm layers and the slicer's default infill, on a Bambu X1C.

## The gate: how the module is held

<img src="lean-case-gate.png" width="600" alt="Drawn from the design files: the gate lifted off above the module's top, its two countersunk screws above it, the two brass inserts in the back.">

<img src="lean-case-gate-cut.png" width="600" alt="A cut through one of the gate's screws: the countersunk screw passes through the gate into a brass insert in the back's tower.">

1. Set two M3 inserts into the back **from outside**, flush with its surface (soldering iron at 250 °C).
2. Glue the bay into the back from the inside with five-minute epoxy. Fit the pin strip (with the jig) and the charger.
3. Slide the module in. Put the gate over the aerial, its two prongs towards the module. Two countersunk screws.

**To change a module:** two screws out, lift the gate off, slide the module out.

Before the screws go in for the first time, hold the gate in place with the module in, and check that its slot clears the aerial's nut. The parts are made for the **RadioMaster Ranger Nano**.

## Parts and screws

| What | How many | For |
|---|---|---|
| M3 heat-set inserts, **5 mm long, about 4.6 mm across** | 4 (6 with the ELRS back) | The front's four screw holes, and the gate's two |
| M3 x 6 **countersunk** screws | 4 | The back onto the front |
| M3 x 12 **countersunk** screws (x 10 will also do) | 2 | The gate (ELRS back only) |
| M3 x 10 flanged button-head screws | 2 | The handle |
| M3 nylon lock nuts | 2 | The handle |
| Tiny self-tapping screws, **2 x 6 mm**, flange head (5 mm across) | plenty | The screen (four), and the carrier onto the front's four posts |
| M3 x 10 screws | 4 | The main board onto the carrier |
| A cable tie | 1 | The radio module onto its rest |
| 3M double-sided foam tape | a strip | The battery |
| Five-minute epoxy | | The bay, into the back from the inside |

A 2S pack up to about **22 mm** thick fits. Malcolm's RadioMaster 2S 5000 mAh does.

## What is proven

The front, the carrier, the ELRS back, the bay, the gate and the longer handle are printed and flying, on Red. The charger-only back is checked by computer: its first print will be reported here.

How to build it: [the build guide](https://messiter.com/ldrc/build.html#tx-case-lean)

## Licence

The case files are under **CC BY-SA 4.0**. See [LICENSING.md](../../../LICENSING.md).

Check the repository before printing: a newer version may follow.
