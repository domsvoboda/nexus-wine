#!/usr/bin/env python3
"""Point the PE load-configuration directory at the fixture's exported structure."""
import struct
import subprocess
import sys
from pathlib import Path

path = Path(sys.argv[1])
image = bytearray(path.read_bytes())
pe = struct.unpack_from('<I', image, 0x3c)[0]
optional = pe + 24
assert image[pe:pe + 4] == b'PE\0\0'
assert struct.unpack_from('<H', image, optional)[0] == 0x20b
base = struct.unpack_from('<Q', image, optional + 24)[0]
symbols = subprocess.check_output(['x86_64-w64-mingw32-nm', str(path)], text=True)
address = next(int(line.split()[0], 16) for line in symbols.splitlines()
               if line.endswith(' R test_load_config'))
# Size through SecurityCookie, inclusive; the structure's Size is separately initialized.
struct.pack_into('<II', image, optional + 112 + 10 * 8, address - base, 96)
if len(sys.argv) > 2 and sys.argv[2] == '--executable':
    sections = pe + 24 + struct.unpack_from('<H', image, pe + 20)[0]
    count = struct.unpack_from('<H', image, pe + 6)[0]
    for index in range(count):
        section = sections + index * 40
        virtual_size, virtual_address = struct.unpack_from('<II', image, section + 8)
        if virtual_address <= address - base < virtual_address + virtual_size:
            flags = struct.unpack_from('<I', image, section + 36)[0]
            struct.pack_into('<I', image, section + 36, flags | 0x20000000)
            break
    else:
        raise ValueError('load configuration section not found')
path.write_bytes(image)
