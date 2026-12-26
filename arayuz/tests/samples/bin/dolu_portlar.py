#!/usr/bin/env python3
"""Another program on the interface's ports: holds the given UDP ports, then runs the command.

    dolu_portlar.py <port> [<port> ...] -- <command> [arguments...]
"""

import socket
import subprocess
import sys


def main() -> int:
    """Runs the command while the ports are taken; its exit code is this one's."""
    split = sys.argv.index("--")
    held = []
    for port in sys.argv[1:split]:
        taken = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
        taken.bind(("127.0.0.1", int(port)))
        held.append(taken)
    return subprocess.run(sys.argv[split + 1 :], check=False).returncode


if __name__ == "__main__":
    sys.exit(main())
