# Lot Architecture (`LDNB` / Tray) & Audio (`SNR`/`SNS`/`AUDT`)

## Lot Architecture & Build Mode
- **`LDNB` (`4c 44 4e 42`)**: internal binary chunk format used inside world files and `ZoneObjectData.architecture_data` (field 2 of save resource `0x00000006`).
  - Verified on `'Connor'` (`0x7c915b5be2214cf`): `LDNB v3`, `221,421` bytes, `tbl_cnt=34`, `tbl_off=0x35dd0`, `str_off=0x36084`.
- **Tray files** (Library / Gallery lots):
  - `.trayitem` — metadata wrapper (name, description, creator, tags, required packs).
  - `.blueprint` — structural architecture (rooms, walls, platforms, foundations, pools).
  - `.bpi` — binary property index linking blueprint objects & relationships.
- **Core Build Mode Resource Types**:
  - `Block` / Room: `0x07936CE0` (enclosed spatial zones, wall bounds, room vectors).
  - `Floor`: `0xB4F762C9` (floor tile placement & surface textures; `256x256` or `512x512`).
  - `Foundation`: `0x2FAE983E` (elevation parameters & styles).
  - `MaterialDef`: `0x01D0E75D` (wall/floor material definitions).
  - Walls support **3 heights** (Short `256x512`, Medium `256x768`, Tall `256x1024` seamless textures).
- **No public complete EA spec** exists for `LDNB v3` — recommended clean-room mapping method is differential lot saves (blank lot → add 1 wall → diff; add 1 floor tile → diff; add 1 pool → diff).

## Audio (`SNR`, `SNS`, `AUDT` / `AUDTUN`, `EALayer3`)
- **`.snr` (Sound Resource)**: short SFX, UI clicks, voice lines.
- **`.sns` (Sound Stream)**: long streaming audio (radio, Build/Buy music, world ambience).
- **`AUDT` / `AUDTUN`**: metadata/tuning index mapping sound IDs, triggers, volume, loop points, and priorities to `.snr`/`.sns` streams.
- **Codec**: **EA Layer 3 (`EALayer3` / `EAAC`)** — modified MPEG Layer-3 bitstream with custom EA framing headers.
- **Open-source decoder references**:
  - `https://github.com/vgmstream/vgmstream` (`src/meta/ea_eaac.c`)
  - `ealayer3` (decodes `.snr` / `.sns` → `.wav` / `.mp3`)
  - `Gibbed.Sims4` (`PROP`, `AUDT`, `SNR`, `SNS` resource definitions)
