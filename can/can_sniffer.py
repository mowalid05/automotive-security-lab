#!/usr/bin/env python3
"""
can_sniffer.py — a candump-style logger for a SocketCAN (or virtual CAN) bus.

Part of the Automotive Security Lab teaching scaffold. Observing legitimate traffic
is step 2 of the attack strategy: record what normal looks like before you touch it.

Example:
    python can_sniffer.py --channel vcan0
    python can_sniffer.py --channel can0 --filter 0x3A1
"""
import argparse
import datetime as dt

import can


def parse_args() -> argparse.Namespace:
    p = argparse.ArgumentParser(description="Log CAN frames (candump-style).")
    p.add_argument("--channel", default="vcan0", help="CAN interface (default: vcan0)")
    p.add_argument("--interface", default="socketcan", help="python-can backend")
    p.add_argument(
        "--filter",
        type=lambda x: int(x, 0),
        default=None,
        help="Only show this arbitration ID (e.g. 0x3A1). Default: show all.",
    )
    return p.parse_args()


def main() -> None:
    args = parse_args()
    filters = [{"can_id": args.filter, "can_mask": 0x7FF}] if args.filter is not None else None

    print(f"[+] Listening on {args.channel} ({args.interface}). Ctrl-C to stop.")
    with can.Bus(channel=args.channel, interface=args.interface, can_filters=filters) as bus:
        try:
            for msg in bus:  # blocking iterator
                ts = dt.datetime.fromtimestamp(msg.timestamp).strftime("%H:%M:%S.%f")[:-3]
                data = msg.data.hex(" ").upper()
                flags = "X" if msg.is_extended_id else "S"
                print(f"{ts}  {args.channel}  {msg.arbitration_id:08X} [{flags}] ({msg.dlc})  {data}")
        except KeyboardInterrupt:
            print("\n[+] Stopped.")


if __name__ == "__main__":
    main()
