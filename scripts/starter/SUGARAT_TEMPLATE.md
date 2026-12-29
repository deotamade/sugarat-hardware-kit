# Sugarat firmware foundation

Use the [Sugarat hardware kit](https://github.com/deotamade/sugarat-hardware-kit) for the ESP32-S3 round badge. Build with ESP-IDF 5.5.4 and the included LVGL 8.3.11. See NOTICE and LICENSE for third-party credits and redistribution terms.

Edit main/apps/ui_helloapp.c first. Use sugarat_pixel.h for procedural art on the 120 × 120 grid. Choose the scene and palette for the requested function. Use sugarat_platform.h, retain the app shell and pause, resume and exit callbacks, and keep essential content inside the central 240 × 240 pixels. Keep GPIO7 power hold and side-key behavior. Add network support and Chinese font subsets only when required.

Build one application image with 32-bit flash mapping. Keep the build directory for link-map verification. A simulated tap checks input only when the application reacts. Check the visible frame separately.

For a device test read references/deployment.md at the selected kit revision. Confirm the actual device layout and permissions before access. On V3 preview an Apps installation, then install only the accepted plan. Preserve both launcher slots, boot selection and application data. Never use standalone flash arguments for launcher app tests. Verify opening, exiting, reopening and saved data separately on hardware.
