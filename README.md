# ESP32 NuttX TCP/UDP Calculator

A TCP/UDP calculator implementation running on NuttX RTOS for ESP32 with Ethernet connectivity.

## Hardware Specifications

- **Microcontroller**: ESP32-D0WDQ6 v1.1
- **Board**: WT32-ETH01
- **Ethernet PHY**: LAN8720
- **PHY Reset GPIO**: GPIO16
- **Network Interface**: 10/100 Mbps Ethernet

## Project Structure

```
nuttx_esp/
├── nuttx/                          # NuttX RTOS v12.11.0
│   ├── arch/                       # ESP32 architecture support
│   ├── boards/                     # Board configurations
│   ├── drivers/                    # Device drivers
│   └── .config                     # NuttX configuration
├── apps/                           # NuttX applications
│   └── system/
│       ├── calcserver/             # ESP32 calculator server
│       │   └── calcserver_main.c   # TCP/UDP server implementation
│       └── calcclient/             # ESP32 calculator client
│           └── calcclient_main.c   # TCP/UDP client implementation
├── toolchain/                      # ESP32 toolchain
├── calcserver_pc.c                 # PC calculator server (Linux)
├── calcclient_pc.c                 # PC calculator client (Linux)
├── configure_network.sh            # Network configuration script
└── Makefile                        # Build automation
```

## Features

### Protocols Supported
- **TCP** (SOCK_STREAM): Reliable connection-oriented communication
- **UDP** (SOCK_DGRAM): Connectionless datagram communication

### Calculator Operations
- Addition (`+`)
- Subtraction (`-`)
- Multiplication (`*`)
- Division (`/`)
- Modulo (`%`)

### Logging
- CLF-like (Common Log Format) logging
- Timestamp-based logs (uptime in seconds for ESP32)
- Client IP and port tracking
- Request/response logging

## Network Configuration

### ESP32 Configuration
- **IP Address**: 10.0.0.2
- **Netmask**: 255.255.255.0
- **Gateway**: 10.0.0.1

### PC Gateway Configuration (NAT)
The PC acts as a NAT gateway to provide Internet access to the ESP32:

```bash
# Enable IP forwarding
sudo sysctl -w net.ipv4.ip_forward=1

# Configure NAT with nftables
sudo nft add table nat
sudo nft add chain nat postrouting { type nat hook postrouting priority 100 \; }
sudo nft add rule nat postrouting oifname "wlo1" masquerade
```

Use the provided script:
```bash
./configure_network.sh
```

## Building and Flashing

### Prerequisites
- ESP32 toolchain (xtensa-esp32-elf-gcc)
- esptool.py for flashing
- NuttX build dependencies

### Build NuttX
```bash
cd nuttx
make -j$(nproc)
```

### Flash to ESP32
```bash
make flash ESPTOOL_PORT=/dev/ttyUSB0 ESPTOOL_BAUD=921600
```

### Build PC Applications
```bash
# Server
gcc -o calcserver_pc calcserver_pc.c

# Client
gcc -o calcclient_pc calcclient_pc.c
```

## Usage

### ESP32 Calculator Server

Connect to ESP32 via serial console:
```bash
picocom -b 115200 /dev/ttyUSB0
```

Start the server:
```bash
# TCP server
calcserver tcp 8080

# UDP server
calcserver udp 8080
```

### ESP32 Calculator Client

```bash
# TCP client
calcclient tcp 10.0.0.1 8080

# UDP client
calcclient udp 10.0.0.1 8080
```

### PC Calculator Server

```bash
# TCP server
./calcserver_pc tcp 8080

# UDP server
./calcserver_pc udp 8080
```

### PC Calculator Client

```bash
# TCP client
./calcclient_pc tcp 10.0.0.2 8080

# UDP client
./calcclient_pc udp 10.0.0.2 8080
```

## Communication Protocol

### Request Format
```
<operand1> <operator> <operand2>
```

Example:
```
15 + 27
100 / 5
42 * 3
```

### Response Format
```
<result>
```

Example:
```
42
20
126
```

## Drivers Used

### ESP32 Ethernet Driver
- **Location**: `nuttx/arch/xtensa/src/esp32/esp32_emac.c`
- **Function**: LAN8720 PHY initialization and Ethernet MAC control
- **Key features**: 
  - RMII interface configuration
  - PHY reset via GPIO16
  - Link status monitoring
  - Packet transmission/reception

### GPIO Driver
- **Location**: `nuttx/arch/xtensa/src/esp32/esp32_gpio.c`
- **Function**: GPIO control for PHY reset and configuration

### Network Stack
- **TCP/IP Stack**: `nuttx/net/socket/`, `nuttx/net/tcp/`, `nuttx/net/udp/`
- **ARP Protocol**: `nuttx/net/arp/`
- **ICMP Protocol**: `nuttx/net/icmp/`
- **Routing**: `nuttx/net/route/`

## Known Issues and Workarounds

### ESP32 v1.1 Limitations
The ESP32 v1.1 chip has broken standard library functions in NuttX:
- `strftime()` - broken
- `localtime()` - broken  
- `inet_ntop()` - broken
- `sprintf()` with multiple arguments - unreliable

### Implemented Workarounds
1. **Manual IP address conversion**: Custom `ip_to_string()` function
2. **Uptime timestamps**: Using system uptime instead of wall clock time
3. **Character-by-character output**: Using `putchar()` loops instead of `sprintf()`

## NuttX Configuration Highlights

Key enabled features in `.config`:
- `CONFIG_ESP32_EMAC=y` - Ethernet MAC controller
- `CONFIG_NETDEVICES=y` - Network device support
- `CONFIG_NET=y` - Networking support
- `CONFIG_NET_TCP=y` - TCP protocol
- `CONFIG_NET_UDP=y` - UDP protocol
- `CONFIG_NETDB_DNSCLIENT=y` - DNS client
- `CONFIG_NET_ETHERNET=y` - Ethernet support

## Testing

### Basic Connectivity Test
```bash
# From ESP32
ping 10.0.0.1

# From PC
ping 10.0.0.2
```

### Calculator Test
1. Start server on ESP32: `calcserver tcp 8080`
2. Connect from PC: `./calcclient_pc tcp 10.0.0.2 8080`
3. Enter calculation: `42 + 58`
4. Expected result: `100`

## License

This project uses NuttX RTOS which is licensed under the Apache License 2.0.

## References

- [NuttX Documentation](https://nuttx.apache.org/docs/latest/)
- [ESP32 Technical Reference Manual](https://www.espressif.com/sites/default/files/documentation/esp32_technical_reference_manual_en.pdf)
- [LAN8720 Datasheet](https://ww1.microchip.com/downloads/en/DeviceDoc/8720a.pdf)
