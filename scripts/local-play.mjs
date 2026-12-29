// ESP-IDF factory app descriptor for compatibility with existing launchers.
export const factoryProject = Buffer.from([83, 68, 71, 79, 79, 68, 83, 95, 76, 65, 85, 78, 67, 72, 69, 82]).toString('ascii')

// packages/experimental/hardware-studio/src/application-image.ts
import { createHash } from "node:crypto";

// packages/experimental/hardware-studio/src/community-install-error.ts
var CommunityInstallError = class extends Error {
  constructor(code, options) {
    super(code, options);
    this.code = code;
  }
  code;
};

// packages/experimental/hardware-studio/src/application-image.ts
function applicationIdentity(bytes) {
  if (bytes.length < 288 || bytes[0] !== 233 || bytes.readUInt16LE(12) !== 9 || bytes.readUInt32LE(32) !== 2882360370)
    throw new CommunityInstallError("firmware_invalid");
  const text = (at) => bytes.subarray(at, at + 32).toString("utf8").replace(/\0.*$/su, "");
  const project = text(80), version = text(48);
  if (!/^[A-Za-z0-9_.-]{1,32}$/u.test(project) || ["wifi", "device", "push", "launcher"].includes(project.toLowerCase()) || !version)
    throw new CommunityInstallError("firmware_invalid");
  return { project, version };
}
function validateApplication(bytes) {
  const identity = applicationIdentity(bytes);
  const segments = bytes.readUInt8(1);
  if (segments < 1 || segments > 16 || bytes[23] !== 1) throw new CommunityInstallError("firmware_invalid");
  let end = 24, checksum = 239;
  for (let i = 0; i < segments; i++) {
    if (end + 8 > bytes.length) throw new CommunityInstallError("firmware_invalid");
    const start = end + 8, length = bytes.readUInt32LE(end + 4);
    end = start + length;
    if (end > bytes.length) throw new CommunityInstallError("firmware_invalid");
    for (let at = start; at < end; at++) checksum ^= bytes.readUInt8(at);
  }
  end = Math.ceil((end + 1) / 16) * 16;
  if (end + 32 !== bytes.length || bytes[end - 1] !== checksum || !createHash("sha256").update(bytes.subarray(0, end)).digest().equals(bytes.subarray(end))) throw new CommunityInstallError("firmware_invalid");
  return identity;
}

// packages/experimental/hardware-studio/src/local-play.ts
import { createHash as createHash4 } from "node:crypto";
import { mkdtemp, readFile, rm, writeFile } from "node:fs/promises";
import { tmpdir } from "node:os";
import { join } from "node:path";

// packages/experimental/hardware-studio/src/community-platform.ts
import { createHash as createHash2 } from "node:crypto";
import { crc32 } from "node:zlib";
function readFlashTable(bytes) {
  if (bytes.length !== 4096) throw new Error("Invalid table size");
  const rows = [];
  let end = 0;
  while (end < 3072 && bytes.readUInt16LE(end) === 20650) {
    rows.push({
      type: bytes.readUInt8(end + 2),
      subtype: bytes.readUInt8(end + 3),
      offset: bytes.readUInt32LE(end + 4),
      size: bytes.readUInt32LE(end + 8),
      flags: bytes.readUInt32LE(end + 28),
      label: bytes.subarray(end + 12, end + 28).toString().replace(/\0.*$/su, "")
    });
    end += 32;
  }
  if (!end || end >= 3072 || bytes.readUInt16LE(end) !== 60395 || !createHash2("md5").update(bytes.subarray(0, end)).digest().equals(bytes.subarray(end + 16, end + 32))) throw new Error("Invalid partition MD5");
  const used = rows.filter((row) => row.size).sort((a, b) => a.offset - b.offset);
  let previousEnd = 36864;
  for (const row of used) {
    if (row.offset < previousEnd || row.offset + row.size > 33554432 || row.offset % 4096 || row.size % 4096)
      throw new Error("Invalid partition range");
    previousEnd = row.offset + row.size;
  }
  return { bytes: Buffer.from(bytes), rows };
}
function encode(rows) {
  const bytes = Buffer.alloc(4096, 255);
  rows.forEach((row, index) => {
    const at2 = index * 32;
    bytes.writeUInt16LE(20650, at2);
    bytes[at2 + 2] = row.type;
    bytes[at2 + 3] = row.subtype;
    bytes.writeUInt32LE(row.offset, at2 + 4);
    bytes.writeUInt32LE(row.size, at2 + 8);
    bytes.fill(0, at2 + 12, at2 + 32);
    bytes.write(row.label, at2 + 12, 16, "ascii");
    bytes.writeUInt32LE(row.flags, at2 + 28);
  });
  const at = rows.length * 32;
  bytes.writeUInt16LE(60395, at);
  createHash2("md5").update(bytes.subarray(0, at)).digest().copy(bytes, at + 16);
  return readFlashTable(bytes);
}
function initialFlashTable(multi) {
  const data = (label, subtype, offset, size) => ({ label, type: 1, subtype, offset, size, flags: 0 });
  const factory = {
    label: multi ? "factory" : "launcher",
    type: 0,
    subtype: 0,
    offset: 65536,
    size: multi ? 3145728 : 16646144,
    flags: 0
  };
  return encode(multi ? [
    data("nvs", 2, 36864, 20480),
    data("otadata", 0, 57344, 8192),
    factory,
    ...Array.from({ length: 16 }, (_, i) => ({ label: `ota_${i}`, type: 0, subtype: 16 + i, offset: 13697024, size: 0, flags: 0 })),
    data("nvs_keys", 4, 13697024, 4096),
    data("phy_init", 1, 13701120, 4096),
    data("app_nvs", 2, 13705216, 65536),
    data("agent_nvs", 2, 13770752, 65536),
    data("font_cjk", 153, 13836288, 2293760),
    data("pt_guard", 6, 16130048, 16384),
    data("appdata", 129, 16777216, 16777216)
  ] : [
    data("nvs", 2, 36864, 24576),
    data("phy_init", 1, 61440, 4096),
    factory,
    data("pt_bak", 6, 16711680, 4096),
    data("otadata", 0, 16715776, 8192),
    data("appdata", 129, 16777216, 16777216)
  ]);
}
function isLauncherTable(table) {
  const expected = initialFlashTable(true).rows;
  return table.rows.length === expected.length && expected.every((want) => {
    const got = table.rows.find((row) => row.type === want.type && row.subtype === want.subtype && (want.type === 0 && want.subtype === 0 || row.label === want.label));
    if (!got || got.flags !== 0) return false;
    if (want.type === 0 && want.subtype >= 16 && want.subtype < 32)
      return got.size === 0 ? got.offset === 13697024 : got.offset >= 3211264 && got.offset + got.size <= 13697024 && got.offset % 65536 === 0 && got.size % 65536 === 0;
    return got.offset === want.offset && got.size === want.size;
  });
}
function isV3Table(table) {
  const raw = Buffer.from(table.bytes.subarray(0, 26 * 32));
  for (let i = 4; i < 18; i++) {
    const row = table.rows[i];
    if (!row || row.offset % 65536 || row.size % 65536 || row.offset < 12648448 || row.offset + row.size > 23134208) return false;
    raw.writeUInt32LE(23134208, i * 32 + 4);
    raw.writeUInt32LE(0, i * 32 + 8);
  }
  return table.rows.length === 26 && createHash2("sha256").update(raw).digest("hex") === "60dd20baf7b9561c2f89f644c18aa8d0b5aed082b18a1ca647a55acea0a36ce0";
}
function allocateLauncherSlot(table, imageBytes, v3 = false) {
  if (!v3 && !isLauncherTable(table)) throw new Error("Unsupported launcher table");
  const slots = table.rows.filter((row) => row.type === 0 && row.subtype >= (v3 ? 18 : 16) && row.subtype < 32);
  const empty = slots.find((row) => row.size === 0);
  const size = Math.ceil((imageBytes + 57344) / 65536) * 65536;
  const used = slots.filter((row) => row.size).sort((a, b) => a.offset - b.offset);
  let offset = v3 ? 12648448 : 3211264;
  for (const row of used) {
    if (row.offset - offset >= size) break;
    offset = row.offset + row.size;
  }
  if (!empty || offset + size > (v3 ? 23134208 : 13697024)) throw new Error("No launcher space");
  const rows = table.rows.map((row) => row === empty ? { ...row, offset, size } : row);
  return {
    table: encode(rows),
    slot: empty.subtype - 16,
    offset,
    size,
    freeBytes: 10485760 - used.reduce((sum, row) => sum + row.size, 0)
  };
}
function journalGeneration(bytes) {
  if (bytes.length !== 8192 || bytes.subarray(0, 8).toString() !== "ALPTJ001" || bytes.readUInt32LE(12) !== 4096 || crc32(bytes.subarray(32, 4128)) !== bytes.readUInt32LE(16) || crc32(bytes.subarray(0, 20)) !== bytes.readUInt32LE(20)) return null;
  return bytes.readUInt32LE(8);
}
function buildJournal(table, generation, previous) {
  if (generation >= 4294967295) throw new Error("Journal generation exhausted");
  const bytes = Buffer.alloc(8192, 255);
  bytes.write("ALPTJ001");
  bytes.writeUInt32LE(generation, 8);
  bytes.writeUInt32LE(4096, 12);
  bytes.writeUInt32LE(crc32(table.bytes), 16);
  bytes.writeUInt32LE(crc32(bytes.subarray(0, 20)), 20);
  if (previous) previous.copy(bytes, 24, 24, 32);
  table.bytes.copy(bytes, 32);
  return bytes;
}
function releaseLauncherSlots(table, slots) {
  return encode(table.rows.map((row) => row.type === 0 && slots.includes(row.subtype - 16) ? { ...row, offset: table.rows.find((item) => item.label === "nvs_keys").offset, size: 0 } : row));
}

// packages/experimental/hardware-studio/src/community-v3.ts
import { createHash as createHash3 } from "node:crypto";
import { crc32 as crc322 } from "node:zlib";
var sha = (data) => createHash3("sha256").update(data).digest("hex");
var selector = "3f514483b8c5c439d071c69a25dc9de51b6ae81928a91950761ce3e20730f3f6";
var slotOffset = (slot) => 65536 + slot * 6291456;
async function v3Target(table, capture) {
  const reject = (detail) => {
    throw new CommunityInstallError("launcher_required", { cause: new Error(detail) });
  };
  if (sha(await capture(0, 25664)) !== selector) return reject("The badge has an earlier bootloader without dual boot. Waiting does not change this: back up the badge, then use Full flash in Getting Started.");
  const guard = await capture(25567232, 16384);
  const records = [guard.subarray(0, 8192), guard.subarray(8192)];
  const latest = records.sort((a, b) => (journalGeneration(b) ?? 0) - (journalGeneration(a) ?? 0))[0];
  if (!journalGeneration(latest) || !latest.subarray(32, 4128).equals(table.bytes)) return reject("The partition recovery record does not match the live partition table.");
  const stages = await capture(25624576, 65552);
  let confirmed = false;
  for (const at of [0, 65536]) {
    const state = stages.readUInt32LE(at);
    if (state === 4294967295 || state === 4294967276) continue;
    if (state !== 4294967288 || stages.readUInt32LE(at + 4) !== 826422099) return reject("A bootloader update is not confirmed yet. Let the launcher finish starting.");
    confirmed = true;
  }
  if (!confirmed) return reject("No bootloader stage is confirmed yet. Let the launcher finish starting.");
  const ota = await capture(57344, 8192);
  let active = -1, sequence = 0, highest = 0;
  for (const record of [0, 1]) {
    const at = record * 4096, seq = ota.readUInt32LE(at), state = ota.readUInt32LE(at + 24);
    if (seq === 4294967295) continue;
    if (!seq || (seq - 1) % 16 !== record || crc322(ota.subarray(at, at + 4), 4294967295) !== ota.readUInt32LE(at + 28)) return reject("The launcher boot selection record is invalid.");
    highest = Math.max(highest, seq);
    if (state === 3 || state === 4) continue;
    if (state !== 2) return reject("A launcher update is not confirmed yet. Let the launcher finish starting.");
    if (seq > sequence) {
      sequence = seq;
      active = record;
    }
  }
  if (active < 0) return reject("No launcher boot selection is confirmed yet. Let the launcher finish starting.");
  const current = applicationIdentity(await capture(slotOffset(active), 512));
  if (current.project !== factoryProject || !current.version.startsWith("3.")) return reject("The selected system slot does not hold a V3 launcher.");
  const target = 1 - active;
  const next = Math.ceil((highest - target) / 16) * 16 + target + 1;
  if (next >= 4294967295) return reject("The launcher boot sequence is exhausted.");
  const sector = Buffer.alloc(4096, 255);
  sector.writeUInt32LE(next);
  sector.writeUInt32LE(0, 24);
  sector.writeUInt32LE(crc322(sector.subarray(0, 4), 4294967295), 28);
  return { version: current.version, offset: slotOffset(target), otaOffset: 57344 + target * 4096, sector };
}

// packages/experimental/hardware-studio/src/local-play.ts
var hash = (bytes) => createHash4("sha256").update(bytes).digest("hex");
var blocked = {
  no_launcher: "The badge has no supported Sugarat launcher. Tell the user, then ask them to choose: install the launcher from Getting Started and preview again, or keep a single-application badge. Do not write standalone firmware without that explicit choice.",
  launcher_not_ready: "Relay the message. Let the launcher finish starting, then preview once more. If it repeats, stop and suggest a backup followed by a full launcher installation.",
  no_space: "Tell the user which plays are installed and how much space is needed. Ask them to remove a play in the launcher, then preview again. Do not erase slots yourself."
};
var LocalPlayBlocked = class extends Error {
  constructor(reason, message, space) {
    super(message);
    this.reason = reason;
    this.space = space;
  }
  reason;
  space;
};
async function localPlayPlan(image, mac, read) {
  const identity = validateApplication(image);
  if (!/^(?:[a-f0-9]{2}:){5}[a-f0-9]{2}$/iu.test(mac)) throw new Error("Missing device MAC");
  if (identity.project === factoryProject || !image.includes("sc_boot\0") || !image.includes(factoryProject + "\0"))
    throw new Error("A launcher-compatible play build is required");
  const tableBytes = await read(32768, 4096);
  let table;
  try {
    table = readFlashTable(tableBytes);
  } catch (_unreadableTable) {
    throw new LocalPlayBlocked("no_launcher", "The partition table is not readable.");
  }
  const v3 = isV3Table(table);
  if (!v3 && !isLauncherTable(table)) throw new LocalPlayBlocked("no_launcher", "The partition table is not a supported launcher layout.");
  const guardAt = v3 ? 25567232 : 16130048;
  const guard = await read(guardAt, 16384);
  let launcherVersion;
  if (v3) {
    try {
      launcherVersion = (await v3Target(table, (at, size) => at === guardAt ? Promise.resolve(guard) : read(at, size))).version;
    } catch (error) {
      if (!(error instanceof CommunityInstallError)) throw error;
      throw new LocalPlayBlocked("launcher_not_ready", error.cause instanceof Error ? error.cause.message : "The active launcher is not readable.");
    }
  } else {
    const header = await read(65536, 512);
    let launcher;
    try {
      launcher = applicationIdentity(header);
    } catch (_unreadableLauncher) {
      launcher = null;
    }
    if (launcher?.project !== factoryProject)
      throw new LocalPlayBlocked("no_launcher", "The factory partition does not hold the Sugarat launcher.");
    launcherVersion = launcher.version;
  }
  const first = guard.subarray(0, 8192), second = guard.subarray(8192);
  const a = journalGeneration(first) ?? 0, b = journalGeneration(second) ?? 0;
  const latest = a > b ? first : second;
  if (a === b || !latest.subarray(32, 4128).equals(table.bytes))
    throw new LocalPlayBlocked("launcher_not_ready", "The partition recovery record does not match the live partition table.");
  const plays = table.rows.filter((row) => row.type === 0 && row.subtype >= (v3 ? 18 : 16) && row.subtype < 32 && row.size);
  const installed = [], replaced = [];
  for (const row of plays) {
    const header = await read(row.offset, 512);
    let old;
    try {
      old = applicationIdentity(header);
    } catch (_unreadableApplication) {
      installed.push(row.label);
      continue;
    }
    installed.push(`${old.project} ${old.version}`);
    if (old.project === identity.project) replaced.push({ slot: row.subtype - 16, version: old.version });
  }
  let allocation;
  try {
    allocation = allocateLauncherSlot(table, image.length, v3);
  } catch (_noContiguousSlot) {
    throw new LocalPlayBlocked("no_space", "No free play slot has enough contiguous space.", {
      requiredBytes: Math.ceil((image.length + 57344) / 65536) * 65536,
      freeBytes: 10485760 - plays.reduce((sum, row) => sum + row.size, 0),
      installed
    });
  }
  const next = releaseLauncherSlots(allocation.table, replaced.map((row) => row.slot));
  if (!(v3 ? isV3Table(next) : isLauncherTable(next))) throw new Error("Invalid updated launcher table");
  const journal = buildJournal(next, Math.max(a, b) + 1, latest);
  const writes = [
    { offset: allocation.offset, data: image },
    { offset: allocation.offset + allocation.size - 57344, data: Buffer.alloc(57344, 255) },
    { offset: a > b ? guardAt + 8192 : guardAt, data: journal },
    { offset: 32768, data: next.bytes },
    // The earlier launcher runs from factory; an erased selection starts it instead of the play it last opened.
    ...v3 ? [] : [{ offset: 57344, data: Buffer.alloc(8192, 255) }]
  ];
  const facts = {
    ...identity,
    mac,
    launcherVersion,
    sha256: hash(image),
    slot: allocation.slot,
    slotBytes: allocation.size,
    freeBytes: allocation.freeBytes,
    installed,
    replaced,
    offset: allocation.offset
  };
  const planId = createHash4("sha256").update(JSON.stringify(facts)).update(table.bytes).update(guard).digest("hex");
  const freed = table.rows.filter((row) => replaced.some((old) => row.type === 0 && row.subtype === old.slot + 16)).reduce((sum, row) => sum + row.size, 0);
  const after = {
    freeBytes: allocation.freeBytes - allocation.size + freed,
    installed: [...installed.filter((name) => !replaced.some((old) => name === `${identity.project} ${old.version}`)), `${identity.project} ${identity.version}`]
  };
  return { preview: { ...facts, planId }, after, writes };
}
async function installLocalPlay(image, mac, planId, run) {
  const dir = await mkdtemp(join(tmpdir(), "sugarat-slot-"));
  let started = false;
  let inLoader = false;
  try {
    const path = join(dir, "segment.bin");
    const read = async (offset, size) => {
      inLoader = true;
      await run(["--after", "no-reset", "read-flash", String(offset), String(size), path]);
      const data = await readFile(path);
      await rm(path);
      if (data.length !== size) throw new Error("Incomplete device read");
      return data;
    };
    const { preview, after, writes } = await localPlayPlan(image, mac, read);
    if (!planId || planId !== preview.planId) {
      await run(["--after", "hard-reset", "flash-id"]);
      return {
        status: planId ? "plan_changed" : "launcher_preview",
        write: "not_started",
        preview,
        nextAction: (preview.replaced.some((old) => old.version === preview.version) ? "The badge already has this version of the play. If you only wanted to confirm the installation, stop here; install again only for a changed build. " : "") + "Review the slot and same-project replacements. Only after acceptance use this planId to install. Preserve the launcher."
      };
    }
    for (const [index, { offset, data }] of writes.entries()) {
      await writeFile(path, data, { flag: "wx", mode: 384 });
      started = true;
      await run(["--after", "no-reset", "write-flash", String(offset), path]);
      await run(["--after", index === writes.length - 1 ? "hard-reset" : "no-reset", "verify-flash", String(offset), path]);
      await rm(path);
    }
    return {
      status: "launcher_installed",
      write: "verified",
      after,
      preview,
      nextAction: "`after` lists the apps now on the badge; `preview` describes it before this install. Open the play in Apps. Check interaction, Exit, relaunch and saved data separately on hardware."
    };
  } catch (error) {
    if (!started && inLoader) {
      try {
        await run(["--after", "hard-reset", "flash-id"]);
      } catch (resetError) {
        return {
          status: "launcher_blocked",
          write: "not_started",
          message: String(error),
          nextAction: "Could not confirm exit from download mode. Check USB and restart the badge. " + String(resetError)
        };
      }
    }
    if (error instanceof LocalPlayBlocked) {
      return {
        status: "launcher_blocked",
        write: "not_started",
        reason: error.reason,
        message: error.message,
        ...error.space,
        nextAction: blocked[error.reason]
      };
    }
    return {
      status: started ? "flash_incomplete" : "launcher_blocked",
      write: started ? "unknown" : "not_started",
      message: error instanceof Error ? error.message : String(error),
      nextAction: "Stop. Do not retry with standalone firmware or manual offsets. Check the device and launcher state."
    };
  } finally {
    await rm(dir, { recursive: true, force: true });
  }
}
export {
  installLocalPlay,
  localPlayPlan,
  validateApplication
};
