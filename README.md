# CAN ECU lab

A deterministic two-node CAN prototype in C. A virtual sensor ECU publishes 8-byte telemetry frames every 20 ms; a controller ECU validates the CRC and detects overheating (≥80.0 °C), low supply (<11.0 V), and heartbeat loss (>100 ms). The controller sends a separate diagnostic frame back to the sensor ECU with fault flags and the last sequence number. The bus is simulated so the project runs without a CAN adapter. It exercises frame encoding and fault handling, **not** real-time bus timing or vehicle safety compliance.

## Build and test

```sh
cmake -S . -B build
cmake --build build
ctest --test-dir build --output-on-failure
./build/ecu_sim overheat > overheat.csv
./build/ecu_sim low-voltage > low-voltage.csv
./build/ecu_sim dropout > dropout.csv
```

On Windows, run the executable from `build/Debug/` when using a multi-configuration generator. The simulation emits CSV so a recruiter can inspect exact threshold and recovery behavior.

## Protocol

11-bit telemetry ID `0x180`; bytes 0–1: signed temperature in 0.1 °C, little endian; 2–3: supply voltage in mV; 4: sequence; 5–6: reserved zero; 7: CRC-8 polynomial `0x07`, initial value zero, over CAN ID (little endian) and bytes 0–6. Diagnostic ID `0x181` uses byte 0 as fault flags (bits 0 overheating, 1 low voltage, 2 heartbeat loss), byte 1 as last received sequence, and byte 7 as the same CRC. These are project-defined application fields.

## Next physical milestone

On Linux, `socketcan_demo` uses two raw CAN sockets (one per logical ECU) to exchange the same telemetry and diagnostic frames over a `vcan0` interface. If your Linux kernel provides `vcan`, create it with `sudo modprobe vcan; sudo ip link add dev vcan0 type vcan; sudo ip link set vcan0 up`, then run `./build/socketcan_demo vcan0`. The SocketCAN binary is compiled on Linux but virtual-interface execution was not available in this Windows/WSL environment.

For a physical milestone, connect two microcontrollers with CAN controllers/transceivers and compare captured bus traces against the simulator CSV. Document the hardware, termination, bit rate, and measured error cases before claiming physical CAN validation.
