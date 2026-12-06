#!/usr/bin/env bash
# Bring up a virtual CAN interface for development without any hardware.
# Usage: sudo ./setup_vcan.sh [iface]   (default iface: vcan0)
set -euo pipefail

IFACE="${1:-vcan0}"

modprobe vcan
if ! ip link show "$IFACE" >/dev/null 2>&1; then
    ip link add dev "$IFACE" type vcan
fi
ip link set up "$IFACE"

echo "[+] $IFACE is up."
echo "    Try:  python can_sniffer.py --channel $IFACE"
