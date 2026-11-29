"""Install TiDB Companion on a provisioned Sugarat badge over USB.

    tools/deploy.sh dist/tidb-companion-2.2.2.bin [--cover dist/launcher-cover.bin]
    tools/deploy.sh backups/<stamp>/app_00.bin      # rollback (full-slot image)

Steps: read the badge's own partition table, locate the app slot, back up the
whole slot to backups/<stamp>/, write the image (esptool verifies the hash),
reset. Only the app slot is touched; the platform-managed table, recovery and
launcher are never written. Opening the serial port resets the badge.
"""
import argparse, datetime, glob, os, subprocess, sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
COVER_SIZE = 0xE000          # launcher cover lives in the last 56 KiB of the slot
TABLE_ADDR, TABLE_LEN = 0x8000, 0x1000
sys.path.insert(0, os.path.join(os.environ["IDF_PATH"], "components/partition_table"))
import gen_esp32part  # noqa: E402


def esptool(port, *args):
    subprocess.run([sys.executable, "-m", "esptool", "--chip", "esp32s3", "-p", port, *args], check=True)


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("image", type=Path)
    ap.add_argument("--cover", type=Path, help="launcher cover blob (dist/launcher-cover.bin)")
    ap.add_argument("--slot", default="app_00", help="partition name of the app slot")
    ap.add_argument("--port", help="serial port (default: the only /dev/cu.usbmodem*)")
    ap.add_argument("--no-backup", action="store_true")
    a = ap.parse_args()

    port = a.port
    if not port:
        ports = glob.glob("/dev/cu.usbmodem*")
        if len(ports) != 1:
            sys.exit(f"need exactly one badge connected, found {ports or 'none'}; use --port")
        port = ports[0]

    out = ROOT / "backups" / datetime.datetime.now().strftime("%Y%m%d-%H%M%S")
    out.mkdir(parents=True)
    table_bin = out / "partition-table.bin"
    esptool(port, "--after", "no_reset", "read_flash", hex(TABLE_ADDR), hex(TABLE_LEN), str(table_bin))
    table = gen_esp32part.PartitionTable.from_binary(table_bin.read_bytes())
    slot = next((p for p in table if p.name == a.slot), None)
    if not slot or slot.type != gen_esp32part.APP_TYPE:
        sys.exit(f"no app partition '{a.slot}' on this badge; see {table_bin}")
    exec_max = slot.size - COVER_SIZE
    size = a.image.stat().st_size
    if size != slot.size and size > exec_max:
        sys.exit(f"{a.image} is {size} bytes; slot allows {exec_max} (or exactly {slot.size} for a full restore)")
    print(f"{a.slot} @ {slot.offset:#x}, {slot.size:#x} bytes; image {size} bytes")

    if not a.no_backup:
        esptool(port, "--after", "no_reset", "read_flash", hex(slot.offset), hex(slot.size), str(out / f"{a.slot}.bin"))
        print(f"backup: {out / (a.slot + '.bin')}")

    writes = [hex(slot.offset), str(a.image)]
    if a.cover:
        if a.cover.stat().st_size != COVER_SIZE:
            sys.exit(f"{a.cover} must be exactly {COVER_SIZE} bytes")
        writes += [hex(slot.offset + exec_max), str(a.cover)]
    esptool(port, "write_flash", *writes)   # verifies hash, then hard-resets
    print("installed; badge rebooted to the launcher — open TiDB Companion from there")


if __name__ == "__main__":
    main()
