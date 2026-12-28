#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
# SPDX-License-Identifier: GPL-3.0-or-later
"""Links the engine plugin against the app (see plugin.ld).

    link_plugin.py --name d3 --app application.elf --lib libd3_engine.a
        --head plugin_head.o --lds plugin.ld --out d3.plg
        --cc riscv32-esp-elf-gcc --nm ... --objcopy ... -- <flags>

The plugin is linked to run at the app's plugin area, with the app's
symbols (--just-symbols), and every --wrap that the app was linked with.
The result is a raw image whose head carries the plugin's name and the
SHA-256 of the app's ELF file: the app refuses a plugin of another build.
From tanmatsu-scummvm's link_plugin.py.
"""
import argparse
import hashlib
import subprocess
import sys

# --overlay <module>: a level's script. Only one level is played at a time, so these share one piece of memory at the end of
# the area. What has the module's name in its section's name goes there (d3_script.inc puts a module in a namespace of
# its own); shared templates and strings stay with the engine. Each starts with the ends of its list of constructors.
OVERLAY = """    .ov_{m} __overlay_at : {{
        LONG(ABSOLUTE(ctors_{m}))
        LONG(ABSOLUTE(ctors_end_{m}))
        *:script_{m}.cpp.obj(.text.*m_{m}*)
        . = ALIGN(16);
        *:script_{m}.cpp.obj(.rodata.*m_{m}* .srodata.*m_{m}* .gcc_except_table.*m_{m}*)
        . = ALIGN(4);
        ctors_{m} = .;
        KEEP(*:script_{m}.cpp.obj(.init_array .init_array.*))
        ctors_end_{m} = .;
        . = ALIGN(16);
        *:script_{m}.cpp.obj(.data.*m_{m}* .sdata.*m_{m}* .bss.*m_{m}* .sbss.*m_{m}*)
        . = ALIGN(16);
    }}
"""
PLACEHOLDER = b"d3x-plugin-sha-placeholder-0123456789abcdef0123456789abcdef0123"
AREA = "d3_plugin_area"


def app_symbols(nm, app):
    out = subprocess.run([nm, "-S", "--defined-only", app], check=True, capture_output=True, text=True).stdout
    symbols = {}
    for line in out.splitlines():
        f = line.split()
        if len(f) == 4:
            symbols[f[3]] = (int(f[0], 16), int(f[1], 16))
        elif len(f) == 3:
            symbols[f[2]] = (int(f[0], 16), 0)
    return symbols


def main():
    p = argparse.ArgumentParser()
    for opt in ("name", "app", "lib", "head", "lds", "out", "cc", "nm", "objcopy"):
        p.add_argument("--" + opt, required=True)
    p.add_argument("--extra-lib", action="append", default=[], help="a library the plugin takes members from")
    p.add_argument("--overlay", action="append", default=[], help="a level's script (OVERLAY)")
    p.add_argument("--overlay-kb", type=int, default=0, help="the room for the largest of them")
    p.add_argument("flags", nargs="*")
    a = p.parse_args()

    symbols = app_symbols(a.nm, a.app)
    if AREA not in symbols:
        sys.exit(f"link_plugin: the app has no {AREA}")
    area, size = symbols[AREA]
    wraps = sorted(s[len("__wrap_"):] for s in symbols if s.startswith("__wrap_"))

    elf = a.out + ".elf"
    room = a.overlay_kb * 1024 if a.overlay else 0
    lds = a.out + ".ld"
    with open(a.lds) as f:
        text = f.read()
    mark = "    . = __plugin_area;\n"
    assert text.count(mark) == 1
    with open(lds, "w") as f:
        f.write(text.replace(mark, "".join(OVERLAY.format(m=m) for m in a.overlay)
                             # No exception passes through a level's script: 0.2 MB of unwind tables less
                             + "".join(f"    /DISCARD/ : {{ *:script_{m}.cpp.obj(.eh_frame) }}\n" for m in a.overlay) + mark))
    cmd = [a.cc, *a.flags, "-nostdlib", "-nostartfiles", "-Wl,--gc-sections", "-Wl,--no-warn-rwx-segments",
           f"-Wl,--defsym=__plugin_area={area:#x}", f"-Wl,--defsym=__plugin_area_end={area + size - room:#x}", f"-Wl,--defsym=__overlay_at={area + size - room:#x}",
           "-Wl,--no-check-sections",
           f"-Wl,-T,{lds}", f"-Wl,--just-symbols={a.app}", *[f"-Wl,--wrap={w}" for w in wraps],
           a.head, "-Wl,--whole-archive", a.lib, "-Wl,--no-whole-archive", *a.extra_lib, "-Wl,-Map," + a.out + ".map",
           "-o", elf]
    r = subprocess.run(cmd)
    if r.returncode:
        sys.exit(r.returncode)
    subprocess.run([a.objcopy, "-O", "binary", "-R", ".ov_*", elf, a.out], check=True)

    image = bytearray(open(a.out, "rb").read())
    at = image.find(PLACEHOLDER)
    if at < 0 or image.find(PLACEHOLDER, at + 1) >= 0:
        sys.exit("link_plugin: no single SHA placeholder in the head")
    sha = hashlib.sha256(open(a.app, "rb").read()).hexdigest().encode()
    at_head = at
    image[at:at + 64] = sha
    name = a.name.encode()[:14]
    image[at + 65:at + 65 + len(name)] = name  # d3_plugin_head_t.name follows the SHA

    symbols = {}
    for line in subprocess.run([a.nm, elf], check=True, capture_output=True, text=True).stdout.splitlines():
        f = line.split()
        if len(f) == 3 and f[2] in ("__plugin_file_end", "__plugin_end"):
            symbols[f[2]] = int(f[0], 16)
    # objcopy stops at the last byte of data, but the loader reads up to
    # __plugin_file_end, which is aligned past it: pad to that.
    file_end = symbols["__plugin_file_end"] - area
    if len(image) > file_end:
        sys.exit(f"link_plugin: {len(image)} bytes, more than __plugin_file_end ({file_end})")
    image += bytes(file_end - len(image))
    largest = 0
    if a.overlay:
        # Behind the image: d3_plugin_overlay_t for each, then their bytes. d3_plugin.c reads them.
        table = file_end
        at = (table + 24 * len(a.overlay) + 511) & ~511
        blobs = b""
        for m in a.overlay:
            subprocess.run([a.objcopy, "-O", "binary", "-j", ".ov_" + m, elf, a.out + ".ov"], check=True)
            with open(a.out + ".ov", "rb") as f:
                blob = f.read()
            if len(blob) > room:
                sys.exit(f"link_plugin: the script {m} has {len(blob)} bytes: make --overlay-kb bigger")
            largest = max(largest, len(blob))
            image += m.encode()[:15].ljust(16, b"\0") + (at + len(blobs)).to_bytes(4, "little") + len(blob).to_bytes(4, "little")
            blobs += blob + bytes(-len(blob) % 512)
        image += bytes(at - len(image)) + blobs
        # d3_plugin_head_t: the three words after the name and the three addresses
        head = at_head + 65 + 15 + 12
        image[head:head + 12] = b"".join(v.to_bytes(4, "little") for v in (area + size - room, table, len(a.overlay)))
    open(a.out, "wb").write(image)
    end = symbols["__plugin_end"] - area
    print(f"plugin {a.name}: {len(image)} bytes, {end} in memory, area {size}"
          + (f" with {room} for one of {len(a.overlay)} scripts, the largest {largest}" if room else ""))


if __name__ == "__main__":
    main()
