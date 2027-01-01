#!/usr/bin/env python3
"""Lets the port run a modified Infinity Blade II 1.3.5 IPA.

The iOS loader (lib/libiosloader.a in InfinityBladeII_Vita_v1.0.1_relink)
compares the CRC32 of the game's executable with the one in
rebase_1.3.5.bin twice:

  ipa.c.obj   ios_ipa_unpack  (when unpacking the IPA)   beq.w -> b.w
  macho.c.obj ios_macho_load  (before applying rebase)   bne.w -> nop.w

Each is replaced by a same-size instruction, so the archive's symbol
table, member offsets and every other check stay as they are. After
patching:
  - the "The game's code in <App> was changed" stop (status 11) can no
    longer happen;
  - the rebase table's CRC check ("The game's files in <App> are another
    version, or were changed") is skipped. The table itself is still
    applied: its pointers and movt entries must match the executable.

usage: python3 tools/patch_iosloader.py <libiosloader.a>
"""
import sys

# offset inside .text, the bytes there now, the bytes to put in their place
PATCHES = {
    "ipa.c.obj":   (0x1be2, bytes.fromhex("00f00382"), bytes.fromhex("00f003ba")),  # beq.w -> b.w
    "macho.c.obj": (0x0bb6, bytes.fromhex("40f03683"), bytes.fromhex("aff30080")),  # bne.w -> nop.w
}
TEXT_FILE_OFF = 0x34  # .text's file offset in these two members


def patch(path):
    data = bytearray(open(path, "rb").read())
    if data[:8] != b"!<arch>\n":
        raise SystemExit(f"{path} isn't an ar archive")
    off = 8
    seen = set()
    while off + 60 <= len(data):
        if off % 2:
            off += 1
        hdr = data[off:off + 60]
        if hdr[:4] == b"\x00\x00\x00\x00":
            break
        name = hdr[:16].decode("latin1").rstrip().rstrip("/")
        size = int(hdr[48:58].decode("latin1").strip() or "0")
        body = off + 60
        if name in PATCHES:
            addr, old, new = PATCHES[name]
            pos = body + TEXT_FILE_OFF + addr
            got = bytes(data[pos:pos + len(old)])
            if got == new:
                print(f"{name}: already patched")
            elif got == old:
                data[pos:pos + len(new)] = new
                print(f"{name}: patched {old.hex()} -> {new.hex()}")
            else:
                raise SystemExit(f"{name}: unexpected bytes {got.hex()} at {pos:#x}; wrong loader version?")
            seen.add(name)
        off = body + size
    if seen != set(PATCHES):
        raise SystemExit(f"members not found: {', '.join(sorted(set(PATCHES) - seen))}")
    open(path, "wb").write(data)


if __name__ == "__main__":
    if len(sys.argv) != 2:
        raise SystemExit(__doc__.strip().splitlines()[-1])
    patch(sys.argv[1])
