"""Hardware smoke test: python nrf_usb.py PORT (requires pyserial). No RF TX."""

import sys
import time

import serial


def status(port, command):
    port.write(command + b"\n")
    deadline = time.monotonic() + 3
    while time.monotonic() < deadline:
        line = port.read_until(size=512)
        if line.startswith(b"STATUS ") and line.endswith(b"\n"):
            print(line.decode("ascii").strip())
            return dict(field.split("=", 1) for field in line.decode("ascii").split()[1:])
    raise AssertionError("No STATUS reply: check port, application firmware and USB connection")


if __name__ == "__main__":
    if len(sys.argv) != 2:
        raise SystemExit("Usage: python tests/nrf_usb.py /dev/cu.usbmodem...")
    with serial.Serial(sys.argv[1], 921600, timeout=0.25, write_timeout=2) as port:
        time.sleep(0.5)
        port.reset_input_buffer()
        first = status(port, b"STATUS")
        time.sleep(0.25)
        second = status(port, b"status")
        for sample in (first, second):
            assert sample["firmware"] == "inspire-gateway", sample
            assert int(sample["part"], 16) == 0x52840, sample
            assert int(sample["hfclk"], 16) & 0x10001 == 0x10001, sample
        elapsed = (int(second["uptime_ms"]) - int(first["uptime_ms"])) & 0xFFFFFFFF
        assert 0 < elapsed < 10000, "Uptime stalled or device restarted"
        assert any(int(s["radio_state"]) == 3 for s in (first, second)), "RX not observed; retry while idle"
        assert first["tx"] == second["tx"], "Unexpected RF transmission during test"
    print("PASS: USB, firmware, main loop, HF crystal and radio RX state. RF range and UART wiring not tested.")
