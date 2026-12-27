# Simulator runtime

`esp32sim.wasm`, `worker.js`, `jit.mjs`, `pacing.mjs`, `experiments.mjs` and `nat-worker.mjs` come from [esp32sim f788546](https://github.com/mikroverk/esp32sim/tree/f788546f9e2a301c03c9cfb1d58c08893f4aa45b) under [MIT](esp32sim.LICENSE), modified with the Sugarat round badge board, power, flash, virtual phone and timed touch support. `contact.mjs` and `phone-network.mjs` are Sugarat additions.

`esp32s3_rev0_rom.elf` is the [Espressif ROM ELF release 20241011](https://github.com/espressif/esp-rom-elfs/releases/tag/20241011), SHA-256 `c0ce0f338d1de1bdc6efbef1591779a2a42c1ab7d759d3c6ae8ae63a7dd34cfd`. Copyright 2015-2022 Espressif Systems (Shanghai) Co. Ltd., [Apache 2.0](../../licenses/Apache-2.0.txt). See the [Espressif ROM third-party license inventory](https://docs.espressif.com/projects/esp-idf/en/stable/esp32s3/COPYRIGHT.html).
