# Sugarat Hardware Kit

[简体中文](README.zh.md) · [Agent instructions](AGENTS.md) · [Pixel API](references/quick-start.md) · [Components](references/components.md)

Build tools and games for the **Sugarat ESP32-S3 round badge**. The 360 × 360 display uses a 120 × 120 grid with crisp 3× pixels. Choose a palette, subject and interaction for each app.

<p align="center">
  <img src="media/clock.png" width="240" alt="A focus timer with a coffee cup and a segmented progress bar">
  &nbsp;&nbsp;
  <img src="media/game.png" width="240" alt="An arcade rocket above a mountain range with a score counter">
</p>

These are design studies. Firmware draws sprites, digits, meters and panels in code. It never loads these preview images.

## Start with an idea

In Sugarat, create a play and describe what should happen when you tap the screen. For another coding agent, paste the [handoff](COPY_TO_AGENT.txt) with your request. The agent checks for a community match unless you ask for an original. A remix downloads only the chosen source attachment.

## Build an original

Use ESP-IDF 5.5.4 with the bundled LVGL 8.3.11. Start from a [sparse checkout](references/resources.md).

```sh
python3 scripts/kit.py init --fetch --directory ../badge --name badge
cd ../badge
idf.py build
```

Edit `main/apps/ui_helloapp.c`. The [pixel header](scripts/starter/sugarat_pixel.h) ships with every new project. Add networking, motion or audio only when needed.

## Test and share

Check the first frame and interaction in the Sugarat simulator. Other coding agents can run `python3 scripts/simulate.py start ../badge` to tap, swipe and take screenshots in a [browser simulator](references/simulator.md). To test on a V3 badge, [preview an Apps installation](references/deployment.md) and approve the device plan. You can also [flash it standalone](references/deployment.md#单独烧录), which replaces the launcher. [Community publishing](references/publish-play.md) is separate and requires confirmation.

[Hardware](references/hardware.md) · [Power](references/power.md) · [Verification](VALIDATION.md) · [Licenses](NOTICE.md)
