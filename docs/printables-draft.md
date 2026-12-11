<!-- SPDX-FileCopyrightText: 2026 Mykola Fiantsev -->
<!-- SPDX-License-Identifier: CC-BY-4.0 -->

# Prusa Remote Display - desktop status screen for Prusa CORE One

Your print, at a glance.

**Firmware 1.2.0.** If setup can't reach the printer, the display now tells you what went wrong and what to try next. There are also sleep and brightness options and a demo that runs without a printer.

**Have an MK4S, CORE One L or XL?** I only have a CORE One and need help checking the others. For the first two testers of each model, I'll pay back the Waveshare ESP32-S3-LCD-2.8 board, up to $26, whether the display works or not.

1. Install 1.2.0 with the [browser installer](https://bigmotor.github.io/prusa-remote-display/) over USB in Chrome or Edge. This wipes saved settings. Then connect the display to your printer over PrusaLink.
2. Check that the display shows Ready, Printing and Completed. During a print, turn your router off for 2 minutes, then back on, and see whether the display recovers by itself.
3. Post your printer model, its firmware version and what you saw in a [GitHub issue](https://github.com/bigMOTOR/prusa-remote-display/issues/new?template=printer-test-result.yml), or leave a comment below. A photo of the display next to the printer screen helps. Leave out Wi-Fi names, IP addresses, passwords and your PrusaLink API key. Mention the refund and I'll tell you how to send the receipt.

A small screen for your desk that shows what your printer is doing, how far the print has progressed and how much time is left. No need to reach for your phone or walk over to the printer.

It reads status directly from your printer over home Wi-Fi using PrusaLink. There is no cloud account, subscription or separate server. It monitors one printer and never sends printer-control commands. When online, it also checks GitHub roughly once a day for firmware updates; it installs nothing unless you choose to update. Normal monitoring stays on your local network.

A 9-second print completion demo, filmed on the actual display using simulated print data.

[Prusa Remote Display for CORE One - print completion demo](https://www.youtube.com/watch?v=Ng4BHXUbUgQ)

[**Build and set up your display →**](https://github.com/bigMOTOR/prusa-remote-display/blob/main/docs/get-started.md)

## Get the parts

[Waveshare ESP32-S3-LCD-2.8 (SKU 30223, non-touch)](https://www.waveshare.com/esp32-s3-touch-lcd-2.8.htm?sku=30223), $19.99 direct from Waveshare.

Don't worry if the PCB itself says ESP32-S3-Touch-LCD-2.8, ours does too.

### Shopping links

- [USB-A to USB-C data cable](https://www.mouser.com/en/ProductDetail/Adafruit/4474?qs=CUBnOrq4ZJz9F%2FNF%252BRRALQ%3D%3D) from Mouser.
- The four [M2.5×6 button-head screws](https://www.fusionfixings.co.uk/products/m2-5-x-6mm-socket-button-head-screw-a4-stainless-iso-7380) must be metric because they thread into the board, and the cover takes two [M3×8 screws](https://www.fusionfixings.co.uk/products/m3-x-8mm-socket-button-head-screw-a4-stainless-iso-7380) with [thin square nuts](https://www.fusionfixings.co.uk/products/m3-square-nut-a2-stainless-steel-din-562) or matching inch-thread pairs that fit (UK shop examples).

You’ll also need PLA, a regulated 5 V USB power supply, a computer and 2.4 GHz Wi-Fi that lets the display reach the printer. See the [parts and cost breakdown](https://github.com/bigMOTOR/prusa-remote-display/blob/main/docs/parts-and-cost.md) for tools and budget.

No soldering, threaded inserts or glue are required.

The display needs a printer with local PrusaLink access. It was tested on the **Prusa CORE One**. The **MK4S** and **MINI** should also work because they provide the local PrusaLink API the display uses, though they haven’t been tested with this display yet. If the display doesn’t work on your printer, [open an issue](https://github.com/bigMOTOR/prusa-remote-display/issues/new/choose).

## Choose the print files

- **PrusaSlicer:** use **display-enclosure.3mf**. It contains the four groups in their print orientations, with no printer, print, filament or support settings.
- **Other slicers:** use **shell.stl**, **rear-cover.stl**, **carrier.stl** and **cassette.stl**.
- Print one of each group and keep the supplied orientation.
- The cassette contains five bodies that print together. Keep all five together, including the button and three temporary pads. The pads are model geometry, not slicer-generated supports.
- There are no printed nut keepers; the two square M3 nuts remain in the build.
- STEP files use shared assembly coordinates and are not print-orientation guides.

Editable design sources and the illustrated build guide accompany the files. The editable CAD archive is a subset of the project, rather than a complete offline guide. For the full documentation, use the online build guide. Links in the bundled documents need a full copy of the GitHub project to open correctly.

My starting settings for **Prusa CORE One HF / 0.4 mm nozzle** are **Devil Design PLA, 0.12 mm layers, 40 mm/s perimeters and 30 mm/s external perimeters**.

Start from the official profile for your printer, nozzle and material. On CORE One HF / 0.4 mm, choose **0.15mm STRUCTURAL** and apply the layer height and speeds above. On standard CORE One / 0.4 mm, use that machine's official profiles.

No profiles or macros are bundled; your slicer's current selections or defaults may apply on import. Check them before slicing. These settings are a starting point, not a guarantee for your machine or material. Do not add a brim or supports inside the moving button's clearances. Inspect the cassette layers and transitions in your own slicing.

I printed the rear cover with light supports under the screw cutout: from the build plate only, a large separation distance and low density. These supports are optional. The 3MF does not save support or brim settings; add the rear-cover supports in your slicer if you want them. See the complete [printing guide](https://github.com/bigMOTOR/prusa-remote-display/blob/main/enclosure/printing.md). No G-code is supplied: slice for your printer and material.

## Put it together

Work with USB and other power disconnected. The [illustrated cleanup and assembly guide](https://github.com/bigMOTOR/prusa-remote-display/blob/main/enclosure/assembly.md) shows the parts and the three removable pads.

1. Remove only the **three temporary cassette pads**. Keep the captive button, guide, legs and hooks. Do not pull the button out or force a pad that has fused to the part.
2. Fit the cassette **from inside the empty shell, before the board**. Both hooks must engage; do not push the cassette through the exterior button hole.
3. Place the two square M3 nuts in their channels. Hold and align them until the cover screws engage; there are no printed keepers.
4. Outside the shell, fasten the board to the carrier with four M2.5×6 screws. Insert the module from the rear, screen forward and USB toward its cutout. Hold the frame and edges; do not press the LCD.
5. Engage the rear cover's upper tongues first, then seat its lower edge. Start both M3×8 screws and tighten gently in alternation. Do not use them to force a gap closed or sink their heads into the cover.
6. Without power, check that the board is flat, the cover sits evenly and the button moves freely to the first BOOT click and releases. Do not press past a hard stop.

The cover photo shows the current printed and assembled enclosure. Only the two printed nut keepers were removed from the plate; the rest of the geometry is unchanged.

Screen examples, rendered in software, show paused, completed and error states. The assembly pictures are CAD illustrations of the printed parts.

## Install and connect

On a computer with a USB data cable, open the [browser installer](https://bigmotor.github.io/prusa-remote-display/). Check the [official release notes](https://github.com/bigMOTOR/prusa-remote-display/releases) for the exact non-touch board and firmware version. You do not need to compile code.

Use Chrome or Edge (Safari and Firefox are not supported).

The installer asks you to confirm the board, USB connection and erase step before writing. Initial installation erases the display's existing settings; it writes to the display, not the printer. Keep USB connected until it finishes.

Before joining the display's setup network, stay on your home Wi-Fi and collect your home Wi-Fi details, the printer's IPv4 address, PrusaLink port and PrusaLink password. On CORE One, the PrusaLink **Password** goes in the setup page's **API key** field; it is not your Prusa account password.

Then follow the display's setup screen:

1. Join **PRD-Setup-…** using the password shown on the display.
2. Open the local setup address shown on the display, normally [**http://192.168.4.1**](http://192.168.4.1).
3. Enter your home Wi-Fi details and choose **Check this Wi-Fi**.
4. Enter the printer's IPv4 address, PrusaLink port and API key, then save.
5. Return to your home Wi-Fi and compare the status shown on the display with the printer.

For the complete steps, updates, changing settings and recovery, use [Build and set up your display](https://github.com/bigMOTOR/prusa-remote-display/blob/main/docs/get-started.md) and [Installation, updates and recovery](https://github.com/bigMOTOR/prusa-remote-display/blob/main/docs/installation-and-recovery.md). Hold the display's button for about two seconds and release to reopen settings. If the printed button feels stiff, do not force it. Disconnect power and check the assembly.

## Licences and attribution

Original enclosure design, editable CAD and printable geometry: [**CERN-OHL-S-2.0**](https://github.com/bigMOTOR/prusa-remote-display/blob/main/LICENSE-hardware), Copyright 2026 Mykola Fiantsev. Commercial use is permitted under its terms. When distributing products made from the design, provide Complete Source or tell recipients its Source Location. Modified covered designs remain under that licence, subject to its Available Component exception.

Original firmware/software is **GPL-3.0-only**. Documentation, listing text, original photos and CAD illustrations are **CC-BY-4.0**, with attribution to Mykola Fiantsev. Project name, logo and designated brand assets remain reserved. Third-party material retains its own terms. No PrusaSlicer presets are bundled. Keep the supplied full licence texts, attribution and [third-party notices](https://github.com/bigMOTOR/prusa-remote-display/blob/main/THIRD_PARTY_NOTICES.md) with the files. See the [licensing breakdown](https://github.com/bigMOTOR/prusa-remote-display/blob/main/LICENSING.md).

## Help and follow along

[Project on GitHub](https://github.com/bigMOTOR/prusa-remote-display).

Feedback and fixes are welcome — no coding needed. See [Contributing](https://github.com/bigMOTOR/prusa-remote-display/blob/main/CONTRIBUTING.md), and leave passwords and printer keys out of screenshots. On GitHub, choose **Watch → Custom → Releases** to follow firmware releases.

This is an independent community project by Mykola Fiantsev, not affiliated with or endorsed by Prusa Research.
