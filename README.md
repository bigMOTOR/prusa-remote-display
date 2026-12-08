<!-- SPDX-FileCopyrightText: 2026 Mykola Fiantsev -->
<!-- SPDX-License-Identifier: CC-BY-4.0 -->

# Prusa Remote Display

Your print, at a glance.

![Prusa Remote Display showing print progress and time remaining.](assets/images/display-hero.png)

A small screen for your desk that shows what your printer is doing, how far
the print has progressed and how much time is left. No need to reach for your
phone or walk over to the printer.

It reads status directly from your printer over home Wi-Fi using PrusaLink.
There is no cloud account, subscription or separate server. It monitors one
printer and never sends printer-control commands.

## Build your display

1. **Get the parts.** Use the [Waveshare ESP32-S3-LCD-2.8](https://www.waveshare.com/product/mcu-tools/development-boards/esp32-s3-touch-lcd-2.8.htm),
   choosing **Without Touch Function**. You can buy from any seller; the exact
   **non-touch** board matters. Add a USB data cable, USB power supply and the
   fasteners in the [parts and cost guide](docs/parts-and-cost.md).
2. **Print and assemble the case.** Follow the [printing](enclosure/printing.md)
   and [assembly](enclosure/assembly.md) guides. The case needs no soldering,
   threaded inserts or glue.
   [Case files on Printables](https://www.printables.com/model/1901185).
3. **Install and connect.** Use the [browser installer](https://bigmotor.github.io/prusa-remote-display/)
   on a computer with a USB data cable. Then enter your Wi-Fi and PrusaLink details
   on the display's local setup page. You do not need to compile firmware.

Use Chrome or Edge (Safari and Firefox are not supported).

**[Build and set up your display →](docs/get-started.md)**

The Waveshare board is the main purchase. Allow about US$20–26 before shipping and tax, and check the price of the non-touch version.
If you already have the supplies and tools in the parts list, the board may be all you need to buy.
See the [parts and cost breakdown](docs/parts-and-cost.md) for anything you’re missing.

## What you will see

Print progress takes centre stage, with time remaining and nozzle and bed
temperatures alongside it. The display follows preparation, printing,
pauses and completion. It also tells you when the printer needs attention or
the connection is lost.

**When a print finishes.** A short demo filmed on the actual display using simulated print data.

https://github.com/user-attachments/assets/45594b0d-ce0f-43f1-a8fb-0f223ff1e718

| Paused | Completed | Printer error |
| :---: | :---: | :---: |
| [![Paused print on the software renderer.](assets/images/ui-paused.png)](assets/images/ui-paused.png) | [![Completed print on the software renderer.](assets/images/ui-completed.png)](assets/images/ui-completed.png) | [![Printer error on the software renderer.](assets/images/ui-error.png)](assets/images/ui-error.png) |

These screen examples are software renders. Open any image to view it at full
size. The video shows how the display looks on camera.
[Image sources and attribution](assets/images/README.md).

The completed screen stays bright briefly, then dimly visible
for twenty minutes unless a new printer state replaces it. Hold the display's
button for two seconds and release to open settings.

## What you need

- The **Waveshare ESP32-S3-LCD-2.8, non-touch** board, the tested configuration.
  The touch version has not been tested with this firmware or enclosure, so
  compatibility has not been established. Only the non-touch board is currently
  supported.
- A printer with local PrusaLink access. Tested on the **Prusa CORE One+ (Gen 2)**.
  The **MK4S** and **MINI** should also work because they provide the local
  PrusaLink API this display uses, though they haven’t been tested with this
  display yet. If the display doesn’t work on your printer,
  [open an issue](https://github.com/bigMOTOR/prusa-remote-display/issues/new/choose).
- **2.4 GHz Wi-Fi** that lets the display reach the printer on your local network.
- A computer running **Chrome or Edge** for the initial USB installation.
- A **USB data cable** for installation and a **regulated 5 V USB power supply**
  for everyday use.

Normal monitoring stays on your local network. When online, the display also
checks GitHub roughly once a day for firmware updates; it installs nothing
unless you choose to update.

## Help and updates

Start with [installation, updates and recovery](docs/installation-and-recovery.md)
if you need to change settings or something goes wrong. For feedback and fixes,
see [Contributing](CONTRIBUTING.md). You can follow releases through GitHub's
**Watch → Custom → Releases**.

## For developers

The [development setup](docs/development/macos-setup.md) covers the pinned tools
and build commands. See the [architecture map](docs/development/architecture.md),
[UI rendering guide](docs/development/ui-rendering.md) and
[release validation notes](docs/release-validation.md) for deeper work.
See [editable enclosure sources](enclosure/source/README.md) for case changes.

## Project and licences

This is an independent community project by Mykola Fiantsev, not affiliated
with or endorsed by Prusa Research.

- Software: [GPL-3.0-only](LICENSE).
- Hardware designs: [CERN-OHL-S-2.0](LICENSE-hardware).
- Documentation and original photos: [CC-BY-4.0](LICENSE-documentation).
- Project name, logo and designated brand assets: all rights reserved.

See [Licensing](LICENSING.md) for scope and contribution terms, and
[third-party notices](THIRD_PARTY_NOTICES.md) for included dependencies.
