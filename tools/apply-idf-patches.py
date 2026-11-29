#!/usr/bin/env python3
"""Apply the upstream SPI ISR race fix, without touching other SDK revisions."""
import hashlib
import os
from pathlib import Path
import subprocess

sdk = Path(os.environ['IDF_PATH'])
source = sdk / 'components/esp_hw_support/spi_bus_lock.c'
before = 'fc0d43dc419c3b1e57ddc431569a732d13f0012b4ea4030701b9f13a392d31e8'
after = 'f440987daedea86d0bd59fc5faa0ab6a056fddec13f5f8f9dfc728dabe0c431a'
digest = hashlib.sha256(source.read_bytes()).hexdigest()
if digest == before:
    patch = Path(__file__).parent / 'idf-patches/spi-bg-exit-race.patch'
    subprocess.run(['git', '-C', str(sdk), 'apply', str(patch.resolve())], check=True)
elif digest != after:
    raise SystemExit('Unexpected SPI bus lock source; review SDK changes before building.')
assert hashlib.sha256(source.read_bytes()).hexdigest() == after
print('ESP-IDF SPI ISR race fix a16c003 applied and verified')
