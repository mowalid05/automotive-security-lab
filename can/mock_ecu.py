#!/usr/bin/env python3
"""
mock_ecu.py — a deliberately vulnerable ECU for the CAN trust-problem demonstration.

It listens for a single arbitration ID and acts on whatever payload arrives, WITHOUT any
authentication of the sender. This models a receiver that trusts a frame just because it
carries the expected ID — exactly the weakness the project set out to show.

Run this, then use can_injector.py to send a frame with --id matching TRUSTED_ID and watch
the "status" change even though the message did not come from the authorized process.

    python mock_ecu.py --channel vcan0 --id 0x3A1
"""
import argparse

import can

# A harmless stand-in for a real actuator state (e.g. a dashboard indicator).
STATE = {"indicator": "OFF"}


def parse_args() -> argparse.Namespace:
    p = argparse.ArgumentParser(description="A mock ECU that trusts an arbitration ID.")
    p.add_argument("--channel", default="vcan0", help="CAN interface (default: vcan0)")
    p.add_argument("--interface", default="socketcan", help="python-can backend")
    p.add_argument("--id", type=lambda x: int(x, 0), default=0x3A1, help="arbitration ID this ECU trusts")
    return p.parse_args()


def handle_frame(msg: can.Message) -> None:
    """Act on the payload. No sender verification — that is the point of the demo."""
    first = msg.data[0] if msg.data else 0x00
    new_state = "ON" if first else "OFF"
    if new_state != STATE["indicator"]:
        STATE["indicator"] = new_state
        print(f"[ECU] indicator -> {new_state}   (triggered by frame {msg.arbitration_id:X} "
              f"#{msg.data.hex().upper()})")


def main() -> None:
    args = parse_args()
    filters = [{"can_id": args.id, "can_mask": 0x7FF}]
    print(f"[ECU] online. Trusting ID {args.id:X}. indicator = {STATE['indicator']}")
    with can.Bus(channel=args.channel, interface=args.interface, can_filters=filters) as bus:
        try:
            for msg in bus:
                handle_frame(msg)
        except KeyboardInterrupt:
            print("\n[ECU] offline.")


if __name__ == "__main__":
    main()
