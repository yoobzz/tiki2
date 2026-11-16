#!/usr/bin/env python3
"""Prints the serial port of the ZZPET voice board, found by its USB serial number (= MAC).
Set PIESEK_MAC=AA:BB:CC:DD:EE:FF (read it once with esptool). Exit code 1 if not found."""
import os, sys
from serial.tools import list_ports

PIESEK = os.environ.get('PIESEK_MAC', '').upper()
if not PIESEK:
    sys.exit('set PIESEK_MAC to the board MAC (esptool --chip esp32s3 read-mac)')
for p in list_ports.comports():
    if (p.serial_number or '').upper() == PIESEK:
        print(p.device)
        sys.exit(0)
print('board', PIESEK, 'not on USB', file=sys.stderr)
sys.exit(1)
