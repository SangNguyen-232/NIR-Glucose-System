#!/usr/bin/env python3
"""Read-only checks of the CO4041 design package and Yolo UNO declarations."""

import argparse
import hashlib
import re
import sys
import xml.etree.ElementTree as ET
from pathlib import Path

PROJECT = Path(__file__).resolve().parents[2]
EVIDENCE = PROJECT.parent / "CO4041_Report/Minh_chung_phan_cung"
NETLIST = "03_Linh_kien/Netlist.xml"
ADS_ADDRESS = "0x49"  # U1.5 (ADDR) and U1.1 (supply) are both +3V3.
KICAD = (
    "NIR_Glucose_System.kicad_sch",
    "NIR_Glucose_System.kicad_pcb",
    "NIR_Glucose_System.kicad_pro",
    "NIR_Glucose_System.kicad_prl",
    "gerber.zip",
)

# Pin order starts at 1. U1 refers to the socket, not the ADC package.
PINOUT = {
    "J1": "I2C_SCL I2C_SDA +3V3 GND",
    "J2": "LED1_EN LED2_EN NC GND",
    "J3": "LED3_EN NC NC GND",
    "J4": "+3V3 GND OPT_OUT OPT_OUT GND GND",
    "J5": "+5V GND",
    "J6": "+3V3 GND I2C_SCL I2C_SDA",
    "J7": "+3V3 GND I2C_SCL I2C_SDA",
    "J8": "+5V LEDK_1",
    "J9": "+5V LEDK_2",
    "J10": "+5V LEDK_3",
    "J11": "+3V3 REF_OUT GND",
    "U1": "+3V3 GND I2C_SCL I2C_SDA +3V3 NC ADC_A0 ADC_A1 GND GND",
    "R10": "+3V3 I2C_SCL",
    "R11": "+3V3 I2C_SDA",
    "R21": "+3V3 LED1_EN",
    "R22": "+3V3 LED2_EN",
    "R28": "OPT_OUT ADC_A0",
    "R29": "REF_OUT ADC_A1",
    "C14": "ADC_A0 GND",
    "C13": "ADC_A1 GND",
}


def verify_package(root, original):
    manifest = (root / "SHA256SUMS.txt").read_text(encoding="utf-8-sig")
    verified = set()
    for line in manifest.splitlines():
        digest, name = line.split("  ", 1)
        path = (root / name).resolve()
        if root not in path.parents or name in verified:
            raise ValueError(f"Invalid or duplicate manifest path: {name}")
        if hashlib.sha256(path.read_bytes()).hexdigest() != digest:
            raise ValueError(f"SHA-256 mismatch: {name}")
        verified.add(name)
    missing = {NETLIST, *(f"01_KiCad/{name}" for name in KICAD)} - verified
    if missing:
        raise ValueError(f"Missing manifest entries: {sorted(missing)}")
    print(f"SHA-256: {len(verified)} files match the supplied manifest")
    if original is not None:
        for name in KICAD:
            if (root / "01_KiCad" / name).read_bytes() != (
                original / name
            ).read_bytes():
                raise ValueError(f"Original differs: {name}")
        print(f"KiCad and Gerber: {len(KICAD)} files match the originals byte for byte")


def verify_netlist(path):
    xml = ET.parse(path)
    pins = {ref: {} for ref in PINOUT}
    for net in xml.iterfind("nets/net"):
        name = net.attrib["name"].removeprefix("/")
        for node in net.iterfind("node"):
            ref = node.attrib["ref"]
            if ref not in pins:
                continue
            number = int(node.attrib["pin"])
            if number in pins[ref]:
                raise ValueError(f"Duplicate netlist pin: {ref}.{number}")
            pins[ref][number] = "NC" if name.startswith("unconnected-") else name
    for ref, nets in PINOUT.items():
        expected = dict(enumerate(nets.split(), 1))
        if pins[ref] != expected:
            raise ValueError(f"{ref}: expected {expected}, found {pins[ref]}")
    for ref, expected in {
        "U1": f"ADS1115 module ({ADS_ADDRESS})",
        "R28": "470R",
        "R29": "470R",
        "C14": "100nF",
        "C13": "100nF",
    }.items():
        value = xml.findtext(f"components/comp[@ref='{ref}']/value")
        if value != expected:
            raise ValueError(f"{ref}: expected {expected}, found {value}")
    for ref in ("R10", "R11"):
        if xml.find(f"components/comp[@ref='{ref}']/property[@name='dnp']") is None:
            raise ValueError(f"{ref} no longer marked DNP, review I2C pull-ups")
    print("Netlist: connectors, U1, pull-ups and ADC input filters match")


def verify_header(path):
    # Ch. 6 documents the intended cable order. The KiCad nets alone cannot prove it.
    board = re.sub(
        r"/\*.*?\*/|//[^\n]*", "", path.read_text(encoding="utf-8"), flags=re.DOTALL
    )
    expected = {
        "ledPins[]": "{18,21}",
        "sda": "11",
        "scl": "12",
        "adsAddress": ADS_ADDRESS,
    }
    for name, value in expected.items():
        pattern = rf"\bconstexpr\s+uint8_t\s+{re.escape(name)}\s*=\s*([^;]+);"
        found = ["".join(item.split()) for item in re.findall(pattern, board)]
        if found != [value]:
            raise ValueError(
                f"{name}: expected one declaration with {value}, found {found}"
            )
    print(f"Board declarations: GPIO18/21, SDA11, SCL12, ADS1115 address {ADS_ADDRESS}")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument(
        "--evidence",
        type=Path,
        default=EVIDENCE,
        help="Path to the external CO4041 hardware evidence folder",
    )
    parser.add_argument(
        "--original", type=Path, help="Also compare the original KiCad folder"
    )
    args = parser.parse_args()
    try:
        verify_package(args.evidence.resolve(), args.original)
        verify_netlist(args.evidence / NETLIST)
        verify_header(PROJECT / "firmware/include/config/yolo_uno.h")
    except (OSError, ValueError, KeyError, ET.ParseError) as error:
        sys.exit(f"Design check failed: {error}")
    print("Static design checks only. No device was accessed.")


if __name__ == "__main__":
    main()
